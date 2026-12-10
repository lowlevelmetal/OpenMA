#pragma once

// Game (MA vtable 0x002f9d30, 13 slots; local/re/maps/gameobj.md 1, 3-12):
// the game's MoeSystem. It owns the level library (an MAEntityLibrary), the
// header library the menus read mission headers into and the music
// controller, and runs the gameplay frame's two halves: Update (slot 5: the
// Update pass, the scene, the particles) before the scene is drawn, and
// PostUpdate (slot 10: the Execute pass, the message queue, the entity
// limiters, the deferred deletes, then a requested level change and the
// respawns) after it. It also loads, activates, reshapes, restarts and
// unloads levels and spawns the players' vehicles.
//
// MAGame (MAGame.h) is the class the App creates; it differs only in slots
// 11 and 12 (the level transition screen).

#include "core/Vector.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/moe/MoeSystem.h"
#include "game/audio/MusicController.h"

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

namespace ma::engine {
class mgTexture;
}

namespace ma::game {

// A respawn request (0x387b00 + 20 * player).
struct RespawnRecord {
    std::int32_t mode = 0; // 0 where the mech died, 1 at x/y/z, 2 reload the mission
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float headingDeg = 0.0f;
};

class Game : public engine::MoeSystem {
public:
    static constexpr int kMaxPlayers = 12;

    // The pass mask 0x387ae4 (Game::Game ORs in 0x3f).
    static constexpr std::uint32_t kPassExecuteFilter = 1u << 0;
    static constexpr std::uint32_t kPassFilterClasses = 1u << 2;
    static constexpr std::uint32_t kPassUpdate = 1u << 4;
    static constexpr std::uint32_t kPassExecute = 1u << 5;
    static constexpr std::uint32_t kPassSkipScene = 1u << 8;
    static constexpr std::uint32_t kPassSkipChatter = 1u << 9;
    static constexpr std::uint32_t kPassSkipParticles = 1u << 10;

    // MA 0x000cc0d0 Game::Game: the MoeSystem, the header library (+0x08),
    // the music controller (+0x88), CreateLevelLibrary (slot 8), the pass
    // mask |= 0x3f, the second stagger divisor, the header root, the path DB,
    // the allocation serial and the blob-shadow state cleared; the Game
    // becomes 0x387ad4.
    Game();
    // slot 2 MA 0x000cc170 Game::ScalarDeletingDtor, MA 0x000cba90
    // Game::~Game: the shadow texture released (its slot 10), the music
    // controller and the header library destroyed, then the MoeSystem.
    ~Game() override;

    // --- vtable 0x002f9d30 -----------------------------------------------------
    // slot 3 (+0x0c) MA 0x000cc190 Game::Init: the base's, then World::Get and
    // its steps in order, each failure ending it: file cache, core archives,
    // text manager, renderer link, scene, effects, sound; the saved volumes
    // (written back as the defaults when missing) given to the sound manager's
    // channels 0, 2 and 1; font manager, fonts, the movie manager on the sound
    // manager; the string tables frontend and persistent.
    bool init() override;
    // slot 4 (+0x10) MA 0x000cbba0 Game::Shutdown: MoeSystem's, then
    // World::Destroy.
    bool shutdown() override;
    // slot 5 (+0x14) MA 0x000cc3f0 Game::Update(dtMs, timeMs, unused), which
    // overrides MoeSystem::Execute: false without a level root.
    bool execute(std::uint32_t dtMs, std::uint32_t timeMs, EntityFilter filter) override;
    // slot 6 (+0x18) MA 0x000ccec0 Game::UnloadLevel (no caller found in
    // retail): unload walk, MoeSystem::Reset, path DB, decals, MAGameState,
    // the World's resource cache, the level scene ended, a leak report.
    bool reset() override;
    // slot 7 (+0x1c) LoadRoot: MoeSystem's.
    // slot 8 (+0x20) MA 0x000cbb20 Game::CreateLevelLibrary: a new
    // MAEntityLibrary, also World+0x98.
    bool createLibrary() override;
    // slot 9 (+0x24) MA 0x000cc2d0 Game::LoadCommonData: the World's global
    // libraries, the shard mesh and the scene renderer helper.
    virtual bool loadCommonData();
    // slot 10 (+0x28) MA 0x000ceb30 Game::PostUpdate(dtMs, timeMs, paused,
    // unused): without a pause the Execute pass (pre-order from the root,
    // MoeSystem::ExecuteEntityCB with dtMs, ExecutePassFilter when mask bit 0
    // is set); the message queue, the powerup and wreck limiters always; then
    // without a pause the deferred deletes, a level change and the respawns.
    virtual bool postUpdate(std::uint32_t dtMs, std::uint32_t timeMs, bool paused, std::uint32_t unused);
    // slot 11 (+0x2c) MA 0x000ccda0 Game::InstallInitHooks: the activation
    // pass's progress hooks installed and the counters cleared.
    virtual void beginLevelTransition();
    // slot 12 (+0x30) MA 0x000cc580 Game::RemoveInitHooks
    virtual void endLevelTransition();

