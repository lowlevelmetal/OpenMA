#include "engine/sprite/ProcShape.h"

#include "core/Scalar.h"
#include "core/X87.h"

namespace ma::engine {

namespace {

// The angle every shape turns u into: u * 2 pi (0x002eba00), stored as the
// float argument of Math::SinCos.
void sinCosOfTurn(float u, float* s, float* c) {
    math::sinCos(static_cast<float>(static_cast<X87>(u) * math::kTwoPiF), s, c);
}

float f(X87 v) {
    return static_cast<float>(v);
}

} // namespace

// MA 0x0004afc0
bool ProcShapeCylinder::samplePosition(float u, float v, Vec3* out) const {
    float s = 0.0f;
    float c = 0.0f;
    sinCosOfTurn(u, &s, &c);
    // x: the product enters the sum unrounded; y and z are stored first.
    const X87 x = static_cast<X87>(m_scale.x) * s;
    const float y = f(-static_cast<X87>(c) * m_scale.y);
    const float z = f(static_cast<X87>(m_scale.z) * v);
    out->x = f(x + m_center.x);
    out->y = f(static_cast<X87>(y) + m_center.y);
    out->z = f(static_cast<X87>(z) + m_center.z);
    return true;
}

// MA 0x0004b060
bool ProcShapeCylinder::sampleNormal(float u, float /*v*/, Vec3* out) const {
    float s = 0.0f;
    float c = 0.0f;
    sinCosOfTurn(u, &s, &c);
    out->x = f(static_cast<X87>(m_scale.x) * s);
    out->y = f(-static_cast<X87>(c) * m_scale.y);
    out->z = f(static_cast<X87>(m_scale.z) * 0.0f); // 0x002e83ac
    out->normalize();
    return true;
}

// MA 0x0004b190 ProcShapeDisc::SamplePosition
bool ProcShapeDisc::samplePosition(float u, float v, Vec3* out) const {
    float s = 0.0f;
    float c = 0.0f;
    sinCosOfTurn(u, &s, &c);
    const X87 sv = static_cast<X87>(s) * v;
    const X87 cv = -(static_cast<X87>(c) * v);
    // x is stored before the centre is added; y enters the sum unrounded.
    const float x = f(static_cast<X87>(m_radiusX) * sv);
    const X87 y = cv * m_radiusY;
    out->x = f(static_cast<X87>(x) + m_center.x);
    out->y = f(y + m_center.y);
    out->z = m_center.z;
    return true;
}

// MA 0x0004b0e0
bool ProcShapeDisc::sampleNormal(float /*u*/, float /*v*/, Vec3* out) const {
    *out = {0.0f, 0.0f, -1.0f};
    return true;
}

// MA 0x0004b2b0 ProcShapeCone::SamplePosition
bool ProcShapeCone::samplePosition(float u, float v, Vec3* out) const {
    float s = 0.0f;
    float c = 0.0f;
    sinCosOfTurn(u, &s, &c);
    const X87 rest = 1.0 - static_cast<X87>(v); // 0x002e8dc0 (1.0f) - v
    const X87 x = static_cast<X87>(s) * rest * m_scale.x;
    const float ring = f(-(rest * c));
    const X87 y = static_cast<X87>(ring) * m_scale.y;
    const float z = f(static_cast<X87>(m_scale.z) * v);
    out->x = f(x + m_center.x);
    out->y = f(y + m_center.y);
    out->z = f(static_cast<X87>(z) + m_center.z);
    return true;
}

// MA 0x0004b360 ProcShapeCone::SampleDirection
bool ProcShapeCone::sampleNormal(float u, float v, Vec3* out) const {
    float s = 0.0f;
    float c = 0.0f;
    sinCosOfTurn(u, &s, &c);
    const X87 rest = 1.0 - static_cast<X87>(v);
    const X87 a = static_cast<X87>(s) * rest;
    const X87 b = -(rest * c);
    out->x = f(a);
    out->y = f(b);
    // The ring's radius, from the unrounded components; the stored z is
    // replaced by the unrounded length times scale.z.
    const X87 length = math::sqrtClamped(f(b * b + a * a));
    out->x = f(static_cast<X87>(m_scale.x) * out->x);
    out->y = f(static_cast<X87>(m_scale.y) * out->y);
    out->z = f(length * m_scale.z);
    out->normalize();
    return true;
}

// MA 0x0004b490 ProcShapeSphere::SamplePosition
bool ProcShapeSphere::samplePosition(float u, float v, Vec3* out) const {
    float su = 0.0f;
    float cu = 0.0f;
    sinCosOfTurn(u, &su, &cu);
    float sv = 0.0f;
    float cv = 0.0f;
    math::sinCos(static_cast<float>(static_cast<X87>(v) * math::kPiF), &sv, &cv); // 0x002eba48
    out->x = f(static_cast<X87>(sv) * su * m_scale.x);
    out->y = f(static_cast<X87>(cv) * m_scale.y);
    out->z = f(-(static_cast<X87>(sv) * cu) * m_scale.z);
    return true;
}

// MA 0x0004b520 ProcShapeSphere::SampleDirection: the point, normalized.
bool ProcShapeSphere::sampleNormal(float u, float v, Vec3* out) const {
    ProcShapeSphere::samplePosition(u, v, out);
    out->normalize();
    return true;
}

} // namespace ma::engine
