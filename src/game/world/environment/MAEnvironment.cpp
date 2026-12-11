#include "game/world/environment/MAEnvironment.h"

#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/fx/FxSceneNode.h"
#include "engine/fx/Sequencer.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgMaterialBase.h"
#include "engine/scene/LightNode.h"
#include "engine/scene/SceneMgr.h"
#include "engine/scene/SceneNode.h"
#include "game/audio/ChatterBox.h"
#include "game/entity/MACorporal.h"
#include "game/gui/ComponentColor.h"
#include "game/mission/ResourceCache.h"
#include "game/player/GameOptions.h"
#include "game/player/MAPlayer.h"
#include "game/world/GameRandom.h"
#include "game/world/MAGameState.h"
#include "game/world/World.h"
#include "game/world/sky/MASky.h"
#include "moe/PropertyBag.h"
#include "vfs/FileManager.h"

#include <bit>
#include <format>

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using engine::MoeEntityLibrary;
using engine::SceneNode;
using moe::Variant;
namespace mgfx = engine::mgfx;

namespace {

MAEnvironment* s_environment = nullptr; // 0x00387d00
bool s_rainEffect = false;              // 0x00387d0c
bool s_precipEnabled = false;           // 0x00387d0d
float s_precipIntensity = 0.0f;         // 0x00387d10
bool s_mechDarken = true;               // 0x0034c338 (1 in the executable's data)

// MA 0x002e8518: a colour channel's scale to a byte.
constexpr float kByteScale = 255.0f;
// MA 0x002fb20c, MA 0x002ea128: ApplyShadowSettings' right angle and its
// degrees-to-radians factor.
constexpr float kRightAngle = 90.0f;
constexpr float kDegToRad = 0.017453292f;
// MA 0x002e8dc0: EndLightningFlash's 1 (the new direction points down).
constexpr float kOne = 1.0f;
// MA 0x0034ffd0, MA 0x0034ffe0: the constructor's colours, opaque black and
// opaque mid grey (alpha, red, green, blue).
constexpr EnvColour kBlack{1.0f, 0.0f, 0.0f, 0.0f};
constexpr EnvColour kGrey{1.0f, 0.5f, 0.5f, 0.5f};
// The constructor's shadow colour channels (10 / 255, the float 0x3d20a0a1)
// and shadow alpha (30 / 255, 0x3df0f0f1).
constexpr float kShadowChannel = std::bit_cast<float>(0x3d20a0a1u);
constexpr float kShadowAlpha = std::bit_cast<float>(0x3df0f0f1u);
// The precipitation's place under a camera (SpawnPrecipitation).
constexpr Vec3 kPrecipOffset{0.0f, 15.0f, 20.0f};
const Vec3 kUp{0.0f, 1.0f, 0.0f};

// ftol(channel * 255): one channel as the packing code converts it.
std::uint32_t channelByte(float channel) {
    return static_cast<std::uint32_t>(ftol32(static_cast<X87>(channel) * kByteScale));
}

// The packing of SetAmbientColor, SetDirectionalColor and Update (written
// inline there), of MA 0x000d4ef0 ColorF::ToPackedARGB (Activate) and of the
// property code (the defaults of LoadProperties, SaveProperties): each
// channel ftol(channel * 255), alpha in the top byte. The property code ors
// the alpha shifted by 8 into the red rather than the red into the shifted
// alpha; the result is the same, overlapping bits included.
std::uint32_t packArgb(const EnvColour& c) {
    return ColorF{{c[0], c[1], c[2], c[3]}}.toPacked();
}

// MA 0x0008c8c0 ColorF::FromPackedRGBA
EnvColour unpack(std::uint32_t packed) {
    const ColorF c = ColorF::fromPacked(packed);
    return {c.v[0], c.v[1], c.v[2], c.v[3]};
}

// A string key as the loaders assign it: up to the first NUL.
std::string cString(const Variant& value) {
    std::string s = value.asString();
    const std::size_t nul = s.find('\0');
    if (nul != std::string::npos)
        s.resize(nul);
    return s;
}

// MA 0x00024920 File::Exists on the game's file manager (the original's
// FileManager singleton; OpenMA: the World's default one).
bool fileExists(const std::string& path) {
    const vfs::FileManager* files = World::defaultFileManager();
    return files != nullptr && files->exists(path);
}

std::uint8_t byteOf(std::uint32_t v, int index) {
    return static_cast<std::uint8_t>(v >> (8 * index));
}

std::uint32_t withByte(std::uint32_t v, int index, std::uint8_t b) {
    const std::uint32_t shift = 8u * static_cast<std::uint32_t>(index);
    return (v & ~(0xffu << shift)) | (static_cast<std::uint32_t>(b) << shift);
}

// The four zone keys of each table, in the order the loaders read them.
struct ZoneKey {
    const char* name;
    int zone;
};
constexpr ZoneKey kCoolingKeys[] = {{"CoolingShallow", MAEnvironment::kZoneShallow},
                                    {"CoolingDeep", MAEnvironment::kZoneDeep},
                                    {"CoolingWaterway", MAEnvironment::kZoneWaterway},
                                    {"CoolingLava", MAEnvironment::kZoneLava},
                                    {"CoolingDeepLava", MAEnvironment::kZoneDeepLava}};
constexpr ZoneKey kDamageKeys[] = {{"DamageShallow", MAEnvironment::kZoneShallow},
                                   {"DamageDeep", MAEnvironment::kZoneDeep},
                                   {"DamageWaterway", MAEnvironment::kZoneWaterway},
                                   {"DamageLava", MAEnvironment::kZoneLava},
                                   {"DamageDeepLava", MAEnvironment::kZoneDeepLava}};
constexpr ZoneKey kJumpKeys[] = {{"JumpShallow", MAEnvironment::kZoneShallow},
                                 {"JumpDeep", MAEnvironment::kZoneDeep},
                                 {"JumpWaterway", MAEnvironment::kZoneWaterway},
                                 {"JumpLava", MAEnvironment::kZoneLava},
                                 {"JumpDeepLava", MAEnvironment::kZoneDeepLava}};
constexpr ZoneKey kSpeedKeys[] = {{"SpeedShallow", MAEnvironment::kZoneShallow},
                                  {"SpeedDeep", MAEnvironment::kZoneDeep},
                                  {"SpeedWaterway", MAEnvironment::kZoneWaterway},
                                  {"SpeedLava", MAEnvironment::kZoneLava},
                                  {"SpeedDeepLava", MAEnvironment::kZoneDeepLava}};

} // namespace

