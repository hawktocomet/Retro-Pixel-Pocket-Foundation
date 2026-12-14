# Chapter 1.8 — RPP board selection and U-Boot build integration

Status: integrated incremental build verified on 2026-12-14 (experiments 215–233). Hardware validation pending.

## 1. Purpose

The earlier chapters reconstructed the external RPP device tree and implemented the RPP-specific panel driver. The public U-Boot candidate still selected device trees for other handhelds. This chapter resolves that mismatch without changing the stock boot architecture.

References:

- [U-Boot baseline](u-boot.md)
- [External device tree](external-device-tree.md)
- [Panel implementation](panel-implementation.md)
- [Board integration patch](../../sources/u-boot/patches/rpp-board-integration.patch)

The source baseline remains [AmberELEC/uboot_rg351 at cc3640ed903c6ee62398da9f021ff9b2fed65b30](https://github.com/AmberELEC/uboot_rg351/tree/cc3640ed903c6ee62398da9f021ff9b2fed65b30).

## 2. Stock executable evidence

The stock U-Boot payload was inspected offline with strings and aarch64-linux-gnu-objdump (raw AArch64 binary, load address 0x200000). Payload SHA-256: 31c8e2d5622aeccd297f257fb0d64c624401e81b9035077fa81f37d1a25942ee.

The public hwrev command reads SAR ADC channels 0 and 2 and classifies multiple boards using numeric ranges. The stock function at 0x21b420 instead has one ADC-like call, checks its result and assigns fixed values on success. The table records the observed evidence; function names for stripped stock code are inferred from arguments and surrounding behavior.

| Payload offset | Loaded address | String |
| --- | --- | --- |
| 0xb50df | 0x2b50df | hwrev |
| 0xb50e5 | 0x2b50e5 | rg351mp |
| 0xc01b3 | 0x2c01b3 | board hw rev failed |
| 0xc01c8 | 0x2c01c8 | rppocket-uboot.dtb |
| 0xc01db | 0x2c01db | dtb_uboot |
| 0xc01e5 | 0x2c01e5 | rk3326-rppocket_v6_0-linux.dtb |
| 0xc0204 | 0x2c0204 | dtb_kernel |
| 0xc4a53 | 0x2c4a53 | saradc |

The last string was confirmed by direct byte reading because the initial strings search did not report its starting offset.

Disassembly evidence:

- 0x21b420–0x21b43c: prepares arguments saradc, channel 0 and a stack output pointer; calls 0x23d2a0.
- 0x21b440–0x21b460: branches on success; otherwise prints board hw rev failed and returns 1.
- 0x21b464–0x21b4a4: three calls to probable env_set (0x21bd24), assigning hwrev=rg351mp, dtb_uboot=rppocket-uboot.dtb and dtb_kernel=rk3326-rppocket_v6_0-linux.dtb.
- 0x21b4a8–0x21b4d0: prints ADC reading and model, returns the saved success status.

No ADC range comparison or second ADC read appears in this function. The actual RPP ADC reading remains unmeasured.

The candidate's arch/arm/mach-rockchip/board.c uses hwrev to select SPI storage offsets, and board/rockchip/odroidgoa/odroidgoa.c uses it in get_rg351_rev. The display subsystem and factory test command also reference hwrev. Retaining rg351mp preserves the existing selection of those paths; it does not prove that the RPP is electrically identical to the RG351MP or that all inherited behavior is appropriate.

## 3. Implementation

The exported patch changes only cmd/hwrev.c and arch/arm/dts/Makefile (11 added lines, 46 removed lines). The copyright and SPDX notices remain intact.

The hwrev command retains the channel 0 read and failure return, removes channel 2 and multi-board range checks, and sets the three fixed environment variables on success. This is deliberately a dedicated RPP build, not a multi-device firmware. No new ADC thresholds are invented.

The Makefile adds rppocket-uboot.dtb to the Rockchip DTB list. The already-published reconstructed DTS is copied into arch/arm/dts/ separately; it is not contained in the integration patch.

The reduced embedded DTB remains unchanged. The RPP external U-Boot DTB remains a separate file intended for the FAT boot partition, loaded by the existing init_kernel_dtb flow. The Linux DTB filename is selected but its independent source reconstruction is outside this chapter.

Inherited limitations: board_check_hwrev ignores the hwrev command return value; board_set_spilayout assumes a usable hwrev string. The env_set calls also ignore their results. We intentionally did not change these paths. The exact purpose of retaining the ADC read is unresolved; preserving stock behavior is the initial compatibility decision.

## 4. Reproduce the integrated build

Use a new checkout and the observed toolchain described in [u-boot.md](u-boot.md), sections 4–5. Apply the documented COMPAT-003 EFI linker-script correction and the [Chapter 1.7 panel patch](panel-implementation.md). Do not reapply patches to an already modified checkout.

Obtain the board patch and DTS from pinned Foundation revisions. Set UBOOT_SRC to the pinned public source checkout.

```bash
WORK=$(mktemp -d)
curl -fL https://raw.githubusercontent.com/hawktocomet/Retro-Pixel-Pocket-Foundation/ab178794a7e7fb13dbf169ff3a43d3568ad532fd/sources/u-boot/patches/rpp-board-integration.patch -o "$WORK/rpp-board-integration.patch"
curl -fL https://raw.githubusercontent.com/hawktocomet/Retro-Pixel-Pocket-Foundation/f0b7288a806590782bcf8c7c8ff67b9852ef90c6/sources/u-boot/rppocket-uboot.dts -o "$WORK/rppocket-uboot.dts"
echo "04b07def6fe9ea21c931ad41b85d796b4e50aff1aa4ec697ceccbd8a676cd472  $WORK/rpp-board-integration.patch" | sha256sum -c -
echo "7efc99ac43e481c1c8437bc94ed87fcabdf80ab25df471cb8ffa5f84e6925e32  $WORK/rppocket-uboot.dts" | sha256sum -c -
```

Both checksum commands must succeed before proceeding. The DTS checksum is the measured local source fingerprint from experiment 227; the published DTS download has not yet been independently used in a fresh integrated build.

```bash
git -C "$UBOOT_SRC" apply --check "$WORK/rpp-board-integration.patch" &&
git -C "$UBOOT_SRC" apply "$WORK/rpp-board-integration.patch" &&
cp "$WORK/rppocket-uboot.dts" "$UBOOT_SRC/arch/arm/dts/"
git -C "$UBOOT_SRC" diff --check

UBOOT_BUILD=$(mktemp -d "$(dirname "$UBOOT_SRC")/uboot-build.XXXXXX")
make -C "$UBOOT_SRC" O="$UBOOT_BUILD" CROSS_COMPILE=aarch64-linux-gnu- odroidgoa_defconfig
make -C "$UBOOT_SRC" O="$UBOOT_BUILD" \
CROSS_COMPILE=aarch64-linux-gnu- \
KCFLAGS="-std=gnu11 -Wno-error=unused-but-set-variable" \
-j4 u-boot.bin dtbs >"$UBOOT_BUILD/build.log" 2>&1
echo "Build exit status: $?"
tail -10 "$UBOOT_BUILD/build.log"
```

Stop on a failed build. This is a consolidated clean-checkout recipe, not a separately executed clean build. The actual chapter used the previous incremental build directory.

Verify the resulting filenames and artifacts:

```bash
strings "$UBOOT_BUILD/u-boot.bin" |
grep -E '^rppocket-uboot.dtb$|^rk3326-rppocket_v6_0-linux.dtb$'
sha256sum "$UBOOT_BUILD/u-boot.bin" \
"$UBOOT_BUILD/dts/dt-spl.dtb" \
"$UBOOT_BUILD/arch/arm/dts/rppocket-uboot.dtb"
stat -c '%n %s bytes' "$UBOOT_BUILD/u-boot.bin"
```

## 5. Observed results

Experiments 226, 230 and 232 each returned build exit status 0. Experiment 228 found both RPP filenames in the compiled executable. Experiment 231 confirmed that the external DTB generated by the native U-Boot build system exactly matched the independently compiled reconstruction from Chapter 1.6. Experiment 232 confirmed that the reduced embedded DTB retained its stock SHA-256.

| Artifact | Bytes | SHA-256 |
| --- | ---: | --- |
| Integrated u-boot.bin | 1017103 | 6aa81bddf7b85811e448ae20957292147583ea8c1759d516c09c69dff20b4c17 |
| Embedded dt-spl.dtb | 5999 | 25856b3a6f54d34c06aaad3c4daba3a845f728f79e199698fb9a3d0cd9e896ef |
| External rppocket-uboot.dtb | 58776 | 9034973d2e5060201bd542c445131edddcf5e575b1dad1a2e207651f725ad6f3 |
| Board integration patch | — | 04b07def6fe9ea21c931ad41b85d796b4e50aff1aa4ec697ceccbd8a676cd472 |

The embedded DTB matches stock byte-for-byte. The external DTB matches our reconstruction byte-for-byte, not the original vendor binary (the structural comparison is documented separately). The integrated executable is not byte-identical to stock. Its recorded hash is not a guaranteed future build hash because build metadata is not yet controlled.

The uploaded integration patch was independently hashed, parsed and reviewed. Its Git blob SHA-1 is 9b11ca398a76e876bd923f968aa5e11662200ab4. The published file was read back and matched that blob ID. Publication commit: ab178794a7e7fb13dbf169ff3a43d3568ad532fd.

The integrated binary is 448 bytes smaller than the Chapter 1.7 panel candidate. Its four-byte aligned length is 1017104 bytes; with the 2048-byte LOADER header it leaves 29424 bytes within a 1048576-byte slot. The integrated binary has not yet been packaged. The linker still warns of an RWX LOAD segment.

## 6. Next work

Chapter 1.9 will assemble the complete candidate bootloader chain offline, using the reconstructed IDB loader, trusted firmware, integrated U-Boot and external DTB. The early DDR, miniloader and trusted firmware components still depend on pinned public binary inputs; the entire chain is not source-only.

Clean-build verification, packaging, safe development image construction and hardware validation remain outstanding. No device or physical card was modified. Green is the only eventual hardware test target, subject to explicit authorization; Blue and Purple remain frozen.
