# DDR initialization — understanding the first boot payload

**Component:** DDR-001  
**Investigation:** 2026-12-13 local time / 2026-12-14 UTC  
**Status:** Stock binary independently reconstructed from a pinned Rockchip binary and a four-byte configuration change. Source compilation, licensing and physical validation remain open.

## Why DDR initialization exists

DDR (double data rate) SDRAM is the external working memory used by the processor. At power-on, the memory controller and its physical interface (PHY) must be configured before ordinary access to external RAM. The processor initially relies on the SoC's internal resources, including Boot ROM and SRAM, to load and execute initialization code. A full Linux kernel cannot simply be loaded into uninitialized external RAM.

The RK3326 contains these internal resources; the handheld board adds external RAM. This investigation concerns the initialization payload loaded from SD, not the immutable Boot ROM. The exact RAM part, topology, timing and training behavior on the physical board remain to be verified.

Provenance means the documented origin and history of a component: who produced it, which version was used, where it was obtained, what changes were applied and whether it can be recreated. A downloadable binary is not equivalent to buildable open-source code.

## 1. Establish the reference

The locally archived FunnyPlaying V1.1.3 raw disk image was examined on Arch Linux. No physical SD card was written and no console was accessed. Substitute the actual local image path. Commands assume Bash, coreutils, util-linux, xxd, OpenSSL 3 with the legacy provider, curl and Python 3.

```bash
IMG=/path/to/RETRO-PIXEL-POCKET-V1.1.3.img
sha256sum "$IMG"
fdisk -l "$IMG"
```

Observed SHA-256:

```text
5239be9be3de5fe0cb41451de4ae478acb574f2e9e96420b3e956127e5504acd
```

The image is 2,198,863,872 bytes (4,294,656 sectors of 512 bytes). The MBR partition table places the first partition at sector 32,768 (16 MiB). FAT32 RETROPIXEL is 2 GiB; ext4 STORAGE is 32 MiB. The preceding area contains boot data. The hash identifies the local artifact, not a vendor-signed authenticity guarantee. Obtain the reference separately; this repository does not distribute it.

## 2. Locate the Rockchip header

Rockchip's legacy boot layout is described in [U-Boot v2022.04 Rockchip documentation](https://docs.u-boot.org/en/v2022.04/board/rockchip/rockchip.html). Inspect candidate sector offsets:

```bash
for s in 64 16384 24576; do
  echo "=== Sector $s ==="
  xxd -s $((s*512)) -l 64 "$IMG"
done
```

