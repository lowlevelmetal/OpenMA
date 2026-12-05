#!/usr/bin/env python3
"""Build navigation indexes over an REA `decompile_all` export.

Reads <export>/decompile-index.json and the per-function pseudocode files, and
writes tab-separated indexes next to them (under <out>):

  functions.tsv   address, name, size in bytes, file, callee count, caller count
  calls.tsv       caller address, callee address (direct calls seen in pseudocode)
  strings.tsv     function address, string literal (one row per distinct literal)
  globals.tsv     function address, DAT_ global address it touches

Usage: build_index.py <decompile export dir> <out dir>

The indexes are derived from the retail executable: keep them under local/.
"""

import json
import os
import re
import sys

FUN_RE = re.compile(r"\b(?:FUN|thunk_FUN|LAB)_([0-9a-f]{8})\b")
DAT_RE = re.compile(r"\b(?:DAT|PTR_DAT|PTR_FUN)_([0-9a-f]{8})\b")
STR_RE = re.compile(r'"((?:[^"\\]|\\.){2,})"')


def main():
    if len(sys.argv) != 3:
        print("usage: build_index.py <decompile export dir> <out dir>", file=sys.stderr)
        return 2
    src, out = sys.argv[1], sys.argv[2]
    os.makedirs(out, exist_ok=True)
    idx = json.load(open(os.path.join(src, "decompile-index.json")))
    funcs = {}
    for f in idx["functions"]:
        if f.get("status") != "written":
            continue
        a = int(f["address"], 16)
        size = 0
        for r in f.get("body", {}).get("ranges", []):
            size += int(r["end"], 16) - int(r["start"], 16) + 1
        funcs[a] = dict(name=f["name"], size=size, path=f["relative_path"])

    calls = set()
    strings = []
    globs = set()
    for a, f in funcs.items():
        text = open(os.path.join(src, f["path"]), encoding="utf-8", errors="replace").read()
        body = text.split("// pseudocode: provider-specific; not original source", 1)[-1]
        for m in FUN_RE.finditer(body):
            b = int(m.group(1), 16)
            if b != a and b in funcs:
                calls.add((a, b))
        seen = set()
        for m in STR_RE.finditer(body):
            s = m.group(1)
            if s not in seen:
                seen.add(s)
                strings.append((a, s))
        for m in DAT_RE.finditer(body):
            globs.add((a, int(m.group(1), 16)))

    callees = {}
    callers = {}
    for a, b in calls:
        callees[a] = callees.get(a, 0) + 1
        callers[b] = callers.get(b, 0) + 1

    with open(os.path.join(out, "functions.tsv"), "w") as fo:
        fo.write("address\tname\tsize\tfile\tcallees\tcallers\n")
        for a in sorted(funcs):
            f = funcs[a]
            fo.write("0x%x\t%s\t%d\t%s\t%d\t%d\n" % (a, f["name"], f["size"], f["path"],
                                                   callees.get(a, 0), callers.get(a, 0)))
    with open(os.path.join(out, "calls.tsv"), "w") as fo:
        fo.write("caller\tcallee\n")
        for a, b in sorted(calls):
            fo.write("0x%x\t0x%x\n" % (a, b))
    with open(os.path.join(out, "strings.tsv"), "w") as fo:
        fo.write("function\tstring\n")
        for a, s in sorted(strings):
            fo.write("0x%x\t%s\n" % (a, s.replace("\t", "\\t")))
    with open(os.path.join(out, "globals.tsv"), "w") as fo:
        fo.write("function\tglobal\n")
        for a, g in sorted(globs):
            fo.write("0x%x\t0x%x\n" % (a, g))
    print("%d functions, %d call edges, %d string uses, %d global uses"
          % (len(funcs), len(calls), len(strings), len(globs)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
