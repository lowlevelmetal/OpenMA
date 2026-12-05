#pragma once

// granny_local_pose: one local transform per bone, accumulated from weighted
// animation samples. A sampling pass begins a traversal, adds every active
// control's transforms with their weights, then ends it: bones nothing
// touched get the skeleton's rest transform, bones whose total weight stays
// below the fill threshold get the rest transform blended in up to it, and
// every blended bone is normalised by its total weight.

#include "model/FileInfo.h"
#include "model/Transform.h"

#include <array>
#include <cstdint>
#include <vector>

namespace ma::model {

class LocalPose {
public:
    // MA 0x71c10 GrannyNewLocalPose -> 0x77760: zeroed entries (every float
    // 0, the quaternion's w and the scale/shear diagonal included) and a
    // fill threshold of 0.2 (0x3e4ccccd, MA 0x77520).
    explicit LocalPose(int boneCount);

    // MA 0x71c30 GrannyGetLocalPoseBoneCount -> 0x73360.
    int boneCount() const { return static_cast<int>(m_entries.size()); }

    // MA 0x71c40 GrannyGetLocalPoseTransform -> 0x77590: nullptr when the
    // bone is out of range (the runtime logs "BoneIndex %d is out of range").
    const Transform* transform(int bone) const;
    Transform* transform(int bone);

    float fillThreshold() const { return m_fillThreshold; }

    // MA 0x775d0 Granny::granny_local_pose::fn_775d0: a new traversal.
    void beginAccumulation();
    // MA 0x775e0 Granny::granny_local_pose::fn_775e0: adds weight * t to the
    // bone (the first sample of a traversal replaces what was there). The
    // bone must be in range (the runtime does not check).
    void accumulate(int bone, float weight, const Transform& t);
    // MA 0x77790 Granny::granny_local_pose::fn_77790 for bones [first,
    // first + count), with the rest transforms of `rest` (the model's
    // skeleton; none when nullptr). False when the range is out of bounds
    // (the runtime logs and does nothing).
    bool endAccumulation(int first, int count, const Skeleton* rest);

    // The accumulation state of a bone (for tests and tools).
    struct Entry {
        float weight = 0.0f;
        std::int32_t count = 0;
        Transform transform;
        std::uint32_t traversal = 0;
    };
    const Entry& entry(int bone) const { return m_entries[static_cast<std::size_t>(bone)]; }

private:
    std::vector<Entry> m_entries;
    float m_fillThreshold;
    std::uint32_t m_traversal = 0;
};

// MA 0x52340 GetBoneTransformMatrix (SceneMgr's side of the pose, kept here
// for its port): how the game applies a bone's sample to the scene node
// bound to it. `position` is the bone's local position; `rotation` a
// row-major 4x4 matrix for row vectors: the transpose of
// quaternionToMatrix3x3 of the bone's orientation, no translation (row 3 is
// 0, 0, 0, 1). Scale/shear and the transform flags are ignored. False when
// the bone is out of range (MA 0x77590 logs it).
bool getBoneTransformMatrix(int bone, const LocalPose& pose, Vec3& position, std::array<float, 16>& rotation);

} // namespace ma::model