// --- EffectWatcher (Class_2fb1c8) ------------------------------------------------------

// MA 0x000d4f40
EffectWatcher::EffectWatcher(SceneNode* node) : m_node(node) {
    m_node->attachObserver(this); // the node's Subject (+0x14), slot 1
}

// MA 0x000d4fb0 (the body), MA 0x000d4f90 (scalar deleting)
EffectWatcher::~EffectWatcher() {
    if (m_node != nullptr) {
        m_node->detachObserver(this); // Subject slot 2
        m_node->detach();             // slot 2
        m_node->destroyTree();        // slot 4
    }
}

// MA 0x0018d840 (slot 1; shared ICF body, unit G11)
bool EffectWatcher::notify(engine::Subject* /*subject*/, std::int32_t event) {
    if (event == static_cast<std::int32_t>(engine::SceneEvent::Destroyed))
        m_node = nullptr;
    return true;
}

// OpenMA
void EffectWatcher::abandon() {
    if (m_node != nullptr)
        m_node->detachObserver(this);
    m_node = nullptr;
}

// --- lifetime ----------------------------------------------------------------------------

// MA 0x000d6e60 MAEnvironment::MAEnvironment. The fields not listed keep the
// initialisers of the header; +0x144 .. +0x14c, +0x180 and +0x18c are not
// written by the original (OpenMA: 0).
MAEnvironment::MAEnvironment() {
    m_directionalRotation.setDirectionUp(Vec3{1.0f, -1.0f, 1.0f}, kUp); // MA 0x001f56e0
    // MA 0x000d6770: the effect deque's map (8 nodes); std::deque here.
    m_flags |= engine::moe_flag::Group | engine::moe_flag::SetLike; // 0x28
    m_directional = kBlack;
    m_ambient = kBlack;
    m_fogColour = kGrey;
    m_lightningColour = 0x00ffffffu; // +0x1cc red, +0x1cb green, +0x1ca blue 0xff; +0x1cd 0
    m_shadowColour = {1.0f, kShadowChannel, kShadowChannel, kShadowChannel};
    m_shadowAlpha = kShadowAlpha;
    for (int i = 0; i < kZoneCount; ++i) {
        m_zoneCooling[i] = 0.0f;
        m_zoneDamage[i] = 0.0f;
        m_zoneJump[i] = 100.0f;
        m_zoneSpeed[i] = 100.0f;
    }
    s_environment = nullptr;
}

// MA 0x000d7160 MAEnvironment::Create
std::unique_ptr<MoeEntity> MAEnvironment::create() {
    return std::make_unique<MAEnvironment>();
}

// MA 0x000d6880, MA 0x000d6aa0 (scalar deleting). The original frees the
// deque's storage but not the handles, which stay observers of their nodes.
// OpenMA: each handle stops observing its node (left in the scene, as in the
// original) and is freed; the global no longer names a destroyed
// environment.
MAEnvironment::~MAEnvironment() {
    for (auto& watcher : m_effects) {
        if (watcher)
            watcher->abandon();
    }
    if (s_environment == this)
        s_environment = nullptr;
}

// MA 0x000d4490 MAEnvironment::GetClassInfo
const moe::ClassInfo* MAEnvironment::classInfo() const {
    static const moe::ClassInfo* info = engine::moeClassInfo("MAEnvironment");
    return info;
}

// MA 0x000d4c90
const char* MAEnvironment::typeName() const {
    return "Game Environment";
}

// MA 0x000d4ee0 MAEnvironment::Get
MAEnvironment* MAEnvironment::get() {
    return s_environment;
}

bool MAEnvironment::rainEffect() {
    return s_rainEffect;
}

bool MAEnvironment::precipEnabledGlobal() {
    return s_precipEnabled;
}

float MAEnvironment::precipIntensityGlobal() {
    return s_precipIntensity;
}

bool MAEnvironment::mechDarken() {
    return s_mechDarken;
}

// OpenMA (see the header).
void MAEnvironment::resetGlobals() {
    s_rainEffect = false;
    s_precipEnabled = false;
    s_precipIntensity = 0.0f;
    s_mechDarken = true;
}

// --- the slots ----------------------------------------------------------------------------

// MA 0x000d7210 MAEnvironment::Validate: MAEntity's, then a parent that is the
// level's root and no second environment beside this one. Outside the
// editor's mode a level with a lightmap needs the renderer's overlay material
// (taken and released again; no message when it is missing); in the editor's
// mode the lightmap file must exist.
bool MAEnvironment::validate(void* context, std::string& error) {
    if (!MAEntity::validate(context, error))
        return false;
    MoeEntity* parentEntity = parent();
    if (parentEntity == nullptr) {
        error = "MAEnvironment needs a parent!";
        return false;
    }
    if (!parentEntity->isKindOf(classId("MARoot"))) {
        error = "MAEnvironment parent must be root of database!";
        return false;
    }
    std::int32_t environments = 0;
    for (MoeEntity* c = parentEntity->child(); c != nullptr; c = c->sibling()) {
        if (c->isKindOf(classId("MAEnvironment")) && ++environments > 1) {
            error = "You can only have one environment per level database!";
            return false;
        }
    }
    if (!MoeEntityLibrary::editorMode()) {
        engine::mgD3DRenderer* renderer = World::get().renderer(); // MA 0x000c6eb0
        if (!m_lightMapName.empty()) {
            // OpenMA: no renderer counts as no overlay material.
            engine::mgMaterialBase* overlay =
                renderer != nullptr ? renderer->overlayMaterial() : nullptr; // slot 46
            if (overlay == nullptr)
                return false;
            overlay->release(); // slot 14
        }
        return true;
    }
    if (!m_lightMapName.empty() && !fileExists(m_lightMapName)) {
        error = std::format("Lightmap '{}' does not exist.  Will not be able to export lightmap info!",
                            m_lightMapName);
        return false;
    }
    return true;
}

