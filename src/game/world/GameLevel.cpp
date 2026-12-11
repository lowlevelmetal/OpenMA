// The Game's levels: loading, activation, restarts and level changes, the
// players' vehicles, respawns and spawn points (local/re/maps/gameobj.md 4,
// 9, 10).
#include "core/Scalar.h"
#include "core/Transform.h"
#include "engine/core/FrameHashTable.h"
#include "engine/core/GameTimer.h"
#include "engine/core/Memory.h"
#include "engine/moe/MoeEntitySet.h"
#include "engine/moe/MoeMsg.h"
#include "engine/scene/SceneNode.h"
#include "engine/spatial/SDS.h"
#include "game/audio/ChatterBox.h"
#include "game/camera/CameraManager.h"
#include "game/camera/MACameraThird.h"
#include "game/entity/Nation.h"
#include "game/fx/DecalMgr.h"
#include "game/mission/MALevelStart.h"
#include "game/mission/MARoot.h"
#include "game/mission/ResourceCache.h"
#include "game/player/GameOptions.h"
#include "game/player/MAPlayer.h"
#include "game/player/MechAssaultSettings.h"
#include "game/player/PlayerAccess.h"
#include "game/weapons/MABarrel.h"
#include "game/world/BlobShadow.h"
#include "game/world/EntityAccess.h"
#include "game/world/G02Pending.h"
#include "game/world/Game.h"
#include "game/world/GameClassIds.h"
#include "game/world/GameRandom.h"
#include "game/world/World.h"
#include "game/world/roads/RoadDef.h"
#include "input/InputLayer.h"

#include <array>
#include <vector>

