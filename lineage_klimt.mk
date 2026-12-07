#
# SPDX-FileCopyrightText: WitAqua
# SPDX-FileCopyrightText: The LineageOS Project
# SPDX-License-Identifier: Apache-2.0
#

# Lunaris AOSP flags (MUST be set BEFORE inheriting common_full_phone.mk)
WITH_GMS := true
TARGET_CUSTOM_UDFPS := true
SURFACE_FLINGER_BOOST := true
USE_REALITY_ENGINE := false
TARGET_SUPPORTED_REFRESH_RATES := 60,90,120,144
TARGET_BOOT_ANIMATION_RES := 1080

# Inherit from those products. Most specific first.
$(call inherit-product, $(SRC_TARGET_DIR)/product/core_64_bit_only.mk)
$(call inherit-product, $(SRC_TARGET_DIR)/product/full_base_telephony.mk)

# Inherit from klimt device
$(call inherit-product, device/xiaomi/klimt/device.mk)

# Inherit some common Lineage / Lunaris stuff.
$(call inherit-product, vendor/lineage/config/common_full_phone.mk)

PRODUCT_DEVICE := klimt
PRODUCT_NAME := lineage_klimt
PRODUCT_BRAND := Xiaomi
PRODUCT_MODEL := 2506BPN68G
PRODUCT_MANUFACTURER := Xiaomi

PRODUCT_GMS_CLIENTID_BASE := android-xiaomi

# Lunaris maintainer prop
PRODUCT_PRODUCT_PROPERTIES += \
    ro.lunaris.maintainer=crossxxkernel

PRODUCT_BUILD_PROP_OVERRIDES += \
    BuildDesc="klimt_global-user 15 AP3A.240905.015.A2 OS3.0.335.0.XOSMIXM release-keys" \
    DeviceProduct=klimt_global
