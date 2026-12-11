#include "engine/bootstrap/Registry.h"

#include "core/Crc32.h"
#include "core/Log.h"
#include "moe/ClassRegistry.h"

#include <algorithm>

namespace ma::engine {
namespace {

constexpr std::size_t kNone = static_cast<std::size_t>(-1);

std::size_t familyIndex(moe::ClassFamily family) {
    return static_cast<std::size_t>(family);
}

} // namespace

std::uint32_t classId(std::string_view name) {
    return crc32::hashName(name, false);
}

Registry::Registry() {
    reset();
}

// The class registrations of the static-initialiser table, in slot order:
// MA 0x0001d670 RuntimeClass::Register and MA 0x0006d060
// EntityType::RegisterThunk (the same body as 0x0006cf50 EntityType::Register)
// as each slot's stub calls them; each pushes the class at the front of its
// family's list. The ids, parents and sizes are the moe
// module's (moe/ClassTables.h, which ports the registrars' hashing).
void Registry::reset() {
    for (auto& list : m_classes)
        list.clear();
    for (auto& index : m_index)
        index.clear();
    for (const StaticInitSlot& slot : staticInitTable()) {
        if (slot.kind != SlotKind::RuntimeClass && slot.kind != SlotKind::MoeClass)
            continue;
        const moe::ClassFamily family = familyOf(slot.kind);
        const moe::ClassInfo* info = moe::findClassByName(family, slot.name);
        if (!info) {
            // The generator checks every name against the moe table.
            log::error("registry: slot {} registers {}, which the class table lacks", slot.slot, slot.name);
            continue;
        }
        auto& list = m_classes[familyIndex(family)];
        m_index[familyIndex(family)].emplace(info->id, list.size());
        list.push_back({&slot, info});
    }
    m_moeFactories.assign(m_classes[familyIndex(moe::ClassFamily::Moe)].size(), nullptr);
    m_runtimeFactories.assign(m_classes[familyIndex(moe::ClassFamily::Runtime)].size(), nullptr);
    m_initialisers.clear();
}

std::size_t Registry::indexOf(moe::ClassFamily family, std::uint32_t id) const {
    const auto& index = m_index[familyIndex(family)];
    const auto it = index.find(id);
    return it == index.end() ? kNone : it->second;
}

const RegisteredClass* Registry::find(moe::ClassFamily family, std::uint32_t id) const {
    const std::size_t i = indexOf(family, id);
    return i == kNone ? nullptr : &m_classes[familyIndex(family)][i];
}

namespace {

template <class Factory>
bool attach(std::vector<Factory>& factories, std::size_t i, Factory factory, std::uint32_t id,
            std::string_view family) {
    if (i == kNone) {
        log::error("registry: {:#010x} is not a registered {} class", id, family);
        return false;
    }
    if (factories[i] && factories[i] != factory) {
        log::error("registry: {} class {:#010x} has a factory already", family, id);
        return false;
    }
    factories[i] = factory;
    return true;
}

} // namespace

bool Registry::setFactory(std::uint32_t id, MoeFactory factory) {
    return attach(m_moeFactories, indexOf(moe::ClassFamily::Moe, id), factory, id, "MoeClassInfo");
}

bool Registry::setFactory(std::uint32_t id, RuntimeFactory factory) {
    return attach(m_runtimeFactories, indexOf(moe::ClassFamily::Runtime, id), factory, id, "RuntimeClass");
}

bool Registry::replaceFactory(std::uint32_t id, RuntimeFactory factory) {
    const std::size_t i = indexOf(moe::ClassFamily::Runtime, id);
    if (i == kNone)
        return false;
    m_runtimeFactories[i] = factory;
    return true;
}

bool Registry::replaceFactory(std::uint32_t id, MoeFactory factory) {
    const std::size_t i = indexOf(moe::ClassFamily::Moe, id);
    if (i == kNone)
        return false;
    m_moeFactories[i] = factory;
    return true;
}

MoeFactory Registry::moeFactory(std::uint32_t id) const {
    const std::size_t i = indexOf(moe::ClassFamily::Moe, id);
    return i == kNone ? nullptr : m_moeFactories[i];
}

RuntimeFactory Registry::runtimeFactory(std::uint32_t id) const {
    const std::size_t i = indexOf(moe::ClassFamily::Runtime, id);
    return i == kNone ? nullptr : m_runtimeFactories[i];
}

bool Registry::addStaticInitialiser(int slot, std::uint32_t stub, std::string_view what,
                                    StaticInitialiserFn construct) {
    const auto table = staticInitTable();
    if (slot < 0 || static_cast<std::size_t>(slot) >= table.size() || !construct) {
        log::error("registry: no static-initialiser slot {} for {}", slot, what);
        return false;
    }
    const StaticInitSlot& s = table[static_cast<std::size_t>(slot)];
    if (s.kind != SlotKind::Constructor && s.kind != SlotKind::Data && s.kind != SlotKind::AtExit) {
        log::error("registry: slot {} ({}) is not a constructor slot", slot, what);
        return false;
    }
    if (s.stub != stub) {
        log::error("registry: slot {} has the stub {:#010x}, not {:#010x} ({})", slot, s.stub, stub, what);
        return false;
    }
    const auto at = std::ranges::lower_bound(m_initialisers, slot, {}, &StaticInitialiser::slot);
    if (at != m_initialisers.end() && at->slot == slot) {
        log::error("registry: slot {} has a static initialiser already ({}, now {})", slot, at->what, what);
        return false;
    }
    m_initialisers.insert(at, {slot, stub, what, construct});
    return true;
}

void Registry::runStaticInitialisers() const {
    for (const StaticInitialiser& init : m_initialisers)
        init.construct();
}

Registry& registry() {
    static Registry r;
    return r;
}

} // namespace ma::engine
