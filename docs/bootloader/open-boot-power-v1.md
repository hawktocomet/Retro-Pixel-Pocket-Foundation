# Open Boot Power v1 candidate

**Status:** source-built diagnostic candidate; not electrically validated
or deployed. Branch `dev/open-boot-power-v1`, based on physically validated
[`open-boot-fast-v1`](open-boot-fast-v1.md), Foundation commit
`2e071eb93b3dcde51c36b9cb124017b4f8c30af4`.

## Implemented

- A read-only RK817 register reader is included in the U-Boot proper
  build. It reports battery/charger presence, voltage using the Linux VCALIB
  transform, signed raw current ADC, charge state/fault state, selected input
  and charge parameters, PMIC status, power-on source, and power-button state.
- `rpp power screen` renders telemetry through U-Boot's video text console,
  without serial output requirements. It samples 30 times at one-second
  intervals and shows voltage, raw current, estimated current, presence,
  charge status, boot source, key state and fault state.
- The current estimate uses the stock RPP DT's `bat_res=100` 10 mΩ setting
  and the pinned Linux conversion, approximately `ADC × 172`. It is marked
  electrically unverified on screen; the physical shunt has not been
  independently inspected. Voltage conversion correlates with Green's stock
  Linux reading within about 4 mV in one sample, with no meter calibration.
- Existing fail-closed power policy is linked into the explicit diagnostic
  command. `rpp power status` always supplies unvalidated RPP thresholds and
  reports `INHIBIT`; it cannot initiate boot, charge, or shutdown actions.
- `rpp power simulate {charging|button|unplug|timeout|wake|low|fault|invalid}`
  drives simulated transitions. Original RGB565 battery/bolt graphics are
  drawn only for explicit simulation cases, using the existing video device.
- The standard build has no PMIC writes, automatic polling, boot-path changes,
  or normal-boot delays. Only the dedicated diagnostic configuration runs the
  bounded telemetry screen automatically; it does not run the Linux boot
  command. No charging limits, gauge state mutation, or automatic
  power-management actions are enabled.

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

The fast-v1-based `.config` is
`sources/u-boot/open-boot-power-candidate-v1/build.config`; the dedicated
diagnostic `.config` is `diagnostic.config`. The complete U-Boot patch is
`sources/u-boot/open-boot-power-candidate-v1/uboot.patch`.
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

For the separate diagnostic image, use a fresh output directory and
`diagnostic.config`; its only configuration change from `build.config` is
`CONFIG_BOOTCOMMAND="rpp power screen"`. This diagnostic boot stays on the
telemetry screen and does not start Linux:

```sh
mkdir -p "$WORK/diagnostic-build"
cp "$ROOT/sources/u-boot/open-boot-power-candidate-v1/diagnostic.config" \
  "$WORK/diagnostic-build/.config"
make -C "$WORK/u-boot" O="$WORK/diagnostic-build" \
  CROSS_COMPILE=aarch64-linux-gnu- olddefconfig
cmp "$WORK/diagnostic-build/.config" \
  "$ROOT/sources/u-boot/open-boot-power-candidate-v1/diagnostic.config"
make -C "$WORK/u-boot" O="$WORK/diagnostic-build" \
  CROSS_COMPILE=aarch64-linux-gnu- \
  BL31="$WORK/tfa-build/px30/release/bl31/bl31.elf" -j"$(nproc)" all
python3 "$ROOT/tools/create_power_diagnostic_region.py" \
  "$WORK/diagnostic-build/u-boot-rockchip.bin" \
  "$WORK/power-diagnostic-sector64.img"
printf '%s  %s\n' \
  6116ad2371a2fa6f508852bf5c963100fc9a32802769817ebe98bb05a03f2e6a \
  "$WORK/power-diagnostic-sector64.img" | sha256sum -c -
zstd -19 -q "$WORK/power-diagnostic-sector64.img" \
  -o "$WORK/power-diagnostic-sector64.img.zst"
zstd -t "$WORK/power-diagnostic-sector64.img.zst"
```

The pinned U-Boot PMIC uclass returns negative errors from `pmic_reg_read()`;
the adapter preserves them. Telemetry reads use the pinned Linux driver's
register addresses and big-endian 16-bit gauge values. Every read, chip-ID,
calibration and conversion error invalidates and clears the output structure.
No PMIC write API is used. The screen retains raw signed ADC and labels the
10 mΩ current estimate electrically unverified.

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
| Current ADC conversion | Provisional 10 mΩ estimate on diagnostic screen; electrically unverified; raw ADC always shown |
| Charge state and fault reporting | Built; diagnostic only |
| Power-button handling | Status plus simulated event input; no automatic transition |
| Charging artwork, timeout/wake state machine | Explicit simulation only |
| Charger control, automatic off-mode charging, PMIC writes | Disabled |
| Low-battery boot prevention, unplug shutdown, normal boot transition | Disabled pending validated cell limits and supervised validation |
| Linux fuel-gauge state handoff | Unverified and not modified |

