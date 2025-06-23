/*
* Copyright (c) 2025 Amlogic, Inc. All rights reserved.
*
* This source code is subject to the terms and conditions defined in the
* file 'LICENSE' which is part of this source code package.
*
* Description:
*/

#include "CCDataCallback.h"

namespace vendor::amlogic::hardware::ccdataserver_hidl::implementation {

// Methods from ::vendor::amlogic::hardware::ccdataserver_hidl::V1_0::ICCDataCallback follow.
Return<void> CCDataCallback::onDataReady() {
    // TODO implement
    return Void();
}


// Methods from ::android::hidl::base::V1_0::IBase follow.

V1_0::ICCDataCallback* HIDL_FETCH_ICCDataCallback(const char* /* name */) {
    return new CCDataCallback();
}
//
}  // namespace vendor::amlogic::hardware::ccdataserver_hidl::implementation
