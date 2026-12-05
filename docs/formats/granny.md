# Granny 2 files (`.gr2`)

MechAssault keeps its skeletons and skeletal animations in RAD Game Tools'
Granny 2 format and reads them with the Granny 2 runtime linked into the
executable (`0x71990-0x7ab6f`; asserts name `w:/public/granny/rt/*.cpp`).
OpenMA reads them with its own code (`src/model/`). These notes describe
file format revision 6 as the retail files use it and as this runtime reads
it.

Sources, in the project's evidence order:

- **the runtime** (read in REA; cited by address): the header and section
  reader, the relocation step, the type-size rules, the curve evaluators and
  every sampling, blending and basis-conversion rule below. Where the x87
  operation order matters it was read from the assembly (the list is in
  [the parity record](../parity/model.md));
- **the retail data**: the 325 distinct `.gr2` files among the 21,129
  `.gr2` entries of the 53 `.mgf` archives (`tests/model/test_gr2_retail.cpp`
  checks every statement marked *retail*);
- nothing from RAD's SDK or documentation: names of types and members come
  from the files themselves (they are self-describing), names of runtime
  functions are ours.

All integers are little endian. The runtime also reads big-endian files
(byte-swapped magic, `0x72660`), which no retail file is and OpenMA refuses.

## Layout

```
0x000  magic block (0x20 bytes)
0x020  header (0x38 bytes)
0x058  section headers (44 bytes each)
...    relocation tables (12 bytes per entry), then section data
```

### Magic block

| Offset | Size | Field |
|---|---|---|
| 0x00 | 16 | magic `B8 67 B0 CA F8 6D B1 0F 84 72 8C 7E 5E 19 00 1E` (`0x2ee30c`; byte-swapped form at `0x2ee32c`) |
| 0x10 | 4 | header size: where the relocation tables start (0x160 in every retail file: 0x58 + 6 x 44) |
| 0x14 | 4 | header format: must be 0 (`0x76ac0`: "File has an unrecognized header format") |
| 0x18 | 8 | reserved, 0 |

### Header

| Offset | Size | Field |
|---|---|---|
| 0x20 | 4 | file format revision: 6 (`0x76bf0` only warns about another value; OpenMA refuses it) |
| 0x24 | 4 | total size (*retail*: the file size) |
| 0x28 | 4 | CRC: the standard zlib CRC-32 (final xor applied) of bytes `[0x58, total size)` (*retail*: matches in all 325; the runtime never checks it) |
| 0x2C | 4 | section array offset, relative to 0x20 (0x38) |
| 0x30 | 4 | section count (*retail*: 6) |
| 0x34 | 8 | root type: {section, offset} |
| 0x3C | 8 | root object: {section, offset} |
| 0x44 | 4 | type tag: `0x8000000F` (*retail*: all). `GrannyGetFileInfo` (`0x725f0`) compares it with the runtime's own and converts the data through the type tree when they differ (`0x76670`) |
| 0x48 | 16 | four extra tags, 0 |

### Section header (44 bytes)

`compression, dataOffset, dataSize, expandedSize, alignment, first16Bit,
first8Bit, relocationsOffset, relocationCount, mixedMarshallingOffset,
mixedMarshallingCount`.

- compression: 0 none, 1 Oodle0, 2 Oodle1. The runtime links an Oodle0
  decoder only. *Retail*: 0 in all 1,950 sections; OpenMA refuses others.
- A section with expanded size 0 gets no memory (`0x76760`); pointers into
  it are null. *Retail*: only section 0 holds data; alignment 4 (sections
  0-3) or 32 (4, 5); the expanded size equals the data size, and the
  sections take at most 94% of their file. OpenMA refuses sections whose
  expanded sizes add up to more than the file, so a malformed file cannot
  make it allocate more than its own size.
- Mixed marshalling (`0x72780`) swaps 16- and 8-bit data of byte-swapped
  files only. *Retail*: no entries.

### Relocations