## Supervised Green validation plan

1. Confirm Green board revision and obtain authoritative cell chemistry,
   voltage/current/temperature limits, physical shunt value, thermistor/sensor
   wiring, and battery protection details. Treat the screen's 10 mΩ current
   conversion as an unverified estimate. Do not infer cell limits from stock
   DT, a neighboring product, or synthetic tests.
2. Preserve and verify the fast-v1 recovery card and a full read-back backup.
   Confirm card model, serial, capacity and partition layout before any write.
3. Boot the dedicated diagnostic image and record the 30-sample screen for
   each naturally available power state. Compare charger insertion/removal,
   battery presence, current sign and source state with stock Linux and an
   independent meter where available. Do not deliberately charge or discharge
   the pack; stop if capacity is low, readings fail, or any fault is shown.
4. Review electrical limits and observations before any gated behavior is
   enabled. Do not induce overvoltage, undervoltage, overtemperature, timeout,
   or battery faults. Test invalid-read failure handling with simulation.
5. The diagnostic screen does not transition to the charging UI or Linux.
   Compare Linux power-supply/gauge state after restoring the known fast-v1
   image. Validate charging graphics or automatic transitions only in a
   separately reviewed candidate and supervised session.

The diagnostic image starts `rpp power screen` automatically from its saved
boot command. No serial-console command is required. The 30 one-second samples
are visible on the panel; record the displayed reading, source, key state and
whether USB was connected for that sample window. Repeat only as supervised
needed, checking battery condition between runs. For comparison after restoring
the fast-v1/Linux card, this read-only shell loop records available supply
attributes without assuming fixed supply names:

```sh
for supply in /sys/class/power_supply/*; do
  test -d "$supply" || continue
  printf '\n[%s]\n' "${supply##*/}"
  for property in online status health capacity voltage_now current_now charge_full; do
    if test -r "$supply/$property"; then
      printf '%s=' "$property"
      cat "$supply/$property"
    fi
  done
done
```

For a manually entered U-Boot prompt on a non-autostart build, the equivalent
display test is `rpp power screen`. It polls only for its bounded 30-sample
diagnostic window; `rpp power status` is the serial-oriented one-shot report.

## Later deployment and recovery procedure

No firmware is deployed by this task. The bundle's historical
`bootloader-region-from-sector64.img` is the fast-v1 payload. The new
diagnostic region is separately packaged as
`artifacts/power-diagnostic-sector64.img.zst`; the uncompressed region is
16,744,448 bytes / 32,704 sectors. The compressed artifact SHA-256 is
`126c2278292c72852ed11e7dd360d5c80d63e34ee6dbe12862a2d801d7a89483` and the
expected uncompressed image SHA-256 is
`6116ad2371a2fa6f508852bf5c963100fc9a32802769817ebe98bb05a03f2e6a`.

The following is a later supervised procedure only. It verifies the package,
decompresses into a new temporary image, checks the raw hash and exact size,
backs up the first 16 MiB of the confirmed Green card, writes sectors 64–32767,
and verifies a full read-back. It was not executed:

```sh
set -eu
ROOT=/absolute/path/to/Retro-Pixel-Pocket-Foundation
BUNDLE="$ROOT/sources/u-boot/open-boot-power-candidate-v1"
CARD=/dev/disk/by-id/REPLACE_WITH_VERIFIED_GREEN_SD_CARD_ID
CANDIDATE=/tmp/rpp-power-diagnostic-sector64.img
BACKUP=/absolute/path/to/green-fast-v1-first-16MiB-backup.img
PACKAGED="$BUNDLE/artifacts/power-diagnostic-sector64.img.zst"
test -b "$CARD"
test -f "$PACKAGED"
test ! -e "$BACKUP"
test ! -e "$CANDIDATE"
zstd -t "$PACKAGED"
zstd -d -q -c "$PACKAGED" > "$CANDIDATE"
test "$(stat -c %s "$CANDIDATE")" -eq 16744448
echo 'Expected region SHA-256: 6116ad2371a2fa6f508852bf5c963100fc9a32802769817ebe98bb05a03f2e6a'
sha256sum "$CANDIDATE"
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
