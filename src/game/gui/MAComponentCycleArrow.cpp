#include "game/gui/MAComponentCycleArrow.h"

#include "engine/bootstrap/Registry.h"
#include "engine/gogui/GoGuiForm.h"
#include "engine/movie/Movie.h"
#include "game/gui/G35Pending.h"
#include "game/gui/MAComponentCycle.h"
#include "game/gui/MAComponentCycleMechs.h"
#include "game/gui/MAComponentLink.h"
#include "moe/PropertyBag.h"

namespace ma::game {

namespace pending = pendingG35;

// --- MAComponentCycleArrow ----------------------------------------------------------------------

// MA 0x000ad680 MAComponentCycleArrow::ctor
MAComponentCycleArrow::MAComponentCycleArrow() {
    m_flags |= kNodeFlag1 | kNodeFlag10;
}

// MA 0x000ad5a0 MAComponentCycleArrow::dtor, MA 0x000ad6c0 (deleting)
MAComponentCycleArrow::~MAComponentCycleArrow() = default;

// MA 0x000ad7e0 MAComponentCycleArrow::Create
std::unique_ptr<engine::RuntimeObj> MAComponentCycleArrow::create() {
    return std::make_unique<MAComponentCycleArrow>();
}

std::uint32_t MAComponentCycleArrow::staticClassId() {
    static const std::uint32_t id = engine::classId("MAComponentCycleArrow");
    return id;
}

// MA 0x000ad590 MAComponentCycleArrow::GetRuntimeClass
const moe::ClassInfo& MAComponentCycleArrow::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAComponentCycleArrow");
    return info;
}

// MA 0x000ada80 MAComponentCycleArrow::LoadProperties
bool MAComponentCycleArrow::loadProperties(const moe::DBPropertyBag& bag) {
    using moe::Variant;
    m_upArrow = bag.get("UpArrow", Variant::makeInt32(m_upArrow ? 1 : 0)).asInt32() != 0;
    m_linkedId = bag.get("LinkedID", Variant::makeUInt32(m_linkedId)).asUInt32();
    return MAComponentSprite::loadProperties(bag);
}

// MA 0x000ad950 MAComponentCycleArrow::WriteAttributes
bool MAComponentCycleArrow::saveProperties(moe::DBPropertyBag& bag) {
    using moe::Variant;
    bag.set("UpArrow", Variant::makeInt32(m_upArrow ? 1 : 0));
    bag.set("LinkedID", Variant::makeUInt32(m_linkedId));
    return MAComponentSprite::saveProperties(bag);
}

// MA 0x000ad5c0 MAComponentCycleArrow::Initialize
bool MAComponentCycleArrow::initialize() {
    if (!MAComponentSprite::initialize())
        return false;
    // MA 0x000c32f0 + MA 0x000c3380 (unit G37) with the barrel class 0x003845f8.
    m_linked = (MAComponentLink::setLinkClassFilter(MAComponentCycle::staticClassId()),
                MAComponentLink::findLinked(m_form, m_linkedId));
    return true;
}

// MA 0x000ad600
bool MAComponentCycleArrow::pressedBy(const MAComponentCycle& barrel) const {
    if (m_upArrow) {
        if (barrel.scrollingBack())
            return true;
        if (m_upArrow)
            return false;
    }
    return barrel.scrollingForward();
}

// MA 0x000ad6e0 MAComponentCycleArrow::Update
bool MAComponentCycleArrow::update() {
    if (!MAComponentSprite::update())
        return false;
    const MAComponentCycle* barrel = MAComponentCycle::from(m_linked); // IsKindOf 0x003845f8
    // MA 0x000b85e0, MA 0x000b8830
    if (barrel != nullptr && barrel->takesInput() && barrel->canMove(m_upArrow))
        m_componentFlags |= kVisible;
    else
        m_componentFlags &= ~kVisible;
    if (m_sprite == nullptr)
        return true;
    const bool pressed = barrel != nullptr && pressedBy(*barrel);
    const std::int32_t half = m_sprite->frameCount() / 2; // slot 17
    // OpenMA: a sprite of fewer than two frames (the original divides by
    // zero) keeps its frame.
    if (half == 0)
        return true;
    m_frameInHalf = (m_framesAdvanced + m_frameInHalf) % half;
    const std::int32_t frames = m_sprite->frameCount();
    m_sprite->gotoFrame(((pressed ? half : 0) + m_frameInHalf) % frames); // slot 7
    return true;
}

