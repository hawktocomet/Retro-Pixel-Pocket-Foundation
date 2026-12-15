# Open Kernel V1 rebuild

Use a fresh persistent workspace and the toolchain
recorded in README.md and libc-provenance.txt.

Set S to the absolute path of this milestone directory.

## Linux

    git clone --depth 1 --branch v6.18.68 \
      https://git.kernel.org/pub/scm/linux/kernel/git/stable/linux.git
    test "$(git -C linux rev-parse HEAD)" = "$(cat "$S/linux-revision.txt")"
    mkdir build
    cp "$S/kernel.config" build/.config
    cp "$S/rk3326-rppocket.dts" linux/arch/arm64/boot/dts/rockchip/
    export SOURCE_DATE_EPOCH=$(git -C linux show -s --format=%ct HEAD)
    export KBUILD_BUILD_TIMESTAMP="$(date -u -d "@$SOURCE_DATE_EPOCH")"
    export KBUILD_BUILD_USER=foundation
    export KBUILD_BUILD_HOST=rpp
    export KBUILD_BUILD_VERSION=1
    make -C linux O="$PWD/build" ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu- olddefconfig
    make -C linux O="$PWD/build" ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu- -j4 Image rockchip/rk3326-rppocket.dtb

## BusyBox

Download and verify the source archive using README.md.

    tar -xf busybox-1.38.0.tar.bz2
    cp "$S/busybox.config" busybox-1.38.0/.config
    make -C busybox-1.38.0 -j4 CROSS_COMPILE=aarch64-linux-gnu-

## Initramfs

    mkdir initramfs
    cp "$S/init" initramfs/
    sed "s|/home/hawk/rpp-kernel-dev/|$PWD/|g" \
      "$S/manifest.original" > initramfs/manifest
    build/usr/gen_init_cpio -t "$SOURCE_DATE_EPOCH" \
      initramfs/manifest | gzip -n > initramfs.cpio.gz

Compare the resulting artifacts against SHA256SUMS.

This procedure has not yet been independently replayed.
BusyBox build timestamps may prevent exact hash equality.
