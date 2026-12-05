#pragma once

// Shared set-up of unit G02's tests: entities that report a given class (the
// classes whose ports have not landed yet), recording their Update and
// Execute calls.

#include "engine/moe/MoeEntity.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "game/bootstrap/RegisterAll.h"
#include "game/world/Game.h"
#include "game/world/World.h"
#include "moe/PropertyBag.h"

#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace ma::game::test {

// An entity of class `name` (its class info is the registered class's),
// appending its description to a shared log on Update and Execute. Not for
// a class whose port has landed when the code under test reads its members
// (MAEntity, MACorporal and their subclasses are cast to): use the class.
class FakeEntity : public engine::MoeEntity {
public:
    FakeEntity(std::string_view className, std::string description, std::vector<std::string>* log = nullptr)
        : m_info(engine::moeClassInfo(className)), m_log(log) {
        setDescription(description);
    }
    const moe::ClassInfo* classInfo() const override { return m_info; }
    void update(std::uint32_t dtMs) override {
        if (m_log)
            m_log->push_back("U:" + description() + ":" + std::to_string(dtMs));
    }
    void execute(std::uint32_t dtMs) override {
        if (m_log)
            m_log->push_back("X:" + description() + ":" + std::to_string(dtMs));
    }

private:
    const moe::ClassInfo* m_info;
    std::vector<std::string>* m_log;
};

// Owns fake entities that live outside a library's list (tree passes only
// follow the tree links).
class FakeTree {
public:
    engine::MoeEntity* add(std::string_view className, std::string description, engine::MoeEntity* parent,
                           std::vector<std::string>* log = nullptr) {
        auto e = std::make_unique<FakeEntity>(className, std::move(description), log);
        engine::MoeEntity* raw = e.get();
        if (parent)
            raw->attachTo(parent, true);
        m_owned.push_back(std::move(e));
        return raw;
    }
    // Detaches everything before the entities go (their destructors expect
    // no tree).
    ~FakeTree() {
        for (auto& e : m_owned) {
            e->setParent(nullptr);
            e->setSibling(nullptr);
            e->setChild(nullptr);
        }
    }

private:
    std::vector<std::unique_ptr<FakeEntity>> m_owned;
};

// The children's descriptions, in order.
inline std::vector<std::string> childNames(const engine::MoeEntity& parent) {
    std::vector<std::string> out;
    for (const engine::MoeEntity* c = parent.child(); c; c = c->sibling())
        out.push_back(c->description());
    return out;
}

// The process registry filled as at start (every landed unit's factories).
inline void registerGame() {
    static const bool done = [] {
        registerAll(engine::registry());
        return true;
    }();
    (void)done;
}

// A clean World and game state for each test.
class WorldTest : public ::testing::Test {
protected:
    void SetUp() override {
        registerGame();
        World::destroy();
        game_state::reset();
    }
    void TearDown() override {
        World::destroy();
        game_state::reset();
    }
};

} // namespace ma::game::test
