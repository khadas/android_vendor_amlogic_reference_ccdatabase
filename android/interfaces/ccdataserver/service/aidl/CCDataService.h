/*
* Copyright (c) 2025 Amlogic, Inc. All rights reserved.
*
* This source code is subject to the terms and conditions defined in the
* file 'LICENSE' which is part of this source code package.
*
* Description:
*/

#pragma once

#include <fmq/AidlMessageQueue.h>

#include "dataserver_inner.h"

using ::aidl::android::hardware::common::fmq::MQDescriptor;
using ::aidl::android::hardware::common::fmq::SynchronizedReadWrite;

using StatusMQ = ::android::AidlMessageQueue<int32_t, SynchronizedReadWrite>;
using DataMQ = ::android::AidlMessageQueue<int8_t, SynchronizedReadWrite>;

struct CCDataConnection {
    public:
        CCDataConnection();
        ~CCDataConnection();

        /*C->S*/
        std::unique_ptr<StatusMQ> mStatusWriteMQ;
        std::unique_ptr<DataMQ> mDataWriteMQ;

        std::mutex mWriteLock;

        /*S->C*/
        std::unique_ptr<StatusMQ> mStatusReadMQ;
        std::unique_ptr<DataMQ> mDataReadMQ;

        std::mutex mReadLock;

        ds_connection_t *mConn;
        pthread_t thread2;

    private:


};


struct CCDataService {

    public:

        CCDataService();
        ~CCDataService();

        uint64_t addConnection(CCDataConnection *conn);
        CCDataConnection* removeConnection(uint64_t cId);
        CCDataConnection* getConnection(uint64_t cId);

        std::vector<CCDataConnection *> mConnections;
        std::mutex mLock;

    private:

        ds_server_t mDs;
};

