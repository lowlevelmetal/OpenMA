#pragma once

// The engine's cache of packed archives on the Xbox's utility drive
// (FileCache, MA 0x00021160-0x00021d00, with the FileCopy thread
// MA 0x00029050-0x00029fb0). The original copies each packed .mgf from the
// DVD to Z:\%08x.cache, inflating it on the way, while a movie or the
// loading screen plays, and mounts the copy. OpenMA reads the packed
// archives in place (vfs::PackedMgf, FileManager::addPackage), so the cache
// is the original's own cache-disabled case: every request is satisfied at
// once and a cached path is the source path. The API stays so the code that
// waits on it (the intro and the loading screen's progress bar) ports
// unchanged.

#include <string>
#include <string_view>

namespace ma::vfs {

class FileCache {
public:
    // MA 0x00021bc0 FileCache::Request(path, pin, throttle): queue the copy.
    bool request(std::string_view sourcePath, bool pin = false, bool throttle = false);
    // MA 0x000217b0 FileCache::IsCached
    bool isCached(std::string_view sourcePath) const;
    // MA 0x00021800 FileCache::GetProgress: percent copied, 0 to 100.
    float getProgress(std::string_view sourcePath) const;
    // MA 0x00021720 FileCache::GetCachedPath: the path to mount.
    std::string getCachedPath(std::string_view sourcePath) const;
};

} // namespace ma::vfs
