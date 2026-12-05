# .mgf archives

MechAssault keeps almost all of its data in `.mgf` archives on the disc
root. There are two formats, and they nest: a **plain archive** (`mgf `)
holds the files; a **packed archive** is a plain archive cut into blocks and
deflated. `text.mgf` and `movies.mgf` are plain; `Common.mgf`, the 20
mission archives and the 30 multiplayer map archives (one per map and game
type) are packed.

Readers: `vfs::MgfArchive` (plain, or packed read through) and
`vfs::PackedMgf` (the packed wrapper as random-access bytes). Every
statement below was checked on all 53 archives of the retail disc: every
header CRC, every block CRC and inflated size, every content CRC, path hash
and folder hash (`test_vfs` `Retail.EveryArchiveVerifies`).

All integers are little-endian `u32` unless noted.

## The engine's CRC-32

Every checksum and name hash is the engine's CRC-32 (`core/Crc32.h`): the
reflected polynomial `0xEDB88320`, seed `0xFFFFFFFF`, **no final
inversion** (it is the bitwise complement of zlib's `crc32`). A path hash is
that CRC over the path with each byte lower-cased (ASCII only), from the
seed: `\text\english\credits.mgtext` hashes to `0x87d7fe66`.

## Plain archive

```
header (0x40 bytes, offset 0)
  0x00 magic            0x2066676D "mgf "
  0x04 version          0x5A5A0102 (checked exactly)
  0x08 dataAlign        16 (text, movies, Common) or 0 (missions, maps): file data alignment
  0x0C fileCount
  0x10 fileTableBytes   == fileCount * 28 (checked)
  0x14 fileTableOffset  0x40 on every disc file
  0x18 nodeCount
  0x1C nodeTableBytes   == nodeCount * 24 (checked when the tree is read)
  0x20 nodeTableOffset
  0x24 stringBytes
  0x28 stringOffset
  0x2C sharedCount      entries whose data another entry also uses (a statistic)
  0x30 archiveAlign     0x800: the archive's size is a multiple of it
  0x34 3 dwords         zero

file entry (28 bytes, fileCount of them at fileTableOffset)
  0x00 container        a tool's pointer on the disc; the game stores its stream here
  0x04 node             index of the file's node in the tree
  0x08 mtime            the source file's last write time, Unix seconds
  0x0C crc              CRC of the file's bytes
  0x10 hash             path hash of the file's full path
  0x14 size
  0x18 offset           in the archive

node (24 bytes, nodeCount of them at nodeTableOffset)
  0x00 dirHash          folders: path hash of the folder's full path; files: 0
  0x04 parent           -1 for the root
  0x08 firstChild       -1 if none
  0x0C nextSibling      -1 if none
  0x10 nameOffset       into the string table
  0x14 fileIndex        -1 for folders
```

- The string table starts with `MGI\0`, so name offset 0 is never a name.
  Names are NUL-terminated, start on 4-byte boundaries and are shared
  (`Credits.mgText` is stored once for four languages).
- Node 0 is the root, named `\`. A node's full path is its ancestors' names
  from the root down, joined with `\` except after the root's own:
  `\` + `Text` + `\English` + `\Credits.mgText`.
- Children were added by prepending, so siblings list in reverse order of
  insertion.
- The node table and string table start on 16-byte boundaries; file data
  follows the strings, aligned to `dataAlign` (packed back to back when 0).
- Several entries may share one `(offset, size)`: duplicate contents are
  stored once. The multiplayer archives share about 20,000 entries each.
- The file table is not sorted. **The game finds files by path hash only**
  and does not detect collisions (there are none on the disc). The tree and
  names are not needed to read a file: the game reads them only in a
  directory-tree mode that retail never enables. OpenMA reads them for tools
  and listings.

## Packed archive

```
header (0x20 bytes, offset 0)
  0x00 crc              CRC over bytes [0x04, 0x20 + tableBytes): the rest of the header, then the table
  0x04 magic            0xC5735A0F
  0x08 blockCount
  0x0C unpackedSize     size of the plain archive inside (a multiple of 0x800)
  0x10 maxPackedBlock   the largest packedSize
  0x14 blockSize        0x20000 (128 KiB) on every disc file
  0x18 tableBytes       == blockCount * 12
  0x1C reserved         0 on the disc

block entry (12 bytes, blockCount of them at 0x20)
  0x00 offset           file offset of the block's zlib stream
  0x04 packedSize
  0x08 crc              CRC of the packed bytes
```

- A packed archive is recognised by the magic at +4 (its first dword is a
  CRC, so it does not start with `mgf `).
- Each block is a complete zlib stream (RFC 1950; every disc block starts
  `78 DA`, best compression), inflated on its own. Every block but the last
  inflates to `blockSize` bytes; the last to the remainder of
  `unpackedSize`.
- Blocks are contiguous from `0x20 + tableBytes`, each starting where the
  previous one ends; after the last the file is zero up to a multiple of
  0x800. The game reads only the first block's offset and walks on by
  `packedSize`.
- The header and table must lie within the first 128 KiB (the game's first
  read), and no packed block is larger than 128 KiB.
- There is no encryption and no other checksum.

The original never reads a packed archive in place: a background thread
copies it from the DVD to the Xbox's cache drive, inflating it on the way,
and the game mounts the copy as a plain archive. OpenMA reads it in place:
`vfs::PackedMgf` presents the inflated bytes, inflating blocks on demand with
miniz and keeping the last eight, after checking each block's CRC (and its
inflated size, which the original does not check).

## What is where

Which archive the game mounts when, and how files are found across
archives (a later archive's file replaces an earlier one's only when its
`mtime` is strictly newer), is the file layer's: `docs/parity/files.md`.
