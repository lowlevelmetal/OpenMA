#pragma once

// The engine's lazily built rotation (MA 0x001f5560-0x001f57d0, Transform::*):
// one of several parameter forms (a matrix, yaw/pitch/roll, a direction and
// an up vector, an axis and an angle, a quaternion) plus a cached matrix that
// is rebuilt from the parameters when it is dirty. Its constructor is not in
// the math library; the callers' (392 for SetIdentityEuler) set a form first.

#include "core/Matrix.h"
#include "core/Vector.h"

#include <cstdint>

namespace ma {

class Transform {
public:
    // The flag word at +0 of the original object.
    static constexpr std::uint32_t kDirty = 0x1;
    static constexpr std::uint32_t kIdentity = 0x2;
    static constexpr std::uint32_t kMatrix = 0x100;
    static constexpr std::uint32_t kEuler = 0x200;
    static constexpr std::uint32_t kDirectionUp = 0x400;
    static constexpr std::uint32_t kAxisAngle = 0x800;
    static constexpr std::uint32_t kQuaternion = 0x1000;

    // MA 0x001f5560 Transform::SetMatrix: flags = 0x100.
    void setMatrix(const Mat44& m);
    // MA 0x001f5580 Transform::SetEuler (and its twin 0x001f56c0): flags = 0x201.
    void setEuler(float yaw, float pitch, float roll);
    // MA 0x001f55a0 Transform::SetPosDir (and its twin 0x001f56e0): the
    // forward direction and the up vector, flags = 0x401.
    void setDirectionUp(const Vec3& dir, const Vec3& up);
    // MA 0x001f56a0 Transform::SetIdentityEuler: zero angles, flags = 0x203.
    void setIdentityEuler();
    // MA 0x001f5720 Transform::SetAxisAngle: flags = 0x801.
    void setAxisAngle(const Vec3& axis, float angle);
    // (inferred) The quaternion form, flags = 0x1001: no setter is in the
    // math library; UpdateMatrix reads the quaternion from the parameters.
    void setQuaternion(const Quat& q);

    // MA 0x001f55e0 Transform::UpdateMatrix: when dirty, rebuilds the matrix
    // from the form (identity first, then Euler, direction/up, axis/angle,
    // quaternion, in that order of precedence) and clears the dirty bit.
    void updateMatrix();
    // MA 0x001f5750 Transform::GetEuler: the stored angles in the Euler form;
    // otherwise the matrix's (Mat44::toYawPitchRoll), after normalizing its
    // forward row in place when |m21| > 0.995.
    void getEuler(float* yaw, float* pitch, float* roll);
    // MA 0x001f57d0 Transform::GetPosDir: the stored vectors in the
    // direction/up form; otherwise rows 2 and 1 of the matrix, which then
    // become the parameters, with flags = 0x400 exactly.
    void getDirectionUp(Vec3* dir, Vec3* up);

    std::uint32_t flags() const { return m_flags; }
    // OpenMA: the cached matrix after updateMatrix(), as callers read +0x20
    // after calling UpdateMatrix.
    const Mat44& matrix() {
        updateMatrix();
        return m_matrix;
    }
    const Mat44& cachedMatrix() const { return m_matrix; }

private:
    std::uint32_t m_flags = 0;
    // The parameter union at +4: Euler (yaw, pitch, roll), direction and up,
    // axis and angle, or the quaternion (x, y, z, w).
    float m_params[7] = {};
    Mat44 m_matrix; // +0x20
};

} // namespace ma
