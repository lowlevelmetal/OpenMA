#pragma once

// MAEnvironment, the level's weather and lighting (MoeClassInfo 0x0034bd60,
// 0x2e0 bytes, primary vtable 0x002fb220 with 24 slots, property interface
// 0x002fb218 at +0x20, message receiver 0x002fb210 at +0x24; unit G18,
// local/re/maps/world.md 6). One per level, a child of the level's root: the
// ambient and directional light, the fog (set on the renderer every game
// frame), the shadow settings, the environment cube map and the lightmap,
// precipitation (an MAPrecipitation template spawned as a child, which the
// cameras carry along), the lightning state machine (a burst of flashes of a
// second directional light, the sky's fog colour switched and a thunder
// event), the burning-building effects and the terrain zones' heat, damage,
// jump and speed tables.
//
// Slots it keeps: 0 (MoeEntity's SetExecuteEnabled), 3 MA 0x0012db10 (E15's
// "true" copy), 5, 6, 12 MoeEntity's, 8, 13, 19 the no-ops, 15 MoeEntity's
// SetVisible, 23 MAEntity's TakeDamage; the receiver's slot 0 MA 0x00120500
// (unit G13: MoeEntity's HandleMessage) and slot 1 MoeEntity's. Slots 16-18
// (MA 0x000d4520 DeclareAttributes, 0x000d73d0 SetAttribute, 0x000d5020
// GetAttribute) are the editor's and not ported.
//
// Colours are four floats in the order alpha, red, green, blue (the
// original's ColorF, MA 0x0008c8c0 / 0x000d4ef0 in game/gui/ComponentColor.h);
// the renderer and the lights take them packed into a D3DCOLOR
// (0xAARRGGBB, bytes B, G, R, A in memory).

#include "core/Math.h"
#include "core/Transform.h"
#include "engine/scene/Subject.h"
#include "game/entity/MAEntity.h"

#include <array>
#include <cstdint>
#include <deque>
#include <memory>
#include <string>
#include <string_view>

namespace ma::engine {
class LightNode;
class SceneNode;
} // namespace ma::engine

namespace ma::game {

// A colour as the environment keeps it: alpha, red, green, blue (0..1).
using EnvColour = std::array<float, 4>;

// Class_2fb1c8 (vtable 0x002fb1c8, 2 slots, 8 bytes; constructor MA
// 0x000d4f40): the handle MAEnvironment::SpawnBuildingFire keeps of an effect
// it started. It observes the effect's scene node, forgets it when the node is
// destroyed, and removes the effect when it is deleted itself.
class EffectWatcher final : public engine::SceneObserver {
public:
    // MA 0x000d4f40 (unnamed; OpenMA: EffectWatcher::EffectWatcher): the node
    // kept (+0x04) and observed (its Subject's slot 1).
    explicit EffectWatcher(engine::SceneNode* node);
    // slot 0 MA 0x000d4f90 (the scalar deleting destructor), MA 0x000d4fb0
    // (the body): with a node, it stops being observed (Subject slot 2), is
    // detached (slot 2) and its tree destroyed (slot 4; an effect node lets
    // its particles die out first).
    ~EffectWatcher() override;
    EffectWatcher(const EffectWatcher&) = delete;
    EffectWatcher& operator=(const EffectWatcher&) = delete;

    // slot 1 MA 0x0018d840 (unit G11's; an /OPT:ICF body shared with the
    // decals and Class_31185c, written here as the inline bodies of shared
    // ICF slots are): event 2 (the node destroyed) forgets the node. True.
    bool notify(engine::Subject* subject, std::int32_t event) override;

    engine::SceneNode* node() const { return m_node; }
    // OpenMA: stops observing the node and forgets it without touching it
    // (~MAEnvironment, where the original leaks the handles).
    void abandon();

private:
    engine::SceneNode* m_node = nullptr; // +0x04
};

class MAEnvironment : public MAEntity {
public:
    // The terrain zone indices of the four tables (the zone channels of
    // MAMech::UpdateTerrainZone, unit G05; local/re/maps/mech.md 5.5).
    static constexpr int kZoneCount = 9;
    static constexpr int kZoneShallow = 3;
    static constexpr int kZoneDeep = 4;
    static constexpr int kZoneWaterway = 5;
    static constexpr int kZoneLava = 6;
    static constexpr int kZoneDeepLava = 7;
    // More burning-building effects than this and the oldest is retired
    // (SpawnBuildingFire's "more than 15").
    static constexpr std::int32_t kMaxEffects = 15;

