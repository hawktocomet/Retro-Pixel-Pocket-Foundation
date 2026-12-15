# Open Boot Power v1 candidate

**Status:** compiled host-side and U-Boot candidate; not electrically validated
or deployed. Branch `dev/open-boot-power-v1`, based on physically validated
[`open-boot-fast-v1`](open-boot-fast-v1.md), Foundation commit
`2e071eb93b3dcde51c36b9cb124017b4f8c30af4`.

## Implemented

- A small read-only RK817 register reader is included in the U-Boot proper
  build. It reports battery/charger presence, voltage using the Linux VCALIB
  transform, raw signed current ADC, charge state/fault state, selected input
  and charge parameters, PMIC status, power-on source, and power-button state.
- Current conversion is available to host fixtures but gated in firmware
  until the board shunt is identified. Voltage conversion agrees with Green's
  stock Linux reading within about 4 mV in one captured sample; no independent
  meter calibration was made.
- Existing fail-closed power policy is linked into the explicit diagnostic
  command. `rpp power status` always supplies unvalidated RPP thresholds and
  reports `INHIBIT`; it cannot initiate boot, charge, or shutdown actions.
- `rpp power simulate {charging|button|unplug|timeout|wake|low|fault|invalid}`
  drives simulated transitions. Original RGB565 battery/bolt graphics are
  drawn only for explicit simulation cases, using the existing video device.
- There are no PMIC writes, automatic polling, boot-path changes, new delays,
  charging limits, gauge state mutation, or automatic power-management
  actions. No charger-control feature is enabled.

The live Green register discrepancies and safety concerns are recorded in the
[read-only evidence](../power/green-2026-12-15.md) and
[historical audit](../power/rk817-audit.md). Battery OVP and charger thermal
foldback enable bits were clear, and current calibration/shunt and battery
temperature sensing remain unverified. The candidate preserves these live
settings and does not claim electrical protection.

## Pins and exact configuration

| Component | Revision | Role |
|---|---|---|
| U-Boot | `5508406582f6f7120dce0c4b3059819a41788db2` | RPP TPL/SPL/U-Boot proper |
| TF-A | `145dd880fed06ed3178dc6e58af4981d9995a7ba` | PX30 BL31 |
| Base milestone | `2e071eb93b3dcde51c36b9cb124017b4f8c30af4` | Physically validated fast-v1 source |

The exact `.config` is `sources/u-boot/open-boot-power-candidate-v1/build.config`;
the complete U-Boot patch is `sources/u-boot/open-boot-power-candidate-v1/uboot.patch`.
The patch retains fast-v1 board/display/boot changes and adds a command plus
small telemetry, policy and UI code. TPL/SPL and panel code paths do not call
power diagnostics. Size comparisons and build logs are in the candidate bundle.
OP-TEE is an optional missing blob; binman reports the resulting image
functional without it.

## Reproduction

From the repository root, use a clean directory and the pinned public sources:

```sh
set -eu
ROOT=$PWD
WORK=${WORK:-/tmp/rpp-open-boot-power-v1-rebuild}
export SOURCE_DATE_EPOCH=1797379200
mkdir -p "$WORK"
git clone https://github.com/u-boot/u-boot.git "$WORK/u-boot"
git -C "$WORK/u-boot" checkout --detach 5508406582f6f7120dce0c4b3059819a41788db2
git -C "$WORK/u-boot" apply "$ROOT/sources/u-boot/open-boot-power-candidate-v1/uboot.patch"
git clone https://github.com/ARM-software/arm-trusted-firmware.git "$WORK/tf-a"
git -C "$WORK/tf-a" checkout --detach 145dd880fed06ed3178dc6e58af4981d9995a7ba
make -C "$WORK/tf-a" BUILD_BASE="$WORK/tfa-build" PLAT=px30 \
  CROSS_COMPILE=aarch64-linux-gnu- DEBUG=0 bl31
mkdir -p "$WORK/uboot-build"
cp "$ROOT/sources/u-boot/open-boot-power-candidate-v1/build.config" \
  "$WORK/uboot-build/.config"
make -C "$WORK/u-boot" O="$WORK/uboot-build" \
  CROSS_COMPILE=aarch64-linux-gnu- olddefconfig
cmp "$WORK/uboot-build/.config" \
  "$ROOT/sources/u-boot/open-boot-power-candidate-v1/build.config"
make -C "$WORK/u-boot" O="$WORK/uboot-build" \
  CROSS_COMPILE=aarch64-linux-gnu- \
  BL31="$WORK/tfa-build/px30/release/bl31/bl31.elf" -j"$(nproc)" all
```

