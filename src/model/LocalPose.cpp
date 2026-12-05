#include "model/LocalPose.h"

#include "core/Log.h"
#include "model/X87.h"

#include <bit>

namespace ma::model {

using x87::st;
using x87::x;

namespace {

// MA 0x77520 Granny::granny_local_pose::fn_77520 stores 0x3e4ccccd.
constexpr float kFillThreshold = std::bit_cast<float>(0x3e4ccccdu);

// MA 0x773c0 Granny::xbox_granny_file_writer::fn_773c0: m = s * t + m.
void scaleAdd9(Mat3& m, float s, const Mat3& t) {
    for (std::size_t i = 0; i < 9; ++i)
        m[i] = st(x(s) * x(t[i]) + x(m[i]));
}

// MA 0x77440 Granny::xbox_granny_file_writer::fn_77440: m = s * t.
void scale9(Mat3& m, float s, const Mat3& t) {
    for (std::size_t i = 0; i < 9; ++i)
        m[i] = st(x(s) * x(t[i]));
}

} // namespace

LocalPose::LocalPose(int boneCount) : m_fillThreshold(kFillThreshold) {
    // The runtime clears the entries (MA 0x78850): every float 0.
    Entry zero;
    zero.transform.orientation = {0.0f, 0.0f, 0.0f, 0.0f};
    zero.transform.scaleShear = {};
    m_entries.assign(static_cast<std::size_t>(boneCount > 0 ? boneCount : 0), zero);
}

// MA 0x77590 Granny::granny_local_pose::fn_77590.
const Transform* LocalPose::transform(int bone) const {
    if (bone < 0 || bone >= boneCount()) {
        log::warn("model: local pose: BoneIndex {} is out of range [0, {})", bone, boneCount());
        return nullptr;
    }
    return &m_entries[static_cast<std::size_t>(bone)].transform;
}

Transform* LocalPose::transform(int bone) {
    return const_cast<Transform*>(static_cast<const LocalPose*>(this)->transform(bone));
}

void LocalPose::beginAccumulation() {
    ++m_traversal;
}

// MA 0x775e0 Granny::granny_local_pose::fn_775e0.
void LocalPose::accumulate(int bone, float weight, const Transform& t) {
    if (bone < 0 || bone >= boneCount())
        return;
    Entry& e = m_entries[static_cast<std::size_t>(bone)];
    Transform& d = e.transform;
    if (e.traversal == m_traversal) {
        d.flags |= t.flags;
        for (std::size_t i = 0; i < 3; ++i)
            d.position[i] = st(x(weight) * x(t.position[i]) + x(d.position[i]));
        // The quaternion is added negated when it lies in the other
        // hemisphere; the dot product is summed w first. The runtime tests
        // the compare's "below" flag, which an unordered compare sets too,
        // so a NaN dot product negates the weight as well.
        const double dot =
            ((x(d.orientation[3]) * x(t.orientation[3]) + x(d.orientation[2]) * x(t.orientation[2])) +
             x(d.orientation[1]) * x(t.orientation[1])) +
            x(d.orientation[0]) * x(t.orientation[0]);
        const double w = !(dot >= 0.0) ? -x(weight) : x(weight);
        for (std::size_t i = 0; i < 4; ++i)
            d.orientation[i] = st(w * x(t.orientation[i]) + x(d.orientation[i]));
        scaleAdd9(d.scaleShear, weight, t.scaleShear);
        e.weight = st(x(weight) + x(e.weight));
        ++e.count;
        return;
    }
    if (weight == 1.0f) {
        d = t;
    } else {
        d.flags = t.flags;
        for (std::size_t i = 0; i < 3; ++i)
            d.position[i] = st(x(weight) * x(t.position[i]));
        for (std::size_t i = 0; i < 4; ++i)
            d.orientation[i] = st(x(weight) * x(t.orientation[i]));
        scale9(d.scaleShear, weight, t.scaleShear);
    }
    e.weight = weight;
    e.count = 1;
    e.traversal = m_traversal;
}

// MA 0x77790 Granny::granny_local_pose::fn_77790.
bool LocalPose::endAccumulation(int first, int count, const Skeleton* rest) {
    if (first < 0 || first >= boneCount()) {
        log::warn("model: local pose: FirstBone {} is out of range [0, {})", first, boneCount());
        return false;
    }
    const int end = x87::add(first, count);
    if (end < 0 || end > boneCount()) {
        log::warn("model: local pose: FirstBone + BoneCount {} is out of range [0, {}]", end, boneCount());
        return false;
    }
    // The runtime reads the rest transforms unchecked; a skeleton with fewer
    // bones than the pose leaves the remaining entries as they are.
    auto restOf = [rest](int bone) -> const Transform* {
        if (!rest || bone >= static_cast<int>(rest->bones.size()))
            return nullptr;
        return &rest->bones[static_cast<std::size_t>(bone)].transform;
    };
    for (int bone = first; bone < end; ++bone) {
        Entry& e = m_entries[static_cast<std::size_t>(bone)];
        if (e.traversal != m_traversal) {
            if (const Transform* r = restOf(bone))
                e.transform = *r;
            continue;
        }
        if (e.weight < m_fillThreshold) {
            if (const Transform* r = restOf(bone))
                accumulate(bone, st(x(m_fillThreshold) - x(e.weight)), *r);
            else
                log::warn(
                    "model: local pose: total weight {} for bone index {} is below the fill threshold {}, "
                    "but no default transform buffer was supplied",
                    e.weight, bone, m_fillThreshold);
        }
        if (e.count != 1 || std::bit_cast<std::uint32_t>(e.weight) != 0x3f800000u) {
            // The x component is scaled by the reciprocal still on the
            // stack, the others by its float copy.
            const double inverse = 1.0 / x(e.weight);
            const float inverseF = st(inverse);
            Transform& d = e.transform;
            d.position[0] = st(inverse * x(d.position[0]));
            d.position[1] = st(x(inverseF) * x(d.position[1]));
            d.position[2] = st(x(inverseF) * x(d.position[2]));
            normalizeQuaternion(d.orientation);
            scaleMatrix3x3(d.scaleShear, inverseF);
        }
    }
    return true;
}

// MA 0x52340 GetBoneTransformMatrix.
bool getBoneTransformMatrix(int bone, const LocalPose& pose, Vec3& position,
                            std::array<float, 16>& rotation) {
    const Transform* t = pose.transform(bone);
    if (!t)
        return false;
    position = t->position;
    const Mat3 m = quaternionToMatrix3x3(t->orientation);
    rotation = {m[0], m[3], m[6], 0.0f, m[1], m[4], m[7], 0.0f,
                m[2], m[5], m[8], 0.0f, 0.0f, 0.0f, 0.0f, 1.0f};
    return true;
}

} // namespace ma::model
