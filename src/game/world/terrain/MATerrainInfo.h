#pragma once

// MATerrainInfo (MoeClassInfo 0x0034ccc8, 0x144 bytes, primary vtable
// 0x00306e58 with 24 slots, property interface 0x00306e4c at +0x20, message
// receiver 0x00306e44 at +0x24; unit G17; local/re/maps/world.md 3, mech.md
// 5.5): the level's zone layers. One instance per level (the singleton MA
// 0x00388e80, set as it activates): the layer named "Impassable" and nine
// of its bitfields, found by name, are the channels the movers, the 'Mechs'
// terrain zones and the projectiles ask about:
//
//   0 Impassable - All, 1 Impassable - Ground Movers, 2 Impassable -
//   Non-Mech Ground Movers, 3 Shallow Water, 4 Deep Water, 5 Waterway,
//   6 Lava, 7 Deep Lava, 8 Impassable - Player.
//
// A channel a level lacks is null and never in zone. It also holds the
// splash effects of the channels (the 'Mech's footfalls, MA 0x000f0610) and
// preloads the effect templates of the zone table (MA 0x0034ccf0).
//
// Slots it keeps from MAEntity: 0, 5, 6, 8, 12, 13, 15, 19, 21-23; slot 2
// is MA 0x00133f70 (a forward to MAEntity's Validate, unit G18's copy), 3 MA
// 0x0012db10 ("true"), 7 MA 0x00124720 (MAEntity's Update, unit G13's
// copy), 10 MA 0x00124670 (a no-op); the receiver's slot 0 is MA 0x00120500
// (MoeEntity's HandleMessage). Slots 16-18 (MA 0x001204e0, 0x00126870,
// 0x00126880) are the editor's and not ported.

