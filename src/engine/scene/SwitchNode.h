#pragma once

// The switch nodes (local/re/maps/scene.md 4.5, 4.7):
//
//   SwitchNode    (SWITCHBASIC, type 7; vtable 0x2ec7a0, 47 slots, 0x170
//                  bytes, constructor MA 0x000581b0): one selected child is
//                  "active"; iterating the active children (mode 1) gives
//                  only it, so the others are neither updated, culled nor
//                  drawn.
//   SwitchLODNode (SWITCH and SWITCHLOD, type 8; vtable 0x2ec6a0, 0x190
//                  bytes, constructor MA 0x00057de0): a switch whose child
//                  is chosen by the squared distance to the camera, with
//                  thresholds spaced evenly in 1 / distance between
//                  first_switch and last_switch and a hysteresis band. Its
//                  render item (vtable 0x2ec670 at +0x170) does the choice in
//                  the cull pass (Prepare) and draws nothing itself.
//
// Selecting a child sets bit 14 (kActiveInSwitch) on its subtree and clears
// it on the previous one's; gameplay reads the bit (a sub-object bound to a
// node of an unselected LOD).

#include "engine/scene/RenderItem.h"
#include "engine/scene/SceneNode.h"

#include <cstdint>
#include <vector>

namespace ma::engine {

class SwitchNode : public SceneNode {
public:
    // MA 0x000581b0 SwitchNode::SwitchNode: type 7, name "Switch", nothing
    // selected (-1).
    SwitchNode();
    // MA 0x00057f60 (the destructor's body: the base's), slot 0 MA
    // 0x00058060 (the scalar deleting destructor, a body without a Ghidra
    // function; the Subject's thunk MA 0x00058050 jumps to it).
    ~SwitchNode() override;

    // slot 1 MA 0x00058020 SwitchNode::AddChild: as SceneNode, then bit 14
    // cleared on the new child's subtree.
    bool addChild(SceneNode* child) override;
    // slot 8 MA 0x00058230 SwitchNode::Clone: a new SwitchNode, CopyFrom
    // this.
    SceneNode* clone() override;
    // slot 9 MA 0x00057f80 SwitchNode::CopyFrom: as SceneNode, then the
    // selected index (only the index: the children's bit 14 stay as they
    // are).
    bool copyFrom(const SceneNode& other) override;
    // slot 16 MA 0x00058080 SwitchNode::GetChildCount: mode 1 gives 1 when a
    // child is selected (else 0), mode 2 all the children, any other mode 0.
    std::int32_t childCount(std::int32_t mode) const override;
    // slot 17 MA 0x000580b0 SwitchNode::ChildBegin: mode 1 starts at the
    // first child when one is selected, else at the end; mode 2 at the first
    // child; any other mode leaves the iterator as it is.
    void childBegin(ChildIterator& it, std::int32_t mode) const override;
    // slot 18 MA 0x000580f0 SwitchNode::ChildNext: mode 1 gives the selected
    // child once (the iterator jumps to the end); mode 2 walks all the
    // children; any other mode ends the walk.
    SceneNode* childNext(ChildIterator& it, std::int32_t mode) const override;

    // MA 0x00058150 SwitchNode::Select: when the index changes, bit 14 off
    // on the old child's subtree and on on the new one's, MarkDirty, then
    // UpdateTransforms(false) (slot 29). Returns true. OpenMA (frame rate):
    // the new child's subtree, which was not updated while another child was
    // selected, starts where that update put it (settlePreviousWorlds).
    bool select(std::int32_t index);
    // MA 0x00057fb0 SwitchNode::SetActiveFlag: bit 14 of `node` and, through
    // the active children (mode 1), of its subtree.
    static void setActiveFlag(bool active, SceneNode* node);
    // OpenMA (frame rate): SceneNode::settlePreviousWorld on `node` and,
    // through the active children (mode 1), on its subtree.
    static void settlePreviousWorlds(SceneNode* node);

