# Chapter 1.10 — Physical validation on Green

Status: functional tests passed on 2026-12-14, at the scope described below. The subsequent clean build from the published source bundle and physical validation also passed; see Chapter 1.11. Blue and Purple were not used.

## Test design

The stock Retro Pixel Pocket V1.1.3 image (20251127), SHA-256 `5239be9be3de5fe0cb41451de4ae478acb574f2e9e96420b3e956127e5504acd`, length 2198863872 bytes, provided a controlled Linux environment. Its kernel, Linux DTB and SYSTEM were not replaced. The reconstructed IDB loader and trust image were byte-identical to their occupied stock regions; these depend on pinned Rockchip binary firmware. The candidate replaces the U-Boot container and external U-Boot DTB, not the Linux DTB.

Experiments 241–251 copied the stock image and replaced sectors 1–32767 with the independently assembled region, retaining the MBR. The external DTB was copied into FAT using mtools. The unusual inherited FAT geometry required MTOOLS_SKIP_CHECK=1; geometry was not changed. Recursive file comparison found only the external U-Boot DTB differed, and the storage region and MBR matched stock. The raw region was verified. FAT metadata may differ; no fsck result was recorded.

The initial test image SHA-256 was `5f988a21195152ee58306ccbc6f44252a04ca41e4a4047b30d5277ecbbe7a5d5`. It is an intermediate, not the final functional candidate.

## Experiment record

| Experiments | Observation and conclusion |
| --- | --- |
| 253–255 | Stock image flashed and read back on the authorized Green 32 GB card. Stock booted; first boot expanded STORAGE to 5 GiB and created GAMES (22.1 GiB). |
| 256–258 | Initial Foundation image flashed and verified. Linux startup succeeded. The first Retro Pixel logo was absent; the second Retro Pixel Pocket logo appeared. These are two logos in one startup, not two boot attempts. |
| 259–273 | Charging animation absent. Investigated panel and regulator code, then FAT writing and console recording as potential diagnostics. |
| 274–280 | Diagnostic build enabled CONSOLE_RECORD with 32 KiB output, added panel/display messages and a FAT export after the early rockchip_show_logo call. Build and full image readback passed; no visible startup, no partition expansion, no UBOOTDBG.TXT. |
| 281 | Restored only the original 4 MiB U-Boot region. Full-image comparison found a difference inside FAT at byte 16777282 (one-based); first 16 MiB matched the known bootable candidate. Green booted again. Battery reported full. FAT difference was not attributed to a specific cause. |
| 282–285 | Removed the FAT export invocation, retained recording and messages. Build and container readback passed; still no boot. |
| 286–288 | Restored original configuration (recording disabled), retaining other diagnostic source edits. Configuration comparison and build passed; Green booted. Enabling recording or the associated compiled code is implicated; exact mechanism unknown. Later tests used the expanded card. |
| 289–290 | Cross-tested stock and candidate U-Boot with stock and reconstructed external DTBs. See matrix below. Charger insertion with the original candidate started Linux rather than displaying charging mode. |
| 291–305 | Inspected board startup, resource loader, GPIO detection, RK817 fuel gauge and stock disassembly. Identified missing FAT logo call and a different charger gate. |
| 306–312 | Restored noninstrumented files and enabled lcd_show_logo. First logo returned with stock DTB, then with reconstructed DTB. |
| 313–317 | Removed the GPIO condition only at the charging-mode entry gate. Normal startup, both logo/OS and charging entry, timeout and boot from charging mode passed. User clarified charging image was shifted/corrupted. |
| 318–328 | Inspected BMP dimensions, text overlay and framebuffer allocation; compiled a no-text experiment but did not physically test it before the allocation correction. |
| 329–333 | Restored text and corrected framebuffer dimensions from 640x480 to 720x720. Charging image rendered correctly, but tiny unwanted text remained. |
| 334–338 | Disabled two voltage/current text draws. Charging animation looked correct, tiny text gone, screen went dark after about five seconds, normal boot succeeded. User confirmed brief power button wakes charging screen and charger removal shuts down Green. |
| 339–343 | Preserved binary, combined patch, external DTS, config and upstream revision. Local checksums verified, diff check passed, source bundle published at bf8b393. |

The initial full-card flash and subsequent U-Boot region replacements were verified by readback when reported in the experiment logs. Not every later command output was pasted; physical observations are user-reported, not automated measurements.

### Isolation matrix before corrections

