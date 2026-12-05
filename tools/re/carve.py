#!/usr/bin/env python3
"""Cut an address range out of the analysis PE into a tiny PE of its own.

A few code bodies are reached by nothing the analysis follows, so it never
makes them functions, and the decompiler cannot be pointed at them. This
writes a minimal PE32 holding just [start, end) at its original address, which
REA's inspect_with_objdump (operation disassemble_all) can then disassemble
with the right addresses.

Usage: carve.py <analysis pe> <start> <end> <out.exe>
"""

import struct
import sys

BASE = 0x10000


def main():
    if len(sys.argv) != 5:
        print(__doc__, file=sys.stderr)
        return 2
    img = open(sys.argv[1], "rb").read()
    start, end = int(sys.argv[2], 16), int(sys.argv[3], 16)
    code = img[start - BASE:end - BASE]
    sect_align = 0x1000
    rva = (start - BASE) & ~(sect_align - 1)
    lead = (start - BASE) - rva
    body = b"\xcc" * lead + code
    file_align = 0x200
    raw_off = 0x200
    raw_size = (len(body) + file_align - 1) & ~(file_align - 1)
    hdr = bytearray(raw_off)
    hdr[0:2] = b"MZ"
    struct.pack_into("<I", hdr, 0x3C, 0x40)
    nt = b"PE\0\0" + struct.pack("<HHIIIHH", 0x14C, 1, 0, 0, 0, 0xE0, 0x010F)
    opt = struct.pack("<HBBIIIIIIIIIHHHHHHIIIIHHIIIIII",
                      0x10B, 7, 0, raw_size, 0, 0, start - BASE, rva, 0, BASE, sect_align, file_align,
                      4, 0, 0, 0, 4, 0, 0, rva + ((len(body) + sect_align - 1) & ~(sect_align - 1)),
                      raw_off, 0, 2, 0, 0x100000, 0x1000, 0x100000, 0x1000, 0, 16)
    opt += b"\0" * 128
    sec = b".text\0\0\0" + struct.pack("<IIIIIIHHI", len(body), rva, raw_size, raw_off, 0, 0, 0, 0,
                                         0x60000020)
    blob = nt + opt + sec
    hdr[0x40:0x40 + len(blob)] = blob
    out = bytes(hdr) + body + b"\0" * (raw_size - len(body))
    open(sys.argv[4], "wb").write(out)
    print("carved 0x%x-0x%x (%d bytes) -> %s" % (start, end, len(code), sys.argv[4]))
    return 0


if __name__ == "__main__":
    sys.exit(main())
