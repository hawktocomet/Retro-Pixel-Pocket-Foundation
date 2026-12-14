# Chapter 1.11 — Independent clean build

Status: clean source reconstruction, compilation and physical functional validation passed on Green on 2026-12-14 (experiments 344–350). Second-build binary repeatability and independent-host validation are deferred. This supersedes the incremental compilation steps for the purpose of building the final functional U-Boot. See [physical validation](physical-validation.md) for the reference artifact and test record.

## Scope and inputs

Use the Foundation source bundle at commit bf8b393 and the upstream AmberELEC/uboot_rg351 commit recorded in upstream-commit.txt. The combined patch already includes the panel, board integration, final logo/charge/framebuffer fixes and linker compatibility fix. Apply it once, then install the separate DTS. Do not additionally apply historical patches. No previous local U-Boot build output, stock U-Boot executable, or private archive is needed to compile U-Boot and its DTBs.

Reference tool versions on Arch: AArch64 GNU GCC 16.2.0, GNU Binutils 2.47, native GCC 16.2.1, GNU Make 4.4.1, system DTC 1.8.1. The source also builds its own host tools. Install compatible native C build tools, AArch64 GNU cross compiler/binutils, Git, Python, Make and host build dependencies as required by this legacy source. Complete package/version inventory is not yet captured; do not claim a hermetic toolchain. The following assumes those tools are already available. No automatic package installation or system updates.

## 1. Retrieve and verify the published source

Run in Bash, on a development host with adequate free space. Use fresh directories. Stop on any failure. The following initial block creates only regular files and directories.

```bash
set -e
REPRO=$(mktemp -d "$HOME/rpp-repro.XXXXXX")
git clone https://github.com/hawktocomet/Retro-Pixel-Pocket-Foundation.git "$REPRO/foundation"
git -C "$REPRO/foundation" checkout --detach bf8b393
BUNDLE="$REPRO/foundation/sources/u-boot/validated"
(cd "$BUNDLE" && sha256sum -c SHA256SUMS)

git clone https://github.com/AmberELEC/uboot_rg351.git "$REPRO/upstream"
git -C "$REPRO/upstream" checkout --detach "$(cat "$BUNDLE/upstream-commit.txt")"
git -C "$REPRO/upstream" rev-parse HEAD
git -C "$REPRO/upstream" status --short
```

The upstream status must be empty and the revision cc3640ed903c6ee62398da9f021ff9b2fed65b30. The source SHA256SUMS verify against the checked-out Foundation revision, not against arbitrary current main. For interactive shells, use a subshell or script with set -e if exiting the interactive shell on failure is undesirable.

## 2. Apply canonical source changes

```bash
SRC="$REPRO/upstream"
git -C "$SRC" apply --check "$BUNDLE/uboot.patch" &&
git -C "$SRC" apply "$BUNDLE/uboot.patch" &&
cp "$BUNDLE/rppocket-uboot.dts" "$SRC/arch/arm/dts/rppocket-uboot.dts" &&
git -C "$SRC" diff --check

git -C "$SRC" status --short
git -C "$SRC" diff --binary --abbrev=7 HEAD | cmp - "$BUNDLE/uboot.patch"
cmp "$BUNDLE/rppocket-uboot.dts" "$SRC/arch/arm/dts/rppocket-uboot.dts"
```

Expect seven modified tracked files and one untracked DTS. Preserve the exact tested source, including cosmetic imperfections.

## 3. Record toolchain and control build metadata

U-Boot embeds build dates and version metadata. The original physical-pass binary used uncontrolled build time, so a new raw binary need not match its SHA-256. Establish a new controlled reference using the pinned upstream commit time as SOURCE_DATE_EPOCH. This is a reproducibility convention, not the actual physical test date. The effect of this variable and other metadata controls must be verified against the outputs; do not assume this older source honors every modern build convention.

