#include "engine/spatial/Frustum.h"

#include "core/X87.h"
#include "engine/spatial/Intersect.h"

namespace ma::engine {

namespace {

constexpr X87 mul(float a, float b) {
    return static_cast<X87>(a) * b;
}

} // namespace

std::array<int, 6>& frustumCullCounters() {
    static std::array<int, 6> counters{};
    return counters;
}

// MA 0x001f9440 Frustum::ClassifySpherePlane
Containment classifySpherePlane(const Sphere& sphere, const Plane& plane) {
    const X87 dist = ((mul(plane.normal.z, sphere.center.z) + mul(plane.normal.y, sphere.center.y)) +
                      mul(plane.normal.x, sphere.center.x)) +
                     plane.d;
    if (dist > sphere.radius)
        return Containment::Outside;
    if (dist > -static_cast<X87>(sphere.radius))
        return Containment::Intersects;
    return Containment::Inside;
}

// MA 0x001f9490 Frustum::ClassifySphere
Containment classifySphere(const Sphere& sphere, const Frustum& frustum) {
    // The original tests the near plane inline with the same sum as
    // ClassifySpherePlane, then calls it for the other five. It ORs the
    // results (1 Intersects, 2 Inside) of the first five planes only: the
    // last plane's result is tested for Outside and then dropped, so a
    // sphere that only planes[5] cuts comes back Inside.
    bool cut = false;
    for (std::size_t i = 0; i < frustum.planes.size(); ++i) {
        const Containment c = classifySpherePlane(sphere, frustum.planes[i]);
        if (c == Containment::Outside) {
            ++frustumCullCounters()[i];
            return Containment::Outside;
        }
        if (i + 1 < frustum.planes.size())
            cut = cut || c == Containment::Intersects;
    }
    return cut ? Containment::Intersects : Containment::Inside;
}

// MA 0x0021ed50 Frustum::GetCornerPoints
void Frustum::cornerPoints(std::vector<Vec3>& out) const {
    const Plane& nearPlane = planes[0];
    const Plane& farPlane = planes[1];
    std::array<Ray, 4> edges{};
    planePlaneIntersection(planes[4], planes[2], edges[0]);
    planePlaneIntersection(planes[2], planes[5], edges[1]);
    planePlaneIntersection(planes[5], planes[3], edges[2]);
    planePlaneIntersection(planes[3], planes[4], edges[3]);
    float t = 0.0f; // one local for both loops, as in the original
    for (const Ray& edge : edges) {
        rayPlane(edge, nearPlane, &t);
        out.push_back(edge.pointAt(t));
    }
    for (const Ray& edge : edges) {
        rayPlane(edge, farPlane, &t);
        out.push_back(edge.pointAt(t));
    }
}

} // namespace ma::engine
