#pragma once

// Shared set-up of unit G29's tests: the process registry with every unit's
// factories, entities made in a library (and found through its UID map),
// entities that report a class whose port has not landed (triggers, movers,
// spawners, cameras), and an application that records its messages.

#include "engine/bootstrap/Registry.h"
#include "engine/moe/AppBase.h"
#include "engine/moe/MoeEntity.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/moe/MoeEntitySet.h"
#include "game/bootstrap/RegisterAll.h"

#include <gtest/gtest.h>

#include <functional>
#include <memory>
#include <string_view>
#include <vector>

// The helpers live in a namespace of their own: other units' test headers
// in the same executable define classes of the same names (one definition
// rule).
namespace ma::game::test::g29 {

// The process registry with every unit's factories, once.
inline void registerUnits() {
    static const bool registered = [] {
        registerAll(engine::registry());
        return true;
    }();
    (void)registered;
}

// Puts an entity made outside the library into it: owner and a UID in the
// UID map (not in the list), so that FindByUID finds it.
inline void join(engine::MoeEntityLibrary& library, engine::MoeEntity& e) {
    e.setLibrary(&library);
    e.setUid(library.allocateUid());
    library.registerUid(e);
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

// A set (MoeEntitySet) listing the entities.
inline engine::MoeEntitySet* makeSet(engine::MoeEntityLibrary& library,
                                     const std::vector<engine::MoeEntity*>& members) {
    auto* set = makeAs<engine::MoeEntitySet>(library, "MoeEntitySet");
    for (engine::MoeEntity* m : members)
        set->members().push_back(m->uid());
    return set;
}

// An entity whose class info is the registered class's (a class whose port
// has not landed), so that the actions' class tests take it for one.
class FakeEntity : public engine::MoeEntity {
public:
    explicit FakeEntity(std::string_view className) : m_info(engine::moeClassInfo(className)) {}
    const moe::ClassInfo* classInfo() const override { return m_info; }

private:
    const moe::ClassInfo* m_info;
};

// The application (0x368618) recording HandleMessage's arguments.
class RecordingApp : public engine::AppBase {
public:
    struct Message {
        int message;
        std::uintptr_t a;
        std::uintptr_t b;
    };
    std::uint32_t run() override { return 0; }
    std::uint32_t handleMessage(int message, std::uintptr_t a, std::uintptr_t b) override {
        messages.push_back({message, a, b});
        if (onMessage)
            onMessage(message, a, b);
        return 1;
    }
    std::vector<Message> messages;
    std::function<void(int, std::uintptr_t, std::uintptr_t)> onMessage;
};

} // namespace ma::game::test::g29
