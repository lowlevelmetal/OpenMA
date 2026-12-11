// MAMech (unit G05): the class's lifetime, activation and preloading, the
// template copy, the virtual slots that dispatch to the jets or the ground,
// the damage messages, the skins, and the small helpers.
#include "game/mech/MAMech.h"

#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/fx/FxSceneNode.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/moe/MoeMsg.h"
#include "engine/physics/MoePhysicsBody.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/scene/AnimNode.h"
#include "engine/scene/SceneNode.h"
#include "engine/spatial/BoundingVolume.h"
#include "fmt/EnginePath.h"
#include "fmt/IniFile.h"
#include "fmt/Scan.h"
#include "game/ai/MAAIBrain.h"
#include "game/ai/MAMechAIBrain.h"
#include "game/frontend/PlayerProfile.h"
#include "game/mech/MechArmor.h"
#include "game/mission/ResourceCache.h"
#include "game/pickups/MAPowerUp.h"
#include "game/player/GameOptions.h"
#include "game/player/PlayerAccess.h"
#include "game/subobj/MAModSubObject.h"
#include "game/subobj/MAModSubObjectState.h"
#include "game/world/MAGameState.h"
#include "game/world/World.h"
#include "vfs/FileManager.h"
#include "vfs/StreamIO.h"

#include <cstring>
#include <format>
#include <strings.h>

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using engine::MoeEntityLibrary;
using engine::SceneNode;
namespace {

// MA 0x002fd048: the cooling steam each ankle carries.
constexpr const char* kCoolingSteam = "\\SpecialEffects\\Mech_coolingsteam\\Mech_coolingsteam.cfx";
// MA 0x002fd080: the leaves a mech walking into a tree group scatters.
constexpr const char* kLeafScatter =
    "\\SpecialEffects\\Trees_LeafScatter_mech_collide\\Trees_LeafScatter_mech_collide.cfx";
// MA 0x0034c364, 0x0034c368 (int32): see OnProjectileHit.
// MA 0x002fc344: the lowest non-zero MaxFireSpeed Activate keeps.
constexpr float kMinFireSpeed = 40.0f;
// MA 0x002fd4d0: the aim point above a mech without a target or torso node.
constexpr float kAimHeight = 6.0f;

bool isPlayerExactly(const MoeEntity* e) {
    return e != nullptr && e->isExactly(classId("MAPlayer"));
}

bool isPlayerKind(const MoeEntity* e) {
    return e != nullptr && e->isKindOf(classId("MAPlayer"));
}

// MA 0x001ff510 IniFile::Load (the fmt module's reader has no file layer):
// the file read whole through the game's file layer and parsed.
bool loadIni(fmt::IniFile& ini, std::string_view path) {
    vfs::FileManager* files = World::get().fileManager();
    vfs::StreamIO stream;
    if (files == nullptr || !stream.open(files, path, vfs::StreamIO::kRead | vfs::StreamIO::kWholeFile))
        return false;
    std::vector<std::byte> bytes(stream.size());
    if (!bytes.empty())
        stream.read(bytes);
    ini.parse(bytes);
    stream.close();
    return true;
}

// MA 0x00024920 File::Exists through the World's file manager (none: no file).
bool fileExists(std::string_view path) {
    vfs::FileManager* files = World::get().fileManager();
    return files != nullptr && files->exists(path);
}

// MA 0x00387ec4: the type-22 mech was preloaded (once per process,
// PreActivate in a multiplayer game).
bool g_specialPreloaded = false;

} // namespace

// OpenMA (see the header).
void MAMech::forgetSpecialMechPreload() {
    g_specialPreloaded = false;
}

// --- the animation table ------------------------------------------------------------------

// MA 0x0034bf28 (26 entries of 40 bytes): see MechAnimInfo.
const std::array<MechAnimInfo, kMechAnimCount>& mechAnimTable() {
    static const std::array<MechAnimInfo, kMechAnimCount> table{{
        {"base", "AnimStand", 0.0f, 0.0f, 0.0f, 1, 0, 7, 7, 3},
        {"walk", "AnimWalk", 40.0f, 55.0f, 55.0f, 1, 2, 0, 0, 2},
        {"run", "AnimRun", 55.0f, 100.0f, 100.0f, 1, 3, 0, 0, 2},
        {"standwalk", "AnimStandWalk", 40.0f, 40.0f, 20.0f, 1, 1, 0, 0, 1},
        {"left walkstand", "AnimLeftWalkStand", 40.0f, 40.0f, 42.5f, 1, 1, 0, 0, 0},
        {"right walkstand", "AnimRightWalkStand", 40.0f, 40.0f, 42.5f, 1, 1, 0, 0, 0},
        {"back", "AnimBack", -55.0f, -40.0f, -55.0f, 1, -2, 6, 6, 0},
        {"standback", "AnimStandBack", -40.0f, -40.0f, -36.0f, 1, -1, 6, 6, 0},
        {"left backstand", "AnimLeftBackStand", -40.0f, -40.0f, -27.5f, 1, -1, 0, 0, 0},
        {"right backstand", "AnimRightBackStand", -40.0f, -40.0f, -27.5f, 1, -1, 0, 0, 0},
        {"left pose gimp", "AnimLeftGimp", 0.0f, 0.0f, 0.0f, 2, 0, 10, 10, 12},
        {"left gimp", "AnimLeftGimpWalk", 25.0f, 25.0f, 25.0f, 2, 2, 13, 13, 11},
        {"stand lgimp", "AnimStandLeftGimp", 25.0f, 25.0f, 25.0f, 2, 1, 13, 13, 11},
        {"left gimpstand", "AnimLeftGimpStand", 15.0f, 15.0f, 15.0f, 2, 1, 10, 10, 10},
        {"right pose gimp", "AnimRightGimp", 0.0f, 0.0f, 0.0f, 3, 0, 14, 14, 16},
        {"right gimp", "AnimRightGimpWalk", 25.0f, 25.0f, 25.0f, 3, 2, 17, 17, 15},
        {"stand rgimp", "AnimStandRightGimp", 25.0f, 25.0f, 25.0f, 3, 1, 17, 17, 15},
        {"right gimpstand", "AnimRightGimpStand", 15.0f, 15.0f, 15.0f, 3, 1, 14, 14, 14},
        {"turn", "AnimTurn", 100.0f, 100.0f, 100.0f, 1, 0, 0, 0, 0},
        {"lgimp turn", "AnimLeftGimpTurn", 100.0f, 100.0f, 100.0f, 2, 0, 10, 10, 10},
        {"rgimp turn", "AnimRightGimpTurn", 100.0f, 100.0f, 100.0f, 3, 0, 14, 14, 14},
        {"jump", "AnimJump", -100.0f, 100.0f, 0.0f, 4, 1, 22, 22, 23},
        {"land stand", "AnimLandStand", 0.0f, 0.0f, 0.0f, 4, 0, 0, 0, 0},
        {"land forward", "AnimLandForward", 55.0f, 100.0f, 100.0f, 4, 2, 0, 0, 0},
        {"getup", "AnimGetup", 0.0f, 0.0f, 0.0f, 4, 0, 0, 0, 0},
        // The last entry's key is AnimGetup again (0x002fd0f0 twice).
        {"getup right", "AnimGetup", 0.0f, 0.0f, 0.0f, 4, 0, 0, 0, 0},
    }};
    return table;
}

