// FIXME: your file license if you have one
#define LOG_TAG "CCDS"

#include <fmq/MessageQueue.h>
#include <hidl/MQDescriptor.h>

#include "log/log.h"
#define LogI(_fmt, ...) ALOGI(_fmt, ##__VA_ARGS__)
#define LogE(_fmt, ...) ALOGE(_fmt, ##__VA_ARGS__)

#include "CCDataServer.h"

namespace vendor::amlogic::hardware::ccdataserver_hidl::V1_0::implementation {

using ::android::hardware::MessageQueue;
using ::android::hardware::kSynchronizedReadWrite;

typedef MessageQueue<uint8_t, kSynchronizedReadWrite> DataMQ;
typedef MessageQueue<uint32_t, kSynchronizedReadWrite> StatusMQ;

CCDataServer::CCDataServer()
{
    mDeathRecipient = new DeathRecipient(this);

    mService = std::make_shared<CCDataService>();

    LogI("hidlserver: CCDataServer created.");
}

CCDataServer::~CCDataServer()
{
    LogI("hidlserver: CCDataServer destroyed.");
}

void CCDataServer::DeathRecipient::serviceDied(uint64_t cookie,
        const wp<android::hidl::base::V1_0::IBase>& who)
{
    (void)who;

    LogI("hidlserver: connection [%#llx] died", cookie);

    mServer->rmCallback(cookie);
    mServer->mService->removeConnection(cookie);
}

void CCDataServer::rmCallback(uint64_t cId)
{
    android::AutoMutex _l(mLock);
    if (auto search = mClientCallbacks.find(cId); search != mClientCallbacks.end()) {
        mClientCallbacks[cId]->unlinkToDeath(mDeathRecipient);
        mClientCallbacks.erase(cId);
    }
}

// Methods from ::vendor::amlogic::hardware::ccdataserver_hidl::V1_0::ICCDataServer follow.
Return<void> CCDataServer::connect(connect_cb _hidl_cb) {
    LogI("hidlserver: connect in");
    CCDataConnection *conn = new CCDataConnection();
    uint64_t cid = mService->addConnection(conn);

    if (cid) {
        _hidl_cb(0/*ret*/, cid);
    } else {
        delete conn;
        _hidl_cb(-3/*ret*/, cid);
    }

    LogI("hidlserver: connection [%#llx], start session... ", cid);

    return Void();
}

Return<int32_t> CCDataServer::disconnect(uint64_t cId) {
    LogI("hidlserver: disconnect in");
    rmCallback(cId);
    mService->removeConnection(cId);
    return int32_t {0};
}

Return<void> CCDataServer::prepareForReading(uint64_t cId, int32_t size, prepareForReading_cb _hidl_cb) {
    LogI("hidlserver: prepareForReading[%#llx], size[%#x]", cId, size);

    auto sendErr = [&_hidl_cb](int32_t ret) {
        _hidl_cb(ret, DataMQ::Descriptor());
    };

    CCDataConnection *conn = mService->getConnection(cId);

    if (!conn) {
        LogE("hidl_server: bad cId");
        sendErr(-3);
        return Void();
    }

    if (conn->mDataReadMQ) {
        LogE("hidl_server: DataRead MQ ready, twice call.");
        sendErr(-1);
        return Void();
    }

    std::unique_ptr<DataMQ> tmpDataMQ(new DataMQ(size, true));

    if (!tmpDataMQ->isValid()) {
        LogE("hidl_server: DataMQ is invalid");
        sendErr(-1);
        return Void();
    }

    conn->mDataReadMQ = std::move(tmpDataMQ);

    _hidl_cb(0, *conn->mDataReadMQ->getDesc());

    return Void();
}

Return<void> CCDataServer::prepareForWriting(uint64_t cId, int32_t size, prepareForWriting_cb _hidl_cb) {
    LogI("hidlserver: prepareForWriting[%#llx], size[%#x]", cId, size);
    auto sendErr = [&_hidl_cb](int32_t ret) {
        _hidl_cb(ret, DataMQ::Descriptor());
    };

    CCDataConnection *conn = mService->getConnection(cId);

    if (!conn) {
        LogE("hidl_server: bad cId");
        sendErr(-3);
        return Void();
    }

    if (conn->mDataWriteMQ) {
        LogE("hidl_server: DataWrite MQ ready, twice call.");
        sendErr(-1);
        return Void();
    }

    std::unique_ptr<DataMQ> tmpDataMQ(new DataMQ(size, true));

    if (!tmpDataMQ->isValid()) {
        LogE("hidl_server: DataMQ is invalid");
        sendErr(-1);
        return Void();
    }

    conn->mDataWriteMQ = std::move(tmpDataMQ);

    _hidl_cb(0, *conn->mDataWriteMQ->getDesc());

    return Void();
}

Return<void> CCDataServer::setCallback(uint64_t cId, const sp<::vendor::amlogic::hardware::ccdataserver_hidl::V1_0::ICCDataCallback>& cb) {
    android::AutoMutex _l(mLock);

    LogI("hidlserver: setCallback[%#llx]", cId);

    mClientCallbacks[cId] = cb;
    auto linked = cb->linkToDeath(mDeathRecipient, cId);

    if (!linked.isOk()) {
        LogE("transaction failed in linkToDeath.");
    } else if (!linked) {
        LogE("failed to linkToDeath.");
    } else {
        LogI("linkToDeath ok.");
    }

    return Void();
}


// Methods from ::android::hidl::base::V1_0::IBase follow.

//ICCDataServer* HIDL_FETCH_ICCDataServer(const char* /* name */) {
//    return new CCDataServer();
//}
//
}  // namespace vendor::amlogic::hardware::ccdataserver_hidl::implementation
