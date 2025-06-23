/*
* Copyright (c) 2025 Amlogic, Inc. All rights reserved.
*
* This source code is subject to the terms and conditions defined in the
* file 'LICENSE' which is part of this source code package.
*
* Description:
*/

#pragma once

#include <aidl/vendor/amlogic/hardware/ccdataserver/BnCCDataServer.h>
#include <aidl/vendor/amlogic/hardware/ccdataserver/ICCDataCallback.h>
#include <utils/Mutex.h>

#include <map>

#include "CCDataService.h"

using ::aidl::android::hardware::common::fmq::MQDescriptor;
using ::aidl::android::hardware::common::fmq::SynchronizedReadWrite;
using ::ndk::ScopedAStatus;

namespace aidl::vendor::amlogic::hardware::ccdataserver {

class CCDataServer : public BnCCDataServer {
    public:
        CCDataServer();

        ScopedAStatus connect(int64_t *_aidl_return) override;
        ScopedAStatus disconnect(int64_t cId, int32_t *_aidl_return) override;
        ScopedAStatus prepareForReading(int64_t cId, int32_t size, MQDescriptor<int8_t, SynchronizedReadWrite> *dataMQ, int32_t *_aidl_return) override;
        ScopedAStatus prepareForWriting(int64_t cId, int32_t size, MQDescriptor<int8_t, SynchronizedReadWrite> *dataMQ, int32_t *_aidl_return) override;
        ScopedAStatus setCallback(int64_t cId, const std::shared_ptr<ICCDataCallback>& cb) override;

        std::shared_ptr<CCDataService> mService;
        void rmCallback(int64_t cId);

    private:
        static void onBinderDied(void *cookie);
        static void onCallbackUnlinked(void *cookie);
        ::ndk::ScopedAIBinder_DeathRecipient mDeathRecipient;
        void handleClientDeath();

        mutable ::android::Mutex mLock;
        ::std::map<int64_t, std::shared_ptr<ICCDataCallback>> mClientCallbacks;
};

}  // namespace aidl::vendor::amlogic::hardware::ccdataserver
