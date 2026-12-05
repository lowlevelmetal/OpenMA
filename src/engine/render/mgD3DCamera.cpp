#include "engine/render/mgD3DCamera.h"

#include "core/Scalar.h"
#include "core/X87.h"
#include "engine/render/D3D.h"
#include "engine/render/D3DXMath.h"
#include "engine/render/RenderTargetStack.h"
#include "engine/render/mgD3DDevice.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgTexture.h"
#include "xgfx/Device.h"
#include "xgfx/XboxD3D.h"

namespace ma::engine {

namespace {

constexpr float kHalfDegreeToRadians = 0.008726646f;     // MA 0x2ea0d4 (pi / 360)
constexpr float kHalfDegreeToRadiansNeg = -0.008726646f; // MA 0x2ea0d8
constexpr float kDegreesToRadians = 0.017453292f;        // MA 0x2ea128 (pi / 180)

// The view matrix with its translation row replaced by (0, 0, 0, 1): the
// first function-local static matrix of the frustum and ray builders (each
// built once into an identity, then overwritten on every call; the port uses
// locals, which nothing can tell apart).
Mat44 rotationOnly(const Mat44& view) {
    Mat44 r = view;
    r.m[3][0] = 0.0f;
    r.m[3][1] = 0.0f;
    r.m[3][2] = 0.0f;
    r.m[3][3] = 1.0f;
    return r;
}

// One side plane of BuildFrustumPerspective: `v` turned by `angle` about Y
// (x' = z s + x c, z' = z c - s x), or about X (y' = y c - z s, z' = y s + z
// c), into world space, through the camera's position.
void sidePlaneY(Plane& plane, Vec3 v, float angle, const Mat44& toWorld, const Vec3& position) {
    float s = 0.0f;
    float c = 0.0f;
    math::sinCos(angle, &s, &c);
    const X87 x = static_cast<X87>(v.z) * s + static_cast<X87>(v.x) * c;
    const X87 z = static_cast<X87>(v.z) * c - static_cast<X87>(s) * v.x;
    v.x = static_cast<float>(x);
    v.z = static_cast<float>(z);
    toWorld.transformPointInPlace(v);
    plane.set(position, v);
}

void sidePlaneX(Plane& plane, Vec3 v, float angle, const Mat44& toWorld, const Vec3& position) {
    float s = 0.0f;
    float c = 0.0f;
    math::sinCos(angle, &s, &c);
    const X87 z = static_cast<X87>(v.y) * s + static_cast<X87>(v.z) * c;
    const X87 y = static_cast<X87>(v.y) * c - static_cast<X87>(v.z) * s;
    v.y = static_cast<float>(y);
    v.z = static_cast<float>(z);
    toWorld.transformPointInPlace(v);
    plane.set(position, v);
}

// The near and far planes of both builders: the point (0, 0, d) and the
// normal (0, 0, nz) into world space, the point moved by the camera's
// position (each component a float sum).
void depthPlane(Plane& plane, float d, float nz, const Mat44& toWorld, const Vec3& position) {
    Vec3 p{0.0f, 0.0f, d};
    Vec3 n{0.0f, 0.0f, nz};
    toWorld.transformPointInPlace(p);
    p.x = static_cast<float>(static_cast<X87>(p.x) + position.x);
    p.y = static_cast<float>(static_cast<X87>(p.y) + position.y);
    p.z = static_cast<float>(static_cast<X87>(p.z) + position.z);
    toWorld.transformPointInPlace(n);
    plane.set(p, n);
}

// One side plane of BuildFrustumOrtho: the normal and the point (both in
// camera space) into world space, the point moved by the camera's position.
void orthoSidePlane(Plane& plane, Vec3 n, Vec3 p, const Mat44& toWorld, const Vec3& position) {
    toWorld.transformPointInPlace(n);
    toWorld.transformPointInPlace(p);
    p.x = static_cast<float>(static_cast<X87>(p.x) + position.x);
    p.y = static_cast<float>(static_cast<X87>(p.y) + position.y);
    p.z = static_cast<float>(static_cast<X87>(p.z) + position.z);
    plane.set(p, n);
}

} // namespace

// MA 0x00038fd0 mgD3DCamera::mgD3DCamera
mgD3DCamera::mgD3DCamera(xgfx::Device* device) : m_device(device) {
    m_transform.setIdentityEuler();
}

// MA 0x000392f0
bool mgD3DCamera::setPosition(const Vec3& position) {
    m_position = position;
    return apply();
}

// MA 0x00039320 mgD3DCamera::SetTransform
bool mgD3DCamera::setTransform(const Transform& transform) {
    if (&transform != &m_transform)
        m_transform = transform;
    return apply();
}

// MA 0x00039370
bool mgD3DCamera::setProjection(float zNear, float zFar, float fovOrWidth, bool ortho) {
    m_near = zNear;
    m_far = zFar;
    m_ortho = ortho;
    if (!ortho)
        m_fov = fovOrWidth;
    else
        m_orthoWidth = fovOrWidth;
    return apply();
}

// MA 0x000393c0
bool mgD3DCamera::setViewport(const ViewportRect& viewport) {
    m_viewport = viewport;
    return apply();
}

// MA 0x00037b40
void mgD3DCamera::projection(float* zNear, float* zFar, float* fov) const {
    *zNear = m_near;
    *zFar = m_far;
    *fov = m_fov;
}

// MA 0x000392e0 mgD3DCamera::SetActive
bool mgD3DCamera::setActive(bool active) {
    m_active = active;
    return apply();
}

// MA 0x00039360 (slot 3), MA 0x000390f0 mgD3DCamera::Apply
bool mgD3DCamera::apply() {
    if (!m_active)
        return true;
    Mat44 view = buildRotationMatrix(m_transform);
    buildViewMatrix(m_position, m_transform, view);
    if (xgfx::Device* d3d = d3dDevice())
        d3d->SetTransform(xgfx::D3DTS_VIEW, view);
    const X87 aspectX87 = static_cast<X87>(m_viewport.width) / static_cast<X87>(m_viewport.height);
    m_view = view;
    Mat44 projection = Mat44::identity();
    const float aspect = static_cast<float>(aspectX87);
    const X87 inverseAspect = 1.0 / static_cast<X87>(aspect);
    const float scaledFov = static_cast<float>(inverseAspect * m_fov);
    if (m_ortho) {
        const float height = static_cast<float>(inverseAspect * m_orthoWidth);
        projection = d3dxMatrixOrthoLH(m_orthoWidth, height, m_near, m_far);
    } else {
        const float fovY = static_cast<float>(static_cast<X87>(scaledFov) * kDegreesToRadians);
        projection = d3dxMatrixPerspectiveFovLH(fovY, aspect, m_near, m_far);
    }
    if (xgfx::Device* d3d = d3dDevice())
        d3d->SetTransform(xgfx::D3DTS_PROJECTION, projection);
    m_projection = projection;
    m_viewProjection = m_view * m_projection;
    ViewportRect rect;
    viewportRect(&rect);
    xgfx::D3DVIEWPORT8 vp;
    vp.X = static_cast<std::uint32_t>(rect.x);
    vp.Y = static_cast<std::uint32_t>(rect.y);
    vp.Width = static_cast<std::uint32_t>(rect.width);
    vp.Height = static_cast<std::uint32_t>(rect.height);
    vp.MinZ = 0.0f;
    vp.MaxZ = 1.0f;
    if (xgfx::Device* d3d = d3dDevice())
        d3d->SetViewport(vp);
    if (m_ortho) {
        buildFrustumOrtho();
        return true;
    }
    buildFrustumPerspective();
    return true;
}

// MA 0x00037d80 mgD3DCamera::GetViewportRect
void mgD3DCamera::viewportRect(ViewportRect* out) const {
    mgD3DRenderer* renderer = mgD3DRenderer::instance();
    RenderTargetStack* stack = renderer->renderTargets();
    mgTexture* target = nullptr;
    // OpenMA: the stack is null before Init (the original's renderer always
    // has one when a camera exists).
    if (stack == nullptr || !stack->top(&target) || !stack->topScalesViewport()) {
        // A target that does not ask for scaling keeps the reference top()
        // took: the original leaks it here too.
        *out = m_viewport;
        return;
    }
    std::int32_t targetWidth = 0;
    std::int32_t targetHeight = 0;
    target->getSize(&targetWidth, &targetHeight);
    DisplaySettings settings;
    renderer->getDisplaySettings(&settings);
    // FILD, plus 2^32 when the display size is negative (unsigned).
    auto asUnsigned = [](std::int32_t v) {
        X87 x = static_cast<X87>(v);
        if (v < 0)
            x += 4294967296.0;
        return x;
    };
    const X87 scaleX = static_cast<X87>(targetWidth) / asUnsigned(settings.width);
    const float scaleY = static_cast<float>(static_cast<X87>(targetHeight) / asUnsigned(settings.height));
    out->x = ftol32(static_cast<X87>(m_viewport.x) * scaleX);
    out->y = ftol32(static_cast<X87>(m_viewport.y) * scaleY);
    out->width = ftol32(static_cast<X87>(m_viewport.width) * scaleX);
    out->height = ftol32(static_cast<X87>(m_viewport.height) * scaleY);
    target->release();
}

// MA 0x00037e90 BuildRotationMatrix
Mat44 buildRotationMatrix(Transform& transform) {
    Mat44 m = transform.matrix(); // UpdateMatrix when dirty, then the matrix
    std::swap(m.m[0][1], m.m[1][0]);
    std::swap(m.m[0][2], m.m[2][0]);
    std::swap(m.m[1][2], m.m[2][1]);
    return m;
}

// MA 0x00038050 BuildViewMatrix
void buildViewMatrix(const Vec3& position, Transform& transform, Mat44& out) {
    const Mat44& m = transform.matrix();
    Vec3 r0 = m.row(0);
    Vec3 r1 = m.row(1);
    Vec3 r2 = m.row(2);
    r2.normalize();
    r1.normalize();
    r0.normalize();
    out.m[0][0] = r0.x;
    out.m[1][0] = r0.y;
    out.m[2][0] = r0.z;
    out.m[0][1] = r1.x;
    out.m[1][1] = r1.y;
    out.m[2][1] = r1.z;
    out.m[0][2] = r2.x;
    out.m[1][2] = r2.y;
    out.m[2][2] = r2.z;
    auto translation = [&](const Vec3& r) {
        const X87 sum = (static_cast<X87>(r.x) * position.x + static_cast<X87>(r.z) * position.z) +
                        static_cast<X87>(r.y) * position.y;
        return static_cast<float>(-sum);
    };
    out.m[3][0] = translation(r0);
    out.m[3][1] = translation(r1);
    out.m[3][2] = translation(r2);
    out.m[1][3] = 0.0f;
    out.m[0][3] = 0.0f;
    out.m[3][3] = 1.0f;
}

// MA 0x000381b0 mgD3DCamera::BuildFrustumPerspective
void mgD3DCamera::buildFrustumPerspective() {
    const float aspect =
        static_cast<float>(static_cast<X87>(m_viewport.width) / static_cast<X87>(m_viewport.height));
    Mat44 toWorld;
    toWorld.setTranspose(rotationOnly(m_view));
    m_frustumOrigin = m_position;
    auto& planes = m_frustum.planes;
    sidePlaneY(planes[2], {-1.0f, 0.0f, 0.0f},
               static_cast<float>(static_cast<X87>(m_fov) * kHalfDegreeToRadiansNeg), toWorld, m_position);
    sidePlaneY(planes[3], {1.0f, 0.0f, 0.0f},
               static_cast<float>(static_cast<X87>(m_fov) * kHalfDegreeToRadians), toWorld, m_position);
    const float inverseAspect = static_cast<float>(1.0 / static_cast<X87>(aspect));
    sidePlaneX(planes[4], {0.0f, 1.0f, 0.0f},
               static_cast<float>(static_cast<X87>(inverseAspect) * m_fov * kHalfDegreeToRadiansNeg), toWorld,
               m_position);
    sidePlaneX(planes[5], {0.0f, -1.0f, 0.0f},
               static_cast<float>(static_cast<X87>(inverseAspect) * m_fov * kHalfDegreeToRadians), toWorld,
               m_position);
    depthPlane(planes[0], m_near, -1.0f, toWorld, m_position);
    depthPlane(planes[1], m_far, 1.0f, toWorld, m_position);
}

// MA 0x00038650 mgD3DCamera::BuildFrustumOrtho. The top and bottom planes
// are half the width away too (the frustum is square), as in the original.
void mgD3DCamera::buildFrustumOrtho() {
    Mat44 toWorld;
    toWorld.setTranspose(rotationOnly(m_view));
    m_frustumOrigin = m_position;
    auto& planes = m_frustum.planes;
    const float minusHalf = static_cast<float>(static_cast<X87>(m_orthoWidth) * -0.5f); // MA 0x2ea0dc
    const float plusHalf = static_cast<float>(static_cast<X87>(m_orthoWidth) * 0.5f);   // MA 0x2e9e64
    orthoSidePlane(planes[2], {-1.0f, 0.0f, 0.0f}, {minusHalf, 0.0f, 0.0f}, toWorld, m_position);
    orthoSidePlane(planes[3], {1.0f, 0.0f, 0.0f}, {plusHalf, 0.0f, 0.0f}, toWorld, m_position);
    orthoSidePlane(planes[4], {0.0f, 1.0f, 0.0f}, {0.0f, plusHalf, 0.0f}, toWorld, m_position);
    orthoSidePlane(planes[5], {0.0f, -1.0f, 0.0f}, {0.0f, minusHalf, 0.0f}, toWorld, m_position);
    depthPlane(planes[0], m_near, -1.0f, toWorld, m_position);
    depthPlane(planes[1], m_far, 1.0f, toWorld, m_position);
}

// MA 0x000392c0
bool mgD3DCamera::screenToRay(float x, float y, Ray* out) {
    if (!m_ortho)
        return screenToRayPerspective(x, y, out);
    return screenToRayOrtho(x, y, out);
}

namespace {

// The bounds test of both ray builders: false when the point is left of or
// above the viewport, or right of or below its far edge (integer sums); a
// NaN passes.
bool insideViewport(const ViewportRect& v, float x, float y) {
    if (static_cast<X87>(v.x) > x)
        return false;
    if (static_cast<X87>(v.x + v.width) < x)
        return false;
    if (static_cast<X87>(v.y) > y)
        return false;
    if (static_cast<X87>(v.y + v.height) < y)
        return false;
    return true;
}

// The point's normalized device coordinates, as both ray builders compute
// them: the x centre stays unrounded, the y centre is rounded to float first.
void deviceCoordinates(const ViewportRect& v, float x, float y, float* nx, float* ny) {
    const X87 halfWidth = static_cast<X87>(v.width) * 0.5f;
    const X87 halfHeight = static_cast<X87>(v.height) * 0.5f;
    const X87 centreX = static_cast<X87>(v.x) + halfWidth;
    const float centreY = static_cast<float>(static_cast<X87>(v.y) + halfHeight);
    *nx = static_cast<float>((static_cast<X87>(x) - centreX) / halfWidth);
    *ny = static_cast<float>(-((static_cast<X87>(y) - centreY) / halfHeight));
}

} // namespace

// MA 0x00038dc0: from the camera's position towards the point (x, y, near)
// unprojected through the inverse of the rotation-only view times the
// projection, normalized.
bool mgD3DCamera::screenToRayPerspective(float x, float y, Ray* out) const {
    if (!insideViewport(m_viewport, x, y))
        return false;
    out->origin = m_position;
    Mat44 inverse = rotationOnly(m_view) * m_projection;
    inverse.invert();
    Vec3 p;
    p.z = m_near;
    deviceCoordinates(m_viewport, x, y, &p.x, &p.y);
    inverse.transformPointInPlace(p);
    p.normalize();
    out->dir = p;
    return true;
}

// MA 0x00038b30: the points (x, y, 0) and (x, y, 0.5) unprojected; the ray
// starts at the first plus the camera's position and runs along their
// difference, normalized.
bool mgD3DCamera::screenToRayOrtho(float x, float y, Ray* out) const {
    if (!insideViewport(m_viewport, x, y))
        return false;
    out->origin = m_position;
    Mat44 inverse = rotationOnly(m_view) * m_projection;
    inverse.invert();
    Vec3 a;
    deviceCoordinates(m_viewport, x, y, &a.x, &a.y);
    a.z = 0.0f;
    Vec3 b{a.x, a.y, 0.5f};
    inverse.transformPointInPlace(a);
    inverse.transformPointInPlace(b);
    out->origin.x = static_cast<float>(static_cast<X87>(a.x) + m_position.x);
    out->origin.y = static_cast<float>(static_cast<X87>(a.y) + m_position.y);
    out->origin.z = static_cast<float>(static_cast<X87>(a.z) + m_position.z);
    out->dir.x = static_cast<float>(static_cast<X87>(b.x) - a.x);
    out->dir.y = static_cast<float>(static_cast<X87>(b.y) - a.y);
    out->dir.z = static_cast<float>(static_cast<X87>(b.z) - a.z);
    out->dir.normalize();
    return true;
}

// MA 0x00037f10
bool mgD3DCamera::worldToScreen(const Vec3& point, Vec2* out) const {
    Vec4 v{point, 1.0f};
    v = m_view.transform(v);
    v = m_projection.transform(v);
    const X87 inverseW = 1.0 / static_cast<X87>(v.w);
    v.x = static_cast<float>(static_cast<X87>(v.x) * inverseW);
    v.y = static_cast<float>(static_cast<X87>(v.y) * inverseW);
    v.z = static_cast<float>(inverseW * v.z);
    if (static_cast<X87>(v.x) < -1.0 || static_cast<X87>(v.x) > 1.0)
        return false;
    if (static_cast<X87>(v.y) < -1.0 || static_cast<X87>(v.y) > 1.0)
        return false;
    if (static_cast<X87>(v.z) < 0.0 || static_cast<X87>(v.z) > 1.0)
        return false;
    const X87 halfWidth = static_cast<X87>(m_viewport.width) * 0.5f;
    const X87 halfHeight = static_cast<X87>(m_viewport.height) * 0.5f;
    const X87 left = static_cast<X87>(m_viewport.x) + halfWidth;
    const X87 top = static_cast<X87>(m_viewport.y) + halfHeight;
    out->x = static_cast<float>(left + halfWidth * v.x);
    out->y = static_cast<float>(top - halfHeight * v.y);
    return true;
}

} // namespace ma::engine
