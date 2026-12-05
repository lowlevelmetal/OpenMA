#include "moe/PropertyBag.h"

#include "core/Crc32.h"

namespace ma::moe {

std::uint32_t PropertyBag::hashKey(std::string_view key) {
    return crc32::update(key);
}

const Variant& PropertyBag::get(std::string_view key, const Variant& fallback) const {
    return getByHash(hashKey(key), fallback);
}

const Variant& PropertyBag::getByHash(std::uint32_t hash, const Variant& fallback) const {
    const Variant* v = find(hash);
    return v ? *v : fallback;
}

const Variant* PropertyBag::find(std::uint32_t hash) const {
    const auto it = m_index.find(hash);
    return it == m_index.end() ? nullptr : &m_entries[it->second].value;
}

bool PropertyBag::set(std::string_view key, Variant value) {
    return setByHash(hashKey(key), std::move(value));
}

bool PropertyBag::setByHash(std::uint32_t hash, Variant value) {
    const auto [it, inserted] = m_index.try_emplace(hash, m_entries.size());
    if (!inserted)
        return false;
    m_entries.push_back({hash, std::move(value)});
    return true;
}

std::uint32_t DBPropertyBag::hashKey(std::string_view name) {
    return crc32::hashName(name, false);
}

const Variant& DBPropertyBag::get(std::string_view name, const Variant& fallback) const {
    return getByHash(hashKey(name), fallback);
}

const Variant& DBPropertyBag::getByHash(std::uint32_t hash, const Variant& fallback) const {
    const Variant* v = find(hash);
    return v ? *v : fallback;
}

const Variant* DBPropertyBag::find(std::uint32_t hash) const {
    const auto it = m_entries.find(hash);
    return it == m_entries.end() ? nullptr : &it->second;
}

void DBPropertyBag::set(std::string_view name, Variant value) {
    setByHash(hashKey(name), std::move(value));
}

void DBPropertyBag::setByHash(std::uint32_t hash, Variant value) {
    const auto it = m_entries.find(hash);
    if (it == m_entries.end()) {
        m_entries.emplace(hash, std::move(value));
        return;
    }
    // MA 0x00023b70 Variant::Assign copies per source type and has no case for
    // None, so assigning a None value leaves the entry as it was.
    if (value.type() != VariantType::None)
        it->second = std::move(value);
}

} // namespace ma::moe
