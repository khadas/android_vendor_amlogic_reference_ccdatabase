// Copyright (c) 2025 Amlogic, Inc. All rights reserved.
//
// This source code is subject to the terms and conditions defined in the
// file 'LICENSE' which is part of this source code package.
//
// Description:


package ccdataclient

import (
    "fmt"
    "android/soong/android"
    "android/soong/cc"
    "strconv"
)

func init() {
    android.RegisterModuleType("ccdataclient_src_go_defaults", ccdataclient_src_go_DefaultsFactory)
    android.RegisterModuleType("ccdataclient_go_defaults", ccdataclient_go_DefaultsFactory)
}

func ccdataclient_src_go_DefaultsFactory() (android.Module) {
    module := cc.DefaultsFactory()
    android.AddLoadHook(module, func(ctx android.LoadHookContext) {
        type props struct {
            Srcs []string
            Cflags []string
            Local_include_dirs []string
        }
        p := &props{}

        PlatformSdkVersion := ctx.Config().PlatformSdkVersion().String()
        IntPlatformVndkVersion,err := strconv.Atoi(PlatformSdkVersion)
        if err != nil {
            fmt.Printf("%v fail to convert\n", err)
        }

        if IntPlatformVndkVersion > 34 {
            fmt.Printf("Build ccdataclient(aidl) for sdkVersion:%d\n", IntPlatformVndkVersion)
            p.Srcs = append(p.Srcs, "aidl/client.cpp")
            p.Local_include_dirs = append(p.Local_include_dirs, "./aidl")
        } else {
            fmt.Printf("Build ccdataserver(hidl) for sdkVersion:%d\n", IntPlatformVndkVersion)
            p.Srcs = append(p.Srcs, "hidl/client.cpp")
            p.Local_include_dirs = append(p.Local_include_dirs, "./hidl")
            p.Cflags = append(p.Cflags, "-DCCDATACLIENT_HIDL")
        }
        ctx.AppendProperties(p)
    })
    return module
}

func ccdataclient_go_DefaultsFactory() (android.Module) {
    module := cc.DefaultsFactory()
    android.AddLoadHook(module, func(ctx android.LoadHookContext) {
        type props struct {
            Shared_libs []string
            Cflags []string
        }
        p := &props{}

        PlatformSdkVersion := ctx.Config().PlatformSdkVersion().String()
        IntPlatformVndkVersion,err := strconv.Atoi(PlatformSdkVersion)
        if err != nil {
            fmt.Printf("%v fail to convert\n", err)
        }

        if IntPlatformVndkVersion > 34 {
            p.Shared_libs = append(p.Shared_libs, "vendor.amlogic.hardware.ccdataserver-V1-ndk")
            p.Shared_libs = append(p.Shared_libs, "libbinder_ndk")
        } else {
            p.Shared_libs = append(p.Shared_libs, "libhidlbase")
            p.Shared_libs = append(p.Shared_libs, "vendor.amlogic.hardware.ccdataserver_hidl@1.0")
            p.Cflags = append(p.Cflags, "-DCCDATACLIENT_HIDL")
        }
        ctx.AppendProperties(p)
    })
    return module
}
