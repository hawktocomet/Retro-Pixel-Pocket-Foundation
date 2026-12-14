# Chapter 1.9 — Complete bootloader assembly

Status: offline assembly and verification passed 2026-12-14 (experiments 234–240). Not a flashable SD image; hardware validation pending.

## 1. Scope

This chapter packages the integrated source-built U-Boot and combines it with the previously reconstructed early firmware in a 16 MiB raw region. It does not create a partition table, filesystem, Linux kernel or complete operating system. The external RPP U-Boot DTB remains a separate file for the future FAT boot partition.

Inputs are produced by the procedures in:

- [DDR initialization](ddr-initialization.md)
- [Miniloader](miniloader.md)
- [IDB loader assembly](idbloader-assembly.md)
- [Trusted firmware](trusted-firmware.md)
- [U-Boot compilation and container reconstruction](u-boot.md)
- [External device tree reconstruction](external-device-tree.md)
- [Panel implementation](panel-implementation.md)
- [Board selection and integration](board-selection.md)

The IDB loader and trust image depend on pinned Rockchip binary firmware. The integrated U-Boot and external DTB are source-built candidates. This is not a source-only boot chain.

## 2. Verified input artifacts

Experiment 234 verified all sizes and SHA-256 fingerprints against earlier experiments.

| Artifact | Bytes | SHA-256 |
| --- | ---: | --- |
| idbloader-complete.img | 536576 | d41468184b3e37bf2b5811e8e07500ceedab8fac5548ef09aabf223265df03fe |
| trust.img | 4194304 | 2f781a69be59a0653b8c5991b28f7a209c0ce5209177206c9e2ecd0ba748ed89 |
| Integrated u-boot.bin | 1017103 | 6aa81bddf7b85811e448ae20957292147583ea8c1759d516c09c69dff20b4c17 |
| External rppocket-uboot.dtb | 58776 | 9034973d2e5060201bd542c445131edddcf5e575b1dad1a2e207651f725ad6f3 |

The external DTB was verified but is not inserted into the raw region. The U-Boot build hash describes the observed incremental build, not a guaranteed hash of future builds.

## 3. Layout and packaging

All sectors are 512 bytes. End sectors are exclusive.

| Range | Start sector | End sector | Length in bytes |
| --- | ---: | ---: | ---: |
| MBR placeholder (zero) | 0 | 1 | 512 |
| Reserved (zero) | 1 | 64 | 32256 |
| IDB loader | 64 | 1112 | 536576 |
| Reserved (zero) | 1112 | 16384 | 7819264 |
| U-Boot container | 16384 | 24576 | 4194304 |
| Trusted firmware | 24576 | 32768 | 4194304 |
| First boot partition (not included) | 32768 | — | — |

The new U-Boot raw binary is padded with one zero byte to 1017104 bytes. Each 1 MiB slot contains a 2048-byte LOADER header, the aligned payload, and 29424 zero padding bytes. The header uses load address 0x200000, a CRC with polynomial 0x04c10db7 and initial value zero, the JS hash with initial value 0x47C6A7E6, and SHA-256 of the aligned payload plus the little-endian load address, size and hash-length fields. Four identical slots form uboot.img. This is the same packaging algorithm previously validated against stock in u-boot.md; physical fallback behavior remains untested.

The assembly initializes a zero-filled 16 MiB buffer, writes the IDB loader at 0x8000, the U-Boot container at 0x800000 and trusted firmware at 0xc00000. No stock image bytes are read by this assembly tool.

## 4. Reproduce assembly

Published tool: [assemble-bootloader.py](../../tools/bootloader/assemble-bootloader.py), commit 5c4cbc222d744ab0bdfe08294e67141d414a28d4. Python 3 standard library only. Its 1731-byte source was reconstructed from the exact experiment script, SHA-256 checked against experiment 240, and the published Git blob c56095fad0f7a58521dc7da35530fc897de6c8f4 was read back and verified.

Set WORK, TRUST_WORK and UBOOT_BUILD to directories containing the artifacts built by the previous chapters. Check the input hashes before assembly. Use a fresh output directory containing no existing outputs.

```bash
ASSEMBLY_WORK=$(mktemp -d /tmp/rpp-assembly.XXXXXX)
curl -fL https://raw.githubusercontent.com/hawktocomet/Retro-Pixel-Pocket-Foundation/5c4cbc222d744ab0bdfe08294e67141d414a28d4/tools/bootloader/assemble-bootloader.py -o "$ASSEMBLY_WORK/assemble-bootloader.py"
echo "86c6df8f1b31207501c283630bbca6680c89d3c29dc16a48d44810f92eab5ec9  $ASSEMBLY_WORK/assemble-bootloader.py" | sha256sum -c -
```

Stop if the checksum fails. Then:

