# Reconstructing the Rockchip early boot image

**Component:** IDBLOADER-001  
**Milestone:** 1 — Byte-identical reconstruction of the declared stock early boot region  
**Investigation date:** 2026-12-13 local / 2026-12-14 UTC  
**Status:** Assembly and offline byte comparison verified; source-only build, licensing, other reserved disk regions and physical validation remain unresolved.

## Purpose

This chapter follows [DDR initialization](https://github.com/hawktocomet/Retro-Pixel-Pocket-Foundation/blob/main/docs/bootloader/ddr-initialization.md) and [miniloader identification](https://github.com/hawktocomet/Retro-Pixel-Pocket-Foundation/blob/main/docs/bootloader/miniloader.md).

The RK3326 Boot ROM expects boot information in a particular on-disk format, rather than opening an ordinary named file on a mounted filesystem. An early boot image packages initialization and subsequent loader code according to that format. We use the conventional name idbloader.img for this artifact.

Our goal here is to generate the entire header-derived stock region independently. The archived FunnyPlaying image serves only as a reference for verification, not as an assembly input.

Compilation translates source into executable code. Linking combines compiled code. Packaging arranges binaries and metadata into a required format. Flashing writes an image onto storage. This investigation demonstrates packaging, not compilation of either firmware payload or flashing.

## 1. Layout and header verification

The reference image is FunnyPlaying Retro Pixel Pocket V1.1.3, with SHA-256:

```text
5239be9be3de5fe0cb41451de4ae478acb574f2e9e96420b3e956127e5504acd
```

The previous investigations decoded the first 512-byte header sector at SD sector 64 and identified the DDR and miniloader payloads. The decoded legacy header fields include the signature 0x0ff0aa55, disable-RC4 flag 1, initialization offset 4 sectors, initialization size 20 sectors and combined payload size 1044 sectors. The flag pertains to payload encoding; the header itself is RC4-encoded.

The unexamined three sectors after the encoded header were checked with the following read-only experiment (set IMG to the archived reference path):

```bash
python - "$IMG" <<'PY'
import sys
with open(sys.argv[1], "rb") as f:
    f.seek(65 * 512)
    data = f.read(1536)
print("Region size:", len(data))
print("Nonzero bytes:", sum(b != 0 for b in data))
print("All zero:", data == bytes(1536))
PY
```

Observed:

```text
Region size: 1536
Nonzero bytes: 0
All zero: True
```

The entire declared region is now accounted for:

| Image-relative offset | Absolute SD byte offset | Region | Length (bytes) |
| --- | --- | --- | ---: |
| 0x0000 | 0x8000 | Encoded header | 512 |
| 0x0200 | 0x8200 | Reserved zero bytes | 1536 |
| 0x0800 | 0x8800 | DDR initialization | 10240 |
| 0x3000 | 0xb000 | Miniloader | 151124 |
| 0x27e54 | 0x2fe54 | Zero padding | 373164 |
| 0x83000 | 0x8b000 | End (exclusive) | — |

Total 536576 bytes (524 KiB), 1048 sectors beginning at sector 64. End sector exclusive is 1112. The complete 512 KiB miniloader allocation consists of the binary and padding. This size is a property of this observed stock layout, not a claim about every valid Rockchip image.

## 2. Host packaging tool

U-Boot mkimage is a host-side open-source packaging tool. The [U-Boot Rockchip guide](https://docs.u-boot.org/en/v2024.07/board/rockchip/rockchip.html) describes the legacy procedure using the rksd format and appending the miniloader.

A historical implementation of header generation can be read in [U-Boot 2021.01 rkcommon.c](https://sources.debian.org/src/u-boot/2021.01%2Bdfsg-5/tools/rkcommon.c). It explains the format, not necessarily the exact implementation of the modern installed tool.

On the Arch Linux x86-64 investigation host, mkimage was initially unavailable on PATH. The owner installed the official Arch package:

```bash
sudo pacman -S uboot-tools
mkimage -V
```

Observed package: uboot-tools-2026.07-2 (x86_64).
Observed tool output: mkimage version 2026.07.

The package version is recorded for reproducibility. Installing the package at a later date may select another version. The build of mkimage itself and the full host dependency environment have not been independently reproduced or pinned.

## 3. Reproduce the assembly without stock firmware

These commands consolidate the experiments performed on the owner’s Arch Linux host. They use Bash, curl, Python 3, mkimage, and coreutils. Use the recorded tool version when reproducing the experiment. No stock image is required for sections 3–5.

Create a temporary workspace:

```bash
WORK=$(mktemp -d /tmp/rpp-idbloader.XXXXXX)
echo "$WORK"
```

Download the pinned upstream DDR firmware:

```bash
curl -fsSL 'https://raw.githubusercontent.com/rockchip-linux/rkbin/a20a4c6a7be461eed68d73dafa707a3e9dce768f/bin/rk33/px30_ddr_333MHz_v1.15.bin' -o "$WORK/ddr.bin"
```

Apply the previously identified board-specific UART setting. The original word is 0x2016e360 (UART2, mux 0, 1500000 baud); the replacement word is 0x2101c200 (UART2, mux 1, 115200 baud). The stock-matching DDR digest is asserted before writing.

```bash
python - "$WORK/ddr.bin" <<'PY'
import sys, struct, hashlib
from pathlib import Path

p = Path(sys.argv[1])
b = bytearray(p.read_bytes())

assert len(b) == 10240
assert struct.unpack_from("<I", b, 0x2078)[0] == 0x2016e360

struct.pack_into("<I", b, 0x2078, (2 << 28) | (1 << 24) | 115200)

h = hashlib.sha256(b).hexdigest()
assert h == "5c1c67e1cf37c3b189461a9906c8e7ce5d6c0cac73b196abcf3bd2e47a70d455"

p.write_bytes(b)
print("DDR reconstruction verified:", h)
PY
```

Observed output:

```text
DDR reconstruction verified: 5c1c67e1cf37c3b189461a9906c8e7ce5d6c0cac73b196abcf3bd2e47a70d455
```

## 4. Generate the Rockchip header and DDR region

```bash
mkimage -n px30 -T rksd -d "$WORK/ddr.bin" "$WORK/idbloader.img"
wc -c "$WORK/idbloader.img"
```

- -n px30 selects the PX30 Rockchip image configuration.
- -T rksd selects the Rockchip SD/MMC image format.
- -d identifies the DDR input data.
- The final argument is the generated output file.

Although the target is RK3326, px30 is the packaging configuration chosen for this legacy header and DDR input. Its suitability here is established by the subsequent byte comparison; it does not imply PX30 and RK3326 firmware are universally interchangeable.

Observed:

```text
Image Type:   Rockchip RK33 (SD/MMC) boot image
Init Data Size: 10240 bytes
```

The output file was 12288 bytes: the 2048-byte header region plus 10240 bytes of DDR initialization.

The original investigation additionally compared this intermediate file with stock:

```bash
dd if="$IMG" bs=512 skip=64 count=24 status=none |
cmp "$WORK/idbloader.img" - && echo "EXACT MATCH"
```

Observed: EXACT MATCH. The modern mkimage tool produced the entire original header region and the DDR payload at matching offsets. It did not read the stock image during packaging.

## 5. Append the miniloader and zero padding

Download the pinned RK3326 V1.20 miniloader (not the similarly named PX30 variant):

```bash
curl -fsSL 'https://raw.githubusercontent.com/rockchip-linux/rkbin/ecb43834bb0855475bdce4a6085dad63fd7511ae/bin/rk33/rk3326_miniloader_v1.20.bin' -o "$WORK/miniloader.bin"
```

Assemble the final artifact:

```bash
python - "$WORK" <<'PY'
import sys, hashlib
from pathlib import Path

p = Path(sys.argv[1])
header_ddr = (p / "idbloader.img").read_bytes()
loader = (p / "miniloader.bin").read_bytes()

assert len(header_ddr) == 12288
assert len(loader) == 151124
assert hashlib.sha256(loader).hexdigest() == "613267e2d143fb3928167eefbc7d59d680e5781bdedc46e0dca9504d394fc5a1"

image = header_ddr + loader + bytes(524288 - len(loader))

(p / "idbloader-complete.img").write_bytes(image)
print("Image size:", len(image))
print("SHA-256:", hashlib.sha256(image).hexdigest())
PY
```

The operation concatenates the generated intermediate file, upstream loader binary, and enough zeros to fill the declared loader allocation. The zero padding is generated locally, not copied.

Observed:

```text
Image size: 536576
SHA-256: d41468184b3e37bf2b5811e8e07500ceedab8fac5548ef09aabf223265df03fe
```

Independent builders can check the artifact hash without obtaining the vendor image:

```bash
printf '%s  %s\n' 'd41468184b3e37bf2b5811e8e07500ceedab8fac5548ef09aabf223265df03fe' "$WORK/idbloader-complete.img" | sha256sum -c -
```

This last convenience checksum command was added for future readers and was not separately executed during the original experiment.

## 6. Verify against the stock reference (optional for building)

Set IMG to the archived reference image. Verify its identity with the reference digest in section 1. Compare exactly the 1048 sectors comprising the reconstructed region:

```bash
dd if="$IMG" bs=512 skip=64 count=1048 status=none |
cmp "$WORK/idbloader-complete.img" - && echo "COMPLETE IDBLOADER EXACT MATCH"
```

Observed on the owner's host:

```text
COMPLETE IDBLOADER EXACT MATCH
```

This is a full binary comparison, not merely a comparison of filenames, versions, or selected strings. The experiment establishes that every byte in this defined 536576-byte stock region is independently reproducible from publicly obtainable binary inputs, a documented configuration change, open-source packaging tooling, and generated padding.

It does not establish that every byte elsewhere before the first partition is accounted for, that the build is source-only, or that the artifact alone can boot the handheld.

## Component register: IDBLOADER-001

| Property | Evidence |
| --- | --- |
| Artifact | idbloader-complete.img |
| Target | FunnyPlaying Retro Pixel Pocket, RK3326 |
| Size | 536576 bytes |
| SHA-256 | d41468184b3e37bf2b5811e8e07500ceedab8fac5548ef09aabf223265df03fe |
| Stock placement | Sector 64 through 1111 inclusive |
| Inputs | DDR-001, LOADER-001 |
| Packaging | U-Boot mkimage 2026.07, rksd, px30; local concatenation and padding |
| Stock reference as build input | None |
| Offline comparison | Exact match |
| Source-only compilation | Not achieved |
| Firmware source / redistribution rights | Not established |
| Host tool source build / environment pinning | Not completed |
| Hardware boot validation | Not performed |
| Final Foundation architecture | Not selected |

## 7. What remains

- Investigate other reserved disk regions, including any redundant early boot copies or nonzero metadata.
- Identify trusted firmware (BL31) and U-Boot payloads, formats and dependencies.
- Investigate source-build alternatives to the vendor binary stages, including U-Boot TPL/SPL where applicable, and firmware licensing.
- Eventually validate on Green with a dedicated development SD card. Blue and Purple remain frozen.
- Decide which architecture Foundation should actually ship. Reproducing stock is a reference milestone, not a decision to preserve its proprietary components.

Only the archived image was read during this investigation. Generated files were kept in a temporary workspace. The walkthrough documents observed experiments; the added convenience command and consolidated walkthrough have not been separately rerun end-to-end on another machine. No hardware was modified, no firmware payload was added to Git, and no production build script was introduced in this chapter.