Run full host regressions with `cmake -S . -B /tmp/rpp-foundation-build`,
`cmake --build /tmp/rpp-foundation-build -j4`, and
`ctest --test-dir /tmp/rpp-foundation-build --output-on-failure`. The dedicated
RK817 tests also compile with `-Wall -Wextra -Werror -pedantic`; they mock
register reads and assert that no write interface is used. Host tests and
simulation are not physical validation.

## Enabled and gated behavior

| Function | Candidate state |
|---|---|
| Read-only register telemetry and PMIC status command | Built; explicit command only |
| Battery/charger presence and power-on source decoding | Built; not used for automatic decisions |
| VCALIB voltage conversion | Built; software-correlated only |
| Current ADC conversion | Gated in firmware; shunt unknown |
| Charge state and fault reporting | Built; diagnostic only |
| Power-button handling | Status plus simulated event input; no automatic transition |
| Charging artwork, timeout/wake state machine | Explicit simulation only |
| Charger control, automatic off-mode charging, PMIC writes | Disabled |
| Low-battery boot prevention, unplug shutdown, normal boot transition | Disabled pending validated cell limits and supervised validation |
| Linux fuel-gauge state handoff | Unverified and not modified |

## Supervised Green validation plan

1. Confirm Green board revision and obtain authoritative cell chemistry,
   voltage/current/temperature limits, shunt value, thermistor/sensor wiring,
   and battery protection details. Do not infer limits from stock DT, a
   neighboring product, or the candidate's synthetic tests.
2. Preserve and verify the fast-v1 recovery card and a full read-back backup.
   Confirm card model, serial, capacity and partition layout before any write.
3. Start with read-only PMIC snapshots and independent voltage measurement.
   Compare inserted/removed charger detection and current direction without
   deliberately charging or discharging the pack. Record simulated and
   physical results separately.
4. Review electrical limits and observations before any gated behavior is
   enabled. Do not induce overvoltage, undervoltage, overtemperature, timeout,
   or battery faults. Test invalid-read failure handling with simulation.
5. If and when a separately reviewed candidate is approved, supervise the
   graphics, timeout/wake, key transition and charger-removal behavior, then
   compare Linux power-supply/gauge state and verify fast-v1 recovery.

## Later deployment and recovery procedure

No firmware is deployed by this task. The bundle's historical
`bootloader-region-from-sector64.img` belongs to the earlier fast-v1 payload;
do not deploy it as this power candidate. A supervised operator must first
rebuild this exact source and create a fresh 16,744,448-byte region by placing
the generated `u-boot-rockchip.bin` at byte 0 and zero-padding the remainder.
The commands below show that assembly and require an unused candidate path,
an independently reviewed hash, and a verified Green card identity:

```sh
set -eu
ROOT=/absolute/path/to/Retro-Pixel-Pocket-Foundation
BUNDLE="$ROOT/sources/u-boot/open-boot-power-candidate-v1"
CARD=/dev/disk/by-id/REPLACE_WITH_VERIFIED_GREEN_SD_CARD_ID
CANDIDATE=/absolute/path/to/new-power-candidate-region.img
ROCKCHIP="$BUNDLE/artifacts/u-boot-rockchip.bin"
BACKUP=/absolute/path/to/green-fast-v1-first-16MiB-backup.img
test -b "$CARD"
test -f "$ROCKCHIP"
test ! -e "$BACKUP"
test ! -e "$CANDIDATE"
truncate -s 16744448 "$CANDIDATE"
dd if="$ROCKCHIP" of="$CANDIDATE" conv=notrunc status=progress
test "$(stat -c %s "$CANDIDATE")" -eq 16744448
lsblk -o NAME,MODEL,SERIAL,SIZE,TYPE,MOUNTPOINTS "$CARD"
readlink -f "$CARD"
sudo dd if="$CARD" of="$BACKUP" bs=512 count=32768 status=progress
sha256sum "$BACKUP" "$CANDIDATE"
# Human confirms the displayed identity and hashes during supervised work.
sudo dd if="$CANDIDATE" of="$CARD" bs=512 seek=64 \
  count=32704 conv=fsync,notrunc status=progress
sudo dd if="$CARD" bs=512 skip=64 count=32704 status=none | cmp - "$CANDIDATE"

# Recovery: use only after confirming CARD is the same Green card and BACKUP
# is the verified fast-v1 first-16-MiB backup.
sudo dd if="$BACKUP" of="$CARD" bs=512 count=32768 \
  conv=fsync,notrunc status=progress
sudo cmp -n 16777216 "$BACKUP" "$CARD"
```

These are a later supervised procedure, not authorization to deploy, and were
not executed. Do not merge this electrically unvalidated candidate into main.
