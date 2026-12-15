# Open Boot Power v1 candidate

**Status:** source-built candidate and host-tested policy logic; not
electrically validated. Branch `dev/open-boot-power-v1`, based on the
physically validated `open-boot-fast-v1` commit
`2e071eb93b3dcde51c36b9cb124017b4f8c30af4`.

## Candidate contents

- Exact fast-v1 RPP board patch, including source-built TPL, SPL, TF-A and
  mainline U-Boot, embedded logo, zero countdown, direct SD/Extlinux boot,
  clean display handoff, and 250 ms panel settling.
- A small pure decision model in
  `sources/u-boot/open-boot-power-candidate-v1/`, compiled and tested on the
  host. It is intentionally not called by firmware or included in the U-Boot
  patch while its electrical inputs remain unvalidated.
- Host tests for invalid/unvalidated limits, failed reads, battery absence,
  synthetic low voltage, charger insertion/removal, power-button transition,
  PMIC charge faults, and ordinary boot.

The test thresholds (3.2/3.3/4.3 V) are synthetic and are not RPP limits. The
module is not an RK817 driver, calibrated telemetry, charger control, gauge
handoff, or charging screen. The compiled bootloader is the unchanged fast-v1
candidate pending safe, measured integration. See the
[research audit](../power/rk817-audit.md).

## Pins and configuration

| Component | Revision | Output |
|---|---|---|
| U-Boot | `5508406582f6f7120dce0c4b3059819a41788db2` (`Prepare v2026.10`) | TPL, SPL, U-Boot proper |
| TF-A | `145dd880fed06ed3178dc6e58af4981d9995a7ba` (`lts-v2.12.15`) | PX30 BL31 |

Exact `.config` is `sources/u-boot/open-boot-power-candidate-v1/build.config`;
the full U-Boot source diff is
`sources/u-boot/open-boot-power-candidate-v1/uboot.patch`, byte-identical to
the physically validated fast-v1 diff. The power-policy source and host tests
are separate because no firmware integration is safe yet. Required host tools
include Git, GNU Make, Python 3, AArch64 GCC/binutils (`aarch64-linux-gnu-`),
and TF-A's listed build dependencies. OP-TEE was omitted as an optional blob;
the build completed. This candidate does not recreate the historical early
firmware or full SD image, and byte-for-byte reproducibility is not claimed.

## Reproduction

From a clean checkout, after pinning sources and applying the saved patch:

```sh
set -eu
WORK=${WORK:-"$PWD/build/open-boot-power-v1"}
mkdir -p "$WORK"
git clone https://github.com/u-boot/u-boot.git "$WORK/u-boot"
git -C "$WORK/u-boot" checkout --detach 5508406582f6f7120dce0c4b3059819a41788db2
git -C "$WORK/u-boot" apply "$PWD/sources/u-boot/open-boot-power-candidate-v1/uboot.patch"
git clone https://github.com/ARM-software/arm-trusted-firmware.git "$WORK/tf-a"
git -C "$WORK/tf-a" checkout --detach 145dd880fed06ed3178dc6e58af4981d9995a7ba
make -C "$WORK/tf-a" BUILD_BASE="$WORK/tfa-build" PLAT=px30 \
  CROSS_COMPILE=aarch64-linux-gnu- DEBUG=0 bl31
mkdir -p "$WORK/uboot-build"
cp sources/u-boot/open-boot-power-candidate-v1/build.config \
  "$WORK/uboot-build/.config"
make -C "$WORK/u-boot" O="$WORK/uboot-build" \
  CROSS_COMPILE=aarch64-linux-gnu- olddefconfig
make -C "$WORK/u-boot" O="$WORK/uboot-build" \
  CROSS_COMPILE=aarch64-linux-gnu- \
  BL31="$WORK/tfa-build/px30/release/bl31/bl31.elf" -j"$(nproc)" all
```

## Host policy tests

