# ARM Trusted Firmware — identifying and reconstructing the Rockchip trust image

**Components:** BL31-001, TRUST-001  
**Milestone:** 2 — byte-identical reconstruction of the 4 MiB stock trusted firmware region  
**Investigation date:** 2026-12-13 local / 2026-12-14 UTC  
**Status:** Upstream ELF payloads identified; independent container assembly and offline comparison verified. Source compilation, source provenance, licensing and physical validation remain open.

## 1. Why trusted firmware exists

This investigation follows the [early boot image reconstruction](https://github.com/hawktocomet/Retro-Pixel-Pocket-Foundation/blob/main/docs/bootloader/idbloader-assembly.md).

AArch64 defines exception levels EL0 through EL3. Applications generally execute at EL0, Linux at EL1 (and may use EL2 for virtualization), and BL31 at EL3. Exception levels and secure/non-secure execution states are related but distinct concepts.

BL31 is the EL3 runtime firmware and secure monitor. It establishes the environment for subsequent execution and can remain available to the operating system through secure monitor calls. PSCI (Power State Coordination Interface) provides standardized interfaces for operations such as processor power management, suspend and system reset.

BL32 is an optional secure-world payload, such as OP-TEE. BL33 is the normal-world firmware, typically U-Boot. These are firmware roles; their names do not imply that all are installed in every container.

See [Trusted Firmware-A documentation](https://trustedfirmware-a.readthedocs.io/en/latest/) for the architecture and firmware stage descriptions.

Our aim is to understand the stock implementation, not to commit Foundation to retaining it. A publicly obtainable executable is not proof of a source-reproducible or freely redistributable component.

## 2. Identify the container and its contents

The reference is the FunnyPlaying Retro Pixel Pocket V1.1.3 raw image:

    SHA-256: 5239be9be3de5fe0cb41451de4ae478acb574f2e9e96420b3e956127e5504acd

Set IMG to the actual local reference path for inspection and verification. The observed reserved disk layout is:

| Starting sector | Offset | Region |
| ---: | ---: | --- |
| 64 | 32 KiB | Early boot image |
| 16384 | 8 MiB | U-Boot region |
| 24576 | 12 MiB | Trusted firmware region |
| 32768 | 16 MiB | First filesystem partition |

Storage order does not establish execution order. Each sector is 512 bytes.

Inspect the header and build strings:

```bash
xxd -s $((24576*512)) -l 256 "$IMG"
dd if="$IMG" bs=512 skip=24576 count=4096 status=none |
strings -t x | grep -B 8 -A 8 'Built :'
```

Observed header prefix:

```text
00c00000: 424c 3358 0000 0000 2300 0000 e000 0200
```

Observed build information (offsets relative to the container):

```text
f8e8 v1.3(debug):857e9c1b4
f900 Built : 11:50:33, Aug 21 2020
```

Additional embedded strings include plat/rockchip/common/bl31_plat_setup.c, bl31/bl31_main.c, PSCI implementation paths and messages about BL32 initialization. A message about initializing BL32 is not evidence that BL32 is installed.

### Container format

Published Rockchip reference implementations:
- [trust_merger.h](https://github.com/rockchip-toybrick/u-boot/blob/master/tools/rockchip/trust_merger.h)
- [trust_merger.c](https://github.com/rockchip-toybrick/u-boot/blob/master/tools/rockchip/trust_merger.c)

These links point to a branch, not a pinned historical revision. The implementation provides format context, not proof of the precise version of the vendor tool. The observed byte layout and the reconstruction test below are the authoritative evidence for this particular reference artifact.

All header integer fields examined here are little-endian. The initial four words are:

| Offset | Value | Interpretation |
| --- | --- | --- |
| 0x00 | BL3X | Container tag |
| 0x04 | 0 | Container version word |
| 0x08 | 0x23 | Format flags, consistent with SHA selector 3 and RSA selector 2 |
| 0x0c | 0x000200e0 | Upper 16 bits: component count; lower 16 bits: signature offset in four-byte units |

The signature offset is 0xe0 * 4 = 0x380. There are two component entries.

Decode the component table:

```bash
python - "$IMG" <<'PY'
import sys, struct
with open(sys.argv[1], "rb") as f:
    f.seek(24576 * 512)
    h = f.read(2048)
tag, version, flags, size = struct.unpack_from("<4sIII", h)
count = size >> 16
sig = (size & 0xffff) * 4
print("Signature:", tag.decode())
print("Components:", count)
print("Signature offset:", hex(sig))
for i in range(count):
    name, sector, sectors, _ = struct.unpack_from(
        "<4sIII", h, sig + 256 + i * 16)
    addr = struct.unpack_from("<I", h, 800 + i * 48 + 32)[0]
    print(f"Component {i}: {name.decode()}")
    print("Storage sector:", sector)
    print("Allocated bytes:", sectors * 512)
    print("RAM load address:", hex(addr))
PY
```

Observed:

| Entry | Name | Relative sector | Allocated bytes | Physical load address |
| --- | --- | ---: | ---: | --- |
| 0 | BL31 | 4 | 83968 | 0x00040000 |
| 1 | BL31 | 168 | 12288 | 0xff0e0000 |

There are two BL31 entries and no separate BL32 entry in this container. This does not prove that no secure-world code exists elsewhere.

The first address is consistent with DDR; the second is in the PX30/RK3326 internal system SRAM range. The [U-Boot discussion of system SRAM](https://lore-kernel.gnuweeb.org/u-boot/c2fd7dc9-3549-4ad1-bbf8-5635155e42a8%40cherry.de/T/) identifies the 16 KiB range 0xff0e0000–0xff0e3fff. The exact use of the SRAM routines and the board's complete physical memory map remain to be established. Internal SRAM can be useful when external memory is unavailable during power transitions.

## 3. Identify the historical upstream ELF

The embedded build date motivates checking Rockchip's historical trust configuration around August/September 2020:

```bash
TRUST_REV=$(curl -fsSL 'https://api.github.com/repos/rockchip-linux/rkbin/commits?path=RKTRUST/RK3326TRUST.ini&until=2020-10-01T00:00:00Z&per_page=1' |
python -c 'import json,sys; print(json.load(sys.stdin)[0]["sha"])')
echo "$TRUST_REV"
curl -fsSL "https://raw.githubusercontent.com/rockchip-linux/rkbin/$TRUST_REV/RKTRUST/RK3326TRUST.ini"
```

Observed revision: 7c447ec0e8c84eb41e0961601513929571d6d905.

The [pinned configuration](https://github.com/rockchip-linux/rkbin/blob/7c447ec0e8c84eb41e0961601513929571d6d905/RKTRUST/RK3326TRUST.ini) specifies:

```ini
[VERSION]
MAJOR=1
MINOR=0
[BL30_OPTION]
SEC=0
[BL31_OPTION]
SEC=1
PATH=bin/rk33/rk3326_bl31_v1.21.elf
ADDR=0x00040000
[BL32_OPTION]
SEC=1
PATH=bin/rk33/rk3326_bl32_v1.15.bin
ADDR=0x08400000
[BL33_OPTION]
SEC=0
[OUTPUT]
PATH=trust.img
```

Unlike the stock image, this configuration enables BL32 and specifies a different container version. It identifies a candidate BL31 input but is not the exact stock packaging configuration.

Obtain the pinned ELF:

```bash
BL31=$(mktemp)
curl -fsSL 'https://raw.githubusercontent.com/rockchip-linux/rkbin/7c447ec0e8c84eb41e0961601513929571d6d905/bin/rk33/rk3326_bl31_v1.21.elf' -o "$BL31"
file "$BL31"
wc -c "$BL31"
sha256sum "$BL31"
strings -t x "$BL31" | grep -B 2 -A 2 'Built :'
readelf -lW "$BL31"
```

Observed file: ELF64 little-endian AArch64 executable, statically linked, stripped. Size 209616 bytes.

    SHA-256: 58bc164f9bab8e4f121317c113222d359e8b6aba505fbc7ada3fa28ae283e89e

Embedded version, Git revision, build date and time exactly match the stock strings. Rockchip's release number V1.21 is distinct from the embedded Trusted Firmware version V1.3 (debug).

### ELF program headers

An ELF executable contains file data and information describing how to load it into memory. A PT_LOAD program header supplies the file offset, virtual and physical addresses, file-backed length, memory length, permissions and alignment. Section headers describe finer-grained organization.

Observed ELF entry point: 0x40000.

| Property | LOAD 0 | LOAD 1 |
| --- | --- | --- |
| File offset | 0x10000 | 0x30000 |
| Virtual and physical address | 0x40000 | 0xff0e0000 |
| File size | 0x14370 (82800) | 0x3000 (12288) |
| Memory size | 0x23000 (143360) | 0x3000 (12288) |
| Flags | RWE | RWE |
| Alignment | 0x10000 | 0x10000 |
| Sections | ro, .data, stacks, .bss, xlat_table, coherent_ram | .text_sram, .data_sram |

The first segment's memory extent exceeds its file-backed contents by 60560 bytes. ELF loading semantics specify zero initialization of the excess memory; how this is achieved in the actual legacy boot path has not been traced. The stock container stores only aligned file-backed contents, not the entire memory extent or ELF file. The second segment contains SRAM-specific instructions and data.

## 4. Verify the executable payloads

```bash
python - "$IMG" "$BL31" <<'PY'
import sys, hashlib
elf = open(sys.argv[2], "rb").read()
with open(sys.argv[1], "rb") as f:
    for i, (offset, size, sector, allocation) in enumerate([
        (0x10000, 0x14370, 4, 83968),
        (0x30000, 0x3000, 168, 12288)
    ]):
        upstream = elf[offset:offset+size]
        f.seek((24576 + sector) * 512)
        stock = f.read(allocation)
        payload = stock[:size]
        padding = stock[size:]
        print(f"Segment {i}")
        print("Payload bytes:", size)
        print("Exact match:", upstream == payload)
        print("Different bytes:", sum(a != b for a,b in zip(upstream,payload)))
        print("SHA-256:", hashlib.sha256(upstream).hexdigest())
        print("Padding bytes:", len(padding))
        print("Nonzero padding:", sum(b != 0 for b in padding))
PY
```

Observed:

| Property | Segment 0 | Segment 1 |
| --- | --- | --- |
| Payload bytes | 82800 | 12288 |
| Exact match | True | True |
| Different bytes | 0 | 0 |
| Zero padding bytes | 1168 | 0 |
| Nonzero padding bytes | 0 | 0 |
| Payload SHA-256 | 31e370b7527a986cb4bf89de433511ba04e9c00623870e5f8c70ddab6e527535 | 575502421d176e1e81825f3aab1020e17f4fefceb274b936676a68e7a24d05b3 |

All 95088 bytes of file-backed executable payloads exactly match the pinned ELF. No binary modifications are required. The first segment is aligned up to a multiple of 2048 bytes.

## 5. Verify integrity metadata, padding and redundant slots

The observed layout is:

| Slot-relative offset | Region | Length |
| --- | --- | ---: |
| 0x000 | Main header and reserved key area | 800 |
| 0x320 | Segment 0 integrity metadata | 48 |
| 0x350 | Segment 1 integrity metadata | 48 |
| 0x380 | Signature area | 256 |
| 0x480 | Component table entry 0 | 16 |
| 0x490 | Component table entry 1 | 16 |
| 0x4a0 | Remaining header | 864 |
| 0x800 | BL31 segment 0, padded | 83968 |
| 0x15000 | BL31 segment 1 | 12288 |
| 0x18000 | Trailing zeros | 1998848 |
| 0x200000 | End of first slot (exclusive) | — |

The second slot begins at relative offset 0x200000.

Verify the hashes, key/signature fields and slot redundancy:

```bash
python - "$IMG" <<'PY'
import sys, hashlib
with open(sys.argv[1], "rb") as f:
    f.seek(24576 * 512)
    a = f.read(2097152)
    b = f.read(2097152)
for i, (sector, size) in enumerate([(4, 83968), (168, 12288)]):
    offset = 0x320 + i * 48
    stored = a[offset:offset+32]
    calculated = hashlib.sha256(a[sector*512:sector*512+size]).digest()
    print(f"Segment {i}:")
    print("Stored:    ", stored.hex())
    print("Calculated:", calculated.hex())
    print("Match:", stored == calculated)
print("Nonzero RSA key bytes:", sum(x != 0 for x in a[0x20:0x320]))
print("Nonzero signature bytes:", sum(x != 0 for x in a[0x380:0x480]))
print("Slot 0 SHA-256:", hashlib.sha256(a).hexdigest())
print("Slot 1 SHA-256:", hashlib.sha256(b).hexdigest())
print("Identical slots:", a == b)
print("Trailing padding:", len(a[192*512:]))
print("Nonzero trailing bytes:", sum(x != 0 for x in a[192*512:]))
PY
```

Observed integrity hashes:

- Segment 0, including 1168 bytes of alignment padding: 4065d60b75315340de3a41b013c1bb38e28623e6bae3098c1f1ae7dc5e432391
- Segment 1: 575502421d176e1e81825f3aab1020e17f4fefceb274b936676a68e7a24d05b3

Both stored hashes equal ordinary SHA-256 over the allocated segment contents. Both examined key/signature areas contain zero nonzero bytes. A hash provides integrity metadata, not authentication against a trusted key. The empty fields do not establish the hardware secure-boot state.

Both slots have identical SHA-256:

    103cb214f32057c83e0a9cc4490478fe5e43c761ca9b4f600d47f276ee2f3cb5

Each slot uses 98304 bytes (96 KiB), followed by 1998848 zero bytes. The observed duplicated data does not establish the loader's fallback behavior. We preserve the stock allocation and copy count for reference reproduction, rather than assuming they can be safely reduced.

## 6. The failed first assembly attempt

Instead of executing a precompiled Rockchip trust_merger utility, we chose to implement a narrowly scoped reference assembler using Python's standard library, guided by the published container structure and observed layout.

The first implementation filled the integrity record as follows:

```python
struct.pack_into("<32sIIII", slot, 0x320 + i*48,
                 hashlib.sha256(payload).digest(),
                 address, 0, 0, 0)
```

The historical public structure labeled the final three words as reserved, so they were initially set to zero. The rest of the image was built as in section 7.

The first attempt produced the correct length (4194304 bytes) and used length (98304 bytes per slot), but not the correct hash.

    First attempt slot SHA-256: 03f0d403d6fd721e8b87b67db773e526cd4496b0746526d63ffe941d4a598cb4
    First attempt image SHA-256: 50ef79217f7a60d7ca251762534d1df03a476f0343097048399b8c7cdea1a944

cmp reported the first mismatch at byte 837 (one-based), corresponding to zero-based offset 0x344.

A full comparison of the first 2 MiB slot showed exactly two different bytes:

```text
Offset     Stock  Ours
0x000344   a4     00
0x000374   18     00
```

To investigate rather than blindly copy these bytes, the four words following each integrity hash were decoded from stock:

```bash
python - "$IMG" <<'PY'
import sys, struct
with open(sys.argv[1], "rb") as f:
    f.seek(24576 * 512)
    h = f.read(2048)
for i in range(2):
    words = struct.unpack_from("<4I", h, 0x340+i*48)
    print(f"Component {i}:", " ".join(f"0x{x:08x}" for x in words))
PY
```

Observed:

```text
Component 0: 0x00040000 0x000000a4 0x00000000 0x00000000
Component 1: 0xff0e0000 0x00000018 0x00000000 0x00000000
```

0xa4 = 164 = 83968 / 512.
0x18 = 24 = 12288 / 512.

Both unexplained words equal the allocated segment length in sectors, already available in our generated component table. The observed format therefore duplicates the size in the integrity metadata. This interpretation accounts for the bytes, but the precise historical implementation and the loader's use of this duplicated field remain unconfirmed.

The experiment corrected the independently generated slot by copying the **calculated sector counts from its own component table**, not by copying stock bytes:

```python
for i in range(2):
    sectors = struct.unpack_from("<I", slot, 0x488+i*16)[0]
    struct.pack_into("<I", slot, 0x344+i*48, sectors)
image = slot + slot
```

The corrected image matched the entire stock region exactly.

## 7. Reproduce the final image without stock firmware

Use the pinned ELF download from section 3. Python 3 is sufficient for packaging; the reference inspection additionally uses curl, file, binutils (readelf and strings), xxd and coreutils. Python's exact installed version was not recorded during the experiment.

The following consolidates the original assembler and its verified correction. This consolidated form has not been separately executed end-to-end on the owner's host. It is a reference assembler for this exact ELF and layout, not a general ELF parser, signed-image generator or production build tool.

```bash
TRUST_WORK=$(mktemp -d /tmp/rpp-trust.XXXXXX)
python - "$BL31" "$TRUST_WORK" <<'PY'
import sys, struct, hashlib
from pathlib import Path

elf = Path(sys.argv[1]).read_bytes()
out = Path(sys.argv[2])

assert hashlib.sha256(elf).hexdigest() == "58bc164f9bab8e4f121317c113222d359e8b6aba505fbc7ada3fa28ae283e89e"

slot = bytearray(2 * 1024 * 1024)

# Main header: tag, version, flags, count/signature offset.
struct.pack_into("<4sIII", slot, 0,
                 b"BL3X", 0, 0x23, (2 << 16) | (0x380 // 4))

# Verified ELF file offset, file-backed size, physical load address.
segments = [
    (0x10000, 0x14370, 0x40000),
    (0x30000, 0x3000, 0xff0e0000)
]

cursor = 2048

for i, (offset, size, address) in enumerate(segments):
    payload = elf[offset:offset+size]
    assert len(payload) == size

    # Align file-backed contents to 2048 bytes.
    payload += bytes((-len(payload)) % 2048)
    sectors = len(payload) // 512

    # Integrity metadata: hash, physical address, allocated sector count,
    # followed by two zero words.
    struct.pack_into("<32sIIII", slot, 0x320 + i*48,
                     hashlib.sha256(payload).digest(),
                     address, sectors, 0, 0)

    # Component table: tag, relative storage sector, allocated sectors,
    # final zero word.
    struct.pack_into("<4sIII", slot, 0x480 + i*16,
                     b"BL31", cursor//512, sectors, 0)

    slot[cursor:cursor+len(payload)] = payload
    cursor += len(payload)

# Duplicate the complete zero-padded slot.
image = slot + slot

assert cursor == 98304
assert len(image) == 4194304
assert hashlib.sha256(slot).hexdigest() == "103cb214f32057c83e0a9cc4490478fe5e43c761ca9b4f600d47f276ee2f3cb5"
assert hashlib.sha256(image).hexdigest() == "2f781a69be59a0653b8c5991b28f7a209c0ce5209177206c9e2ecd0ba748ed89"

(out / "trust.img").write_bytes(image)
print("Used bytes per slot:", cursor)
print("Slot SHA-256:", hashlib.sha256(slot).hexdigest())
print("Image size:", len(image))
print("Image SHA-256:", hashlib.sha256(image).hexdigest())
PY
```

Expected outputs, based on the original assembly and subsequent correction:

```text
Used bytes per slot: 98304
Slot SHA-256: 103cb214f32057c83e0a9cc4490478fe5e43c761ca9b4f600d47f276ee2f3cb5
Image size: 4194304
Image SHA-256: 2f781a69be59a0653b8c5991b28f7a209c0ce5209177206c9e2ecd0ba748ed89
```

The additional assertions make the expected reference artifact explicit. No stock image is read by the assembler. It generates the header, hashes, padding and redundant copy locally, and obtains the executable contents from the pinned ELF.

## 8. Verify against the stock reference

Optional for building; requires the archived reference image. Confirm the stock image digest in section 2 before comparing.

```bash
dd if="$IMG" bs=512 skip=24576 count=8192 status=none |
cmp "$TRUST_WORK/trust.img" - && echo "COMPLETE TRUST IMAGE EXACT MATCH"
```

Observed following the correction:

```text
COMPLETE TRUST IMAGE EXACT MATCH
```

This proves byte-for-byte equivalence of the reconstructed artifact and the defined 4 MiB stock region. It does not demonstrate a source-only build or physical boot.

## Component register: BL31-001

| Property | Evidence / status |
| --- | --- |
| Component | Rockchip implementation of ARM Trusted Firmware BL31 |
| Rockchip release | V1.21 |
| Embedded version | v1.3(debug):857e9c1b4 |
| Embedded build date | 2020-08-21 11:50:33 (timezone unknown) |
| Architecture | AArch64 |
| Pinned input | bin/rk33/rk3326_bl31_v1.21.elf at 7c447ec0e8c84eb41e0961601513929571d6d905 |
| ELF SHA-256 | 58bc164f9bab8e4f121317c113222d359e8b6aba505fbc7ada3fa28ae283e89e |
| ELF size | 209616 bytes |
| File-backed payload size | 95088 bytes |
| Stock comparison | Both segments exactly matched |
| Separate BL32 payload | No entry in observed trust container |
| Source revision | Embedded identifier known; corresponding source tree not located/verified |
| Source compilation | Not established |
| License and redistribution | Not reviewed |
| Hardware validation | Not performed |
| Foundation inclusion | Undecided |

## Component register: TRUST-001

| Property | Evidence / status |
| --- | --- |
| Artifact | trust.img |
| Size | 4194304 bytes |
| SHA-256 | 2f781a69be59a0653b8c5991b28f7a209c0ce5209177206c9e2ecd0ba748ed89 |
| Placement | Sectors 24576 through 32767 inclusive |
| Packaging | Python standard library, fixed verified ELF layout |
| Copies | Two identical 2 MiB slots |
| Stock reference as assembly input | None |
| Offline verification | Exact match |
| Source-only build | Not achieved |
| Hardware validation | Not performed |

## 9. Lessons and remaining work

- ELF file length, file-backed segment length, in-memory length and on-disk allocation are different quantities.
- A firmware's own release number can differ from the version of the underlying source project.
- Published format definitions are useful hypotheses; exact comparison reveals differences between revisions.
- A failed whole-image comparison can be more informative than a successful payload-only comparison.
- The size-word interpretation is supported by both observed records and the final exact match; its precise loader semantics are still unknown.
- Investigate the embedded source revision, upstream TF-A PX30/RK3326 support, compatible source-build alternatives and license requirements. Do not conflate the open-source TF-A project with proof that the particular downloaded binary is source-reproducible.
- Investigate U-Boot and the remaining reserved regions. A complete stock-compatible boot chain is not yet assembled.
- Future physical validation is restricted to Green with a separate development SD card. Blue and Purple remain frozen.

Only the archived reference image was read. Generated artifacts remained in temporary storage. No executable firmware binaries were committed, no console or physical SD card was modified, and the final Foundation architecture has not been selected.
