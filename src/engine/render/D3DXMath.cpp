#include "engine/render/D3DXMath.h"

#include "core/Scalar.h"
#include "core/X87.h"

namespace ma::engine {

// MA 0x00276c5d D3DXMatrixPerspectiveFovLH
Mat44 d3dxMatrixPerspectiveFovLH(float fovY, float aspect, float zn, float zf) {
    const float half = static_cast<float>(static_cast<X87>(fovY) * 0.5f);
    float s = 0.0f;
    float c = 0.0f;
    math::sinCos(half, &s, &c); // FSINCOS, both stored as floats
    const X87 yScale = static_cast<X87>(c) / s;
    Mat44 m;
    m.m[0][0] = static_cast<float>(yScale / aspect);
    m.m[0][1] = 0.0f;
    m.m[0][2] = 0.0f;
    m.m[0][3] = 0.0f;
    m.m[1][0] = 0.0f;
    m.m[1][1] = static_cast<float>(yScale);
    m.m[1][2] = 0.0f;
    m.m[1][3] = 0.0f;
    m.m[2][0] = 0.0f;
    m.m[2][1] = 0.0f;
    const X87 q = static_cast<X87>(zf) / (static_cast<X87>(zf) - zn);
    m.m[2][2] = static_cast<float>(q); // FST: q itself goes on
    m.m[2][3] = 1.0f;
    m.m[3][0] = 0.0f;
    m.m[3][1] = 0.0f;
    m.m[3][2] = static_cast<float>(-(q * zn));
    m.m[3][3] = 0.0f;
    return m;
}

// MA 0x00276cf1 D3DXMatrixOrthoLH
Mat44 d3dxMatrixOrthoLH(float w, float h, float zn, float zf) {
    Mat44 m;
    m.m[0][0] = static_cast<float>(2.0 / static_cast<X87>(w));
    m.m[0][1] = 0.0f;
    m.m[0][2] = 0.0f;
    m.m[0][3] = 0.0f;
    m.m[1][0] = 0.0f;
    m.m[1][1] = static_cast<float>(2.0 / static_cast<X87>(h));
    m.m[1][2] = 0.0f;
    m.m[1][3] = 0.0f;
    m.m[2][0] = 0.0f;
    m.m[2][1] = 0.0f;
    const X87 q = 1.0 / (static_cast<X87>(zf) - zn);
    m.m[2][2] = static_cast<float>(q);
    m.m[2][3] = 0.0f;
    m.m[3][0] = 0.0f;
    m.m[3][1] = 0.0f;
    m.m[3][2] = static_cast<float>(-(q * zn));
    m.m[3][3] = 1.0f;
    return m;
}

} // namespace ma::engine
