#include "game/subobj/MAModSubObjectElevator.h"

#include "core/Scalar.h"
#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/scene/SceneNode.h"
#include "game/world/GameRandom.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using engine::SceneNode;
using moe::Variant;

// MA 0x0014ed70 MAModSubObjectElevator::MAModSubObjectElevator
MAModSubObjectElevator::MAModSubObjectElevator() = default;

// MA 0x0014f220 MAModSubObjectElevator::Create
std::unique_ptr<MoeEntity> MAModSubObjectElevator::create() {
    return std::make_unique<MAModSubObjectElevator>();
}

// MA 0x0014ee10 (scalar deleting), MA 0x0014eb20 (the destructor), the
// listener's MA 0x0014ed60
MAModSubObjectElevator::~MAModSubObjectElevator() = default;

// MA 0x0014eba0 (unnamed)
const char* MAModSubObjectElevator::typeName() const {
    return "MAModSubObjectElevator";
}

// MA 0x0014eb60 (unnamed; OpenMA: Reset). OpenMA: without a bound node the
// rest position stays (the original reads through the null node).
bool MAModSubObjectElevator::activate() {
    if (!MAModSubObject::activate()) // MA 0x00122440
        return false;
    if (SceneNode* bound = node())  // slot 29
        m_rest = bound->position(); // MA 0x0004c200
    return true;
}

// MA 0x0014ecd0 (unnamed). OpenMA: the fields are taken from an elevator
// only (the original asks, ignores the answer and reads src's fields
// whatever src is).
void MAModSubObjectElevator::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(classId("MAModSubObjectElevator"))) {
        const auto& m = static_cast<const MAModSubObjectElevator&>(src);
        m_yOffset = m.m_yOffset;
        m_floorStops = m.m_floorStops;
        m_maxSpeed = m.m_maxSpeed;
        m_minSpeed = m.m_minSpeed;
        m_nextStop = m.m_nextStop;
        m_curOffset = m.m_curOffset;
        m_floorDelay = m.m_floorDelay;
        m_axis = m.m_axis;
    }
    MAModSubObject::copyFrom(src, keepIdentity); // MA 0x001225a0
}

// MA 0x0014eb10 MAModSubObjectElevator::GetClassInfo
const moe::ClassInfo* MAModSubObjectElevator::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAModSubObjectElevator");
    return info;
}

// MA 0x0014ecc0 (unnamed)
const char* MAModSubObjectElevator::targetLabel() const {
    return "Elevator Translate - Node";
}

// MA 0x0014eb50 (unnamed)
const char* MAModSubObjectElevator::helpText() const {
    return "Simulates a moving elevator effect";
}

