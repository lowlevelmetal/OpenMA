#include "engine/spatial/BoundingVolume.h"

#include "core/Scalar.h"
#include "core/X87.h"
#include "engine/spatial/E18Pending.h"
#include "engine/spatial/Intersect.h"

#include <array>
#include <bit>

namespace ma::engine {

namespace {

// MA 0x4f7fc8: the "Math\Volume" heap the clones are allocated on, created
// with the small-block pools (flag 0x1000) on the first clone. The port's
// heaps are accounting categories only (boot map section 7).
void ensureVolumeHeap() {
    static void* heap = nullptr;
    if (!heap)
        heap = e18pending::memCreateHeap(0x7fffffff, "Math\\Volume");
}

// The world sphere of a box: its centre and float(Math::FastLength3 of the
// half extents).
Sphere boxSphere(const Obb& box) {
    Sphere s;
    s.set(box.center, static_cast<float>(math::fastLength3(box.extent.x, box.extent.y, box.extent.z)));
    return s;
}

} // namespace

// MA 0x001fa7a0 (unnamed)
bool BoundingVolume::mergeBounds(const BoundingVolume& other) {
    return m_bounds.merge(other.m_bounds);
}

// ---------------------------------------------------------------------------
// SphereVolume

// MA 0x001fa8d0 SphereVolume::SphereVolumeDefault
SphereVolume::SphereVolume() {
    m_local.set(Vec3{}, kVolumeMinRadius);
    m_bounds = m_local;
}

// MA 0x001fa7c0 SphereVolume::SphereVolume
SphereVolume::SphereVolume(const Sphere& local) : m_local(local) {
    m_bounds = local;
}

// MA 0x001fa830 (unnamed): SphereVolume slot 1
std::unique_ptr<BoundingVolume> SphereVolume::clone() const {
    ensureVolumeHeap();
    return std::make_unique<SphereVolume>(m_local);
}

// MA 0x001fa740 (unnamed): SphereVolume slot 2
void SphereVolume::transform(const Mat44& world) {
    m_bounds.center = world.transformPoint(m_local.center);
    m_bounds.radius = m_local.radius;
}

// MA 0x001fab50 (unnamed): SphereVolume slot 4
int SphereVolume::intersect(const BoundingVolume& other, int precise, std::vector<VolumeContact>* contacts,
                            bool flip) const {
    if (static_cast<int>(other.kind()) > 0)
        return other.intersect(*this, precise, contacts, !flip);
    if (!spheresOverlap(m_bounds, other.bounds()))
        return 0;
    if (contacts) {
        // MA 0x001fab00 (unnamed): vector<VolumeContact>::push_back.
        const Vec3& mine = m_bounds.center;
        const Vec3& theirs = other.bounds().center;
        if (!flip)
            contacts->push_back({theirs - mine, &other});
        else
            contacts->push_back({mine - theirs, this});
    }
    return 1;
}

// MA 0x001fa780 (unnamed): SphereVolume slot 5
int SphereVolume::intersectRay(const Ray& ray, float* t, Vec3* normal) const {
    return raySphere(ray, m_bounds, t, normal);
}

// ---------------------------------------------------------------------------
// OBBVolume

// MA 0x001fb320 OBBVolume::OBBVolume
OBBVolume::OBBVolume(const Obb& box) : m_world(box), m_local(box) {
    m_bounds = boxSphere(m_world);
}

// MA 0x001fb440 (unnamed): OBBVolume slot 1
std::unique_ptr<BoundingVolume> OBBVolume::clone() const {
    ensureVolumeHeap();
    return std::make_unique<OBBVolume>(m_local);
}

// MA 0x001fb2d0 (unnamed): OBBVolume slot 2
void OBBVolume::transform(const Mat44& world) {
    Obb::transform(m_local, world, m_world);
    m_bounds = boxSphere(m_world);
}

// MA 0x001fb4f0 (unnamed): OBBVolume slot 4
int OBBVolume::intersect(const BoundingVolume& other, int precise, std::vector<VolumeContact>* contacts,
                         bool flip) const {
    const int otherKind = static_cast<int>(other.kind());
    if (otherKind > 1)
        return other.intersect(*this, precise, contacts, !flip);
    const Vec3& mine = m_bounds.center;
    const Vec3& theirs = other.bounds().center;
    if (precise < 1) {
        if (!spheresOverlap(m_bounds, other.bounds()))
            return 0;
        if (contacts) {
            if (!flip)
                contacts->push_back({mine - theirs, &other});
            else
                contacts->push_back({theirs - mine, this});
        }
        return 1;
    }
    if (otherKind == 0) {
        if (!sphereObbOverlap(other.bounds(), m_world))
            return 0;
        if (contacts) {
            if (!flip)
                contacts->push_back({mine - theirs, &other});
            else
                contacts->push_back({theirs - mine, this});
        }
        return 1;
    }
    const auto& otherBox = static_cast<const OBBVolume&>(other);
    if (!m_world.intersects(otherBox.m_world))
        return 0;
    if (contacts) {
        if (!flip)
            contacts->push_back({otherBox.faceNormalToward(mine), &other});
        else
            contacts->push_back({faceNormalToward(theirs), this});
    }
    return 1;
}

// MA 0x001fb2b0 (unnamed): OBBVolume slot 5
int OBBVolume::intersectRay(const Ray& ray, float* t, Vec3* normal) const {
    return rayObb(ray, m_world, t, normal);
}

// MA 0x001fae10 (unnamed)
Vec3 OBBVolume::faceNormalToward(const Vec3& point) const {
    const Obb& box = m_world;
    const Vec3& c = box.center;
    std::array<Vec3, 3> faces{};
    int count = 0;
    for (int i = 0; i < 3; ++i) {
        const Vec3& a = box.axis[i];
        const float e = box.extent[i];
        // e a: x and y spilled, z on the stack.
        const float ex = static_cast<float>(static_cast<X87>(e) * a.x);
        const float ey = static_cast<float>(static_cast<X87>(e) * a.y);
        const X87 ez = static_cast<X87>(e) * a.z;
        // Beyond the + face: (point - (c + e a)) . a > 0.
        const X87 fx = static_cast<X87>(ex) + c.x;
        const X87 fy = static_cast<X87>(ey) + c.y;
        const float fz = static_cast<float>(ez + c.z);
        const float wx = static_cast<float>(point.x - fx);
        const X87 wy = point.y - fy;
        const X87 plus = (((static_cast<X87>(point.z) - fz) * a.z) + wy * a.y) + static_cast<X87>(wx) * a.x;
        if (plus > 0.0) {
            faces[static_cast<std::size_t>(count++)] = a;
            continue;
        }
        // Beyond the - face: -((point - (c - e a)) . a) > 0.
        const X87 gx = static_cast<X87>(c.x) - ex;
        const X87 gy = static_cast<X87>(c.y) - ey;
        const float gz = static_cast<float>(c.z - ez);
        const float vx = static_cast<float>(point.x - gx);
        const X87 vy = point.y - gy;
        const X87 minus =
            -((((static_cast<X87>(point.z) - gz) * a.z) + vy * a.y) + static_cast<X87>(vx) * a.x);
        if (minus > 0.0)
            faces[static_cast<std::size_t>(count++)] = {-a.x, -a.y, -a.z};
    }
    if (count <= 0)
        return point - c;
    X87 sumX = faces[0].x;
    float sumY = faces[0].y;
    float sumZ = faces[0].z;
    for (int k = 1; k < count; ++k) {
        sumX += faces[static_cast<std::size_t>(k)].x;
        sumY = sumY + faces[static_cast<std::size_t>(k)].y;
        sumZ = sumZ + faces[static_cast<std::size_t>(k)].z;
    }
    const X87 inv = 1.0 / static_cast<X87>(count);
    const float invF = static_cast<float>(inv);
    return {static_cast<float>(inv * sumX), static_cast<float>(static_cast<X87>(sumY) * invF),
            static_cast<float>(static_cast<X87>(sumZ) * invF)};
}

// ---------------------------------------------------------------------------
// CompoundVolume

// MA 0x001f8a80 CompoundVolume::CompoundVolume
CompoundVolume::CompoundVolume() {
    updateBounds();
}

// MA 0x001f8ad0 (unnamed): CompoundVolume's destructor
CompoundVolume::~CompoundVolume() {
    for (auto& p : m_parts)
        p.reset();
}

// MA 0x001f8bd0 CompoundVolume::Add
void CompoundVolume::add(std::unique_ptr<BoundingVolume> part) {
    m_parts.push_back(std::move(part));
    m_bounds.merge(m_parts.back()->bounds());
}

// MA 0x001f8830 (unnamed)
const BoundingVolume* CompoundVolume::part(int i) const {
    if (i >= partCount())
        return nullptr;
    return m_parts[static_cast<std::size_t>(i)].get();
}

// MA 0x001f8860 (unnamed)
void CompoundVolume::updateBounds() {
    if (m_parts.empty()) {
        m_bounds.set(Vec3{}, kVolumeMinRadius);
        return;
    }
    for (std::size_t i = 0; i < m_parts.size(); ++i) {
        if (i == 0)
            m_bounds = m_parts[i]->bounds();
        else
            m_bounds.merge(m_parts[i]->bounds());
    }
}

// MA 0x001f8c30 (unnamed): CompoundVolume slot 1
std::unique_ptr<BoundingVolume> CompoundVolume::clone() const {
    ensureVolumeHeap();
    auto copy = std::make_unique<CompoundVolume>();
    for (const auto& p : m_parts) {
        copy->m_parts.push_back(p->clone());
        copy->m_bounds.merge(copy->m_parts.back()->bounds());
    }
    return copy;
}

// MA 0x001f8690 (unnamed): CompoundVolume slot 2
void CompoundVolume::transform(const Mat44& world) {
    if (m_parts.empty()) {
        m_bounds.set(Vec3{}, kVolumeMinRadius);
        m_bounds.transformCenter(world);
        return;
    }
    for (std::size_t i = 0; i < m_parts.size(); ++i) {
        BoundingVolume& p = *m_parts[i];
        p.transform(world);
        if (i == 0)
            m_bounds = p.bounds();
        else
            m_bounds.merge(p.bounds());
    }
}

// MA 0x001f8740 (unnamed): CompoundVolume slot 4
int CompoundVolume::intersect(const BoundingVolume& other, int precise, std::vector<VolumeContact>* contacts,
                              bool flip) const {
    int hits = 0;
    for (const auto& p : m_parts)
        hits += p->intersect(other, precise, contacts, flip);
    return hits;
}

// MA 0x001f8790 (unnamed): CompoundVolume slot 5
int CompoundVolume::intersectRay(const Ray& ray, float* t, Vec3* normal) const {
    // The original writes *t unconditionally (t is not optional here).
    *t = std::bit_cast<float>(0x7e967699u); // 1e38f
    int best = 0;
    float partT = 0.0f;
    Vec3 partNormal;
    for (const auto& p : m_parts) {
        const int r = p->intersectRay(ray, &partT, &partNormal);
        if (r == 0)
            continue;
        if (best == 0 || (best == 1 && r == 2) || (best == r && partT < *t)) {
            *t = partT;
            best = r;
            if (normal)
                *normal = partNormal;
        }
    }
    return best;
}

} // namespace ma::engine
