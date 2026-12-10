#pragma once

// The text manager (Text\TextManager; vtable 0x32073c, 5 slots, 0xc bytes)
// and the font manager (Text\FontMgr; vtable 0x320760, 5 slots, 0xc bytes):
// resource caches that load the string tables and the fonts of one language
// (World+0x50 and World+0x30; frontend map 9). Both keep the resources they
// loaded in a list and share their slot 3 and two methods (one body each in
// the original): OpenMA gives them a common base for these.
//
// Tables are read from Text\<language>\<name> and fonts from
// Fonts\<language>\<name>: the manager pushes the two folders as the current
// directory around the load, and keeps only the file name of the path it is
// given. The language is the original's code: 1 English, 2 Japanese, 3
// German, 4 French (MA 0x00201200 GetLanguageName).

#include "engine/core/ResourceCache.h"

#include <cstdint>
#include <list>
#include <string_view>

namespace ma::engine {

class TextTable;
class mgFont;

// The language's folder name (MA 0x00201200 GetLanguageName, the table at
// 0x00350060); "Undefined" outside 1..4. (Code 0, the console's language,
// is never asked for by the managers.)
const char* languageFolder(std::int32_t language);

class LanguageResourceCache : public ResourceCache {
public:
    // The list made and the language set to 1 (English), as both
    // constructors do.
    LanguageResourceCache() = default;
    ~LanguageResourceCache() override;

    // slot 3 (+0x0c) MA 0x0021c780 (both classes): the base's forget
    // (MA 0x001ff630), then the resource taken off the list; true when it was
    // on it.
    bool forget(CachedResource* resource) override;

    // MA 0x0021ca10 (TextManager::SetLanguage, also called on the font
    // manager): the language, when it is 1..4; false (unchanged) otherwise.
    bool setLanguage(std::int32_t language);
    std::int32_t language() const { return m_language; }

    // MA 0x0021ca30: every resource on the list deleted (not released: what
    // still holds one keeps a dangling pointer, as in the original); each
    // leaves the list through its destructor. Returns true.
    bool deleteAll();

    const std::list<CachedResource*>& resources() const { return m_resources; }

protected:
    // What LoadTable and LoadFont share: *out the resource found or loaded
    // by `name` (findOrLoadByCrc), appended to the list when it was not
    // registered already. False when nothing was loaded.
    bool loadInto(std::string_view name, CachedResource** out, std::int32_t flags);

private:
    std::list<CachedResource*> m_resources; // +0x04
    std::int32_t m_language = 1;            // +0x08
};

class TextManager : public LanguageResourceCache {
public:
    // MA 0x0021c7d0: the base, the empty list, the "Text\TextManager" heap
    // made if missing, English.
    TextManager();
    // slot 0: MA 0x0021c8e0 (deleting), MA 0x0021c860: every table deleted
    // when there are any (MA 0x0021ca30), the list emptied.
    ~TextManager() override;

    // slot 4 (+0x10) MA 0x0021c690: a new TextTable (300 bytes from the
    // "Text\TextManager" heap).
    CachedResource* createResource(const char* name, std::int32_t type) override;

    // MA 0x0021c700 TextManager::GetString: the string of `id` in the first
    // table on the list that has it; u"NULL" when none has.
    const char16_t* getString(std::uint32_t id) const;
    // MA 0x0021c740: TextTable::forEach (MA 0x0021cc50) on every table, in
    // list order; nothing for a null callback.
    void forEachString(bool (*visit)(std::uint32_t, std::u16string_view, void*), void* context) const;
    // MA 0x0021c900 TextManager::LoadTable: Text\<language>\<file name of
    // `path`>; false for an empty path or a table that does not load.
    bool loadTable(std::string_view path, TextTable** out);
};

class FontManager : public LanguageResourceCache {
public:
    // MA 0x0021ca60: the base, the empty list, the "Text\FontMgr" heap made
    // if missing, English.
    FontManager();
    // slot 0: MA 0x0021cb70 (deleting), MA 0x0021caf0: every font deleted
    // when there are any (MA 0x0021ca30), the list emptied.
    ~FontManager() override;

    // slot 4 (+0x10) MA 0x0021c9a0: a new mgFont (0x24 bytes from the
    // "Text\FontMgr" heap).
    CachedResource* createResource(const char* name, std::int32_t type) override;

    // MA 0x0021cb90 FontManager::LoadFont: unless `asIs`, the file name of
    // `path` in Fonts\<language>\ (the folders pushed around the load);
    // false for an empty path or a font that does not load.
    bool loadFont(std::string_view path, mgFont** out, bool asIs);
};

} // namespace ma::engine
