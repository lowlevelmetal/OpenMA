#pragma once

// Shared set-up of unit G03's tests: an input layer installed as the
// World's, whose snapshot the control maps bind to, a clean message queue,
// the registry, the player list and GameOptions emptied, and a library to
// make entities in.

#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/moe/MoeMsg.h"
#include "game/bootstrap/RegisterAll.h"
#include "game/player/GameOptions.h"
#include "game/player/MAPlayer.h"
#include "game/world/World.h"
#include "input/Channels.h"
#include "input/InputLayer.h"

#include <gtest/gtest.h>

#include <memory>

namespace ma::game::test {

class PlayerFixture : public ::testing::Test {
protected:
    void SetUp() override {
        game::registerAll();
        engine::MoeMsgQueue::constructGlobal();
        PlayerList::clear();
        GameOptions::destroy();
        engine::gameTimer().reset(0.0);
        m_layer = std::make_unique<input::InputLayer>();
        World::setInputLayer(m_layer.get());
        m_library = std::make_unique<engine::MoeEntityLibrary>();
    }
    void TearDown() override {
        World::setInputLayer(nullptr);
        PlayerList::clear();
        GameOptions::destroy();
        engine::MoeMsgQueue::get().clear();
        m_library.reset();
    }

    // A channel's value in the snapshot (what bindings point at).
    void setChannel(int channel, int device, float value) {
        m_layer->channels().setChannel(value, channel, device);
        m_layer->channels().finishUpdate();
    }

    // An entity of the class from the library's factories, with a new UID
    // in the UID map.
    engine::MoeEntity* make(const char* className, engine::MoeEntity* parent = nullptr) {
        engine::MoeEntity* e = m_library->createEntity(engine::classId(className));
        EXPECT_NE(e, nullptr) << className;
        if (e == nullptr)
            return nullptr;
        e->setUid(m_library->allocateUid());
        m_library->registerUid(*e);
        if (parent != nullptr)
            e->attachTo(parent, true);
        return e;
    }

    std::unique_ptr<input::InputLayer> m_layer;
    std::unique_ptr<engine::MoeEntityLibrary> m_library;
};

} // namespace ma::game::test
