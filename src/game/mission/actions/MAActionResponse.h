#pragma once

// MAActionResponse (MoeClassInfo 0x0034d534, 0x80 bytes, vtables 0x0030d9f8,
// 0x0030d9f0 at +0x20, 0x0030d9e8 at +0x24): activates or deactivates the
// respond modifiers (MASubObjRespond*, unit G22) of the corporals of a set
// and of an entity, through MACorporal::RequestRespondState.

#include "game/mission/actions/MAAction.h"

namespace ma::game {

class MAActionResponse : public MAAction {
public:
    // MA 0x0016b800 (unnamed; the constructor), inlined in MA 0x0016ba30:
    // MAAction's, flag 0x8, both UIDs 0 and activate.
    MAActionResponse();
    // MA 0x0016ba30 MAActionResponse::Create (0x80 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x0016b830 (scalar deleting), MA 0x0016b6c0 (the destructor)
    ~MAActionResponse() override;
    // slot 2 (+0x08) MA 0x0016bd20 (named maybe_MAActionResponse::PostLoad):
    // MoeEntity's answer, then a named entity ("AI Entity is not found in
    // current database", the AI action's text) and a named set ("Response
    // set does not exist") must exist.
    bool validate(void* context, std::string& error) override;
    // slot 4 (+0x10) MA 0x0016b730: "Action - Object Response".
    const char* typeName() const override;
    // slot 14 (+0x38) MA 0x0016b6e0 MAActionResponse::CopyFrom: the two UIDs
    // and the flag unless keepIdentity, then MAAction's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x0016b6b0 MAActionResponse::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x0016b950 MAActionResponse::Execute: each member of
    // the set, then the entity, that is a corporal with respond states
    // (flag 0x4000000) requests state 1 (activate) or 2 (deactivate).
    void perform(engine::MoeEntity* source) override;

    // +0x20 slot 0: MA 0x0016bb10 MAActionResponse::SaveProperties
    // (ResponseSet uint32, ResponseActivate int32, ActionEntity uint32).
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x0016bdc0 MAActionResponse::LoadProperties
    // (ResponseSet, ActionEntity, ResponseActivate: another order than the
    // save's).
    bool loadProperties(const moe::PropertyBag& bag) override;

    std::uint32_t setUid() const { return m_setUid; }
    void setSetUid(std::uint32_t uid) { m_setUid = uid; }
    std::uint32_t entityUid() const { return m_entityUid; }
    void setEntityUid(std::uint32_t uid) { m_entityUid = uid; }
    bool activateResponse() const { return m_activate; }
    void setActivateResponse(bool on) { m_activate = on; }

protected:
    // The state requested of a corporal (inlined twice in Execute).
    void request(engine::MoeEntity* target) const;

    std::uint32_t m_setUid = 0;    // +0x74 ResponseSet
    std::uint32_t m_entityUid = 0; // +0x78 ActionEntity
    bool m_activate = true;        // +0x7c ResponseActivate
};

} // namespace ma::game