    // OpenMA: Update by its name (slot 5).
    bool update(std::uint32_t dtMs, std::uint32_t timeMs) { return execute(dtMs, timeMs, nullptr); }

    // --- passes ---------------------------------------------------------------------
    // MA 0x000cc380 Game::UpdateEntityTree(entity, dtMs): slot 7 Update on the
    // entity, active or not, then, while +0x35 is set, on each child, the next
    // sibling read first.
    void updateEntityTree(engine::MoeEntity& entity, std::uint32_t dtMs);
    // MA 0x000cc300 Game::ExecutePassFilter: no children without +0x35; with
    // mask bit 2, none below roads, road groups, effects, references and
    // weapon loadouts.
    static bool executePassFilter(engine::MoeEntity& entity);

    // --- level load and unload ----------------------------------------------------------
    // MA 0x000ce460 Game::LoadLevelFile(path): the level library cleared and
    // loaded (the global templates as its template library); the MARoot's
    // mission fields copied into GameOptions and the path kept.
    bool loadLevelFile(std::string_view path);
    // MA 0x000ce2c0 Game::LoadMissionHeader(path): the same with the header
    // library, reading only the root entity (+0x78).
    bool loadMissionHeader(std::string_view path);
    // MA 0x000cccd0 Game::InitLevel: the activation of a loaded level (content
    // cache on, level scene, scene nodes, loadouts, the activation pass,
    // sub-objects, roads, the requests cleared, blob shadows, the allocation
    // serial, content cache off).
    bool initLevel();
    // MA 0x000cbbc0 (named World::PostLoadLevel; ECX is the Game): the
    // World's reshaping passes on the level library.
    void postLoadLevel();
    // MA 0x000ce5d0 Game::RestartLevel(player, loadout): a level change
    // (player -1, carrying 0x3849ec over) or a reload for a player.
    bool restartLevel(std::int32_t player, std::uint32_t loadout);
    // MA 0x000ce8f0 Game::RequestLevelChange(path, carry)
    static void requestLevelChange(std::string_view path, engine::MoeEntity* carry);

    // --- players and respawn ------------------------------------------------------------
    // MA 0x000cd6b0 Game::SpawnPlayerVehicle(player, respawn, template,
    // sceneNodes): the player's placeholder vehicle replaced by a new one from
    // the template (the placeholder's when 0), which becomes the player's
    // first child with the placeholder's UID, place, heading and sets.
    engine::MoeEntity* spawnPlayerVehicle(std::int32_t player, bool respawn, std::uint32_t templateUid,
                                          bool sceneNodes);
    // MA 0x000cc590 Game::ApplyPlayerWeaponLoadout(player, vehicle): the
    // vehicle's MAWeaponLoadout children replaced by a clone of the player's
    // loadout from GameOptions.
    void applyPlayerWeaponLoadout(std::int32_t player, engine::MoeEntity* vehicle);
    // MA 0x000ccaa0 Game::RequestRespawn(player, offset)
    static void requestRespawn(std::int32_t player, const Vec3* offset);
    // MA 0x000cbc70 Game::ConsumePlayerLife(player, settings): true when out of
    // lives (single player only).
    static bool consumePlayerLife(engine::MoeEntity* player, bool& respawnSpot, bool& reloadMission);
    // MA 0x000cc8f0 Game::ComputeRespawnPoint(record, player, offset)
    static void computeRespawnPoint(RespawnRecord& record, engine::MoeEntity* player, const Vec3* offset);
    // MA 0x000ce930 Game::ProcessRespawnRequests
    void processRespawnRequests();
    // MA 0x000cc8c0 Game::GetSpawnPoint(index): the MALevelStart of the
    // spawn-point vector's entry.
    static engine::MoeEntity* getSpawnPoint(int index);
    // MA 0x000cd950 Game::IsSpawnPointOccupied(position, radius): a live mech
    // within max(10, radius) of the position (an SDS sphere query).
    static bool isSpawnPointOccupied(const Vec3& position, float radius);
    // MA 0x000cdac0 Game::PickTeamSpawnPoint(mech): a random free spawn point
    // of the mech's team (the game RNG), else a random one of the team.
    static std::uint32_t pickTeamSpawnPoint(engine::MoeEntity* mech);

