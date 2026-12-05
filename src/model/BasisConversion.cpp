#include "model/BasisConversion.h"

#include "model/X87.h"

#include <algorithm>
#include <cmath>

namespace ma::model {

using x87::st;
using x87::x;

// MA 0x73500 Granny::granny_basis_conversion::fn_73500.
bool computeBasisConversion(const FileInfo& info, float desiredUnitsPerMeter, const Vec3& desiredOrigin,
                            const Vec3& desiredRight, const Vec3& desiredUp, const Vec3& desiredBack,
                            BasisConversion& out) {
    if (!info.artToolInfo)
        return false;
    const ArtToolInfo& art = *info.artToolInfo;
    // The desired vectors are the columns, the file's the rows.
    const Mat3 desired = {desiredRight[0], desiredUp[0],    desiredBack[0], desiredRight[1], desiredUp[1],
                          desiredBack[1],  desiredRight[2], desiredUp[2],   desiredBack[2]};
    const Mat3 file = {art.rightVector[0], art.rightVector[1], art.rightVector[2],
                       art.upVector[0],    art.upVector[1],    art.upVector[2],
                       art.backVector[0],  art.backVector[1],  art.backVector[2]};
    out.linear = multiply3x3(desired, file);
    // The quotient is passed to MA 0x734a0 as a float.
    scaleMatrix3x3(out.linear, st(x(desiredUnitsPerMeter) / x(art.unitsPerMeter)));
    invert3x3(out.inverseLinear, out.linear);
    for (std::size_t i = 0; i < 3; ++i)
        out.affine[i] = st(x(desiredOrigin[i]) - x(art.origin[i]));
    return true;
}

// MA 0x510f0 AnimationMgr::ComputeBasis.
bool computeMechAssaultBasisConversion(const FileInfo& info, BasisConversion& out) {
    return computeBasisConversion(info, 1.0f, {0.0f, 0.0f, 0.0f}, {-1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f},
                                  {0.0f, 0.0f, 1.0f}, out);
}

namespace {

// The controls of the curve's knots (the runtime loops over the knot count;
// a curve's controls are checked against it when it is read).
std::size_t convertedControls(const Curve& c, std::size_t dimension) {
    return std::min(c.knots.size(), c.controls.size() / dimension);
}

// The periodic loop's basis vectors are converted by the linear part (with
// a zero affine part, the constant at 0x2edca8) and renormalised; a vector
// shorter than 1e-5 becomes zero. The radius is scaled by the converted
// BasisX's length. (No retail file has a periodic loop; the operation order
// is the decompiler's, not checked against the assembly.)
void transformPeriodicLoop(PeriodicLoop& loop, const Mat3& linear) {
    const Vec3 zero{0.0f, 0.0f, 0.0f};
    transformVectorAffine(zero, linear, loop.basisX);
    transformVectorAffine(zero, linear, loop.basisY);
    transformVectorAffine(zero, linear, loop.axis);
    auto length = [](const Vec3& v) {
        return st(std::sqrt((x(v[2]) * x(v[2]) + x(v[1]) * x(v[1])) + x(v[0]) * x(v[0])));
    };
    loop.radius = st(x(length(loop.basisX)) * x(loop.radius));
    for (Vec3* v : {&loop.basisX, &loop.basisY, &loop.axis}) {
        const float len = length(*v);
        if (len <= 1e-5f) {
            *v = zero;
            continue;
        }
        const float inv = st(1.0 / x(len));
        for (float& e : *v)
            e = st(x(inv) * x(e));
    }
}

} // namespace

// MA 0x720d0 Granny::granny_misc::fn_720d0.
void transformTrackGroup(TrackGroup& group, const BasisConversion& c) {
    for (TransformTrack& track : group.transformTracks) {
        // MA 0x71ff0: each position control as a point.
        if (!track.position.controls.empty()) {
            const std::size_t n = convertedControls(track.position, kPositionDimension);
            for (std::size_t i = 0; i < n; ++i)
                transformVectorAffine(c.affine, c.linear,
                                      std::span<float, 3>(track.position.controls.data() + i * 3, 3));
        }
        // MA 0x72020: each orientation control, then the continuity fix over
        // the knot count.
        if (!track.orientation.controls.empty()) {
            const std::size_t n = convertedControls(track.orientation, kOrientationDimension);
            for (std::size_t i = 0; i < n; ++i)
                transformQuaternion(c.linear, c.inverseLinear,
                                    std::span<float, 4>(track.orientation.controls.data() + i * 4, 4));
            ensureQuaternionContinuity(static_cast<int>(n), track.orientation.controls);
        }
        // MA 0x72060: each scale/shear control.
        if (!track.scaleShear.controls.empty()) {
            const std::size_t n = convertedControls(track.scaleShear, kScaleShearDimension);
            for (std::size_t i = 0; i < n; ++i)
                transformScaleShear(c.linear, c.inverseLinear,
                                    std::span<float, 9>(track.scaleShear.controls.data() + i * 9, 9));
        }
    }
    transformVectorAffine(c.affine, c.linear, group.loopTranslation);
    if (group.periodicLoop)
        transformPeriodicLoop(*group.periodicLoop, c.linear);
}

// MA 0x73800 Granny::granny_basis_conversion::fn_73800, with 0x73740
// (skeletons) and 0x737b0 (animations).
void transformFile(FileInfo& info, const BasisConversion& c) {
    for (Skeleton* s : info.skeletons) {
        if (!s)
            continue;
        for (Bone& b : s->bones) {
            // MA 0x730b0 Granny::granny_file_info::fn_730b0.
            transformLocal(c.affine, c.linear, c.inverseLinear, b.transform.position, b.transform.orientation,
                           b.transform.scaleShear);
            transformInverseWorld(c.affine, c.linear, c.inverseLinear, b.inverseWorldTransform);
        }
    }
    for (Animation* a : info.animations) {
        if (!a)
            continue;
        for (TrackGroup* g : a->trackGroups)
            if (g)
                transformTrackGroup(*g, c);
    }
}

} // namespace ma::model