// MA 0x000d6be0 MAEnvironment::Update
void MAEnvironment::update(std::uint32_t dtMs) {
    MAEntity::update(dtMs); // MA 0x00103310 (slot 21: RefreshLights)
    engine::SceneMgr* scene = World::get().sceneMgr();
    // Precipitation follows EnableRain: spawned when it turns on, the
    // spawned entity deleted when it turns off (the flag stays set until the
    // entity is found).
    if (!m_enableRain) {
        if (m_precipActive && !MoeEntityLibrary::editorMode() && m_library != nullptr) { // OpenMA: library
            if (MoeEntity* precip = m_library->findByUid(m_precipUid, true)) {
                precip->setPendingDelete(true);
                m_precipActive = false;
            }
        }
    } else if (!m_precipActive) {
        spawnPrecipitation();
    }
    // The fog, every game frame.
    if (scene != nullptr) { // OpenMA: a World without a scene (tests)
        scene->setFogEnable(m_fogOn);
        const std::uint32_t fog = packArgb(m_fogColour);
        scene->setFog(&fog, m_fogStart, m_fogEnd);
    }
    // The lightning, when LightFlash is set (EnableLightning is not read).
    if (m_lightFlash) {
        if (!m_inFlash) {
            if (m_nextFlashMs < engine::gameTimer().gameTimeMs()) // 0x00364608
                startLightningFlash();
        } else if (m_flashEndMs < engine::gameTimer().gameTimeMs()) {
            endLightningFlash();
        }
    }
    // The effects whose node is gone or finished are retired.
    if (m_effects.empty())
        return;
    for (auto it = m_effects.begin(); it != m_effects.end();) {
        EffectWatcher* watcher = it->get();
        if (watcher == nullptr || (watcher->node() != nullptr &&
                                   !mgfx::SceneNode::from(watcher->node())->isFinished())) { // MA 0x0020e510
            ++it;
            continue;
        }
        it->reset(); // slot 0 (deleting)
        it = m_effects.erase(it);
        --m_effectCount;
    }
}

// MA 0x000d5e70 MAEnvironment::Activate
bool MAEnvironment::activate() {
    if (!MAEntity::activate())
        return false;
    engine::SceneMgr* scene = World::get().sceneMgr();
    setAmbientColor(m_ambient);
    // The environment cube map and the lightmap (the overlay texture) on the
    // renderer. OpenMA: without a renderer (tests) both are skipped.
    if (engine::mgD3DRenderer* renderer = World::get().renderer()) { // MA 0x000c6eb0
        if (m_environmentMapName.empty())
            renderer->releaseEnvironmentMap();                                // slot 18
        else if (!renderer->loadEnvironmentMap(m_environmentMapName.c_str())) // slot 17
            return false;
        if (!MoeEntityLibrary::editorMode() && !m_lightMapName.empty() &&
            !renderer->setOverlayTexture(m_lightMapName.c_str())) // slot 44
            return false;
    }
    if (scene != nullptr) {
        scene->setFogEnable(m_fogOn);
        const std::uint32_t fog = packArgb(m_fogColour); // MA 0x000d4ef0 ColorF::ToPackedARGB
        scene->setFog(&fog, m_fogStart, m_fogEnd);
    }
    applyShadowSettings();
    m_precipIntensity = 0.0f;
    s_precipIntensity = 0.0f;
    // The directional light. OpenMA: without a scene (tests) no light is
    // made; one the scene's factory could not make is skipped.
    if (scene != nullptr) {
        SceneNode* light = nullptr;
        scene->createDirectionalLight(&light); // MA 0x0004b650
        m_directionalLight = static_cast<engine::LightNode*>(light);
        if (m_directionalLight != nullptr) {
            m_directionalLight->setRotation(m_directionalRotation); // slot 13
            setDirectionalColor(m_directional);
            m_directionalLight->setOn(m_directionalLightOn); // slot 48
            scene->addToScene(m_directionalLight, 1, true);  // MA 0x0004b670
        }
    }
    // The level's sky: the first child of the root that is an MASky (MASky2
    // is not one).
    if (m_library != nullptr) {
        if (MoeEntity* root = m_library->root()) {
            for (MoeEntity* c = root->child(); c != nullptr; c = c->sibling()) {
                if (c->isKindOf(classId("MASky"))) {
                    m_skyUid = c->uid();
                    break;
                }
            }
        }
    }
    // The lightning's light: pointing down and forward, the lightning colour,
    // off.
    if (scene != nullptr) {
        SceneNode* light = nullptr;
        scene->createDirectionalLight(&light);
        m_lightningLight = static_cast<engine::LightNode*>(light);
        if (m_lightningLight != nullptr) {
            Transform rotation;
            rotation.setIdentityEuler(); // MA 0x001f56a0
            rotation.setDirectionUp(Vec3{0.0f, -1.0f, 0.7f}, kUp);
            m_lightningLight->setRotation(rotation);        // slot 13
            m_lightningLight->setColor(&m_lightningColour); // slot 50
            m_lightningLight->setOn(false);                 // slot 48
            scene->addToScene(m_lightningLight, 1, true);
        }
    }
    MAGameState::get().setCameraRadius(m_aiRange); // MA 0x000cbff0, +0x04
    s_environment = this;
    return true;
}

// MA 0x000d44a0 MAEnvironment::Deactivate: while the level's scene is up the
// fog goes off and both lights are destroyed; the environment cube map is
// released; then MAEntity's (MoeEntity's no-op, MA 0x00070d20).
void MAEnvironment::onRemove() {
    if (engine::SceneMgr* scene = World::get().sceneMgr();
        scene != nullptr && World::get().levelSceneBegun()) {
        scene->setFogEnable(false);
        if (m_lightningLight != nullptr) {
            m_lightningLight->destroyTree(); // slot 4
            m_lightningLight = nullptr;
        }
        if (m_directionalLight != nullptr) {
            m_directionalLight->destroyTree();
            m_directionalLight = nullptr;
        }
    }
    if (engine::mgD3DRenderer* renderer = World::get().renderer())
        renderer->releaseEnvironmentMap(); // slot 18
    MAEntity::onRemove();
}

