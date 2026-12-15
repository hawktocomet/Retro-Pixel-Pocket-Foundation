# RPP RK817 charging and battery research audit

**Scope:** historical source audit and read-only Green evidence for
`open-boot-power-v1`, updated 2026-12-15. Hardware observations are recorded
separately in [the Green collection](green-2026-12-15.md). No charging test,
PMIC write, or firmware deployment was performed.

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
| Physical Green observation | The labeled 105050 pack is 3.7 V, 3000 mAh / 11.1 Wh with a two-wire connector. Charger insertion on PC USB reports AC online/charging with positive current; unplugged reports discharging and negative current. | Read-only stock Linux telemetry and physical label inspection; details in [Green evidence](green-2026-12-15.md). |
| Active Green configuration | The live tree contains the RPP battery/charger properties and OCV table; phandles resolve to GPIO0_B3, GPIO2_C0, and the PX30 USB2 PHY extcon. | Retrieved from Green's active device tree; exact values and references are in [Green evidence](green-2026-12-15.md). |
| Live RK817 registers | Live `e4-e7` differ from some DT requests: input clamp/current are 4.4 V/450 mA instead of requested 4.5 V/1.5 A, and analog termination is selected at 150 mA while DT says 52. Battery OVP and charger thermal foldback bits are clear. | Read-only regmap `registers` view; decoded against RK817 Rev 2.1 and pinned Linux driver. Full decode and limits are in [Green evidence](green-2026-12-15.md). |
| Green voltage/current correlation | The pinned Linux two-point VCALIB formula converts the collected raw voltage to about 4.006 V, within 4 mV of stock sysfs 4.010 V. The stock RPP DT uses `bat_res=100`, interpreted by its BSP convention as a 10 mΩ sample resistor; the upstream formula gives about −350 mA for the captured raw ADC. | Both are software correlations only: voltage differs from Linux sysfs by about 4 mV, and the provisional current estimate differs by about 20 mA from Linux sysfs. Neither has been checked against a meter, and the board resistor has not been physically verified. The dedicated screen labels the current estimate unverified and preserves the raw ADC. |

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

The candidate includes a read-only RK817 register reader, voltage conversion
using the upstream/Linux VCALIB transform, signed current ADC and a provisional
stock-DT 10 mΩ conversion for a dedicated diagnostic screen, charge and
presence decoding, power-on source and button status, and an explicit command
integrated with fail-closed policy. `rpp power status` does not act;
`rpp power simulate ...` exercises synthetic fixtures and may draw the
original RGB565 charging artwork.

The new candidate writes no PMIC registers. Diagnostic-only polling occurs
once a second for 30 samples in the dedicated image. Charging control,
automatic off-mode entry, low-battery boot prevention, charger-removal
shutdown, and automatic power-button transitions remain gated. Synthetic
3.2/3.3/4.3 V thresholds exist only in host/simulation fixtures. The exact
enabled and gated boundary is in
[`open-boot-power-v1.md`](../bootloader/open-boot-power-v1.md).

## References

- [RK817 datasheet Rev 2.1, status register](https://rockchip.fr/RK817%20datasheet%20V2.1.pdf#page=127)
- [Pinned upstream Linux RK817 charger driver](https://code.googlesource.com/linux/torvalds/linux/+/f155f3b3ed1af23884ffaffe8a669722b87ac9d6/drivers/power/supply/rk817_charger.c)
- [Upstream RK817 DT binding](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/+/refs/tags/v7.1-rc7/Documentation/devicetree/bindings/mfd/rockchip,rk817.yaml)
- [Pinned fast-v1 U-Boot source](https://github.com/u-boot/u-boot/tree/5508406582f6f7120dce0c4b3059819a41788db2)
- [Pinned historical AmberELEC U-Boot source](https://github.com/AmberELEC/uboot_rg351/tree/cc3640ed903c6ee62398da9f021ff9b2fed65b30)