#include "game/entity/MAEntity.h"
#include "game/world/terrain/TerrainLayer.h"

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace ma::game {

class MATerrainInfo : public MAEntity {
public:
    // The channels Activate caches (world.md 3).
    static constexpr std::int32_t kChannelCount = 9;
    enum Channel : std::int32_t {
        ImpassableAll = 0,
        ImpassableGroundMovers = 1,
        ImpassableNonMechGroundMovers = 2,
        ShallowWater = 3,
        DeepWater = 4,
        Waterway = 5,
        Lava = 6,
        DeepLava = 7,
        ImpassablePlayer = 8,
    };

    // MA 0x0013c1e0 MATerrainInfo::MATerrainInfo: no layers; the splash
    // effects empty but those of channels 3 (Shallow Water) and 5
    // (Waterway), "\SpecialEffects\ENV_Splash1_Mech\Env_Splash1_Mech.cfx";
    // the default effect empty. The layer and channel pointers are not
    // initialised (OpenMA: null; Activate sets them).
    MATerrainInfo();
    // MA 0x0013c4b0 MATerrainInfo::Create (0x144 bytes from the
    // "Moe\MoeEntity" heap in the original).
    static std::unique_ptr<engine::MoeEntity> create();

    // --- primary vtable 0x00306e58 ------------------------------------------------
    // slot 1 (+0x04) MA 0x0013c020 MATerrainInfo::ScalarDeletingDtor, MA
    // 0x0013be60 (the destructor): the singleton cleared when it is this one,
    // every layer deleted (MA 0x00191670), the strings, then MAEntity's.
    ~MATerrainInfo() override;
    // slot 4 (+0x10) MA 0x0013b9e0: "MATerrainInfo".
    const char* typeName() const override;
    // slot 9 (+0x24) MA 0x0013c370 MATerrainInfo::Activate: the singleton
    // set to this before MAEntity's Activate; when that succeeds, the layer
    // "Impassable" found and, when there is one, its nine channels found by
    // name; the default effect set to
    // "\SpecialEffects\env_footstep_dust_mech\env_footstep_dust_mech.cfx".
    bool activate() override;
    // slot 11 (+0x2c) MA 0x0013bb30 (named maybe_MATerrainInfo::OnRemove; it
    // is the PreActivate slot): the renderer asked of the World (the answer
    // is not used); every non-empty splash effect and the default one
    // preloaded into the World's resource cache (MA 0x000fcc10); then each
    // template of the zone table spawned (MA 0x000cb450, scene nodes, no
    // loadouts, not activated) and, when it is an MACorporal, its tree
    // pre-activated (MA 0x0006be30, the answers and-ed) and destroyed (MA
    // 0x0006c840). Answers that and MoeEntity's PreActivate (true).
    bool preActivate() override;
    // slot 14 (+0x38) MA 0x0013c040 MATerrainInfo::CopyFrom(src, keepIdentity):
    // a copy of each of the source's layers appended (MA 0x00191fd0; the
    // bitmaps' pixels copied unless keepIdentity, which gives cleared
    // bitmaps), then MAEntity's. The original asks IsKindOf(MATerrainInfo)
    // and ignores the answer (OpenMA: only an MATerrainInfo's layers).
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x0013b9d0 MATerrainInfo::GetClassInfo
    const moe::ClassInfo* classInfo() const override;

    // --- property interface (+0x20, vtable 0x00306e4c) ---------------------------
    // slot 0 MA 0x0013c810 MATerrainInfo::SaveProperties: nTextures (int32),
    // then per layer TextureName%d and the layer's keys (MA 0x001916e0); then
    // MAEntity's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // slot 1 MA 0x0013c560 MATerrainInfo::LoadProperties: nTextures (int32,
    // 0 by default, read as uint32); per layer TextureName%d (string, "" by
    // default) names a new layer (MA 0x00192570) that loads its keys (MA
    // 0x00192180) and is appended; then MAEntity's.
    bool loadProperties(const moe::PropertyBag& bag) override;

    // --- non-virtual ---------------------------------------------------------------
    // MA 0x0013b9f0 MATerrainInfo::Get: the singleton (MA 0x00388e80), or
    // null before an MATerrainInfo activated.
    static MATerrainInfo* get();
    // MA 0x0013ba00 (unnamed; OpenMA: EffectPath(channel)): the splash effect
    // of the channel, the default effect for a channel outside 0..8.
    const std::string& effectPath(std::int32_t channel) const;
    // MA 0x0013ba30 (unnamed; OpenMA: EffectTemplate(channel, kind)): the
    // template UID the zone table (MA 0x0034ccf0) gives the channel (-1: no
    // zone, 3, 5) and the kind (0 or 1, the projectile's +0x2a8), or -1.
    // It does not read the object.
    static std::int32_t effectTemplate(std::int32_t channel, std::int32_t kind);
    // MA 0x0013ba70 (unnamed; OpenMA: Channel(layer, channel)): the cached
    // bitfield of the channel; only layer 0 has channels. Null otherwise.
    // OpenMA: null for negative indices too (the original reads the words
    // before the array).
    const TerrainBitfield* channel(std::int32_t layer, std::int32_t channel) const;
    // MA 0x0013baa0 MATerrainInfo::IsInZone(layer, channel, x, z): the
    // channel's bits under the world position (MA 0x00191180), 0 without the
    // layer (only layer 0: the impassable one) or the channel.
    std::uint32_t isInZone(std::int32_t layer, std::int32_t channel, float x, float z) const;
    // MA 0x0013bb00 (unnamed; OpenMA: ZoneBitsAt(x, z)): the impassable
    // layer's raw pixel under the world position, 0 without the layer.
    std::uint32_t zoneBitsAt(float x, float z) const;
    // MA 0x0013bc00 MATerrainInfo::FindLayer(name): the first layer whose
    // name equals `name` without regard to case, or null.
    TerrainLayer* findLayer(std::string_view name) const;

    const std::vector<std::unique_ptr<TerrainLayer>>& layers() const { return m_layers; }
    const TerrainLayer* impassableLayer() const { return m_impassable; }
    const std::string& defaultEffect() const { return m_defaultEffect; }

private:
    std::vector<std::unique_ptr<TerrainLayer>> m_layers;            // +0x98
    TerrainLayer* m_impassable = nullptr;                           // +0xa4 the layer "Impassable"
    std::array<const TerrainBitfield*, kChannelCount> m_channels{}; // +0xa8
    std::array<std::string, kChannelCount> m_effects;               // +0xcc the channels' splash effects
    std::string m_defaultEffect;                                    // +0x138
};

} // namespace ma::game
