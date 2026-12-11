// The World singleton: construction, the subsystems, the small services and
// the multiplayer mission table (local/re/maps/gameobj.md 2, boot.md 3.1).
// The level-load helpers are in WorldLoad.cpp.
#include "game/world/World.h"

#include "core/GameSettings.h"
#include "core/Log.h"
#include "core/Random.h"
#include "engine/ai/MoeAStar.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/Memory.h"
#include "engine/core/RuntimeObj.h"
#include "engine/fx/Manager.h"
#include "engine/fx/NodeParticleEmitter.h"
#include "engine/fx/ParticleModule.h"
#include "engine/fx/StdCtrlModule.h"
#include "engine/moe/AppBase.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgMesh.h"
#include "engine/scene/SceneMgr.h"
#include "engine/sound/SoundMgr.h"
#include "engine/spatial/LQTSDS.h"
#include "engine/text/TextManager.h"
#include "engine/text/TextTable.h"
#include "engine/text/TextWriter.h"
#include "engine/text/mgFont.h"
#include "fmt/MissionTables.h"
#include "game/audio/BlobShadowHandler.h"
#include "game/audio/ChatterBox.h"
#include "game/mech/MAMech.h"
#include "game/mech/MAMover.h"
#include "game/mech/MechArmor.h"
#include "game/mission/MissionState.h"
#include "game/mission/ResourceCache.h"
#include "game/mission/actions/MAAction.h"
#include "game/mission/triggers/MATrigger.h"
#include "game/player/GameOptions.h"
#include "game/player/MAPlayer.h"
#include "game/player/PlayerAccess.h"
#include "game/world/EntityAccess.h"
#include "game/world/G02Pending.h"
#include "game/world/GameClassIds.h"
#include "game/world/GameRandom.h"
#include "input/InputLayer.h"
#include "vfs/FileCache.h"
#include "vfs/FileManager.h"
#include "vfs/StreamIO.h"

#include <array>
#include <chrono>
#include <cstdio>

