#include "game/hud/EngageVolumes.h"

namespace ma::game {

namespace {
constexpr float kDegToRad = 0.017453292f; // MA 0x002ea128
} // namespace

// MA 0x0019ab10 EngageCone::Set
EngageCone& EngageCone::set(const Vec3& apexIn, const Vec3& axisIn, float lengthIn, float halfAngleIn) {
    apex = apexIn;
    axis = axisIn;
    length = lengthIn;
    halfAngle = halfAngleIn;
    const X87 wrapped = math::wrapDegrees180(halfAngleIn);
    halfAngle = static_cast<float>(wrapped);
    // The original takes Math::Abs of the wrapped angle and drops the answer.
    (void)math::abs(static_cast<float>(wrapped));
    (void)axis.normalize();
    // The x product is added unrounded; the y and z products are spilled as
    // floats first.
    const X87 len = length;
    const auto ty = static_cast<float>(len * axis.y);
    const auto tz = static_cast<float>(len * axis.z);
    end.x = static_cast<float>(len * axis.x + apex.x);
    end.y = static_cast<float>(static_cast<X87>(ty) + apex.y);
    end.z = static_cast<float>(static_cast<X87>(tz) + apex.z);
    lengthSquared = static_cast<float>(static_cast<X87>(length) * length);
    cosHalfAngle = static_cast<float>(math::cos(static_cast<float>(static_cast<X87>(halfAngle) * kDegToRad)));
    return *this;
}

// MA 0x0019ac00 EngageCone::Contains
bool EngageCone::contains(const Vec3& point, float* outCos) const {
    Vec3 d{static_cast<float>(static_cast<X87>(point.x) - apex.x),
           static_cast<float>(static_cast<X87>(point.y) - apex.y),
           static_cast<float>(static_cast<X87>(point.z) - apex.z)};
    const X87 distance = d.normalize();
    // The shipped test compares the distance with the length squared.
    if (distance > lengthSquared)
        return false;
    const X87 cosine =
        (static_cast<X87>(d.z) * axis.z + static_cast<X87>(d.y) * axis.y) + static_cast<X87>(d.x) * axis.x;
    if (cosine < cosHalfAngle)
        return false;
    if (outCos != nullptr)
        *outCos = static_cast<float>(cosine);
    return true;
}

// MA 0x0019ada0 EngageCylinder::Set
EngageCylinder& EngageCylinder::set(const Vec3& origin, const Vec3& dir, float radiusIn) {
    radius = radiusIn;
    axis.set(origin, dir); // MA 0x001f7d20 Ray::Set
    radiusSquared = static_cast<float>(static_cast<X87>(radius) * radius);
    return *this;
}

// MA 0x0019ac90 EngageCylinder::Contains
bool EngageCylinder::contains(const Vec3& point, float* outDistanceSquared) const {
    const Vec3& o = axis.origin;
    const Vec3 q = axis.pointAt(1.0f); // MA 0x001f7d50 Ray::PointAt
    const X87 a = static_cast<X87>(point.x) - o.x;
    const X87 b = static_cast<X87>(point.y) - o.y;
    const X87 c = static_cast<X87>(point.z) - o.z;
    // The axis vector u = q - origin: x and y rounded, z kept unrounded for
    // the dot product (a non-popping store) and rounded for FastLength3.
    const auto ux = static_cast<float>(static_cast<X87>(q.x) - o.x);
    const auto uy = static_cast<float>(static_cast<X87>(q.y) - o.y);
    const X87 uzWide = static_cast<X87>(q.z) - o.z;
    const auto uz = static_cast<float>(uzWide);
    const auto dot = static_cast<float>((uzWide * c + static_cast<X87>(uy) * b) + static_cast<X87>(ux) * a);
    const X87 t = static_cast<X87>(dot) / math::fastLength3(ux, uy, uz);
    // The closest point on the axis: y and z products spilled as floats, the
    // z sum rounded, the x sum kept.
    const auto py = static_cast<float>(static_cast<X87>(uy) * t);
    const auto pz = static_cast<float>(static_cast<X87>(uz) * t);
    const X87 cx = static_cast<X87>(ux) * t + o.x;
    const X87 cy = static_cast<X87>(py) + o.y;
    const auto cz = static_cast<float>(static_cast<X87>(pz) + o.z);
    const auto dx = static_cast<float>(cx - point.x);
    const X87 dy = cy - point.y;
    const X87 dz = static_cast<X87>(cz) - point.z;
    const X87 distanceSquared = (dz * dz + dy * dy) + static_cast<X87>(dx) * dx;
    if (outDistanceSquared != nullptr)
        *outDistanceSquared = static_cast<float>(distanceSquared);
    return distanceSquared <= radiusSquared;
}

} // namespace ma::game
