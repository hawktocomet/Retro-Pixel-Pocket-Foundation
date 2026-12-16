# Open Kernel V2 - Restart

Physically validated on Green, December 15, 2026.

Base: Open Kernel V1 (d740611).

- Kernel, DTB and bootloader unchanged.
- BusyBox configuration enables CONFIG_REBOOT=y.
- Initramfs adds /bin/reboot.
- reboot -f successfully restarts through the kernel.
- DDR and U-Boot restart successfully.
- Vendor Linux 4.4.189 recovery confirmed.
- Vendor power-down routine reached.
- Foundation board-level shutdown remains unvalidated.
- Automatic battery policy remains INHIBIT.

Rebuild using the V1 procedure with this BusyBox
configuration, init script and adjusted manifest.

Complete UART log retained locally.
Committed UART evidence is intentionally filtered.
