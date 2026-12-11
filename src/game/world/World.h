#pragma once

// The World singleton (MA 0x00384978, 0xa0 bytes; local/re/maps/gameobj.md 2,
// 4.5, boot.md 3.1): the game's handles on the engine's subsystems (sound,
// scene, effects, files, renderer, text, fonts), the global template
// library, the level library, the multiplayer mission table, and the
// level-load helpers that reshape the entity tree (templates' scene nodes and
// loadouts, group flattening, the no-iteration list, sub-object binding).
//
// Each subsystem is either handed in (the Init functions' argument) or
// created here, in which case a bit of the ownership word (+0x0c) says so
// and ~World destroys it: bit 0 the effects (+0x1c), 1 the file manager
// (+0x24), 2 the renderer link (+0x28), 3 the scene (+0x14), 4 the sound
// (+0x10), 5 the font manager (+0x30), 6 the file cache (+0x20).
//
// The engine systems that are not ported yet (sound, renderer, text, fonts,
// effects) are opaque pointers made by pending stubs (G02Pending.h); their
// stubs return null, so the corresponding Init steps fail until their units
// land, as the original fails when a subsystem cannot be created.

#include "core/GameSettings.h"
#include "core/Vector.h"
#include "engine/moe/MoeEntity.h"

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace ma::audio {
class Mixer;
} // namespace ma::audio

namespace ma::input {
class InputLayer;
} // namespace ma::input

namespace ma::vfs {
class FileCache;
class FileManager;
} // namespace ma::vfs

namespace ma::engine {
class MoeEntityLibrary;
class SceneNode;
class SceneMgr;
class SDS;
class mgD3DRenderer;
class SoundMgr;
class TextManager;
class TextTable;
class FontManager;
class TextWriter;
class mgMesh;
namespace mgfx {
class Manager;
class ParticleModule;
class StdCtrlModule;
} // namespace mgfx
} // namespace ma::engine

namespace ma::game {

class ChatterBox;
class ResourceCache;

// The network game interface the World forwards to (World+0x48): CD1Net's
// secondary vtable 0x00313618 at CD1Net+4 (19 slots, base Class_312f40 with
// pure slots 1-18; unit G40 implements it). Only the slots the World's
// wrappers call are declared; the names follow the implementations' callers
// and are low-confidence. Arguments are those of the implementations.
class NetGameHook {
public:
    NetGameHook(const NetGameHook&) = delete;
    NetGameHook& operator=(const NetGameHook&) = delete;

