# Open Boot Fast v1

Physically validated on Green, December 14, 2026.

## Improvements

- Embedded RPP pixel-art boot logo.
- Zero intentional boot countdown.
- Direct SD-card boot through Extlinux.
- Panel settling delay reduced from 1000ms to 250ms.
- Clean display handoff without corruption or brightness flash.

## Source

sources/u-boot/open-boot-fast-v1/

## Validated installed image SHA-256

f46b9300d873935dfd919da896de4cc548c8d72a0466c32b8db03a842dced063

## Performance observations

Stock Linux startup:
- Kernel: 5.562 seconds.
- Userspace: 14.546 seconds.
- Total: 20.109 seconds, excluding bootloader.

Foundation performance target: usable Linux in under five seconds.
Actual end-to-end boot time remains unmeasured.

## Remaining work

- Charging and battery protection.
- Independent Foundation kernel and userspace.
- Extended cold-boot reliability.
- Electrical validation.
- Binary reproducibility.

Previous baselines remain preserved.
Blue and Purple remain untouched.