    // --- tree callbacks --------------------------------------------------------------------
    // MA 0x000cbbf0 Game::ReplaceSetMemberCB(entity, {old, new})
    static bool replaceSetMemberCB(engine::MoeEntity& entity, std::uint32_t oldUid, std::uint32_t newUid);
    // MA 0x000cc630 Game::PreserveEntityCB
    static bool preserveEntityCB(engine::MoeEntity& entity);
    // MA 0x000cc650 Game::ReinsertEntityCB(entity, {old, new, root})
    static bool reinsertEntityCB(engine::MoeEntity& entity, std::uint32_t oldUid, std::uint32_t newUid,
                                 const engine::MoeEntity* root);
    // MA 0x000cc6b0 Game::UnloadEntityCB, MA 0x000cbc10 Game::UnloadContinueFilter
    static bool unloadEntityCB(engine::MoeEntity& entity);
    static bool unloadContinueFilter(engine::MoeEntity& entity);
    // MA 0x000cc840 Game::InitProgressPreHook, MA 0x000cbc20
    // Game::InitProgressPostHook: the loading bar of the activation pass.
    static bool initProgressPreHook(engine::MoeEntity& entity, int phase);
    static bool initProgressPostHook(engine::MoeEntity& entity, int phase);
    // MA 0x000cc750 Game::DrawInitProgressBar
    void drawInitProgressBar() const;

    // MA 0x000d2b30 Game::RenderPlayerHUDs: each local player's controller
    // draws its HUD (slot 7) while its vehicle has HP.
    static void renderPlayerHUDs();
    // MA 0x000e9820 (named maybe_Game::RefreshTrackedNodeFlags): with the
    // tracked list's flag set and a level library, the scene nodes of the
    // listed UIDs lose render-state flags 0x100000 and 0x1800; the list is
    // emptied.
    static void refreshTrackedNodeFlags();

    // --- fields ---------------------------------------------------------------------------
    // MA 0x000cbdc0 (unnamed; OpenMA: GetMusicController): +0x88.
    MusicController* musicController() { return &m_music; }
    engine::MoeEntityLibrary& headerLibrary() { return m_headerLibrary; } // +0x08
    engine::MoeEntity* headerRoot() const { return m_headerRoot; }        // +0x78
    std::int32_t initTotal() const { return m_initTotal; }                // +0x7c
    std::int32_t initDone() const { return m_initDone; }                  // +0x80
    std::int32_t initPercent() const { return m_initPercent; }            // +0x84

    // 0x387ad4: the Game constructed last.
    static Game* instance();

protected:
    engine::MoeEntityLibrary m_headerLibrary;  // +0x08 (0x70 bytes)
    engine::MoeEntity* m_headerRoot = nullptr; // +0x78
    std::int32_t m_initTotal = 0;              // +0x7c
    std::int32_t m_initDone = 0;               // +0x80
    std::int32_t m_initPercent = 0;            // +0x84
    MusicController m_music;                   // +0x88 (0x40 bytes, unit G30)
};

// The Game's process state, globals in the original.
namespace game_state {
std::uint32_t passMask(); // 0x387ae4
void setPassMask(std::uint32_t mask);
std::uint32_t frameCounter();                              // 0x3849e0
bool staggerFlagA();                                       // 0x3849dd (dead: written, never read)
bool staggerFlagB();                                       // 0x3849de
void setStaggerDivisors(std::uint32_t a, std::uint32_t b); // 0x387adc, 0x387ae0
bool activeCameraValid();                                  // 0x3849d4
Vec3 activeCameraPosition();                               // 0x387bf0
bool unloading();                                          // 0x387ad8
bool activating();                                         // 0x387aed
void* currentPathDb();                                     // 0x387ae8 (MAPathDB, G11, sets it)
void setCurrentPathDb(void* db);
std::uint32_t allocationSerial();               // 0x3849d8
bool levelChangeRequested();                    // 0x3849e8
engine::MoeEntity* carryEntity();               // 0x3849ec
const std::string& pendingMission();            // 0x387af0
std::uint32_t respawnMask();                    // 0x3849e4
const RespawnRecord& respawnRecord(int player); // 0x387b00
engine::mgTexture* shadowTexture();             // 0x387acc
bool blobShadowsOn();                           // 0x387ad0
void setBlobShadows(engine::mgTexture* texture, bool on);
// The tracked-node list MA 0x000e9820 empties (0x387e08 flag, 0x387e0c
// vector of UIDs); MACorporal (G04, MA 0x000e9e50) fills it.
void trackNode(std::uint32_t uid);
void setTrackedNodesEnabled(bool on);
const std::vector<std::uint32_t>& trackedNodes();
// Everything back to the state before the first Game (tests).
void reset();
} // namespace game_state

} // namespace ma::game