```sh
cc -std=c11 -Wall -Wextra -Werror -pedantic \
  -Isources/u-boot/open-boot-power-candidate-v1 \
  tests/rpp_power_policy_test.c \
  sources/u-boot/open-boot-power-candidate-v1/rpp_power_policy.c \
  -o /tmp/rpp-power-policy-test
/tmp/rpp-power-policy-test
```

Tests simulate inputs. The policy source is also independently cross-compiled
with the pinned AArch64 toolchain. Neither check emulates RK817 I2C, gauge
calibration, charger control, display operation, or physical battery behavior.

## Consolidated supervised Green validation plan

Green is the only intended test device. Blue and Purple remain untouched.
Nothing below was performed during this unattended build.

1. Before powering Green, identify board revision, battery label/specification,
   chemistry, shunt resistor, thermistor/NTC wiring, PMIC revision, and stock
   boot/card identifiers. Obtain authoritative cell charge voltage/current,
   termination current, temperature limits, discharge cutoff, and input range.
   Stop if these are unavailable; do not use inherited RG351 values.
2. Preserve fast-v1 on separate storage and make a full card backup. Verify
   its hash and read-back before writing. Keep more than one recovery copy.
3. With Green off and using read-only PMIC access, capture status bits and
   compare calibrated battery voltage/current with suitable instruments.
   Check charger insertion/removal, battery presence, fault status, temperature
   telemetry, and Linux gauge handoff. Do not write PMIC registers or
   deliberately charge/discharge the battery.
4. Review readings and battery specifications before choosing any threshold.
   First validate only boot inhibition using documented limits and simulated
   invalid readings. Do not induce physical undervoltage, overtemperature,
   timeout, or overvoltage.
5. Then validate source-built charging artwork, automatic display timeout,
   power-button boot transition, and charger-removal shutdown under supervision.
   Record serial logs and label simulated versus physical results.
6. Compare fuel-gauge state and Linux power-supply sysfs before/after U-Boot.
   Reject unexplained PMIC NVRAM changes, invalid measurements, fault status,
   display errors, or boot regression. Keep fast-v1 recovery available through
   cold-boot and recovery checks.

### Later deployment/recovery command template

The current packaged binary is the unchanged fast-v1 base and has no active
power policy. Do not use it to claim power validation. For any later supervised
bootloader write, verify the SD device by model, serial and capacity, then use
the prepared sector-64 region and a read-back backup. These commands were not
run during this work.

```sh
set -eu
ROOT=/absolute/path/to/Retro-Pixel-Pocket-Foundation
BUNDLE="$ROOT/sources/u-boot/open-boot-power-candidate-v1"
CARD=/dev/disk/by-id/REPLACE_WITH_VERIFIED_GREEN_SD_CARD_ID
CANDIDATE="$BUNDLE/artifacts/bootloader-region-from-sector64.img"
BACKUP=/absolute/path/to/green-card-first-16MiB-backup.img
(
  cd "$BUNDLE"
  sha256sum -c SHA256SUMS
)
test -b "$CARD"
test -f "$CANDIDATE"
test ! -e "$BACKUP"
sudo dd if="$CARD" of="$BACKUP" bs=512 count=32768 status=progress
sha256sum "$BACKUP" "$CANDIDATE"
sudo dd if="$CANDIDATE" of="$CARD" bs=512 seek=64 count=32704 conv=fsync,notrunc status=progress
sudo dd if="$CARD" bs=512 skip=64 count=32704 status=none | cmp - "$CANDIDATE"

# Run only if recovery is required and authorized.
sudo dd if="$BACKUP" of="$CARD" bs=512 count=32768 conv=fsync,notrunc status=progress
sudo cmp -n 16777216 "$BACKUP" "$CARD"
```

The backup is a recovery artifact only after its source card is confirmed as
the known-good fast-v1 card and its hash is recorded. The candidate region
starts at sector 64 and ends before the first partition at sector 32768; it is
not a complete SD image. The current power branch build does not implement or
validate charging behavior.