Each section's table holds `{u32 offset in this section, u32 target
section, u32 target offset}`. The runtime (`0x76940` -> `0x72730`) writes
at `offset` the address of the target section plus the target offset, or
null when the target section has no memory. Every pointer in the data is 0
on disc and gets its value only this way: a pointer field with no
relocation stays null. OpenMA keeps the 32-bit layout as bytes and resolves
a pointer by looking its offset up in the (sorted) table.

## The type tree

The root type, and every type a member refers to, is an array of 32-byte
member records ended by a record of type 0:

| Offset | Size | Field |
|---|---|---|
| 0x00 | 4 | member type (below) |
| 0x04 | 4 | name: pointer to a NUL-terminated string |
| 0x08 | 4 | referenced type: pointer to another record array |
| 0x0C | 4 | array width (0: a single element) |
| 0x10 | 12 | extra (0 in retail files) |
| 0x1C | 4 | unused |

Member types and the bytes one element takes in the 32-bit layout (the
runtime's table at `0x348700`):

| # | Type | Size | Layout |
|---|---|---|---|
| 0 | End | - | ends the record array |
| 1 | Inline | type's size | the referenced type's members, in place; the array width is not applied (`0x72a70`) |
| 2 | Reference | 4 | pointer to one object of the referenced type |
| 3 | ReferenceToArray | 8 | i32 count, pointer to `count` consecutive objects |
| 4 | ArrayOfReferences | 8 | i32 count, pointer to `count` pointers |
| 5 | VariantReference | 8 | pointer to a type, pointer to an object of it |
| 6 | SwitchableType | 8 | (not in retail files) |
| 7 | ReferenceToVariantArray | 12 | pointer to a type, i32 count, pointer to the objects |
| 8 | String | 4 | pointer to a NUL-terminated string |
| 9 | Transform | 0x44 | granny_transform (below) |
| 10 | Real32 | 4 | float |
| 11-14 | Int8, UInt8, BinormalInt8, NormalUInt8 | 1 | |
| 15-18 | Int16, UInt16, BinormalInt16, NormalUInt16 | 2 | |
| 19, 20 | Int32, UInt32 | 4 | |

A type's size is the sum of its members' sizes; a member other than Inline
takes its size times `max(width, 1)` (`0x72870`, `0x72940`, `0x72a70`).
OpenMA gives no size to a type that contains itself inline or nests inline
types more than 256 deep (*retail*: two deep), where the runtime would
recurse without end. Because OpenMA copies what it decodes and the runtime
uses the data in place, OpenMA also refuses a file whose references, shared
many times over, decode to more than 4 times its size (*retail*: at most
once its size).
*Retail* files use types 1, 2, 3, 4, 5, 7, 8, 9, 10, 12, 15 and 19.

`matool gr2 tree <file>` prints the tree of a file and everything reachable
from its root.

## The root object (granny_file_info)

*Retail*: the same member list in every file:

```
Reference          _GrannyFileStringTable  {StringOffsets[] Int32, Characters[] UInt8}
Reference          ArtToolInfo             {FromArtToolName, ArtToolMajorRevision, ArtToolMinorRevision,
                                            UnitsPerMeter, Origin[3], RightVector[3], UpVector[3], BackVector[3]}
Reference          ExporterInfo            {ExporterName, ExporterMajorRevision, ExporterMinorRevision,
                                            ExporterCustomization, ExporterBuildNumber}
String             FromFileName
ArrayOfReferences  Textures, Materials, Skeletons, VertexDatas, TriTopologies, Meshes, Models,
                   TrackGroups, Animations
```

The objects MechAssault uses (member order as in the files; sizes in the
32-bit layout):

```
Skeleton (12)        String Name; ReferenceToArray Bones
Bone (0x9c)          String Name; Int32 ParentIndex; Transform Transform;
                     Real32 InverseWorldTransform[16]; Reference LightInfo; Reference CameraInfo;
                     VariantReference ExtendedData
Model                String Name; Reference Skeleton; Transform InitialPlacement; ReferenceToArray MeshBindings
TrackGroup           String Name; ReferenceToArray ScalarTracks, TransformTracks, TextTracks;
                     Transform InitialPlacement; Int32 AccumulationFlags; Real32 LoopTranslation[3];
                     Reference PeriodicLoop; VariantReference ExtendedData
