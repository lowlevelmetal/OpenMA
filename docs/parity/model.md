# Parity record: model (the Granny 2 runtime)

## Scope

The RAD Granny 2 runtime linked into the executable (`0x71990-0x7ab6f`,
asserts `w:/public/granny/rt/*.cpp`) as far as MechAssault uses it: reading
`.gr2` files, converting them to the game's basis, controlled animation
(controls, bindings, curve sampling) and local poses. SceneMgr is its only
client, through 32 API thunks at `0x71990-0x71ca0` (render.md 8.3, scene.md
7). Granny is a library the executable links, so its file format is read by
OpenMA's own code (class F); but its sampling decides where every bone and
therefore every bone-mounted node (weapon hardpoints) is, so the sampling,
blending and basis conversion are ported from the runtime function by
function and operation by operation (class P), as `_critic2` item 2 asks.

| File | Lines | Class | Covers |
|---|---|---|---|
| `src/model/Gr2File.h/.cpp` | 262 / 643 | F | file header, sections, relocations, type tree, type sizes, generic walker (`0x76e30` and callees, `0x72660`, `0x72730`, `0x72870`, `0x72a70`) |
| `src/model/FileInfo.h/.cpp` | 198 / 458 | M | typed views by member name (F); name matching and lookups (P: `0x79170`, `0x72300`, `0x72810`) |
| `src/model/Transform.h/.cpp` | 84 / 235 | P | granny_transform, quaternion/matrix helpers (`0x77af0-0x78340`, `0x734a0`, `0x766c0`) |
| `src/model/BasisConversion.h/.cpp` | 62 / 131 | P | `0x73500`, `0x73800`, `0x73740`, `0x737b0`, `0x720d0` and their helpers; `0x510f0`'s request |
| `src/model/Curve.h/.cpp` | 51 / 303 | P | `0x75100`, `0x74490`, `0x74500`, `0x743e0` and the evaluators `0x739c0-0x74240` |
| `src/model/LocalPose.h/.cpp` | 72 / 161 | P | `0x77760`, `0x77520`, `0x77590`, `0x775d0`, `0x775e0`, `0x77790`, `0x773c0`, `0x77440`; SceneMgr's `0x52340` |
| `src/model/Control.h/.cpp` | 133 / 161 | P | granny_control (`0x74820-0x74ea0`) |
| `src/model/ModelInstance.h/.cpp` | 96 / 139 | P | model instances, bindings, the controlled-animation callbacks (`0x73160-0x73470`, `0x74f00`, `0x74f50`, `0x751b0`, `0x75590-0x75740`) |
| `src/model/X87.h` | 49 | O | how x87 arithmetic is reproduced (double with PC=53, rounding at stores, chop FISTP) and 32-bit integer ADD/SUB (wrapping) |
| `tools/matool/cmd_gr2.cpp` | 336 | O | `matool gr2` (info, tree, sample) |
| `tests/model/*` | | O | unit tests, retail tests, the test-only archive reader |

Numerics: the original runs the x87 with 53-bit precision (numerics.md 1),
so IEEE double arithmetic reproduces every `+ - * / sqrt`; the ports compute
in double and round to float exactly where the runtime stores a float
(`model/X87.h`). "asm" in the tables means the operation order and the
stores were read from the assembly; "pseudo" that the pseudocode's order is
unambiguous (single expressions, no x87 stack reuse) and was taken from it.

## The API thunks (what SceneMgr's port calls)

Names after Granny's API, as the maps give them (render.md 8.3); `->` is
the runtime function the thunk jumps to.

