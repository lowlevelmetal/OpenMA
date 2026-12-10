#include "engine/render/ResourceCache.h"

#include "engine/render/E04Pending.h"

#include <unordered_map>

namespace ma::engine {

namespace {

// The registry's hash map (STLport's hash_map; its operator[] MA 0x00027600
// inserts a null entry for a CRC it does not have, as std's does).
std::unordered_map<std::uint32_t, CachedResource*>& registry() {
    static std::unordered_map<std::uint32_t, CachedResource*> map;
    return map;
}

} // namespace

namespace resource_registry {

// MA 0x00027680
CachedResource* find(std::uint32_t crc) {
    return registry()[crc];
}

// MA 0x000276a0
bool set(std::uint32_t crc, CachedResource* resource) {
    registry()[crc] = resource;
    return resource == nullptr;
}

// MA 0x000275a0
bool erase(std::uint32_t crc) {
    return registry().erase(crc) == 0;
}

std::size_t size() {
    return registry().size();
}

} // namespace resource_registry

// MA 0x001ff5f0
CachedResource* ResourceCache::load(const char* name, std::int32_t type) {
    CachedResource* resource = createResource(name, type); // slot 4
    if (resource != nullptr && !resource->loadResource(name)) {
        delete resource; // the resource's slot 0 with 1
        return nullptr;
    }
    return resource;
}

// MA 0x001ff670 ResourceCache::FindOrLoadByCrc (unit G27)
CachedResource* ResourceCache::findOrLoad(const char* name, bool* cached, std::int32_t type) {
    return e04pending::resourceCacheFindOrLoadByCrc(this, name, cached, type);
}

// MA 0x001ff630
bool ResourceCache::forget(CachedResource* resource) {
    resource_registry::erase(resource->crc());
    return true;
}

// MA 0x000268b0 (MA 0x00026bc0 deleting)
CachedResource::~CachedResource() {
    if (m_owner != nullptr) // OpenMA: a resource made without a cache (tests)
        m_owner->forget(this);
}

} // namespace ma::engine
