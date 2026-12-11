#include "game/fx/MAEffectCluster.h"

#include "core/Scalar.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/physics/MoePhysicsBody.h"
#include "game/world/GameRandom.h"
#include "moe/PropertyBag.h"

#include <bit>

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using moe::Variant;

namespace {

// The quarter turn added to the heading (MA 0x002fb20c) and the degrees to
// radians factor (MA 0x002ea128, 0x3c8efa35), as stored.
constexpr float kQuarterTurn = 90.0f;
constexpr float kDegToRadStored = std::bit_cast<float>(0x3c8efa35u);
// The heading range of a spawned effect (0x43b40000).
constexpr float kFullTurn = 360.0f;

} // namespace

// MA 0x00123ae0 MAEffectCluster::MAEffectCluster
MAEffectCluster::MAEffectCluster() = default;

// MA 0x00123b40 (scalar deleting), MA 0x00123910
MAEffectCluster::~MAEffectCluster() = default;

// MA 0x00123e80 MAEffectCluster::Create
std::unique_ptr<MoeEntity> MAEffectCluster::create() {
    return std::make_unique<MAEffectCluster>();
}

// MA 0x00123a50
const char* MAEffectCluster::typeName() const {
    return "3D Effect Cluster";
}

// MA 0x00123900 MAEffectCluster::GetClassInfo
const moe::ClassInfo* MAEffectCluster::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAEffectCluster");
    return info;
}

// MA 0x00123940 MAEffectCluster::Activate
bool MAEffectCluster::activate() {
    if (!MAEffect::activate()) // MA 0x00130820
        return false;
    m_remaining = m_numberOfEffects;
    m_nextTime = 0.0f;
    return true;
}

// MA 0x00123a60 MAEffectCluster::CopyFromTemplate. The original asks
// IsKindOf(MAEffectCluster) of the source and ignores the answer. OpenMA:
// the fields are copied only from an MAEffectCluster.
void MAEffectCluster::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(classId("MAEffectCluster"))) {
        const auto& s = static_cast<const MAEffectCluster&>(src);
        m_effectUid = s.m_effectUid;
        m_linearSpacing = s.m_linearSpacing;
        m_numberOfEffects = s.m_numberOfEffects;
        m_spacingTime = s.m_spacingTime;
        m_initialDelay = s.m_initialDelay;
    }
    MAEffect::copyFrom(src, keepIdentity); // MA 0x00130970
}

// MA 0x00123cf0 MAEffectCluster::Update: with no effect left to spawn the
// cluster deletes itself (and skips MAEffect's update). Once the game time
// (as a float) is past the next time: the first time it only starts the
// initial delay; later it detaches, sets the next time from the double game
// time, and spawns one effect (slot 29) at
//     position + d * (sin a, 0, cos a),  a = (heading + 90) degrees,
//     d = Number * Spacing / 2 - remaining * Spacing,
// with a GameRandom heading in [0, 360), then counts it. MAEffect's update
// follows.
void MAEffectCluster::update(std::uint32_t dtMs) {
    if (m_remaining == 0) {
        setPendingDelete(true); // MA 0x0006d6a0
        return;
    }
    const Timer& timer = engine::gameTimer();
    const float now = static_cast<float>(timer.gameTime());
    if (m_nextTime < now) {
        if (m_nextTime == 0.0f) {
            m_nextTime = static_cast<float>(static_cast<X87>(now) + m_initialDelay);
            MAEffect::update(dtMs); // MA 0x001312f0
            return;
        }
        detach(); // MA 0x00130950
        m_nextTime = static_cast<float>(timer.gameTime() + static_cast<X87>(m_spacingTime));
        Vec3 at = position(); // MA 0x000e7700
        const X87 half = static_cast<X87>(m_numberOfEffects) * m_linearSpacing * 0.5f;
        const X87 back = static_cast<X87>(m_remaining) * m_linearSpacing;
        const float d = static_cast<float>(half - back);
        // The body's heading, read twice (MA 0x000e5e30 each time). OpenMA:
        // 0 without a body (the original reads through it).
        const engine::MoePhysicsBody* body = physicsBody();
        const float heading = body ? body->state().heading : 0.0f; // body +0x74
        const float a1 = static_cast<float>((static_cast<X87>(heading) + kQuarterTurn) * kDegToRadStored);
        at.x = static_cast<float>(math::sin(a1) * d + at.x); // MA 0x001f5a60
        const float a2 = static_cast<float>((static_cast<X87>(heading) + kQuarterTurn) * kDegToRadStored);
        at.z = static_cast<float>(math::cos(a2) * d + at.z); // MA 0x001f5a70
        // MA 0x000c74a0 GameRandom::Get, MA 0x001f7110 MTRandom::RandFloatRange
        const float yaw = static_cast<float>(GameRandom::get().randFloatRange(0.0f, kFullTurn));
        spawnEffect(m_effectUid, at, yaw, 0.0f, 0.0f, false, 0); // slot 29 (+0x74)
        --m_remaining;
    }
    MAEffect::update(dtMs);
}

// MA 0x00123f30 MAEffectCluster::SaveProperties
bool MAEffectCluster::saveProperties(moe::PropertyBag& bag) {
    bag.set("EffectUID", Variant::makeUInt32(m_effectUid));
    bag.set("LinearSpacing", Variant::makeFloat(m_linearSpacing));
    bag.set("NumberOfEffects", Variant::makeUInt32(m_numberOfEffects));
    bag.set("SpacingTime", Variant::makeFloat(m_spacingTime));
    bag.set("InitalDelay", Variant::makeFloat(m_initialDelay));
    return MAEffect::saveProperties(bag); // MA 0x00131490
}

// MA 0x00124270 MAEffectCluster::LoadProperties
bool MAEffectCluster::loadProperties(const moe::PropertyBag& bag) {
    m_effectUid = bag.get("EffectUID", Variant::makeUInt32(m_effectUid)).asUInt32();
    m_linearSpacing = bag.get("LinearSpacing", Variant::makeFloat(m_linearSpacing)).asFloat();
    m_numberOfEffects = bag.get("NumberOfEffects", Variant::makeUInt32(m_numberOfEffects)).asUInt32();
    m_spacingTime = bag.get("SpacingTime", Variant::makeFloat(m_spacingTime)).asFloat();
    m_initialDelay = bag.get("InitalDelay", Variant::makeFloat(m_initialDelay)).asFloat();
    return MAEffect::loadProperties(bag); // MA 0x00131740
}

} // namespace ma::game