MAMech* asMech(MoeEntity* entity) {
    return entity && entity->isKindOf(classId("MAMech")) ? static_cast<MAMech*>(entity) : nullptr;
}

const MAMech* asMech(const MoeEntity* entity) {
    return entity && entity->isKindOf(classId("MAMech")) ? static_cast<const MAMech*>(entity) : nullptr;
}

// --- lifetime ----------------------------------------------------------------------------

// MA 0x000f3cd0 MAMech::MAMech
MAMech::MAMech() : m_destroyedMsg(static_cast<MoeEntity*>(nullptr), static_cast<MoeEntity*>(nullptr)) {
    m_brain = std::make_unique<MAMechAIBrain>(); // MA 0x00189220, embedded at +0x5a0
    m_collisionType = 2;                         // +0xb4
    m_animNaturalSpeed.fill(1.0f);
    m_resourceInUse.fill(false);
    m_torsoBody.setMaxRotationAccel(m_torsoMaxAccel); // MA 0x00216fb0
    m_torsoBody.setMaxRotationSpeed(m_torsoMaxSpeed); // MA 0x00216f90
    m_torsoBody.setFrozen(true);                      // +0x4a2 (the body's +0x266)
    m_flags |= engine::moe_flag::Group;               // +0x04 | 0x8
    m_armor = std::make_unique<MechArmor>(this);      // MA 0x00104bb0
}

// MA 0x000f43b0 MAMech::Create
std::unique_ptr<MoeEntity> MAMech::create() {
    return std::make_unique<MAMech>();
}

// MA 0x000f6a00 MAMech::~MAMech, MA 0x000f6b40 (scalar deleting), MA
// 0x000f41d0 (the observer's slot 0 thunk): the armour, the skin choices,
// the strings, the stored message, the brain (MA 0x001891b0), the torso
// body, the path; then MAMover's.
MAMech::~MAMech() {
    m_armor.reset();
    m_brain.reset(); // MA 0x001891b0
}

// MA 0x000eec30 MAMech::GetClassInfo
const moe::ClassInfo* MAMech::classInfo() const {
    static const moe::ClassInfo* info = engine::moeClassInfo("MAMech");
    return info;
}

// MA 0x000eecb0
const char* MAMech::typeName() const {
    return "Mech"; // MA 0x002fd480
}

// MA 0x000f5420 MAMech::Validate: MACorporal's (the ICF copy MA 0x0017ad30),
// then each template it names must exist in the library.
bool MAMech::validate(void* context, std::string& error) {
    if (!MAMover::validate(context, error))
        return false;
    MoeEntityLibrary* lib = m_library;
    auto missing = [lib](std::uint32_t uid) {
        return uid != 0 && (lib == nullptr || !lib->findTemplate(uid));
    };
    if (missing(m_postFallEffect)) {
        error = "Mech destruction effect does not exist in global table";
        return false;
    }
    if (missing(m_hitEffect)) {
        error = "Mech hit effect does not exist in global table";
        return false;
    }
    if (missing(m_rightArmLimb)) {
        error = "Mech right arm effect does not exist in global table";
        return false;
    }
    if (missing(m_leftArmLimb)) {
        error = "Mech left arm effect does not exist in global table";
        return false;
    }
    return true;
}

// MA 0x000eec70 (named MAMech::Deactivate): each cooling steam stopped and
// its tree destroyed (the node's slot 4). OpenMA: the pointers are cleared
// (the original keeps them, and UpdateHeat would feed the freed nodes).
void MAMech::onRemove() {
    if (m_leftSteamFx != nullptr) {
        engine::mgfx::SceneNode::from(m_leftSteamFx)->markStopped(); // MA 0x0020e500
        m_leftSteamFx->destroyTree();                                // slot 4
        m_leftSteamFx = nullptr;
    }
    if (m_rightSteamFx != nullptr) {
        engine::mgfx::SceneNode::from(m_rightSteamFx)->markStopped();
        m_rightSteamFx->destroyTree();
        m_rightSteamFx = nullptr;
    }
    MACorporal::onRemove(); // MA 0x000e5990
}