    // slot 1 (+0x04) MA 0x001b04d0: true without a network (mode 2) or on the
    // lobby's host.
    virtual bool isHost() = 0;
    // slot 2 (+0x08) MA 0x001b0850: starts tracking an entity (MATurret::Activate).
    virtual bool trackEntity(engine::MoeEntity* entity, std::uint32_t arg) = 0;
    // slot 3 (+0x0c) MA 0x001af020: stops tracking it (CD1Net::OnMsgMechState).
    virtual void untrackEntity(engine::MoeEntity* entity, std::uint32_t arg) = 0;
    // slot 4 (+0x10) MA 0x001ad900: sends a salvo fired (the shooter, the
    // aim object's target list, the group, the firing mode and its value;
    // MACorporal::SetWeaponTrigger, MA 0x000e7ab0).
    virtual std::uint32_t sendWeaponTrigger(engine::MoeEntity* shooter, const void* targets,
                                            std::int32_t group, std::uint32_t mode, float value) = 0;
    // slot 5 (+0x14) MA 0x001af760: sends damage, the source, the target and
    // its new hit points (MAEntity::TakeDamage pushes 0, 0 for the last two;
    // MechArmor::ApplyDamage).
    virtual std::uint32_t sendDamage(engine::MoeEntity* source, engine::MoeEntity* target,
                                     std::int32_t hitPoints, std::int32_t a, std::int32_t b) = 0;
    // slot 6 (+0x18) MA 0x001ad6f0: a kill or destruction report of the
    // entity (MACorporal::OnDamageMessage pushes 1, 1, 0, -1, -1;
    // MAMech::Update, MABuilding::OnDamage).
    virtual std::uint32_t sendDestroyed(engine::MoeEntity* entity, std::int32_t a, std::int32_t b,
                                        std::int32_t c, std::int32_t d, std::int32_t e) = 0;
    // slot 8 (+0x20) MA 0x001ad520 CD1Net::SendSpawnEffect(count, index,
    // position, template, number): a drop's power-ups for the peers
    // (MAPowerupDrop::SpawnPowerups; the message carries the counts as bytes).
    virtual std::uint32_t sendSpawnEffect(std::int32_t count, std::int32_t index, const Vec3& position,
                                          std::uint32_t templateUid, std::uint32_t number) = 0;
    // slot 9 (+0x24) MA 0x001abe10 (MAMech::PostDamage).
    virtual std::uint32_t slot9(engine::MoeEntity* mech, engine::MoeEntity* powerUp) = 0;
    // slot 10 (+0x28) MA 0x001af4f0 MANetGame::OnKillMessage (MechArmor::ApplyDamage
    // pushes the destroyed mech, 0, the attacking player's vehicle or null, 0).
    virtual std::uint32_t sendKill(engine::MoeEntity* victim, std::uint16_t b, engine::MoeEntity* vehicle,
                                   std::uint16_t d) = 0;
    // slot 11 (+0x2c) MA 0x001af680: the "it" player chosen
    // (MAGame::PickRandomPlayer).
    virtual std::uint32_t announceIt(engine::MoeEntity* player, std::uint8_t flag) = 0;
    // slot 12 (+0x30) MA 0x001abd80 (MAMover::SetDefense, MA 0x00107320: the
    // mover and whether its defense goes on).
    virtual std::uint32_t sendDefense(engine::MoeEntity* mover, std::uint8_t on) = 0;
    // slot 14 (+0x38) MA 0x001af400: relays a trigger that fired (MATrigger::Fire).
    virtual std::uint32_t sendTriggerFired(engine::MoeEntity* trigger) = 0;
    // slot 15 (+0x3c) MA 0x001aad00 (MAGlobalStats::Get/Set, MATriggerGameTime).
    virtual std::int32_t slot15() = 0;
    // slot 16 (+0x40) MA 0x001a9d10: the time limit in seconds (minutes * 60).
    virtual std::int32_t timeLimitSeconds() = 0;
    // slot 18 (+0x48) MA 0x001ac890 (PlayerController::OnBlack).
    virtual void slot18(engine::MoeEntity* player, bool on) = 0;

protected:
    NetGameHook() = default;
    ~NetGameHook() = default;
};

// The interface at World+0x4c (vtable 0x2f0744, 3 slots): the in-game HUD
// screen's secondary interface (MASingleHUDScreen+0x50, unit G32), set by its
// Open (MA 0x000839b0) and cleared by its Close (MA 0x000831d0). Its slot 1 is
// called by MACamera::EnableView through MA 0x000c7390.
class HudHook {
public:
    HudHook(const HudHook&) = delete;
    HudHook& operator=(const HudHook&) = delete;
    // slot 0: the deleting destructor (MA 0x00082e60; the HUD's thunk MA
    // 0x000833d0).
    virtual ~HudHook() = default;
    // slot 1 (+0x04) MA 0x00082d90: the HUD form shown or hidden.
    virtual void setVisible(bool visible) = 0;
    // slot 2 (+0x08) MA 0x00083010: whether the HUD form is shown.
    virtual bool isVisible() const = 0;

protected:
    // MA 0x00082e50 (the base's constructor: its vtable).
    HudHook() = default;
};

// A record of the load log's failed entities (the log object +0x148, 16
// bytes each: the class name, the error text, the template UID, the UID).
struct EntityInitError {
    std::string className;         // +0x00
    std::string message;           // +0x04
    std::uint32_t templateUid = 0; // +0x08
    std::uint32_t uid = 0;         // +0x0c
};

// An entry of the multiplayer mission table (World+0x34, 0x28 bytes each),
// made from a row of \Multiplay\MissionEntryTable.ini.
struct MpMissionEntry {
    std::string path;           // +0x00 "\Multiplay\" + the row's file
    std::u16string title;       // +0x0c the title text
    std::u16string description; // +0x18 the description text (" " without one)
    std::int32_t gameType = 0;  // +0x24 1..12, 0 for anything else
};

class World {
public:
    // The error report callback (+0x9c): (context, text).
    using ErrorCallback = void (*)(const void* context, const char* text);

