#pragma once

// MATriggerStatCompare (MoeClassInfo 0x0034d69c, 0xa4 bytes, vtables
// 0x0030e6d0, 0x0030e6c8 at +0x20, 0x0030e6c0 at +0x24; local/re/maps/ai.md
// 3.2): fires when a nation statistic, else a global statistic, compares
// with a value (less, equal, greater, not equal). Neither is read when its
// index is negative. The editor slots 16-18 (MA 0x0016fcc0, 0x0016ff50,
// 0x00170030) are not ported.

#include "game/mission/triggers/MATrigger.h"

#include <cstdint>
#include <memory>

namespace ma::game {

class MATriggerStatCompare : public MATrigger {
public:
    // m_nCompare's values.
    enum Compare : std::int32_t {
        kLess = 0,
        kEqual = 1,
        kGreater = 2,
        kNotEqual = 3,
    };

    // MA 0x0016fee0 MATriggerStatCompare::MATriggerStatCompare: MATrigger's;
    // no nation statistic (-1), no global statistic (-1), value 0, compare
    // equal, nation 1; flags | 0x8.
    MATriggerStatCompare();
    // MA 0x00170170 MATriggerStatCompare::Create (0xa4 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x0016ff30 (scalar deleting), MA 0x0016fc20 (the destructor)
    ~MATriggerStatCompare() override;
    // slots 2, 3, 9, 10, 11: MA 0x0016dee0, 0x001025d0, 0x001044c0,
    // 0x00124670, 0x001025c0, as inherited.
    // slot 4 (+0x10) MA 0x0016fcb0 (unnamed): "Trigger Stat Comparison".
    const char* typeName() const override;
    // slot 7 (+0x1c) MA 0x001700e0 MATriggerStatCompare::Update: nothing
    // while idle; a nation statistic (index >= 0) of the nation that
    // compares fires; otherwise a global statistic (index >= 0) that
    // compares fires.
    void update(std::uint32_t dtMs) override;
    // slot 14 (+0x38) MA 0x0016fc40 MATriggerStatCompare::CopyFrom: unless
    // keepIdentity the five fields; then MATrigger's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x0016fc10 MATriggerStatCompare::GetClassInfo
    const moe::ClassInfo* classInfo() const override;

    // +0x20 slot 0: MA 0x00170220 MATriggerStatCompare::SaveProperties
    // (m_nStat, m_nGlobalStat, m_nValue, m_nCompare, m_nNation, int32), then
    // MATrigger's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x00170550 MATriggerStatCompare::LoadProperties.
    bool loadProperties(const moe::PropertyBag& bag) override;

    // MA 0x0016fe70 MATriggerStatCompare::Compare(stat, value, how): stat <
    // value, ==, >, !=; any other comparison is false.
    static bool compare(std::int32_t stat, std::int32_t value, std::int32_t how);

    std::int32_t stat() const { return m_stat; }
    void setStat(std::int32_t stat) { m_stat = stat; }
    std::int32_t globalStat() const { return m_globalStat; }
    void setGlobalStat(std::int32_t stat) { m_globalStat = stat; }
    std::int32_t value() const { return m_value; }
    void setValue(std::int32_t value) { m_value = value; }
    std::int32_t comparison() const { return m_compare; }
    void setComparison(std::int32_t how) { m_compare = how; }
    std::int32_t nation() const { return m_nation; }
    void setNation(std::int32_t nation) { m_nation = nation; }

protected:
    std::int32_t m_stat = -1;        // +0x90 m_nStat (a nation statistic, 0..24)
    std::int32_t m_globalStat = -1;  // +0x94 m_nGlobalStat (0..10)
    std::int32_t m_value = 0;        // +0x98 m_nValue
    std::int32_t m_compare = kEqual; // +0x9c m_nCompare
    std::int32_t m_nation = 1;       // +0xa0 m_nNation
};

} // namespace ma::game
