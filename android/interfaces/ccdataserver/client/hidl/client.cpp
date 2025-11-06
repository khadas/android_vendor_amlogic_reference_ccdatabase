/*
* Copyright (c) 2025 Amlogic, Inc. All rights reserved.
*
* This source code is subject to the terms and conditions defined in the
* file 'LICENSE' which is part of this source code package.
*
* Description:
*/


#define LOG_TAG "CCDSH"
#include "client.h"

#include "dataserver_message.h"

#include <log/log.h>
#define LogI(_fmt, ...) ALOGI(_fmt, ##__VA_ARGS__)
#define LogE(_fmt, ...) ALOGE(_fmt, ##__VA_ARGS__)

#define LogIConn(_fmt, ...) LogI("Conn[%llx] " _fmt, mConnectionId, ##__VA_ARGS__)
#define LogEConn(_fmt, ...) LogE("Conn[%llx] " _fmt, mConnectionId, ##__VA_ARGS__)

using namespace vendor::amlogic::hardware;

void CCDSClient::CCDSDeathRecipient::serviceDied(uint64_t cookie,
        const wp<android::hidl::base::V1_0::IBase>& who)
{
    (void) who;

    mCount++;

    LogE("binder/server died, cookie:%llX count:%d", cookie, mCount);

    CCDSClient *client = mClient;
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

bool CCDSClient::doConnect()
{
    LogI("connecting...");

    mRemote = ICCDataServer::tryGetService();

    int retry = 10;
    while (mRemote == nullptr && retry > 0) {
        usleep(100 * 1000);
        mRemote = ICCDataServer::tryGetService();
        retry--;
        LogE("retry getService, timeout:%d", retry);
    }

    if (mRemote == nullptr)
        return false;

    LogI("got CCDataServer %s", ccdataserver_hidl::V1_0::toString(mRemote).c_str());

    int32_t err = 1;
    auto r = mRemote->connect([&](int32_t ret, uint64_t cId) {
        if (ret == 0)
            mConnectionId = cId;
        else
            mConnectionId = -1;
        err = ret;
    });

    if (!r.isOk() || err) {
        LogE("connection fail. r:%s ret:%d", r.isOk()? "ok":"err", err);
        return false;
    }

    LogI("connected. connection:%#llx", mConnectionId);

    mCallback = new CCDSCallback();
    r = mRemote->setCallback(mConnectionId, mCallback);

    LogIConn("linkToDeath...");
    mDeathRecipient = new CCDSDeathRecipient(this);

    auto linked = mRemote->linkToDeath(mDeathRecipient, 0xCCDACCDA);

    if (!linked.isOk()) {
        LogEConn("transaction failed in linkToDeath.");
    } else if (!linked) {
        LogEConn("failed to linkToDeath.");
    } else {
        LogIConn("linkToDeath ok.");
    }

    return true;
}

void CCDSClient::prepareMQ(int size, bool isRead)
{
    //std::unique_ptr<StatusMQ> tmpStatusMQ;
    std::unique_ptr<DataMQ> tmpDataMQ;
    int32_t err;

    Return<void> r;
    if (isRead) {
        r = mRemote->prepareForWriting(mConnectionId,
                size,
                [&](int32_t ret,
                        const DataMQ::Descriptor &dataMQ
                        //,
                        //const StatusMQ::Descriptor &statusMQ
                        ) {
                    err = ret;
                    if (!err) {
                        //tmpStatusMQ.reset(new StatusMQ(statusMQ));
                        tmpDataMQ.reset(new DataMQ(dataMQ));
                    }
                });
    } else {
        r = mRemote->prepareForReading(mConnectionId,
                size,
                [&](int32_t ret,
                        const DataMQ::Descriptor &dataMQ
                        //,
                        //const StatusMQ::Descriptor &statusMQ
                        ) {
                    err = ret;
                    if (!err) {
                        //tmpStatusMQ.reset(new StatusMQ(statusMQ));
                        tmpDataMQ.reset(new DataMQ(dataMQ));
                    }
                });
    }

    if (!r.isOk() || err) {
        LogEConn("prepare %s MQ failed.", isRead?"reading":"writing");
    }

    if (!tmpDataMQ || !tmpDataMQ->isValid()) {
        LogEConn("Invalid %s MQ", isRead?"reading":"writing");
    }

    if (isRead) {
        mDataReadMQ = std::move(tmpDataMQ);
        //mStatusReadMQ = tmpStatusMQ? std::move(tmpStatusMQ) : nullptr;
    } else {
        mDataWriteMQ = std::move(tmpDataMQ);
        //mStatusWriteMQ = tmpStatusMQ? std::move(tmpStatusMQ) : nullptr;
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

    if (mRemote != nullptr) {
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

    if (mRemote != nullptr && mDeathRecipient != nullptr) {
        auto r = mRemote->unlinkToDeath(mDeathRecipient);
        if (!r.isOk()) {
            LogEConn("transaction failed in unlinkToDeath.");
        }

        BreakRead();

        auto r2 = mRemote->disconnect(mConnectionId);
        if (!r2.isOk()) {
            LogEConn("transaction failed in disconnect.");
        }

        mDeathRecipient = nullptr;
    }

    LogIConn("disconnected.");
    return 0;
}

int CCDSClient::ReadMessage(void *buf, size_t size, int timeout_ms)
{
    if (mRemote == nullptr || mDeathRecipient == nullptr || mServerDied)
        return -3;

    if (mStatusReadMQ && mStatusReadMQ->isValid()) {

        uint32_t available = 0;

        if (mStatusReadMQ->readBlocking(&available, 1, timeout_ms * 1000000LL) != true)
            return -2;

        if (available > size) {
            LogEConn("Insufficient buffer, required[%zd] now[%zd]", available, size);
            return -3;
        }

        if (mDataReadMQ->read(static_cast<uint8_t*>(buf), available) == true) {
            return available;
        } else {
            LogEConn("ccdataserver internal error, FATAL");
            return -3;
        }

    } else {

        if (!mDataReadMQ || !mDataReadMQ->isValid())
            return -3;

        if (mDataReadMQ->readBlocking(static_cast<uint8_t*>(buf),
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

            if (mDataReadMQ->readBlocking((static_cast<uint8_t*>(buf)) + count,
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
    if (mRemote == nullptr || mDeathRecipient == nullptr || mServerDied)
        return -3;

    if (!mDataWriteMQ || !mDataWriteMQ->isValid())
        return 0;

    if (mDataWriteMQ->write(static_cast<uint8_t*>(buf), size) != true)
        return -3;

    uint32_t s = size;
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
        ret = mDataReadMQ->writeBlocking((uint8_t *)&h_break, sizeof(ds_msg_head_t));
    LogIConn("read exit requested, %d", ret);
}