    // MA 0x000cb000 World::Get: the singleton, constructed on first use.
    static World& get();
    // The singleton when it exists (OpenMA: the original reads 0x384978).
    static World* instance();
    // MA 0x000cb420 World::Destroy: ~World and the singleton cleared.
    static void destroy();

    // MA 0x000c8b90 World::World: every handle null, the "it" player -1; then
    // one object of every game class is constructed and destroyed at once
    // (the classes' first-use side effects, such as their heaps), in the
    // original's order, through the registry's factories (a class whose port
    // has not landed is skipped).
    World();
    // MA 0x000cadc0 World::~World
    ~World();
    World(const World&) = delete;
    World& operator=(const World&) = delete;

    // --- subsystem initialisation (Game::Init's steps) ---------------------
    // MA 0x000c6d90 World::InitFileCache(cache): the given one, or a new one
    // (owned, bit 6).
    bool initFileCache(vfs::FileCache* cache);
    // MA 0x000c7710 World::MountCoreArchives(files): the given file manager,
    // or the singleton's (FileManager::Get/Create; OpenMA: the one set with
    // setFileManager), with D:\Movies.mgf and D:\Text.mgf added (bit 1).
    bool mountCoreArchives(vfs::FileManager* files);
    // MA 0x000c6ef0 (named maybe_World::InitStep3; OpenMA: InitTextManager):
    // the text manager (+0x50) made when missing, then the language set
    // (GetGameLanguage when 0); answers SetLanguage's answer (a language
    // 1..4).
    bool initTextManager(int language);
    // MA 0x000c6cb0 (named maybe_World::InitRenderLink): the given renderer,
    // or the engine's (Renderer::GetChecked, owned, bit 2). OpenMA: the
    // renderer is given the World's file manager.
    bool initRenderLink(engine::mgD3DRenderer* renderer);
    // MA 0x000c7e50 (named maybe_World::InitScene): the given scene manager,
    // or a new LQTSDS (origin 0, 4096, 8 levels) at +0x18 and a SceneMgr on
    // the renderer (owned, bit 3), shut down and begun as a level scene.
    bool initScene(engine::SceneMgr* scene);
    // MA 0x000c7510 World::InitFX(manager): the given effects manager, or a
    // new mgFX manager with a ParticleModule (+0x94) and a StdCtrlModule
    // (+0x90) registered (bit 0).
    bool initFX(engine::mgfx::Manager* fx);
    // MA 0x000c7790 (named Game::InitSound; ECX is the World): the given
    // sound manager, or a new SoundMgr (bit 4), Init(0) and a Doppler factor
    // of 0.33f; a SoundMgr that fails to initialise is deleted.
    bool initSound(engine::SoundMgr* sound);
    // MA 0x000c6e20 (named maybe_World::InitStep8; OpenMA: InitFontManager):
    // the given font manager or a new one (bit 5), then its language set
    // (GetGameLanguage when 0); answers SetLanguage's answer.
    bool initFontManager(int language, engine::FontManager* fonts);
    // MA 0x000c7930 World::InitFonts: with a font manager and no writer yet,
    // \fonts\ArialReg20.mgfont and a text writer set up with it (+0x54).
    bool initFonts();
    // MA 0x000c7a70 World::LoadStringTables(which, level, load): string table
    // `which` (0 frontend, 1 persistent, 2 level%02d, 3 mplevel%02d) loaded
    // when `load` and not loaded yet, or released.
    bool loadStringTables(int which, int level, bool load);
    // MA 0x000c76a0 (named maybe_World::BeginLevelScene): the scene manager's
    // Init on the SDS, the level-scene byte, fog 0xff3c3c50 from 30 to 200,
    // fog and shadows on.
    bool beginLevelScene();
    // MA 0x000c6cf0 (unnamed; OpenMA: EndLevelScene): the scene shut down.
    bool endLevelScene();

