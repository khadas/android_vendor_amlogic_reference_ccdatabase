/*
* Copyright (c) 2025 Amlogic, Inc. All rights reserved.
*
* This source code is subject to the terms and conditions defined in the
* file 'LICENSE' which is part of this source code package.
*
* Description:
*/


#define LOG_TAG "CCDS"

#include <fmq/AidlMessageQueue.h>

#include "log/log.h"
#define LogI(_fmt, ...) ALOGI(_fmt, ##__VA_ARGS__)
#define LogE(_fmt, ...) ALOGE(_fmt, ##__VA_ARGS__)

#include "CCDataServer.h"

using ::ndk::ScopedAStatus;

namespace aidl::vendor::amlogic::hardware::ccdataserver {

typedef ::android::AidlMessageQueue<int32_t, SynchronizedReadWrite> StatusMQ;
typedef ::android::AidlMessageQueue<int8_t, SynchronizedReadWrite> DataMQ;

CCDataServer::CCDataServer()
{
    mService = std::make_shared<CCDataService>();
    mDeathRecipient = ::ndk::ScopedAIBinder_DeathRecipient(AIBinder_DeathRecipient_new(&CCDataServer::onBinderDied));
    AIBinder_DeathRecipient_setOnUnlinked(mDeathRecipient.get(), onCallbackUnlinked);

    LogI("aidlserver: CCDataServer created.");
}

/*
CCDataServer::~CCDataServer()
{
    LogI("aidlserver: CCDataServer destroyed.");
}
*/

ScopedAStatus CCDataServer::connect(int64_t *_aidl_return)
{
    LogI("aidlserver: connect in");

    CCDataConnection *conn = new CCDataConnection();
    int64_t cid = mService->addConnection(conn);

    if (cid) {
        *_aidl_return = cid;
    } else {
        delete conn;
        *_aidl_return = cid;
        return ScopedAStatus::fromServiceSpecificErrorWithMessage(-3, "Bad connection");
    }

    LogI("aidlserver: connection [%#llx], start session... ", cid);
    return ScopedAStatus::ok();
}

ScopedAStatus CCDataServer::disconnect(int64_t cId, int32_t *_aidl_return)
{
    LogI("aidlserver: disconnect in");
    rmCallback(cId);
    mService->removeConnection(cId);
    *_aidl_return = 0;
    return ScopedAStatus::ok();
}

ScopedAStatus CCDataServer::prepareForReading(int64_t cId, int32_t size, MQDescriptor<int8_t, SynchronizedReadWrite> *dataMQ, int32_t *_aidl_return)
{
    LogI("aidlserver: prepareForReading[%#llx], size[%#x]", cId, size);

    CCDataConnection *conn = mService->getConnection(cId);

    if (!conn) {
        LogE("aidl_server: bad cId");
        return ScopedAStatus::fromServiceSpecificErrorWithMessage(-3, "Bad connection");
    }

    if (conn->mDataReadMQ) {
        LogE("aidl_server: DataRead MQ ready, twice call.");
        return ScopedAStatus::fromServiceSpecificErrorWithMessage(-1, "Operation failed");
    }

    auto tmpDataMQ = std::make_unique<DataMQ>(size, true);

    if (!tmpDataMQ->isValid()) {
        LogE("aidl_server: DataMQ is invalid");
        return ScopedAStatus::fromServiceSpecificErrorWithMessage(-1, "memory fail");
    }

    conn->mDataReadMQ = std::move(tmpDataMQ);

    *dataMQ = conn->mDataReadMQ->dupeDesc();
    *_aidl_return = 0;

    return ScopedAStatus::ok();
}

ScopedAStatus CCDataServer::prepareForWriting(int64_t cId, int32_t size, MQDescriptor<int8_t, SynchronizedReadWrite> *dataMQ, int32_t *_aidl_return)
{
    LogI("aidlserver: prepareForWriting[%#llx], size[%#x]", cId, size);

    CCDataConnection *conn = mService->getConnection(cId);

    if (!conn) {
        LogE("aidl_server: bad cId");
        return ScopedAStatus::fromServiceSpecificErrorWithMessage(-3, "Bad connection");
    }

    if (conn->mDataWriteMQ) {
        LogE("aidl_server: DataWrite MQ ready, twice call.");
        return ScopedAStatus::fromServiceSpecificErrorWithMessage(-1, "Operation failed");
    }

    auto tmpDataMQ = std::make_unique<DataMQ>(size, true);

    if (!tmpDataMQ->isValid()) {
        LogE("aidl_server: DataMQ is invalid");
        return ScopedAStatus::fromServiceSpecificErrorWithMessage(-1, "memory fail");
    }

    conn->mDataWriteMQ = std::move(tmpDataMQ);

    *dataMQ = conn->mDataWriteMQ->dupeDesc();
    *_aidl_return = 0;

    return ScopedAStatus::ok();
}

ScopedAStatus CCDataServer::setCallback(int64_t cId, const std::shared_ptr<ICCDataCallback>& cb)
{
    ::android::AutoMutex _l(mLock);

    LogI("aidlserver: setCallback[%#llx]", cId);

    mClientCallbacks[cId] = cb;

    auto linked =
        AIBinder_linkToDeath(cb->asBinder().get(), mDeathRecipient.get(), this);

    if (linked != STATUS_OK) {
        LogE("failed to linkToDeath.");
    } else {
        LogI("linkToDeath ok.");
    }

    return ScopedAStatus::fromStatus(linked);
}

void CCDataServer::rmCallback(int64_t cId)
{
    ::android::AutoMutex _l(mLock);
    if (auto search = mClientCallbacks.find(cId); search != mClientCallbacks.end()) {
        auto status = AIBinder_unlinkToDeath(mClientCallbacks[cId]->asBinder().get(), mDeathRecipient.get(), this);
        if (status != STATUS_OK) {
            LogE("failed to unlinkToDeath.");
        } else {
            LogI("unlinkToDeath ok.");
        }

        mClientCallbacks.erase(cId);
    }
}

void CCDataServer::handleClientDeath()
{
    ::android::AutoMutex _l(mLock);
    for (auto it = mClientCallbacks.begin(); it != mClientCallbacks.end();) {
        if (!AIBinder_isAlive(it->second->asBinder().get())) {
            int64_t cId = it->first;
            LogI("aidlserver: connection [%llx] died found.", cId);

            it = mClientCallbacks.erase(it);

            mService->removeConnection(cId);

        } else {
            ++it;
        }
    }
    LogI("aidlserver: [%d] connections alive.", mClientCallbacks.size());
}

void CCDataServer::onBinderDied(void *cookie)
{
    LogI("aidlserver: connection [??] died, searching...");

    CCDataServer *server = static_cast<CCDataServer*>(cookie);
    server->handleClientDeath();
}

void CCDataServer::onCallbackUnlinked(void *cookie)
{
    (void)(cookie);
}

}  // namespace aidl::vendor::amlogic::hardware::ccdataserver
