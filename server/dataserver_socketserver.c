
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/select.h>
#include <errno.h>
#include <sys/prctl.h>
#include <poll.h>
#include <sys/eventfd.h>

#include "dataserver_rb.h"
#include "dataserver_reader.h"
#include "dataserver_reader_inner.h"
#include "dataserver_message.h"
#include "dataserver_process.h"
#include "dataserver_utils.h"
#include "dataserver_inner.h"

#include "list.h"


#define ds_inf(_fmt_,...) printf("I %s:%d "_fmt_"\n", __func__, __LINE__, ##__VA_ARGS__)
#define ds_err(_fmt_,...) printf("E %s:%d "_fmt_"\n", __func__, __LINE__, ##__VA_ARGS__)


/*The global ipc server*/
static ds_server_t server;


static int do_read(int fd, void *buf, size_t count)
{
    int n = read(fd, buf, count);
    if (n < 0) {
        ds_err("fd[%d] read error, err(%d:%s)", fd, errno, strerror(errno));
        return -1;
    } else if (n == 0) {
        ds_inf("fd[%d] EOF", fd);
        return -1;
    }
    return n;
}

static int do_write(int fd, void *buf, size_t count)
{
    int sent = 0;
    while (sent < count) {
        int n = write(fd, (uint8_t *)buf + sent, count - sent);
        if (n <= 0)
            return -1;
        sent += n;
    }
    return sent;
}

static void *connection_task(void *args)
{
    ds_connection_t *conn = (ds_connection_t *)args;

    {
        char name[32];
        snprintf(name, 32, "DAConn-%d", conn->fd);
        prctl(PR_SET_NAME, name);
    }

    ds_inf("connection fd[%d] session started", conn->fd);

    int n;

    /*Assume the size is no more than these values*/
    #define MAX_MESSAGE_SIZE 1024
    #define MAX_RESP_SIZE 1024

    uint8_t buf[MAX_MESSAGE_SIZE];
    uint8_t b_resp[MAX_RESP_SIZE];

    #define DS_CONN_BUF_MAX_SIZE (1024 * 5 + 128)

    while (conn->active) {
        fd_set rfds, wfds;
        struct timeval timeout = {1, 0};
        int maxfd;
        int ret;

        FD_ZERO(&rfds);
        FD_SET(conn->fd, &rfds);
        FD_ZERO(&wfds);
        FD_SET(conn->fd, &wfds);
        maxfd = conn->fd + 1;

        ret = select(maxfd, &rfds, &wfds, NULL, &timeout);
        if (ret < 0) /*error*/
            break;
        else if (ret == 0) /*timeout*/
            continue;

        if (!conn->active)
            break;

        if (FD_ISSET(conn->fd, &rfds)) {

            n = do_read(conn->fd, buf, sizeof(ds_msg_head_t));
            if (n < 0)
                break;

            if (n != sizeof(ds_msg_head_t)) {
                ds_err("invalid msg, ignore");
                continue;
            }

            ds_msg_head_t *h = (ds_msg_head_t *)buf;

            char s[64];
            d2s(s, sizeof(s), (uint8_t *)&h->magic, 4);

            ds_inf("sess fd[%d]: recv(%d) msg[m:%s t:%d, l:%d]",
                    conn->fd, n, s, h->type, h->size);

            n = do_read(conn->fd, h->body, h->size);
            if (n < 0)
                goto end;

            if (n != h->size) {
                ds_err("invalid msg, ignore");
                continue;
            }

            switch (h->type) {

            case DS_T_CNTL:
                ret = process_control_msg(conn, h->body, h->size, b_resp, sizeof(b_resp));
                if (ret) {
                    ds_msg_head_t h_resp = {
                        .magic = DS_MAGIC,
                        .type = DS_T_RESP,
                        .size = ret,
                    };
                    ret = do_write(conn->fd, &h_resp, sizeof(h_resp));
                    if (ret < 0)
                        goto end;
                    ret = do_write(conn->fd, b_resp, h_resp.size);
                    if (ret < 0)
                        goto end;
                } else {
                    ds_err("[ERROR] failed to process control msg");

                    strcpy((char *)b_resp, "ko");
                    ds_msg_head_t h_resp = {
                        .magic = DS_MAGIC,
                        .type = DS_T_RESP,
                        .size = 3,
                    };
                    ret = do_write(conn->fd, &h_resp, sizeof(h_resp));
                    if (ret < 0)
                        goto end;
                    ret = do_write(conn->fd, b_resp, h_resp.size);
                    if (ret < 0)
                        goto end;
                }
                break;

            case DS_T_RESP:
                ret = process_response_msg(conn, h->body, h->size);
                break;

            case DS_T_EVNT:
                ret = process_event_msg(conn, h->body, h->size);
                break;

            case DS_T_DATA:
                ret = process_data_msg(conn, h->body, h->size);
                break;

            default:
                ds_err("unknown msg type[%d]", h->type);
                break;
            }

        }

        if (FD_ISSET(conn->fd, &wfds)) {
            int flag = ds_rb_get_flag(&conn->rb);
            int ready = flag & DS_RB_FLAG_READY;

            if (!ready)
                continue;

            int overflow = flag & DS_RB_FLAG_OVERFLOW;
            int block = flag & DS_RB_FLAG_BLOCK;

            if (!overflow) {
                size_t size = 0;

                if (block) {/*block mode*/
                    size_t bs = 0;
                    int ret = ds_rb_dequeue_block(&conn->rb, &bs);
                    if (ret == 0 && bs > 0) {
                        ssize_t avai = ds_rb_avail(&conn->rb);
                        if (avai < size) {
                            ds_err("avai(%zd) < bs(%zu), something incorrect",
                                avai, size);
                            break;
                        }
                        size = bs;

                        if (size > DS_CONN_BUF_MAX_SIZE) {
                            ds_err("DS_CONN_BUF_MAX_SIZE(%d) is not suitable for block mode, meet(%zd)",
                                    DS_CONN_BUF_MAX_SIZE, size);
                            break;
                        }
                    }

                } else {//stream mode
                    size = ds_rb_avail(&conn->rb);
                    if (size > DS_CONN_BUF_MAX_SIZE)
                        size = DS_CONN_BUF_MAX_SIZE;
                }

                if (size) {

                    if (!conn->buf) {
                        conn->buf = (uint8_t *)malloc(DS_CONN_BUF_MAX_SIZE);

                        if (!conn->buf) {
                            ds_err("memory fail");
                            break;
                        }
                    }

                    ds_rb_read(&conn->rb, conn->buf, size);

                    ds_msg_head_t h_data = {
                        .magic = DS_MAGIC,
                        .type = DS_T_DATA,
                        .size = size,
                    };
                    int ret = do_write(conn->fd, &h_data, sizeof(h_data));
                    if (ret < 0)
                        break;
                    ret = do_write(conn->fd, conn->buf, size);
                    if (ret < 0)
                        break;

                    conn->data_cnt_out += size;
                }

            } else {

                char s_overflow[] = "rb_overflow";

                ds_msg_head_t h_evnt = {
                    .magic = DS_MAGIC,
                    .type = DS_T_EVNT,
                    .size = sizeof(s_overflow),
                };
                int ret = do_write(conn->fd, &h_evnt, sizeof(h_evnt));
                if (ret < 0)
                    break;
                ret = do_write(conn->fd, s_overflow, h_evnt.size);
                if (ret < 0)
                    break;
            }
        }
    }

end:
    conn->active = 0;

    ds_reader_stop(conn->device, &ds_data_fn, conn);

    if (conn->buf)
        free(conn->buf);

    if (DS_RB_IS_READY(&conn->rb))
        ds_rb_deinit(&conn->rb);

    ds_inf("connection to [%s] fd[%d] session finished", conn->client, conn->fd);

    return NULL;
}