// MA 0x000f6150 (named maybe_MAMech__OnRemove; OpenMA: MAMech::Preload): the
// skin settled as Activate settles it; each arm limb spawned (scene nodes,
// no loadouts, not activated), re-skinned and preloaded, the hit effect and
// the post-fall effect likewise (as effects); the footprint's material
// looked up; the cooling steam and the leaf scatter preloaded; in a network
// game the level's type-22 mech once per process; then MAMover's. False when
// a template is missing or not of the expected class.
bool MAMech::preActivate() {
    bool ok = true;
    if (GameOptions::get().isMultiplayer() && isPlayerExactly(parent()))
        setMultiplayerSkin(static_cast<std::int32_t>(player_access::skinIndex(parent()))); // +0xd8
    loadSkinIni();
    World& world = World::get();
    (void)world.sceneMgr(); // MA 0x000cb000 World::Get's answer dropped

    auto preloadLimb = [&](std::uint32_t uid) {
        MoeEntity* limb = world.spawnTemplate(m_library, uid, true, false, false);
        if (limb == nullptr || !limb->isKindOf(classId("MACorporal")))
            return false;
        applySkinToLimb(limb); // MA 0x000f5f30
        const bool limbOk = m_library->preActivateTree(*limb);
        m_library->destroyEntityTree(*limb);
        return limbOk;
    };
    auto preloadEffect = [&](std::uint32_t uid) {
        MoeEntity* fx = world.spawnTemplate(m_library, uid, true, true, false);
        if (fx == nullptr || !fx->isKindOf(classId("MAEffect")))
            return false;
        const bool fxOk = m_library->preActivateTree(*fx);
        m_library->destroyEntityTree(*fx);
        return fxOk;
    };

    // The first limb's answer replaces `ok`; the others AND into it.
    if (m_leftArmLimb != 0)
        ok = preloadLimb(m_leftArmLimb);
    if (m_rightArmLimb != 0)
        ok = preloadLimb(m_rightArmLimb) && ok;
    if (m_hitEffect != 0)
        ok = preloadEffect(m_hitEffect) && ok;
    if (!m_footprintMaterial.empty()) {
        engine::mgMaterialBase* found = nullptr;
        if (engine::mgD3DRenderer* r = engine::mgD3DRenderer::get()) // MA 0x00033620
            r->findMaterial(m_footprintMaterial.c_str(), &found);    // slot 14; the answer dropped
    }
    if (ResourceCache* cache = world.resourceCache()) { // OpenMA: none before the World loads
        cache->preloadEffect(kCoolingSteam);            // MA 0x000fcc10
        cache->preloadEffect(kLeafScatter);
    }
    if (m_postFallEffect != 0)
        ok = preloadEffect(m_postFallEffect) && ok;
    if (GameOptions::get().isMultiplayer() && !g_specialPreloaded) {
        g_specialPreloaded = true;
        MoeEntity* special = world.spawnTemplate(m_library, specialMechTemplate(), true, true, true);
        if (special != nullptr) {
            ok = m_library->preActivateTree(*special) && ok;
            m_library->destroyEntityTree(*special);
        }
    }
    const bool base = MAMover::preActivate(); // MA 0x00106870
    return base && ok;
}

