/*
* Copyright (c) 2025 Amlogic, Inc. All rights reserved.
*
* This source code is subject to the terms and conditions defined in the
* file 'LICENSE' which is part of this source code package.
*
* Description:
*/

#define LOG_TAG "CCDSS"
#include "log/log.h"
#define LogI(_fmt, ...) ALOGI(_fmt, ##__VA_ARGS__)
#define LogE(_fmt, ...) ALOGE(_fmt, ##__VA_ARGS__)


#include "dataserver_message.h"

#include "CCDataService.h"


extern "C" {

static int init_connection(ds_connection_t *conn, void *priv) {
    conn->priv = priv;
    return 0;
}

static void deinit_connection(ds_connection_t *conn) {
    CCDataConnection *connection =
        static_cast<CCDataConnection*>(conn->priv);
    /*free the instance*/
    delete connection;
}

static void *read_task(void *args);
static void *write_task(void *args);

static int start_connection(ds_connection_t *conn) {
    /*CCDataConnection *connection =
        static_cast<CCDataConnection *>(conn->priv);*/
    int ret = pthread_create(&conn->rd_thread, NULL, read_task, conn);
    if (ret == 0) {
        ret = pthread_create(&conn->wr_thread, NULL, write_task, conn);
        if (ret == 0) {
            ALOGI("start ds connection ok");
            return 0;
        }
    }
    ALOGI("start ds connection fail");
    return -1;
}

static void stop_read(CCDataConnection *connection)
{
    ds_msg_head_t h_break = {
        .magic = DS_MAGIC,
        .type = 0x80,
        .size = 0,
    };
    bool ret = connection->mDataReadMQ->writeBlocking((uint8_t *)&h_break, sizeof(ds_msg_head_t));
    LogI("read exit requested, %d", ret);
}

static void stop_connection(ds_connection_t *conn) {
    CCDataConnection *connection =
        static_cast<CCDataConnection *>(conn->priv);

    ALOGI("ds connection closing... conn[%p], Conn[%p], dev[%s] cli[%s]",
            conn, connection, conn->device, conn->client);

    /*break the wr_thread*/
    conn->wr_active = 0;
    ds_rb_set_flag(&conn->rb, DS_RB_FLAG_EXIT);
    pthread_join(conn->wr_thread, NULL);

    /*break the rd_thread*/
    conn->rd_active = 0;
    stop_read(connection);
    pthread_join(conn->rd_thread, NULL);

    ALOGI("ds connection closed conn[%p], Conn[%p], dev[%s] cli[%s]",
            conn, connection, conn->device, conn->client);
}

static int do_read(ds_connection_t *conn, void *buf, size_t size) {
    CCDataConnection *connection =
        static_cast<CCDataConnection *>(conn->priv);
    if (connection->mDataReadMQ
            && connection->mDataReadMQ->readBlocking((uint8_t *)buf, size, 100 * 1000 * 1000LL))
        return size;
    return 0;
}

static int do_write(ds_connection_t *conn, void *buf, size_t size) {
    CCDataConnection *connection =
        static_cast<CCDataConnection *>(conn->priv);
    if (connection->mDataWriteMQ
            && connection->mDataWriteMQ->writeBlocking((uint8_t *)buf, size))
        return size;
    return 0;
}

static void *read_task(void *args) {
    ds_connection_t *conn = (ds_connection_t *)args;

    ALOGI("ds connection [%p] task(read) started", conn);

    while (conn->rd_active) {
        int ret = ds_connection_manage_data_in(conn);
        if (ret == -3)
            break;
        if (ret == -1)
            continue;
    }

    ds_connection_cleanup(conn);

    ALOGI("ds connection to [%s] [%p] task(read) finished", conn->client, conn);

    return 0;
}

static void *write_task(void *args) {
    ds_connection_t *conn = (ds_connection_t *)args;

    ALOGI("ds connection [%p] task(write) started", conn);

    while (conn->wr_active) {
        int ret = ds_connection_manage_data_out(conn);
        if (ret == -3)
            break;
        if (ret == -1)
            continue;
    }

    ds_connection_cleanup(conn);

    ALOGI("ds connection to [%s] [%p] task(write) finished", conn->client, conn);

    return 0;
}

}


//CCDataConnection
CCDataConnection::CCDataConnection() {
    ALOGI("new CCDataConnection");
    ds_connection_t *conn = ds_connection_create();
    if (conn) {
        conn->init = init_connection;
        conn->deinit = deinit_connection;
        conn->start = start_connection;
        conn->stop = stop_connection;
        conn->read = do_read;
        conn->write = do_write;
        /*
         * freed in removeConnection() -> ds_connection_stop()
         */
        /* coverity[ctor_dtor_leak] */
        mConn = conn;
    } else {
        mConn = nullptr;
    }
}

CCDataConnection::~CCDataConnection() {
    ALOGI("~CCDataConnection");
}


static void *server_task(void *args);

//CCDataService
CCDataService::CCDataService() {
    int ret = ds_server_start(&mDs, 0, 0, server_task);
    if (ret != 0) {
        ALOGE("ds server_start failed.");
    }
}

CCDataService::~CCDataService() {
    ALOGI("ds server closing...");
    ds_server_stop(&mDs);
    ALOGI("ds server closed.");
}

uint64_t CCDataService::addConnection(CCDataConnection *conn) {
    ALOGI("Server[%p], add Conn[%p]", this, conn);
    int ret = ds_connection_start(&mDs, conn->mConn, conn);
    if (ret == 0) {
        std::lock_guard<std::mutex> _l(mLock);

        mConnections.push_back(conn);

        ALOGE("Conn [%p], session started", conn);
        return reinterpret_cast<uint64_t>(conn);
    } else {
        ALOGE("Conn [%p], session start fail", conn);
    }
    return 0;
}

CCDataConnection* CCDataService::removeConnection(uint64_t cId) {
    ALOGI("Server[%p], rm Conn[%#llx]", this, cId);
    std::lock_guard<std::mutex> _l(mLock);
    CCDataConnection *connection = reinterpret_cast<CCDataConnection *>(cId);
    if (std::find(mConnections.begin(), mConnections.end(), connection)
            != mConnections.end()) {
        mConnections.erase(std::remove_if(mConnections.begin(), mConnections.end(),
                [&connection](CCDataConnection *i) { return i && (i == connection); }));
        ds_connection_stop(connection->mConn);
    }
    return 0;
}

CCDataConnection* CCDataService::getConnection(uint64_t cId) {
    CCDataConnection *connection = reinterpret_cast<CCDataConnection *>(cId);
    return connection;
}

static void* server_task(void *args) {
    ds_server_t *server = (ds_server_t *)args;

    ALOGI("ds server thread enter, accepting connections...");

    while (server->running) {
        sleep(1);
       //ds_server_cleanup_connections(server, 0);
    }

    //ds_server_cleanup_connections(server, 1);

    server->running = 0;

    ALOGI("ds server thread exit.");
    return 0;
}
