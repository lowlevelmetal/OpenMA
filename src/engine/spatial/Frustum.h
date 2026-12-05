#pragma once

// The view frustum the cameras build (mgD3DCamera, E03) and the scene culls
// with: six planes with outward normals (scene map section 5.2). The tests
// here are the engine math library's (MA 0x001f9440-0x001f95a8, 0x0021ed50).
// The parity record is docs/parity/E18-spatial.md.

#include "core/Geometry.h"
#include "core/Vector.h"
#include "engine/spatial/Sphere.h"

#include <array>
#include <vector>

namespace ma::engine {

// How a sphere lies against a plane or the frustum.
enum class Containment : int {
    Outside = 0,
    Intersects = 1,
    Inside = 2,
};

struct Frustum {
    // +0x00..+0x0b: not read by the spatial code (the camera's own fields).
    // Six planes of 0x1c bytes from +0x0c: near (+0x0c), far (+0x28) and the
    // four sides (+0x44, +0x60, +0x7c, +0x98) in the camera's order. Normals
    // point out of the frustum.
    std::array<Plane, 6> planes; // +0x0c

    // MA 0x0021ed50 Frustum::GetCornerPoints: appends the eight corners to
    // `out`: the four edge lines where adjacent side planes meet (planes
    // 4 & 2, 2 & 5, 5 & 3, 3 & 4, MA 0x001f8d40) cut by the near plane, then
    // the same lines cut by the far plane (MA 0x001f9080, Ray::PointAt). The
    // original ignores both tests' results; a line or cut that fails keeps the
    // previous value (OpenMA starts from zero where the original read
    // uninitialised stack).
    void cornerPoints(std::vector<Vec3>& out) const;
};

// MA 0x001f9440 Frustum::ClassifySpherePlane: dist = ((nz cz + ny cy) +
// nx cx) + d unrounded; dist > r is Outside, dist > -r Intersects, else (and
// for a NaN) Inside.
Containment classifySpherePlane(const Sphere& sphere, const Plane& plane);

// MA 0x001f9490 Frustum::ClassifySphere: the planes in order; the first that
// has the sphere outside ends the test (Outside) and counts one in its cull
// counter. Intersects when any of the first five planes cuts it, else Inside:
// the original drops the last plane's (planes[5]) Intersects, so a sphere
// only that plane cuts is Inside (kept).
Containment classifySphere(const Sphere& sphere, const Frustum& frustum);

// The per-plane cull counters ClassifySphere bumps (MA 0x4f7fe0 for the near
// plane, 0x4f7fdc, 0x4f7fd8, 0x4f7fd4, 0x4f7fd0, 0x4f7fcc for the others). A
// debug statistic: nothing in the game reads them.
std::array<int, 6>& frustumCullCounters();

} // namespace ma::engine
