// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#pragma once

#include "render/DisplaySettings.h"
#include "render/Types.h"

namespace ma::render {

// The Xbox frame buffer the original draws to is 640x480 (4:3); the user
// interface's virtual size is assumed to be the same until the front end's
// code confirms it (inferred).
inline constexpr float kOriginalWidth = 640.0f;
inline constexpr float kOriginalHeight = 480.0f;
inline constexpr float kOriginalAspect = kOriginalWidth / kOriginalHeight;

struct ProjectionParams {
    float fovY = 1.0f;   // vertical field of view, radians
    float aspect = 1.0f; // aspect ratio to build the projection with
};

// Fits a camera of the original to a viewport of another shape. The camera
// is given as Direct3D's projection takes it (D3DXMatrixPerspectiveFovLH):
// a vertical field of view, here the one the original uses on its 4:3
// screen (inferred: the camera code is not ported yet). Returns the
// vertical FOV and projection aspect to use for a viewport of
// `viewportAspect` (width / height):
//   HorPlus   - the vertical FOV is kept, wider screens see more at the
//               sides. With maxAspect > 0, screens wider than maxAspect are
//               cropped vertically instead (an ultrawide comfort limit).
//   VertMinus - the horizontal FOV of the 4:3 original is kept; wider
//               screens see less vertically.
//   Stretch   - the 4:3 image is stretched to the viewport.
//   Original  - the original's 4:3 projection; the caller draws into the
//               4:3 rectangle of the window (computeUiLayout's Fit
//               safeRect), with bars at the sides of a wider window.
// The original keeps a horizontal FOV in degrees and turns it into the
// vertical one linearly, fovY = (1 / aspect) * fov * 0.017453292 (MA
// 0x000390f0 mgD3DCamera::Apply; aspect = the viewport's), so `fovY4x3` is
// that value at 4:3: 48 degrees for mgD3DCamera's default 64, 36 for the 48
// of the game's cameras (0x001409f0 MACamera::MACamera and the retail data).
ProjectionParams computeProjection(float fovY4x3, float viewportAspect, FovMode mode, float maxAspect = 0.0f);

// Maps the 640x480 virtual UI space onto an output of arbitrary size.
struct UiLayout {
    float scaleX = 1.0f, scaleY = 1.0f;   // virtual units -> pixels
    float offsetX = 0.0f, offsetY = 0.0f; // pixel position of virtual (0,0)
    Rect safeRect;                        // the 640x480 area, in pixels
    // Virtual-space bounds of the whole output. With Fit on a 16:9 screen,
    // left < 0 and right > 640: HUD elements anchored to screen edges can be
    // placed at these coordinates instead of the 4:3 edges.
    float left = 0.0f, top = 0.0f, right = kOriginalWidth, bottom = kOriginalHeight;

    Vec2 toPixels(Vec2 v) const { return {offsetX + v.x * scaleX, offsetY + v.y * scaleY}; }
    Vec2 toVirtual(Vec2 p) const { return {(p.x - offsetX) / scaleX, (p.y - offsetY) / scaleY}; }
};

UiLayout computeUiLayout(Extent2D output, UiScaleMode mode, float virtualWidth = kOriginalWidth,
                         float virtualHeight = kOriginalHeight);

// Size of the 3D render target for an output size and render scale.
Extent2D scaledExtent(Extent2D output, float renderScale);

} // namespace ma::render
