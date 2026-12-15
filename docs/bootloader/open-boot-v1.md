# Chapter 1B — RPP open boot v1

Status: first physical Linux handoff passed on Green on December 14, 2026 (local time). The tested board port is an initial source-built boot chain, not a complete production bootloader. The exact source bundle was frozen and published in commit 78dbfa8. The user verified all four source checksums immediately before committing and pushing; all five published files were subsequently retrieved from that commit. The original legacy boot chain remains a recovery reference.

## Architecture and source provenance

The immutable RK3326 Boot ROM loads source-built U-Boot TPL and SPL from the SD card. TPL initializes DDR3; SPL loads a FIT containing main U-Boot, both Trusted Firmware-A BL31 segments, and a single RPP device tree. BL31 establishes the secure runtime and hands off to main U-Boot. The latter loads the temporary stock Linux diagnostic payload using standard Extlinux. The old separate Rockchip miniloader, DDR binary and trust container are not used in this test.

- U-Boot v2026.10: https://github.com/u-boot/u-boot/tree/5508406582f6f7120dce0c4b3059819a41788db2
- Trusted Firmware-A LTS v2.12.15: https://github.com/ARM-software/arm-trusted-firmware/tree/145dd880fed06ed3178dc6e58af4981d9995a7ba
- Foundation patch: six files, 247 added lines. Dedicated TARGET_RPPOCKET, SYS_VENDOR=funnyplaying, SYS_BOARD=rppocket, compatible funnyplaying,rppocket and rockchip,rk3326. Shared PX30 initialization is reused, without ODROID board detection. The patch is based on the pinned upstream source, not on the legacy port.

The frozen bundle is published at [`sources/u-boot/open-boot-v1/`](../../sources/u-boot/open-boot-v1/) and consists of:

| File | SHA-256 |
| --- | --- |
| uboot.patch | 7ece93c0b4a4bdcf54b8c79e123881b6ad2edcc78e65bb3462ce6cb3d60b880f |
| uboot-revision.txt | be66fe0e2cb52314064cc92581725b8cd54098dab10564f29289dc2265c0af10 |
| tfa-revision.txt | 0b463a96f9255584ed2fce8a5d91653e880f373692823862c5c5a4514c9b0cc1 |
| build.config | 0d57939917846ad668f74a545f4ba4361ceba002a325da6cccb40f744567274e |

SHA256SUMS accompanies those four files. All four hashes were verified from the uploaded archive.

## Hardware evidence and board design

DDR3 type code 3 was decoded from the vendor-initialized PMUGRF OS_REG2 at 0xff010208. OS_REG3 at 0xff01020c reports encoding version 2. The observed active geometry is consistent with one channel, one rank, 32-bit bus, x16 devices, 15 row bits, 10 column bits and eight banks (1 GiB). Exact chip part and DDR3 versus DDR3L are not established.

SDMMC at 0xff370000 has a four-bit bus, GPIO1_D2–D5 data, GPIO1_D6 clock, GPIO1_D7 command and active-low GPIO0_A3 card detect. RK817 at I2C0 address 0x20 provides LDO5 (signaling voltage) and LDO6 (card power). The experimental DTS uses 25 MHz maximum, 3.3 V for both rails and no 1.8 V switching. The regulator definitions intentionally cover only boot-critical SD supplies. It uses UART2 mux channel 1 and 115200 baud, based on recovered DDR firmware configuration; UART1 is enabled in the legacy external DTB. Physical UART access and signal voltage were not established, and no serial connection was used.

## Build procedure

This is the recorded successful build procedure adapted to a fresh workspace; a new clean build from the published bundle is still required. It assumes an Arch Linux host with native build tools, aarch64-linux-gnu cross compiler/binutils, Make, Git, Python and other U-Boot/TF-A prerequisites installed. GCC cross 16.2.0 is recorded in build.config. Missing packages installed during the reference build were python-setuptools, swig and python-pyelftools. Complete prerequisite and toolchain pinning remains outstanding. Do not claim binary reproducibility.

Set BUNDLE to its absolute directory in a Foundation checkout. In Bash:

```bash
(
set -e
(cd "$BUNDLE" && sha256sum -c SHA256SUMS)
WORK=$(mktemp -d "$HOME/rpp-open-build.XXXXXX")
git clone --depth 1 --branch v2026.10 https://github.com/u-boot/u-boot.git "$WORK/u-boot"
git clone --depth 1 --branch lts-v2.12.15 https://github.com/ARM-software/arm-trusted-firmware.git "$WORK/tf-a"
test "$(git -C "$WORK/u-boot" rev-parse HEAD)" = "$(cat "$BUNDLE/uboot-revision.txt")"
test "$(git -C "$WORK/tf-a" rev-parse HEAD)" = "$(cat "$BUNDLE/tfa-revision.txt")"
git -C "$WORK/u-boot" apply --check "$BUNDLE/uboot.patch"
git -C "$WORK/u-boot" apply "$BUNDLE/uboot.patch"
git -C "$WORK/u-boot" diff --check

make -C "$WORK/tf-a" CROSS_COMPILE=aarch64-linux-gnu- PLAT=px30 -j4 bl31
BL31="$WORK/tf-a/build/px30/release/bl31/bl31.elf"
mkdir "$WORK/build"
make -C "$WORK/u-boot" O="$WORK/build" CROSS_COMPILE=aarch64-linux-gnu- rppocket_defconfig
cmp "$BUNDLE/build.config" "$WORK/build/.config"
env -u ROCKCHIP_TPL BL31="$BL31" make -C "$WORK/u-boot" O="$WORK/build" CROSS_COMPILE=aarch64-linux-gnu- -j4
cmp "$BUNDLE/build.config" "$WORK/build/.config"
"$WORK/build/tools/dumpimage" -l "$WORK/build/u-boot.itb"
sha256sum "$BL31" "$WORK/build/u-boot-rockchip.bin"
echo "$WORK"
)
```

