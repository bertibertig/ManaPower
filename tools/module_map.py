#!/usr/bin/env python3
"""Build the module map of Chaos.exe and seed re/symbols/functions.csv.

    module_map.py re/ghidra/functions.jsonl <Chaos.exe> [re/symbols/functions.csv]

Input: the Ghidra export (re/scripts/ExportFunctions.java) and the exe (to
locate the __FILE__ strings). Output: one row per function with
address,name,module,status,notes; `notes` holds the evidence for the module
(region, assert, range, data, calls). Existing rows keep their name, status
and notes when the module was set by hand (evidence "manual").

Regions (findings 2026-10-29): game code up to the import stubs at
0x5795A0, SmartHeap 0x5795C0-0x57CC2F, MSVC 6 CRT and C++ library up to
0x598A0F, exception funclets (Unwind@/Catch@) from 0x598A10.

Within the game code, MSVC linked the objects in alphabetical order and laid
out their string literals in the same order. A function belongs to module M
when it references M's assert string, lies between M's first and last
assert function, or is called only from M and lies next to it.
"""

import csv
import json
import os
import re
import struct
import sys

STUBS = 0x5795A0
SMARTHEAP = (0x5795C0, 0x57CC30)
FUNCLETS = 0x598A10
FILE_RE = re.compile(rb"c:\\Projects\\Chaos\\([A-Za-z0-9_ ]+\.(?:cpp|CPP|c|h))\0")


def pe_sections(exe):
    pe = struct.unpack_from("<I", exe, 0x3C)[0]
    count = struct.unpack_from("<H", exe, pe + 6)[0]
    base = struct.unpack_from("<I", exe, pe + 24 + 28)[0]
    opt = struct.unpack_from("<H", exe, pe + 20)[0]
    out = []
    for i in range(count):
        name, vsize, va, rsize, raw = struct.unpack_from("<8sIIII", exe, pe + 24 + opt + 40 * i)
        out.append((name.rstrip(b"\0").decode(), base + va, vsize, raw, rsize))
    return out


def file_to_va(sections, offset):
    for name, va, vsize, raw, rsize in sections:
        if raw <= offset < raw + rsize:
            return va + offset - raw
    return None


def module_strings(exe, sections):
    """__FILE__ string address -> module name (without extension)."""
    found = {}
    for m in FILE_RE.finditer(exe):
        va = file_to_va(sections, m.start())
        if va is not None:
            found[va] = os.path.splitext(m.group(1).decode())[0]
    return found


def region(addr, name):
    if name.startswith(("Unwind@", "Catch@")) or addr >= FUNCLETS:
        return "funclet"
    if STUBS <= addr < SMARTHEAP[0]:
        return "import-stub"
    if SMARTHEAP[0] <= addr < SMARTHEAP[1]:
        return "smartheap"
    if addr >= SMARTHEAP[1]:
        return "crt"
    return "game"


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    funcs = [json.loads(line) for line in open(sys.argv[1])]
    exe = open(sys.argv[2], "rb").read()
    out_path = sys.argv[3] if len(sys.argv) > 3 else "re/symbols/functions.csv"
    sections = pe_sections(exe)
    files = module_strings(exe, sections)

    for f in funcs:
        f["addr"] = int(f["entry"], 16)
        f["region"] = region(f["addr"], f["name"])
        f["module"], f["evidence"] = None, None
    funcs.sort(key=lambda f: f["addr"])
    by_addr = {f["entry"]: f for f in funcs}
    game = [f for f in funcs if f["region"] == "game"]

    # 1. assert strings referenced directly
    for f in game:
        hits = {files[d] for d in f.get("data", []) if d in files}
        if len(hits) == 1:
            f["module"], f["evidence"] = hits.pop(), "assert"

    # 2. between the first and last assert function of a module
    spans = {}
    for f in game:
        if f["evidence"] == "assert":
            lo, hi = spans.get(f["module"], (f["addr"], f["addr"]))
            spans[f["module"]] = (min(lo, f["addr"]), max(hi, f["addr"]))
    for f in game:
        if f["module"] is None:
            inside = [m for m, (lo, hi) in spans.items() if lo <= f["addr"] <= hi]
            if len(inside) == 1:
                f["module"], f["evidence"] = inside[0], "range"

    # 3. (tried: voting by the literals' distance to a module's __FILE__
    #    string. Globals shared across objects make it wrong: it scattered
    #    AIspell over the whole binary although the objects are linked
    #    alphabetically. Not used.)

    # 4. called only from one module and adjacent to it (repeat to settle)
    for _ in range(4):
        changed = False
        for i, f in enumerate(game):
            if f["module"] is not None:
                continue
            mods = {by_addr[c]["module"] for c in f["callers"] if c in by_addr}
            if len(mods) != 1 or None in mods:
                continue
            m = mods.pop()
            near = [g["module"] for g in game[max(0, i - 3):i + 4] if g is not f]
            if m in near:
                f["module"], f["evidence"] = m, "calls"
                changed = True
        if not changed:
            break

    # 5. the rest: name the gap between the known modules around it; the
    #    objects are linked alphabetically, so "?Main..Map" is a source file
    #    whose name sorts between Main.cpp and Map.cpp.
    prev = "start"
    for i, f in enumerate(game):
        if f["module"] is not None:
            prev = f["module"]
            continue
        nxt = next((g["module"] for g in game[i + 1:] if g["module"] is not None), "end")
        f["module"], f["evidence"] = f"?{prev}..{nxt}", "gap"

    old = {}
    if os.path.exists(out_path):
        with open(out_path, newline="") as handle:
            old = {row["address"]: row for row in csv.DictReader(handle)}

    with open(out_path, "w", newline="") as handle:
        writer = csv.writer(handle, lineterminator="\n")
        writer.writerow(["address", "name", "module", "status", "notes"])
        for f in funcs:
            addr = f"0x{f['addr']:08X}"
            prev = old.get(addr)
            if prev and prev["notes"].startswith("manual"):
                writer.writerow([addr, prev["name"], prev["module"], prev["status"], prev["notes"]])
                continue
            if f["region"] == "game":
                module, notes = f["module"], f["evidence"]
            else:
                module, notes = f["region"], "region"
            name = f["name"] if f["source"] != "DEFAULT" else ""
            status = prev["status"] if prev else ("library" if f["region"] != "game" else "unknown")
            writer.writerow([addr, prev["name"] if prev and prev["name"] else name, module, status, notes])

    counts = {}
    for f in funcs:
        key = f["region"] if f["region"] != "game" else ("game:" + f["evidence"])
        counts[key] = counts.get(key, 0) + 1
    size = {}
    for f in game:
        m = f["module"]
        size[m] = size.get(m, 0) + f["size"]
    print("functions by region/evidence:", dict(sorted(counts.items())))
    print("game bytes by module:", {m: size[m] for m in sorted(size, key=size.get, reverse=True)})


if __name__ == "__main__":
    main()