| Thunk | Granny API | OpenMA | Used by (game) |
|---|---|---|---|
| `0x71990` -> `0x73330` | GrannyInstantiateModel | `ModelInstance::ModelInstance(const Model&)` | AnimNode load `0x53c30` |
| `0x719a0` -> `0x73470` | GrannyFreeModelInstance | `ModelInstance::~ModelInstance` | `0x53290` |
| `0x719b0` -> `0x73370` | GrannyGetSourceSkeleton | `ModelInstance::sourceSkeleton` | `0x52590`, `0x526b0`, `0x53d30` |
| `0x719c0` -> `0x73390` | GrannySetModelClock | `ModelInstance::setClock` | `0x526b0` |
| `0x719e0` -> `0x73410` | GrannySampleModelAnimations | `ModelInstance::sampleAnimations` | `0x526b0` |
| `0x71a00` -> `0x73500` | GrannyComputeBasisConversion | `computeBasisConversion` (`computeMechAssaultBasisConversion` for `0x510f0`'s arguments) | `0x510f0` |
| `0x71a40` -> `0x73800` | GrannyTransformFile | `transformFile` | `0x51390` |
| `0x71a60` -> `0x748c0` | GrannyFreeControl | `Control::~Control` (destroy the `unique_ptr`) | `0x58890`, `0x58990`, `0x58ab0` |
| `0x71a70` -> `0x74920` | GrannyCompleteControlAt | `Control::completeAt` | `0x58990`, `0x58ab0` |
| `0x71a90` -> `0x74a60` | control-complete test (maps: "FreeControlIfComplete"; it only tests) | `Control::isComplete` | `0x58890`, `0x58ab0` |
| `0x71aa0` -> `0x74c50` | GrannySetControlWeight | `Control::setWeight` | `0x58820`, `0x58990` |
| `0x71ac0` -> `0x74c60` | GrannySetControlLoopCount | `Control::setLoopCount` | `0x58990` |
| `0x71ae0` -> `0x74cc0` | GrannySetControlSpeed | `Control::setSpeed` | `0x58850`, `0x58990` |
| `0x71b00` -> `0x74cd0` | control duration left | `Control::durationLeft` | `0x58990` |
| `0x71b10` -> `0x74d80` | control local duration | `Control::localDuration` | `0x588d0`, `0x58930`, `0x58940` |
| `0x71b20` -> `0x74e10` | control raw local clock | `Control::rawLocalClock` | `0x588d0`, `0x58940` |
| `0x71b30` -> `0x74e20` | GrannyEaseControlIn | `Control::easeIn` | `0x58990` |
| `0x71b50` -> `0x74ea0` | GrannyEaseControlOut | `Control::easeOut` | `0x58ab0` |
| `0x71b70` -> `0x75740` | GrannyPlayControlledAnimation | `playControlledAnimation` | AnimControl::Play `0x58990` |
| `0x71b90` -> `0x76e90` | GrannyReadEntireFile | `Gr2File::parse` (the caller reads the bytes through the vfs) | `0x51390` |
| `0x71ba0` -> `0x76da0` | GrannyFreeFile | `Gr2File` / `FileInfo` destructors | `0x586e0`, `0x58790` |
| `0x71bb0` -> `0x725f0` | GrannyGetFileInfo | `readFileInfo` (`loadFileInfo` does both) | `0x51390` |
| `0x71bc0` -> `0x76f90` | file reader initialisation | replaced: the port passes bytes, no reader objects | `0x51220` |
| `0x71bf0` -> `0x76ff0` | file reader clean-up | replaced (as above) | `0x511c0` |
| `0x71c00` -> `0x77010` | set the file-open callback | replaced (as above) | `0x51330` |
| `0x71c10` -> `0x77760` | GrannyNewLocalPose | `LocalPose::LocalPose(int)` | `0x51190`, `0x51330` |
| `0x71c20` -> `0x774b0` | GrannyFreeLocalPose | `LocalPose::~LocalPose` | `0x50fc0`, `0x51190` |
| `0x71c30` -> `0x73360` | GrannyGetLocalPoseBoneCount | `LocalPose::boneCount` | `0x51190` |
| `0x71c40` -> `0x77590` | GrannyGetLocalPoseTransform | `LocalPose::transform` | `0x52340` |
| `0x71c60` -> `0x77de0` | quaternion to 3x3 matrix | `quaternionToMatrix3x3` (through `getBoneTransformMatrix`) | `0x52340` |
| `0x71c80` -> `0x789b0` | GrannySetAllocator | replaced: C++ allocation | `0x51330` |
| `0x71ca0` -> `0x72300` | GrannyFindBoneByName | `findBoneByName` | `0x522a0` |

Notes for the SceneMgr port:

- `AnimationMgr::LoadGrannyFile` (`0x51390`) computes the conversion from
  the first file it loads (`AnimationMgr+0x10` flag) and transforms every
  file; `computeMechAssaultBasisConversion` + `transformFile` do the same.
- `AnimControl::Play` (`0x58990`) passes its "was playing" byte as
  `EaseControlIn`'s `fromCurrent`, which is always 0 by then (the old
  control was freed and the byte cleared just before).
