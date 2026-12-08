#
# SPDX-FileCopyrightText: WitAqua
# SPDX-FileCopyrightText: The LineageOS Project
# SPDX-License-Identifier: Apache-2.0
#

# crDroid
TARGET_FACE_UNLOCK_SUPPORTED := true
TARGET_HAS_UDFPS := true
WITH_GMS := true

# Inherit from those products. Most specific first.
$(call inherit-product, $(SRC_TARGET_DIR)/product/core_64_bit_only.mk)
$(call inherit-product, $(SRC_TARGET_DIR)/product/full_base_telephony.mk)

# Inherit from klimt device
$(call inherit-product, device/xiaomi/klimt/device.mk)

# Inherit some common Lineage / crDroid stuff.
$(call inherit-product, vendor/lineage/config/common_full_phone.mk)

# Inherit MindTheGapps (Android 17 / cinnamonbun)
$(call inherit-product-if-exists, vendor/gapps/arm64/arm64-vendor.mk)

PRODUCT_DEVICE := klimt
PRODUCT_NAME := lineage_klimt
PRODUCT_BRAND := Xiaomi
PRODUCT_MODEL := 2506BPN68G
PRODUCT_MANUFACTURER := Xiaomi

PRODUCT_GMS_CLIENTID_BASE := android-xiaomi

PRODUCT_BUILD_PROP_OVERRIDES += \
    BuildDesc="klimt_global-user 15 AP3A.240905.015.A2 OS3.0.335.0.XOSMIXM release-keys" \
    BuildFingerprint=Xiaomi/klimt_global/klimt:15/AP3A.240905.015.A2/OS3.0.335.0.XOSMI:user/release-keys \
    DeviceProduct=klimt_global
