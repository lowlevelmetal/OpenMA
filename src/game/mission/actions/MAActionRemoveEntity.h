#pragma once

// MAActionRemoveEntity (MoeClassInfo 0x0034d494, 0x80 bytes, vtables
// 0x0030d540, 0x0030d534 at +0x20, 0x0030d52c at +0x24): removes an entity
// and the members of a set: a corporal with ShowKillEffect is destroyed
// through an MADestroyedMsg (its destruction effects play), anything else is
// marked for deletion.

#include "game/mission/actions/MAAction.h"

namespace ma::game {

class MAActionRemoveEntity : public MAAction {
public:
    // MA 0x00169a30 (unnamed; the constructor), inlined in MA 0x00169c00:
    // MAAction's, flag 0x8, both UIDs 0 and ShowKillEffect set.
    MAActionRemoveEntity();
    // MA 0x00169c00 MAActionRemoveEntity::Create (0x80 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x00169a60 (scalar deleting), MA 0x00169800 (the destructor)
    ~MAActionRemoveEntity() override;
    // slot 2 (+0x08) MA 0x00169ef0 (named maybe_MAActionRemoveEntity::PostLoad):
    // MoeEntity's answer, then a named entity ("Remove entity is not found in
    // current database") and a named set ("Remove entity set is not found in
    // current database") must exist.
    bool validate(void* context, std::string& error) override;
    // slot 4 (+0x10) MA 0x00169870: "Action Remove Entity".
    const char* typeName() const override;
    // slot 12 (+0x30) MA 0x00169a00 (shared with MAActionAttribute): the set
    // and the entity UID follow the replacement, then MoeEntity's.
    void replaceSetMember(std::uint32_t oldUid, std::uint32_t newUid) override;
    // slot 14 (+0x38) MA 0x00169820 MAActionRemoveEntity::CopyFrom: unless
    // keepIdentity the two UIDs, and ShowKillEffect becomes whether src's
    // entity UID is non-zero (the original reads +0x78 for +0x7c); then
    // MAAction's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x001697f0 MAActionRemoveEntity::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x00169b80 MAActionRemoveEntity::Execute: the entity
    // and the set are looked up first, then the entity is removed, then each
    // member of the set (RemoveOne).
    void perform(engine::MoeEntity* source) override;

    // MA 0x00169950 (unnamed; OpenMA: RemoveOne(entity)): with ShowKillEffect
    // a corporal is sent an MADestroyedMsg (from this action, its +0x18 byte
    // ShowKillEffect) and posted; anything else is marked for deletion
    // (MoeEntity::SetPendingDelete). Nothing for null.
    void removeOne(engine::MoeEntity* entity);

    // +0x20 slot 0: MA 0x00169ce0 MAActionRemoveEntity::SaveProperties
    // (ActionSet, ActionEntity uint32; ShowKillEffect int32).
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x00169f90 MAActionRemoveEntity::LoadProperties.
    bool loadProperties(const moe::PropertyBag& bag) override;

    std::uint32_t setUid() const { return m_setUid; }
    void setSetUid(std::uint32_t uid) { m_setUid = uid; }
    std::uint32_t entityUid() const { return m_entityUid; }
    void setEntityUid(std::uint32_t uid) { m_entityUid = uid; }
    bool showKillEffect() const { return m_showKillEffect; }
    void setShowKillEffect(bool on) { m_showKillEffect = on; }

protected:
    std::uint32_t m_setUid = 0;    // +0x74 ActionSet
    std::uint32_t m_entityUid = 0; // +0x78 ActionEntity
    bool m_showKillEffect = true;  // +0x7c ShowKillEffect
};

} // namespace ma::game