// MA 0x000f4f10 MAMech::Activate (no Ghidra function; read in the listing):
// the skin, MAMover's activation and the brain's; then the jets, the hit
// flags, the ankles with their steam, the animation handles, the sun light,
// the jump's reach, the ground under the body, the player bits, the
// footprint's material, the heat's difficulty and the hit box.
bool MAMech::activate() {
    if (GameOptions::get().isMultiplayer() && isPlayerExactly(parent()))
        setMultiplayerSkin(static_cast<std::int32_t>(player_access::skinIndex(parent()))); // +0xd8
    loadSkinIni();
    if (!MAMover::activate()) // MA 0x00107470
        return false;
    if (!m_brain->attach(this)) // the brain's slot 5 (+0x14)
        return false;
    m_gravity = m_body ? m_body->gravity().y : 0.0f; // +0x554 = body +0x134
    m_postFallPending = false;
    m_hitSpeed = 1.0f;
    m_hitWeight = 1.0f;
    m_hitLeft = m_hitRight = m_hitFront = m_hitBack = false;
    m_fallDirection = 2;
    if (!MoeEntityLibrary::editorMode() && m_node != nullptr && m_modelNode != nullptr) {
        m_torsoBody.setSteerToAngle(true);                                     // MA 0x00216fd0
        findTorsoNode();                                                       // MA 0x000eef70
        m_leftAnkle = m_node->find("lankle", engine::FindMode::Substring, 1);  // slot 21
        m_rightAnkle = m_node->find("rankle", engine::FindMode::Substring, 1); // slot 21
        m_torsoBaseMaxSpeed = m_torsoBody.maxRotationSpeed();
        m_bodyBaseMaxRotSpeed = m_body ? m_body->maxRotationSpeed() : 0.0f;
        m_bodyBaseMaxRotAccel = m_body ? m_body->maxRotationAccel() : 0.0f;
        engine::AnimNode* model = animModel();
        m_leftAnkleBone = model ? model->boneIndex(m_leftAnkle) : 0;   // MA 0x00052590
        m_rightAnkleBone = model ? model->boneIndex(m_rightAnkle) : 0; // MA 0x00052590
        auto steam = [&](SceneNode* ankle, float& rest, SceneNode*& fx) {
            if (ankle == nullptr)
                return;
            const X87 y = ankle->worldPosition().y; // MA 0x0004c900
            rest = static_cast<float>(y - (m_body ? m_body->state().position.y : 0.0f));
            ResourceCache* cache = World::get().resourceCache();
            fx = cache ? cache->instantiateEffect(kCoolingSteam) : nullptr; // MA 0x000fc680
            if (fx == nullptr)
                return;
            ankle->addChild(fx);                                      // slot 1
            engine::mgfx::SceneNode::from(fx)->start();               // MA 0x0020e340
            engine::mgfx::SceneNode::from(fx)->setEmissionRate(0.0f); // MA 0x0020e440
        };
        steam(m_leftAnkle, m_leftAnkleRest, m_leftSteamFx);
        steam(m_rightAnkle, m_rightAnkleRest, m_rightSteamFx);
    }
    // The 26 animation handles by name (a null name reads as "").
    engine::AnimNode* model = animModel();
    for (int i = 0; i < kMechAnimCount; ++i) {
        const std::string name = mechAnimTable()[static_cast<std::size_t>(i)].name;
        m_animHandles[static_cast<std::size_t>(i)] =
            (m_modelNode != nullptr && !name.empty() && model) ? model->findAnimation(name.c_str()) : 0;
    }
    // MA 0x00071640 (the library's root), MA 0x0006d900 with MA 0x000eec40:
    // the first MADirectionalLight of the level, post-order.
    m_sunLight = nullptr;
    if (m_library != nullptr && m_library->root() != nullptr) {
        engine::traversePostOrder(*m_library->root(), [this](MoeEntity& e) {
            if (!e.isExactly(classId("MADirectionalLight")))
                return true;
            m_sunLight = &e;
            return false;
        });
    }
    m_jumpRecharge = true;
    m_fuel = m_jumpDuration;
    m_jumpPeakHeight = static_cast<float>(computeJumpReference(m_jumpDuration, &m_jumpPeakTime));
    if (m_body != nullptr)
        m_body->state().groundHeight =
            static_cast<float>(m_body->groundHeight(m_body->state().position)); // slot 4
    MoeEntity* p = parent();
    if (isPlayerKind(p) && p->hasFlag(engine::moe_flag::ExecuteEnabled) && player_access::index(p) > -1)
        m_corporalFlags |= 0x8000000u;
    // Only a speed strictly between 0 and 40 rises to 40 (NaN stays).
    if (m_aiMaxFireSpeed > 0.0f && m_aiMaxFireSpeed < kMinFireSpeed)
        m_aiMaxFireSpeed = kMinFireSpeed;
    if (isPlayerExactly(p) && !player_access::isLocal(p))
        m_flags |= 0x20000u;                                        // a remote player's mech
    engine::mgD3DRenderer* renderer = engine::mgD3DRenderer::get(); // MA 0x00033620
    if (!m_footprintMaterial.empty() && renderer != nullptr) {
        engine::mgMaterialBase* found = nullptr;
        renderer->findMaterial(m_footprintMaterial.c_str(), &found); // slot 14
        m_footprintMat = found;
    }
    m_heatMaxEffective = m_heatMax;
    if (m_library != nullptr && !MoeEntityLibrary::editorMode() && !GameOptions::get().isMultiplayer() &&
        isPlayerKind(p)) {
        m_heatMaxEffective =
            static_cast<float>(MADifficulty::getScale(6, 4) * m_heatMaxEffective); // MA 0x00181b00
        m_aiWeaponChange = static_cast<float>(MADifficulty::getScale(3, 4) * m_aiWeaponChange);
    }
    if (m_node != nullptr) {
        m_hitBox = findHitBox(m_node); // MA 0x000f2000
        if (m_hitBox != nullptr)
            m_hitBoxRest = m_hitBox->local(); // MA 0x000ef540, the box at +0x54
    }
    return true;
}

// MA 0x000f63f0 MAMech::CopyFromTemplate: the 'Mech's settings (not the AI's
// jump-jet ones nor AIWeaponChange), the armour location by location (each
// location's maximum, then its hit points), the skin unless keepIdentity,
// the natural speeds, the turn rate from the template's body (or its
// physics info before it has one); then MAMover's.
void MAMech::copyFrom(const MoeEntity& src, bool keepIdentity) {
    // The original asks whether the source is an MAMech, drops the answer and
    // reads it as one. OpenMA: a source that is none gives MAMover's only.
    if (!src.isKindOf(classId("MAMech"))) {
        MAMover::copyFrom(src, keepIdentity);
        return;
    }
    const auto& s = static_cast<const MAMech&>(src);
    m_mechType = s.m_mechType;
    m_footprintMaterial = s.m_footprintMaterial;
    m_footprintSound = s.m_footprintSound;
    m_footprintRadius = s.m_footprintRadius;
    m_heatMax = s.m_heatMax;
    m_heatMaxEffective = s.m_heatMaxEffective;
    m_heatCoolRate = s.m_heatCoolRate;
    m_heat = s.m_heat;
    m_postFallDelay = s.m_postFallDelay;
    m_postFallEffect = s.m_postFallEffect;
    m_leftArmLimb = s.m_leftArmLimb;
    m_rightArmLimb = s.m_rightArmLimb;
    m_deathWait = s.m_deathWait;
    for (int i = 0; i < 6; ++i) {
        m_armor->setMaxHitPoints(i, s.m_armor->maxHitPoints(i)); // MA 0x00104e70, 0x00104e00
        m_armor->setHitPoints(i, s.m_armor->hitPoints(i));       // MA 0x00104eb0, 0x00104e30
    }
    m_animStandPercent = s.m_animStandPercent;
    m_animWalkPercent = s.m_animWalkPercent;
    m_animTurnPercent = s.m_animTurnPercent;
    m_animBackPercent = s.m_animBackPercent;
    m_rotateDuringFall = s.m_rotateDuringFall;
    m_fallRotateAccelRight = s.m_fallRotateAccelRight;
    m_fallRotateAccelLeft = s.m_fallRotateAccelLeft;
    m_fallRotateAccelBack = s.m_fallRotateAccelBack;
    m_fallRotateSpeedRight = s.m_fallRotateSpeedRight;
    m_fallRotateSpeedLeft = s.m_fallRotateSpeedLeft;
    m_fallRotateSpeedBack = s.m_fallRotateSpeedBack;
    m_knockdownChance = s.m_knockdownChance;
    m_collisionMult = s.m_collisionMult;
    m_torsoMaxSpeed = s.m_torsoMaxSpeed;
    m_torsoMaxAccel = s.m_torsoMaxAccel;
    m_jumpDuration = s.m_jumpDuration;
    m_jumpChargeRate = s.m_jumpChargeRate;
    m_jumpForce = s.m_jumpForce;
    m_jumpMaxLateral = s.m_jumpMaxLateral;
    m_jumpMaxForward = s.m_jumpMaxForward;
    m_jumpLimiter = s.m_jumpLimiter;
    m_aiSlowToFire = s.m_aiSlowToFire;
    m_aiMaxFireSpeed = s.m_aiMaxFireSpeed;
    m_aiAtSpeedTime = s.m_aiAtSpeedTime;
    m_aiEvasionArc = s.m_aiEvasionArc;
    m_aiEvasionShot = s.m_aiEvasionShot;
    m_aiEvasionRun = s.m_aiEvasionRun;
    m_aiJumpJetEvade = s.m_aiJumpJetEvade;
    m_aiJumpJetPause = s.m_aiJumpJetPause;
    m_aiJumpJetOver = s.m_aiJumpJetOver;
    m_aiJumpJetOverPause = s.m_aiJumpJetOverPause;
    m_aiJumpJetDamage = s.m_aiJumpJetDamage;
    m_aiWeaponChange = s.m_aiWeaponChange;
    if (!keepIdentity)
        m_skin = s.m_skin;
    m_animNaturalSpeed = s.m_animNaturalSpeed;
    // The template's body's maximum rotation speed, or its physics info's
    // (+0x18) before it has a body.
    if (s.m_body != nullptr)
        m_baseTurnRate = s.m_body->maxRotationSpeed();
    else if (s.m_physicsInfo)
        m_baseTurnRate = s.m_physicsInfo->maxAngularSpeed;
    MAMover::copyFrom(src, keepIdentity); // MA 0x00105aa0
}

