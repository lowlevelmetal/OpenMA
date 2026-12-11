#pragma once

// MAComponentRadar (RuntimeClass, parent MAComponent; vtable 0x2f9480, 22
// slots, 0x19c bytes, descriptor 0x34bbdc; frontend map 8.3: "HUD: Local
// Object Radar"): the HUD's radar. Every RadarRefresh milliseconds of game
// time it collects the blips: the corporals the World's spatial database
// finds within RadarDist of the local player's vehicle, by kind and side
// (friendly 'Mech, armed unit and flyer; enemy 'Mech, armed unit and flyer,
// the enemies only while their brain is alerted; nothing cloaked), and the
// targets of the current mission objective. Each blip is the target's
// offset from the vehicle scaled to the viewport, with the style of its
// category (colour, size, sprite). Render draws the blips around the
// viewport's centre (turned by the heading when RadarViewAligned), fading
// them out until the next refresh; with ShowAnimation (or in the editor) a
// ring, a sweep line and the view cone.
//
// The categories (the styles' order, "BlipColor%d" and the rest):
// 0 friendly 'Mech, 1 objective, 2 friendly armed unit, 3 enemy armed unit,
// 4 enemy 'Mech, 5 enemy flyer, 6 friendly flyer.
//
// Frame rate (PLAN 4.11): the blips are collected in Update (game frames,
// on game time) and drawn at that state in Render (drawn frames), which
// reads the vehicle's heading of the last game frame. The original's Render
// also stores the vehicle it reads (+0x180); every game-frame reader
// refreshes it first, so OpenMA's Render keeps it local.
//
// The secondary interfaces' thunks (+0xc the editor's attributes, MA 0x000bfb10;
// +0x10 destructor only, MA 0x000bfb20) are not ported (PLAN 4.6).

#include "core/Vector.h"
#include "core/X87.h"
#include "game/gui/MAComponent.h"

#include <array>
#include <bit>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace ma::engine {
class Movie;
class MoeEntity;
} // namespace ma::engine

namespace ma::game {

class MAComponentRadar : public MAComponent {
public:
    // The categories.
    static constexpr std::size_t kCategories = 7;
    static constexpr std::int32_t kFriendlyMech = 0;
    static constexpr std::int32_t kObjective = 1;
    static constexpr std::int32_t kFriendlyArmed = 2;
    static constexpr std::int32_t kEnemyArmed = 3;
    static constexpr std::int32_t kEnemyMech = 4;
    static constexpr std::int32_t kEnemyFlyer = 5;
    static constexpr std::int32_t kFriendlyFlyer = 6;
    // The blips' capacity the constructor reserves.
    static constexpr std::size_t kReservedBlips = 0x80;
    // The mech types the classification singles out (MAMech +0x4bc).
    static constexpr std::int32_t kMechType15 = 0x15;
    static constexpr std::int32_t kMechType16 = 0x16;
    // The cloak's alpha at or below which a cloaked mover is not shown
    // (0x0034c550).
    static constexpr float kCloakedAlpha = 0.25f;
    // The constants of Render and of the blip placement: 0.5 (0x002e9e64),
    // 128 (0x002eb7c0), 2 pi (0x002eba00), pi (0x002eba48), pi/8 (0x002f94d8),
    // degrees to radians (0x002ea128).
    static constexpr float kHalf = 0.5f;
    static constexpr float kAlphaScale = 128.0f;
    static constexpr float kTwoPi = std::bit_cast<float>(0x40c90fdbu);
    static constexpr float kPi = std::bit_cast<float>(0x40490fdbu);
    static constexpr float kPiOver8 = std::bit_cast<float>(0x3ec90fdbu);
    static constexpr float kDegToRad = std::bit_cast<float>(0x3c8efa35u);

