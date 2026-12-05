# Bitmap fonts (.mgFont)

`\Fonts\<Language>\*.mgFont` in `text.mgf`, with their texture pages
`<font>_NN.tif` ([pic.md](pic.md)) beside them: ArialReg20,
ArialUnicodeMSBold10/14, EigenstateReg16 and EurostileXboxThin16 per
language, 15 distinct files. Class `mgFont` (MA `0x7b570`-`0x7c6d0`). Reader:
`src/fmt/Font.h`. Parity: [../parity/fmt.md](../parity/fmt.md).

`mgFont::Load` (`0x7c260`) refuses a second load, tries the binary form (a
[ChunkIO](chunkio.md) file with a `'FONT'` chunk) and otherwise rewinds and
reads the INI form. **Every retail font is the INI form**, `file_version =
1.20`. After either it looks up the default glyph (DefaultChar) and then the
break glyph (BreakChar) through the ranges.

## INI form

The [engine INI](engine-ini.md) dialect; every retail file starts with an
empty CRLF line.

* `[fileinfo]` `file_version`, scanned `" %f"`, at least 1.0
  (`mgFont::LoadIni`, `0x7c060`).
* `[mgFont]` (`mgFont::ParseHeader`, `0x7bca0`), each key checked in this
  order; any failure fails the load:

  | Key | Scan | Check |
  | --- | --- | --- |
  | `FontName` | `%s` (so `Arial Reg` gives `Arial`; 64 characters kept) | present |
  | `PointSize` | `%d` | 0..0xffff |
  | `NumCodes` | `%d` | 0..0xffff |
  | `NumPages` | `%d` | 0..256 |
  | `Flags` | `%x` | present |
  | `Width` | `%d` | 0..0x7fff |
  | `Height` | `%d` | 0..0x7fff |
  | `Ascent` | `%d` | 0..Height+1 |
  | `GlobalSpacing` | `%d` | optional; outside -Width..Width it becomes 0 |
  | `FirstChar` | `%x` | 0..0xffff |
  | `LastChar` | `%x` | 0..0xffff |
  | `BreakChar` | `%x` | FirstChar..LastChar |
  | `DefaultChar` | `%x` | 0x1f when missing; FirstChar..LastChar |
  | `Ranges` | `%d` | 1..1000 |

  Then the arrays are allocated (`0x7b620`: one block holding the 0x68-byte
  header, the ranges, the glyphs and the page textures).
* `[GlyphRangeData]` (`mgFont::ParseGlyphRanges`, `0x7bb40`): `Ranges` lines
  `range = start, end, length`, scanned `" %hd, %hd, %hd"` (all three
  needed). Codes `start..end-1` map to the next `length` glyphs.
* `[GlyphData]` (`mgFont::ParseGlyphData`, `0x7bbc0`): `NumCodes` lines
  `glyph = code, flags, A, B, C, A+B+C, xOffset, yOffset, width, height, u1,
  v1, u2, v2, page`, scanned `" %hx, %hx, %hd x8, %f x4, %d"` (all 15
  needed) into 40-byte glyphs (flags first, then the code).
* `[mgFont]` again (`mgFont::ParseIni`, `0x7ba40`): `NumPages` lines
  `material = "<file>"`, scanned `" \"%[^\"]"`. `LoadIni` then loads each
  page as a texture through the renderer (or `LoadImageFile` in tools),
  relative to the font's folder, which `0x7c370` pushes as the current
  directory.

## Binary form (unused)

`mgFont::LoadBinary` (`0x7b760`): `'FONT'` with children found from the first
each time: `ver ` (f32, must be 1.0), `data` (read into a zeroed 0x68-byte
local; its first 0x5c bytes become the header), `tnam` (the texture base
name), `rngs` (8 bytes per range), `glph` (40 bytes per glyph). The pages are
`<tnam>_01.tif`, `_02.tif`, ... (`"%s_%02d.tif"`).

## Header and glyphs

The header (0x5c bytes): u32 Flags, u16 Width, Height, Ascent, NumCodes,
BreakChar, DefaultChar, FirstChar, LastChar, NumPages, PointSize, Ranges,
s16 GlobalSpacing, char[64] FontName. A range is {u16 start, u16 end, u16
length, pad}; a glyph {u16 flags, u16 code, s16 A, B, C, A+B+C, xOffset,
yOffset, width, height, f32 u1, v1, u2, v2, s32 page}.

Glyph lookup (`0x7ab70`) walks the ranges in order, counting the glyphs
before each; a code in `[start, end)` gives glyph `code - start + before`;
a code in no range gives the default glyph (looked up at load time, before
which it is null). In every retail font the ranges cover the glyphs in order:
each glyph is found by its own code.

## OpenMA

* Values a failed scan leaves unset are 0 (the original's are uninitialised).
* `FontName` keeps 63 characters plus the NUL (the original writes a 65th
  byte past the field for a 64-character name); a binary header's name is
  NUL-terminated at its last byte.
* A binary `rngs` or `glph` chunk shorter than its array is rejected; a range
  pointing past the glyphs gives the default glyph.
* Page textures are not loaded here: `Font::pages()` names them.
