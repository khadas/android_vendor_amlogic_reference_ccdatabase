
#pragma once

#include <fmq/MessageQueue.h>
#include <hidl/MQDescriptor.h>

#include "dataserver_inner.h"

using ::android::hardware::MessageQueue;

struct CCDataConnection {
    public:

        CCDataConnection();
        ~CCDataConnection();

        typedef MessageQueue<uint32_t, android::hardware::kSynchronizedReadWrite> StatusMQ;
        typedef MessageQueue<uint8_t, android::hardware::kSynchronizedReadWrite> DataMQ;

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