    // --- common data (Game::LoadCommonData's steps) --------------------------
    // MA 0x000c8100 World::LoadGlobalLibraries: \Templates\GlobalEntities.wdf
    // (+0x04) and \Templates\WindowTable.sdf (+0x08), the sound databases
    // (\Sound\SFX.cbx with Music, MusicB, MusicC under it) and, with a sound
    // manager, the wave banks.
    bool loadGlobalLibraries();
    // MA 0x000c7870 World::PreloadShardMesh
    bool preloadShardMesh();
    // MA 0x000c6d10 (unnamed; OpenMA: InstallSceneRendererHelper)
    bool installSceneRendererHelper();
    // MA 0x000cb830 (named MPMissionTable::Load; ECX is the World): the
    // table emptied and refilled from Multiplay\MissionEntryTable.ini;
    // returns the number of entries.
    int loadMpMissionTable();
    // MA 0x000c7d80 (unnamed; OpenMA: HasMpMissionOfType)
    bool hasMpMissionOfType(std::int32_t gameType) const;
    const std::vector<MpMissionEntry>& mpMissions() const { return m_mpMissions; }

    // --- level load: templates, loadouts, reshaping -------------------------------
    // MA 0x000c7f60 World::LoadAllMTBs(library): post-order over the
    // library's tree, LoadMTBCB (the scene nodes of every corporal not
    // directly under a spawner).
    static void loadAllMTBs(engine::MoeEntityLibrary* library);
    // MA 0x000c7f80 World::LoadMTBsInTree(root)
    static void loadMTBsInTree(engine::MoeEntity& root);
    // MA 0x000c7890 World::LoadMTBCB
    static bool loadMTBCB(engine::MoeEntity& entity);
    // MA 0x000cb680 World::AttachWeaponLoadouts(library), MA 0x000cb6a0
    // World::AttachWeaponLoadoutsTree(root): post-order, AttachWeaponLoadoutCB.
    static void attachWeaponLoadouts(engine::MoeEntityLibrary* library);
    void attachWeaponLoadoutsTree(engine::MoeEntity& root);
    // MA 0x000cb070 World::AttachWeaponLoadoutCB(entity, library): a corporal
    // whose template names a loadout and that has no MAWeaponLoadout child
    // gets one instantiated with its weapon groups and barrels (appended),
    // their scene nodes made, and the loadout appended to it.
    static bool attachWeaponLoadoutCB(engine::MoeEntity& entity, engine::MoeEntityLibrary* library);
    // MA 0x000cb450 World::SpawnTemplate(library, templateUid, sceneNodes,
    // loadouts, activate): the general runtime spawner; the result is not
    // attached anywhere.
    engine::MoeEntity* spawnTemplate(engine::MoeEntityLibrary* library, std::uint32_t templateUid,
                                     bool sceneNodes, bool loadouts, bool activate);
    // MA 0x000c8090 World::BindSubObjects(library), MA 0x000c7fa0 (named
    // maybe_World::BindSubObjectCB): post-order, every MoeSubObject binds its
    // first child's scene node.
    static void bindSubObjects(engine::MoeEntityLibrary* library);
    static bool bindSubObjectCB(engine::MoeEntity& entity);
    // MA 0x000cbbc0 World::PostLoadLevel(game): the three reshaping passes on
    // the level library.
    void postLoadLevel(engine::MoeEntityLibrary* library);
    // MA 0x000c8030 World::RemoveRedundantEntities, MA 0x000c7b50
    // World::RemoveRedundantEntityCB
    static void removeRedundantEntities(engine::MoeEntityLibrary* library);
    static bool removeRedundantEntityCB(engine::MoeEntity& entity);
    // MA 0x000c8060 World::FlattenGroups, MA 0x000c7c80 World::FlattenGroupCB,
    // MA 0x000c7c20 World::FlattenGroup
    static void flattenGroups(engine::MoeEntityLibrary* library);
    static bool flattenGroupCB(engine::MoeEntity& entity);
    static bool flattenGroup(engine::MoeEntity* group);
    // MA 0x000c8350 World::BuildNoIterationList, MA 0x000c6fc0
    // World::NoIterationCB, MA 0x000c6f70 World::NoIterationFilter
    static void buildNoIterationList(engine::MoeEntityLibrary* library);
    static bool noIterationCB(engine::MoeEntity& entity, engine::MoeEntity* list);
    static bool noIterationFilter(engine::MoeEntity& entity);
    // MA 0x000c7cb0 World::AttachModifierTree(corporal, reference, activate):
    // the reference names the corporal and is appended to it; every
    // sub-modifier below it targets the corporal (MA 0x000c6ec0
    // World::BindModifierTargetCallback); with `activate` each entity below
    // it is activated (MA 0x000c7190 World::ResetModifierCallback) until one
    // fails. Answers whether all succeeded.
    static bool attachModifierTree(engine::MoeEntity* corporal, engine::MoeEntity* reference, bool activate);
    // MA 0x000c8010 (unnamed; OpenMA: RemoveModifiersUnderNode(tree, node)):
    // post-order over `tree`, MA 0x000c78d0: every sub-modifier bound to a
    // scene node at or below `node` is marked for deletion.
    static void removeModifiersUnderNode(engine::MoeEntity* tree, engine::SceneNode* node);