// MA 0x000d5bd0: with a precipitation template, a copy of it (scene nodes and
// loadouts, not activated) must be an MAPrecipitation; it is pre-activated to
// load what it needs and destroyed, and the answer is the pre-activation's.
// A copy of another class is left as it is (not destroyed).
bool MAEnvironment::preActivate() {
    if (m_precipEffectId == 0)
        return true;
    if (m_library == nullptr) // OpenMA
        return false;
    MoeEntity* spawned = World::get().spawnTemplate(m_library, m_precipEffectId, true, true, false);
    if (spawned == nullptr || !spawned->isKindOf(classId("MAPrecipitation")))
        return false;
    const bool ok = m_library->preActivateTree(*spawned); // MA 0x0006be30
    m_library->destroyEntityTree(*spawned);               // MA 0x0006c840
    return ok;
}

// MA 0x000d7f40 MAEnvironment::CopyFrom: the colours, the directional light
// (rotation, on), the environment map's name, the fog, the shadow settings,
// EnableRain, EnableLightning, the precipitation template, the sound
// resource, the lightning's settings and colour and AIRange; with
// keepIdentity also the four zone tables; then MAEntity's. Not copied: the
// lightmap's name, the wind, IsNightTime.
void MAEnvironment::copyFrom(const MoeEntity& src, bool keepIdentity) {
    // The original asks IsKindOf(MAEnvironment) of the source and ignores the
    // answer. OpenMA: the fields are copied only from an MAEnvironment.
    if (src.isKindOf(classId("MAEnvironment"))) {
        const auto& s = static_cast<const MAEnvironment&>(src);
        m_ambient = s.m_ambient;
        m_directional = s.m_directional;
        // The rotation's flags and parameters, and its cached matrix when it
        // is not dirty (a dirty one is rebuilt from the parameters).
        if (&m_directionalRotation != &s.m_directionalRotation)
            m_directionalRotation = s.m_directionalRotation;
        if (&m_environmentMapName != &s.m_environmentMapName)
            m_environmentMapName = s.m_environmentMapName;
        m_directionalLightOn = s.m_directionalLightOn;
        m_fogColour = s.m_fogColour;
        m_fogOn = s.m_fogOn;
        m_fogStart = s.m_fogStart;
        m_fogEnd = s.m_fogEnd;
        m_enableShadows = s.m_enableShadows;
        m_maxShadowType = s.m_maxShadowType;
        m_blinnDistance = s.m_blinnDistance;
        m_noShadowDistance = s.m_noShadowDistance;
        m_shadowColour = s.m_shadowColour;
        m_shadowAlpha = s.m_shadowAlpha;
        m_maxShadowAngle = s.m_maxShadowAngle;
        m_enableRain = s.m_enableRain;
        m_enableLightning = s.m_enableLightning;
        m_precipEffectId = s.m_precipEffectId;
        if (&m_soundResource != &s.m_soundResource)
            m_soundResource = s.m_soundResource;
        m_maxFlashes = s.m_maxFlashes;
        m_flashTimeMax = s.m_flashTimeMax;
        m_flashTimeMin = s.m_flashTimeMin;
        m_instanceTimeMin = s.m_instanceTimeMin;
        m_instanceTimeMax = s.m_instanceTimeMax;
        m_skyFlash = s.m_skyFlash;
        m_lightFlash = s.m_lightFlash;
        m_lightningColour = s.m_lightningColour; // the four bytes +0x1ca .. +0x1cd
        m_aiRange = s.m_aiRange;
        if (keepIdentity) {
            for (int i = 0; i < kZoneCount; ++i) {
                m_zoneCooling[i] = s.m_zoneCooling[i];
                m_zoneDamage[i] = s.m_zoneDamage[i];
                m_zoneSpeed[i] = s.m_zoneSpeed[i];
                m_zoneJump[i] = s.m_zoneJump[i];
            }
        }
    }
    MAEntity::copyFrom(src, keepIdentity);
}

// MA 0x000d62f0 MAEnvironment::RefreshLights (every game frame through
// MAEntity::Update): the directional light's rotation, colour and switch,
// then the ambient colour.
bool MAEnvironment::syncModelToBody(std::uint32_t /*dtMs*/) {
    if (m_directionalLight != nullptr) {
        m_directionalLight->setRotation(m_directionalRotation); // slot 13
        setDirectionalColor(m_directional);
        m_directionalLight->setOn(m_directionalLightOn); // slot 48
    }
    setAmbientColor(m_ambient);
    return true;
}

// MA 0x000d4ca0
void MAEnvironment::slot22(std::uint32_t /*unused*/) {
    (void)World::get().sceneMgr();
}

// --- fog, light, precipitation ------------------------------------------------------------

// MA 0x000d4cc0 MAEnvironment::SetFog
void MAEnvironment::setFog(bool on, const EnvColour& colour, float start, float end) {
    m_fogOn = on;
    m_fogColour = colour;
    m_fogStart = start;
    m_fogEnd = end;
}

// MA 0x000d4d10 MAEnvironment::GetFog
void MAEnvironment::getFog(bool* on, EnvColour* colour, float* start, float* end) const {
    *on = m_fogOn;
    *colour = m_fogColour;
    *start = m_fogStart;
    *end = m_fogEnd;
}

// MA 0x000d4d60 MAEnvironment::SetSkyFog
void MAEnvironment::setSkyFog(bool on, const EnvColour& colour, float start, float end) {
    if (m_library == nullptr) // OpenMA
        return;
    if (MoeEntity* sky = m_library->findByUid(m_skyUid, true))
        static_cast<MASky*>(sky)->setFog(on, colour, start, end); // MA 0x0012e2f0
}

