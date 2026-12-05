#include "core/Transform.h"

#include "core/Scalar.h"

namespace ma {

// MA 0x001f5560 Transform::SetMatrix
void Transform::setMatrix(const Mat44& m) {
    m_flags = kMatrix;
    m_matrix = m;
}

// MA 0x001f5580 Transform::SetEuler, 0x001f56c0 Transform::SetEuler2
void Transform::setEuler(float yaw, float pitch, float roll) {
    m_params[0] = yaw;
    m_flags = kEuler | kDirty;
    m_params[1] = pitch;
    m_params[2] = roll;
}

// MA 0x001f55a0 Transform::SetPosDir, 0x001f56e0 Transform::SetPosDir2
void Transform::setDirectionUp(const Vec3& dir, const Vec3& up) {
    m_flags = kDirectionUp | kDirty;
    m_params[0] = dir.x;
    m_params[1] = dir.y;
    m_params[2] = dir.z;
    m_params[3] = up.x;
    m_params[4] = up.y;
    m_params[5] = up.z;
}

// MA 0x001f56a0 Transform::SetIdentityEuler
void Transform::setIdentityEuler() {
    m_flags = kEuler | kIdentity | kDirty;
    m_params[0] = 0.0f;
    m_params[1] = 0.0f;
    m_params[2] = 0.0f;
}

// MA 0x001f5720 Transform::SetAxisAngle
void Transform::setAxisAngle(const Vec3& axis, float angle) {
    m_flags = kAxisAngle | kDirty;
    m_params[0] = axis.x;
    m_params[1] = axis.y;
    m_params[2] = axis.z;
    m_params[3] = angle;
}

// (inferred) the quaternion form read by UpdateMatrix.
void Transform::setQuaternion(const Quat& q) {
    m_flags = kQuaternion | kDirty;
    m_params[0] = q.x;
    m_params[1] = q.y;
    m_params[2] = q.z;
    m_params[3] = q.w;
}

// MA 0x001f55e0 Transform::UpdateMatrix
void Transform::updateMatrix() {
    if ((m_flags & kDirty) == 0)
        return;
    if (m_flags & kIdentity) {
        m_matrix = Mat44::identity();
    } else if (m_flags & kEuler) {
        m_matrix = Mat44::fromYawPitchRoll(m_params[0], m_params[1], m_params[2]);
    } else if (m_flags & kDirectionUp) {
        m_matrix = Mat44::fromDirectionUp({m_params[0], m_params[1], m_params[2]},
                                          {m_params[3], m_params[4], m_params[5]});
    } else if (m_flags & kAxisAngle) {
        m_matrix = Mat44::fromAxisAngle({m_params[0], m_params[1], m_params[2]}, m_params[3]);
    } else if (m_flags & kQuaternion) {
        // Quaternion::ToMatrix normalizes the stored quaternion in place.
        Quat q{m_params[0], m_params[1], m_params[2], m_params[3]};
        m_matrix = q.toMatrix();
        m_params[0] = q.x;
        m_params[1] = q.y;
        m_params[2] = q.z;
        m_params[3] = q.w;
    }
    m_flags &= ~kDirty;
}

// MA 0x001f5750 Transform::GetEuler
void Transform::getEuler(float* yaw, float* pitch, float* roll) {
    if (m_flags & kEuler) {
        *yaw = m_params[0];
        *pitch = m_params[1];
        *roll = m_params[2];
        return;
    }
    updateMatrix();
    if (math::abs(m_matrix.m[2][1]) > 0.995) {
        Vec3 forward = m_matrix.row(2);
        forward.normalize();
        m_matrix.setRow(2, forward);
    }
    m_matrix.toYawPitchRoll(yaw, pitch, roll);
}

// MA 0x001f57d0 Transform::GetPosDir
void Transform::getDirectionUp(Vec3* dir, Vec3* up) {
    if ((m_flags & kDirectionUp) == 0) {
        updateMatrix();
        m_params[0] = m_matrix.m[2][0];
        m_params[1] = m_matrix.m[2][1];
        m_params[2] = m_matrix.m[2][2];
        m_params[4] = m_matrix.m[1][1];
        m_params[3] = m_matrix.m[1][0];
        m_params[5] = m_matrix.m[1][2];
        *dir = {m_params[0], m_params[1], m_params[2]};
        *up = {m_params[3], m_params[4], m_params[5]};
        m_flags = kDirectionUp;
        return;
    }
    *dir = {m_params[0], m_params[1], m_params[2]};
    *up = {m_params[3], m_params[4], m_params[5]};
}

} // namespace ma
