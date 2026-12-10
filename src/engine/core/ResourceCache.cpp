#include "engine/core/ResourceCache.h"

#include "core/Crc32.h"
#include "vfs/FileManager.h"
#include "vfs/Path.h"

#include <map>

namespace ma::engine {

namespace {

// The content cache (0x366d34): an STLport map, ordered by CRC.
std::map<std::uint32_t, Resource*>& contentMap() {
    static std::map<std::uint32_t, Resource*> map;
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

// MA 0x00026880
Resource::Resource(ResourceCache* owner) : m_owner(owner) {}

// MA 0x000268b0
Resource::~Resource() {
    // OpenMA: the original calls through the owner unchecked.
    if (m_owner != nullptr)
        m_owner->remove(this);
}

namespace contentcache {

// MA 0x00027680, MA 0x00027600
Resource* find(std::uint32_t crc) {
    return contentMap()[crc];
}

// MA 0x000276a0
bool set(std::uint32_t crc, Resource* resource) {
    contentMap()[crc] = resource;
    return resource == nullptr;
}

// MA 0x000275a0
bool erase(std::uint32_t crc) {
    return contentMap().erase(crc) == 0;
}

// MA 0x00027510
void clear() {
    contentMap().clear();
}

std::size_t size() {
    return contentMap().size();
}

} // namespace contentcache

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
Resource* ResourceCache::load(const char* path, std::int32_t a2) {
    Resource* resource = create(path, a2);
    if (resource != nullptr && !resource->loadFile(path)) {
        delete resource; // slot 0, the deleting destructor
        return nullptr;
    }
    return resource;
}

// MA 0x001ff670 ResourceCache::FindOrLoadByCrc
Resource* ResourceCache::findOrLoad(const char* path, bool* cached, std::int32_t a3) {
    const std::uint32_t crc = fileContentCrc(m_files, path != nullptr ? path : "");
    if (crc == 0)
        return nullptr;
    Resource* resource = contentcache::find(crc);
    if (resource == nullptr) {
        Resource* loaded = load(path, a3); // slot 1
        if (loaded == nullptr)
            return nullptr;
        contentcache::set(crc, loaded);
        loaded->setContentCrc(crc);
        *cached = false;
        loaded->addRef();
        return loaded;
    }
    if (resource->isUnique()) {
        resource->cloneResource(&resource);
        // OpenMA: the original references a failed clone (null) unchecked.
        if (resource == nullptr)
            return nullptr;
    }
    *cached = true;
    resource->addRef();
    return resource;
}

// MA 0x001ff630
bool ResourceCache::remove(Resource* resource) {
    contentcache::erase(resource->contentCrc());
    return true;
}

} // namespace ma::engine
