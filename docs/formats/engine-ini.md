# The engine's INI dialect (IniFile)

mgCore's `IniFile` (MA `0x1fe1e0`-`0x1ff5d0`) reads every text asset of the
game: `.mesh`, `.mat`, `.node`, `.bv`, `.mgFont` ([mgfont.md](mgfont.md)),
`.mgv`, `.road`, `.map` and the `.ini`/`.txt` files (campaign, mission
lists, skins). It is unrelated to OpenMA's own settings file (`core/Ini.h`).
Reader: `src/fmt/IniFile.h`, with the `sscanf` replacement in
`src/fmt/Scan.h`. Parity: [../parity/fmt.md](../parity/fmt.md).

## Lines

`Parse` (`0x1ff000`) reads the whole file into one buffer and works in place:

* **Only CR ends a line.** At each CR the line ends and the byte after the
  CR is skipped (normally the LF, but whatever it is). Text after the last CR
  is never read: a final line without a line end is dropped. 16 retail `.mat`
  and 2 `.node` files end so; 12 `.mat` files lose a real key that way
  (`correct_shading` 3, `animRandomStart` 7, `base_mipmap_bias` 2) and the
  game runs with the defaults, which the port must keep. (The census map
  counts 13; the thirteenth is a commented-out key.)
* An LF without a CR is ordinary text: the `ctime()` stamps in 41 `.node` and
  37 `.road` files end in an LF that stays in the value, with the comment
  after it on the same line.
* A file of LF line ends is a single unterminated line, so nothing.
* After the last line an `__EndOfFile__` record is appended, a section of its
  own (hash 0).

Each line becomes a record `{header, text, value, comment, hash}`:

1. **Comment:** the first `;` outside double quotes. A `"` toggles the quote
   state unless the byte before it is `\`. The `;` becomes a NUL and the
   comment is the text after it.
2. **Key:** the first non-blank character (blanks are space and tab), if an
   `=` follows it on the line; otherwise that character if it is the line's
   first `[` (a section header); otherwise none. The `=` search runs before
   the comment is cut, so an `=` inside a comment counts.
3. When there is no comment, or no key, or the key starts before the comment,
   the **value** starts right after the first `=` (or is the whole line when
   there is none), the key is split off (`SplitLine`, `0x1fe390`) and the
   value loses its trailing blanks. Its leading blanks stay: `FontName  =
   Arial Reg` has the value `" Arial Reg"`. Otherwise (a comment line whose
   comment holds an `=`) the record has neither key nor value.
4. `SplitLine` ends a section header after its `]` (the name keeps its
   brackets: `[mgFont]`) and a key at its last non-blank character before the
   `=`, skips the key's leading blanks and hashes it. A header without `]`
   asserts ("IniFile Section header must end with ']'") and the record loses
   its key and value.

So blank lines, comment lines without `=` and lines without `=` have no key
and a value (empty for blank and comment lines); `.map` files list their
nodes as such keyless `= ...` lines.

## Lookups

Records sit in one list of lines and one list of section headers, each
circular, and the reader keeps a current section and a current line:

* Keys and section names are found by `HashKey` (`0x1fe330`): the text is
  lower-cased (`_strlwr`, ASCII only) and hashed with the engine CRC-32
  (`core/Crc32.h`, seed `0xFFFFFFFF`, no final xor). Lookups are therefore
  case-insensitive, and a key matches only a line with a value.
* `FindSection("[name]")` (`0x1feb80`) needs the brackets (a name not
  starting with `[` fails at once). It makes the matching section current and
  puts the cursor on its header; a miss makes the **first** section current,
  so later key lookups search it.
* `FindKey(key)` (`0x1fe810`) searches from the line after the cursor to the
  end of the current section, then from the section's header round to where
  it started, and leaves the cursor on the hit. A miss leaves the cursor on
  the section's last line.
* `NextKey(key)` (`0x1fe8b0`) searches forward from the line after the cursor
  to the end of the section (any line with a value when the key is null);
  repeated keys (`material`, `range`, `glyph`, `file`, `skin`, ...) are read
  this way. A miss leaves the cursor on the section's last line.
* `Scan(key, format, ...)` (`0x1fe930`) is `FindKey` then `sscanf` on the
  value: 0 when the key is missing, otherwise `sscanf`'s result, which is -1
  for an empty value (callers test `!= 0`, so an empty value counts as
  found and leaves the targets unset).
* `GetBool(key, out)` (`0x1fe9f0`) scans `" %s"` into a 256-byte local and
  `ParseBool` (`0x1fe430`) gives true when the word starts with `true` or
  `yes` (any case) or with a digit other than `0`. A missing key leaves `out`
  alone and returns false.
* `0x1fe790` scans the cursor line's value when its key matches, without
  searching; `0x1fe9a0` moves to the next section and `0x1fe9d0` gives the
  current section's name.

## sscanf

The values are read with the Xbox C runtime's `sscanf`. OpenMA replaces the C
runtime, so `fmt::scan` implements the conversions the game uses with the
2002 Microsoft runtime's documented behaviour (inferred): `%d %i %u %x %o`
(with `h`), `%f %e %g` (with `l`), `%s`, `%c`, `%[...]`/`%[^...]` with
ranges, `%%`, `*` and widths; integers accumulate in 32 bits; `%x` accepts
`0x`; floats are decimal only (no `inf`, `nan` or hex) and rounded once to
the target type; the result is the number of assignments, or -1 when the
input ends before the first conversion.

## OpenMA

* The original reads one byte before the buffer when the file's first byte is
  a `"`, and before a line when trimming an all-blank value on the first
  line; OpenMA treats that byte as neither `\` nor blank.
* A section header without `]` keeps its line without key or value (the
  original crashes after the assert).
* `GetBool` on an empty value tests an empty word (false); the original tests
  its uninitialised buffer.
* The writer side (`AddSection`, `AddLine`, `Save`) and the `__StartOfFile__`
  record a freshly constructed, unparsed IniFile holds are not ported: the
  game never writes its assets.
