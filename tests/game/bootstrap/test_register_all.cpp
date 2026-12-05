// game::registerAll: the registry reset to the classes in slot order, every
// unit's registration (named by the .regunit files), then the static
// initialisers in slot order.
#include "engine/bootstrap/StaticObjects.h"
#include "game/bootstrap/RegisterAll.h"

#include <gtest/gtest.h>

#include <algorithm>

using namespace ma;
using namespace ma::engine;

namespace {

bool hasInitialiser(const Registry& r, int slot) {
    return std::ranges::any_of(r.staticInitialisers(),
                               [slot](const StaticInitialiser& s) { return s.slot == slot; });
}

} // namespace

TEST(RegisterAll, RegistersEveryUnit) {
    Registry r;
    game::registerAll(r);
    EXPECT_EQ(r.classes(moe::ClassFamily::Runtime).size(), 101u);
    EXPECT_EQ(r.classes(moe::ClassFamily::Moe).size(), 145u);
    // B01 (src/engine/bootstrap/B01.regunit): its objects' slots.
    EXPECT_TRUE(hasInitialiser(r, 10));
    EXPECT_TRUE(hasInitialiser(r, 34));
    EXPECT_TRUE(hasInitialiser(r, 377));
    const auto inits = r.staticInitialisers();
    EXPECT_TRUE(std::ranges::is_sorted(inits, {}, &StaticInitialiser::slot));
}

// Running it again (the original relaunches its executable) gives the same
// registry and constructs the process objects anew.
TEST(RegisterAll, RunsAgainFromScratch) {
    Registry r;
    game::registerAll(r);
    const std::size_t inits = r.staticInitialisers().size();
    MTRandom fresh;
    const std::uint32_t first = fresh.next();
    for (int i = 0; i < 5; ++i)
        statics::randomA().next();
    game::registerAll(r);
    EXPECT_EQ(r.staticInitialisers().size(), inits);
    EXPECT_EQ(statics::randomA().next(), first);
}
