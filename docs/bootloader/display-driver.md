# U-Boot display driver — stock Retro Pixel Pocket behavior

**Component:** UBOOT-DRV-001  
**Related:** UBOOT-DTB-002 (external U-Boot device tree), UBOOT-PWR-001 (charging display)  
**Investigation:** 2026-12-14, offline, experiments 60–140  
**Status:** Behavioral reconstruction; no replacement driver implemented or hardware-validated. Backlight activation remains unresolved.

This chapter follows [U-Boot source compilation](https://github.com/hawktocomet/Retro-Pixel-Pocket-Foundation/blob/main/docs/bootloader/u-boot.md). It records observations and inferences separately. The goal is to preserve working board behavior before attempting optimization.

## 1. Reference inputs

- Stock Retro Pixel Pocket V1.1.3 image SHA-256: `5239be9be3de5fe0cb41451de4ae478acb574f2e9e96420b3e956127e5504acd`.
- Stock external rppocket-uboot.dtb, 58776 bytes, SHA-256: `8865d66c76f9e97f2671ce17a6263b1f8e990a05a53c17a1428f2321d431d5c1`.
- Public candidate: [AmberELEC/uboot_rg351 at cc3640ed903c6ee62398da9f021ff9b2fed65b30](https://github.com/AmberELEC/uboot_rg351/tree/cc3640ed903c6ee62398da9f021ff9b2fed65b30), newer than stock; exact vendor source revision unresolved.
- Candidate built with odroidgoa_defconfig, CONFIG_PLATFORM_ODROID_GOADV=y, GNU C11, targeted warning exception and one EFI build-rule patch as documented in the preceding chapter.
- Candidate external rg351mp-uboot.dtb: 59289 bytes. Stock and candidate have identical model, compatible strings and all 118 immediate root node names. The sorted decompiled DTS files have 3136 and 3122 lines respectively, with a 1448-line unified diff, including phandle renumbering. This is evidence of shared ancestry, not complete equivalence.

Set IMG to the archived stock image, RPP_UBOOT_DTB to the read-only reference file, and UBOOT_SRC and UBOOT_BUILD to the source and build directories from the previous chapter. No physical device is required.

```bash
DTB_WORK=$(mktemp -d /tmp/rpp-dtb.XXXXXX)
RPP_CANDIDATE="$UBOOT_BUILD/arch/arm/dts/rg351mp-uboot.dtb"
PANEL="$UBOOT_SRC/drivers/video/drm/rockchip_panel.c"
dtc -q -s -I dtb -O dts -o "$DTB_WORK/stock.dts" "$RPP_UBOOT_DTB"
dtc -q -s -I dtb -O dts -o "$DTB_WORK/rg351mp.dts" "$RPP_CANDIDATE"
diff -u "$DTB_WORK/rg351mp.dts" "$DTB_WORK/stock.dts" > "$DTB_WORK/changes.diff"
```

Diff exit status 1 is expected when differences exist. Sorting does not normalize phandles. Compare referenced node paths and properties, not just numbers.

## 2. Display hardware configuration

Stock DSI node /dsi@ff450000 is enabled; the candidate's is disabled. Both use the inherited panel compatible strings elida,kd35t133 and simple-panel-dsi. These identifiers do not establish panel identity.

| Property | RG351MP candidate | Stock RPP |
|---|---:|---:|
| hactive | 640 | 720 |
| vactive | 480 | 720 |
| width-mm | 52 | 51 |
| height-mm | 70 | 51 |
| clock-frequency | 26400000 | 35000000 |
| hback-porch | 119 | 24 |
| hfront-porch | 119 | 21 |
| hsync-len | 2 | 2 |
| vback-porch | 5 | 0 |
| vfront-porch | 13 | 0 |
| vsync-len | 2 | 5 |
| dsi,lanes | 4 | 2 |
| dsi,flags | 0xa03 | 0xa03 |
| dsi,format | 0 | 0 |
| prepare-delay-ms | 2 | 2 |
| unprepare-delay-ms | 20 | 20 |
| reset-delay-ms | 1 | 1 |
| init-delay-ms | 20 | 1 |
| enable-delay-ms | 120 | 120 |
| disable-delay-ms | 50 | 70 |

Stock nominal refresh from these timings is 35000000 / (767 * 725), approximately 62.94 Hz; this is not a measured rate. Initialization and exit command sequences differ. Full command bytes must be extracted directly from the reference DTB rather than copied from truncated terminal output:

```bash
fdtget -t bx "$RPP_UBOOT_DTB" /dsi@ff450000/panel@0 panel-init-sequence
fdtget -t bx "$RPP_UBOOT_DTB" /dsi@ff450000/panel@0 panel-exit-sequence
```

The candidate driver parses these binary properties as a sequence of three-byte headers (data type, delay in ms, payload length) and payloads. Full stock command sequence analysis remains pending.

### Custom power and GPIO properties

The stock panel references these nodes. All three GPIO specifiers have flag 1 (active low). Voltage values below come from actual regulator minimum and maximum properties, not merely names.

| Stock panel property | Phandle | Resolved target |
|---|---|---|
| lcd1v8_supply | 0x9e | /i2c@ff180000/pmic@20/regulators/LDO_REG8, 1800000 uV |
| lcd2v8_supply | 0x9d | /i2c@ff180000/pmic@20/regulators/LDO_REG7, 2800000 uV |
| backlight2v8_supply | 0x9f | /i2c@ff180000/pmic@20/regulators/LDO_REG1, 2800000 uV |
| reset-gpios | 0xa0 | /pinctrl/gpio3@ff270000, offset 0x10 (C0) |
| vspn-en | 0x5c | /pinctrl/gpio0@ff040000, offset 2 (A2) |
| back_vcc_en_gpio | 0xa0 | /pinctrl/gpio3@ff270000, offset 0x12 (C2) |
| pinctrl-0 | 0x9b | /pinctrl/lcd_rst/lcd-rst-gpio |
| backlight | 0x9c | /backlight |

LDO_REG1, LDO_REG7 and LDO_REG8 are named for the custom supplies in the stock tree, with regulator-off-in-suspend and matching suspend microvolt values. These are described settings, not measured electrical behavior. The complete regulator constraints and always-on/boot-on flags should be checked during the external DTB investigation.

The public candidate uses generic power-supply and backlight-supply instead. The five custom property names are absent from the candidate driver search, but present in stock U-Boot along with regulator-specific error messages.

```bash
git -C "$UBOOT_SRC" grep -nE 'back_vcc_en_gpio|backlight2v8_supply|lcd1v8_supply|lcd2v8_supply|vspn-en|panel-init-sequence' -- drivers
```

This is strong evidence of additional compiled driver behavior in the vendor executable.

## 3. Recover the relevant stock machine code

The stock U-Boot region starts at sector 16384, contains a 2048-byte header and has a declared aligned payload size of 1021352 bytes. Use the archived image only:

```bash
dd if="$IMG" of="$DTB_WORK/stock-uboot.bin" bs=1 \
skip=$((16384*512+2048)) count=1021352 status=none
sha256sum "$DTB_WORK/stock-uboot.bin"
aarch64-linux-gnu-objdump -D -b binary -m aarch64 --adjust-vma=0x200000 \
"$DTB_WORK/stock-uboot.bin" > "$DTB_WORK/stock-uboot.asm"
```

Verified payload SHA-256: `31c8e2d5622aeccd297f257fb0d64c624401e81b9035077fa81f37d1a25942ee`. The resulting disassembly had 243961 lines. Raw disassembly also decodes data as instructions; only corroborated code regions should be treated as functions. Addresses in this document use the static load address 0x200000, not the runtime relocated address.

```bash
strings -a -t x "$DTB_WORK/stock-uboot.bin" |
grep -E 'back_vcc_en_gpio|backlight2v8_supply|lcd1v8_supply|lcd2v8_supply|vspn-en|panel_simple_'
```

Selected string load addresses:

| Address | String |
|---|---|
| 0x2b36bb | panel_simple_prepare |
| 0x2b393f | panel_simple_unprepare |
| 0x2c8ec9 | reset-gpios |
| 0x2c8ef4 | vspn-en |
| 0x2c8f1a | back_vcc_en_gpio |
| 0x2c8f71 | lcd1v8_supply |
| 0x2c8fc3 | backlight2v8_supply |
| 0x2c90db | %s: failed to disable lcd2v8_supply |
| 0x2c90ff | %s: failed to enable lcd2v8_supply |
| 0x2c9114 | lcd2v8_supply (suffix within preceding diagnostic) |
| 0x2c9122 | %s: failed to enable backlight2v8_supply |
| 0x2c914c | failed to send on cmds: %d |

ADRP plus ADD instructions at 0x261b50/0x261b54, 0x261c38/0x261c3c and 0x261ccc/0x261cd0 resolve the shutdown, LCD supply enable and backlight supply enable diagnostics. The observed function prologues and nearby control flow identify prepare and unprepare.

### Recovered function table

The public [rockchip_panel.h](https://github.com/AmberELEC/uboot_rg351/blob/cc3640ed903c6ee62398da9f021ff9b2fed65b30/drivers/video/drm/rockchip_panel.h) defines five pointers in order: init, prepare, unprepare, enable, disable. The stock table is at 0x2ae040:

```bash
python - "$DTB_WORK/stock-uboot.bin" <<'PY'
import sys, struct
from pathlib import Path
b = Path(sys.argv[1]).read_bytes()
for name, addr in zip(("init","prepare","unprepare","enable","disable"),
                      struct.unpack_from("<5Q", b, 0x2ae040-0x200000)):
    print(name, hex(addr))
PY
```

| Function | Stock address |
|---|---|
| init | 0x260f50 |
| prepare | 0x261ba8 |
| unprepare | 0x261a00 |
| enable | 0x261258 |
| disable | 0x2611f4 |

A pointer search first found prepare and unprepare at 0x2ae048 and 0x2ae050. Relative relocation records at 0x2e96c0 and 0x2e96d8 contain the table entry address, relocation type 0x403 (R_AARCH64_RELATIVE), and corresponding function address. Stock probe instructions 0x2617c8–0x2617d0 construct the table address and store it at offset 16 in the allocated panel object. These independent observations corroborate the table.

### Function identification

| Address | Identity | Evidence |
|---|---|---|
| 0x29e904 | udelay | Near-identical instructions to named candidate function; same 10000000 us chunk limit |
| 0x255e04 | backlight_enable | Exact eight instruction match |
| 0x255e24 | backlight_disable | Exact eight instruction match |
| 0x234b2c | dev_get_platdata | Strong inference from call pattern |
| 0x234bec | dev_get_priv | Strong inference |
| 0x234bac | dev_get_uclass_platdata | Strong inference |
| 0x264390 | dm_gpio_set_value | Strong inference |
| 0x264764 | gpio_request_by_name | Strong inference, argument/property pattern |
| 0x235de4 | uclass_get_device_by_phandle | Strong inference, argument/property pattern |
| 0x26a2c0 | regulator_set_value | Strong inference |
| 0x26a568 | regulator_set_enable | Strong inference |
| 0x29ff04 | printf | Strong inference from diagnostic string calls |

Verify known symbols using aarch64-linux-gnu-nm and aarch64-linux-gnu-objdump -d --disassemble=SYMBOL on the public ELF. Addresses differ between builds; matching addresses is not an identification method.

## 4. Reconstruct data structure fields

The stock parser passes property string pointers and destination addresses to the inferred GPIO and regulator lookup APIs. Selected lookup instructions establish the following offsets in the private structure:

| Offset | Field | Evidence |
|---:|---|---|
| 0 | prepared | State test/set/clear |
| 1 | enabled | State test/set/clear |
| 8 | lcd1v8_supply | Lookup at 0x2616bc–0x2616d0 |
| 16 | backlight | Probable; call to verified backlight_disable |
| 24 | enable_gpio | Probable; generic enable GPIO diagnostic and shutdown use |
| 48 | reset_gpio | Lookup at 0x2615a4–0x2615c0 |
| 72 | vspn-en GPIO | Lookup at 0x2615ec–0x261608 |
| 96 | back_vcc_en_gpio | Lookup at 0x261634–0x261650 |
| 120 | lcd2v8_supply | Lookup at 0x2616fc–0x261710 |
| 128 | backlight2v8_supply | Lookup at 0x26173c–0x261750 |
| 136 | cmd_type | Command dispatch and parser |

The GPIO lookup arguments use index 0 and flag 2, GPIOD_IS_OUT in the candidate header. The observed lookup error handling appears to accept success and -ENOENT and reject other errors. Do not assume missing GPIOs are safe: some stock writes are unconditional. Stock GPIO behavior must still be confirmed independently.

Public rockchip_panel_plat layout is consistent with stock field access: power_invert byte at 0, bus_format at 4, bpc at 8; six u32 delays at 12 (prepare), 16 (unprepare), 20 (enable), 24 (disable), 28 (reset), 32 (init); on_cmds pointer at 40, off_cmds at 48. The effective power_invert setting has not been independently checked.

## 5. Reconstructed lifecycle

The following is a behavioral description, not recovered vendor C source. Logical GPIO values are not physical pin voltage levels. All delays are nominal software requests, not measured durations.

Read the complete relevant blocks:

```bash
sed -n '/261ba8:/,/261d40:/p' "$DTB_WORK/stock-uboot.asm"
sed -n '/261a00:/,/261ba4:/p' "$DTB_WORK/stock-uboot.asm"
sed -n '/261258:/,/2612bc:/p' "$DTB_WORK/stock-uboot.asm"
sed -n '/2611f4:/,/261254:/p' "$DTB_WORK/stock-uboot.asm"
```

### Prepare (0x261ba8)

Observed normal path after the prepared-state check:

1. Set reset GPIO (private offset 48) to logical 1 (0x261bec–0x261bf8).
2. Set VSPN GPIO (offset 72) to logical 0 (0x261bfc–0x261c04).
3. If LCD 2.8 V regulator exists, set voltage to its minimum and enable; on enable error, print diagnostic and return (0x261c08–0x261c50).
4. If LCD 1.8 V regulator exists, set voltage to its minimum and set enable to power_invert XOR 1 (0x261c54–0x261c78).
5. Fixed delay: 1000 calls to udelay(1000), nominal 1000 ms (0x261c7c–0x261c8c).
6. Set reset GPIO to logical 0 (0x261c90–0x261c98).
7. If backlight 2.8 V regulator exists, set minimum voltage and enable; on enable error, print diagnostic and return (0x261c9c–0x261cd4).
8. If on_cmds exists, dispatch by cmd_type (SPI/MCU/DSI as inferred from public implementation); print diagnostic on failure (0x261cd8–0x261d04 and branch targets through 0x261d40).
9. Set prepared byte to 1 (0x261d08–0x261d0c).

The complete preamble was not separately reproduced in this document; the function table and state test corroborate the function identity. No explicit back_vcc_en_gpio write or backlight_enable call appears in the recovered normal prepare path. The fixed delay replaces several operations in the public driver's generic prepare sequence; do not shorten it without electrical evidence and hardware validation.

### Enable (0x261258) and disable (0x2611f4)

Stock enable checks enabled, waits the configured enable delay (120 ms for stock DTB), and sets enabled. Stock disable checks enabled, waits configured disable delay (70 ms), and clears enabled. No direct backlight call or GPIO write appears in either function. This differs from the public [rockchip_panel.c](https://github.com/AmberELEC/uboot_rg351/blob/cc3640ed903c6ee62398da9f021ff9b2fed65b30/drivers/video/drm/rockchip_panel.c), which invokes backlight_enable and backlight_disable in these functions.

### Unprepare (0x261a00)

Observed normal path when prepared:

1. Dispatch off_cmds if present; print diagnostic on failure (0x261a3c–0x261a68, alternate branches after 0x261b88).
2. Call verified backlight_disable if the pointer at private offset 16 exists (0x261a6c–0x261a74).
3. Disable backlight 2.8 V regulator if present (0x261a78–0x261a84).
4. If VSPN GPIO descriptor is valid, set logical 1 (0x261a88–0x261a98).
5. Fixed 10 ms delay (10 calls to udelay(1000), 0x261a9c–0x261aac).
6. If reset GPIO is valid, set logical 1; print a vendor debug message (0x261ab0–0x261ad0). Message at 0x2c90bd: offoffoffoffoffoffoff offoff.
7. Wait configured reset delay (1 ms), then set reset GPIO to logical 0 if valid (0x261ad4–0x261b00).
8. If generic enable GPIO descriptor at offset 24 exists, set logical 0 (0x261b04–0x261b14).
9. Set back_vcc_en_gpio to logical 0 (0x261b18–0x261b20).
10. If LCD 1.8 V regulator exists, set enable to power_invert (0x261b24–0x261b30).
11. Disable LCD 2.8 V regulator if present, logging errors (0x261b34–0x261b58).
12. Wait configured unprepare delay (20 ms), clear prepared (0x261b5c–0x261b78).

These operations are not simply the reverse of preparation. Preserve ordering and timing. Error recovery and safe behavior on partial initialization require explicit design and testing; the observed vendor path is not automatically a safe or complete replacement specification.

## 6. Backlight activation — unresolved

The stock /backlight node contains compatible, pwms, brightness-levels, default-brightness-level and phandle. There is no power-supply or enable-gpios property in the listed node. The stock Linux DTB lists the same property names, but their values have not all been compared.

Stock pwms = <0xbb 0 0xf519 0>, resolving to /pwm@ff200010 (PWM1), channel 0, period 62745 ns (~15.94 kHz), polarity flag 0. PWM1 is the only PWM node with status okay among eight listed controllers. Candidate and stock PWM1 have identical property names and numeric pinctrl-0 value 0x7b; the target pin configuration itself remains to be compared.

The candidate GPIO uclass configures GPIOD_IS_OUT without GPIOD_IS_OUT_ACTIVE as logical zero, then inverts it for active-low descriptors. Thus physical high at request time is predicted for the three stock GPIOs if the stock implementation matches. This does not prove attached circuit power state. The candidate source is [gpio-uclass.c](https://github.com/AmberELEC/uboot_rg351/blob/cc3640ed903c6ee62398da9f021ff9b2fed65b30/drivers/gpio/gpio-uclass.c), dm_gpio_set_dir_flags and gpio_request_tail.

### PWM backlight driver

The stock driver name string is at 0x2c4db6. Pointer search and comparison with the named candidate ELF driver registration recovered:

| Item | Stock address/value |
|---|---|
| Driver registration | 0x2e1308 |
| Uclass ID | 0x2b |
| Compatible table | 0x2a8f40 |
| Probe | 0x256b60 |
| DT parsing | 0x256d20 |
| Private allocation | 64 bytes |
| Ops | 0x2a8f60 |
| Enable | 0x256c24 |
| Disable | 0x256b68 |

Probe consists of mov w0,#0 and ret, identical to the public probe. The hypothesis that this probe automatically activates the PWM is ruled out. The relative spacing of the functions matches the public build, but not all instruction bodies have been compared.

The stock generic backlight_enable wrapper (0x255e04) has one direct branch found, from 0x255e70, in the function corresponding to simple_panel_enable_backlight in [simple_panel.c](https://github.com/AmberELEC/uboot_rg351/blob/cc3640ed903c6ee62398da9f021ff9b2fed65b30/drivers/video/simple_panel.c). It sets a generic enable GPIO and tail-calls the wrapper. Whether this generic panel driver is used in the stock RPP display path is not established. Indirect calls are not ruled out.

Probable stock PWM APIs and observed direct call sites:

| API | Address | Call sites |
|---|---|---|
| pwm_set_invert | 0x262d3c | 0x256c7c, 0x26aa88 |
| pwm_set_config | 0x262d60 | 0x219884, 0x219904, 0x256b8c, 0x256cd0, 0x26aadc |
| pwm_set_enable | 0x262d80 | 0x256bac, 0x256ce8, 0x26aa48 |

The 0x219xxx calls resemble cmd/odroidtest.c; the 0x26aaXX calls resemble drivers/power/regulator/pwm_regulator.c. These associations are provisional, not proof of runtime use.

```bash
grep -E '\b(bl|b)[[:space:]]+0x262d(3c|60|80)\b' "$DTB_WORK/stock-uboot.asm" | head -30
git -C "$UBOOT_SRC" grep -nE 'pwm_set_(enable|config|invert)\(' -- '*.c' | head -45
```

Public rk_pwm_probe obtains the clock and sets default polarity state but does not enable output. Its stock implementation was not fully traced. Public lcd_init sets up the framebuffer and calls set_display_state(state,true); lcd_onoff also calls set_display_state. In rockchip_display.c this invokes display_set_plane/display_enable or display_disable. The public driver calls rockchip_panel_prepare, enable, disable and unprepare. The exact stock equivalents and any direct register writes or inherited pin states have not been exhaustively traced.

## 7. Charging animation and physical observations

The owner observed an illuminated boot logo during startup, and an animated filling battery indicator when plugged in and operating the power toggle. These are observations from existing use, not new experiments on any console.

The read-only stock boot partition contains logo.bmp (720x720, 24-bit) and battery_0.bmp through battery_3.bmp plus battery_fail.bmp. The stock binary includes these battery filenames and charge_display, as well as st_battery_* environment strings. The public [charge_animation.c](https://github.com/AmberELEC/uboot_rg351/blob/cc3640ed903c6ee62398da9f021ff9b2fed65b30/drivers/power/charge_animation.c) defines the same bitmap names and calls lcd_init and lcd_onoff. The public board initialization calls charge_display when CONFIG_DM_CHARGE_DISPLAY is enabled, a DC jack is detected, and its manufacture-file check does not succeed.

These observations strongly support a U-Boot charging display path, making Linux-only illumination an inadequate working explanation if the animation is indeed shown before kernel handoff. Exact stock charging entry conditions, image loading paths and timing relative to Linux remain unverified. UBOOT-PWR-001 is an open investigation item, not a proposed change to battery charging safety or power-management policy.

## 8. Decisions and open items

- Preserve vendor-observed voltage settings, GPIO ordering, command bytes and delay requests in any initial replacement. No delay optimization yet.
- Continue the external device tree investigation (UBOOT-DTB-002). Identify all meaningful node/property differences, resolve phandles and reconstruct the source with a verifiable comparison. The display subsystem is only one portion of the tree.
- No driver patch has been written. A future RPP-specific path must not change behavior for unrelated boards, and should have explicit error handling and validation.
- Backlight activation remains a blocker for claiming complete display equivalence. Potential explanations include other stock driver paths, direct hardware configuration, earlier state, or GPIO-based illumination. None has been established. Do not add a generic activation call simply to hide the gap.
- Verify the remaining inferred function identities and fields, the full stock GPIO polarity handling, initialization/exit command bytes, and charging display behavior as needed before hardware acceptance.
- Only Green with a separate development card may eventually be used for physical validation. Blue and Purple remain frozen. No hardware writes, new source modifications or deployment occurred during this investigation.

The stock executable and DTB are reference material only; this document does not distribute them. The pinned public driver source retains its original licensing; a complete licensing/provenance audit remains open.

## 9. Cross-project evidence recovered — 2026-12-14

The owner remembered that KiddOS Music Pocket Mode had required repeated investigation into physical backlight shutdown. This provides an important missing experimental constraint for section 6.

Sources:

- [KiddOS Phase 4.5 handoff, pinned revision](https://github.com/hawktocomet/Retro-KiddOS/blob/d9ae07a81f0152299a4ec1cff558d61a3bdfb1fe/docs/PHASE4.5-HANDOFF.md), including final physical acceptance and the reproducible DTB correction.
- Historical local investigation, recovered read-only by the owner: `KiddOS-release-christmas-2026/build/backlight-investigation-20261206/INVESTIGATION.md`, sections E0/E1/E2, boot-logo fade evidence, unmodified control build, and native suspend/regulator ownership (lines 1–87, 112–136). This earlier checkpoint predates final acceptance. The local archive is evidence, not a required private build input for Foundation.

### Observed results and their limits

- Original Linux DTB: the owner reported that writing bl_power=4 brightened the screen. On the inverted-polarity candidate, the owner reported no visible change entering Pocket Mode even though sysfs accepted the write and returned 4. No PWM debug sample was captured during that particular pocketed interval.
- A separate framebuffer blank experiment measured inverse PWM with duty zero and no enabled marker, while the connector remained On and panel/backlight regulators remained enabled. MPV playback time advanced. There was no optical or acoustic observation during that experiment; it is not direct proof of the physical pin state.
- The Linux driver source explains why PWM-only blanking could fail: pwm-backlight had no real supply reference, while the DSI panel owned LDO1. Full panel unprepare also affects amp_en_gpio and vcc5v_en_gpio, so it is not a suitable audio-preserving solution. System suspend is also unsuitable.
- An experimental keep-PWM-enabled-at-zero-duty kernel encountered a boot failure and a visible boot-logo fade. No retained evidence proved the precise cause or execution stage of the failed boot.
- The later accepted solution renamed LDO1 to vcc_bl, removed the panel's raw backlight2v8_supply property, and added power-supply referencing LDO1 to /backlight. The name change prevents the old Linux panel driver's fallback regulator-name lookup from retaining a real enable reference. The accepted Linux DTB also carried the earlier inverted PWM flag and ascending brightness table (1..99). The handoff records physical extinction/restoration with music playing using the original stock kernel and corrected Linux DTB. U-Boot firmware and DTB were not changed.
- Accepted Linux DTB SHA-256: `72a9e2edb56ddf5f1fb9d96c67278597683b1a5944fbdfa9462f0c3cfd1bd782`. Pre-correction inverted-polarity baseline SHA-256: `6344e58484e48881b68f63ed05904f91177ada3c5c3364e723b620eee20c300e`. Original stock KERNEL SHA-256: `3d93a7e8a2bd3e5b5a378ec8e0fcb841a85e9af1f95f62307bf41dc6629329be`.

### Revised U-Boot hypothesis

A running PWM waveform may not be necessary for illumination on this board. The historical Linux optical results and the final regulator-ownership fix suggest that enabling LDO1 and the relevant GPIO states may suffice to illuminate the backlight with PWM inactive or unconfigured. That is consistent with stock U-Boot's observed LDO1 enable during prepare and absence of explicit backlight enable during the Rockchip panel lifecycle. This is a hypothesis, not proof of the U-Boot pin state, waveform, electrical topology, or exact boot-stage activation mechanism. The earlier Linux framebuffer test did not simultaneously measure optical illumination and PWM debug state. Do not transplant the Linux regulator ownership change into U-Boot or add speculative PWM writes.

### Kernel investigation lead

The prior notes identify the candidate Linux 4.4.189 source as [rtosmos/rk3326_linux, commit 6095faa02fa1b245a83c30d7a4097f8f354ddc32](https://github.com/rtosmos/rk3326_linux/tree/6095faa02fa1b245a83c30d7a4097f8f354ddc32). Historical build used Arm GNU Toolchain 13.2.rel1 (GCC 13.2.1), preserved stock initramfs gzip, exFAT injection from branch old, and a firmware-recipe-derived configuration. Two fresh outputs of an unmodified-driver control build matched SHA-256 `8c6ec83f20af82fd8657f3186210ed63190673d0182550b79d8eaecc404c2aae`; the later handoff records that control as independently boot-tested. This is not a byte-identical stock kernel nor a source-reproduced initramfs. Recover and independently verify recipe, dependencies, config, toolchain, input hashes, licensing and build steps in the future Linux chapter instead of repeating the earlier investigation.

No new console access, firmware deployment or source changes were made while recovering these historical records.