```bash
export LC_ALL=C TZ=UTC
export SOURCE_DATE_EPOCH=$(git -C "$SRC" show -s --format=%ct HEAD)
export KBUILD_BUILD_USER=foundation KBUILD_BUILD_HOST=foundation
{
  printf 'SOURCE_DATE_EPOCH=%s\n' "$SOURCE_DATE_EPOCH"
  aarch64-linux-gnu-gcc --version | head -1
  aarch64-linux-gnu-ld --version | head -1
  gcc --version | head -1
  make --version | head -1
  dtc --version
  python --version
} | tee "$REPRO/toolchain.txt"
```

On Arch, additionally preserve pacman -Q output in the local evidence directory if useful; a full installed-package list is not a minimal dependency manifest.

## 4. Clean output build (optional second build for repeatability)

Use the exact validated config, not a new defconfig. The compiler flags and EFI linker correction were required by the observed modern toolchain. Build both the raw executable and DTBs. Build A is the completed functional reproduction. To test binary repeatability later, change the loop to A B in a fresh workspace. Two independent empty output directories test repeatability under the same source tree, environment and host; an independent-host build is stronger.

```bash
(
set -e
for label in A; do
  BUILD="$REPRO/build-$label"
  mkdir "$BUILD"
  cp "$BUNDLE/build.config" "$BUILD/.config"
  make -C "$SRC" O="$BUILD" CROSS_COMPILE=aarch64-linux-gnu- olddefconfig >"$BUILD/configure.log" 2>&1
  cmp "$BUNDLE/build.config" "$BUILD/.config"
  make -C "$SRC" O="$BUILD" CROSS_COMPILE=aarch64-linux-gnu- \
    KCFLAGS="-std=gnu11 -Wno-error=unused-but-set-variable" \
    -j4 u-boot.bin dtbs >"$BUILD/build.log" 2>&1
  cmp "$BUNDLE/build.config" "$BUILD/.config"
  sha256sum "$BUILD/u-boot.bin" "$BUILD/dts/dt-spl.dtb" "$BUILD/arch/arm/dts/rppocket-uboot.dtb"
done
)
```

If a build fails, inspect the first errors in its build.log and preserve the evidence. Do not silently change config or source to achieve success.

## 5. Compare outputs (deferred A/B experiment)

```bash
for f in u-boot.bin dts/dt-spl.dtb arch/arm/dts/rppocket-uboot.dtb; do
  cmp "$REPRO/build-A/$f" "$REPRO/build-B/$f" &&
  printf 'MATCH %s\n' "$f" || printf 'DIFFER %s\n' "$f"
done
```

Expected DTB hashes, both confirmed by clean build A:

- Embedded dt-spl.dtb: 25856b3a6f54d34c06aaad3c4daba3a845f728f79e199698fb9a3d0cd9e896ef
- External rppocket-uboot.dtb: 9034973d2e5060201bd542c445131edddcf5e575b1dad1a2e207651f725ad6f3

Verify these and the embedded bytes in u-boot.bin before assembly. If raw binaries differ, investigate build timestamps, generated version strings, source state, path-dependent build inputs or other differences; do not call the build byte-reproducible. A matching A/B result proves repeatability under the tested conditions only.

## 6. Assemble and validate

Use the documented [IDB loader](idbloader-assembly.md) and [trusted firmware](trusted-firmware.md) reconstruction procedures with their pinned Rockchip binary inputs. For the immediate local U-Boot clean-build experiment, previously verified IDB and trust artifacts may be reused after checking hashes:

- idbloader-complete.img: d41468184b3e37bf2b5811e8e07500ceedab8fac5548ef09aabf223265df03fe
- trust.img: 2f781a69be59a0653b8c5991b28f7a209c0ce5209177206c9e2ecd0ba748ed89

Use [assembly and independent checks](bootloader-assembly.md) with build-A in place of the historical UBOOT_BUILD. Verify component placement, raw payload, header checksums and slot redundancy. The historical output hashes in that chapter refer to earlier binaries and are not expected for the new executable.

