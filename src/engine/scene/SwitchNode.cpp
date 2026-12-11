#include "engine/scene/SwitchNode.h"

#include "core/X87.h"
#include "fmt/IniFile.h"

#include <cstddef>

namespace ma::engine {

using namespace node_flags;

// --- SwitchNode ---------------------------------------------------------------------

// MA 0x000581b0 SwitchNode::SwitchNode
SwitchNode::SwitchNode() {
    m_type = static_cast<std::int32_t>(SceneNodeType::SwitchBasic);
    m_name = "Switch";
}

// MA 0x00057f60 (the body), MA 0x00058060 (slot 0, scalar deleting)
SwitchNode::~SwitchNode() = default;

// MA 0x00058020 SwitchNode::AddChild
bool SwitchNode::addChild(SceneNode* child) {
    const bool added = SceneNode::addChild(child);
    setActiveFlag(false, child);
    return added;
}

// MA 0x00058230 SwitchNode::Clone. The original calls CopyFrom on what the
// allocation gave and returns it whatever CopyFrom answers.
SceneNode* SwitchNode::clone() {
    auto* node = new SwitchNode();
    node->copyFrom(*this);
    return node;
}

// MA 0x00057f80 SwitchNode::CopyFrom. Called only with switch nodes (Clone).
bool SwitchNode::copyFrom(const SceneNode& other) {
    SceneNode::copyFrom(other);
    m_selected = static_cast<const SwitchNode&>(other).m_selected;
    return true;
}

// MA 0x00058080 SwitchNode::GetChildCount
std::int32_t SwitchNode::childCount(std::int32_t mode) const {
    if (mode == kActiveChildren)
        return m_selected > -1 ? 1 : 0;
    if (mode == kAllChildren)
        return static_cast<std::int32_t>(m_children.size());
    return 0;
}

// MA 0x000580b0 SwitchNode::ChildBegin
void SwitchNode::childBegin(ChildIterator& it, std::int32_t mode) const {
    if (mode == kActiveChildren)
        it = m_selected > -1 ? 0 : m_children.size();
    else if (mode == kAllChildren)
        it = 0;
}

// MA 0x000580f0 SwitchNode::ChildNext
SceneNode* SwitchNode::childNext(ChildIterator& it, std::int32_t mode) const {
    const std::size_t end = m_children.size();
    if (mode == kActiveChildren) {
        // OpenMA: an index past the children (a LOD switch's selection while
        // it has none, see SwitchLODNode::prepare) ends the walk instead of
        // reading past the vector.
        if (it == end || m_selected < 0 || static_cast<std::size_t>(m_selected) >= end) {
            it = end;
            return nullptr;
        }
        it = end;
        return m_children[static_cast<std::size_t>(m_selected)];
    }
    if (mode != kAllChildren) {
        it = end;
        return nullptr;
    }
    if (it >= end)
        return nullptr;
    return m_children[it++];
}

// MA 0x00058150 SwitchNode::Select
bool SwitchNode::select(std::int32_t index) {
    if (index == m_selected)
        return true;
    // OpenMA: indices past the children (see childNext) mark nothing.
    const auto valid = [this](std::int32_t i) {
        return i >= 0 && static_cast<std::size_t>(i) < m_children.size();
    };
    if (m_selected != -1 && valid(m_selected))
        setActiveFlag(false, m_children[static_cast<std::size_t>(m_selected)]);
    m_selected = index;
    if (index != -1 && valid(index))
        setActiveFlag(true, m_children[static_cast<std::size_t>(index)]);
    markDirty();
    updateTransforms(false); // slot 29
    // OpenMA (frame rate): the new child's matrices were last computed when
    // it was last selected (a LOD the camera left long ago, a damage state
    // not shown yet); a drawn frame would blend them from there. The update
    // above put them where they are now, which is where they start.
    if (index != -1 && valid(index))
        settlePreviousWorlds(m_children[static_cast<std::size_t>(index)]);
    return true;
}

// MA 0x00057fb0 SwitchNode::SetActiveFlag
void SwitchNode::setActiveFlag(bool active, SceneNode* node) {
    node->setFlags((node->flags() & ~kActiveInSwitch) | (active ? kActiveInSwitch : 0u));
    ChildIterator it = 0;
    node->childBegin(it, kActiveChildren);
    for (SceneNode* child = node->childNext(it, kActiveChildren); child != nullptr;
         child = node->childNext(it, kActiveChildren))
        setActiveFlag(active, child);
}

void SwitchNode::settlePreviousWorlds(SceneNode* node) {
    node->settlePreviousWorld();
    ChildIterator it = 0;
    node->childBegin(it, kActiveChildren);
    for (SceneNode* child = node->childNext(it, kActiveChildren); child != nullptr;
         child = node->childNext(it, kActiveChildren))
        settlePreviousWorlds(child);
}

// --- SwitchLODNode ------------------------------------------------------------------

// MA 0x00057de0 SwitchLODNode::SwitchLODNode
SwitchLODNode::SwitchLODNode() {
    m_type = static_cast<std::int32_t>(SceneNodeType::SwitchLod);
    m_name = "SwitchLOD";
}

// MA 0x00057b20 (the body), MA 0x00057bb0 (slot 0, scalar deleting)
SwitchLODNode::~SwitchLODNode() = default;

// MA 0x00057d40 SwitchLODNode::AddChild
bool SwitchLODNode::addChild(SceneNode* child) {
    const bool added = SwitchNode::addChild(child);
    buildThresholds();
    return added;
}

// MA 0x00057d60 SwitchLODNode::Detach: the thresholds rebuilt are this
// node's own (its children did not change), as in the original.
bool SwitchLODNode::detach() {
    const bool detached = SceneNode::detach();
    buildThresholds();
    return detached;
}

// MA 0x00057eb0 SwitchLODNode::Clone
SceneNode* SwitchLODNode::clone() {
    auto* node = new SwitchLODNode();
    node->copyFrom(*this);
    return node;
}

// MA 0x00057ad0 SwitchLODNode::CopyFrom (the thresholds through the vector's
// assignment, MA 0x000e99c0). Called only with LOD switches (Clone).
bool SwitchLODNode::copyFrom(const SceneNode& other) {
    SwitchNode::copyFrom(other);
    const auto& lod = static_cast<const SwitchLODNode&>(other);
    m_firstSwitch = lod.m_firstSwitch;
    m_lastSwitch = lod.m_lastSwitch;
    m_hysteresis = lod.m_hysteresis;
    m_thresholds = lod.m_thresholds;
    return true;
}

// MA 0x000579c0 SwitchLODNode::GetInterface
bool SwitchLODNode::getInterface(std::int32_t id, void** out) {
    if (id != 1)
        return false;
    *out = static_cast<RenderItem*>(this);
    return true;
}

// MA 0x00057d80 SwitchLODNode::LoadExtra: the keys are optional (" %f").
bool SwitchLODNode::loadExtra(fmt::IniFile& ini, float version) {
    (void)version;
    ini.scan("first_switch", " %f", &m_firstSwitch);
    ini.scan("last_switch", " %f", &m_lastSwitch);
    ini.scan("hysteresis", " %f", &m_hysteresis);
    buildThresholds();
    return true;
}

// MA 0x00057bd0 SwitchLODNode::BuildThresholds: one squared distance less
// than there are children; the first is first_switch², the others spaced
// evenly in 1 / distance up to last_switch.
void SwitchLODNode::buildThresholds() {
    m_thresholds.clear();
    const std::int32_t count = static_cast<std::int32_t>(m_children.size()) - 1;
    if (count > 0)
        m_thresholds.push_back(static_cast<float>(static_cast<X87>(m_firstSwitch) * m_firstSwitch));
    if (count > 1) {
        const float inverseFirst = static_cast<float>(1.0 / static_cast<X87>(m_firstSwitch));
        const float range = static_cast<float>(inverseFirst - 1.0 / static_cast<X87>(m_lastSwitch));
        const float steps = static_cast<float>(count - 1); // FILD, stored as a float
        for (std::int32_t i = 1; i < count; ++i) {
            const X87 distance = 1.0 / (inverseFirst - (static_cast<X87>(i) / steps) * range);
            m_thresholds.push_back(static_cast<float>(distance * distance));
        }
    }
    if (m_selected < 0 && !m_children.empty())
        m_selected = 0;
    if (m_children.empty())
        m_selected = -1;
}

// MA 0x000579f0 SwitchLODNode::SelectLOD (render item slot 2, called by the
// cull pass with the camera node's position). Comparisons are the
// original's ordered ones: a NaN distance stays on the far side.
bool SwitchLODNode::prepare(const Frustum& frustum, const Vec3& eye) {
    (void)frustum;
    if (!m_enabled)
        return true;
    // The world position as the culling sees it (the game frame's matrix).
    const Vec3 position = worldPosition(); // MA 0x0004c900
    const X87 dx = static_cast<X87>(eye.x) - position.x;
    const X87 dy = static_cast<X87>(eye.y) - position.y;
    const X87 dz = static_cast<X87>(eye.z) - position.z;
    const float distanceSq = static_cast<float>((dz * dz + dx * dx) + dy * dy);
    const std::int32_t count = static_cast<std::int32_t>(m_thresholds.size());
    if (count <= 0) {
        select(count);
        return true;
    }
    const float band = static_cast<float>(static_cast<X87>(m_hysteresis) + 1.0f);
    for (std::int32_t i = 0; i < count; ++i) {
        const X87 threshold = m_thresholds[static_cast<std::size_t>(i)];
        const X87 beyond = distanceSq - band * threshold;
        if (beyond < 0.0) {
            // Inside threshold i: a step back from it only past the band below
            // (d² < (1 - h) t); a current selection of i or i + 1 stays.
            std::int32_t index = i;
            if (!(beyond < -(threshold * m_hysteresis + threshold * m_hysteresis)) &&
                (m_selected == i || m_selected == i + 1))
                index = m_selected;
            select(index);
            return true;
        }
    }
    select(count);
    return true;
}

} // namespace ma::engine
