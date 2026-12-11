#include "game/mission/triggers/TriggerHelpers.h"

#include "engine/moe/MoeEntity.h"
#include "engine/sprite/RenderHelper.h"
#include "engine/sprite/Sprite2DMgr.h"
#include "game/mech/MAMech.h"
#include "game/player/MAPlayer.h"
#include "game/player/PlayerAccess.h"
#include "game/world/GameClassIds.h"
#include "game/world/World.h"

#include <bit>

namespace ma::game {

namespace {

// MA 0x00170cd0: the segment count and the colour (the bytes ff 00 00 40 on
// the stack, read as one little-endian dword).
constexpr std::int32_t kSphereSegments = 20; // 0x14
constexpr std::uint32_t kSphereColour = 0x400000ffu;

engine::SDS* g_testDatabase = nullptr; // OpenMA

} // namespace

engine::SDS* triggerSpatialDatabase() {
    World& world = World::get(); // MA 0x000cb000
    if (g_testDatabase != nullptr)
        return g_testDatabase;
    return world.sds(); // MA 0x00070b30
}

void setTriggerSpatialDatabaseForTests(engine::SDS* sds) {
    g_testDatabase = sds;
}

// MA 0x00170cd0 (unnamed)
void drawTriggerSphere(const Vec3& centre, float radius) {
    engine::RenderHelper* helper = engine::RenderHelper::get(); // MA 0x00011900
    // The colour's bytes in memory order (ff 00 00 40).
    helper->drawSphere(centre, radius, kSphereSegments,
                       std::bit_cast<engine::ColorBytes>(kSphereColour)); // MA 0x0004aea0
}

// MA 0x00103070 (unnamed)
std::string_view globalStatName(std::int32_t index) {
    if (index < 0 || static_cast<std::size_t>(index) >= kGlobalStatNames.size())
        return {};
    return kGlobalStatNames[static_cast<std::size_t>(index)];
}

// MA 0x00103080 (unnamed)
std::string_view nationStatName(std::int32_t index) {
    if (index < 0 || static_cast<std::size_t>(index) >= kNationStatNames.size())
        return {};
    return kNationStatNames[static_cast<std::size_t>(index)];
}

// MA 0x00103090 (unnamed). The player count is read again each time round
// (the table's end minus its start, over 4).
std::int32_t countAlivePlayerMechs() {
    std::int32_t count = 0;
    for (std::int32_t i = 0; i < static_cast<std::int32_t>(PlayerList::players().size()); ++i) {
        engine::MoeEntity* player = PlayerList::getPlayer(i, nullptr); // MA 0x000d2770
        engine::MoeEntity* vehicle = player_access::vehicle(player);   // MA 0x000d2880
        if (vehicle != nullptr && vehicle->isKindOf(class_ids::MAMech()) &&
            static_cast<MAMech*>(vehicle)->deathWaitActive()) // +0x8ec
            ++count;
    }
    return count;
}

} // namespace ma::game
