# Parity record: core

## Scope

The engine services of mgCore that every other system uses, ported to
`src/core` as class P code (the files below), plus the D3DX-style helpers
OpenMA's renderer needs (class O inside a P file, verdict `openma`).

| File | Class | Original |
| --- | --- | --- |
| `X87.h` | P | `_ftol2` 0x001d0a50 (C runtime, replaced but its rounding is the game's), mgFX's inline FISTP, the x87 precision model (numerics map section 2) |
| `Scalar.h/.cpp` | P | the math module `Math::*` 0x001f5870-0x001f5dc0 |
| `Vector.h/.cpp` | P | `Vector3::Normalize` 0x00037c50, 0x001f6ed0, 0x001f7480, `Vector3::NearlyEqual` 0x0004c6d0 |
| `Matrix.h/.cpp` | M | `Matrix4::*` 0x001f5dd0-0x001f85f0, `Matrix3` 0x001fb830-0x001fb8f6, `Quaternion` 0x001fb720-0x001fb82c; D3DX helpers (O) |
| `Transform.h/.cpp` | P | `Transform::*` 0x001f5560-0x001f5868 |
| `Geometry.h/.cpp` | P | `OBB`, `Ray`, `Plane`, point-segment distance in 0x001f6f40-0x001f9ce6 |
| `Random.h/.cpp` | P | `MTRandom::*` 0x001f6fa0-0x001f71d6, the C runtime's `rand` 0x001d2934 |
| `Timer.h/.cpp` | P | `Timer::*` 0x0001eff0-0x0001f430, `mgTimer::*` 0x00024000-0x0002422d |
| `CmdLine.h/.cpp` | P | `CmdLine::*` 0x0001f440-0x0001f64f |
| `LaunchData.h/.cpp` | P | `LaunchStore::*` 0x00021f60-0x00022445 |

## The x87 model

The game runs with the x87 control word 0x027F (53-bit precision, round to
nearest; local/re/maps/numerics.md section 2). Under it the x87's `+ - * /`
and `FSQRT` round exactly as IEEE double does, so the ports compute in
`double` (`ma::X87`) wherever the original keeps a value on the x87 stack and
round to `float` exactly where it stores one (`FSTP dword`: members, arrays,
spills, by-value float arguments). Functions that leave their result in ST0
return `X87` unrounded. Every function below was compared with its assembly
(`local/work/numerics/all.tsv`, the objdump sweep) operation by operation:
which values are spilled as floats, the summation order of every dot product
and matrix element, the comparison and branch conditions (including what
happens on unordered comparisons), and the constants, which a retail-gated
test reads back from the XBE (`tests/core/test_parity_core.cpp`).

Precision limits, common to the transcendental rows below: `FSIN`, `FCOS`,
`FSINCOS`, `FPTAN`, `FPATAN`, `F2XM1` and `FYL2X` produce 64-bit
significands; OpenMA computes them with `core/Libm.h` in double, identical
on every platform. A value that the original keeps unrounded after such an
instruction can therefore differ from OpenMA's in the last bit of the double;
after the float store that nearly every caller makes, the results agree
except in rare rounding ties. `long double` is never used (it is 64-bit x87
precision on GCC x86-64, which the game's PC=53 arithmetic is not).

## Functions

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `ma::ftol`, `ftol32`, `ftolU32` | `0x001d0a50 _ftol2` | verified | truncation toward zero to int64; NaN and \|x\| >= 2^63 give 0x8000000000000000; callers take the low dword |
| `ma::fistpNearest`, `fistpNearest32` | mgFX inline `FISTP qword` (0x0020f190 and others) | verified | round half to even; out of range gives the indefinite integer |
| `ma::fistpChop32` | `FISTP dword` under RC=chop in 0x001f5b20 | verified | truncation; out of range 0x80000000 |
| `math::abs` | `0x001f5870 Math::Abs` | verified | clears the sign bit |
| `math::fmod` | `0x001f5880 Math::FMod` | deviation | bit pattern of b == 0 gives 0.0. The loop that should repeat `FPREM` tests bit 10 of the control word (read with `FSTCW`) instead of C2, so `FPREM` runs once: exact while the exponents differ by less than 64; beyond that the original returns a CPU-chosen partial remainder and OpenMA the exact one |
| `math::modf` | `0x001f58b0 Math::Modf` | verified | the C runtime's `modf` on (double)x, integer part stored as float |
| `math::floor` | `0x001f58e0 Math::Floor` | verified | the C runtime's `floor` on (double)x |
| `math::fastLength3` | `0x001f5900 Math::FastLength3` | verified | three strict `<` compare-and-swaps (unordered never swaps); ((min·0.2987f + mid·0.3893f) + max·0.9398f) |
| `math::wrapDegrees360` | `0x001f59c0 Math::WrapDegrees360` | verified | |
| `math::wrapDegrees180` | `0x001f59f0 Math::WrapDegrees180` | verified | result in [-180, 180]: both ends stay (the numerics map's "(-180, 180]" is off by one end) |
| `math::wrapRadians2Pi` | `0x001f5a30 Math::WrapRadians2Pi` | verified | |
| `math::sin`, `math::cos` | `0x001f5a60 Math::Sin`, `0x001f5a70 Math::Cos` | verified | libm precision (above); \|x\| >= 2^63 returns x, infinities the indefinite NaN |
| `math::sinCos` | `0x001f5a80 Math::SinCos`, `0x001f5dc0` thunk | verified | (a, s, c); both stored as floats; out of range: c = a, s = indefinite (inferred from the x87's stack rules) |
| `math::tan` | `0x001f5aa0 Math::Tan` | verified | out of range: indefinite (inferred: `FPTAN` pushes no 1.0 and the pop empties the stack) |
| `math::atan2` | `0x001f5ab0 Math::Atan2` | verified | (y, x) |
| `math::asin` | `0x001f5ac0 Math::Asin` | verified | s = x·x; atan(sqrt(s / (1 - s))), negated by the sign bit |
| `math::acos` | `0x001f5af0 Math::Acos` | verified | s = x·x; r = atan(sqrt((1 - s) / s)); sign bit: 64-bit pi minus r, rounded once (`FLDPI`) |
| `math::exp2` | `0x001f5b20 Math::Exp2` | deviation | i = chop(x); 2^(x-i) with 1 + `F2XM1` chopped to 53 bits in the original, rounded to nearest from libm in OpenMA (last bit of the double); 2^i from exponent bits as the original builds it |
| `math::pow` | `0x001f5b90 Math::Pow` | verified | b·log2(a) stored as a float, then Exp2; a <= 0 is undefined in the original (`F2XM1` out of domain) |
| `math::log2OfPowerOfTwo` | `0x001f5bc0 Math::Log2OfPowerOfTwo` | verified | |
| `math::popCount32` | `0x001f5bf0 Math::PopCount32` | verified | nibble table 0x34fea8 is the plain bit count |
| `math::sqrtClamped` | `0x001f5c80 Math::SqrtClamped` | verified | x < 0 gives 0; NaN and -0 pass through |
| `math::sqrt` | `0x001f5db0 Math::Sqrt` | verified | |
| `math::fastExpSSE` | `0x001f5ca0 Math::FastExpSSE` | deviation | float SSE arithmetic in the original's order; `RCPSS` (CPU table, ~12 bits) emulated by the correctly rounded reciprocal 1.0f / d, deterministic on every platform; results differ by up to ~1e-4 relative; used by one mgFX curve (visual only) |
| `Vec3::normalize` | `0x00037c50 Vector3::Normalize` | verified | s = float((x² + y²) + z²); len = SqrtClamped(s); len <= 1e-6f or NaN: k = 0, so components become 0·c (keeping -0); else 1/len unrounded |
| `Vec3::normalizeUnclamped` | `0x001f7480 Vector3::NormalizeCopy` | verified | Math::Sqrt instead of SqrtClamped (works in place despite the name) |
| `Vec3::setNormalized` | `0x001f6ed0 Vec3::SetNormalized` | verified | reads each source component just before writing it |
| `Vec3::cross` | inline in 0x001f8040, 0x001f8340 | verified | a·b - c·d per component, one rounding |
| `Vec3::nearlyEqual` | `0x0004c6d0 Vector3::NearlyEqual` | verified | each difference rounded to float, `Math::Abs` of it at or below the tolerance (the test fails on above or unordered); added for unit E07's `SceneNode::SetScale` |
| `Vec3::dot`, `Vec3::length`, `Vec2`, `Vec4` | | openma | conveniences; the original inlines every dot product in its own order, so ported code writes its sums out |
| `Mat44::multiply`, `operator*`, `operator*=` | `0x001f5dd0 Matrix4::Multiply`, `0x001f6830`, `0x001f6460` | verified | b transposed into a static scratch matrix; per-element summation orders (`kMultiplyOrder`) read from the code; the out == a path computes each row before writing it, with the same orders |
| `Mat44::transformPoint` | `0x001f65f0 Matrix4::TransformPoint` | verified | |
| `Mat44::transformPointInPlace` | `0x001f6670` | verified | y, z, x computed in that order with their own sums |
| `Mat44::transform` | `0x001f66d0` | verified | in place in the original (all of v read first); w spilled as a float |
| `Mat44::rotateInPlace` | `0x001f6770 Vec3::RotateByMatrix3` | verified | |
| `Mat44::transformVector` | `0x001f67d0 Matrix4::TransformVector` | verified | writes x before reading v for y: with out == v later components see the new x |
| `Mat44::transpose`, `setTranspose` | `0x001f6520`, `0x001f6570` | verified | |
| `Mat44::invert` | `0x001f6870 Matrix4::Invert` | verified | Gauss-Jordan with partial pivoting (strict `<` on Abs, first maximum wins); 1/pivot computed twice (B row, then A row); the first product of each elimination row unrounded, the other three spilled as floats; zero pivot: identity and 0; returns the determinant of the inverse |
| `Mat44::determinant` | `0x001f6480 Matrix4::Determinant` | verified | cofactors along row 0; the running sum stored as a float after each term but the last |
| `Mat33::minorOf`, `Mat33::determinant` | `0x001fb830`, `0x001fb8c0` | verified | |
| `Mat44::normalizeRows` | `0x001f65d0` | verified | |
| `Mat44::scaleRows`, `scaleColumns` | `0x001f8540 Matrix4::ScaleRows`, `0x001f85a0` | verified | |
| `Mat44::rotationX/Y/Z` | `0x001f7db0`, `0x001f7e20`, `0x001f7e90` | verified | D3DXMatrixRotationX/Y/Z through Math::SinCos |
| `Mat44::fromYawPitchRoll` | `0x001f7f00 Matrix4::FromYawPitchRoll` | verified | D3DXMatrixRotationYawPitchRoll; positive pitch looks down; sines and cosines through SinCos (float) |
| `Mat44::fromDirectionUp` | `0x001f8040 Matrix4::FromDirectionUp` | verified | parallel test \|dot\| >= 0.9999996 (double); fallback up (0,1,0), or (1,0,0) when the folded probe (uz + ux)·0 + uy is that close to ±1 |
| `Mat44::fromAxisAngle` | `0x001f8230 Matrix4::FromAxisAngle` | verified | D3DXMatrixRotationAxis; SinCos of -angle; two terms spilled as floats and reused for m[2][0] |
| `Mat44::fromRotationBetween` | `0x001f8340` | verified | \|(\|cos\| - 1)\| < 1e-5 (double): identity when cos > 0, else a half turn about the up row of FromDirectionUp(from, +Y) |
| `Mat44::toYawPitchRoll` | `0x001f84a0 Matrix4::ToYawPitchRoll` | verified | (M, yaw, pitch, roll); gimbal when \|\|pitch\| - pi/2\| < 0.0002f |
| `Quat::normalize`, `toAxisAngle`, `toMatrix` | `0x001fb720`, `0x001fb780`, `0x001fb800` | verified | no zero check in Normalize; axis divisor 1 when \|sin(half)\| < 0.0002f |
| `Mat44::translation`, `scaling`, `lookAtLH`, `perspectiveFovLH`, `orthoOffCenterLH` | (D3DX, replaced) | openma | for OpenMA's renderer, from the D3DX documentation |
| `Transform::setMatrix` | `0x001f5560 Transform::SetMatrix` | verified | flags 0x100 |
| `Transform::setEuler` | `0x001f5580`, `0x001f56c0` | verified | flags 0x201 |
| `Transform::setDirectionUp` | `0x001f55a0`, `0x001f56e0` | verified | flags 0x401 |
| `Transform::setIdentityEuler` | `0x001f56a0` | verified | flags 0x203 |
| `Transform::setAxisAngle` | `0x001f5720` | verified | flags 0x801 |
| `Transform::setQuaternion` | (none) | openma | the 0x1000 form UpdateMatrix reads; no setter exists in the math library |
| `Transform::updateMatrix` | `0x001f55e0 Transform::UpdateMatrix` | verified | identity, Euler, direction/up, axis/angle, quaternion (normalized in place) in that precedence; dirty bit cleared even with no form |
| `Transform::getEuler` | `0x001f5750 Transform::GetEuler` | verified | the forward row normalized in place when \|m21\| > 0.995 (double) |
| `Transform::getDirectionUp` | `0x001f57d0 Transform::GetPosDir` | verified | flags become exactly 0x400 |
| `Obb::set`, `setFromAxes`, `setAxisAligned` | `0x001f74e0`, `0x001f7560`, `0x001f8600` | verified | extents of SetFromAxes are the normalizers' lengths as floats |
| `Obb::transform` | `0x001f75f0` | verified | TransformPoint for the centre, TransformVector and NormalizeCopy for the axes; the first two lengths spilled as floats, the third not |
| `Obb::intersects` | `0x001f76c0 OBB::Intersects` | verified | 15-axis separating test; every R, \|R\| and projection stored as a float in the original's summation orders; separated only when \|t\| > r (touching intersects) |
| `Ray::set`, `Ray::pointAt` | `0x001f7d20`, `0x001f7d50` | verified | PointAt spills the z product as a float |
| `Plane::set` | `0x001f6f40` | verified | |
| `pointSegmentDistSq`, `pointSegmentDist` | `0x001f9bb0`, `0x001f9cc0` | fixed | p - a kept unrounded, b - a stored; t from the float projection; at t in (0,1) only the x offset stays unrounded. Both branches test only ordered compares (t = 0 on proj <= 0, t = 1 on projF >= \|s\|²), so a NaN projection or length takes the interior path and gives t = NaN; the first port sent it to b (t = 1). Found in review |
| `MTRandom::MTRandom`, `seed` | `0x001f71c0`, `0x001f7150` | verified | 1998 sgenrand (69069); 0 means 4357; counters |
| `MTRandom::next` | `0x001f6fa0 MTRandom::Next`, `0x001f70d0 RandRaw` | verified | one word per call; the published mt19937int.c sequence |
| `MTRandom::randMod`, `randRange` | `0x001f70a0`, `0x001f70b0` | verified | unsigned remainders; OpenMA returns 0 / lo where the original divides by zero |
| `MTRandom::randFloat`, `randFloatRange` | `0x001f70e0`, `0x001f7110` | fixed | the scale is 1/(2^32 - 1) (the double at 0x31a608), not 2^-32 as the boot and numerics maps say: the ranges are closed. Found by the retail-gated constant test |
| `CrtRand`, `crtRand()` | `0x001d2934 rand` | verified | 214013, 2531011, (s >> 16) & 0x7fff, seed 1; one shared stream (the game never calls srand), `crtRand()`, which every caller of rand uses in call order (added with unit E17, its first caller) |
| `Timer::tick` | `0x0001f280 Timer::Tick` | verified | the frame clock's reading is a parameter |
| `Timer::step`, `reset`, `fps`, `setTimeScale` | `0x0001f1b0`, `0x0001f0e0`, `0x0001eff0`, `0x0001f180` | verified | |
| `realClockSeconds` | `0x0001f070 Clock::Seconds` | deviation | the steady clock instead of QueryPerformanceCounter, same seconds-as-double shape |
| `Stopwatch` | `0x00024000-0x0002422d mgTimer` | verified | ticks from a `TickSource` (the steady clock by default) instead of RDTSC × the boot-time seconds per cycle |
| `CmdLine::nextToken` | `0x0001f490 CmdLine::NextToken` | verified | the terminating space or quote counts as used |
| `CmdLine::get`, `vget` | `0x0001f4f0 CmdLine::FindSwitch`, `0x0001f440 CmdLine::Scan` | verified | name = pattern text before '%', ':' or ' ' (over 32 characters: 0); strncmp / _strnicmp over the name's length; 1 for a bare flag, else 1 + sscanf; resume with the same pattern pointer. The parameter order is (resume, caseSensitive, fmt, ...) where the original's is (fmt, resume, caseSensitive, ...) |
| `CmdLine::find`, `join`, `setString` | `0x0001f4e0 CmdLine::GetString` (the source string) | openma | OpenMA fills the string from the process's arguments instead of the launch data's "cmd" |
| `LaunchData::set`, `setByHash` | `0x00022420`, `0x00022360` | verified | case-insensitive CRC-32 keys; replacing keeps the entry's place |
| `LaunchData::get`, `has`, `cmdString` | `0x00022020`, `0x00022060`, `0x000220a0` | verified | |
| `LaunchData::remove`, `removeByHash`, `clear` | `0x00022140`, `0x000220f0`, `0x00022160` | verified | |
| `LaunchData::serialize` | `0x00021f60 LaunchStore::Serialize` | verified | nothing when the entries hold no bytes |
| `LaunchData::deserialize` | `0x00022450 LaunchStore::Deserialize` | deviation | as the original, plus bounds checks: a truncated blob adds nothing and fails (the original trusts its own LAUNCH_DATA) |
| `LaunchData::setString` | | openma | a string with its NUL, as the original stores "cmd" |

## Missing

| MA | What | Needs |
| --- | --- | --- |
| `0x001f95b0 Math::SegmentTriangleIntersect` (low-confidence name) | in fact the squared distance from a point to a triangle, Eberly's seven-region form: (P, V0, V1, V2, float* s, float* t), E0 = V1 - V0 kept on the x87 stack, E1 = V2 - V0 and D = V0 - P stored as floats, a, b, c, d, e, f stored as floats, det = Abs(a c - b b); returns Math::Abs of the float squared distance and stores s and t when the pointers are set. Used by the building hole cutter 0x001a3e90, 0x001a9270, 0x001a9570 | a port of the region branches with the same float spills (read, not yet written) |
| `0x001fa320 OBB::FitPoints` with `0x001f9170`, `0x001fa230` | fits a box to a point list (0x00054350, the scene) | its helpers (covariance, eigenvectors) read and ported |
| `0x001f9cf0` with `0x001f76a0`, `0x001fa130`, `0x001fb2b0` | a 1 KB volume test called through vtables (calls Plane::Set and 0x001f90e0) | identification with the scene's volume classes |
| `0x001fae10` | 1.2 KB frame product used by `0x001fb4f0` (OBBVolume) | the scene record |
| `0x001f71e0` | 660 bytes, no callers in the export | identification |
| `0x001f8a80-0x001fb4f0` CompoundVolume, SphereVolume, OBBVolume, Sphere::Set/Merge, Frustum::ClassifySphere(Plane) | the collision volumes | belong to the scene module |
| `0x000224d0 LaunchStore::LoadFromLaunchData`, `0x000225c0 Create`, `0x00022660 Get` | reading XGetLaunchInfo's block at boot, the singleton | the app's soft relaunch (it owns where the store comes from) |
| `0x0001c5f0` FrameClock and `0x0001c560` | the frame clock with its record/playback file | the app's main loop |

## Summary

verified 71, fixed 2, deviation 5, openma 5 (rows; several rows cover more than one function), missing 8 areas.