If configuration differs, stop and investigate the toolchain and Kconfig output. The FIT should contain one RPP configuration, two BL31 segments and main U-Boot. CONFIG_TPL, CONFIG_SPL and CONFIG_SPL_ATF are enabled; CONFIG_ROCKCHIP_EXTERNAL_TPL and CONFIG_ROCKCHIP_SPI_IMAGE are disabled. The reference build emitted only a missing optional tee-os warning in the blob-warning check; no TEE is required for this experiment. Verify all firmware inputs and investigate any unexpected warning before deployment. The original build used the generated defconfig and compiled BL31 directly, not stock binaries. Exact build metadata and environment were not fully captured.

## Physical acceptance

The RPP test build produced the following recorded artifacts:

| Artifact | SHA-256 |
| --- | --- |
| bl31.elf | 8bf5811b26fddd6e9c424138e94277dbc73264121a15d2d6fb5f554c475c843c |
| u-boot-rockchip.bin | f304b4a3710b7c526ec72aaae474069cf2d27eb0a076352c3493b72de1f0b7f8 |
| zero-padded installed bootloader region (excluding first 32 KiB) | 15881db3f9aa2ea60e5901d487a3a84ebe4dca27582924f270f30dc0b6fe5eab |

The FIT contained U-Boot (563816 bytes at 0x800000), BL31 segments (102526 bytes at 0x40000 and 112 bytes at 0xff020000), and one RPP DTB (46736 bytes). The combined image starts at sector 64; FIT offset 0x7f8000 places FIT at physical byte 0x800000. The SD card's existing first partition starts at sector 32768.

The existing first 16 MiB of Green's card was backed up and verified. The new combined image was padded to 16744448 bytes, clearing the entire old bootloader region between byte 32768 and the first partition. Readback compared equal before boot. The existing stock Extlinux configuration was copied to extlinux/extlinux.conf and verified. The original stock Linux kernel, Linux DTB, partitions, and userspace were retained as diagnostic controls. A duplicate configuration command overwrote the saved original extlinux.conf backup; the full boot-region recovery file is unaffected.

Green initially did not respond to ping, then replied and accepted SSH. Linux reported uptime about one minute, kernel 4.4.189 and the expected boot/disk UUID command line. /flash was mounted read-only from mmcblk0p1, /storage from mmcblk0p2, and ROM/update paths from mmcblk0p3. The running device's SHA-256 of sectors 64 through 32767 matched the padded source-built image exactly (hash above).

| Observation | Legacy initialization | Open boot v1 |
| --- | --- | --- |
| OS_REG2 | 0x000062B1 | 0x10006281 |
| OS_REG3 | 0x20000001 | 0x20000001 |
| MemTotal | 948892 KiB | 948896 KiB |

The active single-rank DDR3 geometry is consistent between the two; the flag and unused second-rank fields differ. The 4 KiB difference in Linux usable RAM is not evidence of a performance gain. The verified installed image and Linux handoff establish that the three binary early firmware dependencies have been replaced for this test.

## Scope and next work

- This is one successful boot on Green, not a production qualification. Blue and Purple were not used.
- No main U-Boot video/boot logo support, charging mode or low-battery/fault behavior is established. The minimal port is not safe to treat as a finished consumer bootloader.
- The stock Linux payload and stock-derived partition/filesystem layout are still present. No claim of an entirely source-built operating system or open peripheral firmware is made.
- Audit inherited configuration and firmware dependencies, verify licenses and attribution, preserve the exact known-good baseline, and conduct clean build and repeated physical testing.
- Port display and power/charging behavior using the legacy investigation as evidence. Then construct an independent boot medium without stock-image extraction.

## Independent clean-build validation — December 14, 2026

- Fresh upstream checkouts matched pinned revisions.
- Published patch and configuration verified.
- BL31 and complete U-Boot compilation passed.
- FIT component sizes and load addresses matched.
- Green booted Linux 4.4.189 successfully.
- Installed bootloader checksum verified through SSH.
- Blue and Purple remained untouched.

Clean-build artifact SHA-256:

- BL31: fcc8ba95d287605989f220dea093cfdbda80ca1c8c6a6dbe7d848485c15f73c8
- Combined: 91151a712d35cc106d277706d767f7bf8b3c026a9d3ea2c99ceeb2af3d553311
- Padded: 1abad65fa2e36bf28dbcd65599f0c2f9f8d5103cd59a15f6e62964f08f73729b

Functional reproducibility demonstrated for normal boot.
Binary reproducibility and extended reliability remain outstanding.
