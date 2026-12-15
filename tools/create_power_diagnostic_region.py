#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Create and verify a zero-padded Green sector-64 U-Boot region."""

import hashlib
import os
import sys

SECTOR_SIZE = 512
REGION_SECTORS = 32704
REGION_SIZE = SECTOR_SIZE * REGION_SECTORS
CHUNK_SIZE = 1024 * 1024


def digest(path):
    result = hashlib.sha256()
    with open(path, "rb") as source:
        while True:
            block = source.read(CHUNK_SIZE)
            if not block:
                break
            result.update(block)
    return result.hexdigest()


def create_region(source_path, output_path):
    source_size = os.path.getsize(source_path)
    if source_size <= 0 or source_size > REGION_SIZE:
        raise ValueError("input image must fit in the reserved sector-64 region")
    if os.path.realpath(source_path) == os.path.realpath(output_path):
        raise ValueError("input and output paths must differ")

    with open(source_path, "rb") as source, open(output_path, "xb") as output:
        remaining = source_size
        while remaining:
            block = source.read(min(CHUNK_SIZE, remaining))
            if not block:
                raise IOError("input image ended unexpectedly")
            output.write(block)
            remaining -= len(block)
        remaining = REGION_SIZE - source_size
        zeros = bytes(CHUNK_SIZE)
        while remaining:
            count = min(CHUNK_SIZE, remaining)
            output.write(zeros[:count])
            remaining -= count
        output.flush()
        os.fsync(output.fileno())

    if os.path.getsize(output_path) != REGION_SIZE:
        raise IOError("generated region has the wrong byte length")
    with open(source_path, "rb") as source, open(output_path, "rb") as output:
        while True:
            block = source.read(CHUNK_SIZE)
            if not block:
                break
            if output.read(len(block)) != block:
                raise IOError("generated region does not match input image prefix")
        remaining = REGION_SIZE - source_size
        while remaining:
            block = output.read(min(CHUNK_SIZE, remaining))
            if not block or any(block):
                raise IOError("generated region padding is not all zero")
            remaining -= len(block)

    print("input bytes: %d" % source_size)
    print("region bytes: %d (%d sectors)" % (REGION_SIZE, REGION_SECTORS))
    print("input SHA-256: %s" % digest(source_path))
    print("region SHA-256: %s" % digest(output_path))


def main(argv):
    if len(argv) != 3:
        print("usage: %s U_BOOT_ROCKCHIP.BIN OUTPUT_REGION.IMG" % argv[0],
              file=sys.stderr)
        return 2
    try:
        create_region(argv[1], argv[2])
    except (OSError, ValueError) as error:
        print("image creation failed: %s" % error, file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
