#!/usr/bin/env python3
"""Combine function seeds and analyst names into the symbols file xbe2pe.py exports.

Usage: make_symbols.py <out symbols.tsv> <names.tsv> [<seeds.tsv> ...]

names.tsv: address<TAB>name<TAB>confidence[...] (local/re/names/_merged.tsv).
seeds.tsv: address<TAB>reason (seed_functions.py output); seeds without a
name are exported as FUN_xxxxxxxx so the analysis creates a function there.

Names become valid identifiers: "::" turns into "__", anything else outside
[A-Za-z0-9_] into "_". Low-confidence names get a "maybe_" prefix so nobody
reads them as established. A name used for several addresses gets the address
appended.
"""

import re
import sys

CODE_LO, CODE_HI = 0x11000, 0x2e7d60


def clean(name):
    name = name.strip().replace("::", "__")
    name = re.sub(r"[^A-Za-z0-9_]", "_", name)
    name = re.sub(r"_+$", "", name)
    if not name or name[0].isdigit():
        name = "_" + name
    return name


def main():
    if len(sys.argv) < 3:
        print(__doc__, file=sys.stderr)
        return 2
    out, names_path, seed_paths = sys.argv[1], sys.argv[2], sys.argv[3:]
    names = {}
    for line in open(names_path, encoding="utf-8"):
        p = line.rstrip("\n").split("\t")
        if len(p) < 2 or not p[0].startswith("0x"):
            continue
        a = int(p[0], 16)
        if not CODE_LO <= a < CODE_HI:
            continue
        conf = p[2].strip().lower() if len(p) > 2 else ""
        n = clean(p[1])
        if conf == "low":
            n = "maybe_" + n
        names[a] = n
    addrs = set(names)
    for sp in seed_paths:
        for line in open(sp, encoding="utf-8"):
            p = line.rstrip("\n").split("\t")
            if p and p[0].startswith("0x"):
                a = int(p[0], 16)
                if CODE_LO <= a < CODE_HI:
                    addrs.add(a)
    count = {}
    for a in addrs:
        n = names.get(a)
        if n:
            count[n] = count.get(n, 0) + 1
    with open(out, "w") as fo:
        for a in sorted(addrs):
            n = names.get(a)
            if not n:
                n = "FUN_%08x" % a
            elif count[n] > 1:
                n = "%s_%x" % (n, a)
            fo.write("0x%x\t%s\n" % (a, n))
    print("%d symbols (%d named)" % (len(addrs), len(names)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
