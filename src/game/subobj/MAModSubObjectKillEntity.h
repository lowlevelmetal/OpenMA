#pragma once

// MAModSubObjectKillEntity (MoeClassInfo 0x0034d1ac, 0xec bytes, vtables
// 0x0030b450, 0x0030b448 at +0x20, 0x0030b440 at +0x24, the node listener
// 0x0030b438 at +0xc4; local/re/maps/subobj.md 5.2): once its time window
// opens (the shipped trees put the delay in StartTime), it deletes its
// target entity, or with KillBranchOnly only the branch it sits in (the
// MoeSubObject parent with all its modifiers) and the bound node. It ends
// collapse sequences, effect entities and wrecks. MAModSubObject::ShouldRun
// never culls it by distance.

#include "game/subobj/MAModSubObject.h"

#include <cstdint>
#include <memory>

namespace ma::engine {
class SceneNode;
}

namespace ma::game {

class MAModSubObjectKillEntity : public MAModSubObject {
public:
    // MA 0x0015b3f0 MAModSubObjectKillEntity::MAModSubObjectKillEntity
    // (also inlined in Create): MAModSubObject's; no delay, the whole
    // entity. (The first-frame flag is left to Reset.)
    MAModSubObjectKillEntity();
    // MA 0x0015b5b0 MAModSubObjectKillEntity::Create (0xec bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x0015b6a0 MAModSubObjectKillEntity::`scalar deleting dtor',
    // MA 0x0015b430 MAModSubObjectKillEntity::~MAModSubObjectKillEntity; the
    // listener's slot 0 MA 0x0015b5a0.
    ~MAModSubObjectKillEntity() override;
    // slot 2: MA 0x001647d0 MAModSubObject::ResolveTemplate (inherited).
    // slot 4: MA 0x00122450, "MAModSubObject" (inherited).
    // slot 9 (+0x24) MA 0x0015b460 MAModSubObjectKillEntity::Reset: the
    // parent's; then the first frame is ahead. True.
    bool activate() override;
    // slot 10: MA 0x001440e0 MAModSubObject::OnRemoveShared (inherited).
    // slot 14 (+0x38) MA 0x0015b560 MAModSubObjectKillEntity::CopyFrom:
    // KillBranchOnly (whatever keepIdentity says), then the parent's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x0015b3e0 MAModSubObjectKillEntity::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x0015b4e0 (unnamed): "Kill - Entity".
    const char* targetLabel() const override;
    // slot 22: MA 0x00069c50, the default help text (inherited).
    // slot 23 (+0x5c) MA 0x0015b790 MAModSubObjectKillEntity::Update: inside
    // the time window and with a bound node, the target (or, with
    // KillBranchOnly, the parent sub-object, and the node destroyed) is
    // deleted at the end of the frame. In the editor the node is hidden
    // instead. True.
    bool isActiveNow() override;

    // +0x20 slot 0: MA 0x0015b850 MAModSubObjectKillEntity::SaveProperties
    // (Delay from the schedule's StartTime, uint32; KillBranchOnly, int32),
    // then the parent's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x0015b9d0 MAModSubObjectKillEntity::LoadProperties:
    // the same keys (Delay into +0xe0), the parent's, and then a non-zero
    // Delay becomes StartTime with TimingFlags bit 0.
    bool loadProperties(const moe::PropertyBag& bag) override;

    // MA 0x0015b4f0 MAModSubObjectKillEntity::ShowTreeRecursive(node, show)
    // (editor only): the node and both its visibility bits, then each of its
    // active children's trees.
    static void showTreeRecursive(engine::SceneNode* node, bool show);
    // MA 0x0015b750 MAModSubObjectKillEntity::FindRootNode(node) (editor
    // only): the node and each of its ancestors are hidden (both bits); the
    // topmost is returned.
    static engine::SceneNode* findRootNode(engine::SceneNode* node);

    std::uint32_t delay() const { return m_delay; }
    bool firstFrame() const { return m_firstFrame; }
    bool killBranchOnly() const { return m_killBranchOnly; }

protected:
    std::uint32_t m_delay = 0;     // +0xe0 (key Delay; moved into StartTime at load)
    bool m_firstFrame = false;     // +0xe8 (not set by the constructor; Reset sets it)
    bool m_killBranchOnly = false; // +0xe9
};

} // namespace ma::game
