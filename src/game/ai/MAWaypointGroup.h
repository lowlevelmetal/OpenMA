#pragma once

// MAWaypointGroup (MoeClassInfo 0x0034d804, 0xac bytes, primary vtable
// 0x0030f6a0 with 24 slots, property interface 0x0030f694, message receiver
// 0x0030f68c; unit G13, local/re/maps/ai.md 2.6): a route, its MAWaypoint
// children in order, and how to go along it: TraverseType <None> 0, Normal
// 1, Loop 2, Reverse 3, PingPong 4 ("PingPing" in the editor's list). It
// keeps the current waypoint and the direction; the brains (unit G11) start
// a route and advance it.
//
// Slots it keeps from MAEntity: 2 (MA 0x00133f70, G18), 7 (MA 0x00124720),
// 10 (MA 0x00124670), 11 (MA 0x001433e0, G34: true) and the receiver's (MA
// 0x00126890). Slots 16-18 (MA 0x00177030 DeclareAttributes, 0x001772e0
// SetAttribute, 0x00177390 GetAttribute) are the editor's.

#include "core/Vector.h"
#include "game/entity/MAEntity.h"

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace ma::game {

class MAWaypointGroup : public MAEntity {
public:
    // TraverseType (+0x98).
    enum Traverse : std::int32_t { None = 0, Normal = 1, Loop = 2, Reverse = 3, PingPong = 4 };

    // MA 0x00177230 MAWaypointGroup::MAWaypointGroup: MAEntity's; Normal; the
    // colour bytes ff ff 00 ff; not staying on the path; no current
    // waypoint; flag 0x8 set; forward.
    MAWaypointGroup();
    // MA 0x001774a0 MAWaypointGroup::Create (0xac bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 (+0x04) MA 0x00177290 MAWaypointGroup::ScalarDeletingDtor, MA
    // 0x00176fa0 (the destructor).
    ~MAWaypointGroup() override;
    // slot 3 (+0x0c) MA 0x00176fd0 MAWaypointGroup::IsValidParent: a parent
    // that is kind of MAMover, MAEvent or MACameraPan (then MA 0x00070d30,
    // true).
    bool isValidParent(engine::MoeEntity* parent) override;
    // slot 4 (+0x10) MA 0x00176fc0: "Waypoint Group".
    const char* typeName() const override;
    // slot 9 (+0x24) MA 0x001772b0 (named maybe_MAWaypointGroup::Activate):
    // MAEntity's; then the first waypoint child is the current one, forward.
    bool activate() override;
    // slot 14 (+0x38) MA 0x00177420 MAWaypointGroup::CopyFrom: without
    // keepIdentity the colour and StayOnPath; the traverse type always; then
    // MAEntity's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00176f90 MAWaypointGroup::GetClassInfo
    const moe::ClassInfo* classInfo() const override;

    // --- property interface (+0x20, vtable 0x0030f694) -----------------------
    // slot 0 MA 0x001775d0 MAWaypointGroup::SaveProperties: TraverseType
    // (int32), GroupColor (colour), StayOnPath (int32 0 or 1), then
    // MAEntity's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // slot 1 MA 0x001777c0 MAWaypointGroup::LoadProperties: the same keys,
    // the current values by default (StayOnPath true when non-zero), then
    // MAEntity's.
    bool loadProperties(const moe::PropertyBag& bag) override;

    // --- non-virtual -------------------------------------------------------------
    // MA 0x00177110 (unnamed; OpenMA: MAWaypointGroup::NextWaypoint): the
    // current waypoint is taken; without one, false. Its next (forward) or
    // previous waypoint sibling becomes current. At an end: Loop starts
    // again at the first; Reverse turns back (going back past the first
    // ends the route); PingPong turns around; None and Normal end the
    // route. False, with no current waypoint, when the route ends.
    bool nextWaypoint();
    // MA 0x00177200 (unnamed; OpenMA: MAWaypointGroup::StartRoute): the first
    // waypoint child is current, forward; whether there is one.
    bool startRoute();
    // MA 0x00177550 (unnamed; OpenMA: MAWaypointGroup::CollectPositions): the
    // waypoint children's positions (their slot 24) appended in order; false
    // without a waypoint.
    bool collectPositions(std::vector<Vec3>& out) const;

    std::int32_t traverseType() const { return m_traverseType; }
    const std::array<std::uint8_t, 4>& groupColor() const { return m_groupColor; }
    bool stayOnPath() const { return m_stayOnPath; }
    // The AI brain clears +0xa0 when a route ends (MA 0x0018a6d0, unit G11).
    void setStayOnPath(bool on) { m_stayOnPath = on; }
    engine::MoeEntity* currentWaypoint() const { return m_current; }
    bool forward() const { return m_forward; }

private:
    std::int32_t m_traverseType = Normal;                             // +0x98 TraverseType
    std::array<std::uint8_t, 4> m_groupColor{0xff, 0xff, 0x00, 0xff}; // +0x9c GroupColor (the editor's)
    bool m_stayOnPath = false;                                        // +0xa0 StayOnPath
    engine::MoeEntity* m_current = nullptr;                           // +0xa4 the current MAWaypoint
    bool m_forward = true;                                            // +0xa8
};

} // namespace ma::game
