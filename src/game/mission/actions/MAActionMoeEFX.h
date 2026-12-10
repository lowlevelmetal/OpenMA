#pragma once

// MAActionMoeEFX (MoeClassInfo 0x0034d4bc, 0x78 bytes, vtables 0x0030d6e8,
// 0x0030d6dc at +0x20, 0x0030d6d4 at +0x24): spawns an effect template (an
// MAEffect of the global library) at the position of the point trigger that
// performs it.

#include "game/mission/actions/MAAction.h"

namespace ma::game {

class MAActionMoeEFX : public MAAction {
public:
    // MA 0x0016a2b0 (unnamed; the constructor), inlined in MA 0x0016a4b0:
    // MAAction's, flag 0x8 and no effect.
    MAActionMoeEFX();
    // MA 0x0016a4b0 MAActionMoeEFX::Create (0x78 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x0016a2e0 (scalar deleting), MA 0x0016a1d0 (the destructor)
    ~MAActionMoeEFX() override;
    // slot 4 (+0x10) MA 0x0016a230: "Action Moe EFX".
    const char* typeName() const override;
    // slot 11 (+0x2c) PreActivate: MA 0x0016a300 (named
    // maybe_MAActionMoeEFX::OnRemove): the World's scene manager is read (MA
    // 0x0002fba0, the answer dropped); with an effect id the template is
    // spawned (World::SpawnTemplate: scene nodes and loadouts, not
    // activated), and when that gives an MAEffect its tree is pre-activated
    // (the answer kept) and destroyed at once: a preload of the effect's
    // resources. Answers the base's true (MA 0x001433e0) and-ed with that
    // answer: false when the spawn failed or gave no MAEffect (which is then
    // left alive, as in the original); true without an effect id.
    bool preActivate() override;
    // slot 14 (+0x38) MA 0x0016a1f0 MAActionMoeEFX::CopyFrom: the effect id
    // whatever keepIdentity says, then MAAction's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x0016a1c0 MAActionMoeEFX::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x0016a410 MAActionMoeEFX::Execute: with an effect id
    // and an MATriggerPoint as the source, the template is spawned and
    // activated (World::SpawnTemplate), attached at the end of the level's
    // terrain entity (the first MATerrain of the library's tree, post-order),
    // its body placed at the trigger's position (+0x90) and its corporal flag
    // 0x1000 (a static model) cleared.
    void perform(engine::MoeEntity* source) override;

    // +0x20 slot 0: MA 0x0016a580 MAActionMoeEFX::SaveProperties ("Moe Effect
    // ID", uint32).
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x0016a660 MAActionMoeEFX::LoadProperties.
    bool loadProperties(const moe::PropertyBag& bag) override;

    std::uint32_t effectId() const { return m_effectId; }
    void setEffectId(std::uint32_t id) { m_effectId = id; }

protected:
    std::uint32_t m_effectId = 0; // +0x74 "Moe Effect ID" (a template UID)
};

} // namespace ma::game
