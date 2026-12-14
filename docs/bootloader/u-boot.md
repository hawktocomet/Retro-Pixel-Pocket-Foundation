# U-Boot — source compilation and Rockchip container assembly

**Components:** UBOOT-001, UBOOT-DTB-001, UBOOT-IMG-001  
**Milestone:** 3 — source-built candidate U-Boot, exact stock embedded DTB reproduction, verified independent container packager  
**Investigation:** 2026-12-13 local / 2026-12-14 UTC  
**Status:** Offline build and packaging verified on the owner's Arch Linux laptop. No hardware boot test or clean-build reproducibility test yet.

## 1. Purpose and scope

U-Boot (BL33 in the working model of this boot chain) prepares to launch Linux. It has its own drivers, command interpreter, storage and filesystem support, configuration and device tree. It loads the operating system and transfers control to it.

This chapter follows the [early boot reconstruction](https://github.com/hawktocomet/Retro-Pixel-Pocket-Foundation/blob/main/docs/bootloader/idbloader-assembly.md) and [trusted firmware reconstruction](https://github.com/hawktocomet/Retro-Pixel-Pocket-Foundation/blob/main/docs/bootloader/trusted-firmware.md).

The objective is a source-built, understood and eventually hardware-validated replacement, not necessarily a byte-identical copy of the vendor executable. The candidate below is not yet the final Foundation board configuration.

## 2. Examine the stock container

Reference: FunnyPlaying Retro Pixel Pocket V1.1.3 raw image, SHA-256:

    5239be9be3de5fe0cb41451de4ae478acb574f2e9e96420b3e956127e5504acd

Set IMG to the actual local path of that reference image. All reads in this chapter refer to the archived image, not a physical device.

The U-Boot region begins at sector 16384 (8 MiB), ends before sector 24576 (12 MiB), and contains four identical 1 MiB slots. Each slot has SHA-256:

    1c504e1fe759a2978e8a8a39412e91ed6573ef23cdede215353a56ca0347c1fa

The [Rockchip loaderimage source](https://github.com/rockchip-linux/u-boot/blob/next-dev/tools/rockchip/loaderimage.c) provides a format reference. The following is the observed version-zero header layout. All integers here are little-endian.

| Offset | Size | Meaning | Observed value |
| --- | ---: | --- | --- |
| 0x00 | 8 | Tag | LOADER followed by two spaces |
| 0x08 | 4 | Version | 0 |
| 0x0c | 4 | Reserved | 0 |
| 0x10 | 4 | Load address | 0x00200000 |
| 0x14 | 4 | Aligned payload size | 1021352 |
| 0x18 | 4 | Rockchip CRC32 | 0x8b4ac3c0 |
| 0x1c | 4 | Hash length | 32 |
| 0x20 | 32 | SHA-256 | bf9ccbaf771d725bc111c3d09f0d71a81e2b34387579a50fcceeb19ba280d828 |
| 0x40 | 4 | JS hash | 0xd007c355 |
| 0x44 | 1980 | Reserved zeros | all zero |
| 0x800 | 1021352 | Aligned payload | executable and DTB |
| 0xf9da8 | 25176 | Slot padding | all zero |

Decode the header:

```bash
python - "$IMG" <<'PY'
import sys, struct
with open(sys.argv[1], "rb") as f:
    f.seek(16384 * 512)
    h = f.read(2048)
tag, ver, reserved, addr, size, crc, n = struct.unpack_from("<8s6I", h)
print(tag, ver, reserved, hex(addr), size, hex(crc), n)
print("SHA:", h[32:32+n].hex())
print("JS:", hex(struct.unpack_from("<I", h, 64)[0]))
PY
```

The aligned stock payload SHA-256 is:

    31c8e2d5622aeccd297f257fb0d64c624401e81b9035077fa81f37d1a25942ee

### Integrity algorithms

Experiments independently confirmed:

- SHA-256 over aligned payload followed by little-endian 32-bit load address, aligned payload size and hash length (32).
- JS rolling hash over aligned payload, initial value 0x47c6a7e6, unsigned 32-bit arithmetic.
- Rockchip CRC over aligned payload, initial value zero, MSB-first polynomial 0x04c10db7, no final XOR.

The standard zlib CRC32 returned 0x83b1f3d0 and did **not** match. Testing the different polynomial and bit order described by the [Rockchip CRC implementation](https://github.com/rockchip-linux/rkdeveloptool/blob/master/crc.cpp) produced the exact stored value 0x8b4ac3c0. These reference links are branch-relative, not historical pinned revisions; the exact binary comparison in section 7 independently validates the observed format.

Integrity fields are not cryptographic signatures or proof of hardware secure boot.

## 3. Identify executable ancestry and embedded device tree

```bash
dd if="$IMG" bs=512 skip=16384 count=2048 status=none |
strings -t x |
grep -Ei 'U-Boot 20|GNU ld|rppocket|odroid|dtb_uboot|adc0|dtb in fat' |
head -35
```

Observed strings include:

- U-Boot 2017.09 (Dec 02 2025 - 10:36:26 +0800)
- GNU ld (GNU Binutils) 2.41
- board=odroidgoa and board_name=odroidgoa
- odroid_display_status, odroid_wait_pwrkey
- ODROID GO Advanced HW Test
- fatload mmc 1:1 ${fdt_addr_r} ${dtb_uboot}
- dtb in fat fs fail, try dtb in spi flash
- rppocket-uboot.dtb and rk3326-rppocket_v6_0-linux.dtb

A scan for the big-endian DTB magic 0xd00dfeed at four-byte-aligned offsets found a valid candidate at slot-relative offset 0xf8638, size 5999 bytes. It ends one byte before the end of the declared aligned payload.

```bash
UBOOT_DTB=$(mktemp)
dd if="$IMG" of="$UBOOT_DTB" bs=1 \
skip=$((16384*512+0xf8638)) count=5999 status=none
file "$UBOOT_DTB"
sha256sum "$UBOOT_DTB"
fdtget -t s "$UBOOT_DTB" / model
fdtget -t s "$UBOOT_DTB" / compatible
fdtget -l "$UBOOT_DTB" /
```

Observed DTB version 17, size 5999, structure block 5220 bytes, string block 723 bytes.

    SHA-256: 25856b3a6f54d34c06aaad3c4daba3a845f728f79e199698fb9a3d0cd9e896ef

The stock FAT boot partition was mounted read-only at /mnt/rpp-stock-boot during the investigation. Comparing the three DTBs gives:

| DTB | Bytes | Model | Compatible |
| --- | ---: | --- | --- |
| Embedded | 5999 | Rockchip RK3326 RG351 Series | rockchip,rg351mp; rockchip,rk3326 |
| rppocket-uboot.dtb | 58776 | RG351MP for linux based on Rockchip rk3326 | rockchip,rk3326-rg351mp-linux; rockchip,rk3326 |
| rk3326-rppocket_v6_0-linux.dtb | 89465 | Anbernic RG351MP | rockchip,rk3326-rg351mp-linux; rockchip,rk3326 |

The identifiers suggest related ODROID-GO Advance and RG351 board support, but do not establish the exact development history or hardware equivalence. The external device trees can contain significant board-specific changes despite their inherited model strings.

## 4. Locate and understand public candidate source

Public candidate: [AmberELEC/uboot_rg351](https://github.com/AmberELEC/uboot_rg351), forked from Tony Jih's RG351 U-Boot tree.

Pinned revision:

    cc3640ed903c6ee62398da9f021ff9b2fed65b30

Commit date: 2026-09-20 23:19:03 +0200; subject: uboot: remove unreliable RG35 detection.

This revision is newer than the stock build, so it cannot simply be claimed to be the vendor's original source revision. It is a candidate for a functional replacement. The Makefile identifies version 2017.09 and carries GPL-2.0+ licensing metadata. A complete licensing and dependency audit remains open.

For reproduction, use a clean checkout of the pinned revision. The original experiment used a shallow clone of the then-current default branch and confirmed the above revision. The following pins it explicitly rather than depending on the moving branch:

```bash
UBOOT_SRC="$HOME/Projects/Retro-Pixel-Pocket/Build-Workspace/uboot_rg351"
mkdir -p "$UBOOT_SRC"
git -C "$UBOOT_SRC" init
git -C "$UBOOT_SRC" remote add origin https://github.com/AmberELEC/uboot_rg351.git
git -C "$UBOOT_SRC" fetch --depth 1 origin cc3640ed903c6ee62398da9f021ff9b2fed65b30
git -C "$UBOOT_SRC" checkout --detach FETCH_HEAD
git -C "$UBOOT_SRC" rev-parse HEAD
```

These setup commands are intended for a new directory, not the existing patched checkout.

### Hardware detection and dynamic device tree loading

The candidate [cmd/hwrev.c](https://github.com/AmberELEC/uboot_rg351/blob/cc3640ed903c6ee62398da9f021ff9b2fed65b30/cmd/hwrev.c) reads SAR ADC channels 0 and 2. ADC readings can distinguish boards using different resistor configurations.

| Channel 0 (exclusive bounds) | Additional condition | Model |
| --- | --- | --- |
| 146–186 | — | RG351MP |
| 494–534 | Channel 2 strictly between 600 and 1100 | D007 |
| 494–534 | Otherwise | RG351V |
| 655–695 | — | RG351P |
| 1000–1050 | — | XU10 |
| Unmatched successful ADC readings | — | RG351MP fallback |

An ADC read failure instead returns failure. Actual Retro Pixel Pocket identification values and vendor-specific changes have not been measured.

The command sets hwrev, dtb_uboot and dtb_kernel environment variables. In the candidate [arch/arm/mach-rockchip/board.c](https://github.com/AmberELEC/uboot_rg351/blob/cc3640ed903c6ee62398da9f021ff9b2fed65b30/arch/arm/mach-rockchip/board.c), board_init calls init_kernel_dtb when CONFIG_USING_KERNEL_DTB is enabled. The latter:

1. Checks the hardware revision and adjusts SPI layout.
2. Attempts to load the external U-Boot DTB from FAT partition mmc 1:1 to fdt_addr_r and check its header.
3. On failure, conditionally attempts SPI flash recovery, then Rockchip resource storage if necessary.
4. Applies phandle fixups, builds a live device tree, scans the tree with the driver model and updates the global FDT pointer.
5. Reserves the described reserved-memory regions.

The subsequent initialization includes clocks, boot-on regulators, I/O domains, CPU clock and DVFS (where configured). This makes removing the external tree prematurely unsafe from a compatibility standpoint. The matching stock strings strongly support shared source ancestry, but the exact vendor implementation and execution have not been traced.

The stock boot.ini separately selects an extlinux configuration for XU10, D007 or Retro Pixel Pocket; the latter loads KERNEL and rk3326-rppocket_v6_0-linux.dtb. This is distinct from U-Boot loading a tree for its own device model.

### Board configuration

Candidate configs/odroidgoa_defconfig selects ARM64, ARCH_ROCKCHIP, ROCKCHIP_RK3326, TARGET_ODROIDGOA, USING_KERNEL_DTB, OF_CONTROL, OF_LIVE and OF_SEPARATE. DEFAULT_DEVICE_TREE is odroidgoa.

The [odroidgoa.dts](https://github.com/AmberELEC/uboot_rg351/blob/cc3640ed903c6ee62398da9f021ff9b2fed65b30/arch/arm/dts/odroidgoa.dts) includes px30.dtsi, px30-u-boot.dtsi and input bindings. It contains the exact embedded model and compatible strings, along with board-specific nodes including PWM backlight and RK817 PMIC. The full tree differs from the small tree appended to the executable, as proven in section 6.

## 5. Build the candidate with a modern toolchain

Observed tools on the Arch host:

| Tool | Version |
| --- | --- |
| aarch64-linux-gnu-gcc | 16.2.0 |
| aarch64-linux-gnu-ld | GNU Binutils 2.47 |
| Native gcc | 16.2.1 20260810 |
| make | 4.4.1 |
| System dtc | 1.8.1 |

The source's make.sh refers to Linaro GCC 6.3.1 and performs additional firmware packaging. We deliberately invoke Make directly for only u-boot.bin, separating compilation from packaging. The observed system DTC version does not prove it is the exact compiler used internally by this build; the tree has its own build rules and host utilities.

```bash
UBOOT_BUILD=$(mktemp -d "$(dirname "$UBOOT_SRC")/uboot-build.XXXXXX")
make -C "$UBOOT_SRC" O="$UBOOT_BUILD" \
CROSS_COMPILE=aarch64-linux-gnu- odroidgoa_defconfig \
>"$UBOOT_BUILD/configure.log" 2>&1
tail -15 "$UBOOT_BUILD/configure.log"
grep -E '^CONFIG_(ARM64|ROCKCHIP_RK3326|USING_KERNEL_DTB|DEFAULT_DEVICE_TREE|TARGET_ODROIDGOA)=' \
"$UBOOT_BUILD/.config"
```

Configuration succeeded with a native GCC dangling-pointer warning in scripts/kconfig/symbol.c. This warning was not fixed or proven harmless.

### Failed first build — COMPAT-001 and COMPAT-002

```bash
make -C "$UBOOT_SRC" O="$UBOOT_BUILD" \
CROSS_COMPILE=aarch64-linux-gnu- -j4 u-boot.bin \
>"$UBOOT_BUILD/build.log" 2>&1
```

Exit status 2. The global -Werror policy turned two warnings into failures:

- include/linux/compiler-gcc.h:199: unreachable macro redefined; GCC's stddef.h supplies the C23 macro.
- cmd/gpt.c:386: offset set but not used.

GCC switched to GNU C23 by default starting with GCC 15 ([porting notes](https://gcc.gnu.org/gcc-15/porting_to.html)). Select GNU C11 explicitly and retain the unused-but-set-variable warning without making it fatal.

The candidate Makefile appends KCFLAGS to KBUILD_CFLAGS. Retry:

```bash
make -C "$UBOOT_SRC" O="$UBOOT_BUILD" \
CROSS_COMPILE=aarch64-linux-gnu- \
KCFLAGS="-std=gnu11 -Wno-error=unused-but-set-variable" \
-j4 u-boot.bin >"$UBOOT_BUILD/build2.log" 2>&1
```

The original errors did not recur in the error report. The build then failed while linking lib/efi_loader/helloworld.so.

### COMPAT-003 — duplicate EFI linker script

Binutils reported that arch/arm/lib/elf_aarch64_efi.lds appeared multiple times. A verbose retry (same flags, V=1 -j1) showed that the linker received the script through both -T and a positional argument expanded from Make's prerequisite list ($^).

Keep the dependency so changing the script triggers a rebuild, but filter it out of the positional arguments. This is a build-rule correction, not an intended change to firmware behavior; EFI remains enabled.

Observed one-line patch:

```diff
--- a/scripts/Makefile.lib
+++ b/scripts/Makefile.lib
@@ -388,7 +388,7 @@ $(obj)/%.efi: $(obj)/%.so
 
 quiet_cmd_efi_ld = LD      $@
 cmd_efi_ld = $(LD) -nostdlib -znocombreloc -T $(EFI_LDS_PATH) -shared \
-               -Bsymbolic $^ -o $@
+               -Bsymbolic $(filter-out $(EFI_LDS_PATH),$^) -o $@
 
 EFI_LDS_PATH = $(srctree)/arch/$(ARCH)/lib/$(EFI_LDS)
 
```

The exact command used on the checkout:

```bash
sed -i 's/-Bsymbolic \$\^ -o \$@/-Bsymbolic $(filter-out $(EFI_LDS_PATH),$^) -o $@/' \
"$UBOOT_SRC/scripts/Makefile.lib"
git -C "$UBOOT_SRC" diff -- scripts/Makefile.lib
```

### Successful build

```bash
make -C "$UBOOT_SRC" O="$UBOOT_BUILD" \
CROSS_COMPILE=aarch64-linux-gnu- \
KCFLAGS="-std=gnu11 -Wno-error=unused-but-set-variable" \
-j4 u-boot.bin >"$UBOOT_BUILD/build4.log" 2>&1
echo "Build exit status: $?"
tail -15 "$UBOOT_BUILD/build4.log"
grep -nE 'error:|fatal error:|undefined reference' "$UBOOT_BUILD/build4.log" | head -10
```

Observed exit status 0; no lines matched the error search. The final steps included DTC, FDTGREP, CAT u-boot-dtb.bin and COPY u-boot.bin.

This was a successful incremental build following the failed attempts, not a separately verified clean build. Exact host package versions beyond the listed tools, complete dependency inventory, build timestamp/environment controls and a second-build comparison are still needed for reproducibility.

## 6. Verify executable and reproduce the stock embedded DTB

```bash
file "$UBOOT_BUILD/u-boot"
aarch64-linux-gnu-readelf -h "$UBOOT_BUILD/u-boot" |
grep -E 'Class:|Data:|Type:|Machine:|Entry point'
find "$UBOOT_BUILD" -maxdepth 1 -type f -name 'u-boot*' -printf '%f %s bytes\n' | sort
sha256sum "$UBOOT_BUILD/u-boot.bin"
```

Observed ELF: 64-bit little-endian AArch64 EXEC, statically linked, with debug information, not stripped. Entry point 0x200000 matches the stock container load address.

| Artifact | Bytes | Purpose |
| --- | ---: | --- |
| u-boot | 6813264 | ELF with debugging and symbols |
| u-boot.bin | 1015375 | Raw executable with appended DTB |
| u-boot-dtb.bin | 1015375 | Executable and DTB |
| u-boot-nodtb.bin | 1009376 | Raw executable without DTB |
| u-boot.cfg | 15580 | Generated configuration definitions |
| u-boot.lds | 1304 | Generated linker script |
| u-boot.map | 935864 | Linker memory map |
| dts/dt.dtb | 54045 | Full device tree |
| dts/dt-spl.dtb | 5999 | Reduced device tree |
| dts/dt-tpl.dtb | 5939 | TPL-filtered tree |

Observed raw binary SHA-256 (reference record of this build, not a fixed output requirement for future builds):

    bc4abf4892b5ea822c6c68cfb67244a219a2ca98b912e6d380184a33d82a91ff

The main U-Boot binary is 5999 bytes larger than the no-DTB binary. The Makefile contains conditional rules that append dt-spl.dtb or dt.dtb; the observed build chose the reduced tree. The dts/Makefile uses fdtgrep with early-boot properties such as u-boot,dm-pre-reloc and u-boot,dm-spl. The exact flag selection can be examined in the pinned source.

```bash
tail -c 5999 "$UBOOT_BUILD/u-boot.bin" |
cmp "$UBOOT_BUILD/dts/dt-spl.dtb" - &&
echo "EMBEDDED DTB VERIFIED"

sha256sum "$UBOOT_DTB" "$UBOOT_BUILD/dts/dt-spl.dtb"
cmp "$UBOOT_DTB" "$UBOOT_BUILD/dts/dt-spl.dtb" &&
echo "STOCK DTB EXACT MATCH"
```

Both comparisons passed. Both DTBs have SHA-256:

    25856b3a6f54d34c06aaad3c4daba3a845f728f79e199698fb9a3d0cd9e896ef

This is a genuine source-built byte-identical reproduction of the embedded stock device tree. It is **not** proof that the entire U-Boot executable or either external DTB has been reproduced from the vendor source.

## 7. Independently package the raw executable

The following is the tested Python packager and verification procedure. Python 3 standard library only; no Rockchip packaging executable. The optional reference comparison in this experiment uses the stock payload to test the packaging algorithm, then packages our independently compiled binary. The stock reference is not an input to the source-built image itself.

```bash
python - "$IMG" "$UBOOT_BUILD" <<'PY'
import sys, struct, hashlib
from pathlib import Path

def pack(payload):
    payload += bytes((-len(payload)) % 4)
    addr = 0x200000
    size = len(payload)

    crc = 0
    js = 0x47C6A7E6

    for b in payload:
        crc ^= b << 24
        for _ in range(8):
            crc = ((crc << 1) ^ (0x04c10db7 if crc & 0x80000000 else 0)) & 0xffffffff
        js = (js ^ ((js << 5) + b + (js >> 2))) & 0xffffffff

    sha = hashlib.sha256(
        payload + struct.pack("<3I", addr, size, 32)
    ).digest()

    header = bytearray(2048)
    struct.pack_into("<8s6I32sI", header, 0,
                     b"LOADER  ", 0, 0, addr,
                     size, crc, 32, sha, js)

    slot = bytes(header) + payload
    assert len(slot) <= 1048576
    slot = slot.ljust(1048576, b"\0")
    return slot * 4

# Verify packaging against stock.
with open(sys.argv[1], "rb") as f:
    f.seek(16384 * 512)
    stock = f.read(4194304)

size = struct.unpack_from("<I", stock, 20)[0]
assert pack(stock[2048:2048+size]) == stock
print("STOCK PACKAGING EXACT MATCH")

# Package our independently compiled executable.
build = Path(sys.argv[2])
image = pack((build / "u-boot.bin").read_bytes())
(build / "uboot.img").write_bytes(image)

print("Source-built image size:", len(image))
print("SHA-256:", hashlib.sha256(image).hexdigest())
PY
```

Observed:

```text
STOCK PACKAGING EXACT MATCH
Source-built image size: 4194304
SHA-256: 2c514681b77b05689499ac8f5f5156f9abc008d692dd5e035ae83b3f6c12b1cb
```

To build without the archived stock image, keep the pack function and the final source-built packaging block, omit the reference verification block and supply the output directory directly. The tested combined script above intentionally includes reference validation; a standalone CLI has not yet been added.

The raw source-built binary requires one zero alignment byte. Each generated slot contains the 2048-byte header, 1015376-byte aligned payload and 31152 zero padding bytes. Four identical slots produce a 4 MiB image. The original layout is retained; the loader's actual fallback behavior has not been tested.

## 8. Component register and outstanding work

| Component | Evidence | Status |
| --- | --- | --- |
| UBOOT-001 stock executable | 2017.09, build 2025-12-02, stock payload hash recorded | Exact source revision unresolved |
| UBOOT-001 replacement candidate | AmberELEC pinned revision, two compiler flags, one Makefile compatibility patch | Source compilation verified |
| UBOOT-DTB-001 | Candidate dt-spl.dtb matches all 5999 embedded stock bytes | Source reproduction verified |
| UBOOT-IMG-001 packager | Exact 4 MiB stock container reproduction using stock payload as test input | Verified |
| UBOOT-IMG-001 candidate artifact | 4194304 bytes, SHA-256 2c514681b77b05689499ac8f5f5156f9abc008d692dd5e035ae83b3f6c12b1cb | Generated, not boot-tested |

Remaining work:

- Record complete build dependencies, consolidate the compatibility patch into an independently applicable patch file, and perform a clean build with a pinned toolchain and controlled build metadata.
- Trace and reproduce or replace the two external Retro Pixel Pocket DTBs from source; determine which board-specific changes are required.
- Assess source-build alternatives and licensing for earlier boot firmware. U-Boot source compilation does not make the whole boot chain source-reproducible.
- Establish a minimal bootable test system and test the candidate only on Green, using a separate development SD card and a preserved stock reference. The current candidate does not select rppocket-uboot.dtb by name in the inspected hwrev implementation; it must not be treated as a drop-in replacement without resolving the board configuration.
- Evaluate whether upstream/mainline U-Boot can eventually replace the legacy vendor-derived implementation.
- Investigate the rest of the operating system.

No physical card or console was modified. Blue and Purple remain frozen. No firmware executables are committed in this document.
