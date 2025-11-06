/*
* Copyright (c) 2025 Amlogic, Inc. All rights reserved.
*
* This source code is subject to the terms and conditions defined in the
* file 'LICENSE' which is part of this source code package.
*
* Description:
*/

#include <android/binder_manager.h>
#include <thread>

#define LOG_TAG "CCDSA"
#include "client.h"

#include "dataserver_message.h"

#include <log/log.h>
#define LogI(_fmt, ...) ALOGI(_fmt, ##__VA_ARGS__)
#define LogE(_fmt, ...) ALOGE(_fmt, ##__VA_ARGS__)

#define LogIConn(_fmt, ...) LogI("Conn[%llx] " _fmt, mConnectionId, ##__VA_ARGS__)
#define LogEConn(_fmt, ...) LogE("Conn[%llx] " _fmt, mConnectionId, ##__VA_ARGS__)

int CCDSClient::mDeathCount = 0;

void CCDSClient::onBinderDied(void *cookie)
{
    mDeathCount++;
    LogE("binder/server died, cookie:%p count:%d", cookie, mDeathCount);

    CCDSClient *client =  static_cast<CCDSClient*>(cookie);
    if (client) {
        LogE("cookie:%p Conn:%llx", cookie, client->mConnectionId);
        client->mServerDied = true;
        client->BreakRead();
        /*
        client->mRemote = nullptr;
        client->mStatusWriteMQ = nullptr;
        client->mDataWriteMQ = nullptr;
        client->mStatusReadMQ = nullptr;
        client->mDataReadMQ = nullptr;
        */
    }
}

void CCDSClient::onCallbackUnlinked(void *cookie)
{
    (void)(cookie);
}

bool CCDSClient::doConnect()
{
    LogI("connecting...");

    const std::string inst = std::string() + ICCDataServer::descriptor + "/default";
    int retry = 20;

    mRemote = nullptr;

    while (mRemote == nullptr && retry > 0) {

        if (AServiceManager_isDeclared(inst.c_str())) {
            LogE("try getService, timeout:%d", retry);
            ::ndk::SpAIBinder binder(AServiceManager_waitForService(inst.c_str()));
            mRemote = ICCDataServer::fromBinder(binder);
        } else {
            LogE("CCDataServer not declared.");
        }

        if (mRemote == nullptr)
            std::this_thread::sleep_for(std::chrono::milliseconds(200));

        retry--;
    }


    if (mRemote == nullptr) {
        LogE("fromBinder failed.");
        return false;
    }

    LogI("got CCDataServer"/*, ccdataserver::V1_0::toString(mRemote).c_str()*/);

    ::ndk::ScopedAStatus ret = mRemote->connect((int64_t *)&mConnectionId);
    if (!ret.isOk()) {
        LogE("connection fail.");
        return false;
    }

    LogI("connected. connection:%#llx", mConnectionId);


    LogIConn("linkToDeath...");
    mDeathRecipient = ::ndk::ScopedAIBinder_DeathRecipient(AIBinder_DeathRecipient_new(&CCDSClient::onBinderDied));
    AIBinder_DeathRecipient_setOnUnlinked(mDeathRecipient.get(), &CCDSClient::onCallbackUnlinked);

    auto linked = AIBinder_linkToDeath(mRemote->asBinder().get(), mDeathRecipient.get(), this);
    if (linked != STATUS_OK) {
        LogEConn("failed to linkToDeath.");
    } else {
        LogIConn("linkToDeath ok.");
    }

    mCallback = ::ndk::SharedRefBase::make<CCDSCallback>();
    ret = mRemote->setCallback(mConnectionId, mCallback);

    return true;
}

void CCDSClient::prepareMQ(int size, bool isRead)
{
    std::unique_ptr<DataMQ> tmpDataMQ;
    int err;

    MQDescriptor<int8_t, SynchronizedReadWrite> queueDescr;
    ::ndk::ScopedAStatus ret;

    if (isRead) {
        ret = mRemote->prepareForWriting(mConnectionId,
                size,
                &queueDescr,
                &err
                );
    } else {
        ret = mRemote->prepareForReading(mConnectionId,
                size,
                &queueDescr,
                &err
                );
    }

    if (!ret.isOk() || err) {
        LogEConn("prepare %s MQ failed.", isRead?"reading":"writing");
    }

    tmpDataMQ = std::make_unique<DataMQ>(queueDescr, true);

    if (!tmpDataMQ || !tmpDataMQ->isValid()) {
        LogEConn("Invalid %s MQ", isRead?"reading":"writing");
    }

    if (isRead) {
        mDataReadMQ = std::move(tmpDataMQ);
    } else {
        mDataWriteMQ = std::move(tmpDataMQ);
    }
}