static int cleanup_connections(ds_server_t *server, int force)
{
    ds_connection_t *conn, *conn_tmp;
    list_for_each_entry_safe(conn, conn_tmp, &server->conns, head) {

        if (!force && conn->active)
            continue;

        list_del(&conn->head);

        conn->active = 0;
        close(conn->fd);

        ds_inf("connection closing... fd[%d] dev[%s] cli[%s]",
                conn->fd, conn->device, conn->client);

        pthread_join(conn->thread, NULL);

        ds_inf("connection closed, fd[%d] dev[%s] cli[%s]",
                conn->fd, conn->device, conn->client);

        if (conn->dbg_free)
            conn->dbg_free(conn);

        free(conn);
    }

    return 0;
}

static void *server_task(void *args)
{
    ds_server_t *server = (ds_server_t *)args;

    {
        char name[32];
        snprintf(name, 32, "DAServer-%d", server->fd);
        prctl(PR_SET_NAME, name);
    }

    ds_inf("daserver fd[%d] accepting connections....",
            server->fd);

    struct sockaddr_un c_un;
    socklen_t c_len = sizeof(c_un);
    int connfd;

    while (server->running) {
        int ret;
        struct pollfd fds[2];

        memset(fds, 0, sizeof(fds));

        fds[0].fd = server->fd;
        fds[1].fd = server->evt_fd;
        fds[0].events = fds[1].events = POLLIN | POLLERR;

        ret = poll(fds, 2, 1000);
        if (ret < 0)
            break;
        else if (ret == 0)
            goto next;

        if (!server->running)
            break;

        if (!(fds[0].revents & POLLIN))
            goto next;

        if ((connfd = accept(server->fd, (struct sockaddr *)&c_un, &c_len)) < 0) {
            ds_err("accept error, err(%d:%s)", errno, strerror(errno));
            goto next;
        }

        ds_inf("connection fd[%d], start session... ",
                connfd);

        ds_connection_t *conn =
            (ds_connection_t *)calloc(1, sizeof(ds_connection_t));

        if (conn) {

            conn->fd = connfd;
            conn->server = server;

            INIT_LIST_HEAD(&conn->controls);

            conn->active = 1;
            int ret = pthread_create(&conn->thread, NULL, connection_task, conn);

            if (ret == 0) {
                list_add_tail(&conn->head, &server->conns);

            } else {
                free(conn);

                ds_err("connection fd[%d], failed to start session due to thread failure, err(%d)",
                        server->fd, ret);
            }
        } else {
            ds_err("memory fail");
        }

next:
        cleanup_connections(server, 0);
    }

    cleanup_connections(server, 1);

    server->running = 0;

    ds_inf("daserver fd[%d] exit", server->fd);

    return NULL;
}

