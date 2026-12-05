# Vertex and index data (.geomVert, .geomFace)

The geometry every [.mesh](mesh-material.md) names: 7,494 distinct
`.geomVert` and 4,093 distinct `.geomFace` files on the disc. Classes
`VertexData` and `IndexData` (GraphRend\Geometry, MA `0x40180`-`0x41200`).
Reader: `src/fmt/Geometry.h`. Parity: [../parity/fmt.md](../parity/fmt.md).

`VertexData::LoadFile` (`0x40a7c`) and `IndexData::LoadFile` (`0x41080`)
open the file, try it as a [ChunkIO](chunkio.md) file and, when it is not
one, rewind and parse a text form (`[vertex info]` with `num_verts`, `flags`
and `[points]`/`[normals]`/`[uv1]`/`[uv2]` sections, `VertexData::Load`
`0x408e0`; `[face info]` with `num_faces` and `[faces]`, `IndexData::Load`
`0x40f80`). **No retail file uses the text form**; OpenMA reads only the
binary one.

## .geomVert: top chunk `VERS`

`VertexData::LoadBinary` (`0x40800`) opens `VERS`, finds `info` from the
first child and `data` after it (so `data` before `info` is not found):

| Child | Payload |
| --- | --- |
| `info` | 36 bytes: `u32 version` (must be 3), `u32 vertexCount`, `u32 flags`, `f32 boundsMin[3]`, `f32 boundsMax[3]` |
| `data` | `vertexCount * stride` bytes, read straight into the vertex buffer |

The bounds go to VertexData+0x30..+0x44; on every retail file they are the
minimum and maximum of the positions. `VertexData::Create` (`0x40790`) makes
a buffer of `count * GetStride(flags)` bytes and the payload is copied into
it whole: a payload of another size would overrun it or leave it partly
unset. OpenMA refuses such a file.

### Vertex flags and stride

| Flag | Name | Bytes |
| --- | --- | --- |
| `0x1` | `FVF_POINT` | 12 (float3 position) |
| `0x2` | `FVF_NORMAL` | 12 |
| `0x4` | `FVF_POINTSIZE` | 4 |
| `0x8` | `FVF_DIFFUSE` | 4 |
| `0x10` | `FVF_SPECULAR` | 4 |
| `0x20` | `FVF_RHW` | 4 |
| `0x1000` | `FVF_UV1` | 8 (one float2 set) |
| `0x2000` | `FVF_UV2` | 16 (two sets) |
| `0x4000` | `FVF_UV3` | 24 (three sets) |
| `0x8000` | `FVF_UV4` | 32 (four sets) |

`VertexData::GetStride` (`0x40380`) adds them up: each `FVF_UVn` flag stands
for n coordinate sets, so `UV1|UV2` is 24 bytes. The text form's flag names
are found with `strstr` (`ParseFVFFlagsString` `0x33b80`), so `FVF_POINTSIZE`
also sets `FVF_POINT`. `FVFFlagsToD3DFVF` (`0x33b20`) gives the buffer's
D3DFVF: XYZ, or XYZRHW with `FVF_RHW`, NORMAL, DIFFUSE, SPECULAR, and TEX1 to
TEX4 or-ed together (UV1|UV2 becomes TEX3); the point size has no D3D bit.

The attributes are interleaved in D3D FVF order: position, (rhw), normal,
(point size), diffuse, specular, texture sets (inferred from the D3DFVF;
retail files have only positions, normals and texture sets). Retail flags:
`0x1003` (position, normal, one set; 32 bytes) 5,170 files, `0x2003` (two
sets; 40 bytes) 2,048, `0x0003` (24 bytes) 276.

## .geomFace: top chunk `INDX`

`IndexData::LoadBinary` (`0x40cb0`): `vidx` from the first child, then
`nidx` and `data`, each found after the previous one.

| Child | Payload |
| --- | --- |
| `vidx` | `u8 version`, must be 1 |
| `nidx` | `u32 indexCount` |
| `data` | `indexCount` u16 indices into a D3D index buffer (`IndexData::Create` `0x40bd0`) |

Every retail index list is a triangle list (count a multiple of 3; every
`.mesh` says `type = INDEXEDLIST`, which the loader does not read). For all
276,919 mesh entries whose geometry is in their archive or in Common.mgf, the
largest index is below the vertex count of the paired `.geomVert`.