    // --- small services -------------------------------------------------------------
    // MA 0x000c71b0 World::ReportError(context, format, ...): formatted into
    // 2048 bytes and handed to the error callback, when there is one.
    void reportError(const void* context, const char* text) const;
    // MA 0x000cb1e0 World::GetText(id): the text manager's string.
    std::u16string getText(std::uint32_t id) const;
    // MA 0x000c7e30 (unnamed; OpenMA: PostAppMessage): the application's
    // HandleMessage(0, a, b) (MAActionBroadcast::Execute).
    static void postAppMessage(std::uintptr_t a, std::uintptr_t b);
    // MA 0x000c73c0 MPGame::PlayYouAreIt(player, refill): the "it" player
    // (+0x44); a local player hears "MPVO-youareit" unless the voice is still
    // playing; with `refill` its mech's armour is restored.
    void playYouAreIt(std::int32_t player, bool refill);
    // MA 0x000c73b0 (unnamed; OpenMA: ClearItPlayer): +0x44 = -1.
    void clearItPlayer() { m_itPlayer = -1; }
    std::int32_t itPlayer() const { return m_itPlayer; }
    // MA 0x000c8790 (unnamed; OpenMA: TrackItPlayerStats): with an "it"
    // player's vehicle in a network game, the mission statistics' "it" record
    // is reset and the vehicle's UID recorded (MissionObjectives::Update).
    bool trackItPlayerStats();
    // MA 0x000ddca0 (named World::ShowEntityInitErrors; ECX is the load log,
    // MA 0x000ddc10's object, which passes its records and file name here): a
    // modal screen listing the entities that failed to initialise, a page at
    // a time (Start: the next page, then into the game; A: the previous
    // page; Back: abort). Returns false when aborted (the original closes the
    // log and exit(2)s; OpenMA leaves the quitting to the caller). Without an
    // input layer it returns at once (OpenMA).
    static bool showEntityInitErrors(const std::vector<EntityInitError>& errors, std::string_view logFile);
    // MA 0x000c8440 (unnamed; OpenMA: FirstAllowedMech(profile)) and MA
    // 0x000c8560 (unnamed; OpenMA: AdjacentAllowedMech(current, forward,
    // profile)), with MA 0x000c7d30: the mission header's allowed mechs
    // (MARoot +0x98), without the two locked mechs 0x6e2e and 0x7b92 unless
    // the profile (0 or 1; negative: none) has them unlocked (+0x95).
    static std::uint32_t firstAllowedMech(int profile);
    static std::uint32_t adjacentAllowedMech(std::uint32_t current, bool forward, int profile);

    // MA 0x000c7db0 (named maybe_MAGame::PickRandomPlayer; ECX is the World):
    // in a network game on the host, a random player that can be "it" (CRT
    // rand() % player count, retried) is announced through the net hook.
    void pickRandomPlayer();