    std::int32_t selected() const { return m_selected; }

protected:
    std::int32_t m_selected = -1; // +0x160
};

class SwitchLODNode : public SwitchNode, public RenderItem {
public:
    // The defaults (MA 0x00057de0: 0x42200000, 0x43960000, 0x3dcccccd).
    static constexpr float kDefaultFirstSwitch = 40.0f;
    static constexpr float kDefaultLastSwitch = 300.0f;
    static constexpr float kDefaultHysteresis = 0.1f;

    // MA 0x00057de0 SwitchLODNode::SwitchLODNode: type 8, name "SwitchLOD",
    // enabled, the default distances, no thresholds.
    SwitchLODNode();
    // MA 0x00057b20 (the destructor's body), slot 0 MA 0x00057bb0 (the
    // scalar deleting destructor; the Subject's and the render item's thunks
    // MA 0x00057b90, 0x00057ba0).
    ~SwitchLODNode() override;

    // --- SceneNode slots ----------------------------------------------------------------
    // slot 1 MA 0x00057d40 SwitchLODNode::AddChild: SwitchNode's, then
    // BuildThresholds.
    bool addChild(SceneNode* child) override;
    // slot 2 MA 0x00057d60 SwitchLODNode::Detach: SceneNode's, then
    // BuildThresholds (of this node, which has just left its parent).
    bool detach() override;
    // slot 8 MA 0x00057eb0 SwitchLODNode::Clone
    SceneNode* clone() override;
    // slot 9 MA 0x00057ad0 SwitchLODNode::CopyFrom: SwitchNode's, then the
    // three distances and the thresholds.
    bool copyFrom(const SceneNode& other) override;
    // slot 10 MA 0x000579c0 SwitchLODNode::GetInterface: 1 is the render
    // item at +0x170.
    bool getInterface(std::int32_t id, void** out) override;
    // slot 39 MA 0x00057d80 SwitchLODNode::LoadExtra: first_switch,
    // last_switch and hysteresis when present, then BuildThresholds.
    bool loadExtra(fmt::IniFile& ini, float version) override;

    // --- render item slots (vtable 0x2ec670) --------------------------------------------
    // slot 1 MA 0x00011690 (an /OPT:ICF "return true"): nothing to draw.
    bool render() override { return true; }
    // slot 2 MA 0x000579f0 SwitchLODNode::SelectLOD
    bool prepare(const Frustum& frustum, const Vec3& eye) override;
    // slot 3 MA 0x00203230 (the base's "return true")
    // slot 4 MA 0x00071750 (an /OPT:ICF "return true")
    bool renderProjectedShadow(const Mat44& projection) override {
        (void)projection;
        return true;
    }
    // slot 5 MA 0x00011690 (the base's "return true")
    // slot 6 MA 0x001a9fa0 (an /OPT:ICF "return false")
    bool isTransparent() override { return false; }

    // --- non-virtual ------------------------------------------------------------------
    // MA 0x00057bd0 SwitchLODNode::BuildThresholds
    void buildThresholds();

    bool enabled() const { return m_enabled; }
    void setEnabled(bool enabled) { m_enabled = enabled; }
    float firstSwitch() const { return m_firstSwitch; }
    float lastSwitch() const { return m_lastSwitch; }
    float hysteresis() const { return m_hysteresis; }
    void setDistances(float firstSwitch, float lastSwitch, float hysteresis) {
        m_firstSwitch = firstSwitch;
        m_lastSwitch = lastSwitch;
        m_hysteresis = hysteresis;
    }
    const std::vector<float>& thresholds() const { return m_thresholds; }

private:
    bool m_enabled = true;                     // +0x174
    float m_firstSwitch = kDefaultFirstSwitch; // +0x178
    float m_lastSwitch = kDefaultLastSwitch;   // +0x17c
    float m_hysteresis = kDefaultHysteresis;   // +0x180
    std::vector<float> m_thresholds;           // +0x184 squared distances
};

} // namespace ma::engine
