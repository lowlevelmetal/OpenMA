#pragma once

// The renderer's cameras (render map 5; vtables map 7.2): the abstract camera
// (vtable 0x2ea088, 18 slots, all pure but the destructor) and mgD3DCamera
// (vtable 0x2ea0e0, 0x230 bytes), which the renderer makes (CreateCamera,
// MA 0x00035290) and the scene's camera nodes drive.
//
// A camera keeps a position, an orientation (a Transform), near and far
// planes, a horizontal field of view in degrees (or an orthographic width),
// a viewport in back-buffer pixels, and what Apply derives from them: the
// view, projection and view-projection matrices and the frustum the scene
// culls with. Apply runs on every change while the camera is the active one
// and sets the device's view and projection transforms and its viewport.
//
// Frame rate (PLAN 4.11): the camera keeps no history. The scene's camera
// nodes (unit E10) give it the matrix they draw with; what blends between
// game frames is theirs.

#include "core/Geometry.h"
#include "core/Matrix.h"
#include "core/Transform.h"
#include "core/Vector.h"
#include "engine/spatial/Frustum.h"

#include <cstdint>

namespace ma::xgfx {
class Device;
}

namespace ma::engine {

// A viewport in back-buffer pixels (four ints).
struct ViewportRect {
    std::int32_t x = 0;      // +0x0
    std::int32_t y = 0;      // +0x4
    std::int32_t width = 0;  // +0x8
    std::int32_t height = 0; // +0xc
};

// The abstract camera, vtable 0x2ea088.
class mgCamera {
public:
    // MA 0x00037af0 (the vtable), MA 0x00037b00 (the deleting destructor).
    mgCamera() = default;
    virtual ~mgCamera() = default; // slot 0
    mgCamera(const mgCamera&) = delete;
    mgCamera& operator=(const mgCamera&) = delete;

    virtual bool setPosition(const Vec3& position) = 0;                                    // slot 1
    virtual bool setTransform(const Transform& transform) = 0;                             // slot 2
    virtual bool apply() = 0;                                                              // slot 3
    virtual bool setProjection(float zNear, float zFar, float fovOrWidth, bool ortho) = 0; // slot 4
    virtual bool setViewport(const ViewportRect& viewport) = 0;                            // slot 5
    virtual void position(Vec3* out) const = 0;                                            // slot 6
    virtual void transform(Transform* out) const = 0;                                      // slot 7
    virtual void unusedSlot8(std::uint32_t value) = 0;                                     // slot 8
    virtual void projection(float* zNear, float* zFar, float* fov) const = 0;              // slot 9
    virtual void viewport(ViewportRect* out) const = 0;                                    // slot 10
    virtual const Frustum* frustum() const = 0;                                            // slot 11
    virtual bool isOrtho() const = 0;                                                      // slot 12
    virtual bool screenToRay(float x, float y, Ray* out) = 0;                              // slot 13
    virtual bool worldToScreen(const Vec3& point, Vec2* out) const = 0;                    // slot 14
    virtual const Mat44* viewMatrix() const = 0;                                           // slot 15
    virtual const Mat44* projectionMatrix() const = 0;                                     // slot 16
    virtual const Mat44* viewProjectionMatrix() const = 0;                                 // slot 17
};

class mgD3DCamera : public mgCamera {
public:
    // Defaults (MA 0x00038fd0).
    static constexpr float kDefaultNear = 1.0f;
    static constexpr float kDefaultFar = 200.0f;
    static constexpr float kDefaultFov = 64.0f; // degrees, horizontal

    // MA 0x00038fd0 mgD3DCamera::mgD3DCamera(device): inactive, at (0, 0, -5),
    // Transform::SetIdentityEuler, near 1, far 200, field of view 64,
    // perspective, the three matrices identity, +0x220..+0x227 zero.
    explicit mgD3DCamera(xgfx::Device* device);
    // slot 0 MA 0x000390d0 (the deleting destructor; the body is the base's
    // MA 0x00037af0)
    ~mgD3DCamera() override = default;

