// FIXME: your file license if you have one

#pragma once

#include <vendor/amlogic/hardware/ccdataserver_hidl/1.0/ICCDataServer.h>
#include <hidl/MQDescriptor.h>
#include <hidl/Status.h>
#include <utils/Mutex.h>

#include "CCDataService.h"

namespace vendor::amlogic::hardware::ccdataserver_hidl::V1_0::implementation {

using ::android::hardware::hidl_array;
using ::android::hardware::hidl_memory;
using ::android::hardware::hidl_string;
using ::android::hardware::hidl_vec;
using ::android::hardware::Return;
using ::android::hardware::Void;
using ::android::sp;
using ::android::wp;

using ::vendor::amlogic::hardware::ccdataserver_hidl::V1_0::ICCDataCallback;

struct CCDataServer : public ICCDataServer {

    CCDataServer();

    // Methods from ::vendor::amlogic::hardware::ccdataserver_hidl::V1_0::ICCDataServer follow.
    Return<void> connect(connect_cb _hidl_cb) override;
    Return<int32_t> disconnect(uint64_t cId) override;
    Return<void> prepareForReading(uint64_t cId, int32_t size, prepareForReading_cb _hidl_cb) override;
    Return<void> prepareForWriting(uint64_t cId, int32_t size, prepareForWriting_cb _hidl_cb) override;
    Return<void> setCallback(uint64_t cId, const sp<::vendor::amlogic::hardware::ccdataserver_hidl::V1_0::ICCDataCallback>& cb) override;

    std::shared_ptr<CCDataService> mService;
    void rmCallback(uint64_t cId);

    private:
        ~CCDataServer();

        class DeathRecipient : public android::hardware::hidl_death_recipient {
            public:
                DeathRecipient(sp<CCDataServer> server) : mServer(server) {}

                virtual void serviceDied(uint64_t cookie,
                    const wp<android::hidl::base::V1_0::IBase>& who) override;
            private:
                int mCount = 0;
                sp<CCDataServer> mServer;
        };

        sp<DeathRecipient> mDeathRecipient;

        mutable android::Mutex mLock;
        std::map<uint64_t, sp<ICCDataCallback>> mClientCallbacks;


    // Methods from ::android::hidl::base::V1_0::IBase follow.

};

// FIXME: most likely delete, this is only for passthrough implementations
//extern "C" ICCDataServer* HIDL_FETCH_ICCDataServer(const char* name);

}  // namespace vendor::amlogic::hardware::ccdataserver_hidl::implementation
