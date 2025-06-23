// FIXME: your file license if you have one

#pragma once

#include <vendor/amlogic/hardware/ccdataserver_hidl/1.0/ICCDataCallback.h>
#include <hidl/MQDescriptor.h>
#include <hidl/Status.h>

namespace vendor::amlogic::hardware::ccdataserver_hidl::implementation {

using ::android::hardware::hidl_array;
using ::android::hardware::hidl_memory;
using ::android::hardware::hidl_string;
using ::android::hardware::hidl_vec;
using ::android::hardware::Return;
using ::android::hardware::Void;
using ::android::sp;

struct CCDataCallback : public V1_0::ICCDataCallback {
    // Methods from ::vendor::amlogic::hardware::ccdataserver_hidl::V1_0::ICCDataCallback follow.
    Return<void> onDataReady() override;

    // Methods from ::android::hidl::base::V1_0::IBase follow.

};

// FIXME: most likely delete, this is only for passthrough implementations
extern "C" V1_0::ICCDataCallback* HIDL_FETCH_ICCDataCallback(const char* name);

}  // namespace vendor::amlogic::hardware::ccdataserver_hidl::implementation
