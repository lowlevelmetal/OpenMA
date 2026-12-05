# Scene nodes and bounding volumes (.node, .bv)

[Engine INI](engine-ini.md) files describing scene-node trees: 1,485
distinct `.node` and 242 distinct `.bv` files on the disc. Loader:
`SceneNodeFactory::LoadNodeFile` (MA `0x50ae0`) and the SceneNode classes'
load slots (`0x4c5a0`-`0x5c6e0`). Reader: `src/fmt/SceneFile.h` (the node
tree as a description; the runtime SceneNode is ported elsewhere). Parity:
[../parity/fmt.md](../parity/fmt.md). The scene map (`local/re/maps/scene.md`
section 3) has the runtime side.

## Loading a file

`LoadNodeFile(path)`:

1. `Path::Split` into folder, name and extension; push the folder as the
   current directory (names in the file are relative to it).
2. Open and parse the file. `IniFile::GetFileVersion` (`0x50a20`): 1.0
   without `[fileinfo]`, else `file_version` (`" %f"`), 0 when missing. **A
   version below 2.0 fails the load**; every retail file says 2.
3. When `<name>.bv` exists in the same folder, parse it too.
4. `CreateAndLoad` (`0x50a80`): create the node for the next section, then
   load it (below). Pop the folder.

### One node: `CreateByTypeName` (`0x506b0`) and `SceneNode::Load` (`0x4c5a0`)

`CreateByTypeName` moves to the **next section** (`IniFile` `0x1fe9a0`; after
`[fileinfo]` that is the first node) and reads `type` (`" %s"`, `_stricmp`;
**3DOBJECT when the key is missing**):

| type | Class | Node type |
| --- | --- | --- |
| `NODE` | SceneNode | 2 |
| `3DOBJECT` | Object3D | 3 |
| `ANIMNODE` | AnimNode | 5 |
| `FACING` | FacingNode (an Object3D drawn as a billboard) | 4 |
| `SWITCHBASIC` | SwitchNode | 7 |
| `SWITCH`, `SWITCHLOD` | SwitchLODNode | 8 |
| `LIGHT` + `light_type` `point`, `spot` or `fake` | PointLightNode, SpotLightNode, FakeLightNode | 6 |

Anything else fails. Retail type lines: NODE 14,201, 3DOBJECT 14,647, LIGHT
1,114 (all `fake` but one `point`), ANIMNODE 317, FACING 192 (also spelled
`facing`, `Facing`), SWITCH 4.

`Load` then runs, each step failing the node (and the whole file) on a
failure:

1. **LoadTransform** (`0x4e780`): the name is the section name (`" [%[^]]"`
   of the header; for version 1 files the `name` key); its CRC-32 without case
   is the node's name hash. Then `position`, `rot_axis` (`" %f, %f, %f"`,
   three values each), `rot_angle` (`" %f"`, radians; the rotation is applied
   only when `|rot_angle| > 0.0002f`) and `scale` (three values), all
   required.
