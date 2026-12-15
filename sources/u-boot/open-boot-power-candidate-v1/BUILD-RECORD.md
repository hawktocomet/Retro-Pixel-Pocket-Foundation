# Candidate build record

## Provenance

- Base milestone: `open-boot-fast-v1`, Foundation commit
  `2e071eb93b3dcde51c36b9cb124017b4f8c30af4`.
- U-Boot commit: `5508406582f6f7120dce0c4b3059819a41788db2`.
- TF-A commit: `145dd880fed06ed3178dc6e58af4981d9995a7ba`.
- `uboot.patch` and `build.config` are byte-identical to the physically
  validated fast-v1 source bundle. No board/runtime power code is in this
  patch; the policy model is separately host-tested and not linked into the
  firmware pending electrical evidence.

## Clean build

A fresh detached U-Boot worktree at the exact pin was patched, and
`git apply --check`, `git diff --check`, and `olddefconfig` succeeded. The
resulting `.config` compared byte-for-byte equal to `build.config`. TF-A was
built into a fresh output directory with `PLAT=px30`, `DEBUG=0`; mainline
U-Boot was built into a fresh output directory with `BL31=.../bl31.elf` and
`-j4 all`. TPL, SPL, `u-boot.itb`, `u-boot.bin`, and
`u-boot-rockchip.bin` were produced.

The only build note was the expected optional missing OP-TEE blob. Binman
reported the image functional with that optional blob absent. No compiler
warnings or errors appeared in the clean TF-A, U-Boot, or configuration logs.

Toolchain observed on the build host:

- `aarch64-linux-gnu-gcc`: 16.2.0
- `aarch64-linux-gnu-ld`: GNU Binutils 2.47
- native GCC: 16.2.1
- GNU Make: 4.4.1
- Python: 3.14.8

## Outputs

All build outputs and complete build logs are in `artifacts/`. SHA-256 values
are recorded in `SHA256SUMS`. These are host artifacts only; there is no
assembled SD image and no physical validation of this build.

The policy source was compiled separately with the host compiler using
`-std=c11 -Wall -Wextra -Werror -pedantic -fsanitize=address,undefined` and
with `aarch64-linux-gnu-gcc -std=gnu11 -Wall -Wextra -Werror`. The host policy
test passed under ASan/UBSan. The source carries SPDX
`GPL-2.0-or-later OR GPL-3.0-or-later`; it is original Foundation code and
contains no transplanted Rockchip, Linux, or stock asset code.

## Size and runtime expectation

The generated `u-boot.bin` is 655,176 bytes; `u-boot-rockchip.bin` is
9,116,672 bytes; TPL is 9,956 bytes; SPL is 90,905 bytes. These represent the
fast-v1 code/configuration. The power policy model is not part of these
binaries, so expected boot-time and size impact versus fast-v1 is zero. No new
delay is introduced. End-to-end boot performance remains unmeasured; the
long-term goal remains usable Linux in under five seconds.
