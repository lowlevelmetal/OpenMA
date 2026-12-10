#pragma once

// The engine's resource caches and the resources they load (vtables map 7.4
// and 7.5): the cache root (vtable 0x31a834, 5 slots), whose subclasses are
// the texture, material and mesh managers, the animation manager and the
// font and text-table managers, and the cached resource (vtable 0x2e97d0, 8
// slots), the root of the fonts and text tables and the secondary interface
// at +0x04 of the textures, materials, meshes and vertex and index data.
//
// A cache makes a resource of a type (slot 4) and has it load a file (the
// resource's slot 4); FindOrLoadByCrc (slot 2) keeps one resource per file
// content CRC (File::GetCrc; the archives store it) in a process-wide
// registry, which a resource leaves when it is destroyed (it tells its cache,
// slot 3). Two paths holding the same bytes share one resource; a resource
// flagged unique is cloned instead of shared.
//
// The plan lists these bodies as foundation code (F:vfs 0x26880-0x26920,
// 0x26640 and 0x275a0-0x276a0, F:fmt 0x1ff5d0-0x1ff650) and FindOrLoadByCrc
// under unit G27, but none of them is in a foundation module and G27 is game
// code, which the engine cannot call. Units E04 and E05 ported them in
// parallel; the wave 3 merge keeps E04's names with E05's FindOrLoadByCrc and
// File::GetCrc (docs/parity/E04-textures-meshes.md, E05-materials.md).

#include "engine/core/RefCountedResource.h"

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace ma::vfs {
class FileManager;
}

namespace ma::engine {

class CachedResource;

// The cache root (vtable 0x31a834; 0x04 bytes).
class ResourceCache {
public:
    // MA 0x001ff5d0
    ResourceCache() = default;
    // slot 0: MA 0x001ff650 (deleting), MA 0x001ff5e0
    virtual ~ResourceCache() = default;
    ResourceCache(const ResourceCache&) = delete;
    ResourceCache& operator=(const ResourceCache&) = delete;

    // slot 1 MA 0x001ff5f0: a new resource of `type` (slot 4) that loads
    // `name` (the resource's slot 4); a resource that fails to load is
    // deleted and null returned.
    virtual CachedResource* load(const char* name, std::int32_t type);
    // slot 2 MA 0x001ff670 ResourceCache::FindOrLoadByCrc: the resource of
    // the file's content CRC with a new reference, loaded when there is none
    // (null when the file does not exist); `cached` tells which.
    virtual CachedResource* findOrLoad(const char* name, bool* cached, std::int32_t type);
    // slot 3 MA 0x001ff630: the resource's CRC removed from the registry.
    // True. Resources call it from their destructor.
    virtual bool forget(CachedResource* resource);
    // slot 4: a new resource of the type (pure).
    virtual CachedResource* createResource(const char* name, std::int32_t type) = 0;

    // OpenMA: the file manager the resources read through (the original's
    // file layer is a singleton).
    void setFileManager(vfs::FileManager* files) { m_files = files; }
    vfs::FileManager* fileManager() const { return m_files; }

private:
    vfs::FileManager* m_files = nullptr; // OpenMA
};

// The cached resource (vtable 0x2e97d0; 0x14 bytes): a reference-counted
// resource with its content CRC and its cache.
class CachedResource : public RefCountedResource {
public:
    // MA 0x00026880: no CRC, not unique, the cache.
    explicit CachedResource(ResourceCache* owner) : m_owner(owner) {}
    // slot 0: MA 0x00026bc0 (deleting), MA 0x000268b0: the cache forgets the
    // resource (slot 3).
    ~CachedResource() override;

    // slot 4: loads the file (pure).
    virtual bool loadResource(const char* name) = 0;
    // slot 5: lets go of what the file gave (the texture's MA 0x0003ed80;
    // the others' is the /OPT:ICF `return true`, MA 0x00011690) (pure).
    virtual bool unload() = 0;
    // slot 6: a new resource with this one's content (pure).
    virtual bool cloneResource(CachedResource** out) = 0;
    // slot 7 MA 0x00026910: whether every user gets its own copy (the
    // finder clones such a resource rather than sharing it).
    virtual bool isUnique() const { return m_unique; }

    // MA 0x00026920
    void setUnique(bool unique) { m_unique = unique; }
    std::uint32_t crc() const { return m_crc; }
    void setCrc(std::uint32_t crc) { m_crc = crc; }
    ResourceCache* owner() const { return m_owner; }
    // OpenMA: the cache's file manager (the original's file layer is a
    // singleton); null without a cache.
    vfs::FileManager* fileManager() const;

private:
    std::uint32_t m_crc = 0; // +0x08
    ResourceCache* m_owner;  // +0x0c
    bool m_unique = false;   // +0x10
};

// The registry of loaded resources by content CRC (the map at 0x366d34,
// whose operator[] is MA 0x00027600; nothing iterates it).
namespace resource_registry {
// MA 0x00027680: the resource filed under the CRC (null when none).
CachedResource* find(std::uint32_t crc);
// MA 0x000276a0: files the resource under the CRC (null clears the entry);
// true when it was null.
bool set(std::uint32_t crc, CachedResource* resource);
// MA 0x000275a0: removes the CRC's entry; true when there was none.
bool erase(std::uint32_t crc);
// MA 0x00027510: removes every entry.
void clear();
// OpenMA, for tests: the number of entries.
std::size_t size();
} // namespace resource_registry

// MA 0x00026640 File::GetCrc: the CRC of the file's content (the archive
// record's stored CRC when the packages are enabled), 0 when the file does
// not exist.
std::uint32_t fileContentCrc(vfs::FileManager* files, std::string_view path);

} // namespace ma::engine
