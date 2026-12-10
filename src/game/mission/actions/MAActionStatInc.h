#pragma once

// MAActionStatInc (MoeClassInfo 0x0034d3cc, 0x80 bytes, vtables 0x0030ce48,
// 0x0030ce3c at +0x20, 0x0030ce34 at +0x24): adds an amount to a statistic of
// the player whose entity set the performing trigger off, and/or to a global
// statistic (MAGlobalStats). No retail level holds one.
//
// The editor's choice lists of the two statistics (MA 0x00166ba0: <none> =
// -1, then the 25 player statistics' names, MA 0x00103080; MA 0x00166bf0:
// <none>, then the 11 global statistics', MA 0x00103070) belong to its
// DeclareAttributes (MA 0x00166c40) and are not ported.

#include "game/mission/actions/MAAction.h"

namespace ma::game {

class MAActionStatInc : public MAAction {
public:
    // MA 0x00166d30 (unnamed; the constructor), inlined in MA 0x00166f10:
    // MAAction's and flag 0x8. The fields are left unset (OpenMA: 0).
    MAActionStatInc();
    // MA 0x00166f10 MAActionStatInc::Create (0x80 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x00166d60 (scalar deleting), MA 0x00166b20 (the destructor)
    ~MAActionStatInc() override;
    // slot 4 (+0x10) MA 0x00166b90: "Action - Stat Increment".
    const char* typeName() const override;
    // slot 14 (+0x38) MA 0x00166b40 MAActionStatInc::CopyFrom: the three
    // fields unless keepIdentity, then MAAction's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00166b10 MAActionStatInc::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x00166e80 MAActionStatInc::Execute: with a stat
    // (not -1) and a trigger as the source, the first entity from the
    // triggering entity up its parents that is exactly an MAPlayer gets
    // AddStat(stat, amount); then with a global stat (not -1), the global
    // statistic becomes Get + amount (and is read once more, the answer
    // dropped).
    void perform(engine::MoeEntity* source) override;

    // +0x20 slot 0: MA 0x00166ff0 MAActionStatInc::SaveProperties (m_nStat,
    // m_nGlobalStat, m_nAmount; int32).
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x00167200 MAActionStatInc::LoadProperties.
    bool loadProperties(const moe::PropertyBag& bag) override;

    std::int32_t stat() const { return m_stat; }
    void setStat(std::int32_t stat) { m_stat = stat; }
    std::int32_t globalStat() const { return m_globalStat; }
    void setGlobalStat(std::int32_t stat) { m_globalStat = stat; }
    std::int32_t amount() const { return m_amount; }
    void setAmount(std::int32_t amount) { m_amount = amount; }

protected:
    std::int32_t m_stat = 0;       // +0x74 m_nStat (-1 none)
    std::int32_t m_globalStat = 0; // +0x78 m_nGlobalStat (-1 none)
    std::int32_t m_amount = 0;     // +0x7c m_nAmount
};

} // namespace ma::game