2. **LoadExtra** per class (below).
3. **LoadChildren** (`0x4cef0`): `num_children` (`" %i"`, so `0x10` is 16)
   required. For each child, while `NextKey("child")` finds a line after the
   cursor (the `num_children` line), the child is the file it names
   (`` "%[^"]``, relative to this file's folder), loaded by `LoadNodeFile`
   with its own IniFile and `.bv`. Once no `child` line is left, every
   remaining child is the **next section of this file** (`CreateAndLoad`
   with the same IniFile and `.bv`). So a tree is written depth first, and
   commented-out `;child = ...` lines (the exporter's) are just comments.
4. **LoadBoundingVolume** (`0x4cff0`), when the file has a `.bv` (below).
5. PostLoad (the runtime's: bounds from the meshes for a 3DOBJECT without
   a volume, binding an ANIMNODE's bones by name).

Sections after the root's tree ends are never read: two retail
bounding-volume models (`Env_BridgeWideB_BV.NODE`, `Env_SmallBridge_BV.NODE`)
have a root with `num_children = 0` followed by 46 unread sections.

### LoadExtra

* NODE, SWITCHBASIC: nothing.
* 3DOBJECT, FACING (`Object3D::LoadMeshes` `0x554d0`): `num_meshes` (`" %i"`)
  required, then that many `mesh` lines found with `NextKey` after the
  cursor, each `` "%[^"]``; a missing line fails. Each mesh is loaded (a
  failure fails the node), then `"shadow/" + path` is tried with
  `File::Exists`; when it exists it is loaded as the stencil shadow-volume
  mesh (the last one found wins) and the node's shadow type becomes 3. A
  line without quotes repeats the previous path (the original's buffer).
* ANIMNODE (`0x53c30`): `skeleton` (quoted, required; the Granny skeleton),
  `num_animations` (`" %i"`, required), then for N = 1.. the section
  `[animationN]` (required), each with (`0x58d30`, `0x58b80`): `name`
  (quoted), `loop_count` (`" %i"`, -1 forever), `primary` (`" %s"`, exactly
  `true` or `false`), `synch_point` (`" %f"`, -1 or 0..1) all required,
  `blend_in_duration` and `blend_out_duration` (default 0.2), `reversed`
  (bool), and `animation` (quoted, required; the .gr2). Then the loader goes
  back with `FindSection("[node]")`: **the ANIMNODE's own section must be
  `[node]`**. Its children are `child` lines (the next section would be
  `[animation1]`).
* SWITCH, SWITCHLOD (`0x57d80`): `first_switch` (default 40), `last_switch`
  (300), `hysteresis` (0.1), all optional `" %f"`. Retail: 100/200 or
  100/250.
* LIGHT (`LightNode::LoadExtra` `0x5bd40`): `light_on` (bool) and
  `light_color` (`" %i, %i, %i"`, the low bytes) required; `light_glow`
  (bool) and, when true, the glow (`LightGlow::Load` `0x5c4f0`):
  `light_glow_facing`, `light_glow_dynamic` (bools), `light_glow_maxscale`
  (default 3), `light_glow_radius` and `light_glow_map` (quoted) required,
  `light_glow_color` (optional; else 128, 128, 128). Then the lightmap stamp
  (`LoadLightmapParams` `0x5b680`):
  * without `light_lightmap`: on when the light is on or has a glow;
    heights 2..30, radii 8..48; colours from the glow's: minimum = each
    channel halved (truncated), maximum = three quarters of that (`_ftol`
    of `byte * 0.5f`, then of `byte * 0.75f`); the alpha bytes take the
    glow colour's alpha, and for a light without a glow (colour 0, 0, 0) the
    top byte of the IniFile pointer argument, which shares the stack slot;
  * `light_lightmap = false`: off, nothing else written;
  * `light_lightmap = true`: on; `light_lightmap_min_radius`, `_max_radius`,
    `_min_height`, `_max_height` (default 5 each), `_min_color` and
    `_max_color` (default 128, 128, 128 with alpha 255).
  
  Point and spot lights then need `light_radius`; spot lights
  `light_innerangle` and `light_outerangle` in degrees, passed on as
  `degrees * 0.017453292f`. `light_glow_occluded`, present in the data, is not
  read. There is no directional light type in files.

## .bv

`[fileinfo] file_version = 1`, then one section per node, named after it
(`"[" + name + "]"`, found without case). `LoadBoundingVolume` reads, when
the section exists:

* `collidable` (bool; sets node bits 2 and 3). Every retail value is `no`.
* `volumecoverschildren` (bool; bit 12).
* the volumes (`SceneNode::ParseBoundingVolume` `0x4db60`): `FindKey("bv")`,
  then `NextKey("bv")` for more. Each value is split with `strtok(", \t")`:
  the first word (`_stricmp`) is the kind, the rest is scanned from the
  character after the delimiter that ended it:
  * `sphere`: `" %f, %f, %f, %f"` = centre and radius (`0x4d110`);
  * `obb`: 15 floats = centre, half extents, then the three axis rows
    (`0x4d9c0`).
  
  Two or more lines make a compound volume. **One line that does not parse
  leaves the node without a volume** (the node still loads).

Retail: 520 sections in the distinct files, 238 spheres, 1,352 boxes, 186
compound volumes, 217 sections covering their children. Over every
distinct `.node`, 493 have a `.bv` beside them and 1,709 nodes find a
section there.

## Retail trees

Every distinct `.node` loads as a whole tree with its child files taken from
its own archive or Common.mgf: 54,606 nodes, 343 of them read from child
files, 10,510 with a shadow mesh.
