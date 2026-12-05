#pragma once

// Shared set-up of unit G22's tests: the process registry with every unit's
// factories (game::registerAll), entities made in a library, and probes that
// reach the modifiers' protected state.

#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntity.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/scene/SceneNode.h"
#include "game/bootstrap/RegisterAll.h"
#include "game/subobj/MAModSubObject.h"

#include <gtest/gtest.h>

#include <string_view>

namespace ma::game::test {

// The process registry with every unit's factories, once.
inline void registerUnits() {
    static const bool registered = [] {
        registerAll(engine::registry());
        return true;
    }();
    (void)registered;
}

// An entity of the class, created by the library (its factory), with a UID
// entered in the library's UID map.
inline engine::MoeEntity* make(engine::MoeEntityLibrary& library, std::string_view className) {
    engine::MoeEntity* e = library.createEntity(engine::classId(className));
    e->setUid(library.allocateUid());
    library.registerUid(*e);
    return e;
}

template <class T>
T* makeAs(engine::MoeEntityLibrary& library, std::string_view className) {
    engine::MoeEntity* e = make(library, className);
    EXPECT_TRUE(e->isExactly(engine::classId(className))) << className;
    return static_cast<T*>(e);
}

// A modifier made by the test (not through the factory) that can reach its
// protected state. join() puts it in a library (owner and UID) without
// listing it, so that its target is found through the library's UID map.
template <class Modifier>
struct Probe : Modifier {
    void join(engine::MoeEntityLibrary& library) {
        this->setLibrary(&library);
        this->setUid(library.allocateUid());
        library.registerUid(*this);
    }
    // Binds to a node the way BindNode does once the target's model found it
    // (the model is MACorporal's, not ported yet): the listener joins the
    // node's observers and no bind is pending any more.
    void bindTo(engine::SceneNode* node) {
        node->attachObserver(&this->m_listener);
        this->m_node = node;
        this->m_listening = true;
        this->m_bindPending = false;
    }
    bool enabledFlag() const { return this->m_enabled; }
    // Members of some modifiers only (instantiated where used).
    void setOffset(const Vec3& v) { this->m_offset = v; }
    void setEffect(engine::SceneNode* effect) { this->m_effect = effect; }
    void setWarningLevel(std::int32_t level) { this->m_warningLevel = level; }
    void setDamageWindow(std::int32_t min, std::int32_t max) {
        this->m_minDamagePercent = min;
        this->m_maxDamagePercent = max;
    }
};

} // namespace ma::game::test
