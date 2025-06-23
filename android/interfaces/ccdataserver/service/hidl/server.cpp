
#define LOG_TAG "CCDS"

#include "vendor/amlogic/hardware/ccdataserver_hidl/1.0/ICCDataServer.h"
#include "hidl/LegacySupport.h"

#include <log/log.h>
#define ds_inf(_fmt, ...) ALOGI(_fmt, ##__VA_ARGS__)
#define ds_err(_fmt, ...) ALOGE(_fmt, ##__VA_ARGS__)

using ::vendor::amlogic::hardware::ccdataserver_hidl::V1_0::ICCDataServer;
using ::android::hardware::defaultPassthroughServiceImplementation;

#include <fcntl.h>
#include <sys/prctl.h>
#include <sys/wait.h>
#include <binder/IPCThreadState.h>
#include <binder/ProcessState.h>
#include <binder/IServiceManager.h>
#include <hidl/HidlTransportSupport.h>

#if defined(DS_SUPPORT_SOCKET) || defined(DS_SUPPORT_IP)
#include "dataserver_socketserver.h"
#endif

#include "CCDataServer.h"

using namespace android;
using ::android::hardware::configureRpcThreadpool;
using ::android::hardware::joinRpcThreadpool;
using ::vendor::amlogic::hardware::ccdataserver_hidl::V1_0::implementation::CCDataServer;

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

#if 0
    return defaultPassthroughServiceImplementation<ICCDataServer>();
#else
    android::ProcessState::initWithDriver("/dev/vndbinder");

    configureRpcThreadpool(4, false);

    sp<ProcessState> proc(ProcessState::self());

    sp<ICCDataServer> server = new CCDataServer();

    if (server == nullptr) {
        ds_err("failed to create CCDataServer.");
    } else if (server->registerAsService() != OK) {
        ds_err("failed to register CCDataServer.");
    } else {
        ds_inf("CCDataServer started.");
    }

    ProcessState::self()->startThreadPool();

    joinRpcThreadpool();

#endif
}