// MA 0x000d4db0 MAEnvironment::GetSkyFog
void MAEnvironment::getSkyFog(bool* on, EnvColour* colour, float* start, float* end) const {
    if (m_library == nullptr) // OpenMA
        return;
    if (MoeEntity* sky = m_library->findByUid(m_skyUid, true))
        static_cast<MASky*>(sky)->getFog(on, colour->data(), start, end); // MA 0x0012dda0
}

// MA 0x000d5c40 MAEnvironment::SetAmbientColor
void MAEnvironment::setAmbientColor(const EnvColour& colour) {
    m_ambient = colour;
    engine::SceneMgr* scene = World::get().sceneMgr();
    const std::uint32_t packed = packArgb(m_ambient);
    if (scene != nullptr)                    // OpenMA
        scene->setGlobalLightColor(&packed); // MA 0x0004b750
}

// MA 0x000d5cf0 MAEnvironment::SetDirectionalColor
void MAEnvironment::setDirectionalColor(const EnvColour& colour) {
    m_directional = colour;
    const std::uint32_t packed = packArgb(m_directional);
    if (m_directionalLight != nullptr)         // OpenMA: the original calls through it unchecked
        m_directionalLight->setColor(&packed); // slot 50
}

// MA 0x000d4e30 MAEnvironment::SetPrecipIntensity
void MAEnvironment::setPrecipIntensity(float intensity) {
    m_precipIntensity = intensity;
    s_precipIntensity = intensity;
}

// MA 0x000d4e60 MAEnvironment::SetPrecipEnabled
void MAEnvironment::setPrecipEnabled(bool on) {
    m_enableRain = on;
    s_precipEnabled = on;
}

// MA 0x000d4eb0 MAEnvironment::GetWind
void MAEnvironment::getWind(Vec3* direction, float* speed) const {
    *direction = m_windDirection;
    *speed = m_windSpeed;
}

// MA 0x000d5a60 MAEnvironment::ApplyShadowSettings: the shadow mode of
// EnvironmentMaxShadowType; projected shadows (modes 2 and 3) unless the game
// is a multiplayer one, the answer kept in EnableShadows; the scene renderer
// gets them, the distances, the colour (blue, green, red from ShadowColor,
// whose alpha becomes ShadowAlpha first) and the angle (90 - MaxShadowAngle)
// in radians.
void MAEnvironment::applyShadowSettings() {
    const std::int32_t mode = shadowModeOf(m_maxShadowType); // MA 0x00103350
    bool enabled = mode >= 2 && mode <= 3;
    if (GameOptions::get().isMultiplayer()) // MA 0x000e5620, +0x84
        enabled = false;
    m_enableShadows = enabled;
    engine::SceneMgr* scene = World::get().sceneMgr();
    if (scene != nullptr) { // OpenMA
        scene->setShadowsEnabled(enabled);
        scene->setShadowMode(mode, false);
        scene->setShadowDistances(m_blinnDistance, m_noShadowDistance);
    }
    m_shadowColour[0] = m_shadowAlpha;
    const std::uint8_t colour[4] = {
        static_cast<std::uint8_t>(channelByte(m_shadowColour[3])),
        static_cast<std::uint8_t>(channelByte(m_shadowColour[2])),
        static_cast<std::uint8_t>(channelByte(m_shadowColour[1])),
        static_cast<std::uint8_t>(channelByte(m_shadowAlpha)),
    };
    const float angle = static_cast<float>((static_cast<X87>(kRightAngle) - m_maxShadowAngle) * kDegToRad);
    if (scene != nullptr) {
        scene->setShadowColor(colour);
        scene->setShadowAngle(angle);
    }
}

// MA 0x000d5da0
bool MAEnvironment::updateExecutingCB(MoeEntity& entity, std::uint32_t dtMs) {
    if (entity.hasFlag(engine::moe_flag::ExecuteEnabled))
        entity.update(dtMs); // slot 7
    return true;
}

// MA 0x000d5dc0 MAEnvironment::SpawnPrecipitation: outside the editor's mode,
// the precipitation template spawned (scene nodes, no loadouts, activated);
// an MAPrecipitation is made this environment's last child, kept by UID,
// placed at (0, 15, 20) for the cameras, and the precipitation turned on at
// full intensity (both globals too); then every executing entity of its
// tree is updated once with 0 ms.
void MAEnvironment::spawnPrecipitation() {
    if (MoeEntityLibrary::editorMode())
        return;
    if (m_library == nullptr) // OpenMA
        return;
    MoeEntity* spawned = World::get().spawnTemplate(m_library, m_precipEffectId, true, false, true);
    if (spawned == nullptr || !spawned->isKindOf(classId("MAPrecipitation")))
        return;
    spawned->attachTo(this, true); // MA 0x00070bc0
    m_precipUid = spawned->uid();
    m_precipOffset = kPrecipOffset;
    m_precipActive = true;
    m_precipIntensity = 1.0f;
    s_precipIntensity = 1.0f;
    s_precipEnabled = true;
    engine::traversePreOrder(*spawned, [](MoeEntity& e) { return updateExecutingCB(e, 0); }); // MA 0x0006d920
}

// MA 0x000d6280
void MAEnvironment::attachPrecipitationToCamera(SceneNode* cameraNode) {
    if (m_library == nullptr) // OpenMA
        return;
    MoeEntity* precip = m_library->findByUid(m_precipUid, true);
    // The precipitation's model (MACorporal +0xa8). OpenMA: an entity that is
    // no MACorporal has none.
    MACorporal* corporal = asCorporal(precip);
    SceneNode* node = corporal != nullptr ? corporal->sceneNode() : nullptr;
    if (node == nullptr)
        return;
    node->setPosition(m_precipOffset); // slot 12
    if (cameraNode == nullptr)         // OpenMA
        return;
    cameraNode->addChild(node);          // slot 1
    cameraNode->updateTransforms(false); // slot 29
    if (PlayerList::countLocal() > 1)    // MA 0x000d2ec0
        updateEffectsBelow(cameraNode);
}