CCDSClient::CCDSClient()
{
    LogI("initializing...");

    mServerDied = false;

    if (doConnect()) {
        prepareWriteMQ(10 * 1024);
        prepareReadMQ(10 * 1024);
    }
    LogI("initialized.");
}

CCDSClient::~CCDSClient()
{
    LogIConn("~CCDSClient...");

    if (mRemote != nullptr/* && mDeathRecipient != nullptr*/) {
        mRemote = nullptr;
        mCallback = nullptr;

        mStatusWriteMQ = nullptr;
        mDataWriteMQ = nullptr;
        mStatusReadMQ = nullptr;
        mDataReadMQ = nullptr;
    }

    LogI("Destroyed.");
}

int CCDSClient::Disconnect()
{
    LogIConn("disconnecting...");

    if (mRemote != nullptr/* && mDeathRecipient != nullptr*/) {
        binder_status_t status = AIBinder_unlinkToDeath(
                mRemote->asBinder().get(),
                mDeathRecipient.get(),
                this);
        if (status != STATUS_OK) {
            LogEConn("transaction failed in unlinkToDeath.");
        }

        BreakRead();

        int32_t err;
        ::ndk::ScopedAStatus ret2 = mRemote->disconnect(mConnectionId, &err);
        if (!ret2.isOk()) {
            LogEConn("transaction failed in disconnect.");
        }

        //mDeathRecipient = nullptr;
    }

    LogIConn("disconnected.");
    return 0;
}

int CCDSClient::ReadMessage(void *buf, size_t size, int timeout_ms)
{
    if (mRemote == nullptr/* || mDeathRecipient == nullptr*/ || mServerDied)
        return -3;

    if (mStatusReadMQ && mStatusReadMQ->isValid()) {

        int32_t available = 0;

        if (mStatusReadMQ->readBlocking(&available, 1, timeout_ms * 1000000LL) != true)
            return -2;

        if (available > size) {
            LogEConn("Insufficient buffer, required[%zd] now[%zd]", available, size);
            return -3;
        }

        if (mDataReadMQ->read(static_cast<int8_t*>(buf), available) == true) {
            return available;
        } else {
            LogEConn("ccdataserver internal error, FATAL");
            return -3;
        }

    } else {

        if (!mDataReadMQ || !mDataReadMQ->isValid())
            return -3;

        if (mDataReadMQ->readBlocking(static_cast<int8_t*>(buf),
                sizeof(ds_msg_head_t),
                timeout_ms * 1000000LL) == true) {

            ds_msg_head_t *msg = static_cast<ds_msg_head_t*>(buf);

            int count = sizeof(ds_msg_head_t);
            if ((count + msg->size) > size) {
                LogEConn("Insufficient buffer, required[%zd] now[%zd]", count + msg->size, size);
                return -3;
            }

            if (!msg->size)
                return count;

            if (mDataReadMQ->readBlocking((static_cast<int8_t*>(buf)) + count,
                    msg->size,
                    timeout_ms * 1000000LL) == true) {
                return count + msg->size;
            } else {
                LogEConn("Too slow transaction, FATAL.");
                return -3;
            }
        } else {
            return -2;
        }

    }

    return -3;
}

int CCDSClient::WriteMessage(void *buf, size_t size)
{
    if (mRemote == nullptr/* || mDeathRecipient == nullptr*/ || mServerDied)
        return -3;

    if (!mDataWriteMQ || !mDataWriteMQ->isValid())
        return 0;

    if (mDataWriteMQ->write(static_cast<int8_t*>(buf), size) != true)
        return -3;

    int32_t s = size;
    if (mStatusWriteMQ && mStatusWriteMQ->isValid()) {
        if (mStatusWriteMQ->write(&s, 1) != true)
            return -3;
    }
    return size;
}

void CCDSClient::BreakRead()
{
    ds_msg_head_t h_break = {
        .magic = DS_MAGIC,
        .type = 0x80,
        .size = 0,
    };
    bool ret = false;

    if (mDataReadMQ && mDataReadMQ->isValid())
        ret = mDataReadMQ->writeBlocking((int8_t *)&h_break, sizeof(ds_msg_head_t));
    LogIConn("read exit requested, %d", ret);
}
