#!/usr/bin/env python3
"""Find function entry points the analysis has no function for yet.

Ghidra only creates functions it reaches by calls or entry points. MechAssault
reaches much of its code only through vtables, the C++ static-initialiser
table and callbacks, so those bodies are missing from a first analysis. This
script proposes entry points for them from:

  1. dwords in the data sections that point into a code section, at an address
     no known function contains (vtables, function tables, callback fields);
  2. every slot of the static-initialiser table (_cinit's __xc_a..__xc_z);
  3. `&LAB_xxxxxxxx` references in the pseudocode export (callbacks passed as
     arguments or stored in objects);
  4. with --gaps=<gaps.tsv> (build_index.py output): the first 16-byte aligned
     address after padding in each uncovered stretch of code, unless the
     stretch starts with a table of code addresses (a switch jump table).

A target is accepted only if it looks like a function start: it is 16-byte
aligned (MSVC /Gy game and engine code) or follows padding (0xCC/0x90) or a
return, and its first byte is not padding.

Usage: seed_functions.py <pe image> <decompile export dir> <out seeds.tsv>
       [--init-table 0x33c850:0x33ce3c]

Output rows: address<TAB>reason. Keep it under local/.
"""

import json
import os
import re
import struct
import sys
from bisect import bisect_right

BASE = 0x10000
CODE = [(0x11000, 0x238460), (0x238460, 0x2e7d60)]  # .text, then the library code sections
DATA = [(0x2e7d60, 0x33c840), (0x33c840, 0x351244), (0x52a7a0, 0x52bc80), (0x52bc80, 0x52bd60)]


def in_code(a):
    return any(lo <= a < hi for lo, hi in CODE)


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    opts = dict(a[2:].split("=", 1) for a in sys.argv[1:] if a.startswith("--") and "=" in a)
    if len(args) != 3:
        print(__doc__, file=sys.stderr)
        return 2
    pe_path, export_dir, out_path = args
    img = open(pe_path, "rb").read()
    init_lo, init_hi = (int(x, 16) for x in opts.get("init-table", "0x33c850:0x33ce3c").split(":"))

    idx = json.load(open(os.path.join(export_dir, "decompile-index.json")))
    starts = set()
    ranges = []
    for f in idx["functions"]:
        a = int(f["address"], 16)
        starts.add(a)
        for r in f.get("body", {}).get("ranges", []):
            ranges.append((int(r["start"], 16), int(r["end"], 16)))
    ranges.sort()
    rstarts = [r[0] for r in ranges]

    def inside_known(a):
        i = bisect_right(rstarts, a) - 1
        return i >= 0 and ranges[i][0] <= a <= ranges[i][1]

    def byte(a):
        o = a - BASE
        return img[o] if 0 <= o < len(img) else None

    def looks_like_start(a):
        b = byte(a)
        if b is None or b in (0xCC, 0x00):
            return False
        if a % 16 == 0:
            return True
        p = byte(a - 1)
        if p in (0xCC, 0x90, 0xC3):
            return True
        p3 = byte(a - 3)
        return p3 == 0xC2  # ret imm16

    seeds = {}

    def propose(a, reason):
        if a in starts or a in seeds or not in_code(a) or inside_known(a):
            return
        if not looks_like_start(a):
            return
        seeds[a] = reason

    # 2. static initialiser table (every slot is a function pointer or 0)
    for va in range(init_lo, init_hi, 4):
        v = struct.unpack_from("<I", img, va - BASE)[0]
        if v and in_code(v) and v not in starts and not inside_known(v):
            seeds.setdefault(v, "static-init")

    # 1. data pointers
    for lo, hi in DATA:
        for va in range(lo, hi - 3, 4):
            v = struct.unpack_from("<I", img, va - BASE)[0]
            if in_code(v):
                propose(v, "data-ptr@0x%x" % va)

    # 3. &LAB_ callbacks in pseudocode
    lab = re.compile(r"&LAB_([0-9a-f]{8})")
    fdir = os.path.join(export_dir, "functions")
    for name in os.listdir(fdir):
        text = open(os.path.join(fdir, name), encoding="utf-8", errors="replace").read()
        for m in lab.finditer(text):
            propose(int(m.group(1), 16), "callback-in-%s" % name[:-2])

    # 4. gap starts
    if "gaps" in opts:
        for line in open(opts["gaps"]).read().splitlines()[1:]:
            g0, g1, size = line.split("\t")
            g0, g1 = int(g0, 16), int(g1, 16)
            a = g0
            while a < g1 and byte(a) in (0xCC, 0x90):
                a += 1
            # MSVC's multi-byte NOP forms used as alignment padding
            for pad in (b"\x8d\xa4\x24\x00\x00\x00\x00", b"\x8d\x9b\x00\x00\x00\x00", b"\x8d\x64\x24\x00",
                        b"\x8d\x49\x00", b"\x8b\xff"):
                while img[a - BASE:a - BASE + len(pad)] == pad:
                    a += len(pad)
            while a < g1 and byte(a) in (0xCC, 0x90):
                a += 1
            if a >= g1 or g1 - a < 8:
                continue
            first = struct.unpack_from("<I", img, a - BASE)[0]
            if in_code(first):
                continue  # jump table
            if a % 16 == 0 or byte(a - 1) in (0xCC, 0x90, 0xC3) or a != g0:
                if a not in starts and a not in seeds and not inside_known(a):
                    seeds[a] = "gap-start"

    with open(out_path, "w") as fo:
        fo.write("address\treason\n")
        for a in sorted(seeds):
            fo.write("0x%x\t%s\n" % (a, seeds[a]))
    kinds = {}
    for r in seeds.values():
        k = r.split("@")[0].split("-in-")[0]
        kinds[k] = kinds.get(k, 0) + 1
    print("%d seeds %s" % (len(seeds), kinds))
    return 0


if __name__ == "__main__":
    sys.exit(main())
