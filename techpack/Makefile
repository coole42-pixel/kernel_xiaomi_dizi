# SPDX-License-Identifier: GPL-2.0-only
#
# Qualcomm's display stack for ruan, built into the kernel:
#  display/     MiCode display-drivers annibale-w-oss (4a586833e811)
#  mm-drivers/  CodeLinaro mm-drivers display-kernel.lnx.12.13.r1-rel
#               (msm_ext_display and sync_fence; parrot has no hw fences)
#  graphics/    CodeLinaro graphics-kernel gfx-kernel.lnx.15.0.r12-rel (kgsl)
#  audio/       CodeLinaro audio-kernel-ar audio-kernel.lnx.6.6.r3-rel
#               (parrot uses the waipio machine driver; config/parrotauto.conf
#               builds it in)
#  bt/          LineageOS sm8450-modules lineage-23.2-6.6 bt-kernel btpower
#  camera/      LineageOS sm8450-modules lineage-23.2-6.6 camera-kernel
#               (Spectra, parrot config)
#  video/       LineageOS sm8450-modules lineage-23.2-6.6 video-driver
#               (msm_video, parrot platform, iris2)
#  dataipa/, datarmnet/, datarmnet-ext/
#               LineageOS sm8450-modules lineage-23.2-6.6 GSI, IPA, rmnet
#               core and rmnet_mem (the mobile data path)
#  wlan/        LineageOS sm8450-modules lineage-23.2-6.6 qcacld-3.0,
#               host-cmn, fw-api and the icnss2 platform (WCN6750)
export DISPLAY_ROOT := $(srctree)/techpack/display
export MSM_EXT_DISPLAY_ROOT := $(srctree)/techpack/mm-drivers/
export SYNC_FENCE_ROOT := $(srctree)/techpack/mm-drivers/
export MSM_HW_FENCE_ROOT := $(srctree)/techpack/mm-drivers/
export KERNEL_SRC := $(srctree)
export KERNEL_ROOT := $(srctree)
export KGSL_PATH := $(srctree)/techpack/graphics
# audio-kernel takes the external-module path, where the per-target
# config lives, whenever MODNAME is set
export AUDIO_ROOT := $(srctree)/techpack/audio
export MODNAME := audio

obj-y += mm-drivers/msm_ext_display/
obj-y += mm-drivers/sync_fence/
obj-y += display/
obj-y += graphics/
subdir-ccflags-y += -I$(srctree)/techpack/mm-drivers/msm_ext_display/include
obj-y += audio/

export RUAN_WLAN_ROOT := $(srctree)/techpack/wlan
export WLAN_PLATFORM_ROOT := $(srctree)/techpack/wlan/platform
obj-y += wlan/

export VIDEO_ROOT := $(srctree)/techpack/video
obj-y += video/

export CAMERA_KERNEL_ROOT := $(srctree)/techpack/camera
obj-y += camera/

export BT_ROOT := $(srctree)/techpack/bt
obj-y += bt/

obj-y += dataipa/
obj-y += datarmnet-ext/mem/
obj-y += datarmnet/core/
