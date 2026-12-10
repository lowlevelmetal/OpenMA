// The mgFX controllers and their module (unit E12; local/re/maps/fx.md 6).
// Reference values are worked out from the listing by hand: the operation
// order and the float stores of MA 0x00212530, 0x002126f0, 0x00212670,
// 0x002127a0, 0x00212890 and 0x002128e0.

#include "core/Random.h"
#include "core/Scalar.h"
#include "core/X87.h"
#include "engine/fx/Controller.h"
#include "engine/fx/StdCtrlModule.h"

#include <gtest/gtest.h>

#include <bit>
#include <cmath>
#include <cstring>
#include <memory>

namespace ma::engine::mgfx {
namespace {

// The next value of the shared CRT stream, without drawing it.
int peekRand() {
    CrtRand copy = crtRand();
    return copy.next();
}

TEST(FxControllers, QueryInterfaceGivesTheControllerForItsThreeIds) {
    // MA 0x002123c0: ids 0, 0x200 and 0x300 give the controller.
    LinearFadeController c;
    void* out = reinterpret_cast<void*>(1);
    EXPECT_EQ(c.queryInterface(&iid::kUnknown, &out), 0);
    EXPECT_EQ(out, static_cast<ParameterInterface*>(&c));
    EXPECT_EQ(c.queryInterface(&iid::kController, &out), 0);
    EXPECT_EQ(out, static_cast<ParameterInterface*>(&c));
    EXPECT_EQ(c.queryInterface(&iid::kParameters, &out), 0);
    EXPECT_EQ(out, static_cast<ParameterInterface*>(&c));
    EXPECT_EQ(c.queryInterface(&iid::kEmitter, &out), 0);
    EXPECT_EQ(out, nullptr);
    // Slot 3: every controller asks the sequencer to drive the parameter.
    EXPECT_TRUE(c.bindController(0, 0));
}

TEST(FxControllers, SineAlwaysDrawsARandomValue) {
    // MA 0x00212530: rand() first, even with no noise.
    SineWaveController sine;
    const std::uint32_t before = crtRand().state();
    const X87 v = sine.evaluate(0.0f);
    CrtRand expected;
    expected.seed(before);
    expected.next();
    EXPECT_EQ(crtRand().state(), expected.state());
    // Amplitude 1, frequency 1, phase 0 at t = 0: sin(0) = 0.
    EXPECT_EQ(v, 0.0);
}

TEST(FxControllers, SineValueAndNoise) {
    SineWaveController sine;
    const float amplitude = 2.0f;
    const float frequency = 0.5f;
    const float phase = 0.25f;
    const float noise = 3.0f;
    sine.setParameter(0, &amplitude);
    sine.setParameter(1, &frequency);
    sine.setParameter(2, &phase);
    sine.setParameter(3, &noise);
    float out = 0.0f;
    sine.getParameter(2, &out);
    EXPECT_EQ(out, 0.25f);

    const int r = peekRand();
    const X87 v = sine.evaluate(0.5f);
    // The noise term is rounded to a float, the angle too (the argument of
    // Math::Sin); the angle's 2 pi is the float 6.28318f (0x40c90fd0).
    const float n = static_cast<float>(static_cast<X87>(r) * 3.0518509e-05f * 3.0f);
    const float x =
        static_cast<float>(0.5 * 0.5 * static_cast<X87>(std::bit_cast<float>(0x40c90fd0u)) + 0.25);
    EXPECT_EQ(v, math::sin(x) * 2.0 + n);
    EXPECT_NE(n, 0.0f);
}

TEST(FxControllers, LinearFadeBetweenItsTimes) {
    LinearFadeController fade;
    const float v0 = 255.0f;
    const float v1 = 0.0f;
    fade.setParameter(0, &v0);
    fade.setParameter(1, &v1);
    // t0 = 0, t1 = 1 by default: (t - 0) * 1 * (0 - 255) + 255.
    EXPECT_EQ(fade.evaluate(0.0f), 255.0);
    EXPECT_EQ(fade.evaluate(0.5f), 127.5);
    EXPECT_EQ(fade.evaluate(1.0f), 0.0);
    // After t1, and also before t0, the end value.
    EXPECT_EQ(fade.evaluate(1.5f), 0.0);
    EXPECT_EQ(fade.evaluate(-0.5f), 0.0);
    // A NaN goes through the formula.
    EXPECT_TRUE(std::isnan(fade.evaluate(std::nanf(""))));
}

TEST(FxControllers, LinearFadeTimesRecomputeTheReciprocal) {
    LinearFadeController fade;
    const float v0 = 0.0f;
    const float v1 = 30.0f;
    const float t0 = 0.25f;
    const float t1 = 1.75f;
    fade.setParameter(0, &v0);
    fade.setParameter(1, &v1);
    fade.setParameter(2, &t0);
    fade.setParameter(3, &t1);
    float out = 0.0f;
    fade.getParameter(2, &out);
    EXPECT_EQ(out, 0.25f);
    fade.getParameter(3, &out);
    EXPECT_EQ(out, 1.75f);
    // inv = float(1 / 1.5) (the reciprocal is stored as a float).
    const auto inv = static_cast<float>(1.0 / 1.5);
    EXPECT_EQ(fade.evaluate(1.0f), (1.0 - 0.25) * inv * 30.0 + 0.0);
    EXPECT_EQ(fade.evaluate(0.2f), 30.0);
}

TEST(FxControllers, ExpFadeConstructorDrawsTwoRandomValues) {
    // MA 0x002128e0: two rand() multiplied by 0; the values stay 1.
    const std::uint32_t before = crtRand().state();
    ExpFadeController fade;
    CrtRand expected;
    expected.seed(before);
    expected.next();
    expected.next();
    EXPECT_EQ(crtRand().state(), expected.state());
    float out = 0.0f;
    fade.getParameter(0, &out);
    EXPECT_EQ(out, 1.0f);
    fade.getParameter(1, &out);
    EXPECT_EQ(out, 1.0f);
    fade.getParameter(2, &out);
    EXPECT_EQ(out, 0.0f);
    // No duration: every t > 0 gives v1.
    EXPECT_EQ(fade.evaluate(0.5f), 1.0);
}

TEST(FxControllers, ExpFadeCurve) {
    ExpFadeController fade;
    const float v0 = 255.0f;
    const float v1 = 0.0f;
    const float duration = 2.0f;
    fade.setParameter(0, &v0);
    fade.setParameter(1, &v1);
    fade.setParameter(2, &duration);
    // scale = (0 - 255) * 0.1f, inv = 0.5.
    const auto scale = static_cast<float>((0.0 - 255.0) * static_cast<X87>(0.1f));
    for (const float t : {0.0f, 0.5f, 1.0f, 2.0f}) {
        const auto x =
            static_cast<float>(static_cast<X87>(t) * 0.5f * -7.0f + std::bit_cast<float>(0x40138ef3u));
        EXPECT_EQ(fade.evaluate(t), (10.0 - math::fastExpSSE(x)) * scale + 255.0) << t;
    }
    // At t = 0 the curve starts a little beyond v0 (fx.md 6), near v1 at the
    // duration, v1 after it.
    EXPECT_NEAR(fade.evaluate(0.0f), 255.8, 0.1);
    EXPECT_NEAR(fade.evaluate(2.0f), 0.0, 0.5);
    EXPECT_EQ(fade.evaluate(2.5f), 0.0);
}

TEST(FxControllers, ExpFadeShortDurationAndJitter) {
    ExpFadeController fade;
    const float tiny = 1e-7f;
    fade.setParameter(2, &tiny);
    // Below 1e-6 the reciprocal is 1e38: t = 0 is still inside the duration.
    const auto x = static_cast<float>(0.0 * static_cast<X87>(std::bit_cast<float>(0x7e967699u)) * -7.0f +
                                      std::bit_cast<float>(0x40138ef3u));
    EXPECT_EQ(fade.evaluate(0.0f), (10.0 - math::fastExpSSE(x)) * 0.0 + 1.0);

    // Ids 3 and 4 add +-width/2 to an end and draw one rand() each.
    const float width = 4.0f;
    const int r = peekRand();
    fade.setParameter(3, &width);
    float out = 0.0f;
    fade.getParameter(0, &out);
    EXPECT_EQ(out, static_cast<float>(static_cast<X87>(r) * 3.0518509e-05f * 4.0f - 4.0 * 0.5f + 1.0));
    const int r2 = peekRand();
    fade.setParameter(4, &width);
    fade.getParameter(1, &out);
    EXPECT_EQ(out, static_cast<float>(static_cast<X87>(r2) * 3.0518509e-05f * 4.0f - 4.0 * 0.5f + 1.0));
}

TEST(FxStdCtrlModule, NamesTypesAndCreation) {
    auto module = std::make_unique<StdCtrlModule>();
    char name[64] = {};
    module->name(name);
    EXPECT_STREQ(name, "Standard Controller Module");
    EXPECT_EQ(module->nameLength(), 26);
    EXPECT_EQ(module->controllerTypeCount(), 2);
    EXPECT_EQ(module->emitterTypeCount(), 0);
    ModuleTypeInfo info;
    module->controllerTypeInfo(2, &info);
    EXPECT_STREQ(info.name, "Exponential Fade Controller");
    EXPECT_EQ(info.id, 2u);
    module->controllerTypeInfo(1, &info);
    EXPECT_STREQ(info.name, "Linear Fade Controller");

    Controller* c = nullptr;
    module->createController(nullptr, 0, &c);
    ASSERT_NE(dynamic_cast<SineWaveController*>(c), nullptr);
    c->destroy();
    module->createController(nullptr, 1, &c);
    ASSERT_NE(dynamic_cast<LinearFadeController*>(c), nullptr);
    c->destroy();
    module->createController(nullptr, 2, &c);
    ASSERT_NE(dynamic_cast<ExpFadeController*>(c), nullptr);
    c->destroy();
    module->createController(nullptr, 3, &c);
    EXPECT_EQ(c, nullptr);
    // The StdCtrl module makes no emitters.
    Emitter* e = reinterpret_cast<Emitter*>(1);
    module->createEmitter(nullptr, 0, &e);
    EXPECT_EQ(e, nullptr);
    // Its parameter interface does nothing and binds.
    EXPECT_TRUE(module->bindController(0x10, 0));
}

} // namespace
} // namespace ma::engine::mgfx
