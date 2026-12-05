# Parity record: fmt (chunk files, INI, textures, text, fonts)

## Scope

The readers of the engine's own containers and the formats built on them, part
1 of the `fmt` module. Format notes: [chunkio](../formats/chunkio.md),
[engine-ini](../formats/engine-ini.md), [pic](../formats/pic.md),
[mgtext](../formats/mgtext.md), [mgfont](../formats/mgfont.md).

Original ranges: mgCore `ChunkIO` `0x1ffe80`-`0x200d70`, `IniFile`
`0x1fe1e0`-`0x1ff5d0`, `mgBitmap` `0x1fb900`-`0x1fdd30`, `mgPalette`
`0x201230`-`0x2016f0`, `Swizzle.cpp` `0x201770`-`0x202190`, `TextManager` /
`TextTable` `0x21c690`-`0x21d170`, `mgFont` `0x7ab70`-`0x7c450`, and the
texture format table at `0x345c58` (read by `mgD3DTexture::LoadMGP`
`0x3ea70`).

| File | Lines | Class | Notes |
| --- | --- | --- | --- |
| `src/fmt/ChunkIO.{h,cpp}` | 205 + 392 | F | MGIc reader and writer |
| `src/fmt/IniFile.{h,cpp}` | 160 + 340 | F | the engine's INI dialect |
| `src/fmt/Scan.{h,cpp}` | 60 + 405 | O | replaces the C runtime's `sscanf` |
| `src/fmt/Swizzle.{h,cpp}` | 73 + 148 | F | Swizzler masks; (un)swizzle by them |
| `src/fmt/Dxt.{h,cpp}` | 34 + 128 | O | replaces the GPU's DXT decoding |
| `src/fmt/PicImage.{h,cpp}` | 141 + 483 | M | PIC reader (F), level layout and RGBA conversion (O) |
| `src/fmt/DdsImage.{h,cpp}` | 72 + 228 | O | replaces D3DX's DDS cube map loader |
| `src/fmt/TextTable.{h,cpp}` | 73 + 144 | F | `.mgText` |
| `src/fmt/Font.{h,cpp}` | 105 + 302 | F | `.mgFont` |
| `tools/matool/cmd_{tex,text,font}.cpp` | 145 + 81 + 78 | O | tools |
| `tests/fmt/*` | | O | tests |

