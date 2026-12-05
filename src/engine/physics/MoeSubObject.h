#pragma once

// MoeSubObject (MoeClassInfo 0x00350ffc, 0x80 bytes, vtables 0x003204e0,
// 0x003204d4 at +0x20, 0x003204cc at +0x24): a named part of a model (a
// turret, a door, a light) that sub-object modifiers act on; the levels
// store it as the unregistered "CSubObjectNode", which the entity library
// remaps to this class (local/re/maps/subobj.md, objects.md 6).

#include "engine/moe/MoeEntity.h"

#include <memory>
#include <string>

namespace ma::engine {

class MoeSubObject : public MoeEntity {
public:
    // MA 0x002165d0 MoeSubObject::MoeSubObject: MoeEntity's, an empty name,
    // flags | 0x100.
    MoeSubObject();
    // MA 0x002166a0 MoeSubObject::Create (0x80 bytes from the "Moe\MoeEntity"
    // heap in the original; the port uses the C++ allocator, as unit E15's
    // classes do).
    static std::unique_ptr<MoeEntity> create();

    // slot 1 (+0x04) MA 0x00216750 (scalar deleting), MA 0x00216640 (the
    // destructor).
    ~MoeSubObject() override;
    // slots 2, 3, 7, 9, 10: MA 0x00070e90, 0x00070d30, 0x00127c00,
    // 0x00070d10, 0x00070d20 (MoeEntity's bodies).
    // slot 4 (+0x10) MA 0x00216500 (unnamed): "Sub Object".
    const char* typeName() const override;
    // slot 14 (+0x38) MA 0x002167d0 (unnamed; OpenMA: MoeSubObject::CopyFrom):
    // the name (unless src is this entity), then MoeEntity's.
    void copyFrom(const MoeEntity& src, bool keepIdentity) override;
    // slots 16-18 (the editor's: MA 0x00216510, 0x00216770, 0x00216590) are
    // not ported.
    // slot 20 (+0x50) MA 0x002164f0 MoeSubObject::GetClassInfo
    const moe::ClassInfo* classInfo() const override;

    // +0x20 slot 0: MA 0x00216820 MoeSubObject::SaveProperties (SubObjectName,
    // a string), then MoeEntity's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x002168d0 MoeSubObject::LoadProperties.
    bool loadProperties(const moe::PropertyBag& bag) override;

    // +0x24 slot 0: MA 0x00216570 (unnamed; OpenMA:
    // MoeSubObject::HandleMessage): MoeEntity's (MA 0x0006d990), then the
    // message's type read again (MA 0x00071640) and dropped. The same body
    // fills the slot of MANoIteration, MAModifierHolder and MASeldomIterate.
    void handleMessage(MoeMsg& msg) override;
    // +0x24 slot 1: MA 0x0006dcc0 (MoeEntity's).

    const std::string& name() const { return m_name; }
    void setName(const std::string& name) { m_name = name; }

protected:
    std::string m_name; // +0x74 (SubObjectName)
};

} // namespace ma::engine
