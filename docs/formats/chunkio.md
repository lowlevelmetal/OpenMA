# MGIc chunk files (ChunkIO)

The engine's own binary container (mgCore `ChunkIO`, MA `0x1ffe80`-`0x200d70`).
Every binary asset the engine wrote itself is one: PIC bitmaps (`.tif`,
[pic.md](pic.md)), vertex and index data (`.geomVert`, `.geomFace`), string
tables (`.mgText`, [mgtext.md](mgtext.md)) and the bitmaps embedded in world
files. Reader: `src/fmt/ChunkIO.h` (`ChunkReader`, `ChunkWriter`,
`listChunks`). Parity: [../parity/fmt.md](../parity/fmt.md).

All integers are little-endian. A tag is four characters with the first in the
lowest byte (`'PIC '` is `0x20434950`).

## File header (0x20 bytes)

| Offset | Type | Field |
| --- | --- | --- |
| 0x00 | u32 | version, must be `0x00010000` |
| 0x04 | u32 | magic `'MGIc'` (`0x6349474d`) |
| 0x08 | u32 | total file size (written by the writer, never checked) |
| 0x0c | u32 | number of top-level chunks |
| 0x10 | u32 | flags: bit 0 = a chunk directory follows the header |
| 0x14 | u32 | a word the reader keeps (ChunkIO+0x198); 0 in every retail file |
| 0x18 | u32[2] | 0 |

`ReadHeader` (`0x200850`) checks the magic first (error `0x80070011`), then
the version (`0x80070010`); a short header is `0x8007000e`. `AttachStream`
(`0x200a00`) closes the stream on any header failure and reports
`0x80070011` whatever the cause.

## Chunks

Top-level chunks follow the header (and the directory, when present) one
after another:

| Offset | Type | Field |
| --- | --- | --- |
| 0x00 | u32 | tag |
| 0x04 | u32 | reserved, 0 |
| 0x08 | u32 | size, **including** these 16 bytes |
| 0x0c | u32 | number of children |

Its children follow its header one after another, each an 8-byte header
`{u32 tag, u32 size including the 8 bytes}` and `size - 8` bytes of payload.
Children are not nested further. In every retail file (13,578 distinct MGIc
files and 100 embedded blobs) the children's sizes add up exactly to their
parent's and the parents' to the file.

## How the reader walks the tree

The reader is a small state machine, and the game's loaders depend on its
cursor:

* `OpenChunk(tag)` (`0x200610`) selects the first top-level chunk with that
  tag. Without a directory `FindTopChunk` (`0x200090`) reads 16-byte headers
  from the first chunk on, stepping by each chunk's size, for at most
  *count + 1* chunks (the header's count bounds the scan, so a size of 0
  cannot hang it). It forgets the current child.
* `FindChunk(tag, fromStart)` (`0x2003a0`) walks the open chunk's children,
  from its first child when `fromStart`, otherwise on from where the previous
  search stopped (the end of the previous hit, or the end of the chunk after
  a miss). Continuing needs a previous search (`0x80070012`); a top chunk
  with a child count of 0 is refused (`0x80070014`). So loaders that read
  children "in order" with `fromStart = false` fail when the file has them in
  another order, and a failed optional search makes every later continued
  search fail too (see the PIC `size` quirk in [pic.md](pic.md)).
* `ReadChunkData(dst)` (`0x2004f0`) copies the current child's whole payload
  (`size - 8` bytes) to `dst`; the callers pass fixed-size locals, so a
  longer payload overruns them in the original.
* `GetChunkDataSize` (`0x2005b0`) gives `size - 8` of the current child; it
  only needs a top chunk, so with no child found it gives `0 - 8`.

Error codes are kept in ChunkIO+0x19c: `0x80070002` null argument,
`0x80070003` wrong mode, `0x8007000e` short read, `0x80070012` no chunk or
child, `0x80070013` no top chunk (GetChunkDataSize), `0x80070014` no
children.

## Chunk directory (never in retail data)

With header flag bit 0, `ReadDirectory` (`0x200770`) reads a blob right after
the header: `u32 blobSize` (including itself), `u32 count`, `u32 capacity`,
`u32 entriesOffset` (relative to the blob), then `capacity` 20-byte entries
`{u32 offset, u32 tag, u32 reserved, u32 size, u32 childCount}` describing
top-level chunks. The first top chunk then starts after the blob.
`OpenChunk` looks the tag up in the entries (`FindDirectoryEntry`,
`0x200040`); when it is missing and the directory is full (`count ==
capacity`) but lists fewer chunks than the header counts, it scans on from
the last listed chunk, starting at `offset + size - 16` of that entry (kept as
found; no data exercises it).

## Writer

`WriteChunk(topTag, tag, data, size)` (`0x200230`) refuses a zero tag, a null
buffer or a zero size; a different top tag closes the open top chunk
(`0x200120`, which rewrites its 16-byte header with the final size and child
count) and starts a new one (`0x2001d0`, counting it in the header). `Close`
(`0x200c80`) closes the last top chunk and `WriteHeader` (`0x200900`) writes
the header: version, magic, the stream size, the top chunk count, flag bit 0
when a directory is kept, the +0x14 word, zeros.

## OpenMA

* Readers work on a byte span holding the whole file; reads past its end are
  short reads (`0x8007000e`), as on a stream.
* A child of size 0 is rejected (`ReadFailed`): the original reads the same
  header forever. Sizes 1 to 7 step on as in the original; reading such a
  child fails.
* `readValue<T>` copies at most `sizeof(T)` bytes of the payload into the
  variable (the rest of the variable keeps its value); the original copies the
  whole payload.
* A directory whose entries lie outside its blob is rejected.
* `listChunks` (tools and tests) lists the whole tree and rejects sizes that
  do not fit their parent.