// --- slots that dispatch ------------------------------------------------------------------

// MA 0x000ef140
void MAMech::setThrottle(float fraction) {
    if (!m_thrusting)
        setGroundThrottle(fraction); // slot 49
    else
        setJumpThrottle(fraction); // slot 50
}

// MA 0x000ef160
void MAMech::slot46(float lateral) {
    if (!m_thrusting)
        clearAirLateral(lateral); // slot 51
    else
        setAirLateral(lateral); // slot 52
}

// MA 0x000ef4c0
void MAMech::setJumpRecharge(bool on) {
    m_jumpRecharge = on;
    m_fuel = on ? m_jumpDuration : 0.0f;
}

// MA 0x000ef180
void MAMech::clearAirLateral(float /*unused*/) {
    m_airLateral = 0.0f;
}

// MA 0x000ef190
void MAMech::setAirLateral(float lateral) {
    m_airLateral = lateral;
}

// MA 0x000ef1a0
void MAMech::clearAirInputs() {
    m_airLateral = 0.0f;
    m_airForward = 0.0f;
}

// MA 0x000eefb0
bool MAMech::freezeSteer() {
    if (!MACorporal::freezeSteer()) // MA 0x000e7c60
        return false;
    m_brain->m_awake = false; // brain +0x84
    return true;
}

// MA 0x000eef90
void MAMech::toggleSteer() {
    m_brain->m_awake = (m_corporalFlags & corporal_flag::SteerFrozen) != 0;
    MACorporal::toggleSteer(); // MA 0x000e61e0
}

// MA 0x000ef440
bool MAMech::getTargetPoint(Vec3& out) {
    if (m_node == nullptr)
        return false;
    if (m_targetNode != nullptr) {
        out = m_targetNode->worldPosition(); // MA 0x0004c900
        return true;
    }
    if (m_torsoNode != nullptr) {
        out = m_torsoNode->worldPosition();
        return true;
    }
    out = m_node->worldPosition();
    out.y = static_cast<float>(static_cast<X87>(out.y) + kAimHeight);
    return true;
}

// MA 0x000ef4f0 (named maybe_MAMech__ActivateSpecial): the type-22 mech's
// defense destroys it (TakeDamage of all its hit points, the network told:
// MA 0x000c7330(mech, 1, 1, 0, -1, -1)); any other mech has MAMover's.
void MAMech::setDefense(bool on, bool remote) {
    if (m_mechType == mech_type::Special22) {
        takeDamage(m_hitPoints, nullptr); // slot 23
        World::get().netSendDestroyed(this, 1, 1, 0, -1, -1);
        return;
    }
    MAMover::setDefense(on, remote); // MA 0x00107320
}

// --- messages and damage ------------------------------------------------------------------

// MA 0x000f2a60 MAMech::HandleMessage
void MAMech::handleMessage(engine::MoeMsg& msg) {
    if (msg.type() == MADestroyedMsg::kType) {
        onDestroyedMsg(msg);
        return;
    }
    MACorporal::handleMessage(msg); // MA 0x00130940 (MAMover's copy of MA 0x000e8c40)
}

// MA 0x000f2c90 MAMech::PreDamage: unless indestructible, the armour takes
// the damage and the legs' state follows.
void MAMech::preDamage(const engine::MoeMsg& msg) {
    if (m_indestructible)
        return;
    m_armor->damageFromMessage(msg); // MA 0x00105530
    updateLegDamageSpeed();
}

