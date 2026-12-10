#include "engine/text/TextManager.h"

#include "engine/core/Memory.h"
#include "engine/text/TextTable.h"
#include "engine/text/mgFont.h"
#include "vfs/FileManager.h"
#include "vfs/Path.h"

#include <array>
#include <optional>
#include <string>

namespace ma::engine {

namespace {

mem::Heap* g_textManagerHeap = nullptr; // 0x00525ea4
mem::Heap* g_fontManagerHeap = nullptr; // 0x00525ea8

// The current-directory stack the managers push their folders on (the
// original's global one; OpenMA's is the file manager's). Without a file
// manager there is nothing to push.
vfs::CurrentDirectory* currentDirectory(const ResourceCache& cache) {
    return cache.fileManager() != nullptr ? &cache.fileManager()->currentDirectory() : nullptr;
}

// MA 0x000285f0 Path::Split(path, 0, name, 0, 0): the file name and
// extension.
std::string fileNameOf(std::string_view path) {
    const std::optional<vfs::path::Split> parts = vfs::path::split(path);
    return parts ? parts->file : std::string();
}

} // namespace

// MA 0x00201200 GetLanguageName (the table at 0x00350060)
const char* languageFolder(std::int32_t language) {
    static constexpr std::array<const char*, 5> kNames = {"Undefined", "English", "Japanese", "German",
                                                          "French"};
    if (language < 1 || language > 4)
        return kNames[0];
    return kNames[static_cast<std::size_t>(language)];
}

LanguageResourceCache::~LanguageResourceCache() = default;

// MA 0x0021c780
bool LanguageResourceCache::forget(CachedResource* resource) {
    ResourceCache::forget(resource);
    for (auto it = m_resources.begin(); it != m_resources.end(); ++it) {
        if (*it == resource) {
            m_resources.erase(it);
            return true;
        }
    }
    return false;
}

// MA 0x0021ca10
bool LanguageResourceCache::setLanguage(std::int32_t language) {
    if (language > 0 && language < 5) {
        m_language = language;
        return true;
    }
    return false;
}

// MA 0x0021ca30
bool LanguageResourceCache::deleteAll() {
    while (!m_resources.empty()) {
        CachedResource* resource = m_resources.front();
        if (resource == nullptr) {
            // OpenMA: the original would spin here; a null entry cannot be
            // added (loadInto stores only what it loaded).
            m_resources.pop_front();
            continue;
        }
        delete resource; // its destructor takes it off the list (forget)
    }
    return true;
}

// The shared tail of MA 0x0021c900 and MA 0x0021cb90.
bool LanguageResourceCache::loadInto(std::string_view name, CachedResource** out, std::int32_t flags) {
    bool found = false;
    CachedResource* resource = findOrLoad(std::string(name).c_str(), &found, flags);
    if (resource == nullptr)
        return false;
    *out = resource;
    if (!found)
        m_resources.push_back(resource);
    return true;
}

// MA 0x0021c7d0
TextManager::TextManager() {
    mem::createHeapOnce(g_textManagerHeap, 0x7fffffff, "Text\\TextManager");
}

// MA 0x0021c860 (and MA 0x0021c8e0, the deleting destructor)
TextManager::~TextManager() {
    if (!resources().empty())
        deleteAll();
}

// MA 0x0021c690
CachedResource* TextManager::createResource(const char* /*name*/, std::int32_t /*type*/) {
    return new TextTable(this);
}

// MA 0x0021c700 TextManager::GetString
const char16_t* TextManager::getString(std::uint32_t id) const {
    for (CachedResource* resource : resources()) {
        const char16_t* text = static_cast<const TextTable*>(resource)->find(id);
        if (text != nullptr)
            return text;
    }
    return u"NULL";
}

// MA 0x0021c740
void TextManager::forEachString(bool (*visit)(std::uint32_t, std::u16string_view, void*),
                                void* context) const {
    if (visit == nullptr)
        return;
    for (CachedResource* resource : resources()) {
        if (!static_cast<const TextTable*>(resource)->forEach(visit, context))
            return;
    }
}

// MA 0x0021c900 TextManager::LoadTable
bool TextManager::loadTable(std::string_view path, TextTable** out) {
    if (path.empty())
        return false;
    const std::string name = fileNameOf(path);
    vfs::CurrentDirectory* cwd = currentDirectory(*this);
    if (cwd != nullptr) {
        cwd->push("Text");
        cwd->push(languageFolder(language()));
    }
    CachedResource* resource = nullptr;
    const bool loaded = loadInto(name, &resource, 0);
    if (loaded)
        *out = static_cast<TextTable*>(resource);
    if (cwd != nullptr) {
        cwd->pop();
        cwd->pop();
    }
    return loaded;
}

// MA 0x0021ca60
FontManager::FontManager() {
    mem::createHeapOnce(g_fontManagerHeap, 0x7fffffff, "Text\\FontMgr");
}

// MA 0x0021caf0 (and MA 0x0021cb70, the deleting destructor)
FontManager::~FontManager() {
    if (!resources().empty())
        deleteAll();
}

// MA 0x0021c9a0
CachedResource* FontManager::createResource(const char* /*name*/, std::int32_t /*type*/) {
    return new mgFont(this);
}

// MA 0x0021cb90 FontManager::LoadFont
bool FontManager::loadFont(std::string_view path, mgFont** out, bool asIs) {
    if (path.empty())
        return false;
    vfs::CurrentDirectory* cwd = asIs ? nullptr : currentDirectory(*this);
    std::string name(path);
    if (!asIs) {
        name = fileNameOf(path);
        if (cwd != nullptr) {
            cwd->push("Fonts");
            cwd->push(languageFolder(language()));
        }
    }
    CachedResource* resource = nullptr;
    const bool loaded = loadInto(name, &resource, 0);
    if (loaded)
        *out = static_cast<mgFont*>(resource);
    if (cwd != nullptr) {
        cwd->pop();
        cwd->pop();
    }
    return loaded;
}

} // namespace ma::engine
