#include "vfs/FileCache.h"

namespace ma::vfs {

// Each function is the original's branch for a disabled cache (its enabled
// byte at +0 clear), which answers before looking at the path.

bool FileCache::request(std::string_view, bool, bool) {
    return true;
}

bool FileCache::isCached(std::string_view) const {
    return true;
}

float FileCache::getProgress(std::string_view) const {
    return 100.0f;
}

std::string FileCache::getCachedPath(std::string_view sourcePath) const {
    return std::string(sourcePath);
}

} // namespace ma::vfs
