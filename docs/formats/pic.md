# PIC bitmaps and DDS cube maps

Every texture the game ships is a **PIC bitmap** (mgCore `mgBitmap`) in a
[ChunkIO](chunkio.md) file, whatever its name: the archives call them
`*.tif` (`FindTexture` also accepts `*.mgp`; no such file exists), and the
world files embed more of them. The pixel data is already in the Xbox GPU's
layout. The environment cube maps are standard **DDS** files instead, which
the original hands to D3DX. Readers: `src/fmt/PicImage.h`,
`src/fmt/Swizzle.h`, `src/fmt/Dxt.h`, `src/fmt/DdsImage.h`. Parity:
[../parity/fmt.md](../parity/fmt.md).

## The PIC chunk

A top-level chunk `'PIC '` whose children `mgBitmap::ReadMGP` (`0x1fd2c0`)
reads in this order, `'ver '` from the first child and every other one on
from the previous (so the order is required):

| Tag | Type | Meaning |
| --- | --- | --- |
| `ver ` | u8 | version: 2 in every retail file |
| `flgs` | u32 | format flags (below); version 1 stores the low 3 bits one lower and the reader adds 1 |
| `wdth` | u32 | width |
| `hgt ` | u32 | height |
| `mips` | u32 | level count (version 2 only) |
| `size` | u32 | byte count of `bits` (version 2 only); when both `mips` and `size` were read the reader adds flag 0x40 |
| `bits` | bytes | the pixel data |

Quirk: a version-2 file with `mips` but no `size` loses its `bits` too, as
the failed search for `size` leaves the walk at the end of the chunk.

A palettised bitmap is followed by a second top-level chunk `'PAL '`
(`mgPalette::ReadChunk`, `0x201650`): `pver` (u8, 1, not checked), `nclr`
(u32 colour count, 256), then `rgb ` (searched from the first child again:
`nclr` D3DCOLORs, `0xAARRGGBB`). The palette is read only when the caller
asks for a P8 bitmap; textures never do (they pass `0x80000000`), and
`mgD3DTexture::LoadMGP` (`0x3ea70`) asserts on palettised images. P8 and L8
occur only in the bitmaps embedded in world files (terrain data).

## Format flags

