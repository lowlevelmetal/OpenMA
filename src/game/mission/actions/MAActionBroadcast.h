#pragma once

// MAActionBroadcast (MoeClassInfo 0x0034d3a4, 0x7c bytes, vtables 0x0030cd38,
// 0x0030cd30 at +0x20, 0x0030cd28 at +0x24): shows a text of the level's
// string tables for a number of seconds, through the application's message
// 0 (App::HandleMessage hands it to the object at App+4). No retail level
// holds one.

#include "game/mission/actions/MAAction.h"

#include <string>

namespace ma::game {

class MAActionBroadcast : public MAAction {
public:
    // MA 0x00166600 (unnamed; the constructor), inlined in MA 0x00166720:
    // MAAction's, flag 0x8 and 3 seconds; the text id is left unset (OpenMA:
    // 0).
    MAActionBroadcast();
    // MA 0x00166720 MAActionBroadcast::Create (0x7c bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x00166640 (scalar deleting), MA 0x001664f0 (the destructor)
    ~MAActionBroadcast() override;
    // slot 4 (+0x10) MA 0x00166550: "Action - Broadcast msg".
    const char* typeName() const override;
    // slot 14 (+0x38) MA 0x00166510 MAActionBroadcast::CopyFrom: the text id
    // and the seconds unless keepIdentity, then MAAction's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x001664e0 MAActionBroadcast::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x001665e0 MAActionBroadcast::Execute: the text
    // (World::GetText) and the seconds to the application's message 0
    // (MA 0x000c7e30). The message's first argument is a `const char16_t*`
    // (OpenMA: the text kept in the action, see m_text), the second the
    // seconds.
    void perform(engine::MoeEntity* source) override;

    // +0x20 slot 0: MA 0x00166800 MAActionBroadcast::SaveProperties
    // (m_nTextID uint32, m_nSeconds int32).
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x00166980 MAActionBroadcast::LoadProperties.
    bool loadProperties(const moe::PropertyBag& bag) override;

    std::uint32_t textId() const { return m_textId; }
    void setTextId(std::uint32_t id) { m_textId = id; }
    std::int32_t seconds() const { return m_seconds; }
    void setSeconds(std::int32_t seconds) { m_seconds = seconds; }

protected:
    std::uint32_t m_textId = 0; // +0x74 m_nTextID
    std::int32_t m_seconds = 3; // +0x78 m_nSeconds
    // OpenMA: the text the application was handed last. The original passes
    // a pointer into the level's string table, valid while the level is
    // loaded; World::GetText answers a copy here, which the action keeps for
    // as long as it lives.
    std::u16string m_text;
};

} // namespace ma::game
