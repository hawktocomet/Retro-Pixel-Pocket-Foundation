# Candidate build record

## Provenance

- Base: physically validated `open-boot-fast-v1`, Foundation commit
  `2e071eb93b3dcde51c36b9cb124017b4f8c30af4`.
- U-Boot: `5508406582f6f7120dce0c4b3059819a41788db2`.
- TF-A: `145dd880fed06ed3178dc6e58af4981d9995a7ba`.
- Candidate firmware delta: `uboot.patch`; exact configuration:
  `build.config`. The candidate adds the explicit RPP diagnostic command and
  telemetry/policy/UI objects to the fast-v1 source patch. Nothing invokes
  power handling on the normal boot path.
- New C files are original Foundation code, SPDX
  `GPL-2.0-or-later OR GPL-3.0-or-later`. No Rockchip/Linux driver or stock
  art code was copied. Hardware interpretation follows RK817 Rev 2.1 and the
  pinned Linux/U-Boot sources referenced in `docs/power/rk817-audit.md`.

## Build and verification

The candidate was applied to a detached worktree at the U-Boot pin. The saved
patch passes `git apply --check`; `git diff --check` is clean. AArch64 U-Boot
compiled TPL, SPL and U-Boot proper with the exact saved configuration. The
only binman notice is the expected absent optional OP-TEE blob; the image is
reported functional without it. The new firmware code has no PMIC write API.

The reproduction pins `SOURCE_DATE_EPOCH=1797379200` so U-Boot's embedded
version date is stable. Matching artifact bytes also require the pinned source
revisions, saved configuration and same toolchain. Pinned toolchain observed
on the host: AArch64 GCC 16.2.0, GNU Binutils 2.47,
native GCC 16.2.1, GNU Make 4.4.1 and Python 3.14.8. Reproduction commands
are in `docs/bootloader/open-boot-power-v1.md`.

The Foundation CMake build passed, and all seven CTest cases passed, including
mocked RK817 reads/conversions, policy transitions, UI drawing, and existing
Foundation battery, identity, capability, input, audio and display tests.
Mock tests use synthetic readings and assert no register writes. They do not
validate electrical behavior. The status command gates current conversion
because the board shunt is unknown and supplies no validated limits to the
policy.

## Size

| Artifact | Fast-v1 | Power candidate | Delta |
|---|---:|---:|---:|
| `u-boot.bin` | 655,176 | 661,288 | +6,112 bytes |
| `u-boot-rockchip.bin` | 9,116,672 | 9,122,816 | +6,144 bytes |
| `u-boot.itb` | 760,832 | 766,976 | +6,144 bytes |
| TPL | 9,956 | 9,956 | 0 |
| SPL | 90,905 | 90,905 | 0 |

The extra code is reachable only through the explicit `rpp` command. No normal
boot delay, additional polling, or display initialization was added. Hardware
runtime and end-to-end boot time remain unmeasured; fast-v1's tested behavior
is preserved in source and configuration.

## Artifacts and integrity

Host-built binaries, build logs, exact configuration, full U-Boot patch and
source files are in this directory. SHA-256 checksums are listed in
`SHA256SUMS`; `SOURCE-SHA256SUMS` covers the candidate patch, configuration,
implementation and evidence/docs. The historical fast-v1 sector-region file
is retained as historical material and is not the power candidate. No new
sector image was assembled, no firmware was deployed, and no physical power
validation is claimed.
