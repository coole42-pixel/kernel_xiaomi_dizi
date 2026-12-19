# Linux 6.6 for ruan

Linux 6.6 for the Redmi Pad Pro 5G / POCO Pad 5G (ruan, SM7435 "parrot").
It runs with the stock 5.10 vendor partitions of an Android 16/17 ROM.
The kernel reports itself as `6.6.57-toffee`.

## Base

Xiaomi's `annibale-w-oss` (Linux 6.6.57) from MiCode/Xiaomi_Kernel_OpenSource,
Qualcomm's shared 6.6 msm tree, which already supports parrot. The vendor
drivers are built in from `techpack/`:

| Directory | Source |
|-----------|--------|
| `techpack/display` | MiCode display-drivers annibale-w-oss |
| `techpack/mm-drivers` | CodeLinaro mm-drivers display-kernel.lnx.12.13.r1-rel |
| `techpack/graphics` | CodeLinaro graphics-kernel gfx-kernel.lnx.15.0.r12-rel (kgsl) |
| `techpack/audio` | CodeLinaro audio-kernel-ar audio-kernel.lnx.6.6.r3-rel, plus the SIA81xx amplifier driver |
| `techpack/wlan` | LineageOS sm8450-modules lineage-23.2-6.6: qcacld-3.0, host-cmn, fw-api, icnss2 |
| `techpack/video` | LineageOS sm8450-modules lineage-23.2-6.6 video-driver (msm_video, parrot, iris2) |
| `techpack/camera` | LineageOS sm8450-modules lineage-23.2-6.6 camera-kernel (Spectra, parrot) |
| `techpack/bt` | LineageOS sm8450-modules lineage-23.2-6.6 bt-kernel (btpower only) |
| `techpack/dataipa`, `datarmnet`, `datarmnet-ext` | LineageOS sm8450-modules lineage-23.2-6.6 GSI, IPA, rmnet core and rmnet_mem |

The device tree is `arch/arm64/boot/dts/ruan/ruan.dts`. The board specific
nodes (panel, touch, speaker amplifiers, cameras) still come from the stock
`dtbo.img`, which the bootloader applies on top of it.

## Status

Tested on crDroid 17 and AxionOS 2.9:

- Display (NT36532 C-PHY DSC panel, 120 Hz and 60 Hz), LCD bias, backlight, sleep and wake
- Night light and color modes
- GPU (Adreno 710), hardware video decode and encode
- Touch and pen (NT36532), the keyboard cover hall sensor
- Speakers (four SIA81x9 amplifiers on the wcd937x codec)
- Wi-Fi (WCN6750, Wi-Fi 6 on 2.4 and 5 GHz), Bluetooth
- Sensors (FastRPC to the ADSP), the compute DSP
- Cameras (enumerated by the stock camera provider, preview streams)
- USB-C (Type-C port and roles over UCSI), adb, MTP
- Thermals (skin, battery and board thermistors over ADC_TM)
- Modem: mobile data on 5G (IPA and rmnet), IMS registration, battery
- SELinux enforcing

Not done yet:

- DisplayPort over USB-C

## How the ROM's 5.10 modules are handled

The ROM still ships the stock 5.10 modules in vendor_dlkm and loads them
from vendor init. `module.ignore_loads=1` on the command line makes every
module load succeed without loading anything, so init carries on as if
they were there.

Wi-Fi is built in, and qcacld waits for a start signal. The module loader
gives it one when it skips `qca_cld3_*.ko`, so Wi-Fi starts at the same
point as on the stock kernel.

## Building

With AOSP clang r563880c next to the tree (`../clang-r563880c`):

```
ruan/build66.sh
```

The result is `../out-66/arch/arm64/boot/Image` and
`../out-66/arch/arm64/boot/dts/ruan/ruan.dtb`. Or by hand:

```
make O=out ARCH=arm64 LLVM=1 LLVM_IAS=1 ruan_defconfig
make O=out ARCH=arm64 LLVM=1 LLVM_IAS=1 Image dtbs
```

In a ROM build, point `TARGET_KERNEL_SOURCE` at this tree with
`TARGET_KERNEL_CONFIG := ruan_defconfig` and build the dtb from
source (`TARGET_KERNEL_DTB := ruan/ruan.dtb`). The `axion` branch of
device_xiaomi_ruan-6.6 does this.

## Testing without a ROM build

`ruan/mkimg66.sh <dir>` takes copies of the installed ROM's `boot.img` and
`vendor_boot.img` in `<dir>`, swaps in the 6.6 kernel and dtb, drops the
5.10 modules from the vendor ramdisk and writes `boot66.img` and
`vendor_boot66.img` next to them. Pass `module.ignore_loads=1` in
`CMDLINE`:

```
O=../out-66 CMDLINE="module.ignore_loads=1" ruan/mkimg66.sh test
fastboot flash boot test/boot66.img
fastboot flash vendor_boot test/vendor_boot66.img
```

Keep the original images to flash back.

## Debugging

`ruan/minidump_kmsg.py` prints the kernel log saved in the rawdump
partition after a crash (read the partition as root with
`dd if=/dev/block/by-name/rawdump`).
