#pragma once

// Shared set-up of the Moe runtime tests: the process registry with unit
// E15's factories, and a stream built from records.

#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntity.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "moe/EntityStream.h"
#include "moe/StreamBuilder.h"

#include <gtest/gtest.h>

#include <optional>
#include <string>
#include <vector>

namespace ma::engine {
void registerE15(Registry& registry);
} // namespace ma::engine

namespace ma::engine::test {

// The process registry with E15's factories (what game::registerAll gives the
// runtime; the engine's tests cannot call the game module).
inline void registerMoeRuntime() {
    static const bool registered = [] {
        registerE15(registry());
        return true;
    }();
    (void)registered;
}

// A parsed stream from bytes, failing the test when it does not parse.
inline moe::EntityStream parseStream(const moe::test::Bytes& bytes) {
    std::string error;
    auto stream = moe::readEntityStream(bytes.data(), &error);
    EXPECT_TRUE(stream) << error;
    return stream ? std::move(*stream) : moe::EntityStream{};
}

// The entities of a library in list order.
inline std::vector<MoeEntity*> listOf(const MoeEntityLibrary& library) {
    std::vector<MoeEntity*> out;
    for (MoeEntity* e = library.head(); e; e = e->next())
        out.push_back(e);
    return out;
}

} // namespace ma::engine::test
