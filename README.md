# Retro Pixel Pocket Foundation

**Make the FunnyPlaying Retro Pixel Pocket (RPP) an affordable, fully open-source embedded Linux development platform for education, experimentation and customization.**

The RPP is our only hardware target. The Foundation is the platform, not an application or a general-purpose handheld distribution.

The goal is to make the hardware understandable, customizable, and reproducible: developers should be able to start with documented public sources, follow the build instructions, and produce a working firmware image without relying on private archives, undocumented files, or the original developer's machine.

## Project goals

- Provide a reusable foundation independent of any particular frontend.
- Document the hardware, boot process, operating system, drivers, and system services.
- Publish original source code, build scripts, configuration, patches, and documentation.
- Require publicly available, appropriately licensed source code for every replaceable software component in the finished platform.
- Make firmware builds reproducible and approachable for other developers.
- Prefer upstream projects and upstream contributions where practical.
- Identify proprietary, unavailable, or redistribution-restricted components as blockers to full openness; replace them rather than silently accepting them.

## Project boundaries

This repository owns the device foundation:

- Bootloader and boot configuration
- Linux kernel and device tree
- Hardware support and drivers
- Base operating system and system services
- Runtime and application integration interfaces
- Build system, dependency provisioning, and image generation
- Licensing, provenance, and developer documentation

It does not own a particular user interface, game library, child profile system, or frontend experience.

[Retro KiddOS](https://github.com/hawktocomet/Retro-KiddOS) is a separate project. It is intended to be one replaceable frontend that can use the Foundation's documented interfaces. The Foundation must remain useful without KiddOS.

## Open-source commitment

Our acceptance standard is a source-built platform from the immutable silicon Boot ROM handoff upward. The Boot ROM is outside our control; any additional inaccessible firmware dependency must be explicitly investigated and treated as a blocker to the full-source goal. The hardware itself is not claimed to be open-source hardware.

A developer should be able to construct a bootable SD image from scratch using documented public source code, without extracting the stock image or downloading proprietary firmware binaries. Stock firmware is a research and recovery reference, not a finished-build dependency. We may replace any component to meet this goal.

Original project code and tooling will be publicly available under clearly identified licenses. Third-party components will retain their respective licenses and attribution requirements. We will document components that cannot legally be redistributed or whose licensing remains unclear rather than silently depending on them.

Open source also means making the build process transparent: a clean checkout and documented prerequisites should be sufficient to reproduce the work.

## Current status

A dedicated mainline U-Boot RPP port with source-built TPL, SPL and TF-A BL31
successfully booted the stock Linux diagnostic payload on Green. The dedicated
RPP board configuration, embedded logo, zero countdown, direct SD boot, clean
display handoff, and 250 ms panel settling delay are physically validated.
See [open boot fast v1](docs/bootloader/open-boot-fast-v1.md).

The `open-boot-power-v1` branch adds a compiled, read-only RK817 telemetry
command, a separate display-only diagnostic boot configuration, VCALIB voltage
conversion, raw and provisional 10 mΩ current reporting, simulated power
policy and original charging artwork. The shunt conversion is explicitly
electrically unverified. It does not program the PMIC or take automatic power
actions. Charging, low-battery boot prevention and charger-removal shutdown
remain gated pending electrical evidence and supervised validation. See the
[candidate record](docs/bootloader/open-boot-power-v1.md) and
[RK817 research audit](docs/power/rk817-audit.md). A complete independently
built Linux image has not yet been established.

See the **[project charter and roadmap](docs/ROADMAP.md)** for acceptance criteria, stage status and the remaining blockers.

## Repository contents

Documentation, source code, build tooling, configuration, patches, and other project-owned materials will be organized here as the foundation develops.

See [CONTRIBUTING.md](CONTRIBUTING.md) for development principles and [docs/PROJECT-BOUNDARIES.md](docs/PROJECT-BOUNDARIES.md) for ownership boundaries.

## License

Original Foundation code is licensed under GNU GPL v3 or later. Third-party components retain their own licenses and attribution requirements. Do not assume that the license of one component applies to the entire firmware.

## Battery interface

The first reusable hardware interface is the C++ battery API in
`include/retropixel/Battery.hpp`.

The initial RK817 provider reads battery capacity, charging status, and
external power state from the device's Linux sysfs interface. Its sysfs
root can be supplied to the provider, allowing host-side tests to use
temporary files instead of physical hardware.

The API distinguishes unknown readings from confirmed states. Invalid or
unavailable capacity data is not reported as zero, and external power is
reported as disconnected only when both AC and USB status can be read and
both report offline.

### Build and test

Requirements: CMake 3.16 or newer and a C++17 compiler.

Configure and build:

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --parallel

Run tests:

    ctest --test-dir build --output-on-failure

The battery provider tests run on the host and do not require a Retro Pixel
Pocket device.

This is an initial interface and RK817 implementation, not yet a complete
firmware build or a hardware-validated release.
