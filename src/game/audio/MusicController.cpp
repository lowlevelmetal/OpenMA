#include "game/audio/MusicController.h"

#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntity.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/scene/SceneNode.h"
#include "engine/spatial/SDS.h"
#include "game/ai/MAAIBrain.h"
#include "game/audio/ChatterBox.h"
#include "game/audio/G30Pending.h"
#include "game/entity/MACorporal.h"
#include "game/entity/MAEntity.h"
#include "game/mech/MAMover.h"
#include "game/mission/MARoot.h"
#include "game/player/GameOptions.h"
#include "game/player/MAPlayer.h"
#include "game/player/PlayerAccess.h"
#include "game/world/World.h"

#include <cstdio>

namespace ma::game {

namespace pending = pendingG30;

namespace {

// The minimum time a piece plays before another may replace it, by the level
// it plays (0x0034da34).
constexpr std::uint32_t kMinimumPlayMs[3] = {5000, 7000, 30000};

// The objects found near the player (0x00389318: a static vector built on
// first use, with its atexit destructor MA 0x00238270).
std::vector<void*>& nearbyObjects() {
    static std::vector<void*> objects;
    return objects;
}

} // namespace

// MA 0x00181480 MusicController::MusicController
MusicController::MusicController() = default;

// MA 0x001814e0 MusicController::GatherNearbyObjects
int MusicController::gatherNearbyObjects(std::vector<void*>& out) const {
    if (!(GameOptions::get().game() != nullptr) ||
        GameOptions::get().isMultiplayer()) // MA 0x000e5620 +0x124, +0x84
        return 0;
    engine::SDS* sds = World::get().sds(); // +0x18 (MA 0x00070b30)
    if (sds == nullptr)
        return 0;
    engine::MoeEntity* player = static_cast<engine::MoeEntity*>(PlayerList::local(0)); // MA 0x000d2e70
    if (player == nullptr)
        return 0;
    engine::MoeEntity* vehicle = player_access::vehicle(player); // MA 0x000d2880
    if (vehicle == nullptr)
        return 0;
    // MA 0x000e7700 MACorporal::GetPosition (the vehicle is one).
    const MACorporal* corporal = asCorporal(vehicle);
    const Vec3 position = corporal != nullptr ? corporal->position() : Vec3{};
    return sds->querySphere(position, m_radius, out); // slot 5 (+0x14)
}

// MA 0x00181580 MusicController::ThreatWeight
std::int32_t MusicController::threatWeight(void* object, engine::MoeEntity* vehicle) {
    // The query's objects are scene nodes; their owner (+0x150) the entity.
    auto* unit = static_cast<engine::MoeEntity*>(static_cast<engine::SceneNode*>(object)->owner());
    if (unit == nullptr || unit == vehicle)
        return 0;
    if (!unit->isKindOf(engine::classId("MAMover")))
        return 0;
    const MAEntity* unitEntity = asMAEntity(unit);
    const MAEntity* vehicleEntity = asMAEntity(vehicle);
    const std::int32_t nation = unitEntity != nullptr ? unitEntity->nation() : 0; // +0x90
    const std::int32_t vehicleNation = vehicleEntity != nullptr ? vehicleEntity->nation() : 0;
    if (nation == vehicleNation || nation == 6 || nation == 0)
        return 0;
    // The AI brain (MAMover's slot 42, +0xa8), asked twice, and its alert flag.
    auto* mover = static_cast<MAMover*>(unit);
    if (mover->brain() == nullptr)
        return 0;
    if (!mover->brain()->m_awake) // MAAIBrain +0x84
        return 0;
    if (unit->isKindOf(engine::classId("MATank")))
        return 3;
    if (unit->isKindOf(engine::classId("MAFlyer")))
        return 2;
    if (unit->isKindOf(engine::classId("MAMech")))
        return 50;
    const MACorporal* corporal = asCorporal(unit);
    return corporal != nullptr && corporal->weaponLoadoutUid() != 0 ? 1 : 0; // +0xb8
}

// MA 0x00181670 MusicController::SwitchTo
bool MusicController::switchTo(std::int32_t level, std::int32_t theme) {
    if (level == m_level && theme == m_currentTheme)
        return false;
    if (engine::gameTimer().gameTimeMs() - m_switchTimeMs < m_minimumPlayMs) // 0x364608, unsigned
        return false;
    if (m_handle != 0) {
        ChatterBox::get()->stopEvent(m_handle);
        m_handle = 0;
    }
    char letter = 'G';
    if (theme == 1)
        letter = 'A';
    else if (theme == 2)
        letter = 'W';
    char name[32];
    std::snprintf(name, sizeof name, "%cLevel%d", letter, level + 1);
    m_handle = ChatterBox::get()->playEvent(name, nullptr, false);
    // OpenMA: the table has three entries; the original reads past it for a
    // level beyond 2, which ComputeThreatLevel never gives.
    m_minimumPlayMs = level >= 0 && level < 3 ? kMinimumPlayMs[level] : 0;
    m_level = level;
    m_currentTheme = theme;
    m_switchTimeMs = engine::gameTimer().gameTimeMs();
    return true;
}

// MA 0x00181730 MusicController::ComputeThreatLevel
std::int32_t MusicController::computeThreatLevel(const std::vector<void*>& objects) const {
    engine::MoeEntity* player = static_cast<engine::MoeEntity*>(PlayerList::local(0));
    if (player == nullptr)
        return 0;
    engine::MoeEntity* vehicle = player_access::vehicle(player);
    if (vehicle == nullptr)
        return 0;
    std::int32_t sum = 0;
    for (void* object : objects)
        sum += threatWeight(object, vehicle);
    for (std::int32_t level = 0; level < 3; ++level) {
        if (sum <= m_thresholds[level])
            return level;
    }
    return 3;
}

// MA 0x001817c0 MusicController::Update
void MusicController::update() {
    if (GameOptions::get().isMultiplayer()) // GameOptions +0x84
        m_enabled = false;
    if (!m_enabled) {
        if (m_handle != 0) {
            ChatterBox::get()->stopEvent(m_handle);
            m_handle = 0;
        }
        return;
    }
    if (m_theme == -1) {
        // The mission root's MusicType (+0x118): the root of the World's
        // level library (+0x98, its +0x08).
        // OpenMA: 0 ("G") without a root or when it is none; the original
        // reads the field whatever the root is.
        engine::MoeEntityLibrary* library = World::get().levelLibrary();
        const MARoot* root = MARoot::from(library != nullptr ? library->root() : nullptr);
        m_theme = root != nullptr ? root->musicType() : 0;
    }
    if (!m_dynamic) {
        switchTo(m_fixedLevel, m_theme);
        return;
    }
    // The game time (a double) against the float sum of the hold time and the
    // last evaluation.
    const X87 now = engine::gameTimer().gameTime(); // 0x364610
    if (now < static_cast<X87>(m_holdSeconds[m_level]) + static_cast<X87>(m_lastEvaluation))
        return;
    m_lastEvaluation = static_cast<float>(now);
    std::vector<void*>& objects = nearbyObjects();
    objects.clear();
    gatherNearbyObjects(objects);
    switchTo(computeThreatLevel(objects), m_theme);
}

} // namespace ma::game
