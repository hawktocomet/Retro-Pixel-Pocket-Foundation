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
| 1B — Open early firmware | Investigate and replace binary DDR initialization, miniloader and BL31 with source-built stages; assess mainline U-Boot and Trusted Firmware-A | Next |
| 1C — Independent boot medium | Construct partition table, boot filesystem, configuration and complete source-built boot chain without cloning or extracting stock image; validate handoff to a test payload | Outstanding |
| 2 — Linux kernel | Select, configure, compile and boot a source-built kernel | Outstanding |
| 3 — RPP hardware support | Validate dedicated Linux device tree and open-source drivers for display, controls, audio, storage, power, Wi-Fi and other hardware; resolve firmware dependencies | Outstanding |
| 4 — Minimal Linux environment | Source-built initramfs, userspace, initialization and required hardware services | Outstanding |
| 5 — Independent OS image | Document and automate image generation, first-boot expansion, installation, recovery and clean-build hardware validation | Outstanding |

Stages are learning and validation milestones, not a fixed dependency graph. Work may overlap when necessary to validate hardware. No component is selected permanently merely because it was used in the reference boot chain.

## What has been achieved

The legacy U-Boot candidate is source-built and has passed physical boot logo, Linux startup and charging display tests on Green, including a clean compilation from the published source bundle. The independently packaged early firmware still depends on Rockchip binary DDR initialization, miniloader and trusted firmware; the Linux payload and boot filesystem are stock-derived. The published legacy implementation is a valuable reference, not the final open-source boot chain.

- [Physical validation](bootloader/physical-validation.md)
- [Clean build](bootloader/clean-build.md)
- [Validated legacy U-Boot sources](../sources/u-boot/validated/)

Chapter 1 is therefore reopened at stage 1B. The previous Chapter 1 completion statement applies only to the reference functional milestone, not complete source ownership.

## Next milestone: source-built early boot

Investigate the RK3326/PX30-compatible source implementations of DDR initialization (e.g. U-Boot TPL), secondary loader (e.g. U-Boot SPL) and secure monitor (e.g. Trusted Firmware-A BL31). Mainline U-Boot is a candidate, not a commitment. Confirm support for the actual RPP memory configuration, boot media and board peripherals before selecting a design. The existing display and charging work provides hardware evidence to guide any port. A source-built candidate must be tested on Green before it can replace the reference.

Byte-for-byte repeatability, independent-host validation, low-battery and fault-path testing, and full licensing audit of the reference remain outstanding. These are not silently treated as passed.

## Final release gate

All required replaceable software and assets have public, appropriately licensed sources, no stock image or proprietary downloadable firmware is required for construction, a clean documented build produces a working RPP image, and hardware validation demonstrates that the platform is usable independently of any frontend. Explicitly document remaining limitations and do not advertise full source openness until these criteria are met.