// MA 0x000f2a90 MAMech::PostDamage
void MAMech::postDamage(const engine::MoeMsg& msg) {
    const MADamageMsg* damage = MADamageMsg::from(msg);
    // OpenMA: only damage messages reach here (MACorporal::OnDamageMessage);
    // anything else has no impact to apply.
    // The impact is the message's own: BodyCheckBuilding writes it before
    // ApplyImpact and MACorporal's destroyed message read it (the queue's
    // copy, which the original modifies in place).
    engine::MoeImpactInfo none{};
    engine::MoeImpactInfo& impact = damage ? const_cast<MADamageMsg*>(damage)->impact : none;
    MoeEntity* sender = msg.sender() ? static_cast<MoeEntity*>(msg.sender()) : nullptr;
    auto applyImpact = [this, &impact](bool contactOnly) {
        if (m_body != nullptr)
            m_body->applyImpact(impact, contactOnly); // MA 0x00219710
    };
    if (sender == nullptr) {
        applyImpact(false);
        MAMover::postDamage(msg); // MA 0x001070f0
        return;
    }
    if (sender->isKindOf(classId("MAProjectile"))) {
        onProjectileHit(msg, sender); // slot 48
        MAMover::postDamage(msg);
        return;
    }
    if (sender->isKindOf(classId("MAPowerUp"))) {
        MoeEntity* p = parent();
        if (p != nullptr && isPlayerKind(p) &&
            static_cast<MAPowerUp*>(sender)->isUseful(this)) { // MA 0x000cedf0
            bool apply = true;
            if (GameOptions::get().isMultiplayer()) {
                World& world = World::get();
                if (!world.netIsHost() || static_cast<const MAPowerUp*>(sender)->collected())
                    apply = false;
                else
                    world.netSlot9(this, sender); // MA 0x000c72f0
            }
            if (apply) {
                static_cast<MAPowerUp*>(sender)->collect(this); // MA 0x000cf3b0
                sender->setPendingDelete(true);
            }
        }
        MAMover::postDamage(msg);
        return;
    }
    MACorporal* other = asCorporal(sender);
    const std::uint32_t otherFlags = other ? other->corporalFlags() : 0u;
    if (otherFlags & corporal_flag::TreeGroup) {
        m_treeCollided = true; // and nothing else (no MAMover::PostDamage)
        return;
    }
    if (sender->isExactly(classId("MABuilding"))) {
        bodyCheckBuilding(sender, impact);
        applyImpact(true);
        MAMover::postDamage(msg);
        return;
    }
    if ((otherFlags & (corporal_flag::MechTopples | corporal_flag::MechCrush)) != 0 &&
        m_mechType != mech_type::Special22) {
        const MAEntity* e = asMAEntity(sender);
        if ((e == nullptr || e->byte81() == 0) && (otherFlags & corporal_flag::Dying) == 0 &&
            (otherFlags & corporal_flag::Toppling) == 0) {
            MADestroyedMsg crush(sender, this); // MA 0x00186ed0
            crush.impact = impact;
            crush.post(); // MA 0x00186fc0
        }
        return;
    }
    applyImpact(true);
    MAMover::postDamage(msg);
}

// MA 0x000f2940 MAMech::OnDestroyedMsg: no hit points; the message kept
// (with this mech as its sender) for after the fall; the fall away from the
// impact's velocity as the death fall; the post-fall effect at the torso
// (the model's local position without one) for any type but 21 and 22.
void MAMech::onDestroyedMsg(const engine::MoeMsg& msg) {
    m_hitPoints = 0;
    updateHitPercent(); // MA 0x00103330
    const MADestroyedMsg* destroyed = MADestroyedMsg::from(msg);
    if (destroyed != nullptr)
        m_destroyedMsg = *destroyed; // MA 0x000f0730 (MADestroyedMsg's copy)
    m_destroyedMsg.setSender(this);  // the message's +0xc
    const Vec3 dir = destroyed ? destroyed->impact.velocity : Vec3{};
    m_fallDirection = chooseFallDirection(dir);
    startFall(true);
    if (m_mechType == mech_type::NoKnockdown21 || m_mechType == mech_type::Special22)
        return;
    Vec3 at;
    if (m_torsoNode == nullptr)
        at = m_node ? m_node->position() : Vec3{}; // MA 0x0004c200
    else
        at = m_torsoNode->worldPosition(); // MA 0x0004c900
    const Vec3 a = m_body ? m_body->state().angles() : Vec3{};
    spawnEffect(m_postFallEffect, at, a.x, a.y, a.z, true, 1); // slot 29
}

// MA 0x000f0960 MAMech::UpdateLegDamageSpeed: a destroyed torso leaves no hit
// points; the first lost leg (either) gimps the mech and caps its speed at
// 75 % of the current cap.
void MAMech::updateLegDamageSpeed() {
    if (m_armor->isDestroyed()) { // MA 0x00104fb0
        m_hitPoints = 0;
        updateHitPercent();
        updateHitPercent(); // twice in the original
        return;
    }
    if (m_leftLegGimp || m_rightLegGimp)
        return;
    m_leftLegGimp = m_armor->isLocationDestroyed(2); // MA 0x00104f80
    m_rightLegGimp = m_armor->isLocationDestroyed(3);
    if ((m_leftLegGimp || m_rightLegGimp) && m_body != nullptr)
        m_body->setSpeedCap(
            static_cast<float>(static_cast<X87>(m_body->speedCap()) * 0.75f)); // MA 0x002eb7c4, 0x00216f30
}

// --- small helpers ------------------------------------------------------------------------

// MA 0x000eecd0: the previous running flag kept.
void MAMech::setRunning(bool running) {
    m_wasRunning = m_running;
    m_running = running;
}

void MAMech::clearTorsoTurn() {
    m_torsoBody.state().yawRate = 0.0f;
    m_torsoBody.targetState().yawRate = 0.0f;
}

