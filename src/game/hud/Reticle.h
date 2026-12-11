#pragma once

// The player's reticle (unit G14, local/re/maps/camera.md 13; vtable
// 0x003120fc with one slot, the deleting destructor; 0xf0 bytes, embedded in
// the HUD at +0x168): the shell of the selected weapon group drawn at the
// reticle's screen point in the colour of what it aims at, the friendly core,
// the targets' names and (never in retail) their health bars, and the 3D lock
// markers and objective carats the HUD places in the world.
//
// Frame rate (PLAN 4.11): the loads and placements run in game frames (the
// HUD's Init and Update); the draws (Draw, DrawCore, DrawSprite,
// DrawTargetName, DrawHealthBar, DrawMarkers) only in drawn frames.

#include "core/Math.h"
#include "engine/text/TextWriter.h"

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

namespace ma::engine {
class MoeEntity;
class RenderHelper;
class SceneMgr;
class SceneNode;
class mgMaterialBase;
} // namespace ma::engine

namespace ma::game {

class Reticle {
public:
    static constexpr int kShellCount = 4;
    static constexpr int kCoreCount = 3;
    static constexpr int kLockMarkerCount = 8;
    static constexpr int kCaratCount = 10;
    // The reticle colours (D3DCOLOR, MA 0x00198b30, 0x00198620).
    static constexpr std::uint32_t kColorNormal = 0x80463c1c;
    static constexpr std::uint32_t kColorTarget = 0x80800000;
    static constexpr std::uint32_t kColorFriendly = 0x80000080;
    // The draw modes Draw takes (MA 0x00186c80): nothing under the reticle,
    // a damageable enemy, targets assigned, a damageable friend.
    enum Mode : std::int32_t { ModeNone = 0, ModeEnemy = 1, ModeTargets = 2, ModeFriendly = 3 };

    // MA 0x00197ff0 Reticle::Reticle: the text writer; no shells, cores or
    // nodes; every carat distance 1e38; byte +4 set; shell group 0; the
    // render helper singleton (made when missing, as RenderHelper::Get does).
    Reticle();
    // slot 0 MA 0x001980e0 Reticle::`scalar deleting dtor', MA 0x00197d60
    // Reticle::Release (the destructor's body): the shells and cores released
    // (material slot 14), the lock markers and carats destroyed (SceneNode
    // slot 4), the carat distances back to 1e38, the writer's font released.
    virtual ~Reticle();
    Reticle(const Reticle&) = delete;
    Reticle& operator=(const Reticle&) = delete;

    // MA 0x001992b0 Reticle::LoadResources(vehicle): with the file log off
    // (StreamIO::EnableOpenLog), for a vehicle with a loadout the shells, the
    // cores, the lock markers and the font; the carats always.
    void loadResources(engine::MoeEntity* vehicle);
    // MA 0x00198f20 Reticle::LoadShells(loadout): the shell of weapon groups
    // 0, 1, 2 and 5 (slot 3), each a BASE material with the texture its
    // selected weapon group's barrel class names.
    void loadShells(engine::MoeEntity* loadout);
    // MA 0x00199100 Reticle::LoadCores: the null, target-acquired and
    // friendly cores.
    void loadCores();
    // MA 0x001985c0 Reticle::LoadLockMarkers, MA 0x001985f0
    // Reticle::LoadObjectiveCarats: 8 and 10 marker nodes.
    void loadLockMarkers();
    void loadObjectiveCarats();
    // MA 0x00198100 Reticle::LoadMarkerNode(colour, index, carat): a clone of
    // the carat or the crosshair node from the World's resource cache, at the
    // origin, unrotated, no shadow, hidden and not collidable. The colour
    // (0x60ff0000 from both callers) is not used.
    bool loadMarkerNode(std::uint32_t color, std::int32_t index, bool carat);
    // MA 0x00198520 Reticle::LoadFont: ArialUnicodeMSBold14 with a black
    // shadow one pixel down and right.
    void loadFont();

    // MA 0x00197fc0 Reticle::SetShellGroup: the weapon group's shell, 0-2
    // (negative 0), anything above as 3.
    void setShellGroup(std::int32_t group);
    // MA 0x00197e40 Reticle::FindFarthestCarat: the index of the largest
    // carat distance (the first of equal ones; 0 when none is above -1).
    std::int32_t findFarthestCarat() const;
    // MA 0x00197f40 Reticle::PlaceMarker(index, position, rotation,
    // distance): a distance of exactly -1 places lock marker index (from the
    // base +0xa0), any other carat index and records the distance. The node
    // takes the position and rotation and updates its transforms. False when
    // there is no such node.
    bool placeMarker(std::uint32_t index, const Vec3& position, const Transform& rotation, float distance);