    // The net hook's wrappers (each false/0/nothing without a hook).
    bool netTrackEntity(engine::MoeEntity* entity, std::uint32_t arg);   // MA 0x000c7210
    void netUntrackEntity(engine::MoeEntity* entity, std::uint32_t arg); // MA 0x000c7240
    bool netIsHost();                                                    // MA 0x000c7260
    std::uint32_t netSendTriggerFired(engine::MoeEntity* trigger);       // MA 0x000c7270
    std::int32_t netTimeLimitSeconds();                                  // MA 0x000c7290
    std::int32_t netSlot15();                                            // MA 0x000c72a0
    std::uint32_t netSendKill(engine::MoeEntity* victim, std::uint16_t b, engine::MoeEntity* vehicle,
                              std::uint16_t d);                              // MA 0x000c72b0
    std::uint32_t netSendDefense(engine::MoeEntity* mover, std::uint8_t on); // MA 0x000c72d0
    // MA 0x000c72f0: MAMech::PostDamage passes the mech and the power-up it
    // picks up (the host of a network game).
    std::uint32_t netSlot9(engine::MoeEntity* mech, engine::MoeEntity* powerUp);
    std::uint32_t netSendSpawnEffect(std::int32_t count, std::int32_t index, const Vec3& position,
                                     std::uint32_t templateUid, std::uint32_t number); // MA 0x000c7310
    std::uint32_t netSendDestroyed(engine::MoeEntity* entity, std::int32_t a, std::int32_t b, std::int32_t c,
                                   std::int32_t d, std::int32_t e); // MA 0x000c7330
    std::uint32_t netSendDamage(engine::MoeEntity* source, engine::MoeEntity* target, std::int32_t hitPoints,
                                std::int32_t a, std::int32_t b); // MA 0x000c7350
    std::uint32_t netSendWeaponTrigger(engine::MoeEntity* shooter, const void* targets, std::int32_t group,
                                       std::uint32_t mode, float value); // MA 0x000c7370
    // MA 0x000c73a0: the network object's slot 18 with the two arguments
    // passed on (a tail jump; `ret 8` without one). The player controller's
    // Black handler calls it with the player and whether Black is down.
    void netSlot18(engine::MoeEntity* player, bool on);
    // MA 0x000c7390 (named Game::SetHUDVisible; ECX is the World): the +0x4c
    // hook's slot 1 (a tail jump, the argument passed on).
    void setHudVisible(bool visible);
    HudHook* hudHook() const { return m_hudHook; }

    // MA 0x00384975: the no-iteration callback's "moved" byte, which the filter
    // answers when the entity is none of the three holder classes.
    static bool noIterationDescend();

    // --- fields ---------------------------------------------------------------------
    bool loadOrderMode() const { return m_loadOrderMode; } // +0x00 (-loadorder)
    void setLoadOrderMode(bool on) { m_loadOrderMode = on; }
    engine::MoeEntityLibrary* globalLibrary() const { return m_globalLibrary.get(); } // +0x04
    engine::MoeEntityLibrary* windowTable() const { return m_windowTable.get(); }     // +0x08
    std::uint32_t ownership() const { return m_owned; }                               // +0x0c
    engine::SoundMgr* soundMgr() const { return m_sound; }                            // +0x10
    // MA 0x0002fba0 (folded "+0x14" getter, named SoundResource::GetSize)
    engine::SceneMgr* sceneMgr() const { return m_scene; } // +0x14
    // MA 0x00070b30 (folded "+0x18" getter, filed under E04)
    engine::SDS* sds() const { return m_sds.get(); } // +0x18
    // MA 0x0002fbd0 (folded "+0x1c" getter, named SoundResource::GetFormat)
    engine::mgfx::Manager* fxManager() const { return m_fx; }      // +0x1c
    vfs::FileCache* fileCache() const { return m_fileCache; }      // +0x20
    vfs::FileManager* fileManager() const { return m_files; }      // +0x24
    engine::mgD3DRenderer* renderer() const { return m_renderer; } // +0x28
    // MA 0x0006d530 (the folded "+0x2c" getter, as MABuilding::CutHole reads
    // it): the shard mesh PreloadShardMesh made.
    engine::mgMesh* shardMesh() const { return m_shardMesh; }  // +0x2c
    bool levelSceneBegun() const { return m_levelSceneBegun; } // +0x40
    void setFrameByte41(bool on) { m_frameByte41 = on; }       // +0x41 (GameSession::Frame clears it)
    bool frameByte41() const { return m_frameByte41; }
    void setNetGame(NetGameHook* net) { m_netGame = net; } // +0x48
    NetGameHook* netGame() const { return m_netGame; }
    void setHudHook(HudHook* hud) { m_hudHook = hud; }                        // +0x4c
    engine::FontManager* fontManager() const { return m_fontManager; }        // +0x30
    engine::TextManager* textManager() const { return m_textManager; }        // +0x50
    engine::TextWriter* textWriter() const { return m_textWriter; }           // +0x54
    ResourceCache* resourceCache() const { return m_resourceCache; }          // +0x58
    engine::mgfx::ParticleModule* particles() const { return m_particles; }   // +0x94
    engine::MoeEntityLibrary* levelLibrary() const { return m_levelLibrary; } // +0x98
    void setLevelLibrary(engine::MoeEntityLibrary* library) { m_levelLibrary = library; }
    void setErrorCallback(ErrorCallback callback) { m_errorCallback = callback; } // +0x9c

