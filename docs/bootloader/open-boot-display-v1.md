# Open Boot Display v1

Physically validated on Green, December 14, 2026.

## Achievements

- Source-built PX30/RK3326 display controller support.
- MIPI DSI host and PHY support.
- Dedicated RPP panel driver.
- 720x720 framebuffer at 35 MHz pixel clock.
- RK817 display regulators and PWM backlight control.
- Stable full-screen output for 10 seconds.
- Clean visual handoff to Linux.
- Backlight power removed before PWM shutdown.

## Source

sources/u-boot/open-boot-display-v1/

This bundle contains the complete patch against pinned upstream
U-Boot, exact build configuration and pinned TF-A revision.

Use the bundled build.config for reproduction rather than the
original rppocket_defconfig alone.

## Validated installed image SHA-256

c2a9e34330bf5cab235f695a8ad336ffce5837f4481271b0baf4fa7345a13582

## Limitations

The magenta screen and 10-second boot delay are diagnostic.
Independent clean-build reproduction, extended reliability,
electrical validation and charging protection remain outstanding.

## Performance requirements

- Zero intentional boot delay.
- Direct boot without unnecessary device scanning.
- Minimize hardware initialization delays.
- Measure and optimize each boot stage.
- Initial target: usable Linux in under five seconds.

Open Boot v1 remains the independent recovery baseline.
Blue and Purple remain untouched.
