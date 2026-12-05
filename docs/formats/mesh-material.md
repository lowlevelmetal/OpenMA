# Meshes and materials (.mesh, .mat)

Both are [engine INI](engine-ini.md) files. 17,155 distinct `.mesh` and
5,252 distinct `.mat` files on the disc. Readers: `src/fmt/Mesh.h`,
`src/fmt/Material.h`. Parity: [../parity/fmt.md](../parity/fmt.md).

The readers run the original loaders' IniFile calls in the original order:
keys are found from the cursor the previous call left (`FindKey` searches the
current section circularly from the line after the cursor), so duplicate keys
and odd key orders give what the game got.

## .mesh (mgMesh)

`mgMesh::LoadFile` (`0x41ab0`) pushes the mesh's folder as the current
directory and parses the file; `mgMesh::ParseIni` (`0x41880`):

1. `FindSection("[mesh]")`, required.
2. `name`, scanned `` "%[^"]`` (quoted), optional (two retail meshes have
   none).
3. `vertices`, `faces`, `material`, each `` "%[^"]``, all required.
4. The vertex data, index data and material are loaded (cached by name); any
   failure fails the mesh. A unique material makes the mesh unique.
5. `shader` (quoted), optional: a vertex shader through the renderer. No
   retail mesh has one.

`[fileinfo]` and `type` (`INDEXEDLIST` in every file) are not read. Paths are
relative to the mesh's folder (`../Materials/x.mat`).

## .mat (mgMaterial)

`MaterialManager::LoadMaterialFile` (`0x3aa70`) pushes the material's folder,
parses the file, creates the material from its type and loads it; a failed
load deletes it.

### Creation: `MaterialFactory::CreateFromIni` (`0x3a7f0`)

`FindSection("[material]")`, then `type` scanned `" %s"` and compared
**exactly** (`repe cmpsb`, so case matters) with, in this order:

| Type | Class (ctor) | Number | Retail files |
| --- | --- | --- | --- |
| `BASE` | BaseMaterial (`0x3fa60`) | 1 | 4,200 |
| `SOLID` | SolidMaterial (`0x458d0`) | 0 | 75 |
| `DETAIL` | DetailMaterial (`0x44e00`) | 2 | 467 |
| `DETAIL_BLENDED` | DetailBlendedMaterial (`0x448a0`) | 3 | 0 |
| `BUMP` | BumpMaterial (`0x43ba0`) | 4 | 0 |
| `ENV` | EnvMaterial (`0x432b0`) | 5 | 476 |
| `ANIMATED` | AnimatedMaterial (`0x42e60`) | 6 | 34 |

Number 7 (InternalMaterial, `0x3a090`) is only made by the engine
(`MaterialFactory::CreateByType` `0x3a5f0`).

### Loading: `mgMaterial::Load` (`0x3cf40`)

1. Version: `IniFile::GetFileVersion` (`0x50a20`) is 1.0 without
   `[fileinfo]`, the `file_version` (`" %f"`) with it, and 0 when the section
   has no `file_version`, which fails the load. 46 retail materials have no
   `[fileinfo]`.
2. `[fileinfo]` `unique` (bool): not shared through the material cache (18
   files).
3. `FindSection("[material]")`.
4. `ParseDiffuse` (`0x3c970`): `diff_color` `" %i, %i, %i"`, all three
   required. The low byte of each value is kept; the base diffuse colour
   (+0x5c) is `byte * (1/255 as float)`. `selfillum_color` (optional) sets
   the D3D emissive colour to `byte * (1/510 as float)`: half intensity.
5. Version 2 or more only: `ParseSpecular` (`0x3ca30`): `shininess` (`" %f"`)
   required; when it is above 0, `shin_strength` and `spec_color` are
   required too, and the specular colour is `byte * strength * 1/255` (in
   that order) with power = shininess. Then `ParseTwoSided` (`0x3cb00`):
   `two_sided` (bool) **required**.
6. `ParseShading` (`0x3cb60`): `shading` (`" %s"`) required; `gouraud`,
   `flat` or `none` (`_stricmp`); another word is logged and changes nothing.
   Then `correct_shading` (bool, optional).
7. `ParseBlending` (`0x3cc40`): `blending` (`" %s"`) required: `normal`,
   `alpha`, `additive`, `subtractive` (`_stricmp`; one file says `Alpha`);
   then `opacity` (`" %f"`) **required**, taken only within 0..1.
8. The type's parameters (vtable +0x54), then its PostLoad (+0x58).

`amb_color` and `name` are not read by the loader. The D3DMATERIAL8 keeps its
constructor values (diffuse and ambient 1, 1, 1, 0.5, specular alpha 1)
apart from the emissive and specular colours and the power above.

### Render state (mgMaterial+0x6c)

