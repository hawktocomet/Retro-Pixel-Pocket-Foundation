# Foundation roadmap and project charter

## Mission

Make the FunnyPlaying Retro Pixel Pocket (RPP) an affordable, fully open-source embedded Linux development platform for education, experimentation and customization.

The product is the platform, not a particular application. The RPP is the sole hardware target. KiddOS is one possible demonstration, not a prerequisite.

## Acceptance standard

A developer who purchases an RPP should be able to start with a blank SD card and documented public, appropriately licensed source code, build an image and boot Linux, without extracting the vendor image, downloading proprietary firmware binaries, or relying on the original developer's machine. They should be able to inspect, modify and rebuild every replaceable software component required by the platform.

The immutable silicon Boot ROM is outside project control and is the explicit exception. This is a software openness goal, not a claim that the physical hardware is open source. If other inaccessible firmware or hardware dependencies are discovered, identify them as blockers to the goal; do not quietly classify them as acceptable permanent exceptions. Define the scope of any firmware resident in peripheral hardware before claiming full openness.

## Engineering rules

- Target the RPP alone; reuse shared SoC code and upstream projects when appropriate, without taking responsibility for other handhelds.
- Choose components by source availability, licensing, RPP compatibility, simplicity and maintainability. Replace components when necessary. Dedicated board definitions and configurations are preferred to pretending to be another handheld.
- Stock firmware is investigative evidence and a recovery reference, not an input to the finished build. Publicly downloadable binary-only firmware is not equivalent to open source.
- Keep a minimal, application-agnostic base. Add hardware services and interfaces only for demonstrated needs.
- Prefer routine SD-card-based development without specialized equipment; disclose necessary diagnostic hardware or prerequisites when unavoidable.
- Understand, select, adapt, compile, validate, document. Record evidence, provenance, exact source revisions, toolchains, licenses and limitations. Organize work around meaningful milestones and explain the role of each component.
- Preserve a known-good recovery image. Use Green for experimental hardware testing; leave the Christmas KiddOS devices Blue and Purple untouched.

## Roadmap

| Stage | Objective | Status |
| --- | --- | --- |
| 1A — Reference boot chain | Identify and reconstruct the stock layout, build RPP-specific legacy U-Boot and its external device tree, validate boot and charge behavior | Functional milestone achieved |
| 1B — Open early firmware | Replace binary DDR initialization, miniloader and BL31; validate RPP-specific bootloader hardware support | Source-built TPL, SPL, TF-A and mainline U-Boot; display and fast-boot milestones physically validated on Green; power candidate remains electrically unvalidated |
| 1C — Independent boot medium | Construct partition table, boot filesystem, configuration and complete source-built boot chain without cloning or extracting stock image; validate handoff to a test payload | Outstanding |
| 2 — Linux kernel | Select, configure, compile and boot a source-built kernel | Open Kernel V1 physically validated on Green |
| 3 — RPP hardware support | Validate dedicated Linux device tree and open-source drivers for display, controls, audio, storage, power, Wi-Fi and other hardware; resolve firmware dependencies | Outstanding |
| 4 — Minimal Linux environment | Source-built initramfs, userspace, initialization and required hardware services | Outstanding |
| 5 — Independent OS image | Document and automate image generation, first-boot expansion, installation, recovery and clean-build hardware validation | Outstanding |

Stages are learning and validation milestones, not a fixed dependency graph. Work may overlap when necessary to validate hardware. No component is selected permanently merely because it was used in the reference boot chain.

## What has been achieved

The source-built mainline U-Boot RPP port and TF-A boot path replaced binary
DDR initialization and miniloader for the demonstrated boot. The dedicated
board configuration, source-built display driver, embedded logo, zero
countdown, direct SD boot, clean Linux display handoff and 250 ms panel
settling delay have passed physical validation on Green. See
[open boot v1](bootloader/open-boot-v1.md),
[open boot fast v1](bootloader/open-boot-fast-v1.md), and the
[display milestone](bootloader/open-boot-display-v1.md).

`dev/open-boot-power-v1` now builds read-only RK817 telemetry, software
voltage conversion, diagnostic power-policy integration, simulated charging
graphics/state transitions, and a separate display-only diagnostic boot
configuration. The screen shows a provisional current estimate from the
stock DT 10 mΩ setting while labeling it electrically unverified. The normal
fast-v1-based boot remains unchanged and all automatic charging,
boot-prevention and shutdown behavior remain gated. Green's live DT and
register evidence shows input-current/clamp and termination discrepancies,
disabled battery OVP and thermal foldback, and unverified physical shunt and
battery temperature sensing. See the [power candidate](bootloader/open-boot-power-v1.md),
[Green evidence](power/green-2026-12-15.md) and [RK817 audit](power/rk817-audit.md).

The stock Linux diagnostic payload remains temporary. There is not yet a
complete independently built Linux system or a clean end-to-end reproducible
SD-image build.

## Next milestones

Obtain authoritative RPP battery and board electrical documentation, then
supervise read-only PMIC and calibrated meter observations on Green. Only
after the battery limits and readings are reviewed should automatic charging,
low-battery boot protection, charger-removal shutdown, or Linux gauge handoff
be considered. Independently construct the boot medium
(stage 1C), then build the kernel and minimal userspace.

## Final release gate

All required replaceable software and assets have public, appropriately licensed sources, no stock image or proprietary downloadable firmware is required for construction, a clean documented build produces a working RPP image, and hardware validation demonstrates that the platform is usable independently of any frontend. Explicitly document remaining limitations and do not advertise full source openness until these criteria are met.

## Open Kernel V1 — December 15, 2026

Linux 6.18.68 and BusyBox 1.38.0 booted successfully
on Green on the first physical attempt.

All four CPU cores, memory, GPIO initialization,
early UART, ttyS2 and interactive userspace validated.

See [Open Kernel V1](../sources/linux/open-kernel-v1/README.md).

Next: incremental hardware enablement and independent
boot-medium construction. Automatic battery control
remains inhibited.