// MA 0x000ef020
bool MAMech::resourceInUse(std::int32_t type) const {
    return m_resourceInUse[static_cast<std::size_t>(type)];
}

// MA 0x000ef030 MAMech::SetResourceZoneFlag
void MAMech::setResourceInUse(std::int32_t type, bool inUse) {
    m_resourceInUse[static_cast<std::size_t>(type)] = inUse;
}

// MA 0x000ef110
void MAMech::setControlInputs(bool jump, float forward, float lateral) {
    m_jumpInput = jump;
    m_forwardInput = forward;
    m_lateralInput = lateral;
}

// MA 0x000ef5c0 MAMech::PlayerRumbleOn
bool MAMech::playerRumbleOn() const {
    MoeEntity* p = parent();
    if (p != nullptr && isPlayerExactly(p))
        return player_access::isLocal(p);
    return true;
}

// MA 0x000ef5f0 MAMech::GetPlayerPort
std::int32_t MAMech::playerPort() const {
    MoeEntity* p = parent();
    if (p != nullptr && isPlayerExactly(p))
        return player_access::port(p); // MA 0x000d2390
    return -1;
}

// MA 0x000ef620
std::int32_t MAMech::playerIndex() const {
    MoeEntity* p = parent();
    if (p != nullptr && isPlayerKind(p) && p->hasFlag(engine::moe_flag::ExecuteEnabled))
        return player_access::index(p);
    return -1;
}

// MA 0x000ef660: the walk stops at the first type-22 mech (exactly MAMech).
bool MAMech::findSpecialMechTemplateCB(MoeEntity& entity, std::uint32_t& out) {
    if (entity.isExactly(classId("MAMech")) &&
        static_cast<MAMech&>(entity).m_mechType == mech_type::Special22) {
        out = entity.templateId(); // +0x28
        return false;
    }
    return true;
}

// MA 0x000ef690: post-order from the World's global library's root.
std::uint32_t MAMech::specialMechTemplate() {
    std::uint32_t found = 0;
    MoeEntityLibrary* lib = World::get().globalLibrary(); // World +0x4, its root (+0x8)
    if (lib != nullptr && lib->root() != nullptr)
        engine::traversePostOrder(*lib->root(),
                                  [&found](MoeEntity& e) { return findSpecialMechTemplateCB(e, found); });
    return found;
}

// MA 0x000ef6c0
SceneNode* MAMech::findVolumeNode(SceneNode* node) {
    namespace nf = engine::node_flags;
    const std::uint32_t f = node->flags();
    if ((f & nf::kNoVolume) == 0 && (f & nf::kHasBounds) != 0 && (f & nf::kVolumeSet) != 0)
        return node;
    engine::ChildIterator it{};
    node->childBegin(it, engine::kAllChildren); // slot 17
    for (SceneNode* c = node->childNext(it, engine::kAllChildren); c != nullptr;
         c = node->childNext(it, engine::kAllChildren)) { // slot 18
        if (SceneNode* found = findVolumeNode(c))
            return found;
    }
    return nullptr;
}

// MA 0x000f2000 (named maybe_MAMech__FindModelVariant)
engine::OBBVolume* MAMech::findHitBox(SceneNode* node) {
    SceneNode* found = findVolumeNode(node);
    if (found == nullptr)
        return nullptr;
    found->markDirty(); // MA 0x0004c540
    engine::BoundingVolume* volume = found->volume();
    if (volume == nullptr || volume->kind() != engine::VolumeKind::Compound) // slot 3
        return nullptr;
    const engine::BoundingVolume* part =
        static_cast<engine::CompoundVolume*>(volume)->part(0); // MA 0x001f8830
    if (part == nullptr || part->kind() != engine::VolumeKind::Obb)
        return nullptr;
    return const_cast<engine::OBBVolume*>(static_cast<const engine::OBBVolume*>(part));
}

// MA 0x000f2fe0: the box at activation through the torso node's local
// transform becomes the volume's local box.
void MAMech::updateHitBox() {
    if (m_hitBox == nullptr || m_torsoNode == nullptr) // OpenMA: no torso node (a crash in the original)
        return;
    Transform& t = m_torsoNode->rotation(); // MA 0x0004c210
    Obb box;
    Obb::transform(m_hitBoxRest, t.matrix(), box); // MA 0x001f55e0 when dirty, MA 0x001f75f0
    m_hitBox->setLocal(box);                       // MA 0x000ef540
}

// MA 0x000eef70
void MAMech::findTorsoNode() {
    if (m_modifierTree != nullptr)
        engine::traversePostOrder(*m_modifierTree,
                                  [this](MoeEntity& e) { return findTorsoNodeCallback(e, *this); });
}

// MA 0x000eef30 MAMech::FindTorsoNodeCallback: an MAModSubObjectState whose
// flags (+0xe0) have bit 0 gives its node (slot 29); the walk goes on.
bool MAMech::findTorsoNodeCallback(MoeEntity& entity, MAMech& mech) {
    if (entity.isKindOf(classId("MAModSubObjectState")) &&
        (static_cast<const MAModSubObjectState*>(&entity)->subObjState() & 1u) != 0)
        mech.m_torsoNode = static_cast<MAModSubObject&>(entity).node(); // slot 29 (+0x74)
    return true;
}

// MA 0x000f09f0 MAMech::GetTorsoTwist
X87 MAMech::torsoTwist() const {
    if (m_torsoNode == nullptr)
        return 0.0;
    return m_torsoBody.state().heading;
}

// MA 0x000f0a10 MAMech::IsVibrationEnabled: the first player's Vibration
// setting, unless the MAPlayer parent is remote (then off) or is a local
// player above the first (then the second player's).
bool MAMech::isVibrationEnabled() const {
    return isVibrationEnabledFor(this);
}

