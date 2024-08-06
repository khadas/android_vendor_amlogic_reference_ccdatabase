#ifndef _DS_INNER_H_
#define _DS_INNER_H_

#include <stdint.h>
#include <pthread.h>

#include "list.h"
#include "dataserver_rb.h"

#ifdef __cplusplus
extern "C" {
#endif

/*Context of connection*/
typedef struct {
    struct list_head head;

    /*connection fd*/
    int fd;

    /*ringbuffer*/
    ds_rb_t rb;

    /*tmp buf for send*/
    uint8_t *buf;
    uint64_t data_cnt_in;
    uint64_t data_cnt_out;

    /*for debug*/
    uint8_t *dbg;
    int dbg_total;
    int dbg_size;
    void *server;
    void *dbg_dl;
    struct list_head controls;
    void (*dbg_free)(void *);

    pthread_t thread;
    int active;

    #define MAX_NAME_SIZE 255
    char device[MAX_NAME_SIZE + 1];
    char client[MAX_NAME_SIZE + 1];

    #define MAX_SETTINGS_SIZE 255
    char settings[MAX_SETTINGS_SIZE + 1];
} ds_connection_t;

/*Context of server*/
typedef struct {
    /*the listened fd*/
    int fd;
    /*the event fd*/
    int evt_fd;

    /*connections to the server*/
    struct list_head conns;

    pthread_t thread;
    int running;
} ds_server_t;


/**
 * @brief definition for control item structure
 */
typedef int (*cmd_process_fn_t)(ds_connection_t *conn,
        uint8_t *cmd, size_t cmd_size, uint8_t *resp, size_t resp_size);

typedef struct {
    struct list_head head;

    char cmd[64];
    char desc[128];
    cmd_process_fn_t fn;
} ds_control_t;


#ifdef __cplusplus
}
#endif

#endif
