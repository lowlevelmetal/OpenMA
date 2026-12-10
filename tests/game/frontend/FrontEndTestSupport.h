#pragma once

// Shared set-up of unit G32's tests: the process registry as at start, a
// clean World, a pad rig that drives the input layer's channel table, and
// .ggf-shaped forms built from records (engine/gogui/GoGuiTestSupport.h).

#include "engine/gogui/GoGuiTestSupport.h"
#include "game/bootstrap/RegisterAll.h"
#include "game/world/World.h"
#include "input/InputLayer.h"

#include <gtest/gtest.h>

#include <initializer_list>
#include <utility>

namespace ma::game::test {

// The process registry filled as at start (every landed unit's factories).
inline void registerGame() {
    static const bool done = [] {
        registerAll(engine::registry());
        return true;
    }();
    (void)done;
}

// A form loaded from records into a GoGuiForm (its root set from the first
// object, as MAGoGuiDispatch::LoadForm does).
inline bool loadTestForm(engine::GoGuiForm& form, const std::vector<engine::test::CompSpec>& specs) {
    engine::SerializeObj* first = form.read(engine::test::makeForm(specs));
    if (first == nullptr)
        return false;
    form.setRoot(static_cast<engine::DBNode*>(first));
    return true;
}

// The input layer of the World with frames stepped by hand: each frame a new
// stamp (33 ms later), the channels written to the live table, the snapshot
// taken.
class PadRig {
public:
    PadRig() { World::setInputLayer(&m_layer); }
    ~PadRig() { World::setInputLayer(nullptr); }
    PadRig(const PadRig&) = delete;
    PadRig& operator=(const PadRig&) = delete;

    // One frame: (channel, value) pairs written on `device` (1-4 a port).
    void frame(std::initializer_list<std::pair<int, float>> channels = {}, int device = 1) {
        m_seconds += 0.033;
        m_layer.channels().advanceStamp(m_seconds);
        for (const auto& [channel, value] : channels)
            m_layer.channels().setChannel(value, channel, device);
        m_layer.channels().finishUpdate();
    }
    // A press on one frame and the release on the next.
    void tap(int channel, int device = 1) {
        frame({{channel, 1.0f}}, device);
        frame({{channel, 0.0f}}, device);
    }
    input::InputLayer& layer() { return m_layer; }

private:
    input::InputLayer m_layer;
    double m_seconds = 1.0;
};

// A clean World for each test, the registry as at start.
class FrontEndTest : public ::testing::Test {
protected:
    void SetUp() override {
        registerGame();
        World::destroy();
    }
    void TearDown() override { World::destroy(); }
};

} // namespace ma::game::test
