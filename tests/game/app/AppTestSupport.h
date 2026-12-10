#pragma once

// Shared set-up of unit G01's tests: a clean World, game state and App state,
// the App's step trace, and test screens the menu manager can make.

#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/gogui/GoGuiDispatch.h"
#include "engine/gogui/GoGuiManager.h"
#include "engine/moe/MoeEntity.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "game/app/App.h"
#include "game/app/Launch.h"
#include "game/bootstrap/RegisterAll.h"
#include "game/world/Game.h"
#include "game/world/MAGame.h"
#include "game/world/World.h"

#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace ma::game::test {

inline std::vector<std::string>& trace() {
    static std::vector<std::string> steps;
    return steps;
}

inline void traceSink(std::string_view step) {
    trace().emplace_back(step);
}

// A screen that answers scripted commands and records its draws. It reports
// the class it is registered as.
class ScriptedScreen : public engine::GoGuiDispatch {
public:
    static inline std::vector<std::uint32_t> commands; // answered in order, then 0
    static inline const char* className = "MAMenuMain";
    static inline int renders = 0;

    static std::unique_ptr<engine::RuntimeObj> create() { return std::make_unique<ScriptedScreen>(); }
    const moe::ClassInfo& runtimeClass() const override { return engine::runtimeClassNamed(className); }
    std::uint32_t process() override {
        if (commands.empty())
            return 0;
        const std::uint32_t c = commands.front();
        commands.erase(commands.begin());
        return c;
    }
    void render() override { ++renders; }
};

// A clean process state for each test; the registry as at start afterwards.
class AppTest : public ::testing::Test {
protected:
    void SetUp() override {
        registerAll(engine::registry());
        World::destroy();
        game_state::reset();
        app_state::reset();
        launch::reset();
        engine::gameTimer() = Timer();
        trace().clear();
        app_trace::setSink(&traceSink);
        ScriptedScreen::commands.clear();
        ScriptedScreen::renders = 0;
    }
    void TearDown() override {
        app_trace::setSink(nullptr);
        World::destroy();
        game_state::reset();
        app_state::reset();
        launch::reset();
        registerAll(engine::registry()); // drops a test screen's factory
    }

    // A level root in the App's game, so that Game::Update runs its passes.
    static void giveLevel(App& app) {
        engine::MoeEntityLibrary* lib = app.game()->library();
        lib->setRoot(lib->createEntity(engine::classId("MoeEntity")));
    }

    // The test screen made for the class `name` (false when that class has a
    // factory of its own already).
    static bool registerScreen(const char* name) {
        // The screen's own factory (a ported unit's) is replaced for the
        // test; TearDown's registerAll puts it back.
        const std::uint32_t id = engine::classId(name);
        ScriptedScreen::className = name;
        return engine::registry().replaceFactory(id, &ScriptedScreen::create);
    }
};

} // namespace ma::game::test
