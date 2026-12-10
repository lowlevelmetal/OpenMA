#pragma once

// The engine's file resources and the caches that load them (vtables map 7.4
// and 8.1): a Resource (vtable 0x2e97d0, 8 slots, 0x14 bytes) is a reference-
// counted object loaded from one file, known by the CRC-32 of that file's
// content; a ResourceCache (vtable 0x31a834, 5 slots, 4 bytes) makes them.
// Fonts and text tables (unit E06), textures and meshes (unit E04) are
// resources; the text, font, texture and mesh managers are caches.
//
// All caches share one registry from content CRC to resource (a map at
// 0x0033d9b0 behind MA 0x00027600): a cache asked for a file whose content
// is already loaded, by any cache, hands out that resource again. Two
// identical files (the disc stores identical files once, e.g. the Japanese
// Persistent.mgText is the English one) therefore share one resource.
//
// Ownership: the plan gives the base functions to the foundation modules
// (0x00026880-0x00026bc0, 0x00027600-0x000276a0 and File::GetCrc 0x00026640
// to vfs; 0x001ff5d0-0x001ff650 to fmt) and ResourceCache::FindOrLoadByCrc
// (0x001ff670) to unit G27, but they are engine classes (they derive from
// E01's RefCountedResource, and engine code calls slot 2): unit E06 ports them
// here for its fonts and text tables (see its parity record).

#include "engine/core/RefCountedResource.h"

#include <cstdint>
#include <string_view>

namespace ma::vfs {
class FileManager;
}

namespace ma::engine {

class ResourceCache;

class Resource : public RefCountedResource {
public:
    // MA 0x00026880: no reference (MA 0x0002d760), CRC 0, not stale, kept by
    // `owner`.
    explicit Resource(ResourceCache* owner);
    // slot 0: MA 0x00026bc0 (deleting), MA 0x000268b0: the owner's slot 3
    // (unregister) is told first.
    ~Resource() override;

    // slot 4 (+0x10): loads the resource from `path` (pure in the base).
    virtual bool load(std::string_view path) = 0;
    // slot 5 (+0x14): frees what load made (pure in the base).
    virtual bool unload() = 0;
    // slot 6 (+0x18): MA 0x0021cca0 (an /OPT:ICF `return false` shared by 24
    // slots): a stale resource is asked to reload itself, possibly replacing
    // `*self`. No resource class of the game overrides it.
    virtual bool reload(Resource** /*self*/) { return false; }
    // slot 7 (+0x1c) MA 0x00026910: whether the resource is stale (+0x10;
    // nothing in the executable sets it).
    virtual bool isStale() const { return m_stale; }

    // +0x08: the CRC of the file it was loaded from (FindOrLoadByCrc).
    std::uint32_t crc() const { return m_crc; }
    void setCrc(std::uint32_t crc) { m_crc = crc; }
    ResourceCache* owner() const { return m_owner; }

    // OpenMA: the owner's file manager (the original's singleton).
    vfs::FileManager* fileManager() const;

private:
    std::uint32_t m_crc = 0; // +0x08
    ResourceCache* m_owner;  // +0x0c
    bool m_stale = false;    // +0x10
};

class ResourceCache {
public:
    // MA 0x001ff5d0
    ResourceCache() = default;
    // slot 0: MA 0x001ff650 (deleting), MA 0x001ff5e0 (the destructor body,
    // which only restores the vtable).
    virtual ~ResourceCache() = default;
    ResourceCache(const ResourceCache&) = delete;
    ResourceCache& operator=(const ResourceCache&) = delete;

    // slot 1 (+0x04) MA 0x001ff5f0: a new resource (slot 4) loaded from
    // `path` (its slot 4); deleted again, and null returned, when the load
    // fails.
    virtual Resource* create(std::string_view path, std::int32_t flags);
    // slot 2 (+0x08) MA 0x001ff670 ResourceCache::FindOrLoadByCrc: by the
    // CRC of the file's content (File::GetCrc; null for 0, `found` untouched):
    // the registered resource when there is one (reloaded first when stale,
    // `*found` true), else a new one made by slot 1, registered under the
    // CRC, which it keeps (`*found` false; null when it fails). The resource
    // returned has one more reference.
    virtual Resource* findOrLoadByCrc(std::string_view path, bool* found, std::int32_t flags);
    // slot 3 (+0x0c) MA 0x001ff630: the resource's CRC leaves the registry.
    // Returns true.
    virtual bool unregister(Resource* resource);
    // slot 4 (+0x10): a new, empty resource of the cache's class (pure).
    virtual Resource* construct(std::string_view path, std::int32_t flags) = 0;

    // OpenMA: the file manager the resources load through (the original's
    // FileManager::Get singleton).
    void setFileManager(vfs::FileManager* files) { m_files = files; }
    vfs::FileManager* fileManager() const { return m_files; }

private:
    vfs::FileManager* m_files = nullptr; // OpenMA
};

// The registry of loaded resources by content CRC (MA 0x00027600 the map's
// operator[], 0x0033d9b0 the map).
namespace resource_registry {
// MA 0x00027680: the resource registered under `crc`, or null.
Resource* find(std::uint32_t crc);
// MA 0x000276a0: registers `resource` under `crc` (replacing any); returns
// whether `resource` is null.
bool set(std::uint32_t crc, Resource* resource);
// MA 0x000275a0: forgets `crc`; returns whether nothing was registered
// under it.
bool erase(std::uint32_t crc);
// OpenMA, for tests: how many CRCs are registered.
std::size_t size();
} // namespace resource_registry

// MA 0x00026640 File::GetCrc: the engine CRC-32 of a file's content, 0 for an
// empty path or a file that is not found. The path is made absolute; with
// the packages on, the record the packages hold for it gives the CRC
// (computed from its content when the record has none) and a path they do
// not hold gives 0; with them off the file is opened raw and read whole (MA
// 0x00026570 File::ComputeCrc). `files` is the file manager (the original's
// singleton); without one the CRC is 0 (OpenMA).
std::uint32_t fileContentCrc(vfs::FileManager* files, std::string_view path);

} // namespace ma::engine
