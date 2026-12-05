#include "engine/scene/RootNode.h"

namespace ma::engine {

// MA 0x00050dd0 RootNode::RootNode
RootNode::RootNode(SceneObserver* observer) : m_observer(observer) {
    m_type = static_cast<std::int32_t>(SceneNodeType::Root);
}

// MA 0x00050e00 RootNode::~RootNode
RootNode::~RootNode() = default;

// MA 0x00050ee0 RootNode::InsertChildRaw
bool RootNode::insertChildRaw(SceneNode* child) {
    m_children.push_back(child);
    child->updateTransforms(true);
    child->attachObserver(m_observer);
    return child->notifyObservers(static_cast<std::int32_t>(SceneEvent::Added));
}

// MA 0x00050ea0 RootNode::RemoveChildRaw
bool RootNode::removeChildRaw(SceneNode* child) {
    if (!SceneNodeBase::removeChildRaw(child))
        return false;
    const bool notified = child->notifyObservers(static_cast<std::int32_t>(SceneEvent::Removed));
    child->detachObserver(m_observer);
    return notified;
}

// MA 0x00050e20 RootNode::UpdateChildren
void RootNode::updateRootChildren(bool force, SDS* sds) {
    (void)sds;
    ChildIterator it = 0;
    childBegin(it, kActiveChildren);
    for (SceneNode* child = childNext(it, kActiveChildren); child != nullptr;
         child = childNext(it, kActiveChildren))
        child->updateTransforms(force);
}

} // namespace ma::engine
