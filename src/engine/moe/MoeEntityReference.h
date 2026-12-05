#pragma once

// MoeEntityReference (MoeClassInfo 0x00350fd4, 0x7c bytes, vtables
// 0x003203b0, 0x003203a8 at +0x20, 0x003203a0 at +0x24; local/re/maps/
// objects.md 6.4): an entity that names another by UID (ReferenceUID), such
// as a building placed from the global library.

#include "engine/moe/MoeEntity.h"

#include <cstdint>
#include <memory>
#include <string>

namespace ma::engine {

class MoeEntityReference : public MoeEntity {
public:
    // MA 0x00214eb0 MoeEntityReference::MoeEntityReference (and its copy
    // inlined in MA 0x00214fe0 Create): MoeEntity's, no reference, flags
    // (flags & ~0x80) | 0x100.
    MoeEntityReference();
    // MA 0x00214fe0 MoeEntityReference::Create (0x7c bytes)
    static std::unique_ptr<MoeEntity> create();

    // slot 1 MA 0x002150d0 (scalar deleting), MA 0x00214ef0 (the destructor)
    ~MoeEntityReference() override;
    // slot 2 (+0x08) MA 0x00215210 MoeEntityReference::ResolveTemplate:
    // MoeEntity's check, then a non-zero ReferenceUID must name an entity of
    // the own library's UID map ("Reference entity could not be found").
    bool validate(void* context, std::string& error) override;
    // slot 3: MA 0x00070d30 (true, as MoeEntity's).
    // slot 4 (+0x10) MA 0x00214f70 (unnamed): "Entity Reference".
    const char* typeName() const override;
    // slots 7, 9, 10: MA 0x00127c00, 0x00070d10, 0x00070d20 (MoeEntity's).
    // slot 12 (+0x30) MA 0x00214fc0 MoeEntityReference::ReplaceSetMember: the
    // reference follows the replacement, then MoeEntity's.
    void replaceSetMember(std::uint32_t oldUid, std::uint32_t newUid) override;
    // slot 14 (+0x38) MA 0x00214f80 MoeEntityReference::CopyFrom: the
    // ReferenceUID (whatever keepIdentity says), then MoeEntity's. (The
    // original asks whether src is a reference and ignores the answer.)
    void copyFrom(const MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00214ea0 MoeEntityReference::GetClassInfo
    const moe::ClassInfo* classInfo() const override;

    // +0x20 slot 0: MA 0x00215130 MoeEntityReference::SaveProperties
    // (ReferenceUID, uint32).
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x00215340 MoeEntityReference::LoadProperties.
    bool loadProperties(const moe::PropertyBag& bag) override;

    // MA 0x00215270 MoeEntityReference::SetReferenced(e): the entity and its
    // UID (0 for none) are kept, and the description becomes e's description
    // followed by "(ref)" (e must not be null there, as in the original).
    void setReferenced(MoeEntity* entity);

    std::uint32_t referenceUid() const { return m_referenceUid; }
    void setReferenceUid(std::uint32_t uid) { m_referenceUid = uid; }
    MoeEntity* referenced() const { return m_referenced; }

protected:
    std::uint32_t m_referenceUid = 0;  // +0x74
    MoeEntity* m_referenced = nullptr; // +0x78
};

} // namespace ma::engine