    // MA 0x00198b30 Reticle::Draw(point, viewport, metric, charge, mode): the
    // selected group's shell in the mode's colour, its alpha (0.5 charge +
    // 0.25) * 128 while the charge is below 1; the friendly core in mode 3.
    // The viewport and the metric are not used.
    bool draw(const Vec2& point, const void* viewport, std::int32_t metric, float charge, std::int32_t mode);
    // MA 0x00198620 Reticle::DrawCore(point, mode, charge)
    bool drawCore(const Vec2& point, std::int32_t mode, float charge);
    // MA 0x001981e0 Reticle::DrawSprite(point, material, colour): the
    // material's texture centred on the point at its size (1x1 without one).
    bool drawSprite(const Vec2& point, engine::mgMaterialBase* material, std::uint32_t color);
    // MA 0x001982d0 Reticle::DrawTargetName(point, name, friendly): the name
    // centred above the point in the friendly or the enemy colour.
    bool drawTargetName(const Vec2& point, std::u16string_view name, bool friendly);
    // MA 0x00198700 Reticle::DrawHealthBar(point, fraction): gated by the byte
    // 0x0038966e, which nothing writes, so it never draws in retail.
    bool drawHealthBar(const Vec2& point, float fraction);
    // MA 0x00198420 Reticle::DrawMarkers(skip): unless `skip`, the lock
    // markers in use with the depth test off, then the carats in use.
    void drawMarkers(bool skip);

    // MA 0x00198bf0 Reticle::GetShellTextureName(classIndex), MA 0x00198e20
    // Reticle::GetCoreTextureName(index): the names of the static tables
    // (built on first use), the 64-pixel variants with more than one local
    // player; "" (shells) or the null core outside the range.
    static const std::string& shellTextureName(std::int32_t classIndex);
    static const std::string& coreTextureName(std::int32_t index);

    // The health bar's gate (MA 0x0038966e) and the target markers' draw
    // path byte (MA 0x0038966c): .bss bytes nothing in the executable sets.
    static bool healthBarsEnabled();
    static void setHealthBarsEnabledForTests(bool on);

    std::int32_t shellGroup() const { return m_shellGroup; }
    engine::mgMaterialBase* shell(int i) const { return m_shells[static_cast<std::size_t>(i)]; }
    engine::mgMaterialBase* core(int i) const { return m_cores[static_cast<std::size_t>(i)]; }
    engine::SceneNode* lockMarker(int i) const { return m_lockMarkers[static_cast<std::size_t>(i)]; }
    engine::SceneNode* carat(int i) const { return m_carats[static_cast<std::size_t>(i)]; }
    float caratDistance(int i) const { return m_caratDistances[static_cast<std::size_t>(i)]; }
    void setCaratDistance(int i, float d) { m_caratDistances[static_cast<std::size_t>(i)] = d; }
    std::uint32_t lockMarkerCount() const { return m_lockMarkerCount; }
    void setLockMarkerCount(std::uint32_t n) { m_lockMarkerCount = n; } // HUD +0x20c
    std::uint32_t caratCount() const { return m_caratCount; }
    void setCaratCount(std::uint32_t n) { m_caratCount = n; } // HUD +0x210
    bool groupInRange() const { return m_groupInRange; }
    void setGroupInRange(bool on) { m_groupInRange = on; } // HUD +0x254
    const engine::TextWriter& writer() const { return m_writer; }

private:
    bool m_byte04 = true;                                             // +0x04 (no reader found)
    std::int32_t m_shellGroup = 0;                                    // +0x08
    std::array<engine::mgMaterialBase*, kShellCount> m_shells{};      // +0x0c
    std::array<engine::mgMaterialBase*, kCoreCount> m_cores{};        // +0x1c
    engine::RenderHelper* m_renderHelper = nullptr;                   // +0x28 (no reader found)
    engine::SceneMgr* m_scene = nullptr;                              // +0x2c (no reader found)
    std::array<engine::SceneNode*, kLockMarkerCount> m_lockMarkers{}; // +0x30
    std::array<engine::SceneNode*, kCaratCount> m_carats{};           // +0x50
    std::array<float, kCaratCount> m_caratDistances{};                // +0x78
    std::uint32_t m_lockMarkerBase = 0;                               // +0xa0 (0; no writer found)
    std::uint32_t m_lockMarkerCount = 0;                              // +0xa4
    std::uint32_t m_caratCount = 0;                                   // +0xa8
    engine::TextWriter m_writer;                                      // +0xac (0x40 bytes)
    bool m_groupInRange = false;                                      // +0xec
};

} // namespace ma::game
