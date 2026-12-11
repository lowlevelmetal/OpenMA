// The Game: construction, Init, the frame's two halves and their passes, the
// unload and the activation-pass hooks (local/re/maps/gameobj.md 1, 3, 5, 6,
// boot.md 6.5). Level loading, restarts and respawns are in GameLevel.cpp.
#include "game/world/Game.h"

#include "core/Log.h"
#include "engine/core/FrameHashTable.h"
#include "engine/core/Memory.h"
#include "engine/fx/Manager.h"
#include "engine/fx/NodeParticleEmitter.h"
#include "engine/moe/MoeEntityReference.h"
#include "engine/moe/MoeMsg.h"
#include "engine/movie/MovieManager.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgTexture.h"
#include "engine/scene/RootNode.h"
#include "engine/scene/SceneMgr.h"
#include "engine/sound/SoundMgr.h"
#include "engine/sprite/Sprite2DMgr.h"
#include "game/app/LoadingScreen.h"
#include "game/camera/CameraManager.h"
#include "game/camera/MACamera.h"
#include "game/camera/MACameraNode.h"
#include "game/fx/DecalMgr.h"
#include "game/fx/MACorporalDestroyed.h"
#include "game/hud/MAPlayerHUD.h"
#include "game/mission/ResourceCache.h"
#include "game/mission/triggers/MATrigger.h"
#include "game/pickups/MAPowerUp.h"
#include "game/player/GameOptions.h"
#include "game/player/MAPlayer.h"
#include "game/player/PlayerAccess.h"
#include "game/world/BlobShadow.h"
#include "game/world/EntityAccess.h"
#include "game/world/G02Pending.h"
#include "game/world/GameClassIds.h"
#include "game/world/GlobalSettings.h"
#include "game/world/MAEntityLibrary.h"
#include "game/world/MAGameState.h"
#include "game/world/World.h"

#include <array>
#include <vector>