    // A category's style (0x20 bytes; MA 0x000bfc10 copies one).
    struct BlipStyle {
        Rgba8 colour = {0, 0, 0, 0};    // +0x00 "BlipColor%d"
        std::int32_t size = 5;          // +0x04 "BlipSize%d", the side in pixels
        bool useSpriteSize = true;      // +0x08 "BlipUseSize%d": a sprite's own size instead
        std::string sprite;             // +0x0c "BlipSprite%d" (.mgv)
        engine::Movie* movie = nullptr; // +0x18 the sprite (owned by the radar's style)
        std::uint32_t unknown1c = 0;    // +0x1c (copied; no reader found)
    };
    // A blip (0x2c bytes).
    struct Blip {
        float x = 0.0f;            // +0x00 the offset from the radar's centre, pixels
        float y = 0.0f;            // +0x04
        BlipStyle style;           // +0x08
        std::int32_t category = 0; // +0x28
    };

    // MA 0x000bf950 MAComponentRadar::ctor: MAComponent's; the seven styles
    // (size 5, sprite size, no sprite) with the colours 80 80 80 ff,
    // 00 60 68 ff, 80 80 80 ff, 00 10 70 ff (three), 80 80 80 ff; player 0,
    // range 30, refresh 5000 ms, no vehicle, view aligned, no animation, no
    // blips (0x80 reserved), objective blips, last refresh 0; DBNode flags
    // |= 0x11.
    MAComponentRadar();
    // MA 0x000bfb30 MAComponentRadar::dtor, MA 0x000bfec0 (deleting).
    ~MAComponentRadar() override;

    // MA 0x000bfe60 MAComponentRadar::Create (0x19c bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x00384928).
    static std::uint32_t staticClassId();
    // OpenMA: the component as this class (IsKindOf), null otherwise.
    static MAComponentRadar* from(engine::GoGuiComponent* component);

    // slot 0 MA 0x000befe0 MAComponentRadar::GetRuntimeClass (descriptor 0x34bbdc)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 4 (+0x10) MA 0x000c11e0 MAComponentRadar::LoadProperties:
    // "PlayerID" (uint32), "RadarDist" (float), "RadarRefresh" (uint32),
    // "RadarViewAligned", "ShowAnimation" (int32), then for each category
    // "BlipColor%d", "BlipSize%d", "BlipSprite%d", "BlipUseSize%d"; then
    // MAComponent's.
    bool loadProperties(const moe::DBPropertyBag& bag) override;
    // slot 5 (+0x14) MA 0x000c1750 MAComponentRadar::WriteAttributes.
    bool saveProperties(moe::DBPropertyBag& bag) override;
    // slot 6 (+0x18) MA 0x000bf510 MAComponentRadar::Initialize: the base's;
    // the vehicle refreshed; each style's sprite descriptor loaded (failures
    // ignored); the last refresh now (game ms).
    bool initialize() override;
    // slot 7 (+0x1c) MA 0x000bf5a0 MAComponentRadar::Release: the vehicle
    // forgotten, each style's sprite unloaded (slot 2) and deleted, then
    // GoGuiComponent's.
    void release() override;
    // slot 8 (+0x20) MA 0x000beff0 MAComponentRadar::GetTypeName.
    const char* typeDescription() const override { return "HUD: Local Object Radar"; }
    // slot 13 (+0x34) MA 0x000bfee0 MAComponentRadar::Render (assembly; drawn
    // frames): see the class comment and MAComponentRadar.cpp.
    bool render() override;
    // slot 14 (+0x38) MA 0x000c2410 MAComponentRadar::Update (game frames):
    // when more than RadarRefresh ms of game time passed since the last
    // refresh (unsigned), the blips refreshed and the objective blips
    // collected; then every style's sprite updated (slot 20).
    bool update() override;
    // slot 15 (+0x3c) MA 0x000bf000 MAComponentRadar::GetHelpText.
    const char* helpText() const override {
        return "Player 'Mech Radar with various world objects denoted by colored blips.";
    }