// MA 0x000d5b70
void MAEnvironment::updateEffectsBelow(SceneNode* node) {
    if (node->type() == engine::SceneNodeType::FxNode) {
        if (mgfx::Sequencer* sequencer = mgfx::SceneNode::from(node)->sequencer())
            sequencer->update(); // MA 0x0005ee60
    }
    engine::ChildIterator it{};
    node->childBegin(it, engine::kActiveChildren); // slot 17
    for (SceneNode* child = node->childNext(it, engine::kActiveChildren); child != nullptr;
         child = node->childNext(it, engine::kActiveChildren)) // slot 18
        updateEffectsBelow(child);
}

// MA 0x000d6ac0
void MAEnvironment::spawnBuildingFire(std::string_view path, const Vec3& local, SceneNode* node) {
    if (node == nullptr)
        return;
    if (m_effectCount > kMaxEffects && !m_effects.empty() && m_effects.front() != nullptr) {
        EffectWatcher* oldest = m_effects.front().get();
        if (oldest->node() != nullptr)
            mgfx::SceneNode::from(oldest->node())->setEmissionRate(0.0f); // MA 0x0020e440
        m_effects.front().reset();                                        // slot 0 (deleting)
        m_effects.pop_front();                                            // MA 0x00045f10
        --m_effectCount;
    }
    ResourceCache* cache = World::get().resourceCache();
    SceneNode* effect = cache != nullptr ? cache->instantiateEffect(path) : nullptr; // MA 0x000fc680
    if (effect == nullptr)
        return;
    node->addChild(effect);                 // slot 1
    effect->setPosition(local);             // slot 12
    mgfx::SceneNode::from(effect)->start(); // MA 0x0020e340
    m_effects.push_back(std::make_unique<EffectWatcher>(effect));
    ++m_effectCount;
}

// --- lightning ----------------------------------------------------------------------------

// MA 0x000d58e0 MAEnvironment::StartLightningFlash: the flash lasts 200-250
// ms when it is the burst's second (MaxFlashes - 1 left), else 40-80 ms; a
// random 0/1 is kept (no reader); the lightning light goes on; the sky's fog
// colour is saved and replaced by the lightning colour (SkyFlash is not
// consulted); on the burst's last flash (none left) the thunder plays at
// player 0's vehicle, offset by two draws in -100..100 (the second on x,
// the first on z).
void MAEnvironment::startLightningFlash() {
    GameRandom& rng = GameRandom::get(); // MA 0x000c74a0
    const std::uint32_t now = engine::gameTimer().gameTimeMs();
    const std::int32_t duration = m_flashesRemaining == m_maxFlashes - 1
                                      ? rng.randRange(200, 250)
                                      : rng.randRange(40, 80); // MA 0x001f70b0
    m_flashEndMs = static_cast<std::uint32_t>(duration) + now;
    m_flashRandom = rng.randRange(0, 1);
    if (m_lightningLight != nullptr)   // OpenMA: no light without a scene
        m_lightningLight->setOn(true); // slot 48
    m_inFlash = true;
    if (m_library != nullptr) { // OpenMA
        if (MoeEntity* sky = m_library->findByUid(m_skyUid, true)) {
            m_savedSkyFogColour =
                std::bit_cast<std::uint32_t>(static_cast<MASky*>(sky)->fogColorPacked()); // MA 0x0012e200
            static_cast<MASky*>(sky)->setFogColorPacked(m_lightningColour);               // MA 0x0012e290
        }
    }
    if (m_flashesRemaining != 0)
        return;
    MoeEntity* player = m_library != nullptr ? m_library->findByUid(PlayerList::playerUid(0), true) : nullptr;
    MAPlayer* asPlayer = asMAPlayer(player);
    MACorporal* vehicle = asPlayer != nullptr ? asCorporal(asPlayer->vehicle()) : nullptr; // MA 0x000d2880
    const float first = static_cast<float>(rng.randFloatRange(-100.0f, 100.0f));           // MA 0x001f7110
    const float second = static_cast<float>(rng.randFloatRange(-100.0f, 100.0f));
    // OpenMA: without a player's vehicle (the original reads through null)
    // the thunder is skipped; the draws are made all the same.
    if (vehicle == nullptr)
        return;
    const Vec3 at = vehicle->position(); // MA 0x000e7700
    const Vec3 position{static_cast<float>(static_cast<X87>(second) + at.x), at.y,
                        static_cast<float>(static_cast<X87>(first) + at.z)};
    if (ChatterBox* chatter = ChatterBox::get())                // MA 0x000d2220
        chatter->playEventAt("Env_Lightning", position, false); // MA 0x000d20d0
}

// MA 0x000d60c0 MAEnvironment::EndLightningFlash: the lightning light goes
// off, the ambient colour is applied again and the sky's fog colour restored.
// After the burst's last flash the next burst waits FlashTimeMin to
// FlashTimeMax ms with MaxFlashes flashes, and the light gets a new direction
// (c, b - 1, a) from three draws a in -1..1, b in -0.1..0.1, c in -1..1;
// otherwise the next flash waits InstanceTimeMax to InstanceTimeMin ms after
// the burst's first flash and 10 to InstanceTimeMin ms after the others, the
// light takes the lightning colour and one flash fewer is left.
void MAEnvironment::endLightningFlash() {
    GameRandom& rng = GameRandom::get(); // MA 0x000c74a0
    if (m_lightningLight != nullptr)
        m_lightningLight->setOn(false); // slot 48
    setAmbientColor(m_ambient);
    if (m_library != nullptr) {
        if (MoeEntity* sky = m_library->findByUid(m_skyUid, true))
            static_cast<MASky*>(sky)->setFogColorPacked(m_savedSkyFogColour); // MA 0x0012e290
    }
    const std::uint32_t now = engine::gameTimer().gameTimeMs();
    if (m_flashesRemaining == 0) {
        const std::int32_t wait = rng.randRange(static_cast<std::int32_t>(m_flashTimeMin),
                                                static_cast<std::int32_t>(m_flashTimeMax));
        m_flashesRemaining = m_maxFlashes;
        m_nextFlashMs = static_cast<std::uint32_t>(wait) + now;
        Transform rotation;
        rotation.setIdentityEuler(); // MA 0x001f56a0
        const float a = static_cast<float>(rng.randFloatRange(-1.0f, 1.0f));
        const float b = static_cast<float>(rng.randFloatRange(-0.1f, 0.1f) - kOne);
        const float c = static_cast<float>(rng.randFloatRange(-1.0f, 1.0f));
        rotation.setDirectionUp(Vec3{c, b, a}, kUp); // MA 0x001f55a0
        if (m_lightningLight != nullptr)
            m_lightningLight->setRotation(rotation); // slot 13
        m_inFlash = false;
        return;
    }
    const std::int32_t wait = m_flashesRemaining == m_maxFlashes
                                  ? rng.randRange(static_cast<std::int32_t>(m_instanceTimeMax),
                                                  static_cast<std::int32_t>(m_instanceTimeMin))
                                  : rng.randRange(10, static_cast<std::int32_t>(m_instanceTimeMin));
    m_nextFlashMs = static_cast<std::uint32_t>(wait) + now;
    if (m_lightningLight != nullptr)
        m_lightningLight->setColor(&m_lightningColour); // slot 50
    --m_flashesRemaining;
    m_inFlash = false;
}