## Functions

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `fmt::ChunkReader::open` | `0x200a00 ChunkIO::AttachStream` (`0x200a50 Open`, `0x200b30 OpenShared`) | deviation | takes the whole file as a byte span instead of a stream; any header failure reports `0x80070011` as the original does |
| `fmt::ChunkReader::readHeader` | `0x200850 ChunkIO::ReadHeader` | verified | magic before version; keeps count, +0x14 word, first chunk at 0x20 |
| `fmt::ChunkReader::readDirectory` | `0x200770 ChunkIO::ReadDirectory` | deviation | rejects a directory whose entries lie outside its blob (the original trusts it); never in retail data |
| `fmt::ChunkReader::findDirectoryEntry` | `0x200040 ChunkIO::FindDirectoryEntry` | verified | |
| `fmt::ChunkReader::findTopChunk` | `0x200090 ChunkIO::FindTopChunk` | verified | at most count + 1 headers |
| `fmt::ChunkReader::openChunk` | `0x200610 ChunkIO::OpenChunk` | verified | incl. the full-directory scan from `offset + size - 16` |
| `fmt::ChunkReader::findChunk` | `0x2003a0 ChunkIO::FindChunk` | deviation | a child of size 0 fails (`ReadFailed`) where the original loops forever |
| `fmt::ChunkReader::chunkData` | `0x2004f0 ChunkIO::ReadChunkData` | deviation | returns a view of the payload instead of copying it; a child smaller than 8 bytes fails as the original's negative-length read does |
| `fmt::ChunkReader::chunkDataSize` | `0x2005b0 ChunkIO::GetChunkDataSize` | verified | `0 - 8` with no child |
| `fmt::ChunkReader::readValue` | the callers' `ReadChunkData(&local)` | deviation | copies at most `sizeof(T)`; the original copies the whole payload over the local |
| `fmt::ChunkWriter::writeChunk` | `0x200230 ChunkIO::WriteChunk`, `0x2001d0` (start a top chunk) | verified | refuses zero tags and empty payloads |
| `fmt::ChunkWriter::endTopChunk` | `0x200120` (close a top chunk) | verified | |
| `fmt::ChunkWriter::finish` | `0x200c80` (close), `0x200900 ChunkIO::WriteHeader` | verified | no directory is written |
| `fmt::fourcc`, `fourccName`, `isChunkFile`, `listChunks` | | openma | tools and tests |
| `fmt::IniFile::parse` | `0x1ff000 IniFile::Parse`, `0x1fe390 IniFile::SplitLine` | deviation | same records, cursor and sentinel; a section header without `]` keeps its line without key or value (the original asserts, then crashes); the bytes before the buffer the original reads are taken as neither `\` nor blank |
| `fmt::IniFile::hashKey` | `0x1fe330 IniFile::HashKey` | verified | `_strlwr` then CRC-32 from `0xFFFFFFFF` |
| `fmt::IniFile::findSection` | `0x1feb80 IniFile::FindSection` | verified | a miss makes the first section current |
| `fmt::IniFile::findKey` | `0x1fe810 IniFile::FindKey` | verified | circular search; a miss leaves the cursor on the section's last line |
| `fmt::IniFile::nextKey` | `0x1fe8b0 IniFile::NextKey` | verified | |
| `fmt::IniFile::nextSection` | `0x1fe9a0` | verified | |
| `fmt::IniFile::currentSection` | `0x1fe9d0` | verified | |
| `fmt::IniFile::currentKey` | `0x1fe780` (the cursor's record) | verified | |
| `fmt::IniFile::scan` | `0x1fe930 IniFile::Scan` | verified | 0 when missing, else the scan's result (-1 for an empty value) |
| `fmt::IniFile::scanCurrent` | `0x1fe790` | deviation | a cursor line without a value gives 0 (the original passes a null string to `sscanf`) |
| `fmt::IniFile::getBool` | `0x1fe9f0 IniFile::GetBool`, `0x1fe430 IniFile::ParseBool` | deviation | an empty value tests an empty word (false); the original tests its uninitialised buffer |
| `fmt::IniFile::getInt`, `getHex`, `getFloat`, `getString`, `getQuoted`, `getVector3`, `lines`, `sectionCount` | | openma | `scan` with the formats the original's callers use; listings |
| `fmt::scanValues` / `fmt::scan` | the C runtime's `sscanf` (replaced) | inferred | the 2002 Microsoft runtime's documented behaviour: 32-bit integer accumulation, `0x` for `%x`, decimal floats rounded once, -1 on input failure before the first conversion |
| `fmt::Swizzler::Swizzler` | `0x201770` Swizzler ctor (`0x1fc600`, mgBitmap's copy) | verified | |
| `fmt::Swizzler::swizzleU`, `swizzleV`, `swizzleW` | `0x2017f0`, `0x201820` | verified | W by the same rule (inferred) |
| `fmt::unswizzle`, `fmt::swizzle` | the GPU's swizzled addressing | inferred | texel (x, y) at `U(x) | V(y)` with the Swizzler's masks; checked on the 31 retail swizzled mip chains (level 1 vs a box filter of level 0: 0.4 of 255 on average) |
| `fmt::swizzledChainSize` | | openma | levels back to back, verified on the data |
| `fmt::cubeFaceOffset`, `unswizzleCube` | | inferred | faces padded to 128 bytes (XDK); no retail swizzled cube map exists |
| `fmt::decodeDxt`, `decodeDxtBlock`, `dxtSurfaceSize` | the NV2A's DXT decoding (replaced) | inferred | BC1/2/3; rounding of the interpolants is OpenMA's |
| `fmt::readPic(span)` | `0x1fd820 mgBitmap::LoadMGP` | verified | |
| `fmt::readPic(ChunkReader&)` | `0x1fd2c0 mgBitmap::ReadMGP` | deviation | same chunk order and version rules; fails on a height of 0 (the original divides by it), more than 32 levels, flag 0x20 (caller memory), and a palette asked for a bitmap that is not P8 (the original has no palette to fill) |
| `allocate` (PicImage.cpp) | `0x1fcf90 mgBitmap::Allocate` | verified | pitch, bpp, size, mip tail, levels; the memory itself is a `std::vector` |
| re-pitch path in `readPic` | `0x1fc670` | verified | rows of `size / height` bytes onto a 64-byte pitch, padding zeroed |
| `fmt::readPalette` | `0x201650 mgPalette::ReadChunk`, `0x2012f0` (allocate entries) | deviation | copies only the entries that fit |
| `fmt::picD3DFormat` | `0x1fbd10` | verified | |
| `fmt::engineTextureFormat` | the lookup in `0x3ea70 mgD3DTexture::LoadMGP`, table `0x345c58` | verified | table bytes checked |
| `fmt::picD3DHeader` | `0x1fca90 mgBitmap::BuildD3DTextureHeader` | verified | |
| `log2OfPowerOfTwo` (PicImage.cpp) | `0x1f5bc0 Math::Log2OfPowerOfTwo` | verified | |
| `fmt::picLevels`, `picLevelData`, `decodePicLevel`, `picPixelsToRgba`, `picBytesPerPixel`, `picFormatName` | the GPU's reading of the texture (replaced) | inferred | level layout verified on all 1,982 retail textures; 4- and 5-bit channels widened by replication |
| `fmt::readDds`, `decodeDdsSurface`, `ddsFormatName` | D3DX `D3DXCreateCubeTextureFromFileInMemoryEx` in `0x343d0 LoadCubeTextureFromFile` (replaced) | inferred | the DDS layout; the 128x126 cube map is decoded as stored |
| `fmt::TextTable::load` | `0x21cf80 TextTable::Load` | deviation | rejects counts, offsets and strings outside the payload; copies the strings |
| `fmt::TextTable::find` | `0x21ccf0 TextTable::Find` | verified | id range check, then the map |
| `fmt::TextManager::getString` | `0x21c700 TextManager::GetString` | verified | tables in load order, `L"NULL"` |
| `fmt::TextManager::addTable` | `0x21c900 TextManager::LoadTable` (the append) | verified | the path `Text\<Language>\<file>` and the resource manager are the caller's |
| `fmt::utf16ToUtf8`, `TextTable::entries` | | openma | |
| `fmt::Font::load` | `0x7c260 mgFont::Load` | verified | binary first, then INI; default glyph then break glyph |
| `fmt::Font::loadBinary` | `0x7b760 mgFont::LoadBinary` | deviation | short `rngs`/`glph` chunks rejected; the name is NUL-terminated; pages named, not loaded |
| `fmt::Font::loadIni` | `0x7c060 mgFont::LoadIni`, `0x7bca0 ParseHeader`, `0x7bb40 ParseGlyphRanges`, `0x7bbc0 ParseGlyphData`, `0x7ba40 ParseIni` | deviation | same keys, order, scans and range checks; unset values are 0; FontName keeps 63 characters; pages named, not loaded |
| `fmt::Font::allocate` | `0x7b620` | verified | |
| `fmt::Font::findGlyph` | `0x7ab70` | deviation | a range pointing past the glyphs gives the default glyph (the original reads past its array) |

## Missing

| MA | What porting it needs |
| --- | --- |
| `0x1ff510 IniFile::Load` | the file layer (vfs): it opens the file through StreamIO and calls Parse |
| `0x1feeb0 IniFile::IniFile`, `0x1fed70` (the `__StartOfFile__`/`__EndOfFile__` records of an empty file), `0x1fecb0` (clear), `0x1fef70` dtor, `0x1fe670`, `0x1fe740 DupString`, `0x1fec70` | not needed as such: memory management of the records, replaced by `std::vector`; the start record matters only to the writer |
| `0x1ff340 AddSection`, `0x1ff420 AddLine`, `0x1febe0 Save`, `0x1fea50 WriteTo`, `0x1fe490`, `0x1fe520` | the writer; the game writes no INI asset (only tools would) |
| `0x1fe1e0`, `0x1fe2a0` | BMP load/save wrappers (`WinBMP`), not IniFile code; the BMP path is unused by retail data |
| `0x1ffe80 ChunkIO::ChunkIO`, `0x200ce0` dtor, `0x200d30`, `0x200d50`, `0x200d60`, `0x200bd0` (open mode) | replaced by the span-based reader |
| `0x200720 WriteDirectory`, `0x1fff50`, `0x1fffe0`, `0x200380` | the writer's directory mode; nothing writes one |
| `0x1fb980 mgBitmap::WriteMGP` | a PIC writer, for tools |
| `0x1fd560 mgBitmap::Swizzle`, `0x201950 Swizzle16Bit`, `0x201a70 Swizzle32Bit`, `0x202190 SwizzleRect` and `0x201850`-`0x202050` | the TIFF import path (swizzling converted images in place); retail textures are already swizzled |
| `0x1fcbe0`, `0x1fbdd0`-`0x1fc5a0` | per-format pixel accessors of `mgBitmap` (vtables), needed by the terrain code that reads the embedded bitmaps |
| `0x201230`-`0x2016f0` (rest of `mgPalette`) | palette construction and lookup, with the terrain bitmaps |
| `0x7c370` | opening a font by path with its folder pushed as the current directory: the vfs and the font manager |
| `0x7ae90 mgFont::DrawString` and `0x7abd0`-`0x7b540` | text layout and drawing: the renderer and UI work |
| `0x7b570 mgFont::mgFont`, `0x7b710` dtor, `0x7b5f0`-`0x7b6a0` | construction and release; replaced by the class's own members |
| `0x21cb90 FontManager::LoadFont`, `0x21c740`-`0x21cb70` | the text and font managers' resource handling (`Fonts\<Language>\`), with the resource manager |

## Summary

verified 30, fixed 0, deviation 14, inferred 6, open 0, openma 4.