`MaterialRenderState` is `{u32 mask, u32 bits, f32 opacity, f32 brightness}`;
`mask` says which fields of `bits` the material sets (MA `0x3d570` merges a
node's state over it, `0x3d160` applies it). Defaults (`0x3d550`): mask
0x117, bits 0x427 (gouraud, normal blending, Z write), opacity 0.5,
brightness 1.

| Bits | Meaning | Set by |
| --- | --- | --- |
| 0-1 | shading: 1 none (lighting off), 2 flat, 3 gouraud | `shading`; mask 0x1 |
| 2-4 | blend: 1 normal (alpha test at 0xe0), 2 alpha, 3 additive, 4 subtractive | `blending`; mask 0x2 |
| 8 | point filtering | nothing in the files |
| 9 | two-sided (CULLMODE NONE) | `two_sided`; mask 0x20 |
| 10 | Z write | `blending` normal sets it, the others clear it; mask 0x100 |

Opacity sets mask 0x40. `normal` is `bits & ~0x18 | 0x404`, `alpha` `bits &
~0x414 | 0x8`, `additive` `bits & ~0x410 | 0xc`, `subtractive` `bits &
~0x40c | 0x10`.

### Per type

| Type | Keys (in the order read) |
| --- | --- |
| SOLID | none |
| BASE (`0x40070`) | `base` (quoted, required), `base_tiling`, `base_mipmapping`, `base_mipmap_bias` |
| DETAIL (`0x44e80`) | `base` and `detail` (quoted, required), `detail_blend` (`modulate` 0, `alphablend` 1 (default), `colorblend` 2, compared exactly), `detail_blend_level` (`" %f"`, default 0.5) |
| DETAIL_BLENDED (`0x445a0`) | `base`, `detail_1`, `detail_2` (all required), `detail_blend_level` |
| BUMP (`0x43d80`) | `base`, `bump` (both required); two passes |
| ENV (`0x43510`) | `base` (required), `base_tiling`, `reflectivity` (`"%f"`, default 0.125), `EnvMapType` (`uniform` 0 (default), `masked` 1 with two passes, `modulated` 2) |
| ANIMATED (`0x43050`) | `base` (required), `animMaxFrameNum` (`"%d"`, default 64), `animLoops` (default -1), `animBlendFrames` (default true), `animPlaying` (default true), `animRate` (`" %f - %f"`, default 1 - 1), `animRandomStart` (`" %f"`), `base_tiling`, `base_mipmapping`, `base_mipmap_bias` |

* `base_tiling` (`0x3fbe0`): `strstr` for `U_WRAP`, `U_MIRROR`, `U_CLAMP`,
  `V_WRAP`, `V_MIRROR`, `V_CLAMP` in that order, a later match winning;
  values 1 wrap (default), 2 mirror, 3 clamp. **The older key `tiling` is
  not read**: the 45 materials that use it instead of `base_tiling` (44 of
  them particle materials with `U_MIRROR | V_MIRROR`) wrap.
* `base_mipmapping`: off when the word starts with `no` (4 files).
* The detail level becomes a texture factor: `ftol(level * 255.0)`, low
  byte, in all four bytes (`0x44db0`, `0x444b0`).
* Each texture is loaded as it is read; one that does not load fails the
  material (the renderer's check).
* ANIMATED: when `animRate` scans, the starting rate is `min + rand(max -
  min)`; when `animRandomStart` scans, the start time is `clock +
  rand(value)` (`MTRandom::RandFloat`): the loader draws from the game's
  random stream. The frames are `"%s %02d%s"` of the base's file name and
  extension without its folder (`leaves.tif` gives `leaves 01.tif` ..
  `leaves 64.tif`), loaded from 1 to `animMaxFrameNum`; frames that do not
  load are skipped. `MaterialDesc::animFrame(i)` names frame `i`;
  `animFrames()` lists at most 4096 of them (OpenMA bound; retail files ask
  for 64 at most).

### PostLoad

* BASE, BUMP, DETAIL (`0x3fd20`) and ENV unless `modulated` (`0x43640`):
  when the base texture has more than one alpha bit and the blending is
  normal (or unset), the material becomes alpha blended with Z write kept
  and opacity 1. A texture's alpha bits come from its D3DFORMAT (`0x3efa0`):
  1 for A1R5G5B5 and DXT1, 4 for A4R4G4B4 and DXT2/3, 8 for A8R8G8B8 and
  DXT4/5, **0 for the linear formats**.
* DETAIL_BLENDED (`0x444a0`): Z write on.

### Retail data

Every distinct retail material passes these reads (textures aside). Blend
modes: normal 3,322, additive 1,537, alpha 391, subtractive 2. 1,454 are
two-sided. The last line of 12 materials is dropped by the INI reader
([engine-ini](engine-ini.md)): 3 lose `correct_shading`, 7
`animRandomStart`, 2 `base_mipmap_bias`; none loses a required key.