bool MAMech::isVibrationEnabledFor(const MoeEntity* self) {
    const bool first = profiles::slot(0).vibration(); // 0x0038637d
    MoeEntity* p = self->parent();
    if (p != nullptr && isPlayerExactly(p) && !player_access::isLocal(p))
        return false;
    if (isPlayerKind(p) && player_access::localIndex(p) > 0) // MA 0x000d2700
        return profiles::slot(1).vibration();                // 0x00384b0d
    return first;
}

// MA 0x000f0b40
bool MAMech::hasMoveInput(const Vec3& input) {
    return math::fastLength3(input.x, input.y, input.z) != 0.0;
}

engine::AnimNode* MAMech::animModel() const {
    if (m_modelNode == nullptr || m_modelNode->type() != engine::SceneNodeType::AnimNode)
        return nullptr;
    return static_cast<engine::AnimNode*>(m_modelNode);
}

std::int32_t MAMech::findPlayingAnim(std::int32_t notFound) const {
    engine::AnimNode* model = animModel();
    if (model == nullptr)
        return notFound;
    const std::int32_t playing = model->primaryAnimation(); // MA 0x00052160
    if (playing == 0)
        return notFound;
    for (std::int32_t i = 0; i < kMechAnimCount; ++i)
        if (m_animHandles[static_cast<std::size_t>(i)] == playing)
            return i;
    return notFound;
}

// MA 0x000eeef0 MAMech::GetAnimationIndex
std::int32_t MAMech::animationIndex() const {
    const std::int32_t i = findPlayingAnim(0);
    return i;
}

// MA 0x000eee80: with the left leg lost, stand (0, 6) is the left pose gimp
// (10), turn (18) the left gimp turn (19), anything else the left gimp walk
// (11); with the right leg lost, stand is 14, turn 20, else 15.
std::int32_t MAMech::gimpAnimation(std::int32_t anim) const {
    if (m_leftLegGimp) {
        if (anim == mech_anim::Base || anim == mech_anim::Back)
            return mech_anim::LeftPoseGimp;
        return anim == mech_anim::Turn ? mech_anim::LeftGimpTurn : mech_anim::LeftGimp;
    }
    if (m_rightLegGimp) {
        if (anim == mech_anim::Base || anim == mech_anim::Back)
            return mech_anim::RightPoseGimp;
        return anim == mech_anim::Turn ? mech_anim::RightGimpTurn : mech_anim::RightGimp;
    }
    return anim;
}

// --- skins --------------------------------------------------------------------------------

// MA 0x000f4eb0 MAMech::GetMultiplayerSkinName
void MAMech::setMultiplayerSkin(std::int32_t index) {
    const std::int32_t n = index + 1;
    m_skin = n < 10 ? std::format("MP0{}", n) : std::format("MP{}", n);
}

// MA 0x000f4b90 MAMech::LoadSkinIni: the model's directory's skins.ini, when
// there is one. In [skins], each `skin = "name", "suffix", "file", "part"`
// line until the first whose name is the 'Mech's skin (any case); the model
// path becomes the model's directory + the file's name + the suffix + the
// file's extension when that file exists, and the suffix and the part are
// kept for the limbs (+0x9b8, +0x9c4). Without a match (or the file),
// [global]'s `default = "file"` makes the model path the directory + file.
void MAMech::loadSkinIni() {
    const fmt::SplitPath model = fmt::splitPath(m_modelPath); // MA 0x000285f0
    const std::string modelDir = model.drive + model.dir;     // Path::Split's directory
    const std::string iniPath = modelDir + "skins.ini";       // MA 0x002fdb94
    if (!fileExists(iniPath))
        return;
    fmt::IniFile ini; // MA 0x001feeb0
    loadIni(ini, iniPath);
    if (!ini.findSection("[skins]"))
        return;
    bool matched = false;
    for (auto value = ini.findKey("skin"); value; value = ini.nextKey(std::string_view("skin"))) {
        std::string name, suffix, file, part;
        if (fmt::scan(*value, " \"%[^\"]\", \"%[^\"]\", \"%[^\"]\", \"%[^\"]\"", &name, &suffix, &file,
                      &part) != 4 ||
            strcasecmp(name.c_str(), m_skin.c_str()) != 0) // MA 0x001d09b2 _stricmp
            continue;
        const fmt::SplitPath f = fmt::splitPath(file);
        const std::string path = modelDir + f.name + suffix + f.ext;
        if (fileExists(path)) {
            m_modelPath = path;
            m_skinDir = suffix;
            m_modelDir = part;
            matched = true;
        }
        break;
    }
    if (matched)
        return;
    if (!ini.findSection("[global]"))
        return;
    if (auto value = ini.findKey("default")) {
        std::string file;
        if (fmt::scan(*value, " \"%[^\"]\"", &file) == 1)
            m_modelPath = modelDir + file;
    }
}

// MA 0x000f5f30 (named maybe__STL__template_fn_f5f30): in the limb's model
// path, the last "\part\" (the part LoadSkinIni kept) becomes "\part" +
// the skin's suffix + "\". Nothing without a match.
void MAMech::applySkinToLimb(MoeEntity* limb) const {
    MACorporal* corporal = asCorporal(limb);
    if (corporal == nullptr)
        return;
    const std::string path = corporal->modelPath();
    const std::string pattern = "\\" + m_modelDir + "\\";
    // The last match; the search resumes at each match's closing '\'.
    std::size_t last = std::string::npos;
    for (std::size_t at = path.find(pattern); at != std::string::npos;
         at = path.find(pattern, at + pattern.size() - 1))
        last = at + pattern.size() - 1;
    if (last == std::string::npos)
        return;
    corporal->setModelPath(path.substr(0, last) + m_skinDir + "\\" + path.substr(last + 1));
}

} // namespace ma::game
