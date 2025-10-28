/*
* Copyright (c) 202X Amlogic, Inc. All rights reserved.
*
* This source code is subject to the terms and conditions defined in the
* file 'LICENSE' which is part of this source code package.
*
* Description:
*/


#ifndef _CCDS_CLIENT_AIDL_H_
#define _CCDS_CLIENT_AIDL_H_

#include <utils/RefBase.h>
#include <fmq/AidlMessageQueue.h>

#include <aidl/vendor/amlogic/hardware/ccdataserver/ICCDataServer.h>
#include <aidl/vendor/amlogic/hardware/ccdataserver/BnCCDataCallback.h>

using android::sp;

using ::aidl::android::hardware::common::fmq::MQDescriptor;
using ::aidl::android::hardware::common::fmq::SynchronizedReadWrite;

using namespace aidl::vendor::amlogic::hardware::ccdataserver;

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

        std::shared_ptr<ICCDataServer> mRemote;
        uint64_t mConnectionId;

        static void onBinderDied(void *cookie);
        static void onCallbackUnlinked(void *cookie);
        static int mDeathCount;

        ::ndk::ScopedAIBinder_DeathRecipient mDeathRecipient;

        typedef ::android::AidlMessageQueue<int32_t, SynchronizedReadWrite> StatusMQ;
        typedef ::android::AidlMessageQueue<int8_t, SynchronizedReadWrite> DataMQ;

        /*C->S*/
        std::unique_ptr<StatusMQ> mStatusWriteMQ;
        std::unique_ptr<DataMQ> mDataWriteMQ;

        /*S->C*/
        std::unique_ptr<StatusMQ> mStatusReadMQ;
        std::unique_ptr<DataMQ> mDataReadMQ;

        class CCDSCallback : public BnCCDataCallback {
            public:
            CCDSCallback() {}

            ::ndk::ScopedAStatus onDataReady() override { onData(); return ::ndk::ScopedAStatus::ok(); }
            virtual void onData() {}
        };

        std::shared_ptr<CCDSCallback> mCallback;

        void BreakRead();

        bool mServerDied;
};

#endif
