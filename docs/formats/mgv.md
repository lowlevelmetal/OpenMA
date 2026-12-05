# Movie descriptors (.mgv)

[Engine INI](engine-ini.md) files naming a Bink movie or a sprite sequence:
57 distinct files (29 in movies.mgf, 28 in Common.mgf). Loader:
`MovieDesc::Load` (MA `0x2066b0`). Reader: `src/fmt/MovieDesc.h`. Parity:
[../parity/fmt.md](../parity/fmt.md).

`MovieDesc::Load` parses the file, pushes its folder as the current
directory, finds `[movie]` (any case) and reads `type` (`" %s"`,
`_stricmp`): `movie` makes a BinkMovie, `sprite` a SpriteMovie; anything else
fails. The class's Load follows (vtable slot 1).

## Bink movies: `BinkMovie::Load` (`0x2078b0`)

1. The source path (`MovieDesc::BuildSourcePath` `0x207160`): `file`
   (`" %s"`, so not quoted in the data; required), `SrcPath` (quoted; a `\`
   is added when missing), `region` (bool: insert `PAL\` when the display
   runs at 50 Hz, else `NTSC\`), `localized` (bool: insert `<language>\`).
   The path is `SrcPath + folder of file + region + language + name +
   extension`; **it must exist**.
2. `ImageType` (`0x207310`, `_stricmp`): the engine texture format index the
   frames are decoded to: `X8R8G8B8` 7, `R6G5B5` 8, `R5G6B5` 9, `A8R8G8B8` 6,
   `R5G5B5A1` 10, `A4R4G4B4` 11, `YUV2` 18 (the default).
3. `AudioType` (`0x207490`): `5.1` 1, `4.1` 2, `4.0` 3, `2.0` or `stereo` 4
   (the default), `1.0` or `mono` 5, `none` 0. `5.1`, `stereo`, `mono` and
   `none` are compared without case, the others exactly.
4. `FrameRate` (`" %f"`; above 0: period = `1.0f / fps`) and `Rate`
   (milliseconds; period = `ms * 0.001f`, over FrameRate); 0 means Bink's own
   rate.
5. `loop`, `play`, `preload`, `noskipframes` (bools).

Retail: the 8 cinematics (`SrcPath = "D:\Movie"`, naming the loose disc
movies) are `YUV2` with `5.1` sound; the 17 clips
inside movies.mgf (mech selection, front-end background) are `X8R8G8B8`
with `none`. (The census says YUV2 and 5.1 in all.)

## Sprites: `SpriteMovie::Load` (`0x208250`)

1. The frames (`SpriteMovie::LoadFrames` `0x208080`): the number of `file`
   lines **after the cursor** (the `type` line) is counted with `NextKey`;
   then that many are read starting from the first `file` line of the
   section (`FindKey`, then `NextKey`). Each is scanned
   `` "%[^"]",%d,%d`` (the name and an optional offset); a line without a
   quoted name, or a texture that does not load, fails the sprite. Without
   any `file` line the sprite fails.
2. The frame period: 1/15 s (`0x3d888889`), then `framerate` (fps, above 0)
   and `rate` (ms) as for Bink movies.
3. `size = w,h` (`" %d,%d"`, both needed; else the first frame's size).
4. `loop`, `play`, `noskipframes` (bools); a playing sprite starts at once.

Retail: 32 sprites with 167 frames between them, all with the `type` line
before the `file` lines.