// --- MAComponentMechSelectionProfile ------------------------------------------------------------

// MA 0x000b7230 MAComponentMechSelectionProfile::ctor
MAComponentMechSelectionProfile::MAComponentMechSelectionProfile() {
    m_flags |= kNodeFlag1 | kNodeFlag10;
}

// MA 0x000b7090 MAComponentMechSelectionProfile::dtor, MA 0x000b7280 (deleting)
MAComponentMechSelectionProfile::~MAComponentMechSelectionProfile() = default;

// MA 0x000b72a0 MAComponentMechSelectionProfile::Create
std::unique_ptr<engine::RuntimeObj> MAComponentMechSelectionProfile::create() {
    return std::make_unique<MAComponentMechSelectionProfile>();
}

std::uint32_t MAComponentMechSelectionProfile::staticClassId() {
    static const std::uint32_t id = engine::classId("MAComponentMechSelectionProfile");
    return id;
}

// MA 0x000b7080 MAComponentMechSelectionProfile::GetRuntimeClass
const moe::ClassInfo& MAComponentMechSelectionProfile::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAComponentMechSelectionProfile");
    return info;
}

// MA 0x000b7500 MAComponentMechSelectionProfile::LoadProperties
bool MAComponentMechSelectionProfile::loadProperties(const moe::DBPropertyBag& bag) {
    m_linkedId = bag.get("LinkedID", moe::Variant::makeUInt32(m_linkedId)).asUInt32();
    return MAComponentSprite::loadProperties(bag);
}

// MA 0x000b7450 MAComponentMechSelectionProfile::WriteAttributes
bool MAComponentMechSelectionProfile::saveProperties(moe::DBPropertyBag& bag) {
    bag.set("LinkedID", moe::Variant::makeUInt32(m_linkedId));
    return MAComponentSprite::saveProperties(bag);
}

// MA 0x000b70b0 MAComponentMechSelectionProfile::Initialize
bool MAComponentMechSelectionProfile::initialize() {
    if (!MAComponentSprite::initialize())
        return false;
    // MA 0x00022b50 DBNodeDB::FindNode(id, inTree). OpenMA: none without a
    // form (the original reads through it).
    m_linked = m_form != nullptr ? m_form->findNode(m_linkedId, true) : nullptr;
    m_framesPerMech = 1;
    if (m_sprite != nullptr) {
        const std::int32_t frames = m_sprite->frameCount() / MAComponentCycleMechs::kMechTypes; // slot 17
        m_framesPerMech = frames > 1 ? frames : 1;
    }
    return true;
}

// MA 0x000b7150 MAComponentMechSelectionProfile::Update
bool MAComponentMechSelectionProfile::update() {
    if (!MAComponentSprite::update())
        return false;
    if (m_sprite == nullptr) {
        m_frameInMech = 0;
        return true;
    }
    if (m_linked != nullptr && m_linked->isKindOf(MAComponentCycleMechs::staticClassId())) // 0x003845dc
        m_firstFrame = static_cast<MAComponentCycle*>(GoGuiComponent::fromNode(m_linked))->selectedValue() *
                       m_framesPerMech; // MA 0x000b9130
    m_frameInMech = (m_framesAdvanced + m_frameInMech) % m_framesPerMech;
    const std::int32_t frames = m_sprite->frameCount();
    // OpenMA: a sprite without frames (the original divides by zero).
    if (frames != 0)
        m_sprite->gotoFrame((m_firstFrame + m_frameInMech) % frames); // slot 7
    return true;
}

} // namespace ma::game
