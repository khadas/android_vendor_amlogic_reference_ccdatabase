/*
* Copyright (c) 2025 Amlogic, Inc. All rights reserved.
*
* This source code is subject to the terms and conditions defined in the
* file 'LICENSE' which is part of this source code package.
*
* Description:
*/

#define LOG_TAG "CCDS"

#include <android/binder_manager.h>
#include <android/binder_process.h>


#include <log/log.h>
#define ds_inf(_fmt, ...) ALOGI(_fmt, ##__VA_ARGS__)
#define ds_err(_fmt, ...) ALOGE(_fmt, ##__VA_ARGS__)


#if defined(DS_SUPPORT_SOCKET) || defined(DS_SUPPORT_IP)
#include "dataserver_socketserver.h"
#endif

#include "CCDataServer.h"

using ::aidl::vendor::amlogic::hardware::ccdataserver::CCDataServer;

static const char ds_server_path_default[] = "/run/ccdataserver.sock";

int main(int argc, char *argv[])
{
#ifdef DS_SUPPORT_SOCKET
    {
        int ret = 0;
        char *socket_path = getenv("CCDATASERVER_SOCKET");
        if (!socket_path) {
            ds_inf("env CCDATASERVER_SOCKET not found, use default:\"%s\"",
                    ds_server_path_default);
            ret = socket_server_start_unix(ds_server_path_default);
        } else {
            ret = socket_server_start_unix(socket_path);
        }

        ds_inf("ipc server started (ret:%d)", ret);
    }
#endif

#ifdef DS_SUPPORT_IP
    {
        int socket_port = 0;

        char *s_socket_port = getenv("CCDATASERVER_PORT");
        if (s_socket_port
                && sscanf(s_socket_port, "%i", &socket_port) == 1) {
            ds_inf("env CCDATASERVER_PORT found, start ip server on port:\"%d\"",
                    socket_port);

            int ret = socket_server_start_ip(socket_port);
            ds_inf("ip server started (ret:%d)", ret);
        }
    }
#endif

    ABinderProcess_setThreadPoolMaxThreadCount(4);
    ABinderProcess_startThreadPool();

    std::shared_ptr<CCDataServer> server = ndk::SharedRefBase::make<CCDataServer>();

    const std::string inst = std::string(CCDataServer::descriptor) + "/default";
    binder_status_t status = AServiceManager_addService(server->asBinder().get(), inst.c_str());
    if (status != STATUS_OK) {
        ds_err("failed to create CCDataServer.");
        return EXIT_FAILURE;
    }
    ds_inf("CCDataServer started.");
    ABinderProcess_joinThreadPool();
    return EXIT_FAILURE;
}
