#!/usr/bin/env python3
"""Compare two sorted dtc decompilations in a working directory.

Historical experiment 158 comparator. Expects rg351mp.dts (candidate) and
stock.dts (reference). Writes two reports. This is a scoped DTS comparator,
not a general Devicetree binding validator. Check node/target inventories,
FDT reservation maps, and unclassified references separately.
"""
import sys
import re
from pathlib import Path

work = Path(sys.argv[1])

def parse(file):
    nodes, stack, refs = {}, [], {}
    for line in file.read_text().splitlines():
        s = line.strip()
        if s.endswith(" {"):
            stack.append(s[:-2])
            path = "/" + "/".join(stack[1:])
            nodes[path] = {}
        elif s == "};":
            stack.pop()
        elif stack and s.endswith(";"):
            k, _, v = s[:-1].partition("=")
            k, v = k.strip(), v.strip()
            nodes[path][k] = v
            if k == "phandle":
                refs[int(v.strip("<>"), 0)] = path
    return nodes, refs

def cells(v):
    return [int(x, 0) for x in
            re.findall(r'0x[0-9a-fA-F]+|\b\d+\b', v)]

plain = {
    "backlight", "remote-endpoint", "native-mode",
    "memory-region", "logo-memory-region",
    "interrupt-parent", "interrupt-affinity",
    "rockchip,grf", "rockchip,pmu", "rockchip,pmugrf",
    "rockchip,cru", "devfreq", "operating-points-v2",
    "lcd1v8_supply", "lcd2v8_supply",
    "backlight2v8_supply"
}

providers = {
    "clocks": "#clock-cells",
    "assigned-clocks": "#clock-cells",
    "assigned-clock-parents": "#clock-cells",
    "resets": "#reset-cells",
    "pwms": "#pwm-cells",
    "phys": "#phy-cells",
    "dmas": "#dma-cells",
    "iommus": "#iommu-cells",
    "power-domains": "#power-domain-cells",
    "sound-dai": "#sound-dai-cells",
    "gpios": "#gpio-cells"
}

def normalize(k, v, nodes, refs):
    provider = providers.get(k)

    if k.endswith(("-gpio", "-gpios", "_gpio")) or k == "vspn-en":
        provider = "#gpio-cells"

    if k == "rockchip,pins":
        c = cells(v)
        assert len(c) % 4 == 0
        return tuple((*c[i:i+3], refs[c[i+3]])
                     for i in range(0, len(c), 4))

    if k in plain or k.endswith("-supply") or re.fullmatch(r"pinctrl-\d+", k):
        return tuple(refs[x] if x else None for x in cells(v))

    if provider:
        c, out, i = cells(v), [], 0
        while i < len(c):
            if c[i] == 0:
                out.append(None)
                i += 1
                continue
            target = refs[c[i]]
            count = cells(nodes[target][provider])[0]
            assert i + 1 + count <= len(c)
            out.append((target, *c[i+1:i+1+count]))
            i += count + 1
        return tuple(out)

    return v

a, ar = parse(work / "rg351mp.dts")
b, br = parse(work / "stock.dts")

changes, errors = [], []
for n in sorted(a.keys() & b.keys()):
    for k in sorted(a[n].keys() | b[n].keys()):
        if k == "phandle":
            continue
        try:
            x = normalize(k, a[n][k], a, ar) if k in a[n] else None
            y = normalize(k, b[n][k], b, br) if k in b[n] else None
            if x != y:
                changes.append(f"{n}\t{k}")
        except (KeyError, ValueError, IndexError, AssertionError) as e:
            errors.append(f"{n}\t{k}\t{e!r}")

(work / "normalized-changes.txt").write_text("\n".join(changes) + "\n")
(work / "normalization-errors.txt").write_text("\n".join(errors) + "\n")

print("Remaining differences:", len(changes))
print("Unresolved comparisons:", len(errors))
