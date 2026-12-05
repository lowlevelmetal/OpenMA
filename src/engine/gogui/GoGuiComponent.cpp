#include "engine/gogui/GoGuiComponent.h"

#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/gogui/GoGuiForm.h"
#include "moe/PropertyBag.h"

#include <algorithm>

namespace ma::engine {

namespace {

// The centre every component's GetCenter writes and returns (0x00368500,
// a function-level static of MA 0x000699f0; its guard bit is 0x0036850c).
Vec3& sharedCenter() {
    static Vec3 center;
    return center;
}

// 32-bit sums of the original's integer coordinates, which wrap.
std::int32_t add32(std::int32_t a, std::int32_t b) {
    return static_cast<std::int32_t>(static_cast<std::uint32_t>(a) + static_cast<std::uint32_t>(b));
}

// left <= x < left + size, the integer bounds loaded exactly (FILD) and
// compared with the float coordinate: ordered, so NaN is outside.
bool spans(std::int32_t left, std::int32_t size, float x) {
    return static_cast<X87>(left) <= x && static_cast<X87>(add32(left, size)) > x;
}

} // namespace

// MA 0x00069bb0 GoGuiComponent::ctor
GoGuiComponent::GoGuiComponent() {
    m_flags |= kNodeFlag10;
}

// MA 0x00069c80 GoGuiComponent::dtor, MA 0x00069d50 GoGuiComponent::ScalarDeletingDtor
GoGuiComponent::~GoGuiComponent() = default;

// MA 0x00069cf0 GoGuiComponent::Create
std::unique_ptr<RuntimeObj> GoGuiComponent::create() {
    return std::make_unique<GoGuiComponent>();
}

std::uint32_t GoGuiComponent::staticClassId() {
    static const std::uint32_t id = engine::classId("GoGuiComponent");
    return id;
}

// MA 0x000693a0 GoGuiComponent::GetRuntimeClass
const moe::ClassInfo& GoGuiComponent::runtimeClass() const {
    static const moe::ClassInfo& info = runtimeClassNamed("GoGuiComponent");
    return info;
}

GoGuiComponent* GoGuiComponent::fromNode(DBNode* node) {
    if (!node || !node->isKindOf(staticClassId()))
        return nullptr;
    return static_cast<GoGuiComponent*>(node);
}

// MA 0x0006aa10 GoGuiComponent::LoadProperties
bool GoGuiComponent::loadProperties(const moe::DBPropertyBag& bag) {
    // Each key's default is the member's current value as a Variant of the
    // key's type; a missing key leaves the member as it is.
    m_activateCommand = bag.get("activatecommand", moe::Variant::makeUInt32(m_activateCommand)).asUInt32();
    // The position is not stored: it centres the viewport (slot 17).
    const Vec3 position = bag.get("position", moe::Variant::makeVec3(m_position)).asVec3();
    setCenter(position);
    m_tabId = bag.get("tab_id", moe::Variant::makeUInt32(m_tabId)).asUInt32();
    m_refId = bag.get("ref_id", moe::Variant::makeUInt32(m_refId)).asUInt32();
    const std::int32_t button = static_cast<std::int32_t>((m_componentFlags >> 5) & 1u);
    if (bag.get("IsButton", moe::Variant::makeInt32(button)).asInt32() != 0)
        m_componentFlags |= kButton;
    else
        m_componentFlags &= ~kButton;
    m_viewportX = bag.get("ViewportX", moe::Variant::makeInt32(m_viewportX)).asInt32();
    m_viewportY = bag.get("ViewportY", moe::Variant::makeInt32(m_viewportY)).asInt32();
    m_viewportWidth = bag.get("ViewportWidth", moe::Variant::makeInt32(m_viewportWidth)).asInt32();
    m_viewportHeight = bag.get("ViewportHeight", moe::Variant::makeInt32(m_viewportHeight)).asInt32();
    m_frozen = bag.get("IsFrozen", moe::Variant::makeInt32(m_frozen ? 1 : 0)).asInt32() != 0;
    return DBNode::loadProperties(bag);
}

// MA 0x00069dd0 GoGuiComponent::SaveProperties (named WriteAttributes before)
bool GoGuiComponent::saveProperties(moe::DBPropertyBag& bag) {
    bag.set("activatecommand", moe::Variant::makeUInt32(m_activateCommand));
    bag.set("position", moe::Variant::makeVec3(m_position));
    bag.set("tab_id", moe::Variant::makeUInt32(m_tabId));
    bag.set("ref_id", moe::Variant::makeUInt32(m_refId));
    bag.set("ViewportX", moe::Variant::makeInt32(m_viewportX));
    bag.set("ViewportY", moe::Variant::makeInt32(m_viewportY));
    bag.set("ViewportWidth", moe::Variant::makeInt32(m_viewportWidth));
    bag.set("ViewportHeight", moe::Variant::makeInt32(m_viewportHeight));
    bag.set("IsButton", moe::Variant::makeInt32(static_cast<std::int32_t>((m_componentFlags >> 5) & 1u)));
    bag.set("IsFrozen", moe::Variant::makeInt32(m_frozen ? 1 : 0));
    return DBNode::saveProperties(bag);
}

// MA 0x000693b0 GoGuiComponent::Initialize
bool GoGuiComponent::initialize() {
    m_state = kStateNormal;
    return true;
}

// MA 0x00069b70 GoGuiComponent::Release
void GoGuiComponent::release() {
    m_listeners.clear();
}

// MA 0x00069b00 GoGuiComponent::SetOwnerForm
void GoGuiComponent::setOwner(DBNodeDB* owner) {
    m_owner = owner;
    m_form = static_cast<GoGuiForm*>(owner);
}

// MA 0x00069720 GoGuiComponent::HitTest (named Slot12 before)
int GoGuiComponent::hitTest(const Vec2& point, bool editMode) const {
    if ((m_componentFlags & kVisible) == 0)
        return kHitNone;
    // The form is the owner (+0x44); its edit flag first, then the
    // component's. OpenMA: a component without a form has no handles (the
    // original reads through the null owner).
    if (editMode && m_owner &&
        (static_cast<const GoGuiForm*>(m_owner)->formFlags() & GoGuiForm::kEditHandles) != 0 &&
        (m_componentFlags & kShowHandles) != 0) {
        for (int handle = kHandleTopLeft; handle <= kHandleLeft; ++handle) {
            const GoGuiRect r = handleRect(handle);
            if (spans(r.x, r.width, point.x) && spans(r.y, r.height, point.y))
                return handle;
        }
    }
    if (spans(m_viewportX, m_viewportWidth, point.x) && spans(m_viewportY, m_viewportHeight, point.y))
        return kHitInside;
    return kHitNone;
}

// MA 0x000699f0 GoGuiComponent::GetCenter
const Vec3& GoGuiComponent::center() const {
    Vec3& c = sharedCenter();
    // FILD width, FMUL 0.5f, FIADD x, FSTP: exact products and integer sums
    // at 53 bits, one rounding to float.
    c.x = static_cast<float>(static_cast<X87>(m_viewportWidth) * 0.5f + static_cast<X87>(m_viewportX));
    c.y = static_cast<float>(static_cast<X87>(m_viewportHeight) * 0.5f + static_cast<X87>(m_viewportY));
    c.z = 0.0f;
    return c;
}

// MA 0x000694c0 GoGuiComponent::SetCenter (named ResetPosition before)
void GoGuiComponent::setCenter(const Vec3& c) {
    m_viewportX = ftol32(static_cast<X87>(c.x) - static_cast<X87>(m_viewportWidth) * 0.5f);
    m_viewportY = ftol32(static_cast<X87>(c.y) - static_cast<X87>(m_viewportHeight) * 0.5f);
}

// MA 0x00069a40 GoGuiComponent::OnFocus (named BroadcastSlot19 before)
void GoGuiComponent::onFocus(int arg) {
    // The original walks begin..end with end read each time.
    for (std::size_t i = 0; i < m_listeners.size(); ++i)
        m_listeners[i]->onFocus(arg);
}

// MA 0x00069a80 GoGuiComponent::OnUnfocus (named BroadcastSlot20 before)
void GoGuiComponent::onUnfocus(int arg) {
    for (std::size_t i = 0; i < m_listeners.size(); ++i)
        m_listeners[i]->onUnfocus(arg);
}

// MA 0x00069ac0 GoGuiComponent::OnStateChanged (named OnParentStateChanged before)
void GoGuiComponent::onStateChanged(std::int32_t oldState, std::int32_t newState) {
    for (std::size_t i = 0; i < m_listeners.size(); ++i)
        m_listeners[i]->onStateChanged(oldState, newState);
}

// MA 0x00069380
void GoGuiComponent::setButton(bool on) {
    if (on)
        m_componentFlags |= kButton;
    else
        m_componentFlags &= ~kButton;
}

// MA 0x00069500
void GoGuiComponent::clearFocused() {
    if (m_state == kStateFocused)
        m_state = kStateNormal;
}

// MA 0x00069510
void GoGuiComponent::setState(std::int32_t state) {
    const std::int32_t old = m_state;
    m_state = state;
    onStateChanged(old, state);
}

// MA 0x00069530
Vec2 GoGuiComponent::handlePoint(int handle) const {
    const std::int32_t left = m_viewportX;
    const std::int32_t top = m_viewportY;
    const std::int32_t right = add32(add32(m_viewportWidth, left), -1);
    const std::int32_t bottom = add32(add32(m_viewportHeight, top), -1);
    const std::int32_t middleX = add32(m_viewportWidth / 2, left);
    const std::int32_t middleY = add32(m_viewportHeight / 2, top);
    const auto point = [](std::int32_t x, std::int32_t y) {
        return Vec2(static_cast<float>(x), static_cast<float>(y));
    };
    switch (handle) {
    case 2:
        return point(left, top);
    case 3:
        return point(middleX, top);
    case 4:
        return point(right, top);
    case 5:
        return point(right, middleY);
    case 6:
        return point(right, bottom);
    case 7:
        return point(middleX, bottom);
    case 8:
        return point(left, bottom);
    case 9:
        return point(left, middleY);
    default:
        return Vec2(0.0f, 0.0f);
    }
}

// MA 0x000696b0
GoGuiRect GoGuiComponent::handleRect(int handle) const {
    const Vec2 p = handlePoint(handle);
    // The size is loaded as an unsigned integer (FILD, plus 2^32 when the
    // sign bit is set), exactly.
    const X87 size = static_cast<X87>(m_handleSize);
    const std::int32_t side = static_cast<std::int32_t>(m_handleSize * 2u);
    return {ftol32(static_cast<X87>(p.x) - size), ftol32(static_cast<X87>(p.y) - size), side, side};
}

// MA 0x00069d70
void GoGuiComponent::addListener(GoGuiComponent* listener) {
    if (std::find(m_listeners.begin(), m_listeners.end(), listener) != m_listeners.end())
        return;
    m_listeners.push_back(listener);
}

// MA 0x00069b10
void GoGuiComponent::removeListener(GoGuiComponent* listener) {
    const auto it = std::find(m_listeners.begin(), m_listeners.end(), listener);
    if (it != m_listeners.end())
        m_listeners.erase(it);
}

} // namespace ma::engine