int socket_server_start_unix(const char *socket_path)
{
    /*init the server inst*/
    INIT_LIST_HEAD(&server.conns);

    server.fd = -1;
    server.running = 0;

    if ((server.fd = socket(AF_UNIX, SOCK_STREAM, 0)) < 0) {
        ds_err("open socket fail");
        return -1;
    }

    struct sockaddr_un s_un;
    int size;
    memset(&s_un, 0, sizeof(s_un));
    s_un.sun_family = AF_UNIX;
    strcpy(s_un.sun_path, socket_path);
    size = offsetof(struct sockaddr_un, sun_path) + strlen(s_un.sun_path);
    unlink(socket_path);

    if (bind(server.fd, (struct sockaddr *)&s_un, size) < 0) {
        ds_err("bind error, err(%d:%s)", errno, strerror(errno));
        close(server.fd);
        return -1;
    }

    ds_inf("socket ready.");

    if (listen(server.fd, 20) < 0) {
        ds_err("listen error, err(%d:%s)", errno, strerror(errno));
        close(server.fd);
        return -1;
    }

    server.running = 1;
    server.evt_fd = eventfd(0, 0);

    int ret = pthread_create(&server.thread, NULL, server_task, &server);

    if (ret != 0)
        close(server.fd);

    return ret;
}

int socket_server_stop_unix(void)
{
    server.running = 0;

    {
        int64_t pad = 1;
        write(server.evt_fd, &pad, sizeof(pad));
    }

    ds_inf("unix server closing...");

    pthread_join(server.thread, NULL);

    close(server.fd);
    close(server.evt_fd);

    ds_inf("unix server closed.");

    return 0;
}

#ifdef DS_SUPPORT_IP

#include <netinet/in.h>

static ds_server_t ip_server;

int socket_server_start_ip(int socket_port)
{
    /*init the server inst*/
    INIT_LIST_HEAD(&ip_server.conns);

    ip_server.fd = -1;
    ip_server.running = 0;

    if ((ip_server.fd = socket(AF_INET, SOCK_STREAM, 0)) < 0) {
        ds_err("open socket fail");
        return -1;
    }

    int opt = 1;
    if (setsockopt(ip_server.fd, SOL_SOCKET,
                SO_REUSEADDR | SO_REUSEPORT,
                &opt, sizeof(opt))) {
        ds_err("setsockopt fail");
        close(ip_server.fd);
        return -1;
    }

    struct sockaddr_in s_in;
    memset(&s_in, 0, sizeof(s_in));
    s_in.sin_family = AF_INET;
    s_in.sin_addr.s_addr = INADDR_ANY;
    s_in.sin_port = htons(socket_port);

    if (bind(ip_server.fd, (struct sockaddr *)&s_in, sizeof(s_in)) < 0) {
        ds_err("bind fail");
        close(ip_server.fd);
        return -1;
    }

    ds_inf("socket ready.");

    if (listen(ip_server.fd, 20) < 0) {
        ds_err("listen fail");
        close(ip_server.fd);
        return -1;
    }

    ip_server.running = 1;
    int ret = pthread_create(&ip_server.thread, NULL, server_task, &ip_server);

    if (ret != 0)
        close(ip_server.fd);

    return ret;
}

int socket_server_stop_ip(void)
{
    ip_server.running = 0;
    close(ip_server.fd);

    ds_inf("ip server closing...");

    pthread_join(ip_server.thread, NULL);

    ds_inf("ip server closed.");

    return 0;
}

#endif

