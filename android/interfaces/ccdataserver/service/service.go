// Copyright (c) 2025 Amlogic, Inc. All rights reserved.
//
// This source code is subject to the terms and conditions defined in the
// file 'LICENSE' which is part of this source code package.
//
// Description:


package ccdataserver

import (
    "fmt"
    "android/soong/android"
    "android/soong/cc"
    "strconv"
)

func init() {
    android.RegisterModuleType("ccdataserver_go_defaults", ccdataserver_go_DefaultsFactory)
}

func ccdataserver_go_DefaultsFactory() (android.Module) {
    module := cc.DefaultsFactory()
    android.AddLoadHook(module, func(ctx android.LoadHookContext) {
        type props struct {
            Srcs []string
            Cflags []string
            Shared_libs []string
            Vintf_fragments []string
            Local_include_dirs []string
        }
        p := &props{}

        PlatformSdkVersion := ctx.Config().PlatformSdkVersion().String()
        IntPlatformVndkVersion,err := strconv.Atoi(PlatformSdkVersion)
        if err != nil {
            fmt.Printf("%v fail to convert\n", err)
        } else {
            //fmt.Printf("sdkVersion:%d\n", IntPlatformVndkVersion)
        }

        if IntPlatformVndkVersion > 34 {
            fmt.Printf("Build ccdataserver(aidl) for sdkVersion:%d\n", IntPlatformVndkVersion)
            p.Srcs = append(p.Srcs, "aidl/server.cpp")
            p.Local_include_dirs = append(p.Local_include_dirs, "./aidl")
            p.Shared_libs = append(p.Shared_libs, "vendor.amlogic.hardware.ccdataserver-V1-ndk")
            p.Shared_libs = append(p.Shared_libs, "vendor.amlogic.hardware.ccdataserver-impl")
            p.Shared_libs = append(p.Shared_libs, "libbinder_ndk")
            p.Vintf_fragments = append(p.Vintf_fragments, "aidl/vendor.amlogic.hardware.ccdataserver@1.0.xml")
        } else {
            fmt.Printf("Build ccdataserver(hidl) for sdkVersion:%d\n", IntPlatformVndkVersion)
            p.Srcs = append(p.Srcs, "hidl/server.cpp")
            p.Local_include_dirs = append(p.Local_include_dirs, "./hidl")
            p.Cflags = append(p.Cflags, "-DCCDATACLIENT_HIDL")
            p.Shared_libs = append(p.Shared_libs, "vendor.amlogic.hardware.ccdataserver_hidl@1.0")
            p.Shared_libs = append(p.Shared_libs, "vendor.amlogic.hardware.ccdataserver_hidl@1.0-impl")
            p.Shared_libs = append(p.Shared_libs, "libbinder")
            p.Shared_libs = append(p.Shared_libs, "libhidlbase")
            p.Shared_libs = append(p.Shared_libs, "libhidltransport")
            p.Vintf_fragments = append(p.Vintf_fragments, "hidl/vendor.amlogic.hardware.ccdataserver_hidl@1.0.xml")
        }
        ctx.AppendProperties(p)
    })

    return module
}