    // OpenMA: the file manager FileManager::Get would return (the original's
    // singleton); the app sets it before Game::Init.
    static void setFileManager(vfs::FileManager* files);
    static vfs::FileManager* defaultFileManager();
    // OpenMA: the input layer (the original's input globals), for the rumble
    // and the error screen; set by the app.
    static void setInputLayer(input::InputLayer* input);
    static input::InputLayer* inputLayer();
    // MA 0x00016876 GetTickCount (XAPI, the kernel's KeTickCount): the
    // milliseconds since boot, wrapping at 2^32; OpenMA: the steady clock's.
    // While an input recording plays back (the original's /Si) it reads the
    // recording's frame clock (FrameClock::Now, also seconds since boot) in
    // milliseconds instead, so that what the game draws from it (the game
    // RNG's seed, a damaged building's flicker) is the same at every run of
    // the recording. The original's playback replaced only FrameClock: a
    // deviation of that debug aid.
    static std::uint32_t tickCount();
    // OpenMA: the language GetGameLanguage answers ([Audio] Language; the
    // original's comes from the console), English by default.
    static void setGameLanguage(settings::Language language);
    // OpenMA: what InitSound gives the SoundMgr it makes before its Init (unit
    // E02's setMixer, setXboxAudioConfig; the file manager is the World's):
    // the app's mixer (without one Init fails, as DirectSoundCreate would)
    // and what XGetAudioFlags and XGetAVPack answer (by default a stereo
    // console).
    static void setSoundOutput(std::shared_ptr<audio::Mixer> mixer, std::uint32_t audioFlags = 0,
                               std::uint32_t avPack = 0);
    static settings::Language gameLanguage();
    // MA 0x00201190 GetGameLanguage: 1 English, 3 German, 4 French.
    static int gameLanguageCode();

private:
    bool m_loadOrderMode = false;                              // +0x00
    std::unique_ptr<engine::MoeEntityLibrary> m_globalLibrary; // +0x04
    std::unique_ptr<engine::MoeEntityLibrary> m_windowTable;   // +0x08
    std::uint32_t m_owned = 0;                                 // +0x0c
    engine::SoundMgr* m_sound = nullptr;                       // +0x10
    engine::SceneMgr* m_scene = nullptr;                       // +0x14
    std::unique_ptr<engine::SDS> m_sds;                        // +0x18
    engine::mgfx::Manager* m_fx = nullptr;                     // +0x1c
    vfs::FileCache* m_fileCache = nullptr;                     // +0x20
    vfs::FileManager* m_files = nullptr;                       // +0x24
    engine::mgD3DRenderer* m_renderer = nullptr;               // +0x28
    engine::mgMesh* m_shardMesh = nullptr;                     // +0x2c
    engine::FontManager* m_fontManager = nullptr;              // +0x30
    std::vector<MpMissionEntry> m_mpMissions;                  // +0x34
    bool m_levelSceneBegun = false;                            // +0x40
    bool m_frameByte41 = false;                                // +0x41
    std::int32_t m_itPlayer = -1;                              // +0x44
    NetGameHook* m_netGame = nullptr;                          // +0x48
    HudHook* m_hudHook = nullptr;                              // +0x4c
    engine::TextManager* m_textManager = nullptr;              // +0x50
    engine::TextWriter* m_textWriter = nullptr;                // +0x54
    ResourceCache* m_resourceCache = nullptr;                  // +0x58 (0x28 bytes embedded)
    engine::TextTable* m_stringTables[4] = {};                 // +0x80
    engine::mgfx::StdCtrlModule* m_stdCtrl = nullptr;          // +0x90
    engine::mgfx::ParticleModule* m_particles = nullptr;       // +0x94
    engine::MoeEntityLibrary* m_levelLibrary = nullptr;        // +0x98
    ErrorCallback m_errorCallback = nullptr;                   // +0x9c
    std::unique_ptr<vfs::FileCache> m_ownedFileCache;          // OpenMA: owns +0x20 when bit 6
};

// The process-wide state the World's functions keep in globals.
namespace world_globals {
// MA 0x003849b8: SpawnTemplate's nesting count.
int spawnDepth();
} // namespace world_globals

} // namespace ma::game
