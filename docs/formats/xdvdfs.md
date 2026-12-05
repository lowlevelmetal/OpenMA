# XDVDFS: the Xbox disc file system

The file system of an Xbox game disc's game partition. OpenMA reads it
(`vfs::XdvdfsImage`) so that the disc image itself can be the game data
source; nothing in MechAssault's own code reads it (the Xbox kernel did), so
this format is documented from the data: the retail image was walked in full
and every one of its 2,121 files compared with a copy of the disc's files
(sizes and SHA-1, no difference).

All integers are little-endian. A sector is 2048 bytes.

## Images and the partition base

An image is one of

- a **game-partition-only image** ("XISO", made by extract-xiso, xdvdfs and
  similar tools): the partition starts at byte 0. MechAssault's retail image
  is one (3,626,827,776 bytes);
- a **full dump** of an XGD disc, where the game partition starts further in.

The reader probes these partition bases, in order, for the volume
descriptor: `0` (XISO), `0x18300000` (XGD1, MechAssault's disc format),
`0x0FD90000` (XGD2), `0x02080000` (XGD3). Sectors 0-31 of the partition are
not needed for reading (the retail image has 714 non-zero bytes there, not
identified).

## Volume descriptor

At partition byte `0x10000` (sector 32):

| offset | size | field |
| --- | --- | --- |
| 0x000 | 20 | magic `MICROSOFT*XBOX*MEDIA` |
| 0x014 | 4 | root directory table: first sector |
| 0x018 | 4 | root directory table: size in bytes |
| 0x01C | 8 | mastering time (Windows FILETIME, 100 ns since 1601) |
| 0x024 | 1992 | reserved |
| 0x7EC | 20 | magic again |

Both copies of the magic must match. On the retail disc the root table is at
sector 264 and 1,736 bytes long. XDVDFS keeps no per-file times; OpenMA gives
every entry the mastering time.

## Directory tables

A directory is one table of `size` bytes from `sector`. Its entries form a
binary search tree (the mastering tools keep it AVL-balanced) whose root is
the entry at offset 0:

| offset | size | field |
| --- | --- | --- |
| 0x00 | 2 | left child: offset of the entry in the table, in dwords (0 = none) |
| 0x02 | 2 | right child: the same |
| 0x04 | 4 | first sector of the file's data or of the sub-directory's table |
| 0x08 | 4 | size in bytes (for a directory, its table's size) |
| 0x0C | 1 | attributes (`FILE_ATTRIBUTE_*`: 0x10 directory, 0x20 archive, 0x01 read-only, 0x02 hidden) |
| 0x0D | 1 | name length |
| 0x0E | n | name, 8-bit, not terminated |

- Each entry starts on a 4-byte boundary; the bytes up to the next entry are
  `0xFF`.
- An entry never crosses a sector boundary: the rest of the sector is `0xFF`
  and the next entry starts on the next sector (the retail disc's two tables
  longer than a sector, 2,204 and 2,796 bytes, show this).
- The tree is ordered by name without regard to case (ASCII upper case), so
  a lookup is a binary search. Names that differ only in case cannot both be
  in one directory.
- An empty directory has size 0, or a table whose first dword is
  `0xFFFFFFFF`.
- A file's data is contiguous from its first sector for `size` bytes.

## OpenMA's reader

`vfs::XdvdfsImage` probes the bases, checks both magics, then walks every
table once (in tree order) into a map keyed by lower-case path, so lookups
match names without regard to case as the Xbox did. Files are read straight
from the image (`partition + sector * 2048 + offset`), never copied. A
damaged image is refused, never trusted: an entry outside its table or
across a sector, a tree link reached twice, a table past the end of the
image, a directory whose table was already read (a loop), or folders nested
deeper than 64. A file listed past the end of a cut image is skipped on
open.
