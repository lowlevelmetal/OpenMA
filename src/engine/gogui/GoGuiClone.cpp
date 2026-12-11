#include "engine/gogui/GoGuiClone.h"

#include "core/Log.h"
#include "engine/gogui/GoGuiComponent.h"
#include "engine/gogui/GoGuiForm.h"

#include <string_view>

namespace ma::engine {
namespace {

// The keys a copy does not take from its prototype: the tree links and the
// stream id, which are the copy's own.
constexpr std::string_view kOwnKeys[] = {"CompParent", "CompChild", "CompSibling", "SerializeObj::ID"};

} // namespace

GoGuiComponent* cloneComponent(GoGuiForm& form, GoGuiComponent& prototype, DBNode* parent, bool children,
                               const CloneEdit& edit, const CloneSkip& skip) {
    DBNode* node = form.createNode(prototype.classId());
    GoGuiComponent* copy = node != nullptr ? GoGuiComponent::fromNode(node) : nullptr;
    if (copy == nullptr) {
        log::warn("gogui: {} cannot be copied", prototype.className());
        return nullptr;
    }
    node->setId(form.nextFreeId());
    moe::DBPropertyBag bag;
    prototype.saveProperties(bag);
    moe::DBPropertyBag own;
    for (const auto& [hash, value] : bag.entries()) {
        bool ownKey = false;
        for (std::string_view key : kOwnKeys)
            ownKey |= hash == moe::DBPropertyBag::hashKey(key);
        if (!ownKey)
            own.setByHash(hash, value);
    }
    if (edit)
        edit(prototype, own);
    copy->loadProperties(own);
    node->attachTo(parent != nullptr ? parent : form.root(), true);
    if (children)
        for (DBNode* child = prototype.child(); child != nullptr; child = child->sibling())
            if (GoGuiComponent* c = GoGuiComponent::fromNode(child); c != nullptr && !(skip && skip(*c)))
                cloneComponent(form, *c, copy, true, edit, skip);
    return copy;
}

void offsetComponentTree(GoGuiComponent& component, int dx, int dy) {
    GoGuiRect r = component.viewport();
    r.x += dx;
    r.y += dy;
    component.setViewport(r);
    for (DBNode* child = component.child(); child != nullptr; child = child->sibling())
        if (GoGuiComponent* c = GoGuiComponent::fromNode(child))
            offsetComponentTree(*c, dx, dy);
}

GoGuiComponent* findComponentNamed(DBNode* node, std::string_view name, std::uint32_t classId) {
    if (node == nullptr)
        return nullptr;
    if (GoGuiComponent* c = GoGuiComponent::fromNode(node);
        c != nullptr && c->description() == name && (classId == 0 || c->isKindOf(classId)))
        return c;
    for (DBNode* child = node->child(); child != nullptr; child = child->sibling())
        if (GoGuiComponent* found = findComponentNamed(child, name, classId))
            return found;
    return nullptr;
}

} // namespace ma::engine