TransformTrack (64)  String Name; Inline PositionCurve, OrientationCurve, ScaleShearCurve
Curve (20)           Int32 Degree; ReferenceToArray Knots (Real32); ReferenceToArray Controls (Real32)
Animation            String Name; Real32 Duration; Real32 TimeStep; ArrayOfReferences TrackGroups
```

This Granny version's animation has no `Oversampling` member (later
versions added one); OpenMA reads it when present and takes 1 otherwise.
OpenMA finds members by name, as the runtime's conversion does, so the
decoding does not depend on these offsets; the offsets matter to the
runtime's code, which reads the objects in place.

*Retail* content:

- art tool: "3D Studio MAX" 4.0, 1 unit per metre, origin 0, right (1, 0, 0),
  up (0, 0, 1), back (0, -1, 0) in all 325 files;
- exporter: "Granny Standard Exporter, SDK version 2.1.0.3" (241 files) or
  "... 2.1.0.5" (84), revision 2.1;
- 309 files hold one animation with one track group (302 files), two (4) or
  three (3) (the one the game uses is named after the skeleton's model,
  e.g. `joint_WORLD`; others such as `Ellipse01` have no tracks) and no
  skeleton; 16 hold one skeleton
  and one model (`*_skeleton.gr2`, named by the `.node` files' `skeleton`
  keys) and no animation;
- no textures, materials, vertex data, topologies or meshes (Granny is
  animation only in MechAssault), no scalar or text tracks, no periodic
  loops, accumulation flags 0;
- every animation's time step is 1/30 s.

### granny_transform (0x44 bytes)

`u32 flags; float position[3]; float orientation[4] (x, y, z, w); float
scaleShear[9] (3x3, row-major)`. Flags: 1 position, 2 orientation, 4
scale/shear, set when that part is not the identity. Matrices act on column
vectors (Granny's convention); the game transposes when it builds its own
row-vector matrices (`0x52340`).

## Curves

A curve is a B-spline of degree `Degree` with **one control per knot**:
`Controls` holds `knots x dimension` floats, the dimension being 3 for a
position, 4 for an orientation quaternion, 9 for a scale/shear matrix and 1
for a scalar track. No knots: the curve is absent (the sampler uses the
identity and clears the transform flag). One knot: a constant, the first
control whatever the degree. Controls without knots ("uncompressed",
`0x727f0`) are ignored at playback with a warning (`0x74f50`); no retail
file has any.

*Retail* curve formats (transform tracks of the 309 animations):

| Curve | none | constant | degree 2 |
|---|---|---|---|
| position | 2,302 | 4,400 | 267 |
| orientation | 2,575 | 759 | 3,635 |
| scale/shear | 6,873 | 96 | 0 |

Every animated curve has degree 2, at least 3 knots, knots increasing from 0
to the animation's duration, and exactly `knots x dimension` controls. The
knots are those of a fitted spline, not one per frame: many curves have
evenly spaced knots (33 knots 1/32 s apart for a 1 s animation, say), 1,141
of the 3,902 do not. Orientation controls are not all of unit length (up to
7 % off). Degrees 0, 1 and 3 and animated scale/shear never occur.

### Evaluation (`0x75100` and what it calls)

To sample a curve of `n >= 2` knots at time t:

1. **Knot of t** (`0x74490`): a binary search for i, the smallest index
   >= 1 with `t <= knots[i]` (t is in `(knots[i-1], knots[i]]`).
2. **Window** (`0x74500`): the evaluator needs knots `i - d .. i + d - 1`
   and controls `i - d .. i` for degree d. When those indices are inside
   the curve, it reads the curve's arrays in place. Otherwise it builds the
   window in two buffers (`0x368860`, `0x368878`):
   - before the first knot: the first knot and control repeated
     (clamping), or, when a loop iteration comes before this one, the
     previous loop's knots shifted back by the curve's length (its last
     knot) and its controls;
   - after the last knot: the last knot and control repeated, or, when a
     loop iteration follows, the next loop's knots shifted on by the length
     and its controls, the next loop's first knot and control standing in
     for this curve's last (so while a loop follows, the curve's last
     control is not used).
   For orientations built across a loop seam, the degree + 1 controls used
   are made to share a hemisphere (`0x780c0`).
3. **Evaluate** (`0x743e0` dispatches on degree and dimension through the
   table at `0x348878`): degree 0 copies the control; degree 1
   interpolates linearly; degree 2, with `k0..k3 = knots[i-2..i+1]`:

   ```
   l = t - k1;   a = l / (k2 - k1);   b = (t - k0) / (k2 - k0)
   c = a + b - a b;   d = (l / (k3 - k1)) a
   value = (1 - c) p[i-2] + (c - d) p[i-1] + d p[i]
   ```

   which is the textbook quadratic B-spline on that knot vector. Degree 3
   uses the cubic weights of `0x738b0`. Quaternion results get one Newton
   renormalisation step, `q (3 - |q|^2) / 2`.

Consequences: a curve passes through its first control at its first knot
and its last at its last (without loops), but not through its controls in
between: at an interior knot it is the mix `(1 - D) p[i-1] + D p[i]`, with
`D = (k_i - k_{i-1}) / (k_{i+1} - k_{i-1})`. A looping curve is continuous
across the seam. The tests compare every retail curve with an independent
de Boor evaluation of this knot vector (`tests/model/SplineReference.h`).

The runtime's dimension-1 evaluators of degree 1 and 2 step through the
controls with the stride of dimension 3 (`0x73a50`, `0x73c40`); nothing the
game calls samples scalar tracks, and OpenMA does not port the
dimension-1 evaluators above degree 0.

## Playback (the runtime's controlled animation)

How the runtime turns curves into a pose, as the game drives it (details
and citations in [the parity record](../parity/model.md)):

- **Basis conversion.** The game asks for 1 unit per metre, origin 0, right
  (-1, 0, 0), up (0, 1, 0), back (0, 0, 1) (`0x510f0`), computes the
  conversion once, from the first file it loads, and applies it to every
  file after reading it (`0x51390`). From 3D Studio MAX's basis that is
  `(x, y, z) -> (-x, z, -y)`, a reflection. Converted are the bones' local
  transforms and inverse world matrices of the root's skeletons, and every
  animation's track groups: position controls as points, orientation
  controls by conjugating their rotation matrix (then the hemisphere fix
  over the curve), scale/shear controls by conjugation, the loop
  translation (with the affine part added) and the periodic loop. Not
  converted: initial placements, skeletons only a model refers to, track
  groups no animation refers to.
- **Controls.** `GrannyPlayControlledAnimation(start clock, animation,
  instance)` binds the animation's track group named after the instance's
  model (names compare without regard to ASCII case) and maps each
  transform track to the skeleton bone of the same name. A control has a
  global clock, a local clock (starting at 0), speed 1, weight 1, one loop.
  Setting the clock advances the local clock by elapsed time x speed and,
  while loops remain (loop count 0: forever), wraps it into the animation,
  counting loops. The sampler uses the local clock clamped to
  `[0, duration]`, and continues into the previous/next loop where one
  exists.
- **Weights.** A control's weight is its user weight times an ease
  multiplier: easing in ramps it along the cubic Bezier `{from, from, 1,
  1}` over a span of the global clock, easing out along `{current,
  current, 0, 0}`. A weight of 0.001 or less adds nothing.
- **Local pose.** Each sample begins a traversal; every active control's
  bound tracks add `weight x transform` per bone (quaternions in the other
  hemisphere added negated); at the end, bones nothing touched take the
  skeleton's rest transform, bones below a total weight of 0.2 get the rest
  transform blended in up to 0.2, and blended bones are divided by their
  total weight (orientations renormalised). A bone one control drives at
  full weight keeps the curve's value as it is (not renormalised again).
- **What the game uses.** Position and orientation of each bone's local
  transform (`0x52340`: translation and the transposed rotation matrix of
  the quaternion; scale/shear ignored), applied to the scene node bound to
  that bone by name.
