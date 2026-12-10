#pragma once

// The engine's named, cached resources (vtables map 7.4, 7.5): the resource
// interface every material, texture, mesh and font carries (vtable 0x2e97d0,
// 8 slots, a RefCountedResource with the content CRC it was cached under, the
// cache that made it and a "unique" flag), the process-wide content cache
// that maps a file's content CRC to the resource loaded from it (an STLport
// map at 0x366d34), and the root of the resource caches (vtable 0x31a834, 5
// slots: MaterialManager, TextureManager, the mesh manager, AnimationMgr).
//
// The cache is keyed by File::GetCrc, the CRC of the file's content (the
// archives store it), so two paths holding the same bytes share one
// resource; a resource flagged unique is cloned instead of shared.
//
// Ported by unit E05 (MaterialManager is the first cache to land). The plan
// lists these bodies as foundation-owned (F:vfs 0x26880-0x26920 and
// 0x275a0-0x276a0, F:fmt 0x1ff5d0-0x1ff650) and FindOrLoadByCrc under unit
// G27, but none of them is in a foundation module and G27 is game code,
// which the engine cannot call: see docs/parity/E05-materials.md.

#include "engine/core/RefCountedResource.h"

#include <cstdint>
#include <string_view>

namespace ma::vfs {
class FileManager;
}

namespace ma::engine {

class ResourceCache;

// The resource interface (vtable 0x2e97d0; constructor MA 0x00026880,
// destructor MA 0x000268b0): slots 0-3 are RefCountedResource's, 4 LoadFile,
// 5 (true in every class that fills it; no caller found), 6 Clone (a new
// resource with this one's settings, for a unique resource the cache hands
// out), 7 IsUnique.
class Resource : public RefCountedResource {
public:
    // MA 0x00026880: no CRC, not unique, `owner` the cache that removes it
    // from the content cache when it is destroyed.
    explicit Resource(ResourceCache* owner);
    // MA 0x000268b0: the owner's slot 3 (Remove) first.
    ~Resource() override;

    // slot 4 (+0x10)
    virtual bool loadFile(const char* path) = 0;
    // slot 5 (+0x14)
    virtual bool slot5() = 0;
    // slot 6 (+0x18): the copy, or null.
    virtual bool cloneResource(Resource** out) = 0;
    // slot 7 (+0x1c) MA 0x00026910
    virtual bool isUnique() const { return m_unique; }

    // MA 0x00026920
    void setUnique(bool unique) { m_unique = unique; }
    std::uint32_t contentCrc() const { return m_crc; }
    void setContentCrc(std::uint32_t crc) { m_crc = crc; }
    ResourceCache* owner() const { return m_owner; }

private:
    std::uint32_t m_crc = 0;          // +0x08
    ResourceCache* m_owner = nullptr; // +0x0c
    bool m_unique = false;            // +0x10
};

// The content cache (the map at 0x366d34, cleared by MA 0x00027510).
namespace contentcache {
// MA 0x00027680 (through MA 0x00027600, the map's operator[]): the resource
// cached under `crc`; a missing key is inserted with no resource, as the
// original's lookup does.
Resource* find(std::uint32_t crc);
// MA 0x000276a0: `resource` cached under `crc`. True when it is null.
bool set(std::uint32_t crc, Resource* resource);
// MA 0x000275a0: the key removed. True when nothing was removed.
bool erase(std::uint32_t crc);
// MA 0x00027510: every key removed.
void clear();
// OpenMA (tests): the number of keys.
std::size_t size();
} // namespace contentcache

// MA 0x00026640 File::GetCrc: 0 for an empty path; with the packages on,
// the CRC of the content of the package file at the absolute path (0 when
// no package holds it); otherwise the CRC of the drive file's content (MA
// 0x00026570 File::ComputeCrc, 0 when it does not open). The original's
// file-access callback (0x366398) is not called (OpenMA has no such hook).
std::uint32_t fileContentCrc(vfs::FileManager* files, std::string_view path);

// The root of the resource caches (vtable 0x31a834; constructor MA
// 0x001ff5d0).
class ResourceCache {
public:
    ResourceCache() = default;
    ResourceCache(const ResourceCache&) = delete;
    ResourceCache& operator=(const ResourceCache&) = delete;

    // slot 0: MA 0x001ff650 (deleting), body MA 0x001ff5e0.
    virtual ~ResourceCache() = default;
    // slot 1 (+0x04) MA 0x001ff5f0: CreateResource (slot 4), then the new
    // resource's LoadFile; a resource that does not load is deleted. Null
    // when either fails.
    virtual Resource* load(const char* path, std::int32_t a2);
    // slot 2 (+0x08) MA 0x001ff670 ResourceCache::FindOrLoadByCrc: the
    // resource cached under the file's content CRC, or loaded (slot 1),
    // cached and given the CRC; a cached unique resource is cloned (its
    // slot 6). Every resource handed out gets a reference; `cached` says
    // whether it came from the cache (left as it was when nothing is
    // found). Null when the file has no CRC or nothing loads.
    virtual Resource* findOrLoad(const char* path, bool* cached, std::int32_t a3);
    // slot 3 (+0x0c) MA 0x001ff630: the resource's CRC removed from the
    // content cache. Returns true.
    virtual bool remove(Resource* resource);
    // slot 4 (+0x10): a new, empty resource for the file (pure in the root).
    virtual Resource* create(const char* path, std::int32_t a2) = 0;

    // OpenMA: the file manager the CRCs are read through (the original's
    // is a singleton).
    void setFileManager(vfs::FileManager* files) { m_files = files; }
    vfs::FileManager* fileManager() const { return m_files; }

private:
    vfs::FileManager* m_files = nullptr; // OpenMA
};

} // namespace ma::engine