// --- properties ---------------------------------------------------------------------------

// MA 0x000d8350 MAEnvironment::SaveProperties
bool MAEnvironment::saveProperties(moe::PropertyBag& bag) {
    bag.set("LightAmbientColor", Variant::makeUInt32(packArgb(m_ambient)));
    bag.set("DirectionalLightOn", Variant::makeUInt32(m_directionalLightOn ? 1u : 0u));
    bag.set("DirectionalLightColor", Variant::makeUInt32(packArgb(m_directional)));
    Vec3 direction{};
    Vec3 up{};
    m_directionalRotation.getDirectionUp(&direction, &up); // MA 0x001f57d0
    bag.set("DirectionalLightDirection", Variant::makeVec3(direction));
    bag.set("EnvironmentMapName", Variant::makeString(m_environmentMapName));
    bag.set("LightMapName", Variant::makeString(m_lightMapName));
    bag.set("FogColor", Variant::makeUInt32(packArgb(m_fogColour)));
    bag.set("FogOn", Variant::makeInt32(m_fogOn ? 1 : 0));
    bag.set("FogStart", Variant::makeFloat(m_fogStart));
    bag.set("FogEnd", Variant::makeFloat(m_fogEnd));
    bag.set("EnableShadows", Variant::makeInt32(m_enableShadows ? 1 : 0));
    bag.set("EnvironmentMaxShadowType", Variant::makeInt32(m_maxShadowType));
    bag.set("BlinnDistance", Variant::makeFloat(m_blinnDistance));
    bag.set("NoShadowDistance", Variant::makeFloat(m_noShadowDistance));
    bag.set("ShadowColor", Variant::makeUInt32(packArgb(m_shadowColour)));
    bag.set("ShadowAlpha", Variant::makeFloat(m_shadowAlpha));
    bag.set("MaxShadowAngle", Variant::makeFloat(m_maxShadowAngle));
    bag.set("EnableMechDarken", Variant::makeInt32(s_mechDarken ? 1 : 0));
    bag.set("EnableRain", Variant::makeInt32(m_enableRain ? 1 : 0));
    bag.set("EnableLightning", Variant::makeInt32(m_enableLightning ? 1 : 0));
    bag.set("PrecipEffectID", Variant::makeUInt32(m_precipEffectId));
    bag.set("SoundResource", Variant::makeString(m_soundResource));
    bag.set("MaxFlashes", Variant::makeUInt32(m_maxFlashes));
    bag.set("FlashTimeMax", Variant::makeUInt32(m_flashTimeMax));
    bag.set("FlashTimeMin", Variant::makeUInt32(m_flashTimeMin));
    bag.set("InstanceTimeMin", Variant::makeUInt32(m_instanceTimeMin));
    bag.set("InstanceTimeMax", Variant::makeUInt32(m_instanceTimeMax));
    bag.set("SkyFlash", Variant::makeInt32(m_skyFlash ? 1 : 0));
    bag.set("LightFlash", Variant::makeInt32(m_lightFlash ? 1 : 0));
    bag.set("LightningColorRed", Variant::makeUInt8(byteOf(m_lightningColour, 2)));
    bag.set("LightningColorGreen", Variant::makeUInt8(byteOf(m_lightningColour, 1)));
    bag.set("LightningColorBlue", Variant::makeUInt8(byteOf(m_lightningColour, 0)));
    bag.set("WindDirection", Variant::makeVec3(m_windDirection));
    bag.set("WindSpeed", Variant::makeFloat(m_windSpeed));
    bag.set("IsNightTime", Variant::makeInt32(m_isNightTime ? 1 : 0));
    bag.set("RainEffect", Variant::makeInt32(s_rainEffect ? 1 : 0));
    bag.set("AIRange", Variant::makeFloat(m_aiRange));
    for (const ZoneKey& k : kCoolingKeys)
        bag.set(k.name, Variant::makeFloat(m_zoneCooling[k.zone]));
    for (const ZoneKey& k : kDamageKeys)
        bag.set(k.name, Variant::makeFloat(m_zoneDamage[k.zone]));
    for (const ZoneKey& k : kJumpKeys)
        bag.set(k.name, Variant::makeFloat(m_zoneJump[k.zone]));
    for (const ZoneKey& k : kSpeedKeys)
        bag.set(k.name, Variant::makeFloat(m_zoneSpeed[k.zone]));
    return MAEntity::saveProperties(bag); // MA 0x00103ae0
}

