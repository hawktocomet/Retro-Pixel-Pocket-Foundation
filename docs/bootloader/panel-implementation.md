# Chapter 1.7 — RPP U-Boot panel implementation (UBOOT-DRV-001)

Status: source implementation and incremental full compilation verified on 2026-12-14 (experiments 176–214). Hardware validation pending. This is a development candidate, not a release or a drop-in replacement.

## 1. Purpose and evidence

The external device tree describes the panel's wiring, commands and timing. The panel driver executes the power and reset sequence. The public candidate lacks the five vendor-specific properties required by the RPP.

- [U-Boot source and build baseline](u-boot.md)
- [Stock panel behavior investigation](display-driver.md)
- [Reconstructed external device tree](external-device-tree.md)
- [Exact driver patch](../../sources/u-boot/patches/rpp-panel.patch)

Public source: [AmberELEC/uboot_rg351 at cc3640ed903c6ee62398da9f021ff9b2fed65b30](https://github.com/AmberELEC/uboot_rg351/tree/cc3640ed903c6ee62398da9f021ff9b2fed65b30). The revision is a functional replacement candidate, not established as the original vendor revision. The new code extends drivers/video/drm/rockchip_panel.c. The patch contains no vendor executable or extracted binary payload. The source file's existing licensing notices remain unchanged; a broader firmware license audit is still outstanding.

The patch was produced through experiments 183, 185, 189, 192–193, 196, 198–199 and 211. Each intermediate compilation used the same existing build directory. The complete patch has 318 additions and 3 deletions in one source file.

## 2. Hardware contract

| Device-tree property | Resource | Required value |
| --- | --- | --- |
| lcd1v8_supply | RK817 LDO8 | 1800000 microvolts |
| lcd2v8_supply | RK817 LDO7 | 2800000 microvolts |
| backlight2v8_supply | RK817 LDO1 | 2800000 microvolts |
| reset-gpios | GPIO3_C0 | Active low |
| vspn-en | GPIO0_A2 | Active low |
| back_vcc_en_gpio | GPIO3_C2 | Active low |
| backlight | PWM backlight device | Required |

The five vendor-specific properties are the three custom supplies, vspn-en and back_vcc_en_gpio. The pinned candidate's tracked DTS files contained no occurrences of these names. No custom properties selects generic behavior; all five selects the RPP path; partial configurations or mixed custom/generic supply bindings are rejected. The path requires default DSI command dispatch and parsed init/exit sequences and rejects enable-gpios and explicit rockchip,cmd-type. Regulator specifiers must be one cell, voltage min/max must match the expected fixed value and regulator references must be distinct. GPIO specifiers must be three cells; active-low flags are checked after requesting output GPIOs. This is validation of the expected binding shape, not an exhaustive check of actual physical wiring.

## 3. Normal lifecycle

The observed stock sequence is reproduced using existing regulator, GPIO, backlight and DSI APIs. Logical GPIO values below are not physical voltage levels.

Prepare:

1. Reset logical 1, VSPN logical 0.
2. Configure and enable LCD 2.8 V.
3. Configure LCD 1.8 V and set enable to !power_invert.
4. Wait 1000 ms.
5. Reset logical 0.
6. Configure and enable backlight 2.8 V.
7. Send DSI initialization sequence and mark prepared on success.

Enable and disable use their configured delays (120 and 70 ms in the reconstructed RPP tree) and update software state, without directly enabling/disabling PWM. This follows recovered stock callback behavior. It does not establish the electrical mechanism of backlight illumination.

Unprepare:

1. Send DSI exit sequence.
2. Call backlight_disable and disable backlight 2.8 V.
3. Set VSPN logical 1; wait 10 ms.
4. Set reset logical 1; wait configured reset delay; set reset logical 0.
5. Set backlight VCC GPIO logical 0.
6. Set LCD 1.8 V enable to power_invert; disable LCD 2.8 V.
7. Wait configured unprepare delay and clear software prepared/enabled state.

The optional generic enable GPIO operation from the stock sequence is omitted because the RPP tree does not define it. Fixed voltage checks and DSI-only specialization are deliberate choices.

## 4. Failure handling and limitations

The RPP path checks returned statuses and acquires/releases GPIO reservations on applicable probe failures. Failed preparation latches a fault and attempts the full electrical shutdown sequence without DSI exit commands. Shutdown attempts all remaining operations and reports the first error. Any reported shutdown failure also latches a fault. Further prepare/enable requests for that driver instance are blocked after a fault. Clearing prepared/enabled flags is not confirmation that power is off.

These are defensive additions, not reconstructed vendor failure behavior. Rollback is best effort, not a per-resource transactional unwind: it may request disable for resources not yet enabled. The RK817 LDO driver uses explicit masked enable/disable register writes; repeated disable is supported by the observed software implementation. Physical behavior has not been tested. GPIO acquisition itself sets output directions and values, and freeing reservations does not guarantee reversal of electrical effects.

Known inherited limitations:

- Panel callbacks return void; display_enable can continue after a panel fault and mark the overall display enabled. The inspected callers ignore display_enable/display_disable results.
- dm_gpio_set_value checks reservation and active-low polarity but discards the low-level GPIO driver's return value. A zero return is not proof of a successful physical transition.
- display_disable calls connector and CRTC disable before panel unprepare. Delivery of DSI exit commands in this state remains unresolved; the shared sequence is not modified here.
- The fault flag is per driver instance, not a persistent hardware safety interlock. No error injection, non-RPP regression execution or hardware tests have yet been performed.
- The custom path is selected by properties, not a unique board identifier. Board selection and external DTB integration remain separate work.
- The backlight electrical mechanism and actual rail/reset timing remain unverified.

## 5. Reproduce from public source

The commands below are a consolidated recipe for a new checkout, based on the successful incremental builds, not a second executed clean build. Use a new working directory; do not apply the patch twice to the existing development checkout. No stock image or private archive is required to compile this driver candidate.

First follow the pinned source checkout in [u-boot.md section 4](u-boot.md#4-locate-and-understand-public-candidate-source). Use the observed Arch tools from section 5 (cross GCC 16.2.0, Binutils 2.47, native GCC 16.2.1, Make 4.4.1, system DTC 1.8.1). Obtain the patch directly from this repository:

```bash
PATCH="$PWD/rpp-panel.patch"
curl -fL https://raw.githubusercontent.com/hawktocomet/Retro-Pixel-Pocket-Foundation/2010b75255765f69c2105568eeff71506e6a1a59/sources/u-boot/patches/rpp-panel.patch -o "$PATCH"
echo "2fe643ebced3153572552be9445aea160a0b7b0e3c0fbe22b2e6ebd45ed25b05  $PATCH" | sha256sum -c -
git -C "$UBOOT_SRC" apply --check "$PATCH"
git -C "$UBOOT_SRC" apply "$PATCH"
git -C "$UBOOT_SRC" diff --check
```

Apply the one-line COMPAT-003 EFI Makefile correction exactly as documented in [u-boot.md section 5](u-boot.md#5-build-the-candidate-with-a-modern-toolchain). Then configure a fresh out-of-tree build and compile.

```bash
UBOOT_BUILD=$(mktemp -d "$(dirname "$UBOOT_SRC")/uboot-build.XXXXXX")
make -C "$UBOOT_SRC" O="$UBOOT_BUILD" CROSS_COMPILE=aarch64-linux-gnu- odroidgoa_defconfig
make -C "$UBOOT_SRC" O="$UBOOT_BUILD" \
CROSS_COMPILE=aarch64-linux-gnu- \
KCFLAGS="-std=gnu11 -Wno-error=unused-but-set-variable" \
-j4 u-boot.bin >"$UBOOT_BUILD/build.log" 2>&1
echo "Build exit status: $?"
tail -15 "$UBOOT_BUILD/build.log"
stat -c '%n %s bytes' "$UBOOT_BUILD/u-boot.bin"
sha256sum "$UBOOT_BUILD/u-boot.bin"
```

## 6. Observed results

All intermediate driver object builds passed; experiment 212 returned 0. Experiment 213 linked the full U-Boot executable, relocated it and appended its embedded DTB successfully, returning 0. The linker emitted a warning that u-boot has a LOAD segment with RWX permissions. No layout change was made to address it.

| Artifact | Bytes | SHA-256 |
| --- | ---: | --- |
| Earlier unmodified-panel candidate u-boot.bin | 1015375 | bc4abf4892b5ea822c6c68cfb67244a219a2ca98b912e6d380184a33d82a91ff |
| Panel candidate u-boot.bin | 1017551 | a71eab0b3fd93b70f3410ef73216c1c5757a1b7b182662fd2b9488ba2307b7ec |
| Exported rpp-panel.patch | 10059 | 2fe643ebced3153572552be9445aea160a0b7b0e3c0fbe22b2e6ebd45ed25b05 |

The patch was uploaded and independently hashed, parsed as a unified diff, and reviewed. Its Git blob SHA-1 is 1b40ff3d9dd17eba84c97820230af413e87b7d3a; the published GitHub file has the same blob ID and was read back. It is the exact exported patch, not a new implementation.

Raw binary size increased by 2176 bytes. Four-byte aligned payload size is 1017552 bytes; with a 2048-byte header it fits the previously reconstructed 1048576-byte slot, leaving 28976 bytes. Packaging of this new binary has not yet been executed. The observed binary hash records one incremental build, not a guaranteed future reproducible hash; timestamp/environment controls and clean-build comparison remain open.

## 7. Next work

Chapter 1.8: determine how to select the RPP external U-Boot DTB on the public board implementation, preserving the earlier boot architecture. Do not assume the existing RG351MP fallback identifies the RPP correctly. Then integrate and package a development image, establish a recovery path and validate only on Green after explicit hardware-test authorization. Include normal boot logo, charging animation/display cycling, and transition to Linux in eventual tests. No firmware deployment or physical device access occurred in this chapter; Blue and Purple remain frozen.
