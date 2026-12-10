// The terrain's height samplers and ray casts (local/re/maps/world.md 2.4,
// 2.5, 2.7). /Od code: each statement rounds to float when it is assigned;
// the comments give the x87 detail the listing shows.
#include "core/Geometry.h"
#include "core/Scalar.h"
#include "core/X87.h"
#include "engine/render/VectorOps.h"
#include "engine/spatial/Intersect.h"
#include "engine/terrain/Terrain.h"

#include <bit>
#include <cmath>
#include <cstdint>

namespace ma::engine {

namespace {

// MA 0x002e9e64
constexpr float kHalf = 0.5f;
// MA 0x002eaa64
constexpr float kTwo = 2.0f;
// MA 0x002ecd30: 2^23, the round-to-integer bias of GetHeight's cell index.
constexpr float kRoundBias = 8388608.0f;
// MA 0x002ecd98: the march treats a ray steeper than this as vertical.
constexpr float kVerticalDirY = 0.995f;
// MA 0x002ecd90 (a double): the bisection stops at this step.
constexpr double kBisectStep = 0.01;
// MA 0x002eba28 (0x3951b717): the smallest |dir.x|, |dir.z| the march uses.
constexpr float kMinDirection = std::bit_cast<float>(0x3951b717u);
// The distance RayIntersect reports for an origin under the ground
// (0x358637bd, an immediate).
constexpr float kUnderGround = std::bit_cast<float>(0x358637bdu);
// The "no crossing" distance (0x7e967699, 1e38).
constexpr float kFar = std::bit_cast<float>(0x7e967699u);
// MA 0x00064fd8: how far back the second box test starts (an immediate).
constexpr float kBackOff = 1000.0f;

// MA 0x00368410: the march's current step, set by RayIntersect for the axis
// it steps and halved by RayMarchStep's bisection.
float g_marchStep = 0.0f;
// MA 0x003684ac: the ground point of the last hit (a function-local static
// of RayMarchStep, guard bit MA 0x003684b8; its constructor is empty). The
// original prints the distance to the previous one through the debug output
// (MA 0x00011690, nothing in retail).
Vec3 g_lastHitPoint;

// A coordinate clamped to the terrain the way 0x5ff80 and RayHitsCell do:
// min(v, size) (the size as the unrounded product, rounded to float only
// when it is the result), then max(0, ...). The original's macro evaluates
// the inner min twice; both give the same value.
float clampToWorld(float v, X87 size) {
    const float inner = (size > v) ? v : static_cast<float>(size);
    return (0.0f > inner) ? 0.0f : inner;
}

} // namespace

float Terrain::marchStep() {
    return g_marchStep;
}

const Vec3& Terrain::lastHitPoint() {
    return g_lastHitPoint;
}

std::uint8_t Terrain::sample(std::int32_t row, std::int32_t col) const {
    if (m_rowOffsets.empty())
        return 0;
    // OpenMA: the original reads the table at [-1] (heap memory before it,
    // GetHeight's first 2 m at the -z edge, world.md 2.4 quirk 3) and at
    // [N + 1] (RayHitsCell's origin exactly on the +z edge); the port reads
    // the nearest row.
    if (row < 0)
        row = 0;
    const auto last = static_cast<std::int32_t>(m_rowOffsets.size()) - 1;
    if (row > last)
        row = last;
    const auto index = static_cast<std::int64_t>(m_rowOffsets[static_cast<std::size_t>(row)]) + col;
    // Column -1 reads the previous bitmap row's last padding byte, as the
    // original does (GetHeight's first 2 m at the -x edge).
    if (index < 0 || index >= static_cast<std::int64_t>(m_heightBitmap.bits.size()))
        return 0;
    return static_cast<std::uint8_t>(m_heightBitmap.bits[static_cast<std::size_t>(index)]);
}

// MA 0x0005ff80 (unnamed)
Terrain::SampleIndex Terrain::sampleIndexAt(const Vec3& p) const {
    const float x = clampToWorld(p.x, static_cast<X87>(m_quadsX) * m_spacing);
    const float z = clampToWorld(p.z, static_cast<X87>(m_quadsZ) * m_spacing);
    SampleIndex out;
    out.x = ftol32(static_cast<X87>(x) / m_spacing);
    out.z = ftol32(static_cast<X87>(z) / m_spacing);
    return out;
}

// MA 0x000628a0 Terrain::GetHeight
float Terrain::getHeight(Vec3& p) const {
    if ((m_flags & kInitialized) == 0) {
        p.y = 0.0f;
        return 0.0f;
    }
    // Each division stored back as a float.
    const float fx = static_cast<float>(static_cast<X87>(p.x) / m_spacing);
    const float fz = static_cast<float>(static_cast<X87>(p.z) / m_spacing);
    // The bounds compare against the integers N - 1 (FILD); a NaN passes all
    // four tests in the original.
    if (fx < 0.0f || static_cast<X87>(m_quadsX - 1) <= fx || fz < 0.0f ||
        static_cast<X87>(m_quadsZ - 1) <= fz) {
        p.y = 0.0f;
        return 0.0f;
    }
    // OpenMA: with a NaN the original goes on to index memory with the NaN's
    // bit pattern; the port answers as outside.
    if (std::isnan(fx) || std::isnan(fz)) {
        p.y = 0.0f;
        return 0.0f;
    }
    // The cell by the float magic number: (f - 0.5) + 2^23 rounded once to
    // float, minus the bits of 2^23 (round half to even of f - 0.5).
    const auto ix =
        std::bit_cast<std::int32_t>(static_cast<float>((static_cast<X87>(fx) - kHalf) + kRoundBias)) -
        0x4b000000;
    const auto iz =
        std::bit_cast<std::int32_t>(static_cast<float>((static_cast<X87>(fz) - kHalf) + kRoundBias)) -
        0x4b000000;
    // The fractions are recomputed (exactly) at each use.
    const X87 tx = static_cast<X87>(fx) - ix;
    const X87 tz = static_cast<X87>(fz) - iz;
    const float h00 = m_palette[sample(iz, ix)];
    const float h11 = m_palette[sample(iz + 1, ix + 1)];
    float h10 = 0.0f;
    float h01 = 0.0f;
    if (tx > tz) {
        h10 = m_palette[sample(iz, ix + 1)];
        // The midpoint is stored with a non-popping FST; the unrounded value
        // goes on.
        const X87 mid = (static_cast<X87>(h00) + h11) * kHalf;
        h01 = static_cast<float>(((mid - h10) + (mid - h10)) + h10);
    } else {
        h01 = m_palette[sample(iz + 1, ix)];
        const X87 mid = (static_cast<X87>(h00) + h11) * kHalf;
        h10 = static_cast<float>(((mid - h01) + (mid - h01)) + h01);
    }
    const float a = static_cast<float>((static_cast<X87>(h10) - h00) * tx + h00);
    const float b = static_cast<float>((static_cast<X87>(h11) - h01) * tx + h01);
    const float h = static_cast<float>((static_cast<X87>(b) - a) * tz + a);
    p.y = h;
    return h;
}

// MA 0x00062ad0 Terrain::GetHeightAndNormal
float Terrain::getHeightAndNormal(Vec3& p, Vec3& normal) const {
    // (No initialised test: the callers reach it through MATerrain only.)
    const float fx = static_cast<float>(static_cast<X87>(p.x) / m_spacing);
    const float fz = static_cast<float>(static_cast<X87>(p.z) / m_spacing);
    if (fx < 0.0f || static_cast<X87>(m_quadsX) <= fx || fz < 0.0f || static_cast<X87>(m_quadsZ) <= fz) {
        p.y = 0.0f;
        return 0.0f;
    }
    // OpenMA: a NaN reaches ftol (INT_MIN) and an index far outside memory in
    // the original; the port answers as outside.
    if (std::isnan(fx) || std::isnan(fz)) {
        p.y = 0.0f;
        return 0.0f;
    }
    // Math::Floor (MA 0x001f58e0) then _ftol2.
    const std::int32_t ix = ftol32(math::floor(fx));
    const std::int32_t iz = ftol32(math::floor(fz));
    const X87 tx = static_cast<X87>(fx) - ix;
    const X87 tz = static_cast<X87>(fz) - iz;
    const float h00 = m_palette[sample(iz, ix)];
    const float h11 = m_palette[sample(iz + 1, ix + 1)];
    float h10 = 0.0f;
    float h01 = 0.0f;
    // The corners in index units plus the world spacing (only differences
    // are used), each coordinate a by-value float argument of Vec3::Set (MA
    // 0x0002ddc0).
    const auto x0 = static_cast<float>(ix);
    const auto z0 = static_cast<float>(iz);
    const auto x1 = static_cast<float>(static_cast<X87>(ix) + m_spacing);
    const auto z1 = static_cast<float>(static_cast<X87>(iz) + m_spacing);
    if (tx > tz) {
        h10 = m_palette[sample(iz, ix + 1)];
        const X87 mid = (static_cast<X87>(h00) + h11) * kHalf;
        h01 = static_cast<float>(((mid - h10) + (mid - h10)) + h10);
        const Vec3 p0{x0, h00, z0};
        const Vec3 p1{x1, h10, z0};
        const Vec3 p2{x1, h11, z1};
        // MA 0x000300e0 Vec3::Sub twice, MA 0x00048f60 (a Vector3 cross COMDAT
        // the plan gives unit E06: one rounding per component, core's
        // Vec3::cross), MA 0x00037c50 Vector3::Normalize.
        const Vec3 a = p0 - p1;
        const Vec3 b = p2 - p1;
        normal = a.cross(b);
        normal.normalize();
    } else {
        h01 = m_palette[sample(iz + 1, ix)];
        const X87 mid = (static_cast<X87>(h00) + h11) * kHalf;
        h10 = static_cast<float>(((mid - h01) + (mid - h01)) + h01);
        const Vec3 p0{x0, h00, z0};
        const Vec3 p1{x0, h01, z1};
        const Vec3 p2{x1, h11, z1};
        const Vec3 a = p0 - p1;
        const Vec3 b = p2 - p1;
        normal = b.cross(a);
        normal.normalize();
    }
    const float ha = static_cast<float>((static_cast<X87>(h10) - h00) * tx + h00);
    const float hb = static_cast<float>((static_cast<X87>(h11) - h01) * tx + h01);
    const float h = static_cast<float>((static_cast<X87>(hb) - ha) * tz + ha);
    p.y = h;
    return h;
}

// MA 0x000625d0 Terrain::RayHitsCell
bool Terrain::rayHitsCell(const Ray& ray, float* t) const {
    // The origin must lie on the terrain in x and z: clamping it to [0, N·s]
    // must leave it unchanged (a NaN fails).
    const X87 sizeX = static_cast<X87>(m_quadsX) * m_spacing;
    if (clampToWorld(ray.origin.x, sizeX) != ray.origin.x)
        return false;
    const X87 sizeZ = static_cast<X87>(m_quadsZ) * m_spacing;
    if (clampToWorld(ray.origin.z, sizeZ) != ray.origin.z)
        return false;
    const SampleIndex cell = sampleIndexAt(ray.origin);
    // MA 0x0002a0c0 (a Vec3 constructor) four times: the corners, each
    // coordinate a by-value float.
    const Vec3 v0{static_cast<float>(static_cast<X87>(cell.x) * m_spacing), m_palette[sample(cell.z, cell.x)],
                  static_cast<float>(static_cast<X87>(cell.z) * m_spacing)};
    const Vec3 v1{v0.x, m_palette[sample(cell.z + 1, cell.x)],
                  static_cast<float>(static_cast<X87>(v0.z) + m_spacing)};
    const Vec3 v2{static_cast<float>(static_cast<X87>(v0.x) + m_spacing),
                  m_palette[sample(cell.z + 1, cell.x + 1)],
                  static_cast<float>(static_cast<X87>(v0.z) + m_spacing)};
    const Vec3 v3{static_cast<float>(static_cast<X87>(v0.x) + m_spacing),
                  m_palette[sample(cell.z, cell.x + 1)], v0.z};
    // MA 0x001f9170 (Moller-Trumbore) on both triangles, the second always.
    const bool first = rayTriangle(ray, v0, v1, v2, t);
    const bool second = rayTriangle(ray, v0, v2, v3, t);
    return first || second;
}

// MA 0x000642b0 Terrain::RayMarchStep
int Terrain::rayMarchStep(const Ray& ray, float t, float* hitT) const {
    // The compares below test only C0 (TEST AH,1) or C3 and C0 in the
    // listing, so a NaN takes the march (a NaN direction), answers 0 (a NaN
    // origin) and is not the "going up" of the give-up test.
    if (ray.dir.y >= kVerticalDirY) {
        // A (nearly) vertical ray: the ground under its origin.
        Vec3 ground = ray.origin;
        getHeight(ground);
        return ray.origin.y >= ground.y ? 1 : 0;
    }
    // MA 0x000610a0 Vec3::ScaledCopy, MA 0x00037bf0 (a Vector3 add COMDAT):
    // each component rounded.
    Vec3 point = vec3Add(ray.origin, ray.dir * t);
    Vec3 ground{point.x, 0.0f, point.z};
    getHeight(ground);
    if (!(point.y <= ground.y)) {
        // Above the ground (or a NaN): give up when the ray has left the
        // height range for good.
        if ((point.y > m_maxHeight && ray.dir.y >= 0.0f) || (point.y < m_minHeight && ray.dir.y <= 0.0f))
            return 2;
        return 0;
    }
    // At or below the ground: bisect between the previous step and t.
    float lo = static_cast<float>(static_cast<X87>(t) - g_marchStep);
    float hi = t;
    g_marchStep = static_cast<float>(static_cast<X87>(g_marchStep) / kTwo);
    float mid = static_cast<float>(static_cast<X87>(t) - g_marchStep);
    do {
        point = vec3Add(ray.origin, ray.dir * mid);
        ground = Vec3{point.x, 0.0f, point.z};
        getHeight(ground);
        if (point.y <= ground.y)
            hi = mid;
        else
            lo = mid;
        mid = static_cast<float>((static_cast<X87>(lo) + hi) / kTwo);
        g_marchStep = static_cast<float>(static_cast<X87>(g_marchStep) / kTwo);
    } while (static_cast<X87>(g_marchStep) > kBisectStep);
    // The original prints the point and its distance to the previous hit
    // (Vec3::Length, MA 0x00061130) through the debug output, which retail
    // compiles to nothing.
    g_lastHitPoint = ground;
    *hitT = mid;
    return 1;
}

// MA 0x00064d50 Terrain::RayIntersect
bool Terrain::rayIntersect(const Ray& ray, float* length) const {
    Vec3 origin = ray.origin;
    // The ground against the origin's y (TEST AH,1: a NaN goes on).
    if (getHeight(origin) >= ray.origin.y) {
        // The origin is under the ground.
        *length = kUnderGround;
        return true;
    }
    if (rayHitsCell(ray, length))
        return true;

    // The terrain's box (MA 0x00049e50 gives it the vtable of class
    // 0x2eba14; MA 0x001f8600 OBB::SetAxisAligned): the centre, the extents
    // N·s / 2, (max - min) / 2, N·s / 2 (the centre's own x and z).
    const Vec3 center{static_cast<float>(static_cast<X87>(m_quadsX) * m_spacing / kTwo),
                      static_cast<float>((static_cast<X87>(m_maxHeight) - m_minHeight) / kTwo + m_minHeight),
                      static_cast<float>(static_cast<X87>(m_quadsZ) * m_spacing / kTwo)};
    // A copy of the ray whose x and z directions are at least 0.0002f in
    // size, their signs kept (a NaN gets the sign +).
    Ray r = ray;
    {
        const int sign = r.dir.x < 0.0f ? -1 : 1;
        const X87 size = math::abs(r.dir.x);
        const float clamped = size < kMinDirection ? kMinDirection : static_cast<float>(math::abs(r.dir.x));
        r.dir.x = static_cast<float>(static_cast<X87>(sign) * clamped);
    }
    {
        const int sign = r.dir.z < 0.0f ? -1 : 1;
        const X87 size = math::abs(r.dir.z);
        const float clamped = size < kMinDirection ? kMinDirection : static_cast<float>(math::abs(r.dir.z));
        r.dir.z = static_cast<float>(static_cast<X87>(sign) * clamped);
    }
    Obb box;
    box.setAxisAligned(center, center.x,
                       static_cast<float>((static_cast<X87>(m_maxHeight) - m_minHeight) / kTwo), center.z);
    // The ray must meet the box, and so must the ray started 1000 back
    // (MA 0x001f9150, the box's ray test). The original prints "Ray/Terrain
    // intersection failed: bombed really early!!" / "... bombed early!!"
    // through the debug output, which retail compiles to nothing.
    Ray segment = r;
    float boxT = 0.0f;
    if (!obbRayTest(segment, box, &boxT))
        return false;
    segment.origin -= r.dir * kBackOff; // MA 0x000610a0, MA 0x00061160 Vec3::SubAssign
    if (!obbRayTest(segment, box, &boxT))
        return false;

    // The grid walk (Amanatides-Woo): the planes of the cell's x and z faces
    // the ray crosses next, one cell further, and the terrain's far edges.
    const auto signX = static_cast<float>(r.dir.x < 0.0f ? -1 : 1);
    const auto signZ = static_cast<float>(r.dir.z < 0.0f ? -1 : 1);
    const Vec3 stepX{signX, 0.0f, 0.0f};
    const Vec3 stepZ{0.0f, 0.0f, signZ};
    // MA 0x001f58b0 Math::Modf: the cell's integer coordinates, then times
    // the spacing (MA 0x00043d40, a Vector3 scale COMDAT the plan gives unit
    // E05).
    Vec3 cellOrigin{0.0f, 0.0f, 0.0f};
    math::modf(static_cast<float>(static_cast<X87>(r.origin.x) / m_spacing), &cellOrigin.x);
    math::modf(static_cast<float>(static_cast<X87>(r.origin.z) / m_spacing), &cellOrigin.z);
    cellOrigin *= m_spacing;
    // MA 0x00048f40 (a Vector3 negation COMDAT, unit E06's range), MA
    // 0x0004c6a0 (a Vector3 scale, E07's), MA 0x00037bf0 (an add), MA
    // 0x001f6f40 Plane::Set.
    Plane planeX0;
    if (signX > 0.0f)
        planeX0.set(vec3Add(Vec3{cellOrigin.x, 0.0f, 0.0f}, stepX * m_spacing), -stepX);
    else
        planeX0.set(Vec3{cellOrigin.x, 0.0f, 0.0f}, -stepX);
    Plane planeZ0;
    if (signZ > 0.0f)
        planeZ0.set(vec3Add(Vec3{0.0f, 0.0f, cellOrigin.z}, stepZ * m_spacing), -stepZ);
    else
        planeZ0.set(Vec3{0.0f, 0.0f, cellOrigin.z}, -stepZ);
    // (The original then takes the ray's distance to both planes, MA
    // 0x000611c0 Plane::Distance, and uses neither.)
    Plane planeX1;
    planeX1.set(vec3Add(planeX0.point, stepX * m_spacing), -stepX);
    Plane planeZ1;
    planeZ1.set(vec3Add(planeZ0.point, stepZ * m_spacing), -stepZ);
    Plane endX;
    if (signX > 0.0f)
        endX.set(Vec3{static_cast<float>(static_cast<X87>(m_quadsX) * m_spacing), 0.0f, 0.0f}, -stepX);
    else
        endX.set(Vec3{0.0f, 0.0f, 0.0f}, -stepX);
    Plane endZ;
    if (signZ > 0.0f)
        endZ.set(Vec3{0.0f, 0.0f, static_cast<float>(static_cast<X87>(m_quadsZ) * m_spacing)}, -stepZ);
    else
        endZ.set(Vec3{0.0f, 0.0f, 0.0f}, -stepZ);
    // MA 0x001f90e0 (a ray against a plane, forward only; the distance is
    // written whenever the ray is not parallel).
    float txFirst = 0.0f;
    float tzFirst = 0.0f;
    float txDelta = 0.0f;
    float tzDelta = 0.0f;
    float txMax = 0.0f;
    float tzMax = 0.0f;
    rayPlaneForward(r, planeX0, &txFirst);
    rayPlaneForward(r, planeZ0, &tzFirst);
    rayPlaneForward(r, planeX1, &txDelta);
    txDelta = static_cast<float>(static_cast<X87>(txDelta) - txFirst);
    rayPlaneForward(r, planeZ1, &tzDelta);
    tzDelta = static_cast<float>(static_cast<X87>(tzDelta) - tzFirst);
    if (!rayPlaneForward(r, endX, &txMax))
        txMax = kFar;
    if (!rayPlaneForward(r, endZ, &tzMax))
        tzMax = kFar;
    float tx = txFirst;
    float tz = tzFirst;
    // (The original prints "tx, txDelta, txMax: %.3f, %.3f, %.3f" and the z
    // line through the debug output.)
    const float limit = *length;
    while (tx < txMax && tz < tzMax && (tx < limit || tz < limit)) {
        if (txDelta < tzDelta) {
            g_marchStep = txDelta;
            while (txDelta != 0.0f && tx <= tz) {
                const int step = rayMarchStep(r, tx, length);
                if (step == 1)
                    return true;
                if (step == 2)
                    return false;
                tx = static_cast<float>(static_cast<X87>(tx) + txDelta);
            }
            const int step = rayMarchStep(r, tz, length);
            if (step == 1)
                return true;
            if (step == 2)
                return false;
            g_marchStep = tzDelta;
            tz = static_cast<float>(static_cast<X87>(tz) + tzDelta);
        } else {
            g_marchStep = tzDelta;
            while (tzDelta != 0.0f && tz <= tx) {
                const int step = rayMarchStep(r, tz, length);
                if (step == 1)
                    return true;
                if (step == 2)
                    return false;
                tz = static_cast<float>(static_cast<X87>(tz) + tzDelta);
            }
            const int step = rayMarchStep(r, tx, length);
            if (step == 1)
                return true;
            if (step == 2)
                return false;
            g_marchStep = txDelta;
            tx = static_cast<float>(static_cast<X87>(tx) + txDelta);
        }
    }
    // The cell holding the far end, tested from there back along the
    // original ray (MA 0x001f7d50 Ray::PointAt, MA 0x001f7d20 Ray::Set).
    const float end = *length;
    Ray back;
    back.set(ray.pointAt(end), -ray.dir);
    float backT = end;
    if (!rayHitsCell(back, &backT) || !(backT < end))
        return false;
    // The original subtracts the length from itself here (intended: the hit
    // measured from the start), so this hit reports a distance of 0 (kept).
    *length = static_cast<float>(static_cast<X87>(*length) - end);
    return true;
}

} // namespace ma::engine
