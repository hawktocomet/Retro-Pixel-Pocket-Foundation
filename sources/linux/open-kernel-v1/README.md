# Open Kernel V1

Physically validated on Green, December 15, 2026.
First physical boot attempt passed.

## Source provenance

- Bootloader Foundation commit: 7e5186ad63eb472616f221eb892b73cf0837da21
- Linux: 6.18.68
- Linux commit: a3c82e3f4eda6662daba4bc5b67b4078cc76aa60
- Linux source: https://git.kernel.org/pub/scm/linux/kernel/git/stable/linux.git
- BusyBox: 1.38.0
- BusyBox source: https://busybox.net/downloads/busybox-1.38.0.tar.bz2
- BusyBox source SHA256: 34f9ea6ff8636f2c9241153b9114eefa9e65674a45318ae1ef95bb5f31c53bb2
- GCC: 16.2.0
- Binutils: 2.47
- Architecture: ARM64
- BusyBox statically linked against glibc

## Physical validation

- Linux boot: PASS
- Four CPU cores: PASS
- DRAM recognition: PASS
- GPIO controller initialization: PASS
- Early UART console: PASS
- Native ttyS2 console: PASS
- Initramfs extraction: PASS
- Interactive BusyBox shell: PASS
- procfs access: PASS

## Manual U-Boot boot procedure

fatload mmc 0:1 ${kernel_addr_r} foundation-Image
fatload mmc 0:1 ${fdt_addr_r} foundation-rppocket.dtb
fatload mmc 0:1 ${ramdisk_addr_r} foundation-initramfs.cpio.gz
setenv bootargs console=ttyS2,115200n8 earlycon=uart8250,mmio32,0xff160000 rdinit=/init loglevel=7 clk_ignore_unused
booti ${kernel_addr_r} ${ramdisk_addr_r}:${filesize} ${fdt_addr_r}

## Limitations

Existing SD layout retained.
Vendor kernel and default boot configuration preserved.
No vendor kernel or rootfs used during Foundation boot.
Display, storage, audio, Wi-Fi and shutdown unvalidated.
Automatic battery control remains inhibited.
Full byte-for-byte build reproducibility not yet demonstrated.
BusyBox contains a build timestamp.
Blue and Purple untouched.