    // MA 0x000d6e60 MAEnvironment::MAEnvironment
    MAEnvironment();
    // MA 0x000d7160 MAEnvironment::Create (0x2e0 bytes from the
    // "Moe\MoeEntity" heap in the original).
    static std::unique_ptr<engine::MoeEntity> create();

    // --- primary vtable 0x002fb220 --------------------------------------------
    // slot 1 (+0x04) MA 0x000d6aa0 (scalar deleting), MA 0x000d6880 (the
    // body: the deque's storage, the three strings, then MAEntity's).
    ~MAEnvironment() override;
    // slot 2 (+0x08) MA 0x000d7210 MAEnvironment::Validate
    bool validate(void* context, std::string& error) override;
    // slot 4 (+0x10) MA 0x000d4c90: "Game Environment".
    const char* typeName() const override;
    // slot 7 (+0x1c) MA 0x000d6be0 MAEnvironment::Update
    void update(std::uint32_t dtMs) override;
    // slot 9 (+0x24) MA 0x000d5e70 MAEnvironment::Activate
    bool activate() override;
    // slot 10 (+0x28) MA 0x000d44a0 MAEnvironment::Deactivate
    void onRemove() override;
    // slot 11 (+0x2c) MA 0x000d5bd0 (named maybe_MAEnvironment::
    // ValidatePrecipTemplate; it is the PreActivate slot)
    bool preActivate() override;
    // slot 14 (+0x38) MA 0x000d7f40 MAEnvironment::CopyFrom
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x000d4490 MAEnvironment::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x000d62f0 MAEnvironment::RefreshLights (MAEntity's
    // per-frame model sync slot)
    bool syncModelToBody(std::uint32_t dtMs) override;
    // slot 22 (+0x58) MA 0x000d4ca0: reads the World's scene manager and does
    // nothing with it.
    void slot22(std::uint32_t unused) override;

    // --- property interface (+0x20, vtable 0x002fb218) -------------------------
    // slot 0 MA 0x000d8350 MAEnvironment::SaveProperties
    bool saveProperties(moe::PropertyBag& bag) override;
    // slot 1 MA 0x000da690 MAEnvironment::LoadProperties
    bool loadProperties(const moe::PropertyBag& bag) override;

    // --- non-virtual ------------------------------------------------------------
    // MA 0x000d4ee0 MAEnvironment::Get: the environment activated last
    // (0x00387d00; cleared by every constructor).
    static MAEnvironment* get();

    // MA 0x000d4cb0 MAEnvironment::GetPrecipEffectID
    std::uint32_t precipEffectId() const { return m_precipEffectId; }
    // MA 0x000d4cc0 MAEnvironment::SetFog, MA 0x000d4d10 MAEnvironment::GetFog
    void setFog(bool on, const EnvColour& colour, float start, float end);
    void getFog(bool* on, EnvColour* colour, float* start, float* end) const;
    // MA 0x000d4d60 MAEnvironment::SetSkyFog, MA 0x000d4db0 GetSkyFog: the
    // level's MASky's fog (MA 0x0012e2f0 / 0x0012dda0, unit G19), nothing
    // without one (the outputs are left as they are).
    void setSkyFog(bool on, const EnvColour& colour, float start, float end);
    void getSkyFog(bool* on, EnvColour* colour, float* start, float* end) const;
    // MA 0x000d4dd0 MAEnvironment::GetAmbientColor, MA 0x000d4e00
    // GetDirectionalColor
    EnvColour ambientColor() const { return m_ambient; }
    EnvColour directionalColor() const { return m_directional; }
    // MA 0x000d5c40 MAEnvironment::SetAmbientColor: kept, then packed (ColorF
    // ToPackedARGB's arithmetic, inline) into the scene's global light.
    void setAmbientColor(const EnvColour& colour);
    // MA 0x000d5cf0 MAEnvironment::SetDirectionalColor: kept, then packed into
    // the directional light (its slot 50).
    void setDirectionalColor(const EnvColour& colour);
    // MA 0x000d4e30 MAEnvironment::SetPrecipIntensity (and the global
    // 0x00387d10), MA 0x000d4e50 GetPrecipIntensity
    void setPrecipIntensity(float intensity);
    float precipIntensity() const { return m_precipIntensity; }
    // MA 0x000d4e60 MAEnvironment::SetPrecipEnabled (and the global 0x00387d0d)
    void setPrecipEnabled(bool on);
    // MA 0x000d4e80 SetLightningEnabled, 0x000d4e90 SetLightningIntensity,
    // 0x000d4ea0 GetLightningIntensity (MAEnvState's; nothing else reads them)
    void setLightningEnabled(bool on) { m_enableLightning = on; }
    void setLightningIntensity(float intensity) { m_lightningIntensity = intensity; }
    float lightningIntensity() const { return m_lightningIntensity; }
    // MA 0x000d4eb0 MAEnvironment::GetWind
    void getWind(Vec3* direction, float* speed) const;

    // MA 0x000d5a60 MAEnvironment::ApplyShadowSettings
    void applyShadowSettings();
    // MA 0x000d5dc0 MAEnvironment::SpawnPrecipitation
    void spawnPrecipitation();
    // MA 0x000d58e0 MAEnvironment::StartLightningFlash, MA 0x000d60c0
    // MAEnvironment::EndLightningFlash
    void startLightningFlash();
    void endLightningFlash();
    // MA 0x000d6280 (unnamed; OpenMA: AttachPrecipitationToCamera), called by
    // MACamera::OnViewBegin (MA 0x00140530, unit G15) with the camera whose
    // +0xd0 names this environment: the precipitation's node is placed at
    // the offset (0, 15, 20) under the camera's scene node (the camera's
    // +0x9c, which the caller passes), the camera's transforms are updated,
    // and with more than one local player the effects below the camera's node
    // are stepped once more (MA 0x000d5b70).
    void attachPrecipitationToCamera(engine::SceneNode* cameraNode);
    // MA 0x000d5b70 (unnamed; OpenMA: UpdateEffectsBelow): every effect node
    // (type 9) with a sequencer at or below `node` runs Sequencer::Update, in
    // pre-order over the active children (mode 1).
    static void updateEffectsBelow(engine::SceneNode* node);
    // MA 0x000d6ac0 (named maybe_MAEnvironment::SpawnBuildingFire; MABuilding's
    // fire, glass and concrete-hit effects, MACorporal::SpawnHitEffect's
    // building fire): with more than 15 effects running the oldest is
    // retired (emission 0, its handle deleted); then the effect `path` from
    // the ResourceCache is added under `node` at `local`, started and kept.
    void spawnBuildingFire(std::string_view path, const Vec3& local, engine::SceneNode* node);

    // --- the globals the environment keeps ---------------------------------------
    // 0x00387d0c RainEffect ("Set to TRUE to enable rain splash on Mechs"):
    // read by the rain-only effect modifiers and World::RemoveRedundantEntityCB.
    static bool rainEffect();
    // 0x00387d0d: precipitation enabled (SetPrecipEnabled, SpawnPrecipitation).
    static bool precipEnabledGlobal();
    // 0x00387d10: the precipitation intensity (SetPrecipIntensity, Activate,
    // SpawnPrecipitation).
    static float precipIntensityGlobal();
    // 0x0034c338 EnableMechDarken (1 in the executable's data): read by MAMech
    // (unit G05).
    static bool mechDarken();
    // OpenMA, the soft relaunch (which stands in for XLaunchNewImage): the
    // four back to the executable's image (0, 0, 0.0, 1), as a new process
    // finds them. LoadProperties keeps RainEffect and EnableMechDarken when
    // an environment has no such key, and nothing clears the precipitation's
    // switch, so the last mission's rain carried into the next one.
    static void resetGlobals();

    // --- fields -----------------------------------------------------------------
    const Transform& directionalRotation() const { return m_directionalRotation; }
    bool fogOn() const { return m_fogOn; }
    EnvColour fogColour() const { return m_fogColour; }
    float fogStart() const { return m_fogStart; }
    float fogEnd() const { return m_fogEnd; }
    bool shadowsEnabled() const { return m_enableShadows; }
    bool enableRain() const { return m_enableRain; }
    bool enableLightning() const { return m_enableLightning; }
    const Vec3& precipOffset() const { return m_precipOffset; }
    bool precipActive() const { return m_precipActive; }
    const std::string& environmentMapName() const { return m_environmentMapName; }
    const std::string& lightMapName() const { return m_lightMapName; }
    std::uint32_t precipUid() const { return m_precipUid; }
    std::uint32_t skyUid() const { return m_skyUid; }
    std::uint32_t savedSkyFogColour() const { return m_savedSkyFogColour; }
    std::uint32_t nextFlashMs() const { return m_nextFlashMs; }
    std::uint32_t flashEndMs() const { return m_flashEndMs; }
    bool inFlash() const { return m_inFlash; }
    std::uint32_t flashesRemaining() const { return m_flashesRemaining; }
    std::int32_t flashRandom() const { return m_flashRandom; }
    const std::string& soundResource() const { return m_soundResource; }
    std::uint32_t maxFlashes() const { return m_maxFlashes; }
    std::uint32_t flashTimeMax() const { return m_flashTimeMax; }
    std::uint32_t flashTimeMin() const { return m_flashTimeMin; }
    std::uint32_t instanceTimeMin() const { return m_instanceTimeMin; }
    std::uint32_t instanceTimeMax() const { return m_instanceTimeMax; }
    bool skyFlash() const { return m_skyFlash; }
    bool lightFlash() const { return m_lightFlash; }
    // The lightning colour as the lights take it: B, G, R, A bytes (+0x1ca),
    // that is 0xAARRGGBB with the alpha 0.
    std::uint32_t lightningColour() const { return m_lightningColour; }
    std::int32_t maxShadowType() const { return m_maxShadowType; }
    float blinnDistance() const { return m_blinnDistance; }
    float noShadowDistance() const { return m_noShadowDistance; }
    EnvColour shadowColour() const { return m_shadowColour; }
    float shadowAlpha() const { return m_shadowAlpha; }
    float maxShadowAngle() const { return m_maxShadowAngle; }
    const Vec3& windDirection() const { return m_windDirection; }
    float windSpeed() const { return m_windSpeed; }
    float aiRange() const { return m_aiRange; }
    bool isNightTime() const { return m_isNightTime; }
    float zoneCooling(int zone) const { return m_zoneCooling[zone]; }
    float zoneDamage(int zone) const { return m_zoneDamage[zone]; }
    float zoneJump(int zone) const { return m_zoneJump[zone]; }
    float zoneSpeed(int zone) const { return m_zoneSpeed[zone]; }
    std::int32_t effectCount() const { return m_effectCount; }
    const std::deque<std::unique_ptr<EffectWatcher>>& effects() const { return m_effects; }
    engine::LightNode* directionalLight() const { return m_directionalLight; }
    engine::LightNode* lightningLight() const { return m_lightningLight; }
    bool directionalLightOn() const { return m_directionalLightOn; }

protected:
    // MA 0x000d5da0 (unnamed): SpawnPrecipitation's traversal callback, the
    // Update (slot 7) of every entity with flag 0x800 with the walk's
    // argument (0).
    static bool updateExecutingCB(engine::MoeEntity& entity, std::uint32_t dtMs);

    EnvColour m_ambient{};                         // +0x98 LightAmbientColor
    EnvColour m_directional{};                     // +0xa8 DirectionalLightColor
    Transform m_directionalRotation;               // +0xc0 DirectionalLightDirection (0x60 bytes)
    EnvColour m_fogColour{};                       // +0x120 FogColor
    bool m_fogOn = false;                          // +0x130 FogOn
    bool m_enableShadows = true;                   // +0x131 EnableShadows
    float m_fogStart = 30.0f;                      // +0x134 FogStart
    float m_fogEnd = 200.0f;                       // +0x138 FogEnd
    bool m_enableRain = false;                     // +0x13c EnableRain
    bool m_enableLightning = false;                // +0x13d EnableLightning
    Vec3 m_precipOffset{};                         // +0x144 (set to (0, 15, 20) at spawn)
    bool m_precipActive = false;                   // +0x150
    std::string m_environmentMapName;              // +0x154 EnvironmentMapName
    std::string m_lightMapName;                    // +0x160 LightMapName
    std::uint32_t m_precipEffectId = 0;            // +0x16c PrecipEffectID
    std::uint32_t m_precipUid = 0;                 // +0x170
    float m_precipIntensity = 0.0f;                // +0x174
    float m_lightningIntensity = 0.0f;             // +0x17c
    std::uint32_t m_skyUid = 0;                    // +0x180 (not set by the constructor; OpenMA: 0)
    std::uint32_t m_field184 = 0;                  // +0x184 (0; no reader found)
    std::uint32_t m_savedSkyFogColour = 0;         // +0x18c (not set by the constructor; OpenMA: 0)
    std::uint32_t m_nextFlashMs = 0;               // +0x190
    std::uint32_t m_flashEndMs = 0;                // +0x194
    bool m_inFlash = false;                        // +0x198
    std::uint32_t m_flashesRemaining = 0;          // +0x19c
    std::int32_t m_flashRandom = 0;                // +0x1a0 RandRange(0, 1) per flash (no reader found)
    std::uint32_t m_field1a4 = 0;                  // +0x1a4 (0; no reader found)
    std::string m_soundResource;                   // +0x1a8 SoundResource ("")
    std::uint32_t m_maxFlashes = 4;                // +0x1b4 MaxFlashes
    std::uint32_t m_flashTimeMax = 15000;          // +0x1b8 FlashTimeMax (ms)
    std::uint32_t m_flashTimeMin = 3000;           // +0x1bc FlashTimeMin (ms)
    std::uint32_t m_instanceTimeMin = 350;         // +0x1c0 InstanceTimeMin (ms)
    std::uint32_t m_instanceTimeMax = 300;         // +0x1c4 InstanceTimeMax (ms)
    bool m_skyFlash = true;                        // +0x1c8 SkyFlash (no reader found)
    bool m_lightFlash = true;                      // +0x1c9 LightFlash (gates the lightning)
    std::uint32_t m_lightningColour = 0x00ffffffu; // +0x1ca LightningColorBlue/Green/Red, alpha 0
    std::int32_t m_maxShadowType = 2;              // +0x1d0 EnvironmentMaxShadowType
    float m_blinnDistance = 350.0f;                // +0x1d4 BlinnDistance
    float m_noShadowDistance = 500.0f;             // +0x1d8 NoShadowDistance
    EnvColour m_shadowColour{};                    // +0x1dc ShadowColor
    float m_shadowAlpha = 0.0f;                    // +0x1ec ShadowAlpha
    float m_maxShadowAngle = 30.0f;                // +0x1f0 MaxShadowAngle (degrees)
    Vec3 m_windDirection{1.0f, 0.0f, 0.0f};        // +0x1f4 WindDirection
    float m_windSpeed = 2.0f;                      // +0x200 WindSpeed
    float m_aiRange = 500.0f;                      // +0x204 AIRange
    bool m_isNightTime = false;                    // +0x208 IsNightTime
    float m_zoneCooling[kZoneCount] = {};          // +0x20c Cooling<zone>
    float m_zoneDamage[kZoneCount] = {};           // +0x230 Damage<zone>
    float m_zoneJump[kZoneCount] = {};             // +0x254 Jump<zone>
    float m_zoneSpeed[kZoneCount] = {};            // +0x278 Speed<zone>
    // +0x29c: the STLport deque of effect handles (MA 0x000d6770 builds its
    // map; 0x000d6350, 0x000d6400, 0x000d6460, 0x000d64e0, 0x000d66f0,
    // 0x000d6852, 0x000d6920 are its copy, iterator, node and erase helpers,
    // replaced by std::deque).
    std::deque<std::unique_ptr<EffectWatcher>> m_effects;
    std::int32_t m_effectCount = 0;                  // +0x2c4
    engine::LightNode* m_directionalLight = nullptr; // +0x2c8 (a directional light node in the scene)
    engine::LightNode* m_lightningLight = nullptr;   // +0x2cc (another, off between flashes)
    bool m_directionalLightOn = true;                // +0x2d0 DirectionalLightOn
};

} // namespace ma::game
