#pragma once

// MAModSubObjectElevator (MoeClassInfo 0x0034d014, 0x118 bytes, vtables
// 0x003093e0 with 30 slots, 0x003093d4 at +0x20, 0x003093cc at +0x24 and
// the node listener 0x003093c4 at +0xc4; local/re/maps/subobj.md 5.7): moves
// the bound node along one axis between evenly spaced floor stops, picking
// the next stop at random and waiting at each (11 instances in the retail
// .mtb files, none in Mission01's).
//
// The floors are YOffset / FloorStop apart from the node's rest position
// (captured at Reset). While moving, the speed is the remaining distance per
// second, at least MinSpeed and at most MaxSpeed; within MinSpeed of the stop
// the node arrives and waits FloorDelay ms.

#include "core/Vector.h"
#include "game/subobj/MAModSubObject.h"

#include <cstdint>
#include <memory>

namespace ma::game {

class MAModSubObjectElevator : public MAModSubObject {
public:
    // The state (+0x104).
    static constexpr std::int32_t kMoving = 0;
    static constexpr std::int32_t kWaiting = 1;
    static constexpr std::int32_t kChoosing = 2;

    // MA 0x0014ed70 MAModSubObjectElevator::MAModSubObjectElevator:
    // MAModSubObject's; no offset, MaxSpeed 10, MinSpeed 0.05, three floor
    // stops, a 1500 ms delay, Y axis, a stop to choose; the rest 0.
    MAModSubObjectElevator();
    // MA 0x0014f220 MAModSubObjectElevator::Create (0x118 bytes from the
    // "Moe\MoeEntity" heap)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x0014ee10 (scalar deleting), MA 0x0014eb20 (the destructor);
    // the listener's slot 0 MA 0x0014ed60.
    ~MAModSubObjectElevator() override;
    // slot 2: MA 0x001647d0 MAModSubObject::ResolveTemplate (the inherited
    // Validate). slot 3: MA 0x00120790 (true, as inherited).
    // slot 4 (+0x10) MA 0x0014eba0 (unnamed): "MAModSubObjectElevator".
    const char* typeName() const override;
    // slot 7: MA 0x00120950 MAModSubObject::Tick (inherited).
    // slot 9 (+0x24) MA 0x0014eb60 (unnamed; OpenMA: Reset): the parent's,
    // then the rest position is the bound node's position.
    bool activate() override;
    // slot 10: MA 0x001440e0 MAModSubObject::OnRemoveShared (inherited).
    // slot 11: MA 0x001433e0 (true, as inherited).
    // slot 14 (+0x38) MA 0x0014ecd0 (unnamed; OpenMA: CopyFrom): the offset,
    // floor stops, speeds, next stop, current offset, delay and axis
    // (whatever keepIdentity says), then the parent's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slots 16-18: the editor's (MA 0x0014ebb0 DeclareAttributes, 0x0014ee30
    // SetAttribute, 0x0014ef30), not ported.
    // slot 20 (+0x50) MA 0x0014eb10 MAModSubObjectElevator::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x0014ecc0 (unnamed): "Elevator Translate - Node".
    const char* targetLabel() const override;
    // slot 22 (+0x58) MA 0x0014eb50 (unnamed): "Simulates a moving elevator
    // effect".
    const char* helpText() const override;
    // slot 23 (+0x5c) MA 0x0014f000 MAModSubObjectElevator::Update: in the
    // time window and with floor stops, waits out the delay at a stop, picks
    // the next stop (GameRandom's RandMod of the floor count times the floor
    // spacing), moves towards it and places the node at the rest position
    // plus the offset on the axis. True.
    bool isActiveNow() override;
    // slot 24: MA 0x00122bf0 MAModSubObject::ShouldRun (inherited).

    // +0x20 slot 0: MA 0x0014f2d0 MAModSubObjectElevator::SaveProperties
    // (ElevatorYOffset, ElevatorFloorStop int32, ElevatorMaxSpeed,
    // ElevatorMinSpeed, ElevatorNextStop, ElevatorCurOffset floats,
    // ElevatorFloorDelay uint32, ElevatorAxis int32), then the parent's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x0014f7f0 MAModSubObjectElevator::LoadProperties: the
    // same keys, in that order, then the parent's.
    bool loadProperties(const moe::PropertyBag& bag) override;
    // +0x24 slot 0: MA 0x00120940 (the message's type read, nothing done).

    float yOffset() const { return m_yOffset; }
    float maxSpeed() const { return m_maxSpeed; }
    float minSpeed() const { return m_minSpeed; }
    std::int32_t floorStops() const { return m_floorStops; }
    std::uint32_t floorDelay() const { return m_floorDelay; }
    std::uint32_t stopTime() const { return m_stopTime; }
    float nextStop() const { return m_nextStop; }
    float curOffset() const { return m_curOffset; }
    float speed() const { return m_speed; }
    std::int32_t state() const { return m_state; }
    std::int32_t axis() const { return m_axis; }
    const Vec3& rest() const { return m_rest; }

protected:
    float m_yOffset = 0.0f;            // +0xe0 ElevatorYOffset (the travel of all floors)
    float m_maxSpeed = 10.0f;          // +0xe4 ElevatorMaxSpeed (0x41200000)
    float m_minSpeed = 0.05f;          // +0xe8 ElevatorMinSpeed (0x3d4ccccd)
    std::int32_t m_floorStops = 3;     // +0xec ElevatorFloorStop
    std::uint32_t m_floorDelay = 1500; // +0xf0 ElevatorFloorDelay (ms)
    std::uint32_t m_stopTime = 0;      // +0xf4 the game time of the arrival
    float m_nextStop = 0.0f;           // +0xf8 ElevatorNextStop
    float m_curOffset = 0.0f;          // +0xfc ElevatorCurOffset
    float m_speed = 0.0f;              // +0x100 (units per second)
    std::int32_t m_state = kChoosing;  // +0x104
    std::int32_t m_axis = 1;           // +0x108 ElevatorAxis (0 x, 1 y, 2 z)
    Vec3 m_rest{};                     // +0x10c the node's position at Reset
};

} // namespace ma::game