Physical validation is a separate, explicitly authorized step on Green only. Preserve its working U-Boot container and DTB, confirm SD card identity, unmount its partitions, and verify the writes. The U-Boot container occupies 4 MiB starting at byte 8388608; never write the zero-MBR assembly over an existing partition table. Keep the known-good stock Linux environment and compare normal startup, first logo, charging display quality, timeout/wake, boot from charging mode and removal shutdown. Repeat cold boots. Record actual results and hashes before declaring completion.

The full boot chain still uses proprietary early firmware inputs; this procedure does not establish a source-only bootloader or independently reproduced Linux system. Low-battery protection, failure paths, licensing, and independent-host reproducibility remain open.

## 7. Observed clean-build results — 2026-12-14

Experiments 344–347 cloned the published Foundation revision bf8b393 and a fresh upstream checkout at cc3640ed903c6ee62398da9f021ff9b2fed65b30. The four source checksums passed, and the upstream working tree was clean before patching. Applying the canonical patch and copying the DTS succeeded. The initial regenerated patch comparison differed at line 2 due to abbreviated Git object IDs; specifying --abbrev=7 made the entire patch match byte-for-byte. The DTS matched, and the expected seven modified tracked files and one untracked DTS were present.

Environment: SOURCE_DATE_EPOCH=1789939644, LC_ALL=C, TZ=UTC, KBUILD_BUILD_USER=foundation, KBUILD_BUILD_HOST=foundation. Reported tools: GCC cross 16.2.0, GNU ld 2.47, native GCC 16.2.1 20260810, GNU Make 4.4.1, DTC 1.8.1, Python 3.14.8.

Experiment 348 verified configuration equality after olddefconfig and compiled u-boot.bin and dtbs successfully in a fresh output directory. Experiment 349 used the published assembly tool and existing previously validated IDB and trust artifacts. No fresh early firmware reconstruction was performed in this run. The observed outputs were:

| Artifact | SHA-256 |
| --- | --- |
| u-boot.bin | 7fe095895587b82101a113e82c66219c5e5c13723705122bcc9042b947d34bc9 |
| dts/dt-spl.dtb | 25856b3a6f54d34c06aaad3c4daba3a845f728f79e199698fb9a3d0cd9e896ef |
| arch/arm/dts/rppocket-uboot.dtb | 9034973d2e5060201bd542c445131edddcf5e575b1dad1a2e207651f725ad6f3 |
| uboot.img | 254657adf602af05de5e477ad5acfbd310594e9400384d05d29a45d7f31c10c9 |
| bootloader-region.img | 1ef51eb4ca492d944e27d69b10864d98ce1942d950c43b113cbf83312124f177 |

Both DTBs matched the prior reference hashes. The raw executable differed from the original physical-pass binary; the precise contributors to the difference were not investigated. The second build was deliberately deferred to prioritize functional reproduction over byte-for-byte repeatability.

Experiment 350 replaced only the 4 MiB U-Boot container on Green's existing expanded SD card at byte offset 8388608 and verified the entire written container with cmp. The reconstructed external DTB already installed on the card had the same recorded hash as the clean-built DTB. Stock Linux kernel and userspace remained in place.

User-reported physical acceptance of the clean build:

- Normal startup and first Retro Pixel boot logo: pass.
- Linux startup: pass.
- Charging animation while powered off: pass.
- Charging screen timeout and restoration: pass.
- Shutdown on charger removal during charging mode: pass.

Functional reproduction from the published U-Boot source bundle is established on the development host. A second clean build, independent-host build, full early-firmware rebuild in the fresh workspace, low-battery testing, repeated cold-boot qualification and licensing review remain open. The final physical test was not a fresh first-boot partition expansion test. No independent Linux build is claimed.

Chapter 1 is complete at its functional milestone. Chapter 2 will investigate the Linux kernel.
