# Rockchip miniloader — the next early boot stage

**Component:** LOADER-001  
**Investigation:** 2026-12-13 local time / 2026-12-14 UTC  
**Status:** Exact match to a publicly obtainable RK3326 V1.20 binary; padding verified. Source compilation, license review, complete image packaging and hardware validation remain open.

## Purpose and context

Once external DDR memory is usable, the stock Rockchip legacy miniloader provides the next stage of bootstrapping. In the legacy layout it is responsible for loading subsequent boot firmware (including U-Boot and trusted firmware). The actual execution handoff and fallback behavior on this board have not been traced on hardware.

This is a continuation of [DDR initialization](https://github.com/hawktocomet/Retro-Pixel-Pocket-Foundation/blob/main/docs/bootloader/ddr-initialization.md). We are identifying and understanding the original firmware, not deciding that Foundation must retain its architecture.

A publicly downloadable binary is not the same as open-source code. An exact match establishes that we can independently obtain the bytes present in the stock image; it does not prove the historical supply chain, availability of source or permission to redistribute.

## 1. Establish the investigation boundaries

Use a local copy of the reference FunnyPlaying V1.1.3 raw image described in the DDR investigation. Commands assume Bash, Python 3, curl, coreutils, strings and xxd. Substitute the actual local path:

```bash
IMG=/path/to/RETRO-PIXEL-POCKET-V1.1.3.img
sha256sum "$IMG"
```

Expected reference SHA-256:

```text
5239be9be3de5fe0cb41451de4ae478acb574f2e9e96420b3e956127e5504acd
```

The header decoded in the previous investigation describes a 20-sector DDR initialization region followed by a 1024-sector boot payload allocation. The latter begins at sector 88, absolute byte offset 45056 (0xb000). Each sector is 512 bytes.

| Property | Value |
| --- | --- |
| First sector | 88 |
| First byte | 45056 |
| Declared allocation | 524288 bytes (512 KiB) |
| End sector (exclusive) | 1112 |

These boundaries describe the allocated region, not necessarily the executable length.

## 2. Identify the stock miniloader version

```bash
xxd -s $((88*512)) -l 64 "$IMG"
dd if="$IMG" bs=512 skip=88 count=1024 status=none |
strings -t x | grep -Ei -B 4 -A 6 'Boot1 Release Time|FTL version' | head -30
```

Observed header prefix:

```text
0000b000: 8200 0014 0000 0000 5253 414b f801 0000
```

The bytes 52 53 41 4b spell RSAK. Together with strings such as hash_by_crypto and hash_in_hdr, this suggests cryptographic verification support. It does not establish that secure boot is enabled, that any particular signature is valid or that the SoC enforces it.

Relevant observed strings (offsets relative to the start of the miniloader region):

```text
207fb Boot1 Release Time: %s %s, version: %s
20823 1.20
20828 13:27:46
20831 Sep 24 2019
22333 FTL version: 6.0.18 20190916
```

This indicates version 1.20, build date September 24, 2019, and build time 13:27:46. The FTL (Flash Translation Layer) version is a separate embedded subsystem version, not the miniloader version. An FTL maps logical addresses to physical flash storage; the presence of these strings does not demonstrate that the handheld uses those routines.

The DDR component carries a May 2020 version date. The two stages have independent version histories.

## 3. Investigate the upstream candidates

The [U-Boot v2022.04 Rockchip guide](https://docs.u-boot.org/en/v2022.04/board/rockchip/rockchip.html) names a PX30 V1.22 miniloader alongside the DDR V1.15 binary. The stock strings point to V1.20 instead.

Query the historical PX30 V1.20 path:

```bash
curl -fsSL 'https://api.github.com/repos/rockchip-linux/rkbin/commits?path=bin/rk33/px30_miniloader_v1.20.bin&per_page=10' |
python -c 'import json,sys; [print(c["sha"],c["commit"]["message"].splitlines()[0]) for c in json.load(sys.stdin)]'
```

Observed relevant commits:

- ecb43834bb0855475bdce4a6085dad63fd7511ae — RK3326 and PX30 loader update to V1.20.
- f5111344ad16ca01015ac42060b35d8ef1fca4c2 — PX30 miniloader update to V1.22.

The first attempt compared the PX30 binary at the pinned V1.20 commit with the stock image. It did not match:

| Property | PX30 candidate |
| --- | --- |
| Size | 151124 bytes |
| SHA-256 | 030ff573c28d8cb90b4e8ec026c45ee0b4ec3d969e0fdcb55d7a41443632389f |
| Differing bytes | 101786 |
| Equal bytes at corresponding offsets | 32.6474% |

Several early differences were consistently nine apart. This raised a hypothesis about instruction layout or relative branch targets, but no instruction disassembly was performed and this hypothesis was not required to resolve the mismatch. A positional byte comparison cannot establish how much source code changed.

Before reverse-engineering these differences, inspect the V1.20 release commit for alternate SoC-specific binaries:

```bash
curl -fsSL 'https://api.github.com/repos/rockchip-linux/rkbin/commits/ecb43834bb0855475bdce4a6085dad63fd7511ae' |
python -c 'import json,sys; [print(f["status"],f["filename"]) for f in json.load(sys.stdin)["files"] if "miniloader" in f["filename"]]'
```

The commit contains separate PX30 and RK3326 variants and SLC-flash variants. The ordinary RK3326 candidate is the appropriate next comparison, rather than assuming all variants are interchangeable.

[View the upstream V1.20 commit](https://github.com/rockchip-linux/rkbin/commit/ecb43834bb0855475bdce4a6085dad63fd7511ae).

## 4. Reproduce the exact comparison

Download both candidates into temporary files. Do not place downloaded binaries in the Foundation repository.

```bash
PX=$(mktemp)
RK=$(mktemp)
BASE=https://raw.githubusercontent.com/rockchip-linux/rkbin/ecb43834bb0855475bdce4a6085dad63fd7511ae/bin/rk33
curl -fsSL "$BASE/px30_miniloader_v1.20.bin" -o "$PX"
curl -fsSL "$BASE/rk3326_miniloader_v1.20.bin" -o "$RK"
wc -c "$PX" "$RK"
sha256sum "$PX" "$RK"
```

Compare the candidate binaries against the corresponding bytes in the stock image:

```bash
python - "$IMG" "$PX" "$RK" <<'PY'
import sys, hashlib

with open(sys.argv[1], "rb") as f:
    f.seek(88 * 512)
    stock = f.read(151124)

assert len(stock) == 151124
for name, path, expected in [
    ("PX30", sys.argv[2],
     "030ff573c28d8cb90b4e8ec026c45ee0b4ec3d969e0fdcb55d7a41443632389f"),
    ("RK3326", sys.argv[3],
     "613267e2d143fb3928167eefbc7d59d680e5781bdedc46e0dca9504d394fc5a1"),
]:
    with open(path, "rb") as f:
        candidate = f.read()
    assert len(candidate) == len(stock)
    assert hashlib.sha256(candidate).hexdigest() == expected
    differences = sum(a != b for a, b in zip(stock, candidate))
    print(name)
    print("Binary size:", len(candidate))
    print("Exact match:", stock == candidate)
    print("Different bytes:", differences)
    print(f"Identical: {100*(1-differences/len(candidate)):.4f}%")
    if name == "RK3326":
        assert stock == candidate
PY
```

Expected results from the two original comparisons, consolidated above:

```text
PX30
Binary size: 151124
Exact match: False
Different bytes: 101786
Identical: 32.6474%
RK3326
Binary size: 151124
Exact match: True
Different bytes: 0
Identical: 100.0000%
```

The RK3326 binary is an exact match without any modification within the 151124-byte extent. Unlike DDR-001, no configuration patch is needed to reproduce these bytes.

The commands in this document consolidate the original interactive experiments and add length/hash assertions. The original results were obtained on the owner's Arch Linux host; the consolidated script has not been rerun there.

## 5. Account for the remainder of the allocation

The header describes a 524288-byte second-stage allocation, but the matching binary occupies only 151124 bytes. The remaining 373164 bytes must be examined, not assumed to be padding.

```bash
python - "$IMG" "$RK" <<'PY'
import sys
from collections import Counter
with open(sys.argv[2], "rb") as f:
    n = len(f.read())
assert n == 151124
with open(sys.argv[1], "rb") as f:
    f.seek(88 * 512 + n)
    tail = f.read(524288 - n)

print("Remaining bytes:", len(tail))
print("Distinct byte values:", len(set(tail)))
print("Most common values:")
for b,c in Counter(tail).most_common(5):
    print(f"0x{b:02x}: {c}")
assert tail == bytes(373164)
PY
```

Observed result (original experiment without the assertions):

```text
Remaining bytes: 373164
Distinct byte values: 1
Most common values:
0x00: 373164
```

The complete second-stage allocation is therefore the unmodified upstream binary followed by exactly 373164 zero bytes. There is no additional nonzero data within this declared allocation.

The full early boot region now has the following known layout:

| Absolute starting byte | Region | Length |
| --- | --- | --- |
| 0x8000 | Header region (first sector decoded; remaining bytes pending) | 2048 |
| 0x8800 | DDR initialization (DDR-001) | 10240 |
| 0xb000 | RK3326 miniloader (LOADER-001) | 151124 |
| 0x2fe54 | Zero padding | 373164 |
| 0x8b000 | End of declared payload (exclusive) | — |

The entire span from sector 64 through sector 1111 is 536576 bytes (524 KiB). This is the header-derived span, not proof of the size or completeness of every vendor packaging artifact or of other copies elsewhere in the reserved disk area.

Optional cleanup of the temporary downloads created in section 4:

```bash
rm -- "$PX" "$RK"
```

## Component register: LOADER-001

| Property | Evidence / status |
| --- | --- |
| Component | Rockchip legacy miniloader |
| Purpose | Load subsequent boot firmware after early memory initialization |
| Developer / binary source | Rockchip rkbin; exact byte match demonstrated |
| Version | V1.20 |
| Embedded build identification | Sep 24 2019, 13:27:46 (timezone unknown) |
| SoC | RK3326 |
| Pinned upstream input | bin/rk33/rk3326_miniloader_v1.20.bin at ecb43834bb0855475bdce4a6085dad63fd7511ae |
| Binary size | 151124 bytes |
| SHA-256 | 613267e2d143fb3928167eefbc7d59d680e5781bdedc46e0dca9504d394fc5a1 |
| Stock location | Sector 88 / byte 45056 |
| Modifications | None within matched binary |
| Allocated region | 524288 bytes, including verified zero padding |
| Dependencies | Earlier initialization, usable RAM, access to boot storage; exact handoff and hardware requirements pending |
| Source compilation | Not established |
| License / redistribution | Pending review |
| Hardware validation | No independently assembled loader tested |
| Foundation inclusion | Not decided |

## Lessons and next steps

- Identical version numbers do not guarantee identical binaries across SoCs.
- Consult source history and board-specific variants before interpreting large binary differences as vendor modifications.
- Distinguish actual binary length from container allocation.
- The early DDR and miniloader payload bytes are now independently obtainable. The remaining header-region bytes and complete Rockchip packaging still require verification before claiming a full idbloader reconstruction.
- Investigate source-build alternatives, including U-Boot SPL/TPL where appropriate, and the source/licensing status of the Rockchip binaries. No replacement or architectural decision has been made.
- Keep all hardware experiments on Green, using a separate development SD card. Blue and Purple remain frozen. This investigation only read the archived firmware; no console or physical SD card was modified.

