#pragma once

// MAWaypoint (MoeClassInfo 0x0034d7dc, 0xe4 bytes, primary vtable 0x0030f508
// with 26 slots, property interface 0x0030f4fc, message receiver 0x0030f4f4;
// unit G13, local/re/maps/ai.md 2.6): a point of an MAWaypointGroup's route,
// with how long to wait there, the speed to go on with (0 keeps the last
// one) and whether to jump. It embeds a path node at +0xa4 (MoePathNode,
// unit E17) for the brains' route building.
//
// Slots it keeps from MADummyObj: 7 (MA 0x00131b10, G19: MAEntity's Update),
// 9 (MA 0x001321c0, G19: MAEntity's Activate), 10 (MA 0x0017b690, G27: a
// no-op), 11 (MA 0x001433e0, G34: true), 24; the receiver's slot 0 MA
// 0x00131b00 (G19) is MoeEntity's HandleMessage. Slots 16-18 (MA 0x00176790
// DeclareAttributes, 0x00176920 SetAttribute, 0x001769c0 GetAttribute) are
// the editor's.

#include "engine/ai/MoePathNode.h"
#include "game/entity/MADummyObj.h"

#include <memory>

namespace ma::game {

class MAWaypoint : public MADummyObj {
public:
    // MA 0x00176880 MAWaypoint::MAWaypoint: MADummyObj's, the path node's
    // (all zero); flag 0x400 cleared and 0x108 set; pause, speed and jump 0.
    MAWaypoint();
    // MA 0x00176a80 MAWaypoint::Create (0xe4 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 (+0x04) MA 0x00176900 MAWaypoint::ScalarDeletingDtor, MA
    // 0x001766e0 (the destructor: the path node's, then MADummyObj's).
    ~MAWaypoint() override;
    // slot 2 (+0x08) MA 0x00176750 (named maybe_MAWaypoint::PostLoad):
    // MAEntity's Validate.
    bool validate(void* context, std::string& error) override;
    // slot 3 (+0x0c) MA 0x00176770 MAWaypoint::IsValidParent: a parent that
    // is kind of MAWaypointGroup.
    bool isValidParent(engine::MoeEntity* parent) override;
    // slot 4 (+0x10) MA 0x00176760: "Waypoint".
    const char* typeName() const override;
    // slot 14 (+0x38) MA 0x00176820 MAWaypoint::CopyFrom: the pause always;
    // without keepIdentity the path node (MoePathNode's copy, which appends
    // the links) and the speed; then MADummyObj's. The jump flag is not
    // copied.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x001766d0 MAWaypoint::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 25 (+0x64) MA 0x00176a40 (unnamed): the position, and the path
    // node's.
    void setPosition(const Vec3& position) override;

    // --- property interface (+0x20, vtable 0x0030f4fc) -----------------------
    // slot 0 MA 0x00176b30 MAWaypoint::SaveProperties: WptPauseTime,
    // WptSpeed (float), Jump (int32 0 or 1), then MADummyObj's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // slot 1 MA 0x00176d50 MAWaypoint::LoadProperties: WptPauseTime and
    // WptSpeed (the current values by default), Jump (0 by default, not the
    // current value; non-zero is true), then MADummyObj's.
    bool loadProperties(const moe::PropertyBag& bag) override;

    engine::MoePathNode& pathNode() { return m_pathNode; }
    const engine::MoePathNode& pathNode() const { return m_pathNode; }
    float pauseTime() const { return m_pauseTime; }
    float speed() const { return m_speed; }
    bool jump() const { return m_jump; }

private:
    engine::MoePathNode m_pathNode; // +0xa4 (0x34 bytes)
    float m_pauseTime = 0.0f;       // +0xd8 WptPauseTime (seconds)
    float m_speed = 0.0f;           // +0xdc WptSpeed
    bool m_jump = false;            // +0xe0 Jump
};

} // namespace ma::game
