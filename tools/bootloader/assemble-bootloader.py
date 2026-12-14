#!/usr/bin/env python3

import sys
import struct
import hashlib
from pathlib import Path

SECTOR = 512
SLOT = 1024 * 1024
REGION = 16 * 1024 * 1024

def pack_uboot(payload):
    payload += bytes((-len(payload)) % 4)
    size = len(payload)
    addr = 0x200000

    crc = 0
    js = 0x47C6A7E6

    for b in payload:
        crc ^= b << 24
        for _ in range(8):
            crc = ((crc << 1) ^
                   (0x04c10db7 if crc & 0x80000000 else 0)) & 0xffffffff
        js = (js ^ ((js << 5) + b + (js >> 2))) & 0xffffffff

    sha = hashlib.sha256(
        payload + struct.pack("<3I", addr, size, 32)
    ).digest()

    header = bytearray(2048)
    struct.pack_into("<8s6I32sI", header, 0,
                     b"LOADER  ", 0, 0, addr,
                     size, crc, 32, sha, js)

    slot = bytes(header) + payload
    if len(slot) > SLOT:
        raise ValueError("U-Boot exceeds slot capacity")

    return slot.ljust(SLOT, b"\0") * 4

idb = Path(sys.argv[1]).read_bytes()
uboot = pack_uboot(Path(sys.argv[2]).read_bytes())
trust = Path(sys.argv[3]).read_bytes()
out = Path(sys.argv[4])

if len(idb) != 536576 or len(trust) != 4194304:
    raise ValueError("Unexpected firmware component size")

region = bytearray(REGION)

components = [
    ("IDB loader", 64 * SECTOR, idb),
    ("U-Boot", 16384 * SECTOR, uboot),
    ("Trusted firmware", 24576 * SECTOR, trust),
]

for name, offset, data in components:
    region[offset:offset + len(data)] = data
    print(f"{name}: offset=0x{offset:08x}, bytes={len(data)}")

for name, data in [
    ("uboot.img", uboot),
    ("bootloader-region.img", region),
]:
    with (out / name).open("xb") as f:
        f.write(data)

    print(name, hashlib.sha256(data).hexdigest())