namespace ma::game {

namespace pending = g02_pending;
using engine::MoeEntity;

namespace {

Game* g_game = nullptr;                       // 0x387ad4
std::uint32_t g_passMask = 0;                 // 0x387ae4
std::uint32_t g_divisorA = 0;                 // 0x387adc
std::uint32_t g_divisorB = 0;                 // 0x387ae0
std::uint32_t g_frameCounter = 0;             // 0x3849e0
bool g_staggerA = false;                      // 0x3849dd
bool g_staggerB = false;                      // 0x3849de
bool g_cameraValid = false;                   // 0x3849d4
Vec3 g_cameraPosition;                        // 0x387bf0
bool g_unloading = false;                     // 0x387ad8
bool g_activating = false;                    // 0x387aed
void* g_pathDb = nullptr;                     // 0x387ae8
std::uint32_t g_allocSerial = 0;              // 0x3849d8
engine::mgTexture* g_shadowTexture = nullptr; // 0x387acc
bool g_blobShadows = false;                   // 0x387ad0
bool g_unloadContinue = true;                 // 0x3849dc
bool g_trackedEnabled = false;                // 0x387e08
std::vector<std::uint32_t> g_trackedNodes;    // 0x387e0c

} // namespace

// Shared with GameLevel.cpp.
namespace game_detail {
bool g_levelChange = false;                               // 0x3849e8
MoeEntity* g_carry = nullptr;                             // 0x3849ec
std::string g_pendingMission;                             // 0x387af0
std::uint32_t g_respawnMask = 0;                          // 0x3849e4
std::array<RespawnRecord, Game::kMaxPlayers> g_respawn{}; // 0x387b00
void setActivating(bool on) {
    g_activating = on;
}
void setUnloading(bool on) {
    g_unloading = on;
}
void setUnloadContinue(bool on) {
    g_unloadContinue = on;
}
void setAllocationSerial(std::uint32_t serial) {
    g_allocSerial = serial;
}
} // namespace game_detail

using namespace game_detail;

// --- process state ------------------------------------------------------------------

std::uint32_t game_state::passMask() {
    return g_passMask;
}
void game_state::setPassMask(std::uint32_t mask) {
    g_passMask = mask;
}
std::uint32_t game_state::frameCounter() {
    return g_frameCounter;
}
bool game_state::staggerFlagA() {
    return g_staggerA;
}
bool game_state::staggerFlagB() {
    return g_staggerB;
}
void game_state::setStaggerDivisors(std::uint32_t a, std::uint32_t b) {
    g_divisorA = a;
    g_divisorB = b;
}
bool game_state::activeCameraValid() {
    return g_cameraValid;
}
Vec3 game_state::activeCameraPosition() {
    return g_cameraPosition;
}
bool game_state::unloading() {
    return g_unloading;
}
bool game_state::activating() {
    return g_activating;
}
void* game_state::currentPathDb() {
    return g_pathDb;
}
void game_state::setCurrentPathDb(void* db) {
    g_pathDb = db;
}
std::uint32_t game_state::allocationSerial() {
    return g_allocSerial;
}
bool game_state::levelChangeRequested() {
    return g_levelChange;
}
MoeEntity* game_state::carryEntity() {
    return g_carry;
}
const std::string& game_state::pendingMission() {
    return g_pendingMission;
}
std::uint32_t game_state::respawnMask() {
    return g_respawnMask;
}
const RespawnRecord& game_state::respawnRecord(int player) {
    return g_respawn[static_cast<std::size_t>(player)];
}
engine::mgTexture* game_state::shadowTexture() {
    return g_shadowTexture;
}
bool game_state::blobShadowsOn() {
    return g_blobShadows;
}
void game_state::setBlobShadows(engine::mgTexture* texture, bool on) {
    g_shadowTexture = texture;
    g_blobShadows = on;
}
void game_state::trackNode(std::uint32_t uid) {
    g_trackedNodes.push_back(uid);
}
void game_state::setTrackedNodesEnabled(bool on) {
    g_trackedEnabled = on;
}
const std::vector<std::uint32_t>& game_state::trackedNodes() {
    return g_trackedNodes;
}
void game_state::reset() {
    g_game = nullptr;
    g_passMask = 0;
    g_divisorA = g_divisorB = 0;
    g_frameCounter = 0;
    g_staggerA = g_staggerB = false;
    g_cameraValid = false;
    g_cameraPosition = {};
    g_unloading = false;
    g_activating = false;
    g_pathDb = nullptr;
    g_allocSerial = 0;
    g_shadowTexture = nullptr;
    g_blobShadows = false;
    g_unloadContinue = true;
    g_trackedEnabled = false;
    g_trackedNodes.clear();
    g_levelChange = false;
    g_carry = nullptr;
    g_pendingMission.clear();
    g_respawnMask = 0;
    g_respawn = {};
}

Game* Game::instance() {
    return g_game;
}

// --- construction ------------------------------------------------------------------------

// MA 0x000cc0d0 Game::Game
Game::Game() {
    // The music controller (+0x88) is constructed with the members (MA 0x00181480).
    Game::createLibrary();
    g_passMask |= 0x3f;
    g_divisorB = 0;
    m_headerRoot = nullptr;
    g_pathDb = nullptr;
    g_allocSerial = 0;
    g_blobShadows = false;
    g_shadowTexture = nullptr;
    g_game = this;
}

// MA 0x000cba90 Game::~Game: the shadow texture released (its slot 10).
Game::~Game() {
    if (g_shadowTexture != nullptr)
        g_shadowTexture->release(); // slot 10 (MA 0x0003c500, E04's mgD3DTexture)
    g_shadowTexture = nullptr;
    g_blobShadows = false;
    if (g_game == this)
        g_game = nullptr; // OpenMA: the original leaves 0x387ad4 dangling
}

// MA 0x000cbb20 Game::CreateLevelLibrary
bool Game::createLibrary() {
    m_library.reset();
    m_library = std::make_unique<MAEntityLibrary>();
    World::get().setLevelLibrary(m_library.get());
    return true;
}

// MA 0x000cc190 Game::Init
bool Game::init() {
    if (!MoeSystem::init())
        return false;
    World& world = World::get();
    if (!world.initFileCache(nullptr) || !world.mountCoreArchives(nullptr) || !world.initTextManager(0) ||
        !world.initRenderLink(nullptr) || !world.initScene(nullptr) || !world.initFX(nullptr) ||
        !world.initSound(nullptr))
        return false;
    GlobalVolumes volumes;
    if (!GlobalSettings::getVolumes(volumes)) {
        volumes = GlobalSettings::kDefaults;
        GlobalSettings::setVolumes(volumes);
    }
    engine::SoundMgr* sound = world.soundMgr();
    sound->setMasterVolume(0, static_cast<std::int32_t>(volumes.sfx)); // MA 0x0002f730
    sound->setMasterVolume(2, static_cast<std::int32_t>(volumes.music));
    sound->setMasterVolume(1, static_cast<std::int32_t>(volumes.speech));
    if (!world.initFontManager(0, nullptr) || !world.initFonts())
        return false;
    // MA 0x00206640 MovieManager::Get (OpenMA: the file manager it reads through).
    engine::MovieManager::get(world.soundMgr())->setFileManager(world.fileManager());
    world.loadStringTables(1, 0, true);
    world.loadStringTables(0, 0, true);
    return true;
}

// MA 0x000cbba0 Game::Shutdown
bool Game::shutdown() {
    if (!MoeSystem::shutdown())
        return false;
    World::destroy();
    return true;
}

// MA 0x000cc2d0 Game::LoadCommonData
bool Game::loadCommonData() {
    World& world = World::get();
    if (!world.loadGlobalLibraries())
        return false;
    if (!world.preloadShardMesh())
        return false;
    return world.installSceneRendererHelper();
}

// --- the frame ------------------------------------------------------------------------------

// MA 0x000cc380 Game::UpdateEntityTree. The three PREFETCH hints on the next
// sibling (the "simd" of the x87 review) have no effect.
void Game::updateEntityTree(MoeEntity& entity, std::uint32_t dtMs) {
    entity.update(dtMs);
    if (!entity.updatesChildren())
        return;
    for (MoeEntity* c = entity.child(); c != nullptr;) {
        MoeEntity* next = c->sibling();
        updateEntityTree(*c, dtMs);
        c = next;
    }
}

// MA 0x000cc300 Game::ExecutePassFilter
bool Game::executePassFilter(MoeEntity& entity) {
    if (!entity.updatesChildren())
        return false;
    if ((g_passMask & kPassFilterClasses) == 0)
        return true;
    return !entity.isKindOf(class_ids::MARoad()) && !entity.isKindOf(class_ids::MARoadGroup()) &&
           !entity.isKindOf(class_ids::MAEffect()) && !entity.isKindOf(class_ids::MoeEntityReference()) &&
           !entity.isKindOf(class_ids::MAWeaponLoadout());
}

// MA 0x000cc3f0 Game::Update. The Execute-callback counters 0x3685cc and
// 0x3685d0 cleared here are E15's profiling counts (nothing reads them in
// retail) and MoeClassInfo::ResetCounters (MA 0x0006c2a0) does nothing unless
// the class profiling 0x368638 is on: neither is reproduced.
bool Game::execute(std::uint32_t dtMs, std::uint32_t timeMs, EntityFilter /*unused*/) {
    MoeEntity* root = library()->root();
    if (root == nullptr)
        return false;
    m_music.update(); // MA 0x001817c0
    MAGameState::get().beginFrame();
    ++g_frameCounter;
    g_staggerB = g_divisorB != 0 && g_frameCounter % g_divisorB != 0;
    g_staggerA = g_divisorA != 0 && g_frameCounter % g_divisorA != 0;
    g_cameraValid = false;
    if (const MACamera* camera = CameraManager::get().findDefaultCamera(); // MA 0x00011820, 0x000dcfe0
        camera != nullptr && !camera->holdHeading()) {                     // +0xb8
        g_cameraValid = true;
        // The render camera's position (+0x9c, SceneNode::GetPosition). OpenMA:
        // the origin without one.
        g_cameraPosition = camera->renderNode() != nullptr ? camera->renderNode()->position() : Vec3{};
    }
    engine::MoeProfiler::get().markPass(0);
    if ((g_passMask & kPassUpdate) != 0)
        updateEntityTree(*root, dtMs);
    engine::MoeProfiler::get().markPass(0);
    World& world = World::get();
    if ((g_passMask & kPassSkipScene) == 0) {
        engine::FrameHashTable::get();
        if (world.sceneMgr() != nullptr) // OpenMA: the original has a scene by now
            world.sceneMgr()->update(timeMs);
        engine::FrameHashTable::get();
    }
    refreshTrackedNodeFlags();
    engine::FrameHashTable::get();
    if ((g_passMask & kPassSkipParticles) == 0)
        if (world.fxManager() != nullptr) // OpenMA: the original has a manager by now
            world.fxManager()->update();  // MA 0x0005cbe0
    engine::FrameHashTable::get();
    return true;
}

// MA 0x000ceb30 Game::PostUpdate
bool Game::postUpdate(std::uint32_t dtMs, std::uint32_t /*timeMs*/, bool paused, std::uint32_t /*unused*/) {
    if (!paused) {
        MoeEntity* root = library()->root();
        if (root == nullptr)
            return false;
        engine::MoeProfiler::get().markPass(1);
        if ((g_passMask & kPassExecute) != 0) {
            const EntityFilter filter =
                (g_passMask & kPassExecuteFilter) != 0 ? &Game::executePassFilter : nullptr;
            engine::traversePreOrder(
                *root, [dtMs](MoeEntity& e) { return engine::MoeSystem::executeEntityCB(e, dtMs); }, filter);
        }
        engine::MoeProfiler::get().markPass(1);
    }
    engine::MoeMsgQueue::get().dispatchAll();
    MAPowerUp::enforceActiveLimit();          // MA 0x000cf780
    MACorporalDestroyed::enforceWreckLimit(); // MA 0x0017b1c0
    if (!paused) {
        library()->flushPendingDeletes();
        if (g_levelChange)
            restartLevel(-1, 0);
        if (g_respawnMask != 0)
            processRespawnRequests();
    }
    return true;
}

// MA 0x000ccec0 Game::UnloadLevel. The scene's end runs with the particle
// module's teardown flag (0x5253e0, E12's) set when the World has particles.
bool Game::reset() {
    g_unloading = true;
    CameraManager::get().reset(); // MA 0x00011820, 0x000dd270
    g_unloadContinue = true;
    if (MoeEntity* root = library()->root())
        engine::traversePostOrder(*root, &Game::unloadEntityCB, &Game::unloadContinueFilter);
    const bool result = MoeSystem::reset();
    g_pathDb = nullptr;
    DecalMgr::get()->deleteAll(); // MA 0x000cc060, 0x00182470
    delete DecalMgr::instance();  // MA 0x00182520 when there is one (0x00387c30)
    delete MAGameState::instance();
    World& world = World::get();
    world.resourceCache()->clear(); // MA 0x000fcb10
    engine::mgfx::ParticleModule* particles = World::get().particles();
    if (particles != nullptr)
        engine::mgfx::NodeParticleEmitter::setTeardown(true); // the byte 0x5253e0
    world.endLevelScene();
    if (particles != nullptr)
        engine::mgfx::NodeParticleEmitter::setTeardown(false);
    const int leaked = engine::mem::countBlocks(g_allocSerial, nullptr, 0);
    if (leaked > 1) {
        const auto blocks = engine::mem::dumpBlocks(g_allocSerial, nullptr, 0);
        log::warn("game: {} blocks allocated since the level's activation are still live", blocks.size());
    }
    return result;
}

// MA 0x000ccda0 Game::InstallInitHooks
void Game::beginLevelTransition() {
    engine::MoeSystem::setInitHooks(&Game::initProgressPreHook, &Game::initProgressPostHook);
    m_initPercent = 0;
    m_initDone = 0;
    m_initTotal = 0;
}

// MA 0x000cc580 Game::RemoveInitHooks
void Game::endLevelTransition() {
    engine::MoeSystem::setInitHooks(nullptr, nullptr);
}

// --- tree callbacks -----------------------------------------------------------------------------

// MA 0x000cbbf0 Game::ReplaceSetMemberCB
bool Game::replaceSetMemberCB(MoeEntity& entity, std::uint32_t oldUid, std::uint32_t newUid) {
    entity.replaceSetMember(oldUid, newUid);
    return true;
}

// MA 0x000cc630 Game::PreserveEntityCB
bool Game::preserveEntityCB(MoeEntity& entity) {
    entity.setFlags(entity.flags() | engine::moe_flag::Preserved);
    entity.library()->eraseUid(entity);
    entity.setFileUid(entity.uid());
    return true;
}

// MA 0x000cc650 Game::ReinsertEntityCB
bool Game::reinsertEntityCB(MoeEntity& entity, std::uint32_t oldUid, std::uint32_t newUid,
                            const MoeEntity* root) {
    engine::MoeEntityLibrary* library = entity.library();
    if (&entity != root && library->findByUid(entity.uid(), true) != nullptr)
        entity.setUid(library->allocateUid());
    entity.replaceSetMember(oldUid, newUid);
    library->registerUid(entity);
    return true;
}

// MA 0x000cc6b0 Game::UnloadEntityCB: a reference whose parent is not a
// trigger moves back under the entity it references and the walk does not
// descend below it; a precipitation's scene node is moved from where it hangs
// to the scene's root (slot 2 Detach, then the root's slot 1 AddChild).
bool Game::unloadEntityCB(MoeEntity& entity) {
    g_unloadContinue = true;
    if (entity.isKindOf(class_ids::MoeEntityReference()) && entity.parent() != nullptr &&
        !entity.parent()->isKindOf(class_ids::MATrigger())) {
        const auto& reference = static_cast<const engine::MoeEntityReference&>(entity);
        MoeEntity* target = entity.library()->findByUid(reference.referenceUid(), true);
        if (target != nullptr && entity.parent() != target)
            entity.attachTo(target, true);
        g_unloadContinue = false;
    }
    if (entity.isKindOf(class_ids::MAPrecipitation())) {
        if (engine::SceneNode* node = entity_access::sceneNode(&entity)) {
            engine::SceneMgr* scene = World::get().sceneMgr();
            node->detach();
            if (engine::RootNode* root = scene->root())
                root->addChild(node);
        }
    }
    return true;
}

// MA 0x000cbc10 Game::UnloadContinueFilter
bool Game::unloadContinueFilter(MoeEntity& /*entity*/) {
    return g_unloadContinue;
}

// MA 0x000cc840 Game::InitProgressPreHook: the total counted on the first
// call, then a frame with the progress bar. The original passes the entity's
// library (+0x68) to MoeEntity::CountTree (MA 0x0006bbe0), which reads it as
// an entity (see LoadingScreen::countLibraryTree).
bool Game::initProgressPreHook(MoeEntity& entity, int /*phase*/) {
    Game* game = g_game;
    if (game->m_initTotal == 0)
        game->m_initTotal = LoadingScreen::countLibraryTree(entity.library());
    engine::mgD3DRenderer* renderer = nullptr;
    engine::mgD3DRenderer::getChecked(&renderer); // MA 0x00033670
    renderer->clear(0x17, 0, 1.0f, 0);            // slot 21
    renderer->beginScene();                       // slot 19
    game->drawInitProgressBar();
    renderer->endScene();                                        // slot 20
    if (engine::Sprite2DMgr* batch = engine::Sprite2DMgr::get()) // MA 0x000111d0
        batch->flushAll();                                       // MA 0x00048960
    renderer->present();                                         // slot 22
    return true;
}

// MA 0x000cbc20 Game::InitProgressPostHook: one more entity done, clamped to
// [0, total]; the percentage, -1 without a total.
bool Game::initProgressPostHook(MoeEntity& /*entity*/, int /*phase*/) {
    Game* game = g_game;
    std::int32_t done = game->m_initDone + 1;
    game->m_initDone = done;
    const std::int32_t total = game->m_initTotal;
    const std::int32_t low = done <= total ? done : total;
    if (low < 1)
        done = 0;
    else if (total < done)
        done = total;
    game->m_initDone = done;
    if (total == 0) {
        game->m_initPercent = -1;
        return true;
    }
    game->m_initPercent = (done * 100) / total;
    return true;
}

// MA 0x000cc750 Game::DrawInitProgressBar: the screen red, a green bar of
// twice the percentage at (220, 240) 16 high, a white 200x16 frame around it.
void Game::drawInitProgressBar() const {
    engine::Sprite2DMgr* batch = engine::Sprite2DMgr::get(); // MA 0x000111d0
    if (batch == nullptr)
        return;
    const std::int32_t screen[4] = {0, 0, 640, 480};
    batch->drawRect(screen, {0xff, 0, 0, 0xff}, nullptr); // MA 0x00047a20
    const std::int32_t bar[4] = {220, 240, m_initPercent * 2, 16};
    batch->drawRect(bar, {0, 0xff, 0, 0xff}, nullptr);
    const std::int32_t frame[4] = {220, 240, 200, 16};
    batch->drawFrame(frame, {0xff, 0xff, 0xff, 0xff}); // MA 0x00048780
}

// MA 0x000d2b30 Game::RenderPlayerHUDs. 0x34bd5c is 1 in retail.
void Game::renderPlayerHUDs() {
    for (MoeEntity* player : PlayerList::players()) {
        if (!player_access::isLocal(player))
            continue;
        MoeEntity* vehicle = nullptr;
        for (MoeEntity* c = player->child(); c != nullptr; c = c->sibling()) {
            if (c->isKindOf(class_ids::MACorporal())) {
                vehicle = c;
                break;
            }
        }
        MAPlayerHUD* hud = player_access::hud(player);
        if (hud != nullptr && vehicle != nullptr && entity_access::hitPoints(vehicle) > 0)
            hud->render(); // slot 7 (+0x1c) MA 0x00186c80
    }
}

// MA 0x000e9820 (named maybe_Game::RefreshTrackedNodeFlags)
void Game::refreshTrackedNodeFlags() {
    if (!g_trackedEnabled)
        return;
    engine::MoeEntityLibrary* library = World::get().levelLibrary();
    if (library == nullptr)
        return;
    for (std::uint32_t uid : g_trackedNodes) {
        MoeEntity* entity = library->findByUid(uid, true);
        if (entity == nullptr)
            continue;
        if (engine::SceneNode* node = entity_access::sceneNode(entity)) {
            engine::MaterialRenderState state = node->renderState();
            state.mask &= 0xffefffffu;
            state.bits &= 0xffffe7ffu;
            node->setRenderState(state);
        }
    }
    g_trackedNodes.clear();
}

} // namespace ma::game
