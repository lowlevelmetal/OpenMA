#include "engine/gogui/GoGuiForm.h"

#include "core/Scalar.h"
#include "core/X87.h"
#include "engine/gogui/E14Pending.h"
#include "engine/gogui/GoGuiComponent.h"

namespace ma::engine {

namespace {

// The d-pad search's state, a stack structure of MA 0x00068b60 handed to
// the visitor MA 0x000688e0. The original keeps the best component in the
// global 0x0036537c (which DBNodeDB::findNode also uses as scratch); the
// port keeps it here.
struct DirectionQuery {
    Vec3 direction;                    // +0x00, normalized
    Vec3 origin;                       // +0x0c, from's centre
    float bestDistance = 0.0f;         // +0x18
    GoGuiComponent* exclude = nullptr; // +0x1c, from
    GoGuiComponent* best = nullptr;    // 0x0036537c
};

// The ref id search's state (MA 0x00068c70; the original's result is the
// global 0x003684dc).
struct RefIdQuery {
    std::uint32_t refId = 0;
    GoGuiComponent* found = nullptr;
};

// MA 0x00068770: the render walk's filter, the component's kVisible.
bool visibleFilter(DBNode* node, std::uintptr_t) {
    const GoGuiComponent* c = GoGuiComponent::fromNode(node);
    return c && c->isVisible();
}

// MA 0x00068790: the update walk's filter, the component's kEnabled.
bool enabledFilter(DBNode* node, std::uintptr_t) {
    const GoGuiComponent* c = GoGuiComponent::fromNode(node);
    return c && c->isEnabled();
}

// MA 0x000687b0: Update (slot 14) on an enabled component.
bool updateVisitor(DBNode* node, std::uintptr_t) {
    GoGuiComponent* c = GoGuiComponent::fromNode(node);
    if (c && c->isEnabled())
        c->update();
    return true;
}

// MA 0x000687e0: Render (slot 13) on a visible component, then the form's
// slot 11 with it.
bool renderVisitor(DBNode* node, std::uintptr_t form) {
    GoGuiComponent* c = GoGuiComponent::fromNode(node);
    if (c && c->isVisible()) {
        c->render();
        reinterpret_cast<GoGuiForm*>(form)->onComponentRendered(c);
    }
    return true;
}

// MA 0x00068820: a focused component becomes normal (MA 0x00069500).
bool unfocusVisitor(DBNode* node, std::uintptr_t) {
    if (GoGuiComponent* c = GoGuiComponent::fromNode(node))
        c->clearFocused();
    return true;
}

// MA 0x00068850: stops at the component with the ref id.
bool refIdVisitor(DBNode* node, std::uintptr_t arg) {
    auto& query = *reinterpret_cast<RefIdQuery*>(arg);
    GoGuiComponent* c = GoGuiComponent::fromNode(node);
    if (c && c->refId() == query.refId) {
        query.found = c;
        return false;
    }
    return true;
}

// MA 0x000688e0 (assembly read): one candidate of the d-pad search.
bool directionVisitor(DBNode* node, std::uintptr_t arg) {
    auto& q = *reinterpret_cast<DirectionQuery*>(arg);
    GoGuiComponent* c = GoGuiComponent::fromNode(node);
    if (!c)
        return true;
    const std::uint32_t flags = c->componentFlags();
    if ((flags & GoGuiComponent::kVisible) == 0 || (flags & GoGuiComponent::kButton) == 0 ||
        c->state() == GoGuiComponent::kStateDisabled || (flags & GoGuiComponent::kEnabled) == 0 ||
        q.exclude == c)
        return true;
    // The projection of the offset on the direction, z term first; spilled
    // as a float across the call to Math::Cos.
    const Vec3& p = c->center();
    const X87 dx = static_cast<X87>(p.x) - q.origin.x;
    const X87 dy = static_cast<X87>(p.y) - q.origin.y;
    const X87 dz = static_cast<X87>(p.z) - q.origin.z;
    const float along = static_cast<float>((dz * q.direction.z + dy * q.direction.y) + dx * q.direction.x);
    // FCOMP and `test ah, 0x41 / jp`: on only when cos <= along, ordered.
    if (!(math::cos(kGoGuiNavigationCone) <= along))
        return true;
    // MA 0x000300e0 Vec3::Sub, then the length (MA 0x00037c20).
    const Vec3 offset = c->center() - q.origin;
    const X87 distance = pending::vector3Length(offset);
    // The first candidate is taken; a later one only when strictly nearer
    // (`test ah, 5 / jnp`: ordered less).
    if (q.best == nullptr || distance < q.bestDistance) {
        q.best = c;
        q.bestDistance = static_cast<float>(distance);
    }
    return true;
}

} // namespace

// MA 0x000689d0 GoGuiForm::ctor
GoGuiForm::GoGuiForm() {
    // MA 0x001f74e0 OBB::Set with a zero centre, the world axes and 0.5
    // half extents.
    m_box.set(Vec3(0.0f, 0.0f, 0.0f), Vec3(1.0f, 0.0f, 0.0f), Vec3(0.0f, 1.0f, 0.0f), Vec3(0.0f, 0.0f, 1.0f),
              0.5f, 0.5f, 0.5f);
    setStreamTypeHash(0);
}

// MA 0x00068760 GoGuiForm::dtor, MA 0x00068880 (deleting)
GoGuiForm::~GoGuiForm() = default;

GoGuiComponent* GoGuiForm::rootComponent() const {
    return GoGuiComponent::fromNode(m_root);
}

// MA 0x00068b30 GoGuiForm::Update
std::uint32_t GoGuiForm::update() {
    if (m_root)
        DBNode::traversePreOrder(m_root, 0, &updateVisitor, &enabledFilter);
    return 0;
}

// MA 0x00068b00 GoGuiForm::Render
void GoGuiForm::render() {
    if (m_root)
        DBNode::traversePreOrder(m_root, reinterpret_cast<std::uintptr_t>(this), &renderVisitor,
                                 &visibleFilter);
}

// MA 0x00068c00 GoGuiForm::SetVisible
void GoGuiForm::setVisible(bool visible) {
    if (visible) {
        m_formFlags |= kVisible;
        return;
    }
    m_formFlags &= ~kVisible;
    if (!m_root)
        return;
    for (DBNode* child = m_root->child(); child;) {
        DBNode* next = child->sibling();
        if (!DBNode::traversePostOrder(child, 0, &unfocusVisitor, nullptr))
            return;
        child = next;
    }
    // The original asks RuntimeObj::IsKindOf of the root and ignores it.
    if (GoGuiComponent* root = rootComponent())
        root->clearFocused();
}

// MA 0x00068c70 GoGuiForm::FindComponentByRefId
GoGuiComponent* GoGuiForm::findComponentByRefId(std::uint32_t refId) {
    if (!m_root)
        return nullptr;
    RefIdQuery query;
    query.refId = refId;
    DBNode::traversePreOrder(m_root, reinterpret_cast<std::uintptr_t>(&query), &refIdVisitor, nullptr);
    return query.found;
}

// MA 0x000688a0
GoGuiComponent* GoGuiForm::findFirstButton() const {
    GoGuiComponent* best = nullptr;
    for (DBNode* node = firstNode(); node; node = node->nextNode()) {
        GoGuiComponent* c = GoGuiComponent::fromNode(node);
        if (!c || !c->isButton())
            continue;
        if (!best || c->tabId() < best->tabId())
            best = c;
    }
    return best;
}

// MA 0x00068b60 (assembly read)
GoGuiComponent* GoGuiForm::findComponentInDirection(GoGuiComponent* from, const Vec3& direction) {
    if (!m_root)
        return nullptr;
    // OpenMA: no search from nothing (the original asks a null `from` for
    // its centre).
    if (!from)
        return nullptr;
    DirectionQuery q;
    q.direction = direction;
    q.direction.normalize(); // MA 0x00037c50; the length is dropped
    q.origin = from->center();
    q.exclude = from;
    q.bestDistance = 0.0f;
    q.best = nullptr;
    DBNode::traversePreOrder(m_root, reinterpret_cast<std::uintptr_t>(&q), &directionVisitor, nullptr);
    return q.best;
}

} // namespace ma::engine