| Executable | External U-Boot DTB | First logo | Linux | Charging animation |
| --- | --- | --- | --- | --- |
| Stock | Stock | Reference behavior | Pass | Reference behavior |
| Stock | Reconstructed | Pass | Pass | Pass |
| Original Foundation | Reconstructed | Absent | Pass | Absent |
| Original Foundation | Stock | Absent | Pass | Absent; charger insertion booted OS |

The cross-test isolates the original failure to the executable or its interaction with the DTB, rather than the reconstructed tree alone. After corrections the source-built U-Boot and reconstructed tree worked together. This is functional validation, not proof of exact electrical equivalence in every condition.

## Final functional changes

### Board logo and charging entry

The public rk_board_late_init had lcd_show_logo commented out. Stock disassembly at 0x2064e4 calls the function at 0x262b18, whose LCD initialization, environment filename lookup, bitmap address and FAT loading sequence correspond to lcd_show_logo. The resource-image loader is separate and does not directly read arbitrary FAT files. Re-enabling lcd_show_logo restored the first logo.

Stock charger detection at 0x206580 requests GPIO 11, calls the apparent GPIO value reader, then compares the return to -1 (cmn w0,#1; cset w0,ne). The public implementation tests the result for nonzero. Rather than copy the stock predicate, the candidate removes the GPIO gate only before charge_display, preserving the manufacture-file exclusion. The existing charge animation implementation checks the fuel-gauge/charger online status and exits if offline. Normal startup without a charger and entry with a charger passed. The earlier board_check_power path and its GPIO-based low-battery check were not modified or physically validated.

### Framebuffer allocation

The 720x720 24-bit framebuffer occupies 1555200 bytes. The public GOADV reservation was 640x480x4 = 1228800 bytes; lcd_get_mem and lcd_show_logo locate bitmap staging immediately after that reservation. The 326400-byte overlap could overwrite framebuffer or bitmap data. Stock disassembly at 0x262b7c–0x262b88 computes offset 0x1fa400 = 2073600 bytes. The candidate changes the reservation to 720x720x4 = 2073600, retaining RGB888 rendering. Charging image corruption disappeared. All stock charging BMPs are 720x720 24-bit and fit the 2 MiB bitmap buffer.

The remaining tiny text disappeared after removing the two lcd_printf calls and lcd_setfg_color from charge_show_bmp. Battery polling, voltage/current queries and charging logic remain; this is a deliberate UI simplification rather than a claim of exact stock source reconstruction. The patch retains the unused formatted strings to preserve the tested source. The GOADV reservation change applies to this dedicated RPP build; other boards have not been tested.

### Panel and diagnostic code

No additional functional panel patch or DTB changes were needed after these corrections. The observed logo, charging display and wake behavior support the reconstructed panel path. The earlier panel error handling and rollback limitations in panel-implementation.md still apply. The temporary recording/export instrumentation was removed from the source tree. Console recording remains disabled. There is no recovered diagnostic log; the precise cause of its regression remains open.

## Final observed functional acceptance

Normal boot without charger; first logo; stock OS startup; charging-mode entry; correct battery bitmap; absence of unwanted text; charging screen timeout approximately five seconds; brief power-button screen restoration; boot from charging mode (observed before the final rendering-only changes); shutdown on charger removal. First-boot partition expansion was observed on stock and the original Foundation build, not repeated from an unexpanded image with the final build.

No deliberate low-battery test, fault injection, electrical measurements, redundancy fallback test or extended reliability test was performed. Exact vendor source provenance and licensing review are outstanding. Stock kernel/userspace and binary early firmware remain dependencies. No claim of a source-only OS or byte-identical vendor U-Boot is made.

## Frozen artifacts

Observed SHA-256 from experiment 339:

| Artifact | SHA-256 |
| --- | --- |
| u-boot-physical-pass.bin | 05b7b3fc3c7247af035b8a691bb03c5a21771adbd79fab63c43c59085995f226 |
| uboot.img (4 MiB) | 09d17699408227fb392b67f2b5e479e6c9d3fc0a66ee122eeb7dbf49367a601c |
| rppocket-uboot.dtb | 9034973d2e5060201bd542c445131edddcf5e575b1dad1a2e207651f725ad6f3 |

Canonical source: [validated bundle at bf8b393](https://github.com/hawktocomet/Retro-Pixel-Pocket-Foundation/tree/bf8b393/sources/u-boot/validated), upstream cc3640ed903c6ee62398da9f021ff9b2fed65b30. The combined patch includes the seven tracked modified files and the separate DTS is the eighth source input. Do not apply historical component patches again. These fingerprints identify the tested local build; the subsequent controlled clean build passed functional testing, as recorded in Chapter 1.11. Binary repeatability remains untested.

Continue with [Chapter 1.11 — Clean build](clean-build.md).