```bash
python "$ASSEMBLY_WORK/assemble-bootloader.py" \
"$WORK/idbloader-complete.img" \
"$UBOOT_BUILD/u-boot.bin" \
"$TRUST_WORK/trust.img" \
"$ASSEMBLY_WORK"

stat -c '%n %s bytes' "$ASSEMBLY_WORK"/*.img
sha256sum "$ASSEMBLY_WORK"/*.img
```

Observed outputs from experiment 236:

| Artifact | Bytes | SHA-256 |
| --- | ---: | --- |
| uboot.img | 4194304 | 9534f45564fe1e0c7747f43192d587eda540583750f9c4b6932f048473f37e4d |
| bootloader-region.img | 16777216 | 71d9744608c5e2d990d94c2025f2a115285f88d6cf143d71874c7efb650058f3 |

Identical inputs produce deterministic outputs. The script checks IDB and trust sizes and U-Boot slot capacity, uses exclusive creation rather than overwriting output files, and prints output fingerprints. It does not independently authenticate input contents, reject every malformed input (including an empty raw U-Boot), or perform atomic multi-file output creation. Use the verified inputs and fresh regular-file output directory. Do not write this region directly to a device or over an existing partition table.

## 5. Independent verification

Experiments 237–239 read back the generated files and checked placement, exact component bytes, four identical U-Boot slots, raw executable identity, zero gaps, header fields, alignment, header and slot padding, SHA-256, CRC and JS hash. The CRC was recalculated using an alternative bit-by-bit implementation.

The following consolidates the observed verification commands. IMG is optional for the stock reference comparison only; set it to the original verified stock image if available. The assembly itself does not require IMG.

```bash
python - "$ASSEMBLY_WORK" "$WORK" "$TRUST_WORK" "$UBOOT_BUILD" "${IMG:-}" <<'PY'
import sys, struct, hashlib
from pathlib import Path

a, w, t, u = map(Path, sys.argv[1:5])
region = (a / "bootloader-region.img").read_bytes()
uboot = (a / "uboot.img").read_bytes()
raw = (u / "u-boot.bin").read_bytes()
assert len(region) == 16777216
assert region[32768:569344] == (w / "idbloader-complete.img").read_bytes()
assert region[8388608:12582912] == uboot
assert region[12582912:] == (t / "trust.img").read_bytes()
assert len(uboot) == 4194304 and uboot == uboot[:1048576] * 4
assert not any(region[:32768]) and not any(region[569344:8388608])
print("Placement, redundancy and zero gaps: PASS")

slot = uboot[:1048576]
magic, ver, reserved, addr, size, crc, hlen, sha, js = struct.unpack_from("<8s6I32sI", slot)
assert (magic, ver, reserved, addr, hlen) == (b"LOADER  ", 0, 0, 0x200000, 32)
assert size == len(raw) + (-len(raw)) % 4
payload = slot[2048:2048+size]
assert payload == raw + bytes((-len(raw)) % 4)
assert not any(slot[68:2048]) and not any(slot[2048+size:])
assert sha == hashlib.sha256(payload + struct.pack("<3I", addr, size, hlen)).digest()
c, j = 0, 0x47C6A7E6
for b in payload:
    for bit in range(7, -1, -1):
        top = ((c >> 31) ^ (b >> bit)) & 1
        c = ((c << 1) & 0xffffffff) ^ (0x04c10db7 if top else 0)
    j = (j ^ ((j << 5) + b + (j >> 2))) & 0xffffffff
assert (c, j) == (crc, js)
print("U-Boot header, padding and checksums: PASS")

if sys.argv[5]:
    with open(sys.argv[5], "rb") as f:
        stock = f.read(16777216)
    assert region[512:8388608] == stock[512:8388608]
    assert region[12582912:] == stock[12582912:]
    print("Early firmware and reserved space match stock: PASS")
PY
```

This consolidated form has not separately been executed; its component checks passed in experiments 237–239. The direct stock comparisons covered sectors 1–16383 and 24576–32767, excluding the MBR and the newly built U-Boot container. Experiment 238 separately found zero nonzero sectors in both gaps (1–63 and 1112–16383). Thus all bytes outside the new U-Boot container and omitted MBR match the original region. Stock was opened read-only for reference.

## 6. Next stage and limitations

Offline reconstruction and integration are complete at the present scope. A bootable development image still requires a valid partition table, boot partition contents, the reconstructed external U-Boot DTB, and a Linux boot target. A useful first physical test would isolate the bootloader candidate against a verified stock Linux environment before replacing the kernel or userspace, subject to an explicit test plan and authorization. This is a proposed testing strategy, not yet an executed experiment.

The early Rockchip binary dependencies, clean-build verification, complete licensing audit, inherited panel and ADC failure-handling limitations, linker warning and hardware compatibility remain outstanding. The first 16 MiB file has a zero MBR; it must not be treated as a full SD image. No physical card or console was accessed or modified. Green is the only intended future test console; Blue and Purple remain frozen.
