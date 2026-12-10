#pragma once

// MALevelStart (MoeClassInfo 0x0034d8a4, 0xb0 bytes, primary vtable
// 0x0030fea8 with 26 slots, property interface 0x0030fe9c, message receiver
// 0x0030fe94; unit G27, local/re/maps/gameobj.md 9): a multiplayer start
// point. Each active one lists its UID (0x00389270, StaticInit 0x00236430) in
// activation order; the respawn code picks among them by index and team
// (Game::ComputeRespawnPoint, Game::PickTeamSpawnPoint, d1Net).
//
// Slots it keeps: 2 MA 0x00179cc0 (G21, MAEntity's Validate), 3 MA
// 0x00131af0 ("true"), 7 MA 0x00131b10 (G19, MAEntity's Update), 11 MA
// 0x001433e0 ("true"), 24 and 25 MADummyObj's; the receiver's slot 0 MA
// 0x00131b00 (G19) is MoeEntity's HandleMessage. Slots 16-18 (MA
// 0x0017a390, 0x0017a4f0, 0x0017a590) are the editor's.

#include "game/entity/MADummyObj.h"

#include <cstdint>
#include <memory>
#include <vector>

namespace ma::game {

class MALevelStart : public MADummyObj {
public:
    // MA 0x0017a480 MALevelStart::MALevelStart: orientation 0, random
    // distance 25, team 0, +0x80 cleared; flag 0x80 cleared, 0x508 set.
    MALevelStart();
    // MA 0x0017a6b0 MALevelStart::Create (0xb0 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 (+0x04) MA 0x0017a4d0 MALevelStart::ScalarDeletingDtor, MA
    // 0x0017a360 (the destructor).
    ~MALevelStart() override;
    // slot 4 (+0x10) MA 0x0017a380: "Level Start Point (Multiplayer)".
    const char* typeName() const override;
    // slot 9 (+0x24) MA 0x0017a7c0 MALevelStart::Activate: MAEntity's (MA
    // 0x00122280), then the UID is appended to the start points.
    bool activate() override;
    // slot 10 (+0x28) MA 0x0017a760 MALevelStart::OnRemove: the first entry
    // of the UID leaves the start points; then MA 0x00124670 (nothing).
    void onRemove() override;
    // slot 14 (+0x38) MA 0x0017a420 MALevelStart::CopyFrom: without
    // keepIdentity the distance, orientation and team; then MADummyObj's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 19 (+0x4c) MA 0x0017a620 (unnamed; OpenMA: MALevelStart::DrawHelper):
    // a yellow translucent circle of the random distance (20 segments) and a
    // cyan arrow along the start orientation (length 10, size 1).
    void drawHelper() override;
    // slot 20 (+0x50) MA 0x0017a350 MALevelStart::GetClassInfo
    const moe::ClassInfo* classInfo() const override;

    // +0x20 slot 0 MA 0x0017a830 MALevelStart::SaveProperties:
    // StartOrientation, RandomDistance (float), TeamIndex (int32), then
    // MADummyObj's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1 MA 0x0017aa50 MALevelStart::LoadProperties
    bool loadProperties(const moe::PropertyBag& bag) override;

    // The start points' UIDs (0x00389270..0x00389278), in activation order.
    static std::vector<std::uint32_t>& spawnPoints();
    // The fields of a start point the respawn code reads (spawn +0xa4, +0xa8,
    // +0xac). OpenMA: an entity that is no MALevelStart gives 0.
    static float orientationOf(const engine::MoeEntity* spawn);
    static float randomDistanceOf(const engine::MoeEntity* spawn);
    static std::int32_t teamIndexOf(const engine::MoeEntity* spawn);

    float startOrientation() const { return m_startOrientation; }
    void setStartOrientation(float radians) { m_startOrientation = radians; }
    float randomDistance() const { return m_randomDistance; }
    void setRandomDistance(float d) { m_randomDistance = d; }
    std::int32_t teamIndex() const { return m_teamIndex; }
    void setTeamIndex(std::int32_t team) { m_teamIndex = team; }

protected:
    float m_startOrientation = 0.0f; // +0xa4 StartOrientation (radians)
    float m_randomDistance = 25.0f;  // +0xa8 RandomDistance
    std::int32_t m_teamIndex = 0;    // +0xac TeamIndex (0: any team)
};

} // namespace ma::game