- `AnimNode::ComputeWorldMatrix` (`0x526b0`) samples into the shared pose of
  `AnimationMgr::GetLocalPose` (`0x51190`, which replaces the pose with a
  zeroed bigger one when a skeleton has more bones than it), with
  `(0, skeleton bone count)`. `GetBoneTransformMatrix` (`0x52340`) uses the
  pose's position and the transposed `quaternionToMatrix3x3` of its
  orientation, ignoring scale/shear and the flags; `getBoneTransformMatrix`
  is that function, for the port to call.
- The FileInfo a model or an animation comes from must outlive the
  instances and controls that use it (the game's resource cache).

## Functions

Names in the second column are those of `local/re/names/_merged.tsv`
(placeholders for most Granny internals); the proposed name says what the
function is, for the next names pass.

Re-read from the assembly in review, constants included: `0x52340`,
`0x73410`, `0x73500`, `0x73d80`, `0x743e0` and its table, `0x74490`,
`0x74500`, `0x74940`, `0x749f0`, `0x74ad0`, `0x74b50`, `0x74c70`,
`0x74cd0`, `0x74e20`, `0x74f50`, `0x75100`, `0x751b0`, `0x775d0`,
`0x775e0`, `0x77790`, `0x77de0`, `0x77eb0`, `0x77f60`, `0x780c0`, `0x78200`.
All agree with the port except `0x775e0` on a NaN dot product (fixed
below).

### File reading (F)

| OpenMA | MA | Proposed name | Verdict | Notes |
|---|---|---|---|---|
| `Gr2File::parse` | `0x76e90 Granny::granny_file::fn_76e90`, `0x76e30`, `0x76bf0`, `0x76ac0 Granny::ReadFileHeader`, `0x72660 Granny::CheckFileMagic`, `0x76760`, `0x76940`, `0x72730` | ReadEntireFile, ReadFileHeader, ReadFileSection, FixupFileSection, ApplyRelocations | deviation | Same layout, magic, header-format check, empty sections without memory, relocation rule (null into an empty section; a later relocation of the same place wins). OpenMA refuses what the runtime would handle and no retail file has: another revision (runtime warns and reads), compressed sections (runtime: Oodle0), byte-swapped files, sections whose expanded sizes add up to more than the file (retail: at most 94%; the bound keeps a small file from allocating gigabytes). Every offset is bounds checked; the runtime trusts them. The CRC is computed and exposed; the runtime ignores it. |
| `Gr2File::typeSize`, `memberSize`, `memberSizes` | `0x72870`, `0x72a70`, `0x72940` | GetTotalObjectSize, GetMemberTypeSize, GetMemberArrayWidth | deviation | Inline: the type's size, width ignored; others unit size x max(width, 1); unit sizes from the table at `0x348700`. A type containing itself has no size (the runtime would recurse forever), nor has one nested inline more than 256 deep (the runtime recurses without a limit; retail files nest two deep; a deeper chain in a malformed file would exhaust the stack). |
| `Gr2File::members`, `pointer`, `string` | (the record layout the functions above read) | | verified | 32-byte records ended by type 0; a pointer is null unless a relocation sets it. |
| `fields`, `findField`, `referencedObjects`, `walk` | | | openma | Generic access to the type tree (the runtime reads objects in place through compiled-in structs). |
| `readFileInfo`, `loadFileInfo` | `0x725f0 Granny::granny_file_info::fn_725f0` | GetFileInfo | deviation | The root object. Members found by name, which is what the runtime's conversion (`0x76670`) does for a foreign type tag; with the retail tag the runtime uses the root in place. Refuses curves whose controls do not match their knots or whose degree is outside 0..3 (the runtime would read out of bounds or log and leave garbage), and files whose shared references decode to more than 4 times their size (the runtime follows pointers in place and copies nothing; OpenMA decodes copies, so a malformed file referencing one array thousands of times could exhaust memory; retail files use at most a quarter of that budget). |
| `namesEqualNoCase` | `0x79170 Granny::granny_memory::fn_79170`, `0x79160` | StringsAreEqualLowercase, ConvertToLowercase | verified | 'A'..'Z' fold only; the runtime also takes two null names as equal. |
| `findBoneByName` | `0x72300 Granny::granny_misc::fn_72300` | FindBoneByName | verified | Index left at the bone count when not found; untouched for a null skeleton. |
| `findTrackGroupForModel` | `0x72810 Granny::granny_file_info::fn_72810` | FindTrackGroupForModel | verified | First match; a null track group never matches (the runtime would dereference it). |

### Basis conversion (P)

| OpenMA | MA | Proposed name | Verdict | Notes |
|---|---|---|---|---|
| `computeBasisConversion` | `0x73500 Granny::granny_basis_conversion::fn_73500` | ComputeBasisConversion | verified | linear = D F (D's columns the desired right/up/back, F's rows the file's), scaled by st(desired / file units per metre), inverted; affine = desired origin - file origin. No art tool info: output untouched, false (runtime logs). pseudo + the asm of its callees. |
| `computeMechAssaultBasisConversion` | `0x510f0 AnimationMgr::ComputeBasis` | | verified | 1.0, origin 0, right (-1,0,0), up (0,1,0), back (0,0,1). Game code (SceneMgr) kept here as one call. |
| `transformFile` | `0x73800`, `0x73740`, `0x737b0`, `0x730b0` | TransformFile, TransformSkeleton, TransformAnimation, TransformBoneTransform | verified | Skeletons of the root array (local transform and inverse world matrix), then every animation's track groups, once per reference. Meshes (`0x73640`) not decoded, none in retail data. |
| `transformTrackGroup` | `0x720d0 Granny::granny_misc::fn_720d0`, `0x71ff0`, `0x72020`, `0x72060` | TransformTrackGroup, TransformPositionControls, TransformOrientationControls, TransformScaleShearControls | verified | Per track: positions as points, orientations conjugated then the continuity fix over the knot count, scale/shear conjugated; loop translation with the affine part added. |
| `transformPeriodicLoop` (in BasisConversion.cpp) | `0x720d0` (tail) | | open | Basis vectors converted by the linear part, renormalised (zeroed under 1e-5), radius scaled by BasisX's length: pseudo only, the x87 order not checked against the asm; no retail periodic loop. |
| `transformVectorAffine` | `0x78190` | TransformVectorInPlace | verified | asm: each row summed z first, the translation added after all three are stored. |
| `transformQuaternion` | `0x78200` | TransformQuaternionInPlace | verified | asm: the length stored as a float and used both to normalise and to scale back. |
| `transformScaleShear` | `0x782d0` | TransformMatrixInPlace | verified | linear x m x inverse. |
| `transformLocal` | `0x78300` | TransformLocal | verified | |
| `transformInverseWorld` | `0x78340` | TransformInverseWorld4x4 | verified | Upper 3x3 transposed in and out, translation as a point, the identity orientation's result discarded. |

### Math (P)

| OpenMA | MA | Proposed name | Verdict | Notes |
|---|---|---|---|---|
| `quaternionToMatrix3x3` | `0x77de0` | QuaternionToMatrix | verified | asm: squares and y x, z w on the stack; z x, z y, w x, y w stored as floats first. |
| `matrix3x3ToQuaternion` | `0x77f60`, `0x77eb0` | MatrixToQuaternion, MatrixToQuaternionFromDiagonal | verified | asm: trace m22 + m00 + m11; diagonal case picks the largest by strict compares. |
| `multiply3x3` | `0x77c00` | MatrixMultiply3x3 | verified | asm: the per-element order of the three products kept. |
| `invert3x3` | `0x77af0` | MatrixInvert3x3 | verified | asm: determinant exactly 0 leaves the output alone. |
| `scaleMatrix3x3` | `0x734a0` | MatrixScale3x3 | verified | |
| `normalizeQuaternion` | `0x766c0` | NormalizeQuaternion | verified | asm. |
| `ensureQuaternionContinuity` | `0x780c0` | EnsureQuaternionContinuity | verified | asm: dot summed w first; the first is compared with zero. |

### Curves (P)

| OpenMA | MA | Proposed name | Verdict | Notes |
|---|---|---|---|---|
| `sampleCurve` | `0x75100 Granny::granny_bspline::fn_75100`, `0x788b0` | SampleCurve | verified | asm: fewer than two knots copies the first control; the window's quaternions get the continuity fix when buffered. The knot cache store is dropped (nothing reads it). |
| `findKnot` | `0x74490` | FindKnot | deviation | Same search. For t past the last knot the runtime can read one float past the array; OpenMA takes it as below t. The game never samples past the last knot (clamped clock, last knot = duration in every retail curve). |
| `buildWindow` | `0x74500` | ConstructBSplineBuffers | deviation | Same window, clamping and loop continuation (pseudo; float knot shifts). Indices clamped to the arrays: the runtime reads outside them only for curves shorter than degree + 1 knots (none in retail data). |
| `curveSupported`, `evaluate` (dispatch) | `0x743e0`, table `0x348878` | EvaluateCurve | verified | Degree 0..3, dimensions 1, 3, 4, 9; others log and do nothing. |
| `evaluate` degree 0 | `0x739c0`, `0x739d0`, `0x739f0`, `0x73a10` | | verified | Copy. |
| `evaluate` degree 2, dimension 3 | `0x73cd0` | | verified | asm: l and a and c stored as floats; weights 1 - c, c - d, d; summed from the oldest control. Used by 267 retail curves. |
| `evaluate` degree 2, dimension 4 | `0x73d80` | | verified | asm: as 0x73cd0, then one Newton step with the unrounded w. Used by 3,635 retail curves. |
| `evaluate` degree 2, dimension 9 | `0x73ea0` (its last component split off by Ghidra as `0x73fc0`) | | verified | asm: the same weights and order as 0x73cd0 (the pseudocode shows the sums reordered). No retail data. |
| `evaluate` degree 1, dimensions 3, 4 | `0x73a90`, `0x73ae0` | | verified | asm: a and 1 - a on the stack; dimension 4 renormalised like `0x73d80`. No retail data. |
| `evaluate` degree 1, dimension 9 | `0x73b90` | | open | Taken to follow 0x73a90; not read from the assembly. No retail data. |
| `evaluate` degree 3, dimensions 3, 4 | `0x74050`, `0x74110`, weights `0x738b0` | | verified | asm: most ratios and the weights stored as floats (the pseudocode hides which); summed from the oldest control (the pseudocode shows the reverse). No retail data. |
| `evaluate` degree 3, dimension 9 | `0x74240` | | open | Taken to follow 0x74050; not read from the assembly. No retail data. |

### Local pose (P)

| OpenMA | MA | Proposed name | Verdict | Notes |
|---|---|---|---|---|
| `LocalPose::LocalPose` | `0x77760`, `0x77520`, `0x774f0`, `0x78850` | NewLocalPose, BuildLocalPose | verified | Zeroed entries, fill threshold 0x3e4ccccd. |
| `LocalPose::transform` | `0x77590` | GetLocalPoseTransform | verified | Out of range: logged, nullptr. |
| `LocalPose::boneCount` | `0x73360` | GetLocalPoseBoneCount | verified | |
| `LocalPose::beginAccumulation` | `0x775d0` | BeginLocalPoseAccumulation | verified | |
| `LocalPose::accumulate` | `0x775e0`, `0x773c0`, `0x77440` | AccumulateLocalTransform, ScaledAdd3x3, Scale3x3 | fixed | asm: first sample of a traversal copies at weight exactly 1, scales otherwise; later ones add, quaternion negated unless the dot (w first) is at least 0. Fixed in review: the runtime tests only the compare's "below" flag, which an unordered compare also sets, so a NaN dot product negates too (the port had kept the sign). |
| `getBoneTransformMatrix` | `0x52340 GetBoneTransformMatrix` | | verified | SceneMgr code kept with the pose: the position, and the transposed rotation matrix of the orientation in a 4x4 with no translation (asm: plain copies; re-read in review). |
| `LocalPose::endAccumulation` | `0x77790` | EndLocalPoseAccumulation | deviation | asm: untouched bones take the rest transform; below 0.2 the rest is blended in up to 0.2; count != 1 or weight != 1.0 (bits) divides (x by the unrounded reciprocal, y, z and the scale/shear by its float), normalises the quaternion. A rest skeleton shorter than the range leaves those entries as they are (the runtime reads past its bones). |

### Controls (P)

| OpenMA | MA | Proposed name | Verdict | Notes |
|---|---|---|---|---|
| `Control::Control` | `0x74820` | CreateControl | verified | Clock, local clock 0, speed 1, duration, loop 0 of 1, active, weight 1, no easing, no completion. The runtime's global control list is not kept (nothing the game calls reads it). |
| `Control::~Control` | `0x748c0`, `0x732d0`, `0x73240` | FreeControl, FreeControlBindings | verified | |
| `Control::setClock` | `0x749f0` | SetControlClock | verified | asm: compared unrounded, stored rounded. |
| `Control::normalizeLocalClock` | `0x74940` | NormalizeControlLocalClock | verified | asm: both quotients stored as floats and chopped (FISTP with RC=chop); negative remainder lifted unrounded. |
| `Control::clock` | `0x74930` | GetControlClock | verified | |
| `Control::completeAt` | `0x74920` | CompleteControlAt | verified | |
| `Control::isComplete` | `0x74a60` | ControlIsComplete | verified | |
| `Control::isActive` | `0x74d40` | ControlIsActive | verified | |
| `Control::setWeight` / `setLoopCount` / `setSpeed` / `speed` | `0x74c50`, `0x74c60`, `0x74cc0`, `0x74cb0` | SetControlWeight, SetControlLoopCount, SetControlSpeed, GetControlSpeed | verified | |
| `Control::loopState` | `0x74c70` | GetControlLoopState | verified | |
| `Control::durationLeft` | `0x74cd0` | GetControlDurationLeft | deviation | asm. At speed 0 the runtime returns the control's address bits as a float (tiny or NaN); OpenMA returns 0, which completes the control on the same frame in `AnimControl::Play`'s use. |
| `Control::localDuration` / `rawLocalClock` / `clampedLocalClock` | `0x74d80`, `0x74e10`, `0x74d50` | GetControlLocalDuration, GetControlRawLocalClock, GetControlClampedLocalClock | verified | |
| `Control::evaluateEaseCurve` | `0x74ad0` | EvaluateEaseCurve | verified | asm. |
| `Control::easeCurveMultiplier` | `0x74b50` | GetControlEaseCurveMultiplier | verified | asm, NaN branches included. |
| `Control::effectiveWeight` | `0x74c30` | GetControlEffectiveWeight | verified | |
| `Control::easeIn` / `easeOut` | `0x74e20`, `0x74ea0`, `0x74d90`, `0x74da0`, `0x74dd0`, `0x74de0` | EaseControlIn, EaseControlOut, SetControlEaseIn/Out(Curve) | verified | Multiplier read before the flags change; end clock a float sum. |

### Model instances and controlled animation (P)

| OpenMA | MA | Proposed name | Verdict | Notes |
|---|---|---|---|---|
| `ModelInstance::ModelInstance` | `0x73330`, `0x73140` | InstantiateModel | verified | |
| `ModelInstance::~ModelInstance` | `0x73470`, `0x73300` | FreeModelInstance | verified | Controls stay alive. |
| `ModelInstance::sourceSkeleton` | `0x73370` | GetSourceSkeleton | verified | |
| `ModelInstance::setClock` | `0x73390` | SetModelClock | verified | Newest binding first. |
| `ModelInstance::sampleAnimations` | `0x73410`, `0x733d0`, `0x73290` | SampleModelAnimations | verified | Begin, every active binding newest first, end with the skeleton's bones as rest transforms. |
| `ModelInstance::bind` | `0x73160`, `0x74f00`, `0x74f50` | CreateModelControlBinding, (binding allocate / initialise callbacks) | deviation | Head of both lists; per track the bone of the same name (the bone count when missing); the "uncompressed tracks" warning. Without a skeleton the runtime leaves the bone index uninitialised; OpenMA uses -1. Retargeting (from/to models) and track masks are never set by `PlayControlledAnimation` and are not ported. |
| `ModelInstance::unbind` | `0x73240` | FreeModelControlBinding | verified | The "free once unused" control flag (`0x74a90`) is never set by the game and not ported. |
| `AnimationBinding::accumulate` | `0x751b0` | ControlledAnimation::AccumulateBindingState | verified | asm: control weight compared unrounded with 0.001f, each track's float; clamped local clock; loop state; absent curves give the identity and clear the flag. |
| `playControlledAnimation` | `0x75740`, `0x75590`, `0x756f0`, `0x75630` | PlayControlledAnimation, BeginControlledAnimation, SetTrackGroupTarget, EndControlledAnimation | verified | No track group named after the model: no control. |

## Missing

| MA | What | Why not ported |
|---|---|---|
| `0x76670` and the data-type conversion | converting a file whose type tag differs | every retail file has the runtime's tag; OpenMA reads by name anyway |
| `0x79fd0-0x7aa90`, `0x76f10` | Oodle0 decompression | no compressed section in retail data |
| `0x72780`, the byte-swap path of `0x72660` | big-endian files | none in retail data |
| `0x73640`, `0x71cc0`, `0x71f50`, `0x72410` | mesh conversion (vertices, winding, bounding boxes) | no meshes in retail data |
| `0x75480` (callback slot 3) | root-motion extraction from accumulation flags | the game never calls it; accumulation flags are 0 in retail data |
| `0x73110`, `0x72dc0`, `0x72f20`, `0x730e0` | retargeting a binding between models | never set up by `PlayControlledAnimation` |
| `0x71fd0` | track and model masks | never set up by `PlayControlledAnimation` |
| `0x74a90` | free a control once it has no bindings | flag never set by the game |
| `0x73a50`, `0x73c40`, `0x73fe0` | dimension-1 evaluators of degree 1-3 (scalar tracks) | nothing the game calls samples scalar tracks; the degree 1 and 2 ones step with the stride of dimension 3 in this build |
| `0x72360`, `0x723e0` | periodic-loop motion | only `0x75480` uses them |
| `0x78420-0x79650` | allocators, fixed allocators, pointer hash | C++ allocation |
| `0x77a10` | the runtime's log callback | `core/Log` |

## Summary

Rows: verified 56, deviation 8, fixed 1, open 3, openma 1 (69 rows).

Tests: `tests/model/test_gr2_file.cpp` (reader, type tree, walker, typed
views, malformed input), `test_curve.cpp` (search and every degree and
dimension against de Boor's algorithm), `test_animation.cpp` (math, basis
conversion, controls, local pose, model instance), and
`test_gr2_retail.cpp` with `OPENMA_GAME_DATA` (all 325 distinct retail
files: CRC, counts, curve formats; every retail curve at many times and at
every knot against de Boor, the clamped ends exactly; the game's pipeline
on every skeleton with every animation made for it).
