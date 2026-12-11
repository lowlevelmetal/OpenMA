#include "game/units/MAElemental.h"

#include "core/Scalar.h"
#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/moe/MoeMsg.h"
#include "engine/physics/MoePhysicsBody.h"
#include "engine/scene/AnimNode.h"
#include "game/player/DebugDrive.h"
#include "game/player/MAInputMsg.h"
#include "game/units/UnitHelpers.h"

#include <memory>
#include <string>

namespace ma::game {

using engine::classId;
using engine::MoeEntity;

namespace {

// MA 0x002e83ac
constexpr float kZero = 0.0f;

// MA 0x0034cc30: each state's animation name (the first word of each pair;
// the second is the editor's name of its speed). Stand has none.
constexpr const char* kAnimationNames[4] = {nullptr, "walk", "walkfast", "run"};

} // namespace

MAElemental* asElemental(MoeEntity* entity) {
    return entity && entity->isKindOf(classId("MAElemental")) ? static_cast<MAElemental*>(entity) : nullptr;
}

const MAElemental* asElemental(const MoeEntity* entity) {
    return entity && entity->isKindOf(classId("MAElemental")) ? static_cast<const MAElemental*>(entity)
                                                              : nullptr;
}

// MA 0x001379d0 MAElemental::MAElemental
MAElemental::MAElemental() {
    m_flags |= engine::moe_flag::Group; // MoeEntity's 0x8
    m_collisionType = 2;                // +0xb4
}

// MA 0x00137c50 MAElemental::Create
std::unique_ptr<MoeEntity> MAElemental::create() {
    return std::make_unique<MAElemental>();
}

// MA 0x00137880 (the destructor), MA 0x00137a50 (scalar deleting), MA
// 0x001379c0 (the observer's thunk)
MAElemental::~MAElemental() = default;

// MA 0x00137870 MAElemental::GetClassInfo
const moe::ClassInfo* MAElemental::classInfo() const {
    static const moe::ClassInfo* info = engine::moeClassInfo("MAElemental");
    return info;
}

// MA 0x00137910
bool MAElemental::isValidParent(MoeEntity* parent) {
    return unitIsValidParent(*this, parent);
}

// MA 0x00137900
const char* MAElemental::typeName() const {
    return "Elemental";
}

// MA 0x00137970
void MAElemental::update(std::uint32_t dtMs) {
    updateDefense();          // MA 0x00107270
    MACorporal::update(dtMs); // MA 0x000e9530
}

// MA 0x001378b0
bool MAElemental::activate() {
    return MAMover::activate(); // MA 0x00107470
}

// MA 0x00137990
void MAElemental::copyFrom(const MoeEntity& src, bool keepIdentity) {
    MAMover::copyFrom(src, keepIdentity); // MA 0x00105aa0
}

// MA 0x00137980
bool MAElemental::syncModelToBody(std::uint32_t dtMs) {
    return unitSyncModelToBody(*this, dtMs);
}

// MA 0x00137c20
void MAElemental::handleMessage(engine::MoeMsg& msg) {
    MACorporal::handleMessage(msg); // MA 0x00130940
    if (msg.type() == MAInputMsg::kType)
        debugDriveUpdate(*this, static_cast<const MAInputMsg&>(msg)); // MA 0x00137a70 (unit G03)
}

// MA 0x00137d00 (OpenMA: MAElemental::UpdateAnimation): nothing in the
// editor (0x00368630). The speed as a fraction of the maximum (0 when the
// maximum is 0) picks Stand at or below the walk threshold (stopping the
// animation playing, slot 4, the first queued after), Walk at or below the
// run threshold, Run above it. With a node, each frame the state's animation
// is looked up by name (slot 1) and played (slot 3) at weight 1 and its
// speed; Stand has no name and plays nothing.
void MAElemental::updateAfterStep(std::uint32_t /*dtMs*/) {
    if (engine::MoeEntityLibrary::editorMode())
        return;
    engine::MoePhysicsBody* body = m_body;
    if (body == nullptr) // OpenMA: the original's body always exists here
        return;
    const X87 speed = body->state().getSpeed(); // MA 0x0021b0b0
    float fraction = 0.0f;
    if (body->maxSpeed() != kZero)
        fraction = static_cast<float>(speed / body->maxSpeed());
    engine::AnimNode* anim = unitAnimNode(m_modelNode); // +0xac, its interface +0x160
    if (!(math::abs(fraction) > m_walkThreshold)) {     // at or below it, or NaN
        if (m_unknownB0 != 0 && anim != nullptr)        // OpenMA: the interface checked
            anim->stopAnimation(static_cast<std::int32_t>(m_unknownB0), true);
        m_animState = 0;
    } else {
        m_animState = math::abs(fraction) > m_runThreshold ? 3 : 1;
    }
    if (m_node == nullptr)
        return;
    const float rate = m_animRates[static_cast<std::size_t>(m_animState)];
    const char* table = kAnimationNames[static_cast<std::size_t>(m_animState)];
    const std::string name = table != nullptr ? table : "";
    if (name.empty() || anim == nullptr) // OpenMA: the interface checked
        return;
    const std::int32_t handle = anim->findAnimation(name.c_str());
    m_unknownB0 = static_cast<std::uint32_t>(handle); // +0xb0, the animation playing
    if (handle != 0)
        anim->playAnimationIndex(handle, 1.0f, rate);
}

} // namespace ma::game
