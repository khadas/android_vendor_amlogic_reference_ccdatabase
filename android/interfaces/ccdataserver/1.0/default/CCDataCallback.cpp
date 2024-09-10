// FIXME: your file license if you have one

#include "CCDataCallback.h"

namespace vendor::amlogic::hardware::ccdataserver::implementation {

// Methods from ::vendor::amlogic::hardware::ccdataserver::V1_0::ICCDataCallback follow.
Return<void> CCDataCallback::onDataReady() {
    // TODO implement
    return Void();
}


// Methods from ::android::hidl::base::V1_0::IBase follow.

V1_0::ICCDataCallback* HIDL_FETCH_ICCDataCallback(const char* /* name */) {
    return new CCDataCallback();
}
//
}  // namespace vendor::amlogic::hardware::ccdataserver::implementation
