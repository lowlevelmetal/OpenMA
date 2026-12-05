#pragma once

// Converting a file's data into the game's coordinate system, as the Granny
// runtime does it. The exporter records the art tool's basis (3D Studio MAX
// in every retail file: right +X, up +Z, back -Y, 1 unit per metre); the
// game asks for its own (MA 0x510f0 AnimationMgr::ComputeBasis: right -X,
// up +Y, back +Z, 1 unit per metre, origin 0), computes the conversion from
// the first file it loads, and applies it to every file it loads after
// reading it (MA 0x51390 AnimationMgr::LoadGrannyFile).

#include "model/FileInfo.h"
#include "model/Transform.h"

namespace ma::model {

// The conversion: p' = linear p + affine; orientations and scale/shear
// matrices are conjugated with linear and its inverse.
struct BasisConversion {
    Vec3 affine{0.0f, 0.0f, 0.0f};
    Mat3 linear{1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f};
    Mat3 inverseLinear{1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f};
};

// MA 0x71a00 GrannyComputeBasisConversion -> 0x73500
// Granny::granny_basis_conversion::fn_73500: linear = D * F scaled by
// desiredUnitsPerMeter / file units per metre, where D's columns are the
// desired right, up and back vectors and F's rows the file's;
// inverseLinear is its inverse; affine = desired origin - file origin.
// False when the file has no art tool info, leaving `out` as it was (the
// runtime logs "FileInfo.ArtToolInfo is not allowed to be 0"); a singular
// linear part leaves `out.inverseLinear` as it was (MA 0x77af0).
bool computeBasisConversion(const FileInfo& info, float desiredUnitsPerMeter, const Vec3& desiredOrigin,
                            const Vec3& desiredRight, const Vec3& desiredUp, const Vec3& desiredBack,
                            BasisConversion& out);

// The game's request (MA 0x510f0 AnimationMgr::ComputeBasis): 1 unit per
// metre, origin 0, right (-1, 0, 0), up (0, 1, 0), back (0, 0, 1).
bool computeMechAssaultBasisConversion(const FileInfo& info, BasisConversion& out);

// MA 0x71a40 GrannyTransformFile -> 0x73800
// Granny::granny_basis_conversion::fn_73800: converts, in place,
//   * every bone of every skeleton in the root's Skeletons array: its local
//     transform (MA 0x730b0 -> 0x78300) and its inverse world matrix (MA
//     0x78340);
//   * the track groups of every animation in the root's Animations array
//     (MA 0x737b0 -> 0x720d0), once per reference, so a track group two
//     animations share is converted twice, as in the runtime: each
//     transform track's position controls (MA 0x71ff0), orientation
//     controls (MA 0x72020, then the continuity fix 0x780c0 over all of
//     them) and scale/shear controls (MA 0x72060), the loop translation
//     (with the affine part added, as the runtime does) and the periodic
//     loop.
// Not converted, as in the runtime: models' and track groups' initial
// placements, skeletons only a model refers to, track groups no animation
// refers to. Meshes (MA 0x73640) are not decoded; no retail file has one.
void transformFile(FileInfo& info, const BasisConversion& conversion);

// MA 0x720d0 Granny::granny_misc::fn_720d0: one track group (see
// transformFile).
void transformTrackGroup(TrackGroup& group, const BasisConversion& conversion);

} // namespace ma::model
