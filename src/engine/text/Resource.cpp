#include "engine/text/Resource.h"

#include "core/Crc32.h"
#include "vfs/FileManager.h"
#include "vfs/StreamIO.h"

#include <map>
#include <vector>

namespace ma::engine {

namespace {

// The registry (0x0033d9b0, an STLport map from CRC to resource).
std::map<std::uint32_t, Resource*>& registry() {
    static std::map<std::uint32_t, Resource*> map;
    return map;
}

// MA 0x00026570 File::ComputeCrc(path, raw true): the CRC of the whole
// content (MA 0x00025820 StreamIO::ComputeCrc), 0 when the file does not open.
std::uint32_t computeCrc(vfs::FileManager* files, std::string_view path) {
    vfs::StreamIO stream;
    if (!stream.open(files, path, vfs::StreamIO::kRead | vfs::StreamIO::kRaw))
        return 0;
    if (stream.file() == nullptr)
        return 0;
    const std::vector<std::byte> data = stream.file()->readAll();
    return crc32::update(std::span<const std::byte>(data), crc32::kSeed);
}

} // namespace

// MA 0x00026880
Resource::Resource(ResourceCache* owner) : m_owner(owner) {}

// MA 0x000268b0 (and MA 0x00026bc0, the deleting destructor)
Resource::~Resource() {
    // OpenMA: a resource made without a cache (tests) has no one to tell.
    if (m_owner != nullptr)
        m_owner->unregister(this);
}

vfs::FileManager* Resource::fileManager() const {
    return m_owner != nullptr ? m_owner->fileManager() : nullptr;
}

// MA 0x001ff5f0
Resource* ResourceCache::create(std::string_view path, std::int32_t flags) {
    Resource* resource = construct(path, flags);
    if (resource != nullptr && !resource->load(path)) {
        delete resource;
        return nullptr;
    }
    return resource;
}

// MA 0x001ff670 ResourceCache::FindOrLoadByCrc
Resource* ResourceCache::findOrLoadByCrc(std::string_view path, bool* found, std::int32_t flags) {
    const std::uint32_t crc = fileContentCrc(m_files, path);
    if (crc == 0)
        return nullptr;
    Resource* resource = resource_registry::find(crc);
    if (resource == nullptr) {
        resource = create(path, flags);
        if (resource == nullptr)
            return nullptr;
        resource_registry::set(crc, resource);
        resource->setCrc(crc);
        *found = false;
        resource->addRef();
        return resource;
    }
    if (resource->isStale())
        resource->reload(&resource);
    *found = true;
    resource->addRef();
    return resource;
}

// MA 0x001ff630
bool ResourceCache::unregister(Resource* resource) {
    resource_registry::erase(resource->crc());
    return true;
}

namespace resource_registry {

// MA 0x00027680 (the map's operator[] inserts an empty entry for a CRC it
// lacks; OpenMA does not, which no lookup can tell apart)
Resource* find(std::uint32_t crc) {
    const auto it = registry().find(crc);
    return it != registry().end() ? it->second : nullptr;
}

// MA 0x000276a0
bool set(std::uint32_t crc, Resource* resource) {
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

// MA 0x00026640 File::GetCrc
std::uint32_t fileContentCrc(vfs::FileManager* files, std::string_view path) {
    if (path.empty() || files == nullptr)
        return 0;
    const std::string absolute = files->currentDirectory().makeAbsolute(path);
    if (files->packagesEnabled()) {
        const vfs::FileManager::Record* record = files->findFile(absolute);
        if (record == nullptr)
            return 0;
        if (record->crc != 0)
            return record->crc;
        // The original stores the computed CRC in the record; OpenMA's
        // records are read-only and computes it again each time.
        const std::shared_ptr<RandomAccessFile> file = files->openRecord(*record);
        if (file == nullptr)
            return 0;
        const std::vector<std::byte> data = file->readAll();
        return crc32::update(std::span<const std::byte>(data), crc32::kSeed);
    }
    return computeCrc(files, absolute);
}

} // namespace ma::engine
