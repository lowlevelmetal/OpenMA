#pragma once

// MoeDamageRange (MoeClassInfo 0x00351024, 0x7c bytes, vtables 0x00320558,
// 0x0032054c at +0x20, 0x00320544 at +0x24): a damage window in percent
// (DamageMinRange, DamageMaxRange) that the levels place under sub-objects
// (Mission01 has five; local/re/maps/mech.md 6.3).

#include "engine/moe/MoeEntity.h"

#include <cstdint>
#include <memory>

namespace ma::engine {

class MoeDamageRange : public MoeEntity {
public:
    // MA 0x002169c0 MoeDamageRange::MoeDamageRange: MoeEntity's, both ends 0.
    MoeDamageRange();
    // MA 0x00216a60 MoeDamageRange::Create (0x7c bytes from the
    // "Moe\MoeEntity" heap in the original; the constructor inlined).
    static std::unique_ptr<MoeEntity> create();

    // slot 1 (+0x04) MA 0x00216b40 MoeDamageRange::`scalar deleting dtor',
    // MA 0x002169f0 (the destructor).
    ~MoeDamageRange() override;
    // slots 2, 3, 7, 9, 10: MoeEntity's bodies (MA 0x00070e90, 0x00070d30,
    // 0x00127c00, 0x00070d10, 0x00070d20).
    // slot 4 (+0x10) MA 0x00216a10 (unnamed): "Damage Range".
    const char* typeName() const override;
    // slot 14 (+0x38) MA 0x00216a20 MoeDamageRange::CopyFrom: both ends, then
    // MoeEntity's.
    void copyFrom(const MoeEntity& src, bool keepIdentity) override;
    // slots 16-18: the editor's (MA 0x00116df0, 0x00070d60, 0x00070d70), not
    // ported.
    // slot 20 (+0x50) MA 0x002169b0 MoeDamageRange::GetClassInfo
    const moe::ClassInfo* classInfo() const override;

    // +0x20 slot 0: MA 0x00216b60 MoeDamageRange::SaveProperties
    // (DamageMinRange, DamageMaxRange, int32), then MoeEntity's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x00216ce0 MoeDamageRange::LoadProperties.
    bool loadProperties(const moe::PropertyBag& bag) override;
    // +0x24 slots 0 and 1: MA 0x00127bf0 (a thunk to MoeEntity's
    // HandleMessage) and MA 0x0006dcc0, MoeEntity's.

    std::int32_t minRange() const { return m_minRange; }
    std::int32_t maxRange() const { return m_maxRange; }
    void setRange(std::int32_t lo, std::int32_t hi) {
        m_minRange = lo;
        m_maxRange = hi;
    }

protected:
    std::int32_t m_minRange = 0; // +0x74 (DamageMinRange)
    std::int32_t m_maxRange = 0; // +0x78 (DamageMaxRange)
};

} // namespace ma::engine
