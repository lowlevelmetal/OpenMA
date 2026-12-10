#include "engine/core/ResourceCache.h"

#include "core/Crc32.h"
#include "vfs/FileManager.h"
#include "vfs/Path.h"

#include <map>

namespace ma::engine {

namespace {

// The registry (0x366d34): an STLport map, ordered by CRC.
std::map<std::uint32_t, CachedResource*>& registry() {
    static std::map<std::uint32_t, CachedResource*> map;
    return map;
}

// MA 0x00026570 File::ComputeCrc (with the "raw" open the caller asks for):
// the engine CRC of the whole content, 0 when nothing opens.
std::uint32_t contentCrcOf(const std::shared_ptr<RandomAccessFile>& file) {
    if (file == nullptr)
        return 0;
    const std::vector<std::byte> bytes = file->readAll();
    return crc32::update(bytes);
}

} // namespace

namespace resource_registry {

// MA 0x00027680, MA 0x00027600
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

// MA 0x00027510
void clear() {
    registry().clear();
}

std::size_t size() {
    return registry().size();
}

} // namespace resource_registry

// MA 0x00026640 File::GetCrc
std::uint32_t fileContentCrc(vfs::FileManager* files, std::string_view path) {
    if (path.empty())
        return 0;
    const std::string cwd = files != nullptr ? files->currentDirectory().get() : std::string("\\");
    const std::string absolute = vfs::path::makeAbsolute(path, cwd);
    if (files != nullptr && files->packagesEnabled()) {
        const vfs::FileManager::Record* record = files->findFile(absolute);
        if (record == nullptr)
            return 0;
        // The original computes a missing CRC once and keeps it in the
        // record; the archives store every file's.
        if (record->crc != 0)
            return record->crc;
        return contentCrcOf(files->openRecord(*record));
    }
    if (files == nullptr)
        return 0;
    return contentCrcOf(files->openDriveFile(absolute));
}

// MA 0x001ff5f0
CachedResource* ResourceCache::load(const char* name, std::int32_t type) {
    CachedResource* resource = createResource(name, type); // slot 4
    if (resource != nullptr && !resource->loadResource(name)) {
        delete resource; // the resource's slot 0 with 1
        return nullptr;
    }
    return resource;
}

// MA 0x001ff670 ResourceCache::FindOrLoadByCrc
CachedResource* ResourceCache::findOrLoad(const char* name, bool* cached, std::int32_t type) {
    const std::uint32_t crc = fileContentCrc(m_files, name != nullptr ? name : "");
    if (crc == 0)
        return nullptr;
    CachedResource* resource = resource_registry::find(crc);
    if (resource == nullptr) {
        CachedResource* loaded = load(name, type); // slot 1
        if (loaded == nullptr)
            return nullptr;
        resource_registry::set(crc, loaded);
        loaded->setCrc(crc);
        *cached = false;
        loaded->addRef();
        return loaded;
    }
    if (resource->isUnique()) {
        resource->cloneResource(&resource); // slot 6
        // OpenMA: the original references a failed clone (null) unchecked.
        if (resource == nullptr)
            return nullptr;
    }
    *cached = true;
    resource->addRef();
    return resource;
}

// MA 0x001ff630
bool ResourceCache::forget(CachedResource* resource) {
    resource_registry::erase(resource->crc());
    return true;
}

// MA 0x000268b0 (MA 0x00026bc0 deleting)
CachedResource::~CachedResource() {
    if (m_owner != nullptr) // OpenMA: a resource made without a cache (tests); the original calls unchecked
        m_owner->forget(this);
}

vfs::FileManager* CachedResource::fileManager() const {
    return m_owner != nullptr ? m_owner->fileManager() : nullptr;
}

} // namespace ma::engine
