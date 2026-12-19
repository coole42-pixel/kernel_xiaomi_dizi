#!/bin/bash
# Build the 6.6 kernel for ruan: ruan/build66.sh [make targets]
#
# Needs AOSP clang in $CLANG, default ../clang-r563880c next to this tree.
# Output goes to $O, default ../out-66. The default targets are Image and
# dtbs; the results are arch/arm64/boot/Image and
# arch/arm64/boot/dts/ruan/ruan.dtb in $O.
#
# ruan_defconfig builds the drivers ruan needs into the kernel, so it
# doesn't depend on the ROM's 5.10 vendor modules.
set -e
K=$(cd "$(dirname "$0")/.." && pwd)
CLANG=${CLANG:-$K/../clang-r563880c}
O=${O:-$K/../out-66}
export PATH=$CLANG/bin:$PATH
# Shown in the kernel version (About phone): keep the build machine out of it
export KBUILD_BUILD_USER=${KBUILD_BUILD_USER:-noble6}
export KBUILD_BUILD_HOST=${KBUILD_BUILD_HOST:-toffee}
M="make -C $K O=$O ARCH=arm64 LLVM=1 LLVM_IAS=1 -j$(nproc)"
$M ruan_defconfig
$M ${*:-Image dtbs}
