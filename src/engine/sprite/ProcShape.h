#pragma once

// The procedural surfaces the debug geometry is built from (vtable 0x2eba30
// and four subclasses, 3 slots each): a shape maps a parameter pair (u, v) in
// [0, 1] to a point on it (slot 1) and to its surface normal there (slot 2),
// and the render helper samples it on a grid into a mesh (RenderHelper.h).
// u runs once around (u * 2 pi, sin and cos from Math::SinCos); v runs along
// the shape. The plan's names for the cylinder's slots (ProcShapeCircle) were
// guesses: the class at 0x2eba3c is a cylinder.
//
// Every slot returns true. The arithmetic is the original's x87 sequence
// (read in assembly): some products enter a sum unrounded, others after a
// store to float (see the .cpp).

#include "core/Vector.h"

namespace ma::engine {

class ProcShape {
public:
    // MA 0x0004b400 ProcShape::ProcShape
    ProcShape() = default;
    // slot 0: MA 0x0004af50 (the base's deleting destructor), MA 0x0004b470
    // (the subclasses').
    virtual ~ProcShape() = default;
    ProcShape(const ProcShape&) = delete;
    ProcShape& operator=(const ProcShape&) = delete;

    // slot 1 (+0x04): the point at (u, v).
    virtual bool samplePosition(float u, float v, Vec3* out) const = 0;
    // slot 2 (+0x08): the surface normal at (u, v).
    virtual bool sampleNormal(float u, float v, Vec3* out) const = 0;
};

// What the cylinder and the cone share: a scale (+0x04) and a centre (+0x10).
class ProcShapeScaled : public ProcShape {
public:
    // MA 0x0004b220 (named ProcShapeCone::SetScale; the cylinder's too).
    void setScale(const float& x, const float& y, const float& z) { m_scale = {x, y, z}; }
    // MA 0x0004b240 (named ProcShapeCone::SetCenter; the cylinder's too).
    void setCenter(const Vec3& center) { m_center = center; }
    const Vec3& scale() const { return m_scale; }
    const Vec3& center() const { return m_center; }

protected:
    Vec3 m_scale{1.0f, 1.0f, 1.0f}; // +0x04
    Vec3 m_center{};                // +0x10
};

// vtable 0x2eba3c (0x1c bytes): a tube round the z axis from z 0 (v 0) to
// z scale.z (v 1), radius scale.x by scale.y.
class ProcShapeCylinder : public ProcShapeScaled {
public:
    // MA 0x0004af70: scale 1, centre 0.
    ProcShapeCylinder() = default;
    // slot 1 MA 0x0004afc0: (sx sin, -cos sy, sz v) + centre.
    bool samplePosition(float u, float v, Vec3* out) const override;
    // slot 2 MA 0x0004b060 (named ProcShapeCircle::SamplePosition):
    // (sx sin, -cos sy, sz 0) normalized.
    bool sampleNormal(float u, float v, Vec3* out) const override;
};

// vtable 0x2eba4c (0x18 bytes): a flat disc in the plane z = centre.z,
// radius v, radii scale x and y.
class ProcShapeDisc : public ProcShape {
public:
    // MA 0x0004b140 ProcShapeDisc::ProcShapeDisc: radii 1, centre 0.
    ProcShapeDisc() = default;
    // MA 0x0004b100 (named ProcShapeCircle::SetRadii)
    void setRadii(float x, float y) {
        m_radiusX = x;
        m_radiusY = y;
    }
    // MA 0x0004b120 ProcShapeDisc::SetCenter
    void setCenter(const Vec3& center) { m_center = center; }
    // slot 1 MA 0x0004b190 ProcShapeDisc::SamplePosition
    bool samplePosition(float u, float v, Vec3* out) const override;
    // slot 2 MA 0x0004b0e0 (named ProcShapeCircle::SampleDirection): (0, 0, -1).
    bool sampleNormal(float u, float v, Vec3* out) const override;

private:
    float m_radiusX = 1.0f; // +0x04
    float m_radiusY = 1.0f; // +0x08
    Vec3 m_center{};        // +0x0c
};

// vtable 0x2eba58 (0x1c bytes): a cone round the z axis, its base (v 0) of
// radius scale x by y, its apex at z scale.z (v 1).
class ProcShapeCone : public ProcShapeScaled {
public:
    // MA 0x0004b260 ProcShapeCone::ProcShapeCone: scale 1, centre 0.
    ProcShapeCone() = default;
    // slot 1 MA 0x0004b2b0 ProcShapeCone::SamplePosition
    bool samplePosition(float u, float v, Vec3* out) const override;
    // slot 2 MA 0x0004b360 ProcShapeCone::SampleDirection
    bool sampleNormal(float u, float v, Vec3* out) const override;
};

// vtable 0x2eba64 (0x10 bytes): an ellipsoid round the origin, v from the
// pole at +y (v 0) to -y (v 1).
class ProcShapeSphere : public ProcShape {
public:
    // MA 0x0004b430 ProcShapeSphere::ProcShapeSphere: scale 1.
    ProcShapeSphere() = default;
    // MA 0x0004b410 ProcShapeSphere::SetScale
    void setScale(const Vec3& scale) { m_scale = scale; }
    // slot 1 MA 0x0004b490 ProcShapeSphere::SamplePosition
    bool samplePosition(float u, float v, Vec3* out) const override;
    // slot 2 MA 0x0004b520 ProcShapeSphere::SampleDirection
    bool sampleNormal(float u, float v, Vec3* out) const override;

private:
    Vec3 m_scale{1.0f, 1.0f, 1.0f}; // +0x04
};

} // namespace ma::engine
