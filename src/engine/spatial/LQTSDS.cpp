#include "engine/spatial/LQTSDS.h"

#include "core/Scalar.h"
#include "core/X87.h"
#include "engine/spatial/E18Pending.h"
#include "engine/spatial/Frustum.h"

#include <array>
#include <bit>
#include <cstdarg>
#include <cstdio>

namespace ma::engine {

namespace {

// A radius of exactly 0 becomes 1e-6f (0x358637bd, also MA 0x2ea0d0).
float nonZeroRadius(float radius) {
    return radius == 0.0f ? kNormalizeEpsilon : radius;
}

// MA 0x002034f0 LQTHandle::operator new: the handles come from a MemPool
// (0x1c bytes, 256 per block) on "SDS\SDSLQTHandle" (MA 0x517be0), created
// on the first insert. The port allocates them with the system allocator
// (boot map section 7: pools are not emulated).
LQTHandle* newHandle() {
    static void* heap = nullptr;
    if (!heap)
        heap = e18pending::memCreateHeap(0x7fffffff, "SDS\\SDSLQTHandle");
    return new LQTHandle;
}

// The original appends each line formatted into a 256-byte buffer.
void appendf(std::string& s, const char* format, ...) {
    std::array<char, 256> line{};
    va_list args;
    va_start(args, format);
    std::vsnprintf(line.data(), line.size(), format, args);
    va_end(args);
    s += line.data();
}

} // namespace

// MA 0x00203820 LQTSDS::LQTSDS
LQTSDS::LQTSDS(const Vec3& origin, float side, int levels)
    : m_levels(levels), m_origin(origin.x, origin.z), m_side(side),
      m_tree(LooseQuadTree::create(m_origin, side, levels)) {
    const X87 sideSq = static_cast<X87>(m_side) * m_side;
    m_root.r = static_cast<float>(math::sqrtClamped(static_cast<float>(sideSq + sideSq)));
    const float half = m_side * 0.5f;
    m_root.x = half + m_origin.x;
    m_root.z = half + m_origin.y;
}

// MA 0x00203660 LQTSDS::~LQTSDS, 0x00203900 LQTSDS::`scalar deleting dtor'
LQTSDS::~LQTSDS() = default;

// MA 0x00203620 LQTSDS::operator new
std::unique_ptr<LQTSDS> LQTSDS::create(const Vec3& origin, float side, int levels) {
    static void* heap = nullptr; // MA 0x517bd8
    if (!heap)
        heap = e18pending::memCreateHeap(0x7fffffff, "SDS\\SDSLooseQuadTree");
    return std::make_unique<LQTSDS>(origin, side, levels);
}

// MA 0x00203920 LQTSDS::Insert
SdsHandle* LQTSDS::insert(void* object, const Vec3& center, float radius, std::uint32_t flags) {
    radius = nonZeroRadius(radius);
    const Vec2 point{center.x, center.z};
    LQTHandle* h = newHandle();
    h->object = object;
    h->cell = {};
    h->x = point.x;
    h->z = point.y;
    h->radius = radius;
    const float placeRadius = (flags & kSdsStatic) != 0 ? m_side : radius;
    if (!m_tree->insert(object, point, placeRadius, h)) {
        delete h; // MemPool::Free
        return nullptr;
    }
    return h;
}

// MA 0x00203590 LQTSDS::Remove
bool LQTSDS::remove(SdsHandle* handle) {
    auto* h = static_cast<LQTHandle*>(handle);
    const bool removed = m_tree->remove(h);
    if (removed)
        delete h; // MemPool::Free
    return removed;
}

// MA 0x002039e0 LQTSDS::Update
bool LQTSDS::update(SdsHandle* handle, const Vec3& center, float radius) {
    radius = nonZeroRadius(radius);
    auto* h = static_cast<LQTHandle*>(handle);
    h->x = center.x;
    h->z = center.z;
    h->radius = radius;
    return m_tree->move(h, Vec2{center.x, center.z}, radius);
}

// MA 0x00203fc0 LQTSDS::QueryFrustum
int LQTSDS::queryFrustum(const Frustum& frustum, std::vector<void*>& out) const {
    std::vector<Vec3> corners;
    frustum.cornerPoints(corners);
    Circle circle;
    boundingCircleXZ(corners, circle);
    return QuadHeap::queryCircleRec(m_tree->heap().root(), circle, m_root, m_side, nullptr, out);
}

// MA 0x00203720 LQTSDS::QuerySphere
int LQTSDS::querySphere(const Vec3& center, float radius, std::vector<void*>& out) const {
    const Circle query{center.x, center.z, nonZeroRadius(radius)};
    return QuadHeap::queryCircleRec(m_tree->heap().root(), query, m_root, m_side, nullptr, out);
}

// MA 0x002037a0 LQTSDS::QueryRay
int LQTSDS::queryRay(const Ray& ray, float length, std::vector<void*>& out) const {
    Ray2 flat;
    flat.origin = {ray.origin.x, ray.origin.z};
    flat.dir = {ray.dir.x, ray.dir.z};
    const auto lengthXZ = static_cast<float>(e18pending::vec2Normalize(flat.dir));
    const auto scaled = static_cast<float>(static_cast<X87>(lengthXZ) * length);
    return QuadHeap::queryRayRec(m_tree->heap().root(), flat, scaled, m_root, m_side, out);
}

// MA 0x002036c0 LQTSDS::QueryHandle
int LQTSDS::queryHandle(const SdsHandle* handle, std::vector<void*>& out) const {
    const auto* h = static_cast<const LQTHandle*>(handle);
    const Circle query{h->x, h->z, h->radius};
    return QuadHeap::queryCircleRec(m_tree->heap().root(), query, m_root, m_side, h->object, out);
}

// MA 0x002035c0 LQTSDS::QueryAll
int LQTSDS::queryAll(std::vector<void*>& out) const {
    return QuadHeap::collectSubtree(m_tree->heap().root(), nullptr, out);
}

// MA 0x00203610 LQTSDS::GetMemoryUsage
int LQTSDS::memoryUsage() const {
    return m_tree->memoryUsage() + 0x24;
}

// MA 0x00204070 LQTSDS::DumpStats
std::string LQTSDS::stats() const {
    std::string s;
    s += "SDS type: Loose quad tree SDS\n";
    appendf(s, "Lower left origin : %.2f %.2f\n", static_cast<double>(m_origin.x),
            static_cast<double>(m_origin.y));
    appendf(s, "World side        : %.2f\n", static_cast<double>(m_side));
    appendf(s, "Levels            : %d\n", m_levels);
    appendf(s, "Size              : %d bytes\n", memoryUsage());
    std::vector<LevelStats> levels;
    m_tree->collectStats(levels);
    for (int i = 0; i < m_levels; ++i) {
        const LevelStats& l = levels[static_cast<std::size_t>(i)];
        appendf(s, "Level %d:\n", i);
        appendf(s, "  Number of cells     : %d\n", l.cells);
        appendf(s, "  Number of objects   : %d\n", l.objects);
        appendf(s, "  Average objects/cell: %.2f\n", static_cast<double>(l.average));
        appendf(s, "  Max objects/cell    : %d\n", l.maxPerCell);
        appendf(s, "  Min objects/cell    : %d\n", l.minPerCell);
        appendf(s,
                "  Cell distribution   : Empty:%d  1-20%%:%d 21-40%%:%d 41-60%%:%d 61-80%%:%d "
                "81-100%%:%d\n",
                l.emptyCells, l.bins[0], l.bins[1], l.bins[2], l.bins[3], l.bins[4]);
        appendf(s, "  Theoretical max radius: %.2f  Real max radius: %.2f\n",
                static_cast<double>(l.looseRadius), static_cast<double>(l.realMaxRadius));
    }
    return s;
}

// MA 0x00203cf0 SDS::BoundingCircleXZ
void LQTSDS::boundingCircleXZ(const std::vector<Vec3>& points, Circle& out) {
    out.r = 0.0f;
    if (points.empty())
        return;
    const int n = static_cast<int>(points.size());
    // The original copies the XZ pairs into a vector of its own as it sums
    // (its STLport code, MA 0x00203a50, 0x00203a80, 0x00203b60 and the unwind
    // handler 0x00203ccf, is std::vector's).
    std::vector<Vec2> flat;
    float sumX = 0.0f;
    float sumZ = 0.0f;
    for (const Vec3& p : points) {
        flat.push_back({p.x, p.z});
        sumX = sumX + flat.back().x;
        sumZ = sumZ + flat.back().y;
    }
    const X87 inv = 1.0 / static_cast<X87>(n);
    out.x = static_cast<float>(inv * sumX);
    out.z = static_cast<float>(static_cast<X87>(sumZ) * inv);
    X87 maxSq = 0.0;
    for (const Vec2& p : flat) {
        const X87 dx = static_cast<X87>(p.x) - out.x;
        const X87 dz = static_cast<X87>(p.y) - out.z;
        const X87 distSq = dx * dx + dz * dz;
        if (distSq > maxSq)
            maxSq = static_cast<float>(distSq);
    }
    out.r = static_cast<float>(math::sqrtClamped(static_cast<float>(maxSq)));
}

} // namespace ma::engine
