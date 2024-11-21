#PRODUCT_SUPPORT_CCDATABASE?=true
$(warning PRODUCT_SUPPORT_CCDATABASE:$(PRODUCT_SUPPORT_CCDATABASE))
ifeq ($(PRODUCT_SUPPORT_CCDATABASE), true)
PRODUCT_PACKAGES += \
    vendor.amlogic.hardware.ccdataserver@1.0 \
    vendor.amlogic.hardware.ccdataserver@1.0-impl \
    ccdataserver \
    libccdataserver_static \
    libccdataserver_client_static \
    libccdataserver_client \
    ccds_debug
endif

ifeq ($(PRODUCT_SUPPORT_CCDATABASE), true)
DEVICE_PRODUCT_COMPATIBILITY_MATRIX_FILE += vendor/amlogic/reference/ccdatabase/android/hidl_manifests/device_matrix_product_amlogic_ccdatabase.xml
endif
