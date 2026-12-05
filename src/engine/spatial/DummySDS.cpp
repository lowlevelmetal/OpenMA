#include "engine/spatial/DummySDS.h"

#include <algorithm>

namespace ma::engine {

// MA 0x002032e0 DummySDS::DummySDS
DummySDS::DummySDS() = default;

// MA 0x00203330 DummySDS::~DummySDS
DummySDS::~DummySDS() {
    if (!m_objects.empty())
        m_objects.clear();
}

// MA 0x002033d0 DummySDS::Insert
SdsHandle* DummySDS::insert(void* object, const Vec3& center, float radius, std::uint32_t flags) {
    (void)center;
    (void)radius;
    (void)flags;
    m_objects.push_back(object);
    auto handle = std::make_unique<SdsHandle>();
    handle->object = object;
    m_handles.push_back(std::move(handle));
    return m_handles.back().get();
}

// MA 0x00203290 DummySDS::Remove
bool DummySDS::remove(SdsHandle* handle) {
    const auto it = std::find(m_objects.begin(), m_objects.end(), handle->object);
    if (it == m_objects.end())
        return false;
    m_objects.erase(it);
    // operator delete(handle)
    const auto owned =
        std::find_if(m_handles.begin(), m_handles.end(),
                     [handle](const std::unique_ptr<SdsHandle>& h) { return h.get() == handle; });
    if (owned != m_handles.end())
        m_handles.erase(owned);
    return true;
}

// MA 0x00203230 (shared "return true")
bool DummySDS::update(SdsHandle* handle, const Vec3& center, float radius) {
    (void)handle;
    (void)center;
    (void)radius;
    return true;
}

// MA 0x00203240 DummySDS::QueryFrustum
int DummySDS::queryFrustum(const Frustum& frustum, std::vector<void*>& out) const {
    (void)frustum;
    return queryAll(out);
}

// MA 0x00203250 DummySDS::QuerySphere (slot 5)
int DummySDS::querySphere(const Vec3& center, float radius, std::vector<void*>& out) const {
    (void)center;
    (void)radius;
    return queryAll(out);
}

// MA 0x00203250 DummySDS::QuerySphere (slot 6, the same body)
int DummySDS::queryRay(const Ray& ray, float length, std::vector<void*>& out) const {
    (void)ray;
    (void)length;
    return queryAll(out);
}

// MA 0x00203490 DummySDS::QueryExcluding
int DummySDS::queryHandle(const SdsHandle* handle, std::vector<void*>& out) const {
    return collect(out, handle->object);
}

// MA 0x002034b0 DummySDS::QueryAll
int DummySDS::queryAll(std::vector<void*>& out) const {
    return collect(out, nullptr);
}

// MA 0x00203260 DummySDS::GetMemoryUsage
int DummySDS::memoryUsage() const {
    return static_cast<int>(m_objects.size()) * 0xc + 8;
}

// MA 0x002034c0 DummySDS::GetStats
std::string DummySDS::stats() const {
    return "Dummy SDS. No stats.";
}

// MA 0x00203420 DummySDS::Collect
int DummySDS::collect(std::vector<void*>& out, const void* exclude) const {
    int n = 0;
    for (void* object : m_objects) {
        if (object != exclude) {
            out.push_back(object);
            ++n;
        }
    }
    return n;
}

} // namespace ma::engine