namespace ma::game {

namespace pending = g02_pending;
using engine::MoeEntity;
using engine::MoeEntityLibrary;

namespace game_detail {
extern bool g_levelChange;
extern MoeEntity* g_carry;
extern std::string g_pendingMission;
extern std::uint32_t g_respawnMask;
extern std::array<RespawnRecord, Game::kMaxPlayers> g_respawn;
void setActivating(bool on);
void setUnloading(bool on);
void setUnloadContinue(bool on);
void setAllocationSerial(std::uint32_t serial);
} // namespace game_detail

using namespace game_detail;

namespace {

constexpr float kDegreesPerRadian = 57.295776f; // 0x2f6cc0 (0x42652ee0)
constexpr float kRadiansPerDegree = 0.017453292f;
constexpr float kHalf = 0.5f; // 0x2e9e64
constexpr float kZero = 0.0f; // 0x2e83ac

// The file manager LoadRoot reads through: the Game's, else the World's
// default (the original's singleton).
void ensureFiles(engine::MoeSystem& system) {
    if (system.fileManager() == nullptr)
        system.setFileManager(World::defaultFileManager());
}

// The MARoot's mission fields into GameOptions, as LoadLevelFile and
// LoadMissionHeader copy them.
void copyHeaderStart(MoeEntity* root, MissionHeader& header) {
    header = MARoot::headerOf(root);
    GameOptions& options = GameOptions::get();
    options.setMissionNumber(header.missionNumber);
    options.setFeObjectiveCount(header.feObjectiveCount);
    options.setBriefingText(header.briefingText); // MA 0x000e50e0
    options.setTitleText(header.titleText);       // MA 0x000e50f0
    options.setMissionImage(header.missionImage);   // MA 0x000e5640
    options.setMapImage(header.mapImage);           // MA 0x000e5670
    options.setBriefingMovie(header.briefingMovie); // MA 0x000e56a0
}

} // namespace

// MA 0x000ce460 Game::LoadLevelFile. The root's MARoot test is made and
// ignored.
bool Game::loadLevelFile(std::string_view path) {
    engine::FrameHashTable::get();
    library()->setTemplateLibrary(World::get().globalLibrary());
    library()->clear(false);
    ensureFiles(*this);
    if (!loadRoot(path))
        return false;
    MoeEntity* root = library()->root();
    MissionHeader header;
    copyHeaderStart(root, header);
    for (int i = 0; i < 5; ++i)
        GameOptions::get().setBriefingSound(header.briefingSounds[i], i); // MA 0x000e56d0
    GameOptions::get().setMissionPath(path);
    engine::FrameHashTable::get();
    return true;
}

// MA 0x000ce2c0 Game::LoadMissionHeader. The header library reads only the
// first entity (0x36876c, which the stream reader clears).
bool Game::loadMissionHeader(std::string_view path) {
    engine::FrameHashTable::get();
    MoeEntityLibrary::setLoadFirstEntityOnly(true);
    ensureFiles(*this);
    MoeEntity* root = m_headerLibrary.load(fileManager(), path, false);
    if (root != nullptr) {
        m_headerLibrary.setRoot(root);
        m_headerRoot = root;
        MoeEntityLibrary::setLoadFirstEntityOnly(false);
        MissionHeader header;
        copyHeaderStart(m_headerRoot, header);
        GameOptions& options = GameOptions::get();
        options.clearAllowedMechs();                  // MA 0x000e5290
        options.setAllowedMechs(header.allowedMechs); // MA 0x000e99c0 (STLport's assign)
        for (int i = 0; i < 5; ++i)
            options.setBriefingSound(header.briefingSounds[i], i); // MA 0x000e56d0
        options.setMissionPath(path);
        options.setAllowedMechs(header.allowedMechs);
    }
    engine::FrameHashTable::get();
    return true;
}

// MA 0x000cccd0 Game::InitLevel
bool Game::initLevel() {
    pending::FileManager_SetContentCacheEnabled(true);
    World& world = World::get();
    world.beginLevelScene();
    MoeEntity* root = library()->root();
    engine::FrameHashTable::get();
    World::loadAllMTBs(library());
    engine::FrameHashTable::get();
    World::attachWeaponLoadouts(library());
    setActivating(true);
    engine::FrameHashTable::get();
    if (root != nullptr) // OpenMA: the original walks a null root only on an empty level, which faults
        engine::traversePreOrder(
            *root, [](MoeEntity& e) { return engine::MoeSystem::initEntityCB(e, 1); },
            &engine::MoeSystem::executeEnabledFilter);
    engine::FrameHashTable::get();
    setActivating(false);
    engine::FrameHashTable::get();
    World::bindSubObjects(library());
    linkRoads(root); // MA 0x0011d7d0
    g_levelChange = false;
    setUnloading(false);
    g_respawnMask = 0;
    BlobShadow::init();
    setAllocationSerial(engine::mem::allocCount());
    pending::FileManager_SetContentCacheEnabled(false);
    pending::ContentCache_Clear();
    engine::FrameHashTable::get();
    return true;
}

// MA 0x000cbbc0 (named World::PostLoadLevel)
void Game::postLoadLevel() {
    World::get().postLoadLevel(library());
}

// MA 0x000ce8f0 Game::RequestLevelChange
void Game::requestLevelChange(std::string_view path, MoeEntity* carry) {
    g_pendingMission.assign(path);
    g_carry = carry;
    g_levelChange = true;
}

// MA 0x000ce5d0 Game::RestartLevel
bool Game::restartLevel(std::int32_t player, std::uint32_t loadout) {
    std::int32_t savedLives = 0;
    g_levelChange = false;
    if (player < 0 && g_carry != nullptr) {
        if (!g_carry->isKindOf(class_ids::MACorporal()))
            return false;
        for (MoeEntity* p = g_carry; p != nullptr; p = p->parent()) {
            if (p->isKindOf(class_ids::MAPlayer())) {
                savedLives = player_access::lives(p);
                break;
            }
        }
        g_carry->unlink();
        engine::traversePostOrder(*g_carry, &Game::preserveEntityCB);
    }
    ChatterBox::get()->stopAll(); // MA 0x000d2220, 0x000d15d0
    CameraManager::get().reset(); // MA 0x00011820, 0x000dd270
    setUnloadContinue(true);
    if (MoeEntity* root = library()->root())
        engine::traversePostOrder(*root, &Game::unloadEntityCB, &Game::unloadContinueFilter);
    library()->clear(false);
    engine::MoeMsgQueue::get().clear();
    game_state::setCurrentPathDb(nullptr);
    DecalMgr::get()->deleteAll(); // MA 0x000cc060, 0x00182470
    const bool loaded = loadLevelFile(g_pendingMission);
    if (player >= 0)
        spawnPlayerVehicle(player, false, loadout, true);
    beginLevelTransition();
    World::get().resourceCache()->clear(); // MA 0x000fcb10
    const bool activated = initLevel();
    if (!(loaded && activated)) {
        endLevelTransition();
        return false;
    }
    endLevelTransition();
    MoeEntity* carry = g_carry;
    if (player < 0 && carry != nullptr) {
        MoeEntityLibrary* lib = library();
        MoeEntity* playerEntity = lib->findFirstOfClass(*lib->root(), class_ids::MAPlayer());
        MoeEntity* placeholder = playerEntity != nullptr ? player_access::vehicle(playerEntity) : nullptr;
        if (placeholder == nullptr) { // OpenMA: the original faults (every level has a player's vehicle)
            CameraManager::get().initPlayerCameras(); // MA 0x000dd6c0
            return true;
        }
        const std::uint32_t newUid = placeholder->uid();
        const std::vector<std::uint32_t> sets = placeholder->setMemberships();
        const Vec3 position = entity_access::position(placeholder);
        const X87 heading = entity_access::heading(placeholder);
        MoeEntity* parent = placeholder->parent();
        lib->destroyEntityTree(*placeholder);
        const std::uint32_t oldUid = carry->uid();
        carry->setUid(newUid);
        entity_access::setPosition(carry, position);
        entity_access::setHeading(carry, static_cast<float>(heading));
        for (std::uint32_t uid : sets)
            carry->addSetMembership(static_cast<engine::MoeEntitySet*>(lib->findByUid(uid, true)));
        engine::traversePostOrder(*carry, [oldUid, newUid, carry](MoeEntity& e) {
            return reinsertEntityCB(e, oldUid, newUid, carry);
        });
        carry->attachTo(parent, false);
        if (carry->isKindOf(class_ids::MAMech()))
            entity_access::slot34(carry, player);
        for (MoeEntity* p = carry; p != nullptr; p = p->parent()) {
            if (p->isKindOf(class_ids::MAPlayer())) {
                player_access::setLives(p, savedLives);
                break;
            }
        }
    }
    CameraManager::get().initPlayerCameras(); // MA 0x00011820, 0x000dd6c0
    return true;
}

// MA 0x000cd6b0 Game::SpawnPlayerVehicle
MoeEntity* Game::spawnPlayerVehicle(std::int32_t player, bool respawn, std::uint32_t templateUid,
                                    bool sceneNodes) {
    MoeEntityLibrary* lib = library();
    MoeEntity* playerEntity = PlayerList::getPlayer(player, respawn ? nullptr : lib);
    if (playerEntity == nullptr)
        return nullptr;
    MABarrel::clearPlayerCharge(player_access::index(playerEntity)); // MA 0x00109b30
    if (input::InputLayer* input = World::inputLayer())
        input->rumble().stopPort(player_access::port(playerEntity));
    MoeEntity* old = player_access::vehicle(playerEntity);
    if (old == nullptr || !old->isKindOf(class_ids::MAMech()))
        return nullptr;
    const Vec3 position = entity_access::position(old);
    const X87 heading = entity_access::heading(old);
    const std::uint32_t oldUid = old->uid();
    if (templateUid == 0) {
        templateUid = old->templateId();
        if (templateUid == 0)
            return nullptr;
    }
    MoeEntity* vehicle = World::get().spawnTemplate(lib, templateUid, sceneNodes, true, false);
    if (vehicle == nullptr)
        return nullptr; // OpenMA: the original faults
    vehicle->attachTo(old->parent(), false);
    const std::vector<std::uint32_t> sets = old->setMemberships();
    lib->destroyEntityTree(*old);
    const std::uint32_t spawnedUid = vehicle->uid();
    lib->eraseUid(*vehicle);
    vehicle->setUid(oldUid);
    lib->registerUid(*vehicle);
    entity_access::setPosition(vehicle, position);
    entity_access::setHeading(vehicle, static_cast<float>(heading));
    engine::traversePostOrder(
        *vehicle, [spawnedUid, oldUid](MoeEntity& e) { return replaceSetMemberCB(e, spawnedUid, oldUid); });
    for (std::uint32_t uid : sets)
        vehicle->addSetMembership(static_cast<engine::MoeEntitySet*>(lib->findByUid(uid, true)));
    if (vehicle->isExactly(class_ids::MAMech()))
        applyPlayerWeaponLoadout(player, vehicle);
    if (respawn) {
        engine::traversePreOrder(*vehicle, &MAEntity::activateCB);
        player_access::destroyHUD(playerEntity);
    }
    if (vehicle->isExactly(class_ids::MAMech()))
        entity_access::clonePowerupDrops(vehicle);
    MoeEntity* camera = lib->findByUid(player_access::cameraUid(playerEntity), true);
    if (camera != nullptr && camera->isKindOf(class_ids::MACamera())) {
        static_cast<MACamera*>(camera)->configureForSlot(); // slot 31 (+0x7c)
        if (camera->isExactly(class_ids::MACameraThird()))
            static_cast<MACameraThird*>(camera)->resetUserPitch(); // MA 0x000e2560
    }
    return vehicle;
}

// MA 0x000cc590 Game::ApplyPlayerWeaponLoadout
void Game::applyPlayerWeaponLoadout(std::int32_t player, MoeEntity* vehicle) {
    MoeEntity* loadout = GameOptions::get().playerLoadout(player);
    if (loadout == nullptr)
        return;
    MoeEntityLibrary* lib = library();
    for (MoeEntity* c = vehicle->child(); c != nullptr;) {
        MoeEntity* next = c->sibling();
        if (c->isKindOf(class_ids::MAWeaponLoadout()))
            lib->destroyEntityTree(*c);
        c = next;
    }
    MoeEntity* clone = lib->cloneTree(*loadout, nullptr);
    clone->attachTo(vehicle, true);
    entity_access::setWeaponLoadout(vehicle, clone->templateId(), clone);
}

// MA 0x000cbc70 Game::ConsumePlayerLife (the settings come back through the
// two flags).
bool Game::consumePlayerLife(MoeEntity* player, bool& respawnSpot, bool& reloadMission) {
    if (GameOptions::get().isMultiplayer()) {
        respawnSpot = false;
        reloadMission = false;
        return false;
    }
    // The caller's MechAssaultSettings on the stack: its slot 14 copies the
    // settings entity's (keepIdentity 0).
    MechAssaultSettings settings;
    settings.setRespawnSpot(respawnSpot);
    settings.setReloadMission(reloadMission);
    settings.copyFrom(*GameOptions::get().settingsEntity(), false);
    respawnSpot = settings.respawnSpot();
    reloadMission = settings.reloadMission();
    if (player_access::lives(player) < 1)
        return true;
    player_access::setLives(player, player_access::lives(player) - 1);
    return false;
}

// MA 0x000ccaa0 Game::RequestRespawn. Out of lives, the mission fails
// (GameOptions +0x11c = 1, through the folded setter MA 0x00216f80).
void Game::requestRespawn(std::int32_t player, const Vec3* offset) {
    MoeEntity* entity = PlayerList::getPlayer(player, nullptr);
    if (entity == nullptr)
        return;
    // A MechAssaultSettings on the stack (MA 0x0016f570): RespawnSpot 1,
    // ReloadMsn 0.
    const MechAssaultSettings defaults;
    bool respawnSpot = defaults.respawnSpot();
    bool reloadMission = defaults.reloadMission();
    if (consumePlayerLife(entity, respawnSpot, reloadMission)) {
        GameOptions::get().setMissionEndRequest(1);
        return;
    }
    g_respawnMask |= 1u << (static_cast<std::uint32_t>(player) & 0x1fu);
    RespawnRecord& record = g_respawn[static_cast<std::size_t>(player)];
    if (respawnSpot)
        record.mode = 0;
    else if (reloadMission)
        record.mode = 2;
    else
        computeRespawnPoint(record, entity, offset);
}

// MA 0x000cc8f0 Game::ComputeRespawnPoint (assembly checked). Multiplayer:
// on a circle of half the spawn point's RandomDistance around it, at the
// angle 2*pi*index/players (rounded to float as SinCos's argument), x along
// sin and z along cos; heading the StartOrientation in degrees. Single
// player, or no spawn point: the player entity's own position, heading 0.
void Game::computeRespawnPoint(RespawnRecord& record, MoeEntity* player, const Vec3* offset) {
    MoeEntity* spawn = nullptr;
    if (GameOptions::get().isMultiplayer()) {
        const auto spawns = MALevelStart::spawnPoints();
        const auto index = static_cast<std::size_t>(player_access::teamSpawnIndex(player));
        if (MoeEntityLibrary* lib = World::get().levelLibrary(); lib != nullptr && index < spawns.size())
            spawn = lib->findByUid(spawns[index], true);
    }
    if (spawn == nullptr) {
        record.mode = 1;
        const Vec3 p = entity_access::dummyPosition(player);
        record.x = p.x;
        record.y = p.y;
        record.z = p.z;
        if (offset != nullptr) {
            record.x = static_cast<float>(static_cast<X87>(record.x) + offset->x);
            record.y = static_cast<float>(static_cast<X87>(offset->y) + record.y);
            record.z = static_cast<float>(static_cast<X87>(offset->z) + record.z);
        }
        record.headingDeg = 0.0f;
        return;
    }
    const Vec3 p = entity_access::dummyPosition(spawn);
    const float radius = static_cast<float>(static_cast<X87>(MALevelStart::randomDistanceOf(spawn)) * kHalf);
    const auto count = static_cast<std::int32_t>(PlayerList::players().size());
    const float angle = static_cast<float>(static_cast<X87>(player_access::index(player)) /
                                           static_cast<X87>(count) * math::kTwoPiF);
    float s = 0.0f;
    float c = 0.0f;
    math::sinCos(angle, &s, &c);
    const X87 zOffset = static_cast<X87>(radius) * c - static_cast<X87>(s) * kZero;
    const X87 xOffset = static_cast<X87>(radius) * s + static_cast<X87>(c) * kZero;
    record.mode = 1;
    record.x = static_cast<float>(p.x + xOffset);
    record.y = p.y;
    record.z = static_cast<float>(p.z + zOffset);
    if (offset != nullptr) {
        record.x = static_cast<float>(static_cast<X87>(record.x) + offset->x);
        record.y = static_cast<float>(static_cast<X87>(offset->y) + record.y);
        record.z = static_cast<float>(static_cast<X87>(offset->z) + record.z);
    }
    record.headingDeg =
        static_cast<float>(static_cast<X87>(MALevelStart::orientationOf(spawn)) * kDegreesPerRadian);
}

// MA 0x000ce930 Game::ProcessRespawnRequests
void Game::processRespawnRequests() {
    for (int i = 0; i < kMaxPlayers; ++i) {
        if ((g_respawnMask & (1u << i)) == 0)
            continue;
        MoeEntity* player = PlayerList::getPlayer(i, nullptr);
        player_access::setRespawnTime(player, static_cast<float>(engine::gameTimer().gameTime()));
        if (player_access::vehicle(player) != nullptr) {
            // The body's position (+0x48). OpenMA: a vehicle without a body
            // (not activated yet) gives its own position.
            MoeEntity* old = player_access::vehicle(player);
            const engine::MoePhysicsBody* body = entity_access::body(old);
            player_access::setDeathPosition(player, body != nullptr ? body->state().position
                                                                    : entity_access::position(old));
        }
        const RespawnRecord& record = g_respawn[static_cast<std::size_t>(i)];
        if (record.mode == 0) {
            spawnPlayerVehicle(i, true, 0, true);
        } else if (record.mode == 1) {
            DecalMgr::get()->deleteAll(); // MA 0x000cc060, 0x00182470
            std::uint32_t tpl = player_access::loadoutTemplate(player);
            if (tpl == 0xffffffffu)
                tpl = 0;
            spawnPlayerVehicle(i, true, tpl, true);
            MoeEntity* vehicle = player_access::vehicle(player);
            const Vec3 position{record.x, record.y, record.z};
            entity_access::setPosition(vehicle, position);
            // The body's previous state (+0x04) and network target (+0xd0)
            // take the position and the heading too (OpenMA: a vehicle may
            // have no body yet).
            engine::MoePhysicsBody* body = entity_access::body(vehicle);
            if (body != nullptr) {
                body->prevState().position = position;
                body->netState().position = position;
            }
            entity_access::setHeading(vehicle, record.headingDeg);
            if (body != nullptr) {
                body->prevState().heading = record.headingDeg; // +0x30
                body->netState().heading = record.headingDeg;  // +0xfc
            }
            if (engine::SceneNode* node = entity_access::sceneNode(vehicle)) {
                node->setPosition(position);
                Transform rotation;
                rotation.setEuler(static_cast<float>(static_cast<X87>(record.headingDeg) * kRadiansPerDegree),
                                  0.0f, 0.0f);
                node->setRotation(rotation);
                node->updateTransforms(false);
            }
        } else if (record.mode == 2) {
            g_pendingMission = GameOptions::get().missionPath();
            restartLevel(i, GameOptions::get().playerMechUid(i));
            return;
        }
    }
    g_respawnMask = 0;
}

// MA 0x000cc8c0 Game::GetSpawnPoint
MoeEntity* Game::getSpawnPoint(int index) {
    const auto spawns = MALevelStart::spawnPoints();
    MoeEntityLibrary* lib = World::get().levelLibrary();
    if (lib == nullptr || index < 0 || static_cast<std::size_t>(index) >= spawns.size())
        return nullptr;
    return lib->findByUid(spawns[static_cast<std::size_t>(index)], true);
}

// MA 0x000cd950 Game::IsSpawnPointOccupied. The SDS holds scene nodes, whose
// owner (+0x150) is their entity.
bool Game::isSpawnPointOccupied(const Vec3& position, float radius) {
    if (radius < 10.0f)
        radius = 10.0f;
    engine::SDS* sds = World::get().sds();
    if (sds == nullptr)
        return false;
    std::vector<void*> hits;
    if (sds->querySphere(position, radius, hits) == 0)
        return false;
    for (void* hit : hits) {
        auto* owner = static_cast<MoeEntity*>(static_cast<engine::SceneNode*>(hit)->owner());
        if (owner != nullptr && owner->isKindOf(class_ids::MAMech()) && entity_access::hitPoints(owner) != 0)
            return true;
    }
    return false;
}

// MA 0x000cdac0 Game::PickTeamSpawnPoint: the index into the spawn-point
// vector; the draw is the game RNG's (0x384980, seeded from the clock).
std::uint32_t Game::pickTeamSpawnPoint(MoeEntity* mech) {
    World::get();
    const int team = nation::toTeamIndex(entity_access::nation(mech));
    bool ignoreOccupancy = false;
    for (;;) {
        std::vector<std::uint32_t> candidates;
        const auto spawns = MALevelStart::spawnPoints();
        MoeEntityLibrary* lib = World::get().levelLibrary();
        for (std::uint32_t i = 0; i < spawns.size(); ++i) {
            MoeEntity* spawn = lib != nullptr ? lib->findByUid(spawns[i], true) : nullptr;
            if (spawn == nullptr)
                continue; // OpenMA: the original reads the null entity's team and faults
            const std::int32_t teamIndex = MALevelStart::teamIndexOf(spawn);
            if (teamIndex != 0 && team != teamIndex - 1)
                continue;
            if (!ignoreOccupancy) {
                const float radius =
                    static_cast<float>(static_cast<X87>(MALevelStart::randomDistanceOf(spawn)) * kHalf);
                if (isSpawnPointOccupied(entity_access::dummyPosition(spawn), radius))
                    continue;
            }
            candidates.push_back(i);
        }
        if (!candidates.empty()) {
            const std::uint32_t u = GameRandom::get().next();
            return candidates[u % static_cast<std::uint32_t>(candidates.size())];
        }
        if (ignoreOccupancy)
            return 0;
        ignoreOccupancy = true;
    }
}

} // namespace ma::game
