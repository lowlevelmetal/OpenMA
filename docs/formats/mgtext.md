# String tables (.mgText)

The game's localised text: `\Text\<Language>\{FrontEnd,Persistent,Credits}.mgText`
in `text.mgf` (English, French, German, Japanese; identical tables are
stored once). Level tables (`level%02d.mgtext`, `mplevel%02d.mgtext`) are
named by the code (`MAGame::LoadTextTable`, `0xc7a70`) but are in no
archive.
Reader: `src/fmt/TextTable.h`. Parity: [../parity/fmt.md](../parity/fmt.md).

## Layout

A [ChunkIO](chunkio.md) file with one top-level chunk `'TEXT'` of three
children:

| Tag | Content |
| --- | --- |
| `ver ` | f32, must be 1.0 |
| `data` | the table (below) |
| `tuse` | 8,192 bytes: u32 1024 and a bitmap of the ids in use. Editor bookkeeping; the executable never reads it |

`data`, all offsets relative to the start of its payload:

| Offset | Type | Field |
| --- | --- | --- |
| 0x00 | u32 | entry count |
| 0x04 | u32 | first id |
| 0x08 | u32 | last id |
| 0x0c | u32 | offset of the entry table (0x10 in every file) |
| table | {u32 id, u32 offset} x count | each string's id and offset |
| ... | UTF-16LE | the strings, each ending in a 0 code unit |

## Loading and lookup

`TextTable::Load` (`0x21cf80`) refuses a second load, opens the file, needs
`TEXT`, finds `ver ` from the first child and checks it is exactly 1.0, finds
`data` from the first child, allocates `GetChunkDataSize` bytes, reads the
payload, turns the table offset and every string offset into pointers and
inserts id -> string into a hash map (a repeated id keeps the last string).

`TextTable::Find` (`0x21ccf0`) answers only for `firstId <= id <= lastId`,
then looks the id up. `TextManager::GetString` (`0x21c700`), the lookup every
menu uses, asks each loaded table in load order and returns the first answer,
or `L"NULL"` when none has the id. `TextManager::LoadTable` (`0x21c900`)
loads `Text\<Language>\<file name>` through the resource manager and appends
the table.

Retail: FrontEnd has 1,024 entries (ids 0-1023), Persistent 585 (from
0x7c00), Credits 228 (from 0x4000); the ranges do not overlap. 9 distinct
files; all load (`tests/fmt/test_retail.cpp`).

## OpenMA

The original trusts every count and offset; OpenMA rejects tables whose
entries or strings lie outside the payload. Strings are copied out of the
buffer (`std::u16string`); `fmt::utf16ToUtf8` converts them for tools.