| Bits | Meaning |
| --- | --- |
| 0x07 | uncompressed format: 0 A8R8G8B8, 1 R5G6B5, 2 A1R5G5B5, 3 A4R4G4B4, 4 P8, 5 L8, 6 X8R8G8B8 |
| 0x08 | clear the pixels when allocating |
| 0x10 | **swizzled** (the levels are in the GPU's swizzled order) |
| 0x20 | pixels in caller memory |
| 0x40 | the data size came from the file |
| 0x700 | DXT: 0x100 DXT1, 0x200 DXT2, 0x300 DXT3, 0x400 DXT4, 0x500 DXT5 |
| 0x80000000 | GPU (contiguous) memory: every texture |

`mgBitmap::Allocate` (`0x1fcf90`) derives the row pitch, bytes per pixel and
allocation size: uncompressed formats have a pitch of `width * bpp` rounded up
to 64 bytes and `pitch * height` bytes; DXT1 a "pitch" of `width * 2` and
`width * height / 2` bytes; DXT2-5 `width * 4` and `width * height`. Without
flag 0x40 a mip tail is added (each level a quarter of the one before, the
tail rounded up to 16 bytes); with it and a non-zero `size`, `size` is the
allocation. The level count is `mips`, at least 1.

## The pixel data

`bits` is exactly what the GPU reads, rounded up to 16 bytes (verified on all
1,982 distinct retail textures and the 100 embedded bitmaps):

* **DXT** (any flags 0x700): each level `ceil(w/4) * ceil(h/4)` blocks of 8
  (DXT1) or 16 bytes, levels back to back, blocks row by row (never
  swizzled). The GPU decodes them; `fmt::decodeDxt` is a CPU decoder for
  tools and for renderers without BCn (5:6:5 widened by bit replication,
  thirds and DXT5 alpha steps rounded to nearest, inferred). DXT3/DXT5 colour
  blocks always use four colours; only DXT1 has the three-colour mode with
  transparent black.
* **Swizzled** (0x10): each level `w * h * bpp` bytes, back to back, each
  swizzled on its own. Swizzling (`Swizzler`, `0x201770`; mgBitmap keeps a
  copy at `0x1fc600`) spreads the bits of x, y (and z) over interleaved masks:
  output bit 0 goes to x, bit 1 to y, bit 2 to x, ..., a coordinate dropping
  out once it has no bits left. Square surfaces are Morton order with x on the
  even bits; surfaces 2 wide or 1 high come out linear. All swizzled textures
  are powers of two.
* **Linear** (uncompressed without 0x10): one level of `height` rows on the
  64-byte pitch. All such textures are single-level and not powers of two
  (`mgD3DTexture::Create` forces one level for those).

When `size / height` is not a multiple of 64 in a single-level uncompressed
bitmap, the reader re-lays the rows on a 64-byte pitch with zeroed padding
(`0x1fc670`); no retail file needs it. Otherwise the payload is copied as it
is. In the original a payload longer than the allocation overruns it.

## The D3D texture

`mgBitmap::BuildD3DTextureHeader` (`0x1fca90`) writes the resource header the
engine registers over the pixels (only for bitmaps in contiguous memory):
Common `0x00840001`, Data 0, Lock 0, Format
`((d3dformat | levels << 8) << 8) | 0x2a`, and

* for swizzled or DXT bitmaps, `(log2(h) << 4 | log2(w)) << 20` or-ed into
  Format and a Size of 0 (`Math::Log2OfPowerOfTwo`, `0x1f5bc0`, gives 0 for
  anything not a power of two);
* for linear bitmaps, Size `((pitch / 64 - 1) << 12 | (h - 1)) << 12 |
  (w - 1)`.

The D3DFORMAT (`0x1fbd10`): DXT1 `0x0c`, DXT2/3 `0x0e`, DXT4/5 `0x0f`;
swizzled A8R8G8B8 `0x06`, X8R8G8B8 `0x07`, R5G6B5 `0x05`, A1R5G5B5 `0x02`,
A4R4G4B4 `0x04`; linear `0x12`, `0x1e`, `0x11`, `0x10`, `0x1d`; anything
else 0. `mgD3DTexture::LoadMGP` then finds the level-0 format in the
19-entry table at `0x345c58` (`06 07 27 05 02 04 12 1e 37 11 3d 1d 0c 0e 0e
0f 0f 2a 24`), 5 when absent, and marks indices 6 to 11 as linear.

## Retail textures

The 1,982 distinct `.tif` files (by content):

| Format | Files |
| --- | --- |
| DXT1 | 1,245 |
| DXT3 | 196 |
| DXT5 | 175 |
| A8R8G8B8 swizzled / linear | 140 / 52 |
| R5G6B5 swizzled / linear | 30 / 115 |
| A4R4G4B4 swizzled / linear | 7 / 22 |

No A1R5G5B5, X8R8G8B8, DXT2 or DXT4; mip counts 1 to 8, sizes up to 1024.
`tests/fmt/test_retail.cpp` decodes every level of every one, and checks the
swizzle on the data: in the 31 swizzled mip chains, level 1 differs from a
2x2 box filter of level 0 by 0.4 on average (of 255).

## DDS cube maps

The 11 distinct `\Maps\*.dds` files (`<map>_env.dds` and `EnvMap_Rain.dds`,
named by the world attribute `EnvironmentMapName`) are loaded by
`LoadCubeTextureFromFile` (`0x343d0`) through
`D3DXCreateCubeTextureFromFileInMemoryEx`. D3DX is replaced, so
`fmt::readDds` follows the DDS layout: the 128-byte header (`"DDS "`, a
124-byte DDSURFACEDESC2), then each face (+X, -X, +Y, -Y, +Z, -Z, those
present by caps2 bits 0x400 << face) with its levels, linear rows, never
swizzled. All 11 are cube maps (caps2 `0xFE00`) with one level: DXT1 (6),
DXT3 (2), A8R8G8B8 (2) and R5G6B5 (1, the 32x32 `misson02_env.dds` of the
Junkyard multiplayer maps); 128x128 (7), 256x256 (2), 32x32 (1), and
`mission04_env.dds` is **128x126**. Its faces are decoded as
stored; what the Xbox D3DX made of a non-square cube map (it creates the cube
from the width and filters each face into it, per the D3DX documentation;
inferred) is the renderer's question, and open.
