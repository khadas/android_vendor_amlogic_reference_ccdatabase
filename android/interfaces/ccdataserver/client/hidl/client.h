/*
* Copyright (c) 202X Amlogic, Inc. All rights reserved.
*
* This source code is subject to the terms and conditions defined in the
* file 'LICENSE' which is part of this source code package.
*
* Description:
*/

#ifndef _CCDS_CLIENT_HIDL_H_
#define _CCDS_CLIENT_HIDL_H_

#include <utils/RefBase.h>
#include <fmq/MessageQueue.h>

#include <vendor/amlogic/hardware/ccdataserver_hidl/1.0/ICCDataServer.h>

using android::sp;
using android::wp;
using android::hardware::MessageQueue;
using android::hardware::Return;
using android::hardware::Void;

using vendor::amlogic::hardware::ccdataserver_hidl::V1_0::ICCDataServer;
using vendor::amlogic::hardware::ccdataserver_hidl::V1_0::ICCDataCallback;

class CCDSClient : public android::RefBase {
    public:
        CCDSClient();
        ~CCDSClient();

        void prepareReadMQ(int size) { prepareMQ(size, true); }
        void prepareWriteMQ(int size) { prepareMQ(size, false); }

        int ReadMessage(void *buf, size_t size, int timeout_ms);
        int WriteMessage(void *buf, size_t size);

        int Disconnect();

    private:
        bool doConnect();
        void prepareMQ(int size, bool isRead);

        class CCDSDeathRecipient : public android::hardware::hidl_death_recipient {
            public:
                CCDSDeathRecipient(CCDSClient *client) : mClient(client) {}
                virtual void serviceDied(uint64_t cookie,
                    const wp<android::hidl::base::V1_0::IBase>& who) override;

            private:
                int mCount = 0;
                CCDSClient *mClient;
        };

        sp<ICCDataServer> mRemote;
        sp<CCDSDeathRecipient> mDeathRecipient;

        uint64_t mConnectionId;


        typedef MessageQueue<uint32_t, android::hardware::kSynchronizedReadWrite> StatusMQ;
        typedef MessageQueue<uint8_t, android::hardware::kSynchronizedReadWrite> DataMQ;

        /*C->S*/
        std::unique_ptr<StatusMQ> mStatusWriteMQ;
        std::unique_ptr<DataMQ> mDataWriteMQ;

        /*S->C*/
        std::unique_ptr<StatusMQ> mStatusReadMQ;
        std::unique_ptr<DataMQ> mDataReadMQ;

        class CCDSCallback : public ICCDataCallback {
            public:
            CCDSCallback() {}
            virtual void onData() {}

            Return<void> onDataReady() override { onData(); return Void(); }
        };

        sp<CCDSCallback> mCallback;

        void BreakRead();

        bool mServerDied;
};

#endif