Observed: opaque bytes at sector 64, ASCII LOADER at sector 16,384 and BL3X at sector 24,576. U-Boot and BL31 identification strings were found in the latter regions. The first-stage header is encoded with a fixed RC4 key described in [U-Boot rkcommon.c, Debian 2021.01+dfsg-5](https://sources.debian.org/src/u-boot/2021.01%2Bdfsg-5/tools/rkcommon.c). This format encoding does not authenticate firmware.

```bash
dd if="$IMG" bs=512 skip=64 count=1 status=none |
openssl enc -d -rc4 -provider legacy \
  -K 7c4e0304550509072d2c7b38170d1711 |
xxd
```

Relevant observed lines:

```text
00000000: 55aa f00f 0000 0000 0100 0000 0400 0000
000001f0: 0000 0000 0000 0000 0000 1400 1404 0000
```

Interpretation using the little-endian header structure:

| Header byte offset | Field | Value |
| --- | --- | --- |
| 0x000 | Signature | 0x0ff0aa55 |
| 0x008 | Disable payload RC4 | 1 |
| 0x00c | Initialization offset | 4 sectors |
| 0x1fa | Initialization size | 20 sectors |
| 0x1fc | Combined init/boot size field | 1044 sectors |

The first payload starts at sector 64 + 4 = 68 (byte 34816, or 0x8800), and the initialization region occupies 20 × 512 = 10,240 bytes (sectors 68–87). The combined field leaves a 512 KiB boot-data allowance; it does not prove that the following miniloader executable has that size. U-Boot's packaging code can use a maximum allowance when no explicit second payload size is supplied.

```bash
xxd -s $((68*512)) -l 16 "$IMG"
dd if="$IMG" bs=512 skip=68 count=20 status=none | sha256sum
dd if="$IMG" bs=512 skip=68 count=20 status=none |
strings | grep -F 'DDR V'
```

Observed prefix: `524b 3333 1f20 03d5 1f20 03d5 1f20 03d5`. The first four bytes spell RK33. The next words are consistent with AArch64 NOP instructions. Earlier scanning of the pre-partition area yielded the version string DDR V1.15 20200511 at absolute offset 0xa7c2, within this region.

Observed DDR region SHA-256:

```text
5c1c67e1cf37c3b189461a9906c8e7ce5d6c0cac73b196abcf3bd2e47a70d455
```

## 3. Find an independently obtainable binary

The U-Boot Rockchip guide names a PX30 DDR V1.15 binary. This was a candidate, not proof of identity. The historical file was found through GitHub's commit history:

```bash
curl -fsSL 'https://api.github.com/repos/rockchip-linux/rkbin/commits?path=bin/rk33/px30_ddr_333MHz_v1.15.bin&per_page=10' |
python -c 'import json,sys; [print(c["sha"],c["commit"]["message"].splitlines()[0]) for c in json.load(sys.stdin)]'
```

Observed commits:

- `a20a4c6a7be461eed68d73dafa707a3e9dce768f`: update DDR binary to V1.15.
- `413d2f55e56ba99d41e2cda1d54c27bd6603a3bf`: update to V1.16.

Download the pinned historical binary, not a moving branch:

```bash
DDR=$(mktemp)
curl -fsSL 'https://raw.githubusercontent.com/rockchip-linux/rkbin/a20a4c6a7be461eed68d73dafa707a3e9dce768f/bin/rk33/px30_ddr_333MHz_v1.15.bin' -o "$DDR"
```

The original comparison found both inputs were 10,240 bytes, but neither a full comparison nor a comparison excluding the first four bytes matched. Rather than discard the candidate, count and locate differences:

```bash
python - "$IMG" "$DDR" <<'PY'
import sys
with open(sys.argv[1], "rb") as f:
    f.seek(68 * 512)
    stock = f.read(10240)
with open(sys.argv[2], "rb") as f:
    upstream = f.read()
assert len(stock) == len(upstream) == 10240
diffs = [(i, a, b) for i, (a, b) in
         enumerate(zip(stock, upstream)) if a != b]
print("Different bytes:", len(diffs), "/", len(stock))
print("Offset   Stock  Rockchip")
for i, a, b in diffs[:20]:
    print(f"0x{i:04x}   {a:02x}     {b:02x}")
PY
```

Observed result:

| Offset | Stock | Rockchip |
| --- | --- | --- |
| 0x2078 | 00 | 60 |
| 0x2079 | c2 | e3 |
| 0x207a | 01 | 16 |
| 0x207b | 21 | 20 |

Only four bytes differ: 10,236 of 10,240 are identical (99.9609375%). The four bytes form a naturally aligned 32-bit word.

## 4. Understand the configuration change

[Rockchip's DDR configuration tool](https://github.com/rockchip-linux/rkbin/blob/master/tools/ddrbin_tool.py) describes the UART configuration fields: controller ID in bits 31–28, pin multiplexing mode in bits 27–24 and baud rate in bits 23–0. This reference is on a moving branch; pinning the tool revision remains future work.

UART (Universal Asynchronous Receiver/Transmitter) provides serial communication. Pin multiplexing (IOMUX) chooses which physical SoC pins serve a particular peripheral. Baud rate is the number of signal symbols per second; for ordinary UART it corresponds to the bit rate.

| Field | Rockchip original | Stock |
| --- | --- | --- |
| Little-endian word | 0x2016e360 | 0x2101c200 |
| UART ID | 2 | 2 |
| IOMUX mode | 0 | 1 |
| Baud rate | 1500000 | 115200 |

The stock board-specific extlinux configuration also specifies console=ttyFIQ0,115200n8. This corroborates the baud rate, but does not prove physical UART pin routing or early serial output. The field interpretation is strongly supported by the tool and exact byte comparison. No physical serial measurement has been made.

## 5. Reconstruct and verify

This experiment applies the field encoding to a copy of the downloaded binary in memory. It does not write the reference image, the downloaded file or any block device. Precondition checks prevent this specific recipe from silently patching a different input. Offsets are specific to this V1.15 binary, not a general DDR patching API.

```bash
python - "$IMG" "$DDR" <<'PY'
import sys, struct, hashlib
with open(sys.argv[1], "rb") as f:
    f.seek(68 * 512)
    stock = f.read(10240)
with open(sys.argv[2], "rb") as f:
    upstream = bytearray(f.read())

assert len(upstream) == len(stock) == 10240
assert struct.unpack_from("<I", upstream, 0x2078)[0] == 0x2016e360
uart = (2 << 28) | (1 << 24) | 115200
struct.pack_into("<I", upstream, 0x2078, uart)

digest = hashlib.sha256(upstream).hexdigest()
print("Exact match:", upstream == stock)
print("SHA256:", digest)
assert upstream == stock
assert digest == "5c1c67e1cf37c3b189461a9906c8e7ce5d6c0cac73b196abcf3bd2e47a70d455"
PY
```

Observed in the original experiment (same transformation and comparison, without the added assertions):

```text
Exact match: True
SHA256: 5c1c67e1cf37c3b189461a9906c8e7ce5d6c0cac73b196abcf3bd2e47a70d455
```

Optionally remove only the temporary download with `rm -- "$DDR"`.

This establishes that the reference initialization payload can be reconstructed from a publicly obtainable, pinned Rockchip binary without extracting code from the vendor image. The reference is needed for comparison, not for the four-byte reconstruction. It does not establish who made the change, the exact historical path by which the vendor acquired the binary, or the source used to compile it.

## Component register: DDR-001

| Property | Evidence / status |
| --- | --- |
| Purpose | Initialize external DDR memory before later boot stages |
| Developer / candidate origin | Rockchip rkbin; exact reconstruction demonstrated |
| Version | V1.15, version string dated 2020-05-11 |
| Platform | PX30 binary; stock RK3326 image match after configuration |
| Upstream input | bin/rk33/px30_ddr_333MHz_v1.15.bin at commit a20a4c6a7be461eed68d73dafa707a3e9dce768f |
| Input size | 10240 bytes |
| Upstream SHA-256 | Not separately recorded in original experiment; pin and record before build integration |
| Stock location | Sector 68, byte offset 34816 |
| Configuration | UART 2, IOMUX 1, 115200 baud, word at offset 0x2078 |
| Reconstructed SHA-256 | 5c1c67e1cf37c3b189461a9906c8e7ce5d6c0cac73b196abcf3bd2e47a70d455 |
| Dependencies | Boot ROM, internal execution memory, DDR controller/PHY and board RAM; exact hardware details pending |
| Build provenance | Original compiler, source and build configuration unknown |
| License | Not yet reviewed; no redistribution approval claimed |
| Hardware validation | Not performed for reconstructed component |
| Foundation inclusion | Not decided |

## What we learned and what remains open

- A bootable image includes raw firmware outside its partitions.
- A header describes the location and allocation of an early payload; a size field need not equal executable size.
- A failed equality comparison does not rule out shared origin. Locating the differences revealed a single configuration word.
- Binary reconstruction, source compilation and physical hardware validation are separate accomplishments.
- Investigate an open-source DDR initialization alternative (for example, suitable U-Boot TPL/SPL support) against the board's actual RAM hardware before adoption.
- Verify upstream binary hash, pin the configuration-tool revision, identify physical UART routing, and validate any candidate only on Green with a separate development SD card. Do not inspect or modify Blue or Purple.
- Next boot-chain investigation: identify and establish provenance of the subsequent Rockchip loader. No architectural replacement has been selected.

This record is an offline investigation, not an installation guide or a claim that Foundation can boot independently.