// MA 0x0014f000 MAModSubObjectElevator::Update. OpenMA: without a bound node
// nothing is placed (the original calls through the null node).
bool MAModSubObjectElevator::isActiveNow() {
    if (!MAModSubObject::isActiveNow() || m_floorStops == 0) // MA 0x00122590
        return true;
    if (m_state == kWaiting) {
        // Unsigned milliseconds since the arrival (0x364608).
        if (engine::gameTimer().gameTimeMs() - m_stopTime < m_floorDelay)
            return true;
        m_state = kChoosing;
    }
    SceneNode* bound = node(); // slot 29
    if (m_state == kChoosing) {
        // MA 0x000c74a0 GameRandom::Get, MA 0x001f70a0 MTRandom::RandMod; the
        // unsigned draw and the signed floor count are loaded as x87 values.
        const std::uint32_t floor = GameRandom::get().randMod(static_cast<std::uint32_t>(m_floorStops));
        m_state = kMoving;
        m_nextStop = static_cast<float>(X87(m_yOffset) / X87(m_floorStops) * X87(floor));
    }
    // MA 0x001f5870 Math::Abs of the difference rounded to float (its
    // argument); within MinSpeed (or at it) the node has arrived, a NaN
    // distance moves on.
    const X87 distance = math::abs(static_cast<float>(X87(m_curOffset) - X87(m_nextStop)));
    if (distance <= X87(m_minSpeed)) {
        m_state = kWaiting;
        m_stopTime = engine::gameTimer().gameTimeMs();
        m_curOffset = m_nextStop;
    } else {
        // The frame time in seconds: the unsigned milliseconds (0x3645f8)
        // times 0.001f (0x2e9b94), rounded to float.
        const float seconds = static_cast<float>(X87(engine::gameTimer().frameDtMs()) * X87(0.001f));
        const float remaining = static_cast<float>(X87(m_nextStop) - X87(m_curOffset));
        m_speed = remaining;
        // Less than MinSpeed away: MinSpeed with the remaining distance's sign
        // (+ for 0 and NaN).
        if (math::abs(remaining) < X87(m_minSpeed))
            m_speed = m_speed < 0.0f ? -m_minSpeed : m_minSpeed;
        // Clamped to [-MaxSpeed, MaxSpeed] (a NaN speed passes).
        float speed = m_speed;
        if (-m_maxSpeed > m_speed)
            speed = -m_maxSpeed;
        else if (m_speed > m_maxSpeed)
            speed = m_maxSpeed;
        m_speed = speed;
        m_curOffset = static_cast<float>(X87(speed) * X87(seconds) + X87(m_curOffset));
    }
    Vec3 position = m_rest;
    switch (m_axis) {
    case 0:
        position.x = static_cast<float>(X87(position.x) + X87(m_curOffset));
        break;
    case 1:
        position.y = static_cast<float>(X87(position.y) + X87(m_curOffset));
        break;
    case 2:
        position.z = static_cast<float>(X87(position.z) + X87(m_curOffset));
        break;
    default:
        break;
    }
    if (bound)
        bound->setPosition(position); // slot 12 (+0x30)
    return true;
}

// MA 0x0014f2d0 MAModSubObjectElevator::SaveProperties
bool MAModSubObjectElevator::saveProperties(moe::PropertyBag& bag) {
    bag.set("ElevatorYOffset", Variant::makeFloat(m_yOffset));
    bag.set("ElevatorFloorStop", Variant::makeInt32(m_floorStops));
    bag.set("ElevatorMaxSpeed", Variant::makeFloat(m_maxSpeed));
    bag.set("ElevatorMinSpeed", Variant::makeFloat(m_minSpeed));
    bag.set("ElevatorNextStop", Variant::makeFloat(m_nextStop));
    bag.set("ElevatorCurOffset", Variant::makeFloat(m_curOffset));
    bag.set("ElevatorFloorDelay", Variant::makeUInt32(m_floorDelay));
    bag.set("ElevatorAxis", Variant::makeInt32(m_axis));
    return MAModSubObject::saveProperties(bag); // MA 0x00122dd0
}

// MA 0x0014f7f0 MAModSubObjectElevator::LoadProperties
bool MAModSubObjectElevator::loadProperties(const moe::PropertyBag& bag) {
    m_yOffset = bag.get("ElevatorYOffset", Variant::makeFloat(m_yOffset)).asFloat();
    m_floorStops = bag.get("ElevatorFloorStop", Variant::makeInt32(m_floorStops)).asInt32();
    m_maxSpeed = bag.get("ElevatorMaxSpeed", Variant::makeFloat(m_maxSpeed)).asFloat();
    m_minSpeed = bag.get("ElevatorMinSpeed", Variant::makeFloat(m_minSpeed)).asFloat();
    m_nextStop = bag.get("ElevatorNextStop", Variant::makeFloat(m_nextStop)).asFloat();
    m_curOffset = bag.get("ElevatorCurOffset", Variant::makeFloat(m_curOffset)).asFloat();
    m_floorDelay = bag.get("ElevatorFloorDelay", Variant::makeUInt32(m_floorDelay)).asUInt32();
    m_axis = bag.get("ElevatorAxis", Variant::makeInt32(m_axis)).asInt32();
    return MAModSubObject::loadProperties(bag); // MA 0x00122fe0
}

} // namespace ma::game
