#include "moe/ClassRegistry.h"

#include "core/Crc32.h"

#include <algorithm>
#include <format>
#include <string>
#include <unordered_map>

namespace ma::moe {
namespace {

struct Index {
    std::unordered_map<std::uint32_t, const ClassInfo*> byId[2];
    std::unordered_map<std::string_view, const ClassInfo*> byName[2];
};

Index& index() {
    static Index idx = [] {
        Index i;
        for (const auto& c : classTable()) {
            const auto f = static_cast<std::size_t>(c.family);
            i.byId[f].emplace(c.id, &c);
            i.byName[f].emplace(c.name, &c);
        }
        return i;
    }();
    return idx;
}

const std::unordered_map<std::uint32_t, std::string>& patternKeys() {
    static const std::unordered_map<std::uint32_t, std::string> keys = [] {
        std::unordered_map<std::uint32_t, std::string> m;
        const auto add = [&m](std::string key) {
            const std::uint32_t hash = crc32::hashString(key);
            m.emplace(hash, std::move(key));
        };
        for (std::string_view pattern : keyPatterns()) {
            const auto at = pattern.find("%d");
            if (at == std::string_view::npos)
                continue;
            const std::string_view head = pattern.substr(0, at);
            const std::string_view tail = pattern.substr(at + 2);
            const auto at2 = tail.find("%d");
            if (at2 == std::string_view::npos) {
                for (int n = 0; n < kMaxKeyPatternIndex; ++n)
                    add(std::format("{}{}{}", head, n, tail));
                continue;
            }
            for (int n = 0; n < kMaxKeyPatternIndex2; ++n)
                for (int k = 0; k < kMaxKeyPatternIndex2; ++k)
                    add(std::format("{}{}{}{}{}", head, n, tail.substr(0, at2), k, tail.substr(at2 + 2)));
        }
        return m;
    }();
    return keys;
}

} // namespace

bool addExtensionClass(const ClassInfo& info) {
    Index& idx = index();
    const auto f = static_cast<std::size_t>(info.family);
    if (const auto it = idx.byId[f].find(info.id); it != idx.byId[f].end())
        return it->second == &info;
    if (idx.byName[f].contains(info.name))
        return false;
    idx.byId[f].emplace(info.id, &info);
    idx.byName[f].emplace(info.name, &info);
    return true;
}

const ClassInfo* findClass(ClassFamily family, std::uint32_t id) {
    const auto& m = index().byId[static_cast<std::size_t>(family)];
    const auto it = m.find(id);
    return it == m.end() ? nullptr : it->second;
}

const ClassInfo* findClassByName(ClassFamily family, std::string_view name) {
    const auto& m = index().byName[static_cast<std::size_t>(family)];
    const auto it = m.find(name);
    return it == m.end() ? nullptr : it->second;
}

bool isKindOf(ClassFamily family, std::uint32_t classId, std::uint32_t baseId) {
    if (family == ClassFamily::Runtime && baseId == 0)
        return false;
    // The registry has no cycles (every parent precedes its children in
    // Appendix A); the bound only guards against a broken table.
    const ClassInfo* info = findClass(family, classId);
    for (std::size_t depth = 0; info && depth < classTable().size(); ++depth) {
        if (info->id == baseId)
            return true;
        info = findClass(family, info->parentId);
    }
    return false;
}

std::optional<std::string> keyName(std::uint32_t hash) {
    const auto keys = keyTable();
    const auto it = std::lower_bound(keys.begin(), keys.end(), hash,
                                     [](const KeyName& k, std::uint32_t h) { return k.hash < h; });
    if (it != keys.end() && it->hash == hash)
        return std::string(it->name);
    const auto& patterns = patternKeys();
    if (const auto p = patterns.find(hash); p != patterns.end())
        return p->second;
    return std::nullopt;
}

std::optional<std::string_view> className(ClassFamily family, std::uint32_t id) {
    if (const ClassInfo* c = findClass(family, id))
        return c->name;
    return knownName(id);
}

std::optional<std::string_view> knownName(std::uint32_t hash) {
    for (const auto& k : knownNames())
        if (k.hash == hash)
            return k.name;
    return std::nullopt;
}

} // namespace ma::moe
