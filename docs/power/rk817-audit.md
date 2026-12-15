# RPP RK817 charging and battery research audit

**Scope:** host-side audit for `open-boot-power-v1`, 2026-12-14. No console
was connected, no PMIC registers were accessed, and no battery test was
performed. Evidence classes below are kept separate.

## Evidence and provenance

| Class | Finding | Provenance and limits |
|---|---|---|
| Physically validated | Fast boot logo, zero countdown, direct SD boot, clean display handoff, and 250 ms panel settling passed on Green. | [`open-boot-fast-v1.md`](../bootloader/open-boot-fast-v1.md), image SHA-256 `f46b9300d873935dfd919da896de4cc548c8d72a0466c32b8db03a842dced063`. No battery behavior was tested. |
| Recovered configuration | Reconstructed stock RPP DT reports `design_capacity=3000`, `design_qmax=3300`, and 21 OCV entries spanning 3400–4183. | [`external-device-tree.md`](../bootloader/external-device-tree.md), compared to the archived stock RPP V1.1.3 external DTB. These are fuel-gauge inputs, not verified cell safety limits or live charger values. |
| Recovered configuration | Public RG351MP tree gives 3380/3718 capacity/qmax, OCV 3165–4000, and comments describing KPL605475, 3.1 V cutoff, 4.2 V charge voltage, 4.25 V max, 10 mΩ shunt. Public ODROID-GO Advance tree instead describes HCP775474ZC, 4.0 Ah. | `AmberELEC/uboot_rg351` commit `cc3640ed903c6ee62398da9f021ff9b2fed65b30`, `arch/arm/dts/rg351mp-uboot.dts` and `odroidgoa.dts`. This is inherited source and board documentation, not RPP electrical validation. |
| Recovered configuration | Legacy charge UI thresholds: screen-on 3045 mV, low-power 3055 mV; default auto-off screen interval 15 s. | `rg351mp-uboot.dts` and `drivers/power/charge_animation.c` at the same pin. They are another product's inherited settings; the reconstructed RPP DT does not establish them for RPP. |
| Recovered implementation | Legacy driver checks `PMIC_SYS_STS` 0xf0 bit 6 (`PLUG_IN_STS`) for charger presence, and `PMIC_CHRG_STS` 0xeb bit 7 (`BAT_EXS`) for battery presence. | `drivers/power/fuel_gauge/fg_rk817.c` at the pinned legacy revision. Read errors are not consistently propagated by this old implementation. RPP board behavior remains unmeasured. |
| Recovered implementation | Legacy code selects a 1500 mA battery-current code and USB input-current selection for AC/DC classifications; USB-only input is set to 450 mA. It selects a 4.5 V USB input clamp. | `rk817_bat_charger_setting()`, `rk817_bat_set_chrg_out()` and `rk817_bat_set_input_current()` in `fg_rk817.c`. These are actual register-write paths, distinct from display/low-power DT properties. The 4.5 V value is input clamp, not battery CV. Source code does not prove these settings were applied on RPP. |
| Upstream behavior | RK817 status encodes off, dead/precharge, trickle, CC/CV, termination, USB overvoltage, battery temperature error, and timeout. Status also reports battery overvoltage and USB present/effective. | RK817 datasheet Rev 2.1, `PMIC_CHRG_STS` 0xeb, and upstream Linux driver. Documentation does not prove RPP wiring or runtime correctness. |
| Upstream behavior | Linux reads VCALIB0/1 and applies BSP-derived voltage coefficients; the driver says their physical meaning is undocumented. Current calculation also needs the shunt divisor. | Linux `rk817_charger.c` at commit [`f155f3b3ed1af23884ffaffe8a669722b87ac9d6`](https://code.googlesource.com/linux/torvalds/linux/+/f155f3b3ed1af23884ffaffe8a669722b87ac9d6/drivers/power/supply/rk817_charger.c). This is not RPP calibration. The reconstructed RPP DT does not establish the shunt value or calibration. |
| Upstream behavior | Fast-v1 enables RK8xx PMIC and regulator support but not an RK817 fuel-gauge or charging-display driver. It cannot provide calibrated readings or gauge-state handoff. | U-Boot pin `5508406582f6f7120dce0c4b3059819a41788db2`, saved fast-v1 `.config`, and upstream `drivers/power/pmic/rk8xx.c`. Generic PMIC initialization is not an RPP charger policy. |
| Historical UI | KiddOS reads Linux power-supply sysfs and draws an indicator. It does not initialize the gauge or program charger limits. | Retro-KiddOS commit `2c70361853bfef5399415a0437a659abb76ddb9f`; battery docs commit `663995d`. |
| Unverified | Cell chemistry/manufacturer limits, NTC wiring, shunt value, calibration coefficients, termination current, Linux/U-Boot gauge NVRAM ownership, and PMIC reset/default charging state are not established for the device. | No authoritative RPP battery specification or schematic was found in the audited local sources. These need electrical documentation and supervised Green measurements. |

## DT thresholds versus register programming

The inherited `rockchip,uboot-low-power-voltage` and
`rockchip,screen-on-voltage` properties guide legacy charge-animation entry,
display, and exit decisions. They do not set RK817 charger current or battery
constant-voltage registers. The legacy gauge driver separately selects charge
current/input current and a 4.5 V input clamp. The reconstructed RPP DT's
capacity and OCV fields are fuel-gauge model inputs; they do not establish a
cell safety envelope. No source value proves that the RPP PMIC actually ran
with legacy settings.

## Historical material reviewed

- Foundation's `Build-Workspace/uboot-diag.10QRoy`: `charge-with-text.c`,
  saved build logs/config/linker map, assembly variants, and
  `validated-source.4xiNuG`.
- Reconstructed stock/candidate DT comparisons and
  `sources/u-boot/rppocket-uboot.dts`.
- Fast-v1 and display-v1 source bundles and bootloader documentation.
- KiddOS-Factory and Retro-KiddOS power/battery Git history.
- Pinned legacy `odroidgoa.dts`, `rg351mp-uboot.dts`, and RK817 gauge/charge
  implementation.

The diagnostic charge builds are compile evidence only; the archived logs do
not establish physical battery or charger validation.

## Candidate boundary

The candidate contains a pure policy function with no I/O. Host fixtures use
synthetic 3.2/3.3/4.3 V limits; these values are test data, not proposed RPP
limits. Zero-initialized or unvalidated limits and failed PMIC, presence,
voltage, or status readings return `INHIBIT`. The tests also cover battery
absence, charger insertion/removal, low voltage, power-button boot transition,
and reported charge faults.

The new code writes no PMIC registers and does not activate charging UI,
polling, off-mode charging, shutdown, or battery measurement. There is no
RPP-calibrated voltage/current implementation yet. Those features remain
blocked on board-specific evidence and supervised Green validation.

## References

- [RK817 datasheet Rev 2.1, status register](https://rockchip.fr/RK817%20datasheet%20V2.1.pdf#page=127)
- [Pinned upstream Linux RK817 charger driver](https://code.googlesource.com/linux/torvalds/linux/+/f155f3b3ed1af23884ffaffe8a669722b87ac9d6/drivers/power/supply/rk817_charger.c)
- [Upstream RK817 DT binding](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/+/refs/tags/v7.1-rc7/Documentation/devicetree/bindings/mfd/rockchip,rk817.yaml)
- [Pinned fast-v1 U-Boot source](https://github.com/u-boot/u-boot/tree/5508406582f6f7120dce0c4b3059819a41788db2)
- [Pinned historical AmberELEC U-Boot source](https://github.com/AmberELEC/uboot_rg351/tree/cc3640ed903c6ee62398da9f021ff9b2fed65b30)
