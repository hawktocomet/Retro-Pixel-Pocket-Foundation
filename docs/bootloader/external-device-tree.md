# External U-Boot device tree — UBOOT-DTB-002

**Date:** 2026-12-14  
**Status:** Independently compiled board description, offline comparison passed; physical validation and U-Boot integration pending.

## Reference and provenance

This chapter follows [U-Boot compilation](u-boot.md) and [display-driver reconstruction](display-driver.md). The source foundation is [AmberELEC/uboot_rg351](https://github.com/AmberELEC/uboot_rg351/tree/cc3640ed903c6ee62398da9f021ff9b2fed65b30), revision `cc3640ed903c6ee62398da9f021ff9b2fed65b30`, specifically arch/arm/dts/rg351mp-uboot.dts. It includes px30.dtsi, rk3326.dtsi, rk3326-linux.dtsi and display/GPIO/input/pinctrl bindings. Its inherited Hardkernel copyright and GPL-2.0+ notice remain in the upstream file. Exact vendor source ancestry and complete licensing review remain open.

Stock input: Retro Pixel Pocket V1.1.3 image SHA-256 `5239be9be3de5fe0cb41451de4ae478acb574f2e9e96420b3e956127e5504acd`, first FAT32 partition, rppocket-uboot.dtb SHA-256 `8865d66c76f9e97f2671ce17a6263b1f8e990a05a53c17a1428f2321d431d5c1`. No vendor binary is required to compile the reconstructed source; the stock DTB is needed only to independently repeat the comparison.

## 1. Investigation results

The public RG351MP external DTB built from odroidgoa_defconfig was 59289 bytes; stock RPP DTB was 58776 bytes. Both have 118 immediate root nodes, identical model and compatible strings. Sorted decompilations had 3122 and 3136 lines. Raw diff was 1448 lines.

Structural comparison found 447 candidate nodes and 449 stock nodes; no removed nodes. The two additions are /pinctrl/lcd_rst and its lcd-rst-gpio child. Of 242 raw changed property entries on shared nodes, 141 were rockchip,pins and 34 were phandle declarations. All 141 existing pin configuration tuples matched after resolving the fourth cell to its target node path. The new pin group configures GPIO3_C0, GPIO3_C2 and GPIO0_A2 as GPIOs with bias-disable. PWM1 uses GPIO0_B0, mux 1, bias-disable in both trees.

The reference-aware comparator reduced the remaining shared-node changes to 41 with zero errors: 25 display, 12 regulator, 3 battery, 1 chosen bootargs. The panel's inherited reset-gpios, backlight reference and all examined PWM settings already matched. IOMMU, audio, endpoints and other normalized references matched. This is evidence for the RG351MP source foundation, not proof of exact historical ancestry.

### Battery and display configuration

| Property | Public candidate | Stock RPP |
|---|---:|---:|
| design_capacity | 3380 | 3000 |
| design_qmax | 3718 | 3300 |
| OCV entries | 21 | 21 |
| First OCV value | 3165 | 3400 |
| Last OCV value | 4000 | 4183 |
| Panel width/height (mm) | 52/70 | 51/51 |
| Panel resolution | 640x480 | 720x720 |
| DSI lanes | 4 | 2 |
| Pixel clock (Hz) | 26400000 | 35000000 |

The public drivers/power/fuel_gauge/fg_rk817.c functions rk817_bat_vol_to_soc and rk817_bat_vol_to_cap interpolate the OCV table to estimate state of charge and remaining capacity. The qmax field bounds capacity. Preserve the exact vendor battery values; no new charging thresholds or battery calibration are proposed. Units and full fuel-gauge behavior have not been exhaustively audited.

The RPP display uses custom lcd1v8_supply (LDO8, 1.8 V), lcd2v8_supply (LDO7, 2.8 V) and backlight2v8_supply (LDO1, 2.8 V) properties instead of generic panel supplies. The source preserves the stock init and exit command bytes, timing, regulator suspend settings and GPIO references. See the display-driver chapter for sequencing and historical KiddOS backlight evidence. Do not transplant the Linux-specific Pocket Mode regulator correction into this U-Boot tree.

## 2. Source deliverable

[sources/u-boot/rppocket-uboot.dts](../../sources/u-boot/rppocket-uboot.dts) includes the original public board source and overrides 11 existing node groups, plus the new pinctrl group. No inherited board definitions are duplicated. The generated file is 83 newline-terminated lines (the generator counted 84 list entries including the final empty entry).

Exact source SHA-256:

```
7efc99ac43e481c1c8437bc94ed87fcabdf80ab25df471cb8ffa5f84e6925e32
```

This is a reconstruction of the observed hardware description, not recovered original vendor source.

## 3. Reproduce the DTB

Set FOUNDATION to the absolute path of a checkout of this repository and UBOOT_SRC to a checkout of the pinned public U-Boot revision. Required host tools: Git, C preprocessor, dtc, Python 3, sha256sum. The tested system DTC was 1.8.1; the bundled DTC was 1.4.5-gb1a60033. The bundled binary can be obtained from the build in the preceding U-Boot chapter.

```bash
git clone https://github.com/AmberELEC/uboot_rg351.git
UBOOT_SRC="$(realpath uboot_rg351)"
git -C "$UBOOT_SRC" checkout --detach cc3640ed903c6ee62398da9f021ff9b2fed65b30
git -C "$UBOOT_SRC" rev-parse HEAD
DTB_WORK=$(mktemp -d /tmp/rpp-dtb.XXXXXX)

sha256sum "$FOUNDATION/sources/u-boot/rppocket-uboot.dts"
cpp -nostdinc -undef -D__DTS__ -x assembler-with-cpp \
-I "$UBOOT_SRC/include" -I "$UBOOT_SRC/arch/arm/dts" \
"$FOUNDATION/sources/u-boot/rppocket-uboot.dts" \
> "$DTB_WORK/rppocket-preprocessed.dts"

dtc -q -I dts -O dtb \
-o "$DTB_WORK/rppocket-uboot.dtb" \
"$DTB_WORK/rppocket-preprocessed.dts"

sha256sum "$DTB_WORK/rppocket-uboot.dtb"
```

Expected output: 58776 bytes, SHA-256:

```
9034973d2e5060201bd542c445131edddcf5e575b1dad1a2e207651f725ad6f3
```

Optional second compiler check, using UBOOT_BUILD from the preceding chapter:

```bash
"$UBOOT_BUILD/scripts/dtc/dtc" -q -I dts -O dtb \
-o "$DTB_WORK/rppocket-bundled-dtc.dtb" \
"$DTB_WORK/rppocket-preprocessed.dts"
cmp "$DTB_WORK/rppocket-uboot.dtb" "$DTB_WORK/rppocket-bundled-dtc.dtb"
```

Both compilers produced exactly the expected SHA-256 during the recorded experiment. No independent fresh clone rebuild has been performed since publishing this source. The original source checkout carried the EFI build-rule compatibility patch documented in the prior chapter, which does not modify DTS inputs.

## 4. Verify against the stock reference

Set RPP_UBOOT_DTB to the file on the read-only mounted stock boot partition (not a live handheld). First confirm its reference SHA-256.

```bash
sha256sum "$RPP_UBOOT_DTB"
VERIFY="$DTB_WORK/verify-rpp"
mkdir -p "$VERIFY"
dtc -q -s -I dtb -O dts -o "$VERIFY/stock.dts" "$RPP_UBOOT_DTB"
dtc -q -s -I dtb -O dts -o "$VERIFY/rg351mp.dts" "$DTB_WORK/rppocket-uboot.dtb"
python "$FOUNDATION/tools/dtb/compare-dtb.py" "$VERIFY"
```

The comparator retains its historical filenames: rg351mp.dts means candidate even when verifying the reconstructed RPP. Expected remaining differences 0, unresolved comparisons 0. Inspect both report files. The comparator reports counts but does not automatically exit nonzero on mismatches.

The stock sorted DTS also survived a decompile/recompile/decompile control with an empty textual diff. To repeat:

```bash
dtc -q -I dts -O dtb -o "$VERIFY/stock-roundtrip.dtb" "$VERIFY/stock.dts"
dtc -q -s -I dtb -O dts -o "$VERIFY/stock-roundtrip.dts" "$VERIFY/stock-roundtrip.dtb"
diff -u "$VERIFY/stock.dts" "$VERIFY/stock-roundtrip.dts"
```

### Node inventory and unclassified reference audit

The comparator checks shared nodes only. Run this additional audit for the exact reconstructed/reference pair:

```bash
python - "$VERIFY" "$FOUNDATION/tools/dtb/compare-dtb.py" <<'PY'
import sys, runpy
from collections import Counter
d = runpy.run_path(sys.argv[2])
a,b,ar,br = (d[k] for k in ("a","b","ar","br"))
assert len(a) == len(b) == 449
assert a.keys() == b.keys()
assert set(ar.values()) == set(br.values())
assert not d["changes"] and not d["errors"]
suspects = Counter()
for n in a.keys() & b.keys():
    for k,v in b[n].items():
        if k == "phandle" or not v.startswith("<"):
            continue
        if d["normalize"](k,v,b,br) != v:
            continue
        for x in d["cells"](v):
            if (x in ar or x in br) and ar.get(x) != br.get(x):
                suspects[k] += 1
                break
print("Unclassified candidate types:", len(suspects))
print(suspects)
assert not suspects
PY
```

This checks unclassified cell-list properties for numeric collisions with changed phandle mappings. It is a scoped heuristic, not a complete schema validator. In particular, it does not establish semantics for arbitrary packed binary properties or prove that runtime firmware does not rely on numeric IDs.

### Header and reservation comparison

```bash
python - "$RPP_UBOOT_DTB" "$DTB_WORK/rppocket-uboot.dtb" <<'PY'
import sys,struct
from pathlib import Path
def describe(f):
    b=Path(f).read_bytes()
    h=struct.unpack_from(">10I",b)
    assert h[0]==0xd00dfeed and h[1]==len(b)
    p=h[4]
    r=[]
    while True:
        addr,size=struct.unpack_from(">QQ",b,p)
        p+=16
        if addr==size==0:
            break
        r.append((addr,size))
    return (h[1],h[5],h[6],h[7],h[8],h[9],r)
a,b=map(describe,sys.argv[1:])
print(a)
print(b)
assert a==b==(58776,17,16,0,5028,53692,[])
PY
```

## 5. Acceptance and remaining work

| Test | Result |
|---|---|
| System and bundled compiler outputs | Byte-identical to each other |
| Stock versus reconstructed binary | Different SHA-256 |
| Complete node inventory | 449/449, no missing or extra |
| Phandle target inventory | No missing or extra targets |
| Normalized differences and errors | 0 / 0 |
| Unclassified numeric reference candidates | 0 |
| FDT version / last compatible version | 17 / 16 |
| Boot CPU | 0 |
| Strings / structure sizes | 5028 / 53692 |
| Reservation maps | Both empty |
| Physical testing | Not performed |

Offline acceptance means equivalence under the tested comparator and audit rules. It does not mean byte-identical reproduction of stock or runtime equivalence. The public U-Boot still needs explicit board selection for rppocket-uboot.dtb, build integration and an RPP-specific panel driver preserving the observed power sequence. Backlight activation remains an open question; see the display-driver chapter. Complete licensing/provenance and boot validation remain pending.

All experiments were performed offline with temporary files and a read-only stock reference. No console or installed firmware was modified. Green alone is reserved for eventual development-card validation; Blue and Purple are frozen.