    // MA 0x000c2350 MAComponentRadar::RefreshBlips: the blips cleared; in a
    // game with the World's spatial database, the vehicle refreshed, and
    // every scene node within RadarDist of its position whose owner is an
    // entity classified (the found nodes kept in the static vector
    // 0x00384930).
    void refreshBlips();
    // MA 0x000c20c0 MAComponentRadar::CollectObjectiveBlips (assembly): the
    // vehicle refreshed; with it and its library, the current objective's
    // targets (enabled, not complete) that are corporals other than the
    // vehicle, both with scene nodes, within RadarDist of the vehicle's node
    // (squared, strictly) get a blip in the objective style. True when one
    // did.
    bool collectObjectiveBlips();
    // MA 0x000c1d90 MAComponentRadar::ClassifyObject(entity, radar)
    // (assembly): see MAComponentRadar.cpp. Always true.
    static bool classifyObject(engine::MoeEntity& entity, MAComponentRadar& radar);
    // MA 0x000c1c50 MAComponentRadar::ProjectBlip(position, style,
    // category) (assembly): with a vehicle, a blip when the position is
    // within RadarDist of the vehicle (3-D, squared, unrounded; a NaN counts
    // as within): x = ((1 / RadarDist) * (vehicle.x - x)) * half,
    // y = ((1 / RadarDist) * float(z - vehicle.z)) * half, half the smaller
    // viewport side * 0.5 as a float.
    void projectBlip(const Vec3& position, const BlipStyle& style, std::int32_t category);
    // MA 0x000bf6a0 (named MAComponentRadar::Helper_bf6a0; OpenMA:
    // PlaceBlip; assembly): the blip's screen rectangle: its size (the
    // sprite's when it has one and uses its size, else the style's), its
    // offset turned by -angle when view aligned (x' = float(x cos - y sin),
    // y' = x sin + y cos unrounded), minus half the size, plus the centre,
    // each truncated (ftol). Always true.
    bool placeBlip(const Blip& blip, float centreX, float centreY, float angle, engine::GoGuiRect* out) const;
    // MA 0x000bf4d0 (named MAComponentRadar::Helper_bf4d0; OpenMA:
    // RefreshVehicle): in a game, the local player's vehicle (no class
    // test), else none.
    void refreshVehicle();

    std::uint32_t playerId() const { return m_playerId; }
    float radarDistance() const { return m_radarDistance; }
    std::uint32_t refreshMs() const { return m_refreshMs; }
    bool viewAligned() const { return m_viewAligned; }
    bool showAnimation() const { return m_showAnimation; }
    engine::MoeEntity* vehicle() const { return m_vehicle; }
    const BlipStyle& style(std::size_t category) const { return m_styles[category]; }
    const std::vector<Blip>& blips() const { return m_blips; }
    bool objectiveBlips() const { return m_objectiveBlips; }
    std::uint32_t lastRefreshMs() const { return m_lastRefreshMs; }

private:
    std::array<BlipStyle, kCategories> m_styles; // +0x94
    std::uint32_t m_playerId = 0;                // +0x174 "PlayerID"
    float m_radarDistance = 30.0f;               // +0x178 "RadarDist"
    std::uint32_t m_refreshMs = 5000;            // +0x17c "RadarRefresh"
    engine::MoeEntity* m_vehicle = nullptr;      // +0x180
    bool m_viewAligned = true;                   // +0x184 "RadarViewAligned"
    bool m_showAnimation = false;                // +0x185 "ShowAnimation"
    // +0x188: STLport's vector of blips and the styles' strings, replaced by
    // std::vector and std::string: MA 0x000c1c10 (push_back), MA 0x000c0970
    // (its reallocation) and MA 0x000c0aa4 (its unwind), MA 0x000c0ad0 (the
    // copy), MA 0x000bfc70 (an element's construction), MA 0x000c2300
    // (erase), MA 0x000bf7d0 and MA 0x000bf8e0 (destruction), MA 0x000bf5f0
    // and MA 0x000bf630 (deallocation), MA 0x000bf680 and MA 0x000bf690 (a
    // style's string constructed and destroyed); MA 0x000bfc10 is the
    // style's assignment.
    std::vector<Blip> m_blips;
    bool m_objectiveBlips = true;      // +0x194 CollectObjectiveBlips's answer
    std::uint32_t m_lastRefreshMs = 0; // +0x198 game ms
};

} // namespace ma::game