// MA 0x000da690 MAEnvironment::LoadProperties: each key with the current
// value as its default, except DirectionalLightDirection (default (1, -1, 1),
// so the rotation is always rebuilt) and the two map names (default "").
// Colours are packed integers (unpacked by ColorF::FromPackedRGBA, MA
// 0x0008c8c0). A level with EnableShadows but shadow type 0 gets type 2.
bool MAEnvironment::loadProperties(const moe::PropertyBag& bag) {
    m_ambient = unpack(bag.get("LightAmbientColor", Variant::makeUInt32(packArgb(m_ambient))).asUInt32());
    m_directional =
        unpack(bag.get("DirectionalLightColor", Variant::makeUInt32(packArgb(m_directional))).asUInt32());
    m_directionalLightOn =
        bag.get("DirectionalLightOn", Variant::makeUInt32(m_directionalLightOn ? 1u : 0u)).asUInt32() != 0;
    const Vec3 direction =
        bag.get("DirectionalLightDirection", Variant::makeVec3(Vec3{1.0f, -1.0f, 1.0f})).asVec3();
    m_directionalRotation.setDirectionUp(direction, kUp); // MA 0x001f55a0
    m_environmentMapName = cString(bag.get("EnvironmentMapName", Variant::makeString("")));
    m_lightMapName = cString(bag.get("LightMapName", Variant::makeString("")));
    m_fogStart = bag.get("FogStart", Variant::makeFloat(m_fogStart)).asFloat();
    m_fogEnd = bag.get("FogEnd", Variant::makeFloat(m_fogEnd)).asFloat();
    m_fogColour = unpack(bag.get("FogColor", Variant::makeUInt32(packArgb(m_fogColour))).asUInt32());
    m_fogOn = bag.get("FogOn", Variant::makeInt32(m_fogOn ? 1 : 0)).asInt32() != 0;
    m_enableShadows = bag.get("EnableShadows", Variant::makeInt32(m_enableShadows ? 1 : 0)).asInt32() != 0;
    m_maxShadowType = bag.get("EnvironmentMaxShadowType", Variant::makeInt32(m_maxShadowType)).asInt32();
    m_blinnDistance = bag.get("BlinnDistance", Variant::makeFloat(m_blinnDistance)).asFloat();
    m_noShadowDistance = bag.get("NoShadowDistance", Variant::makeFloat(m_noShadowDistance)).asFloat();
    m_shadowColour = unpack(bag.get("ShadowColor", Variant::makeUInt32(packArgb(m_shadowColour))).asUInt32());
    m_shadowAlpha = bag.get("ShadowAlpha", Variant::makeFloat(m_shadowAlpha)).asFloat();
    m_maxShadowAngle = bag.get("MaxShadowAngle", Variant::makeFloat(m_maxShadowAngle)).asFloat();
    s_mechDarken = bag.get("EnableMechDarken", Variant::makeInt32(s_mechDarken ? 1 : 0)).asInt32() != 0;
    if (m_enableShadows && m_maxShadowType == 0)
        m_maxShadowType = 2;
    m_enableRain = bag.get("EnableRain", Variant::makeInt32(m_enableRain ? 1 : 0)).asInt32() != 0;
    m_enableLightning =
        bag.get("EnableLightning", Variant::makeInt32(m_enableLightning ? 1 : 0)).asInt32() != 0;
    m_precipEffectId = bag.get("PrecipEffectID", Variant::makeUInt32(m_precipEffectId)).asUInt32();
    m_soundResource = cString(bag.get("SoundResource", Variant::makeString(m_soundResource)));
    m_maxFlashes = bag.get("MaxFlashes", Variant::makeUInt32(m_maxFlashes)).asUInt32();
    m_flashTimeMax = bag.get("FlashTimeMax", Variant::makeUInt32(m_flashTimeMax)).asUInt32();
    m_flashTimeMin = bag.get("FlashTimeMin", Variant::makeUInt32(m_flashTimeMin)).asUInt32();
    m_instanceTimeMin = bag.get("InstanceTimeMin", Variant::makeUInt32(m_instanceTimeMin)).asUInt32();
    m_instanceTimeMax = bag.get("InstanceTimeMax", Variant::makeUInt32(m_instanceTimeMax)).asUInt32();
    m_skyFlash = bag.get("SkyFlash", Variant::makeInt32(m_skyFlash ? 1 : 0)).asInt32() != 0;
    m_lightFlash = bag.get("LightFlash", Variant::makeInt32(m_lightFlash ? 1 : 0)).asInt32() != 0;
    m_lightningColour =
        withByte(m_lightningColour, 2,
                 bag.get("LightningColorRed", Variant::makeUInt8(byteOf(m_lightningColour, 2))).asUInt8());
    m_lightningColour =
        withByte(m_lightningColour, 1,
                 bag.get("LightningColorGreen", Variant::makeUInt8(byteOf(m_lightningColour, 1))).asUInt8());
    m_lightningColour =
        withByte(m_lightningColour, 0,
                 bag.get("LightningColorBlue", Variant::makeUInt8(byteOf(m_lightningColour, 0))).asUInt8());
    m_windDirection = bag.get("WindDirection", Variant::makeVec3(m_windDirection)).asVec3();
    m_windSpeed = bag.get("WindSpeed", Variant::makeFloat(m_windSpeed)).asFloat();
    m_isNightTime = bag.get("IsNightTime", Variant::makeInt32(m_isNightTime ? 1 : 0)).asInt32() != 0;
    s_rainEffect = bag.get("RainEffect", Variant::makeInt32(s_rainEffect ? 1 : 0)).asInt32() != 0;
    m_aiRange = bag.get("AIRange", Variant::makeFloat(m_aiRange)).asFloat();
    for (const ZoneKey& k : kCoolingKeys)
        m_zoneCooling[k.zone] = bag.get(k.name, Variant::makeFloat(m_zoneCooling[k.zone])).asFloat();
    for (const ZoneKey& k : kDamageKeys)
        m_zoneDamage[k.zone] = bag.get(k.name, Variant::makeFloat(m_zoneDamage[k.zone])).asFloat();
    for (const ZoneKey& k : kJumpKeys)
        m_zoneJump[k.zone] = bag.get(k.name, Variant::makeFloat(m_zoneJump[k.zone])).asFloat();
    for (const ZoneKey& k : kSpeedKeys)
        m_zoneSpeed[k.zone] = bag.get(k.name, Variant::makeFloat(m_zoneSpeed[k.zone])).asFloat();
    return MAEntity::loadProperties(bag); // MA 0x00103ff0
}

} // namespace ma::game