namespace ma::game {

namespace {
// TextManager::GetString as a string; OpenMA: empty without a text manager
// (the original has one from its start).
std::u16string textOf(const engine::TextManager* text, std::uint32_t id) {
    return text != nullptr ? std::u16string(text->getString(id)) : std::u16string();
}
} // namespace

using engine::MoeEntity;

namespace {

World* g_world = nullptr;                                    // 0x384978
settings::Language g_language = settings::Language::English; // OpenMA
vfs::FileManager* g_defaultFiles = nullptr;                  // OpenMA: FileManager::Get's singleton
bool g_noIterationDescend = false;                           // 0x384975 (WorldLoad.cpp writes it)
engine::mem::Heap* g_fxHeap = nullptr;                       // 0x3683f4, "mgFX"
std::uint32_t g_itVoiceHandle = 0;                           // 0x38497c

// The ownership bits of +0x0c.
constexpr std::uint32_t kOwnsFx = 0x01;
constexpr std::uint32_t kOwnsFiles = 0x02;
constexpr std::uint32_t kOwnsRenderer = 0x04;
constexpr std::uint32_t kOwnsScene = 0x08;
constexpr std::uint32_t kOwnsSound = 0x10;
constexpr std::uint32_t kOwnsFonts = 0x20;
constexpr std::uint32_t kOwnsFileCache = 0x40;

// The classes MA 0x000c8b90 World::World constructs and destroys, in its
// order: the Moe runtime's, the ChatterBox objects (RuntimeClass family, made
// in the "ChatterBox\ChatterObj" heap their operator new creates), then the
// game's entity classes.
constexpr std::array<std::string_view, 149> kInstantiatedClasses = {
    "MoeEntityReference",
    "MoeDamageRange",
    "MoeEntityModifier",
    "MoeSubObject",
    "MoeEntitySubModifier",
    "MoeGroupSet",
    "MoeEntitySet",
    "ChatterObj",
    "ChatterObjEvent",
    "ChatterObjectMusicEvent",
    "ChatterObject2DEvent",
    "ChatterObject3DEvent",
    "ChatterObject3DMixEvent",
    "ChatterObjWav",
    "MarkerInfo",
    "ArtTestEntity",
    "MAEntity",
    "MARoot",
    "MAMover",
    "MAGroup",
    "MADummyObj",
    "MACorporal",
    "MATemplate",
    "MALevelChange",
    "MACorporalDestroyed",
    "MALevelStart",
    "MACrateGenerator",
    "MAResourceUpdate",
    "MAObjectiveType",
    "MAWaypointGroup",
    "MAWaypoint",
    "MATrigger",
    "MATriggerPoint",
    "MATriggerRadius",
    "MATriggerTimer",
    "MATriggerDestroyed",
    "MATriggerHeight",
    "MATriggerGameTime",
    "MATriggerNationRadius",
    "MATriggerStatCompare",
    "MechAssaultSettings",
    "MAAction",
    "MAActionAttribute",
    "MAActionNewZone",
    "MAActionMovie",
    "MAActionSound",
    "MAActionLights",
    "MAActionGameCondition",
    "MAActionResponse",
    "MAActionAI",
    "MAActionCamera",
    "MAActionMoeEFX",
    "MAActionRemoveEntity",
    "MAActionMissionVariableSet",
    "MAActionPopupMenu",
    "MAActionNation",
    "MAActionDropShip",
    "MAActionNationWin",
    "MAActionStatInc",
    "MAActionBroadcast",
    "MAActionSwitchModel",
    "MAPowerUp",
    "MANoIteration",
    "MAModifierHolder",
    "MASeldomIterate",
    "MAModModelReplace",
    "MAModSubObjectSound",
    "MAModSubObject",
    "MAModSubObjectRotate",
    "MAModSubObjectOrient",
    "MAModSubObjectBlink",
    "MAModSubObjectEffect",
    "MAModSubObjectPhysics",
    "MAModSubObjectScale",
    "MAModSubObjectState",
    "MAModSubObjectBlend",
    "MAModSubObjectKillEntity",
    "MAModSubObjectPosition",
    "MAModSubObjectTerrainHit",
    "MAModSubObjectTreeRustle",
    "MAModSubObjectAlphaFalloff",
    "MAModMechHeatSink",
    "MAModSubObjPosSnap",
    "MAModSubObjRotRecoil",
    "MAModSubObjPosRecoil",
    "MAModSubObjectDiffuse",
    "MAModSubObjectElevator",
    "MAModSubObjectShow",
    "MAModSubObjectLensFilter",
    "MAModSubObjRotSnap",
    "MAModSubObjectMoeEFX",
    "MAModSubObjectSpawn",
    "MAModSubObjectCamShake",
    "MAModSubObjectMoveFX",
    "MAModSubObjectDecalStamp",
    "MAModSubObjectUVAnimate",
    "MAModSubObjectShield",
    "MASubObjRespondTranslate",
    "MASubObjRespondRotate",
    "MASubObjRespondSound",
    "MASubObjRespondEffect",
    "MAInput",
    "MACamera",
    "MACameraFirst",
    "MACameraThird",
    "MACameraSpiral",
    "MACameraFree",
    "MACameraPan",
    "MATerrain",
    "MATerrainInfo",
    "MAMech",
    "MAVehicle",
    "MATank",
    "MATurret",
    "MAPerson",
    "MAFlyer",
    "MAElemental",
    "MAEnvironment",
    "MAEnvState",
    "MADirectionalLight",
    "MARoad",
    "MARoadGroup",
    "MAPathDB",
    "MABuilding",
    "MASpotLight",
    "MAPointLight",
    "MAEffect",
    "MAEffectShield",
    "MAWindow",
    "MARubble",
    "MASky",
    "MASky2",
    "MAProjectile",
    "MABarrel",
    "MAWpnGrp",
    "MAWeaponLoadout",
    "MAWpnGrpRef",
    "MABuildingDestroyed",
    "MACloud",
    "MAPrecipitation",
    "MAAIGroup",
    "MABehavior",
    "MAEvent",
    "MAPatrol",
    "MAAttack",
    "MADefend",
    "MAFollow",
    "MASpawner",
    "MAEffectCluster",
};

// One object of the class, constructed and destroyed at once.
void instantiateOnce(std::string_view name) {
    engine::Registry& registry = engine::registry();
    const std::uint32_t id = engine::classId(name);
    if (const engine::MoeFactory create = registry.moeFactory(id)) {
        std::unique_ptr<MoeEntity> object = create();
        return;
    }
    if (const engine::RuntimeFactory create = registry.runtimeFactory(id)) {
        std::unique_ptr<engine::RuntimeObj> object = create();
    }
}

} // namespace

// MA 0x000cb000 World::Get
World& World::get() {
    if (g_world == nullptr)
        g_world = new World();
    return *g_world;
}

World* World::instance() {
    return g_world;
}

// MA 0x000cb420 World::Destroy
void World::destroy() {
    delete g_world;
    g_world = nullptr;
}

void World::setFileManager(vfs::FileManager* files) {
    g_defaultFiles = files;
}

vfs::FileManager* World::defaultFileManager() {
    return g_defaultFiles;
}

namespace {
input::InputLayer* g_input = nullptr;
} // namespace

void World::setInputLayer(input::InputLayer* input) {
    g_input = input;
}

input::InputLayer* World::inputLayer() {
    return g_input;
}

std::uint32_t World::tickCount() {
    if (const input::InputLayer* in = g_input; in != nullptr && in->recorder().isPlayback())
        return static_cast<std::uint32_t>(static_cast<std::uint64_t>(in->recorder().frameTime() * 1000.0));
    using namespace std::chrono;
    return static_cast<std::uint32_t>(
        duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}

namespace {
std::shared_ptr<audio::Mixer> g_soundMixer;
std::uint32_t g_audioFlags = 0;
std::uint32_t g_avPack = 0;
} // namespace

void World::setSoundOutput(std::shared_ptr<audio::Mixer> mixer, std::uint32_t audioFlags,
                           std::uint32_t avPack) {
    g_soundMixer = std::move(mixer);
    g_audioFlags = audioFlags;
    g_avPack = avPack;
}

void World::setGameLanguage(settings::Language language) {
    g_language = language;
}

settings::Language World::gameLanguage() {
    return g_language;
}

bool World::noIterationDescend() {
    return g_noIterationDescend;
}

namespace world_detail {
void setNoIterationDescend(bool on) {
    g_noIterationDescend = on;
}
} // namespace world_detail

// MA 0x000c8b90 World::World. The ResourceCache at +0x58 (MA 0x000fcef0, an
// embedded object in the original, owned here).
World::World() {
    m_resourceCache = new ResourceCache();
    for (std::string_view name : kInstantiatedClasses)
        instantiateOnce(name);
}

// MA 0x000cadc0 World::~World
World::~World() {
    // OpenMA: the ResourceCache's scene trees go first, while the scene they
    // were made in (an effect node's destruction hands its particles to a
    // holder node in it) and the renderer (whose shutdown deletes every mesh)
    // still exist. The original destroys its embedded ResourceCache (MA
    // 0x000fce50) after this body, which would touch both freed; retail never
    // gets here (App::Run relaunches the XBE), OpenMA does at every relaunch
    // and at exit.
    if (m_resourceCache != nullptr)
        m_resourceCache->clear(); // MA 0x000fcb10
    m_globalLibrary.reset();
    m_windowTable.reset();
    if (m_shardMesh != nullptr) {
        m_shardMesh->release(); // slot 29
        m_shardMesh = nullptr;
    }
    for (engine::TextTable*& table : m_stringTables) {
        if (table != nullptr) {
            table->release(); // slot 3 (+0x0c)
            table = nullptr;
        }
    }
    if (m_textManager != nullptr) {
        delete m_textManager; // MA 0x0021c8e0
        m_textManager = nullptr;
    }
    if (m_textWriter != nullptr) {
        delete m_textWriter; // MA 0x0007b380
        m_textWriter = nullptr;
    }
    // OpenMA: the level's scene may still be up (the application quits, or
    // relaunches, during a session; Game::UnloadLevel never ran). Its end then
    // deletes the node-per-particle emitters' nodes itself, and an effect node
    // it deletes after them takes its sequencer and emitters along: as
    // Game::UnloadLevel (MA 0x000ccec0) does around EndLevelScene, the particle
    // module's teardown byte (0x5253e0) is set while the World has particles,
    // and kept until the particle module is gone, so that no emitter destroys
    // a node again.
    const bool particleTeardown = m_particles != nullptr && !engine::mgfx::NodeParticleEmitter::teardown();
    if (particleTeardown)
        engine::mgfx::NodeParticleEmitter::setTeardown(true);
    if ((m_owned & kOwnsScene) != 0 && m_scene != nullptr) {
        m_scene->shutdown();
        delete m_scene;
        m_owned &= ~kOwnsScene;
        m_scene = nullptr;
        m_sds.reset();
    }
    if ((m_owned & kOwnsFonts) != 0 && m_fontManager != nullptr) {
        delete m_fontManager; // MA 0x0021cb70
        m_owned &= ~kOwnsFonts;
        m_fontManager = nullptr;
    }
    // The original clears bit 1 here instead of bit 6 (a slip with no effect:
    // the file manager's step below tests bit 1 and the word is not used
    // after the destructor).
    if ((m_owned & kOwnsFileCache) != 0 && m_fileCache != nullptr) {
        m_ownedFileCache.reset();
        m_owned &= ~kOwnsFiles;
        m_fileCache = nullptr;
    }
    if ((m_owned & kOwnsFiles) != 0 && m_files != nullptr) {
        // MA 0x00026840 FileManager::Destroy: OpenMA's file manager belongs to
        // the app (vfs keeps no singleton); the World only lets go of it.
        m_owned &= ~kOwnsFiles;
        m_files = nullptr;
    }
    if ((m_owned & kOwnsFx) != 0 && m_fx != nullptr) {
        if (m_stdCtrl != nullptr) {
            delete m_stdCtrl; // slot 11 (+0x2c), MA 0x0020e190
            m_stdCtrl = nullptr;
        }
        if (m_particles != nullptr) {
            delete m_particles; // slot 11 (+0x2c), MA 0x0020deb0
            m_particles = nullptr;
        }
        delete m_fx; // slot 0 (deleting), MA 0x0005cbc0
        m_owned &= ~kOwnsFx;
        m_fx = nullptr;
    }
    if (particleTeardown)
        engine::mgfx::NodeParticleEmitter::setTeardown(false);
    if ((m_owned & kOwnsRenderer) != 0 && m_renderer != nullptr) {
        m_renderer->shutdown();           // slot 1
        engine::mgD3DRenderer::destroy(); // MA 0x00033640
        m_renderer = nullptr;
        m_owned &= ~kOwnsRenderer;
    }
    if ((m_owned & kOwnsSound) != 0 && m_sound != nullptr) {
        delete m_sound; // MA 0x0002f430 SoundMgr::~SoundMgr
        m_sound = nullptr;
        m_owned &= ~kOwnsSound;
    }
    // The path solver 0x384984 (MA 0x00215f40 MoeAStar::~MoeAStar, E17's),
    // made by the path code on first use.
    engine::MoeAStar::destroyInstance();
    // The game RNG 0x384980 (MA 0x001206c0 GameRandom::~GameRandom).
    GameRandom::destroy();
    // The ResourceCache (MA 0x000fce50) and the mission table (MA 0x000c8a10,
    // STLport's vector destructor).
    delete m_resourceCache; // MA 0x000fce50
    m_resourceCache = nullptr;
}

// MA 0x000c6d90 World::InitFileCache
bool World::initFileCache(vfs::FileCache* cache) {
    if (cache != nullptr) {
        m_fileCache = cache;
        m_owned &= ~kOwnsFileCache;
        return true;
    }
    if (m_fileCache == nullptr) {
        // MA 0x00021b10 FileCache::Init: OpenMA's cache is the original's
        // cache-disabled case (vfs/FileCache.h).
        m_ownedFileCache = std::make_unique<vfs::FileCache>();
        m_fileCache = m_ownedFileCache.get();
    }
    m_owned |= kOwnsFileCache;
    return true;
}

// MA 0x000c7710 World::MountCoreArchives
bool World::mountCoreArchives(vfs::FileManager* files) {
    if (files != nullptr) {
        m_files = files;
        m_owned &= ~kOwnsFiles;
        return true;
    }
    // MA 0x00026790 FileManager::Get, 0x000267a0 FileManager::Create: the
    // app's file manager (vfs keeps no singleton). Its constructor did
    // InitPools(false, "\"); SetFlag4(0) is the packages' default.
    m_files = g_defaultFiles;
    if (m_files == nullptr)
        return false;
    std::string error;
    if (!m_files->addPackage("D:\\Movies.mgf", &error))
        log::warn("world: D:\\Movies.mgf: {}", error);
    if (!m_files->addPackage("D:\\Text.mgf", &error))
        log::warn("world: D:\\Text.mgf: {}", error);
    m_owned |= kOwnsFiles;
    return true;
}

namespace {} // namespace

// MA 0x00201190 GetGameLanguage: OpenMA's [Audio] language, as the code
// the original's language names map to (1 English, 3 German, 4 French).
int World::gameLanguageCode() {
    switch (g_language) {
    case settings::Language::French:
        return 4;
    case settings::Language::German:
        return 3;
    case settings::Language::English:
        break;
    }
    return 1;
}

// MA 0x000c6ef0 (named maybe_World::InitStep3)
bool World::initTextManager(int language) {
    if (language == 0)
        language = gameLanguageCode();
    if (m_textManager == nullptr) {
        m_textManager = new engine::TextManager(); // MA 0x0021c7d0
        m_textManager->setFileManager(m_files);    // OpenMA: the original's singleton
    }
    return m_textManager->setLanguage(language); // MA 0x0021ca10
}

// MA 0x000c6cb0 (named maybe_World::InitRenderLink)
bool World::initRenderLink(engine::mgD3DRenderer* renderer) {
    if (renderer == nullptr) {
        engine::mgD3DRenderer::getChecked(&m_renderer); // MA 0x00033670
        m_owned |= kOwnsRenderer;
    } else {
        m_renderer = renderer;
        m_owned &= ~kOwnsRenderer;
    }
    // OpenMA: the renderer's managers (textures, materials, meshes) and
    // shaders read through the World's file manager (the original's file
    // layer is a singleton).
    if (m_renderer != nullptr && m_files != nullptr)
        m_renderer->setFileManager(m_files);
    return true;
}

// MA 0x000c7e50 (named maybe_World::InitScene)
bool World::initScene(engine::SceneMgr* scene) {
    if (scene != nullptr) {
        m_scene = scene;
        m_owned &= ~kOwnsScene;
        return true;
    }
    // MA 0x00203820 LQTSDS::LQTSDS(origin, 4096.0f, 8)
    m_sds = std::make_unique<engine::LQTSDS>(Vec3{0.0f, 0.0f, 0.0f}, 4096.0f, 8);
    m_scene = new engine::SceneMgr(m_renderer);
    m_scene->setFileManager(m_files);
    m_owned |= kOwnsScene;
    m_scene->shutdown();
    m_levelSceneBegun = false;
    return beginLevelScene();
}

// MA 0x000c7510 World::InitFX
bool World::initFX(engine::mgfx::Manager* fx) {
    if (fx != nullptr) {
        m_owned &= ~kOwnsFx;
        m_fx = fx;
        return true;
    }
    // The "mgFX" heap (MA 0x003683f4), then the manager (0x410 bytes).
    engine::mem::createHeapOnce(g_fxHeap, 0x7fffffff, "mgFX");
    m_fx = new engine::mgfx::Manager(); // MA 0x0005cab0
    m_fx->setFileManager(m_files);      // OpenMA: the effect files' file manager
    m_particles = new engine::mgfx::ParticleModule(m_renderer, m_scene); // MA 0x0020de40 (0xea620 bytes)
    m_stdCtrl = new engine::mgfx::StdCtrlModule();                       // MA 0x0020e1c0 (8 bytes)
    m_fx->registerModule(m_particles, 1);                                // MA 0x0005ca30
    m_fx->registerModule(m_stdCtrl, 0);
    m_owned |= kOwnsFx;
    return true;
}

// MA 0x000c7790 (named Game::InitSound)
bool World::initSound(engine::SoundMgr* sound) {
    if (sound != nullptr) {
        m_sound = sound;
        m_owned &= ~kOwnsSound;
        return true;
    }
    m_sound = new engine::SoundMgr(); // MA 0x0002f9d0 (0xb8 bytes)
    // OpenMA: what the original's Init asked the system for.
    m_sound->setMixer(g_soundMixer);
    m_sound->setFileManager(m_files);
    m_sound->setXboxAudioConfig(g_audioFlags, g_avPack);
    if (m_sound->init()) {                // MA 0x0002f4f0
        m_sound->setDopplerFactor(0.33f); // MA 0x0002e030; 0x3ea8f5c3
        m_owned |= kOwnsSound;
        return true;
    }
    delete m_sound; // MA 0x0002f430
    m_sound = nullptr;
    return false;
}

// MA 0x000c6e20 (named maybe_World::InitStep8)
bool World::initFontManager(int language, engine::FontManager* fonts) {
    if (fonts == nullptr) {
        m_fontManager = new engine::FontManager(); // MA 0x0021ca60
        m_fontManager->setFileManager(m_files);    // OpenMA
        m_owned |= kOwnsFonts;
    } else {
        m_fontManager = fonts;
        m_owned &= ~kOwnsFonts;
    }
    if (language == 0)
        language = gameLanguageCode();
    return m_fontManager->setLanguage(language); // MA 0x0021ca10
}

// MA 0x000c7930 World::InitFonts. The writer's colour is the table at
// 0x0034fff0 (four floats) and its scale {1, 0, 0, 0.01}.
bool World::initFonts() {
    if (m_textWriter != nullptr)
        return true;
    if (m_fontManager == nullptr)
        return false;
    engine::mgFont* font = nullptr;
    // MA 0x0021cb90 FontManager::LoadFont
    if (!m_fontManager->loadFont("\\fonts\\ArialReg20.mgfont", &font, false) || font == nullptr)
        return false;
    m_textWriter = new engine::TextWriter(); // MA 0x0007b4d0
    // The shadow colour {1, 0, 0, 0.01} (0x3f800000, 0, 0, 0x3c23d70a).
    const std::array<float, 4> shadow = {1.0f, 0.0f, 0.0f, 0.01f};
    m_textWriter->setFont(font);                               // MA 0x0007b540
    m_textWriter->setColor(engine::TextWriter::kDefaultColor); // MA 0x0007b3f0, the table 0x34fff0
    m_textWriter->setShadow(true);                             // MA 0x0007b490
    m_textWriter->setShadowColor(shadow);                      // MA 0x0007b420
    m_textWriter->setShadowOffset(1, 2);                       // MA 0x0007b450
    font->release();                                           // slot 3 (+0x0c)
    return true;
}

// MA 0x000c7a70 World::LoadStringTables
bool World::loadStringTables(int which, int level, bool load) {
    if (which == 4 || m_textManager == nullptr)
        return false;
    if (!load) {
        if (m_stringTables[which] != nullptr) {
            m_stringTables[which]->release(); // slot 3 (+0x0c)
            m_stringTables[which] = nullptr;
        }
        return true;
    }
    if (m_stringTables[which] != nullptr)
        return true;
    static constexpr const char* kTables[4] = {"frontend.mgtext", "persistent.mgtext", "level%02d.mgtext",
                                               "mplevel%02d.mgtext"};
    char path[260];
    std::snprintf(path, sizeof path, kTables[which], level);
    return m_textManager->loadTable(path, &m_stringTables[which]); // MA 0x0021c900
}

// MA 0x000c76a0 (named maybe_World::BeginLevelScene)
bool World::beginLevelScene() {
    if (m_scene == nullptr)
        return false;
    m_scene->init(m_sds.get());
    m_levelSceneBegun = true;
    const std::uint32_t fogColour = 0xff3c3c50u;
    m_scene->setFog(&fogColour, 30.0f, 200.0f); // 0x41f00000, 0x43480000
    m_scene->setFogEnable(true);
    m_scene->setShadowsEnabled(true);
    return true;
}

// MA 0x000c6cf0
bool World::endLevelScene() {
    if (m_scene == nullptr)
        return false;
    m_scene->shutdown();
    m_levelSceneBegun = false;
    return true;
}

// MA 0x000c7870 World::PreloadShardMesh: the mesh loader's LoadMesh (slot +0x24).
bool World::preloadShardMesh() {
    if (m_renderer == nullptr) // OpenMA: a World without a renderer loads no mesh
        return false;
    // The renderer's slot 9 FindMesh (MA 0x00033970), which finds or loads
    // the mesh (MA 0x00039ce0, unit E04).
    return m_renderer->findMesh("\\Models\\Buildings\\Shards\\Shard01\\Meshes\\Shard01.mesh", &m_shardMesh);
}

// MA 0x000c6d10
bool World::installSceneRendererHelper() {
    if (m_scene == nullptr)
        return false;
    // MA 0x00116990 (unit G30). SceneMgr takes the helper as a void* and reads
    // it back as the scene renderer's shadow handler: pass the base pointer.
    engine::SceneShadowHandler* handler = new BlobShadowHandler();
    m_scene->setSceneRendererHelper(handler);
    return true;
}

// MA 0x000cb830 (named MPMissionTable::Load), with MA 0x000cb6c0 (named
// maybe_MAMultiplayMissionTable::MakeEntry) for each row. The rows are read
// by fmt::readMissionEntryTable (the same sscanf "%s %d %d %d" rule); the
// STLport vector helpers MA 0x000c80b0, 0x000c8720, 0x000c88e0, 0x000c8910,
// 0x000c8990, 0x000cb200, 0x000cb338, 0x000cb370 and 0x000cb7e0 are
// std::vector's.
int World::loadMpMissionTable() {
    m_mpMissions.clear();
    vfs::StreamIO stream;
    if (!stream.open(m_files, "Multiplay\\MissionEntryTable.ini", 0x09))
        return 0;
    std::vector<std::byte> data(stream.size());
    if (stream.read(data) != data.size())
        data.clear();
    stream.close();
    const auto rows = fmt::readMissionEntryTable(data);
    if (!rows)
        return 0;
    for (const fmt::MissionEntry& row : *rows) {
        MpMissionEntry entry;
        entry.gameType = row.gameType;
        entry.path = "\\Multiplay\\" + row.file;
        // MA 0x0021c700 TextManager::GetString (OpenMA: nothing without a manager).
        entry.title = textOf(m_textManager, static_cast<std::uint32_t>(row.titleId));
        entry.description = row.descriptionId == 0
                                ? std::u16string(u" ")
                                : textOf(m_textManager, static_cast<std::uint32_t>(row.descriptionId));
        m_mpMissions.push_back(std::move(entry));
    }
    return static_cast<int>(m_mpMissions.size());
}

// MA 0x000c7d80
bool World::hasMpMissionOfType(std::int32_t gameType) const {
    for (const MpMissionEntry& entry : m_mpMissions) {
        if (entry.gameType == gameType)
            return true;
    }
    return false;
}

// MA 0x000c71b0 World::ReportError (the formatting is the caller's here).
void World::reportError(const void* context, const char* text) const {
    if (m_errorCallback != nullptr)
        m_errorCallback(context, text);
}

// MA 0x000cb1e0 World::GetText
std::u16string World::getText(std::uint32_t id) const {
    return textOf(get().m_textManager, id); // MA 0x0021c700 TextManager::GetString
}

// MA 0x000c7e30
void World::postAppMessage(std::uintptr_t a, std::uintptr_t b) {
    if (engine::AppBase* app = engine::AppBase::instance())
        app->handleMessage(0, a, b);
}

// MA 0x000c73c0 MPGame::PlayYouAreIt
void World::playYouAreIt(std::int32_t player, bool refill) {
    m_itPlayer = player;
    MoeEntity* entity = PlayerList::getPlayer(player, nullptr);
    if (entity == nullptr)
        return;
    if (player_access::isLocal(entity)) {
        // MA 0x000d2220 ChatterBox::Get, 0x000d12f0 IsEventPlaying, 0x000d2060 PlayEvent
        ChatterBox* chatter = ChatterBox::get();
        if (!chatter->isEventPlaying(g_itVoiceHandle))
            g_itVoiceHandle = ChatterBox::get()->playEvent("MPVO-youareit", nullptr, false);
    }
    if (!refill)
        return;
    MoeEntity* vehicle = player_access::vehicle(entity);
    if (vehicle == nullptr)
        return;
    entity_access::refillWeaponGroups(vehicle, 3);
    if (!vehicle->isKindOf(class_ids::MAMech()))
        return;
    // The armour (+0x1e4) when it has its mech (+0x1e4's first word): every
    // location's hit points back to its maximum (MA 0x00104e30
    // MechArmor::SetCurHP of 0x00104e70 GetMaxHP, locations 0-5); with
    // locations 3 and 2 alive (0x00104eb0 GetCurHP not 0) the destroyed-arm
    // bytes +0x8a5 and +0x8a4 (the legs' gimp flags, unit G05) are cleared.
    MAMech* mech = asMech(vehicle);
    MechArmor* armor = mech != nullptr ? mech->armor() : nullptr;
    if (armor == nullptr || armor->owner() == nullptr)
        return;
    for (std::int32_t location = 0; location < MechArmor::LocationCount; ++location)
        armor->setHitPoints(location, armor->maxHitPoints(location));
    if (armor->hitPoints(3) != 0 && armor->hitPoints(2) != 0)
        mech->clearLegGimps();
}

// MA 0x000c8790. The "it" player's vehicle becomes objective 0 of the
// mission state (its variables 30, its texts and strings cleared, the
// vehicle's UID its one object), which the HUD's carat points at.
bool World::trackItPlayerStats() {
    if (m_itPlayer < 0 || !GameOptions::get().isMultiplayer())
        return false;
    MoeEntity* player = PlayerList::getPlayer(m_itPlayer, nullptr);
    MoeEntity* vehicle = player != nullptr ? player_access::vehicle(player) : nullptr;
    if (vehicle == nullptr)
        return false;
    MissionState::get().trackItVehicle(vehicle->uid());
    return true;
}

// MA 0x000c7db0 (named maybe_MAGame::PickRandomPlayer)
void World::pickRandomPlayer() {
    if (!GameOptions::get().isMultiplayer() || m_netGame == nullptr || !m_netGame->isHost())
        return;
    MoeEntity* player = nullptr;
    do {
        do {
            const int count = static_cast<int>(PlayerList::players().size());
            if (count == 0)
                return; // OpenMA: the original divides by zero (no players never reaches here)
            player = PlayerList::getPlayer(crtRand().next() % count, nullptr);
        } while (player == nullptr);
    } while (!player_access::canBeIt(player));
    if (m_netGame != nullptr)
        m_netGame->announceIt(player, 0);
}

// The net hook's wrappers.
bool World::netTrackEntity(MoeEntity* entity, std::uint32_t arg) { // MA 0x000c7210
    if (m_netGame == nullptr || entity == nullptr)
        return false;
    return m_netGame->trackEntity(entity, arg);
}
void World::netUntrackEntity(MoeEntity* entity, std::uint32_t arg) { // MA 0x000c7240
    if (m_netGame != nullptr && entity != nullptr)
        m_netGame->untrackEntity(entity, arg);
}
bool World::netIsHost() { // MA 0x000c7260
    return m_netGame != nullptr && m_netGame->isHost();
}
std::uint32_t World::netSendTriggerFired(MoeEntity* trigger) { // MA 0x000c7270
    return m_netGame != nullptr ? m_netGame->sendTriggerFired(trigger) : 0;
}
std::int32_t World::netTimeLimitSeconds() { // MA 0x000c7290
    return m_netGame != nullptr ? m_netGame->timeLimitSeconds() : 0;
}
std::int32_t World::netSlot15() { // MA 0x000c72a0
    return m_netGame != nullptr ? m_netGame->slot15() : 0;
}
std::uint32_t World::netSendKill(MoeEntity* victim, std::uint16_t b, MoeEntity* vehicle,
                                 std::uint16_t d) { // MA 0x000c72b0
    return m_netGame != nullptr ? m_netGame->sendKill(victim, b, vehicle, d) : 0;
}
std::uint32_t World::netSendDefense(MoeEntity* mover, std::uint8_t on) { // MA 0x000c72d0
    return m_netGame != nullptr ? m_netGame->sendDefense(mover, on) : 0;
}
std::uint32_t World::netSlot9(MoeEntity* mech, MoeEntity* powerUp) { // MA 0x000c72f0
    return m_netGame != nullptr ? m_netGame->slot9(mech, powerUp) : 0;
}
std::uint32_t World::netSendSpawnEffect(std::int32_t count, std::int32_t index, const Vec3& position,
                                        std::uint32_t templateUid, std::uint32_t number) { // MA 0x000c7310
    return m_netGame != nullptr ? m_netGame->sendSpawnEffect(count, index, position, templateUid, number) : 0;
}
std::uint32_t World::netSendDestroyed(MoeEntity* entity, std::int32_t a, std::int32_t b, std::int32_t c,
                                      std::int32_t d, std::int32_t e) { // MA 0x000c7330
    return m_netGame != nullptr ? m_netGame->sendDestroyed(entity, a, b, c, d, e) : 0;
}
std::uint32_t World::netSendDamage(MoeEntity* source, MoeEntity* target, std::int32_t hitPoints,
                                   std::int32_t a,
                                   std::int32_t b) { // MA 0x000c7350
    return m_netGame != nullptr ? m_netGame->sendDamage(source, target, hitPoints, a, b) : 0;
}
std::uint32_t World::netSendWeaponTrigger(MoeEntity* shooter, const void* targets, std::int32_t group,
                                          std::uint32_t mode, float value) { // MA 0x000c7370
    return m_netGame != nullptr ? m_netGame->sendWeaponTrigger(shooter, targets, group, mode, value) : 0;
}
void World::netSlot18(engine::MoeEntity* player, bool on) { // MA 0x000c73a0
    if (m_netGame != nullptr)
        m_netGame->slot18(player, on);
}
void World::setHudVisible(bool visible) { // MA 0x000c7390
    if (m_hudHook != nullptr)
        m_hudHook->setVisible(visible);
}

} // namespace ma::game
