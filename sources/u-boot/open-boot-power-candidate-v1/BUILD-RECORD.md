# RK817 power and diagnostic build record

## Provenance and configurations

- Base: physically validated `open-boot-fast-v1`, Foundation commit
  `2e071eb93b3dcde51c36b9cb124017b4f8c30af4`.
- U-Boot: `5508406582f6f7120dce0c4b3059819a41788db2`.
- TF-A: `145dd880fed06ed3178dc6e58af4981d9995a7ba`.
- `uboot.patch` contains the fast-v1 board/display/boot source plus the
  read-only RK817 reader, telemetry screen and explicit diagnostic command.
- `build.config` retains the normal fast-v1 Extlinux boot command.
  `diagnostic.config` changes only `CONFIG_BOOTCOMMAND` to
  `rpp power screen`; the diagnostic build does not start Linux.
- U-Boot and TF-A source are pinned. Reproduction pins
  `SOURCE_DATE_EPOCH=1797379200`. Matching bytes also require the same
  toolchain. Host toolchain: AArch64 GCC 16.2.0, GNU Binutils 2.47, native GCC
  16.2.1, GNU Make 4.4.1 and Python 3.14.8.

## Build and verification

Both configurations were applied to clean output directories, passed
`olddefconfig` with byte-identical saved `.config` files, and built TPL, SPL
and U-Boot proper. The only binman notice was the absent optional OP-TEE blob;
the image was reported functional without it. Clean build logs are in
`artifacts/`.

The screen uses U-Boot's `UCLASS_VIDEO_CONSOLE` APIs and is directly invoked
by the diagnostic boot command, so it does not depend on serial output. It
shows voltage, signed raw current, the provisional stock-DT 10 mΩ current
estimate, battery/charger presence, charge state, power-on source, power-key
state and charge fault state for 30 one-second samples. The displayed current
conversion is explicitly electrically unverified. It makes no policy
decision and performs no power-control action.

Register addresses and fields were compared with the pinned Linux driver and
RK817 datasheet. U-Boot `pmic_reg_read()` errors are passed through. Wrong
chip ID, read failure, invalid calibration and conversion error clear the
telemetry result and fail closed. The candidate has no register-write path.
The 10 mΩ formula is the upstream Linux `ADC * 172 / 1`; for the captured raw
`-2034` it yields `-349848 µA` (rounded to `-350 mA`). Stock Linux reported
`-330 mA` in the collected sample. Neither value has independent meter
validation; no physical shunt inspection or diagnostic firmware run occurred.

The Foundation CMake build passed with all seven CTest cases. Mocked RK817,
conversion, UI-formatting, policy, error-path and existing Foundation
regression cases passed. The RK817 host test also passed under ASan/UBSan.
These tests are simulated and make no electrical safety claim.

## U-Boot sizes

| Artifact | Fast-v1 | Standard power build | Diagnostic build |
|---|---:|---:|---:|
| `u-boot.bin` | 655,176 | 663,592 | 663,544 |
| `u-boot-rockchip.bin` | 9,116,672 | 9,125,376 | 9,125,376 |
| `u-boot.itb` | 760,832 | 769,536 | 769,536 |
| TPL | 9,956 | 9,956 | 9,956 |
| SPL | 90,905 | 90,905 | 90,905 |

The additional telemetry code is in U-Boot proper. The normal configuration
has no polling, new boot delay or automatic display initialization. Only the
separate diagnostic boot command polls and draws the screen; the validated
fast-v1 default path remains configured for direct Extlinux boot.

## Padded diagnostic image

`tools/create_power_diagnostic_region.py` creates the board's existing
sector-64 reserved region: 32,704 sectors (16,744,448 bytes), diagnostic
`u-boot-rockchip.bin` at byte zero and zero padding to the end. The script
checked the prefix, output size and zero tail. The compressed artifact is
`artifacts/power-diagnostic-sector64.img.zst` (333,888 bytes).

- Diagnostic `u-boot-rockchip.bin`: SHA-256
  `2111df49736896c7b294bce21c568c755c67d4a937f997b517546fe63850e876`.
- Uncompressed padded image: SHA-256
  `6116ad2371a2fa6f508852bf5c963100fc9a32802769817ebe98bb05a03f2e6a`.
- Compressed `.zst` artifact: SHA-256
  `126c2278292c72852ed11e7dd360d5c80d63e34ee6dbe12862a2d801d7a89483`.

The compressed artifact was decompressed and compared byte-for-byte with the
generated region. The former fast-v1 sector image is retained unchanged.

SHA-256 manifests are `SHA256SUMS` and `SOURCE-SHA256SUMS`. No binary has been
deployed, no SD image was changed, and no physical validation is claimed.