    // slot 1 MA 0x000392f0: the position, then Apply.
    bool setPosition(const Vec3& position) override;
    // slot 2 MA 0x00039320 mgD3DCamera::SetTransform: the orientation (the
    // original copies the parameters only, without the matrix, when the
    // source is dirty: the matrix is rebuilt before use either way), then
    // Apply.
    bool setTransform(const Transform& transform) override;
    // slot 3 MA 0x00039360, the tail call of MA 0x000390f0 mgD3DCamera::Apply
    // (when active): the view matrix (BuildRotationMatrix, then
    // BuildViewMatrix) to D3DTS_VIEW; aspect = width / height of the
    // viewport; the projection with the field of view made vertical
    // *linearly* (fovY = (1 / aspect) * fov * pi/180, each product rounded
    // to float) or orthographic (width by (1 / aspect) * width) to
    // D3DTS_PROJECTION; view * projection; the viewport scaled to the
    // current render target (GetViewportRect) with z 0..1; the frustum.
    // Returns true.
    bool apply() override;
    // slot 4 MA 0x00039370: near, far and the orthographic flag; the third
    // value is the width when orthographic, else the field of view; then
    // Apply.
    bool setProjection(float zNear, float zFar, float fovOrWidth, bool ortho) override;
    // slot 5 MA 0x000393c0: the viewport, then Apply.
    bool setViewport(const ViewportRect& viewport) override;
    // slot 6 MA 0x00037b20
    void position(Vec3* out) const override { *out = m_position; }
    // slot 7 MA 0x00037d50 (the Transform copy, as slot 2)
    void transform(Transform* out) const override { *out = m_transform; }
    // slot 8: the /OPT:ICF no-op `ret 4` (MA 0x00011b30).
    void unusedSlot8(std::uint32_t) override {}
    // slot 9 MA 0x00037b40
    void projection(float* zNear, float* zFar, float* fov) const override;
    // slot 10 MA 0x00037b70
    void viewport(ViewportRect* out) const override { *out = m_viewport; }
    // slot 11 MA 0x00037bb0: the frustum (+0xa4).
    const Frustum* frustum() const override { return &m_frustum; }
    // slot 12 MA 0x00037ba0
    bool isOrtho() const override { return m_ortho; }
    // slot 13 MA 0x000392c0: the ray through a back-buffer point,
    // perspective (MA 0x00038dc0) or orthographic (MA 0x00038b30); false
    // outside the viewport.
    bool screenToRay(float x, float y, Ray* out) override;
    // slot 14 MA 0x00037f10: the back-buffer position of a world point;
    // false when it is outside the view volume (x, y beyond [-1, 1] or z
    // beyond [0, 1] after the projection; a NaN passes).
    bool worldToScreen(const Vec3& point, Vec2* out) const override;
    // slots 15-17 MA 0x00037bc0, 0x00037bd0, 0x00037be0
    const Mat44* viewMatrix() const override { return &m_view; }
    const Mat44* projectionMatrix() const override { return &m_projection; }
    const Mat44* viewProjectionMatrix() const override { return &m_viewProjection; }

    // MA 0x000392e0 mgD3DCamera::SetActive: the flag, then Apply.
    bool setActive(bool active);
    bool active() const { return m_active; }

    // MA 0x00037d80 mgD3DCamera::GetViewportRect: the viewport, or, while a
    // render target that asks for it is pushed (its top flag), the viewport
    // scaled from the display size to the target's.
    void viewportRect(ViewportRect* out) const;
    // MA 0x000381b0 mgD3DCamera::BuildFrustumPerspective and MA 0x00038650
    // BuildFrustumOrtho: the frustum origin and its six planes.
    void buildFrustumPerspective();
    void buildFrustumOrtho();
    // MA 0x00038dc0 (perspective) and MA 0x00038b30 (orthographic).
    bool screenToRayPerspective(float x, float y, Ray* out) const;
    bool screenToRayOrtho(float x, float y, Ray* out) const;

    const Vec3& frustumOrigin() const { return m_frustumOrigin; }
    float nearPlane() const { return m_near; }
    float farPlane() const { return m_far; }
    float fieldOfView() const { return m_fov; }
    float orthoWidth() const { return m_orthoWidth; }
    xgfx::Device* device() const { return m_device; }
    // The fields at +0x220-+0x227, which only the constructor touches.
    std::uint32_t unknown220() const {
        return static_cast<std::uint32_t>(m_unknown220[0]) |
               (static_cast<std::uint32_t>(m_unknown220[1]) << 8) |
               (static_cast<std::uint32_t>(m_unknown220[2]) << 16) |
               (static_cast<std::uint32_t>(m_unknown220[3]) << 24);
    }
    std::uint32_t unknown224() const { return m_unknown224; }

private:
    xgfx::Device* m_device = nullptr;   // +0x004
    bool m_active = false;              // +0x008
    Vec3 m_position{0.0f, 0.0f, -5.0f}; // +0x00c
    Transform m_transform;              // +0x020 (0x60 bytes)
    float m_near = kDefaultNear;        // +0x080
    float m_far = kDefaultFar;          // +0x084
    float m_fov = kDefaultFov;          // +0x088 (degrees)
    bool m_ortho = false;               // +0x08c
    float m_orthoWidth = 0.0f;          // +0x090 (not set by the constructor; OpenMA starts it at 0)
    ViewportRect m_viewport;            // +0x094 (not set by the constructor; CreateCamera sets it)
    Vec3 m_frustumOrigin;               // +0x0a4
    Frustum m_frustum;                  // +0x0b0 (the planes; slot 11 returns +0xa4)
    Mat44 m_view;                       // +0x160
    Mat44 m_projection;                 // +0x1a0
    Mat44 m_viewProjection;             // +0x1e0
    std::uint8_t m_unknown220[4] = {};  // +0x220 (only cleared)
    std::uint32_t m_unknown224 = 0;     // +0x224 (only cleared)
};

// MA 0x00037e90 BuildRotationMatrix: the transform's matrix (rebuilt when
// dirty) with its 3x3 part transposed.
Mat44 buildRotationMatrix(Transform& transform);
// MA 0x00038050 BuildViewMatrix: rows 0-2 of the transform's matrix
// normalized (Vector3::Normalize, row 2 first), transposed into the 3x3
// part; row 3 = -(((r.x px + r.z pz) + r.y py)) for each row r; m03 = m13 =
// 0, m33 = 1 (m23 keeps what `out` held).
void buildViewMatrix(const Vec3& position, Transform& transform, Mat44& out);

} // namespace ma::engine
