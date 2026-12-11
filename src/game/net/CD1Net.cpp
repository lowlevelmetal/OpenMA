// CD1Net, the d1Net session (unit G40; local/re/maps/net.md 8): the object,
// the local game's set-up and the session's players. See CD1Net.h and
// docs/parity/G40-d1net.md.
#include "game/net/CD1Net.h"

#include "core/Log.h"
#include "core/Scalar.h"
#include "core/StringUtil.h"
#include "core/Transform.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntity.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/scene/SceneMgr.h"
#include "engine/scene/SceneNode.h"
#include "engine/text/TextWriter.h"
#include "game/camera/MACamera.h"
#include "game/entity/MADummyObj.h"
#include "game/entity/MAEntity.h"
#include "game/entity/Nation.h"
#include "game/mission/MALevelStart.h"
#include "game/mission/MPGameType.h"
#include "game/net/G40Pending.h"
#include "game/player/GameOptions.h"
#include "game/player/MAPlayer.h"
#include "game/player/PlayerAccess.h"
#include "game/world/EntityAccess.h"
#include "game/world/Game.h"
#include "game/world/GameClassIds.h"
#include "game/world/World.h"

#include <chrono>
#include <cstdlib>
#include <vector>

namespace ma::game {

namespace pending = g40_pending;

namespace {

using engine::MoeEntity;
using engine::MoeEntityLibrary;

std::unique_ptr<CD1Net> g_instance;               // 0x00389830
constexpr std::uint32_t kImagePlayMask = 1;       // 0x0034e19c's value in the image
std::uint32_t g_playMask = kImagePlayMask;        // 0x0034e19c
std::uint32_t g_localSeed = 0;                    // 0x0038982c
std::optional<std::uint32_t> g_tickCountOverride; // OpenMA (tests)

// The camera template CreateRemotePlayer spawns for a player on this
// console (World::SpawnTemplate(library, 0x524, 0, 0, 0)).
constexpr std::uint32_t kPlayerCameraTemplate = 0x524;
// The flags CreateRemotePlayer sets on a remote player's 'Mech (+0x04).
constexpr std::uint32_t kRemoteVehicleFlags = 0x30000;
// The game types the session's rules single out (MissionEntryTable.ini).
constexpr std::int32_t kGameTypeNotIt = 4;
constexpr std::int32_t kGameTypeGrinder = 6;

constexpr float kHalf = 0.5f;                   // 0x2e9e64
constexpr float kZero = 0.0f;                   // 0x2e83ac
constexpr float kDegreesPerRadian = 57.295776f; // 0x2f6cc0
constexpr float kSecondsPerMinute = 60.0f;      // 0x2e9aa4
constexpr X87 kTwoTo32 = 4294967296.0;          // 0x2e98bc (FILD's unsigned correction)

// SetMode's name for every port (0x003136c8, a wide "undef").
constexpr const char16_t* kUndefinedName = u"undef";

// "%s's Camera" (0x00313710) and "%s's Input" (0x00313704) through the debug
// text buffer (MA 0x00200d70, _vsnprintf into 4 KiB).
std::string ownedName(const std::string& owner, std::string_view what) {
    std::string text = owner + "'s " + std::string(what);
    if (text.size() > 0xfff)
        text.resize(0xfff);
    return text;
}

} // namespace

// --- the object -----------------------------------------------------------------------------

// MA 0x001b0600 CD1Net::Get
CD1Net& CD1Net::get() {
    if (g_instance == nullptr)
        g_instance = std::make_unique<CD1Net>(); // operator new(0xb28)
    return *g_instance;
}

void CD1Net::destroy() {
    g_instance.reset();
    g_playMask = kImagePlayMask;
    g_localSeed = 0;
    g_tickCountOverride.reset();
}

// MA 0x001b0240 CD1Net::CD1Net: the members' initialisers are the
// constructor's values (the slots 0 and 1, the settings 3, 20, 8, 0, 8, 0,
// the rest zero); the ports' tables it leaves alone.
CD1Net::CD1Net() = default;

CD1Net::~CD1Net() = default;

std::uint32_t CD1Net::playMask() {
    return g_playMask;
}

// MA 0x001a9ff0
void CD1Net::setPlayMask(std::uint32_t mask) {
    g_playMask = mask;
}

std::uint32_t CD1Net::localSeed() {
    return g_localSeed;
}

// GetTickCount(): the steady clock's milliseconds, or OPENMA_DEBUG_SEED as
// for the game RNG (GameRandom::constructionSeed), or a test's value.
std::uint32_t CD1Net::tickCount() {
    if (g_tickCountOverride)
        return *g_tickCountOverride;
    if (const char* text = std::getenv("OPENMA_DEBUG_SEED"); text != nullptr && *text != '\0')
        return static_cast<std::uint32_t>(std::strtoul(text, nullptr, 0));
    const auto now = std::chrono::steady_clock::now().time_since_epoch();
    return static_cast<std::uint32_t>(std::chrono::duration_cast<std::chrono::milliseconds>(now).count());
}

void CD1Net::setTickCountOverride(std::optional<std::uint32_t> ms) {
    g_tickCountOverride = ms;
}

// --- the session's set-up -------------------------------------------------------------------

// MA 0x001b1cc0 (assembly read)
bool CD1Net::setMode(std::int32_t mode) {
    m_mode = mode;
    m_flag32d = false;
    if (mode != kLocal) {
        pending::CLobby_SetMode(mode != kSystemLink ? 2 : 1);
        pending::CLobby_SetLocalPlayers(static_cast<std::uint8_t>(g_playMask & 0xff));
    }
    for (int i = 0; i < kPorts; ++i) {
        m_portNames[static_cast<std::size_t>(i)] = kUndefinedName; // MA 0x000923d0 (assign)
        m_portMechs[static_cast<std::size_t>(i)] = 0;
        m_portTeams[static_cast<std::size_t>(i)] = 0;
    }
    if (mode == kSystemLink) {
        pending::CLobby_SearchLanGames(true);
        m_state = 2;
    } else if (mode == kXboxLive) {
        pending::CLobby_LogOn(); // +0x768, +0x360
        m_field35c = 0;
        m_state = 7;
    }
    return true;
}

// MA 0x001b18b0 (assembly read). The defaults are six dwords on the stack;
// the seventh, which the local game copies too, is not written there (OpenMA:
// 0).
bool CD1Net::setUpSession(std::string_view mission, const char16_t* /*display*/,
                          NetSessionSettings* settings) {
    m_flag5c8 = false;
    NetSessionSettings defaults;
    NetSessionSettings* s = settings != nullptr ? settings : &defaults;
    m_gameType = s->gameType;
    if (s->gameType == kGameTypeGrinder) {
        s->points = 0;
        s->timeLimit = 0;
    }
    if (m_mode == kLocal) {
        m_mission.assign(mission); // +0x634 (MA 0x00013f90)
        m_settings = *s;           // rep movsd, 7 dwords
        g_localSeed = tickCount(); // GetTickCount (MA 0x00016876)
        for (int i = 0; i < kPorts; ++i) {
            m_portTeams[static_cast<std::size_t>(i)] = 0;
            m_portMechs[static_cast<std::size_t>(i)] = 0;
            m_port690[static_cast<std::size_t>(i)] = 1;
        }
        return true;
    }
    // The network modes: the LAN search stopped (system link), the game
    // hosted, its game info filled ("mission", "points", "rseed", "players",
    // "timelimit", ...) and advertised, the per-port lobby state, +0x5f0 the
    // time limit, state 4.
    if (m_mode == kSystemLink)
        pending::CLobby_SearchLanGames(false);
    pending::CLobby_HostGame();
    return true;
}

// MA 0x001af0a0
bool CD1Net::setPortMech(std::int32_t port, std::uint32_t mech, bool replace) {
    if (m_mode == kLocal) {
        m_portMechs[static_cast<std::size_t>(port & 3)] = mech;
        return true;
    }
    pending::Msg_SendPortMech(port, mech, replace);
    return true;
}

// MA 0x001abb20
std::uint32_t CD1Net::portMech(std::int32_t port) const {
    if (m_mode == kLocal)
        return m_portMechs[static_cast<std::size_t>(port & 3)];
    return pending::CLobby_PortMech(port);
}

// --- the session's players ------------------------------------------------------------------

// MA 0x001ab570. The local branch builds each record afresh on the stack;
// its fields not listed here are the record's zero-initialised ones.
bool CD1Net::forEachPlayer(PlayerCallback callback, void* context, std::int32_t filter) {
    if (m_mode != kLocal) {
        // The lobby's peers (CLobby::IsPeerValid, GetPeer, their four
        // controllers each), sorted and filtered: none before the messaging
        // layer is initialised, which OpenMA does not do yet.
        (void)filter;
        const std::uint32_t slots = pending::CMessagingLayer_PeerSlots();
        (void)slots;
        return true;
    }
    // The order: the ports up from 0 when the mask's first port is the first
    // slot's, else down from 3.
    bool ascending = true;
    for (std::uint32_t port = 0; port < kPorts; ++port) {
        if ((g_playMask & (1u << port)) != 0) {
            ascending = static_cast<std::uint32_t>(m_slots[0]) == port;
            break;
        }
    }
    for (std::uint32_t i = 0; i < kPorts; ++i) {
        const std::uint32_t port = ascending ? i : 3 - i;
        if ((g_playMask & (1u << port)) == 0) // read again each time (the callback may change it)
            continue;
        const auto p = static_cast<std::size_t>(port);
        NetPlayerRecord record;
        record.name = m_portNames[p].c_str();
        record.netId = static_cast<std::int32_t>(port);
        record.globalId = 0;
        record.port = static_cast<std::int32_t>(port);
        record.mech = m_portMechs[p];
        record.team = m_portTeams[p];
        record.field18 = 0;
        record.index = static_cast<std::int32_t>(port);
        record.field20 = static_cast<std::uint32_t>(m_slots[0]) != port ? 1 : 0;
        record.active = true;
        record.field25 = false;
        record.local = true;
        record.field27 = true;
        record.field28 = false;
        record.field29 = true;
        record.voice = true;
        record.field2b = m_port690[p];
        record.field2c = true;
        record.peerInfo = 0;
        if (!callback(record, context))
            return false;
    }
    return true;
}

// MA 0x001b3090
bool CD1Net::createPlayers() {
    forEachPlayer(&CD1Net::createRemotePlayer, this, 2);
    return true;
}

// MA 0x001b2cc0 CD1Net::CreateRemotePlayer (assembly read). OpenMA: without
// a level library, a terrain, a camera or a 'Mech the steps that would use
// them are skipped (the original uses them unchecked).
bool CD1Net::createRemotePlayer(NetPlayerRecord& record, void* net) {
    auto* self = static_cast<CD1Net*>(net);
    World& world = World::get();
    MoeEntityLibrary* library = world.levelLibrary(); // World+0x98
    if (library == nullptr)
        return true;
    MoeEntity* terrain = library->root() != nullptr
                             ? library->findFirstOfClass(*library->root(), engine::classId("MATerrain"))
                             : nullptr;
    const std::int32_t type = self->gameType();
    std::int32_t team = mp_game_type::isFreeForAll(type) ? record.index : record.team; // MA 0x000fe0c0
    if (type == kGameTypeGrinder)
        team = 0;

    MoeEntity* entity = library->createEntity(class_ids::MAPlayer());
    const char* narrow = engine::narrowToAscii(record.name); // MA 0x0007ae40
    entity->setDescription(narrow != nullptr ? std::string(narrow) : std::string());
    MAPlayer* player = asMAPlayer(entity);
    if (player != nullptr)
        player->setName(record.name != nullptr ? std::u16string_view(record.name) : std::u16string_view());
    entity->setUid(library->allocateUid());
    if (terrain != nullptr)
        entity->attachTo(terrain, true);
    if (player != nullptr) {
        player->setLocal(record.local); // +0xc2
        player->setPort(record.port);   // +0xcc
        player->setNetKey(
            static_cast<std::uint16_t>((static_cast<std::uint32_t>(record.globalId) & 0xff) << 8 |
                                       (static_cast<std::uint32_t>(record.port + 1) & 0xff)));
        player->setNation(nation::fromTeamIndex(team));                // +0x90 (MA 0x001032e0)
        player->setNetId(record.netId);                                // +0xb8
        player->setCanBeIt(true);                                      // +0xc3
        player->setPeerInfo(record.peerInfo);                          // +0xbc
        player->setSkinIndex(static_cast<std::uint32_t>(record.team)); // +0xd8
    }
    library->registerUid(*entity);

    if (self->mode() != kLocal && record.voice)
        pending::Voice_AddRemotePlayer(record.team, record.peerInfo);

    if (record.local) {
        MoeEntity* camera = world.spawnTemplate(library, kPlayerCameraTemplate, false, false, false);
        // IsKindOf(MACamera): asked, not used.
        if (camera != nullptr) {
            camera->setDescription(ownedName(entity->description(), "Camera"));
            camera->attachTo(entity, true);
            if (camera->isKindOf(class_ids::MACamera()))
                static_cast<MACamera*>(camera)->setDefaultCamera(true); // +0xb9
        }
        MoeEntity* input = library->createEntity(engine::classId("MAInput"));
        input->setDescription(ownedName(entity->description(), "Input"));
        input->setUid(library->allocateUid());
        input->attachTo(entity, true);
        library->registerUid(*input);
    }

    const std::uint32_t mechTemplate = record.mech;
    MoeEntity* vehicle = world.spawnTemplate(library, mechTemplate, true, true, false);
    // IsExactly(MAMech): asked, not used.
    if (vehicle == nullptr)
        return true;
    vehicle->attachTo(entity, true);
    if (MAEntity* v = asMAEntity(vehicle))
        v->setNation(entity_access::nation(entity)); // +0x90
    if (player != nullptr)
        player->setLoadoutTemplate(mechTemplate); // +0x194
    if (record.local)
        pending::CD1Net_TrackEntity(vehicle, 0); // this+4, slot 2
    else
        vehicle->setFlags(vehicle->flags() | kRemoteVehicleFlags);
    entity_access::clonePowerupDrops(vehicle); // MA 0x000e8570
    return true;
}

// MA 0x001acdd0
std::uint32_t CD1Net::randomSeed() const {
    if (m_mode == kLocal)
        return g_localSeed;
    return pending::CLobbyGameInfo_RandomSeed();
}

// MA 0x001b28b0 (assembly read)
std::uint32_t CD1Net::pickStartPoint(std::uint32_t seed, std::int32_t team) {
    const std::vector<std::uint32_t>& points = MALevelStart::spawnPoints();
    MoeEntityLibrary* library = World::get().levelLibrary();
    std::vector<std::uint32_t> candidates;
    for (std::uint32_t uid : points) {
        MoeEntity* start = library != nullptr ? library->findByUid(uid, true) : nullptr;
        // IsExactly(MALevelStart): asked, not used.
        const std::int32_t startTeam = MALevelStart::teamIndexOf(start); // +0xac
        if (startTeam == 0 || team == startTeam - 1)
            candidates.push_back(uid);
    }
    if (!candidates.empty())
        return candidates[seed % static_cast<std::uint32_t>(candidates.size())];
    return points.empty() ? 0 : points.front();
}

// MA 0x001adbe0
MoeEntity* CD1Net::findPlayerByNetKey(std::uint16_t key) {
    const auto count = static_cast<std::int32_t>(PlayerList::players().size());
    for (std::int32_t i = 0; i < count; ++i) {
        MoeEntity* entity = PlayerList::getPlayer(i, nullptr);
        const MAPlayer* player = asMAPlayer(entity);
        if (player != nullptr && player->netKey() == key)
            return entity;
    }
    return nullptr;
}

// MA 0x001b2a90 (assembly read). The step is 2 pi over the player count
// rounded to float (FILD, FDIVR, FSTP); each angle is i times it rounded to
// float as SinCos's argument. OpenMA: a player whose start point names no
// entity is left where it is (the original reads through it).
bool CD1Net::placeStartingMechs() {
    World& world = World::get();
    MoeEntityLibrary* library = world.levelLibrary(); // World+0x98
    const std::uint32_t seed = randomSeed();
    const auto count = static_cast<std::uint32_t>(PlayerList::players().size());
    if (count != 0 && library != nullptr) {
        const auto step = static_cast<float>(static_cast<X87>(math::kTwoPiF) / static_cast<X87>(count));
        for (std::uint32_t i = 0; i < count; ++i) {
            MoeEntity* player = PlayerList::getPlayer(static_cast<std::int32_t>(i), nullptr);
            MoeEntity* vehicle = player_access::vehicle(player);                          // MA 0x000d2880
            const std::int32_t team = nation::toTeamIndex(entity_access::nation(player)); // MA 0x001032f0
            if (MAPlayer* p = asMAPlayer(player))
                p->setTeamSpawnIndex(static_cast<std::int32_t>(seed + i)); // +0xd4
            MoeEntity* start = library->findByUid(pickStartPoint(seed + i, team), true);
            // IsExactly(MALevelStart): asked, not used.
            if (start == nullptr)
                continue;
            Vec3 position = entity_access::dummyPosition(start); // slot 24 (+0x60)
            const auto radius =
                static_cast<float>(static_cast<X87>(MALevelStart::randomDistanceOf(start)) * kHalf); // +0xa8
            const auto angle =
                static_cast<float>(static_cast<X87>(static_cast<std::int32_t>(i)) * static_cast<X87>(step));
            float s = 0.0f;
            float c = 0.0f;
            math::sinCos(angle, &s, &c); // MA 0x001f5dc0
            const X87 zOffset = static_cast<X87>(radius) * c - static_cast<X87>(s) * kZero;
            const X87 xOffset = static_cast<X87>(radius) * s + static_cast<X87>(c) * kZero;
            position.x = static_cast<float>(static_cast<X87>(position.x) + xOffset);
            position.z = static_cast<float>(static_cast<X87>(position.z) + zOffset);
            if (player != nullptr && player->isKindOf(engine::classId("MADummyObj")))
                static_cast<MADummyObj*>(player)->setPosition(position);  // slot 25 (+0x64)
            const float orientation = MALevelStart::orientationOf(start); // +0xa4, radians
            entity_access::setPosition(vehicle, position);                // MA 0x000e76b0
            entity_access::setHeading(vehicle, static_cast<float>(static_cast<X87>(orientation) *
                                                                  kDegreesPerRadian)); // MA 0x000e7790
            if (engine::SceneNode* node = entity_access::sceneNode(vehicle)) {         // +0xa8
                node->setPosition(position);                                           // slot 12
                Transform rotation;
                rotation.setEuler(orientation, 0.0f, 0.0f); // MA 0x001f56c0
                node->setRotation(rotation);                // slot 13
            }
        }
    }
    const std::int32_t type = m_gameType;
    world.clearItPlayer(); // MA 0x000c73b0
    if (type == kGameTypeNotIt)
        world.pickRandomPlayer(); // MA 0x000c7db0
    m_field744 = 0;
    if (engine::SceneMgr* scene = world.sceneMgr()) // World+0x14 (MA 0x0002fba0)
        scene->update(0);                           // MA 0x0004b6a0
    return true;
}

// MA 0x001b27b0
bool CD1Net::startSession() {
    const std::int32_t type = m_gameType;
    World& world = World::get();
    world.clearItPlayer();
    if (type == kGameTypeNotIt)
        world.pickRandomPlayer();
    m_field744 = 0;
    return true;
}

// --- the match's start ----------------------------------------------------------------------

// MA 0x001a9ce0
bool CD1Net::hasTimeLimit() const {
    if (m_mode == kLocal)
        return m_settings.timeLimit != 0;
    return m_sessionTimeLimit != 0;
}

// MA 0x001aaca0 (assembly read): FILD of the minutes (unsigned for the
// session's), FMUL by 60.0f, FSTP float.
void CD1Net::startTimeLimit() {
    m_timeElapsed = 0.0f;
    m_timeLimitRunning = true;
    X87 minutes = 0.0;
    if (m_mode == kLocal) {
        minutes = static_cast<X87>(m_settings.timeLimit);
    } else {
        minutes = static_cast<X87>(static_cast<std::int32_t>(m_sessionTimeLimit));
        if (static_cast<std::int32_t>(m_sessionTimeLimit) < 0)
            minutes += kTwoTo32;
    }
    m_timeLimitSeconds = static_cast<float>(minutes * kSecondsPerMinute);
    m_timeLimitStart = static_cast<float>(engine::gameTimer().gameTime()); // 0x00364610
}

// MA 0x001a9d30
X87 CD1Net::timeLeft() const {
    return static_cast<X87>(m_timeLimitSeconds) - static_cast<X87>(m_timeElapsed);
}

// MA 0x001ac2b0
void CD1Net::resetVoice() {
    if (m_mode == kLocal)
        return;
    pending::Voice_Reset();
}

// MA 0x001ac290
void CD1Net::startVoice() {
    if (m_mode == kLocal)
        return;
    pending::Voice_Start();
}

// MA 0x001af190
bool CD1Net::sendPlayerLoaded() {
    if (m_mode != kLocal)
        pending::Msg_SendPlayerLoaded();
    return true;
}

// --- OpenMA: the direct launch's local game -------------------------------------------------

std::uint32_t CD1Net::debugLocalGameMask() {
    const char* text = std::getenv("OPENMA_DEBUG_NET_LOCAL");
    if (text == nullptr || *text == '\0')
        return 0;
    char* end = nullptr;
    const unsigned long mask = std::strtoul(text, &end, 0);
    if (end == text || *end != '\0' || mask == 0 || mask > 0xf) {
        log::warn("net: OPENMA_DEBUG_NET_LOCAL={} is not a mask of pads 1-4 (1-15); ignored", text);
        return 0;
    }
    return static_cast<std::uint32_t>(mask);
}

void CD1Net::setUpLocalGame(std::uint32_t padMask, std::string_view mission) {
    // MAMenuNetLan::Update (MA 0x000926f0): the two profiles' ports, then
    // SetMode(2).
    std::int32_t first = -1;
    std::int32_t second = -1;
    for (std::int32_t port = 0; port < kPorts; ++port) {
        if ((padMask & (1u << static_cast<std::uint32_t>(port))) == 0)
            continue;
        if (first < 0)
            first = port;
        else if (second < 0)
            second = port;
    }
    m_slots = {first, second};
    setMode(kLocal);
    setPlayMask(padMask);
    // MAMenuNetNewGame::Update (MA 0x00091830): the mission's header loaded,
    // then the session with the chosen settings; here the mission table's
    // game type for the level and the defaults.
    if (Game* game = GameOptions::get().game())
        game->loadMissionHeader(mission); // MA 0x000ce2c0
    NetSessionSettings settings;
    for (const MpMissionEntry& entry : World::get().mpMissions()) {
        if (str::iequals(entry.path, mission)) {
            settings.gameType = entry.gameType;
            break;
        }
    }
    setUpSession(mission, nullptr, &settings);
    // MAMenuNetLanLobby::Open (MA 0x000a1280): each port's first allowed
    // 'Mech for its profile (0 for the first slot, 1 for the second, -1).
    for (std::int32_t port = 0; port < kPorts; ++port) {
        if ((g_playMask & (1u << static_cast<std::uint32_t>(port))) == 0)
            continue;
        const int profile = m_slots[0] == port ? 0 : (m_slots[1] == port ? 1 : -1);
        setPortMech(port, World::firstAllowedMech(profile), true);
    }
    log::info("net: a local game of pads {:#x} on {} (game type {}, seed {})", padMask, mission, m_gameType,
              g_localSeed);
}

} // namespace ma::game
