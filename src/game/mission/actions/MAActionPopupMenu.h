#pragma once

// MAActionPopupMenu (MoeClassInfo 0x0034d444, 0x80 bytes, vtables 0x0030d2e8,
// 0x0030d2e0 at +0x20, 0x0030d2d8 at +0x24): opens a popup with a caption
// and a body text (text ids of the level's string tables) through the
// application's message 2 (App::HandleMessage, MA 0x00015140, unit G01).
//
// The editor's text choice list (MA 0x00168b30, which walks the text manager
// with the callback MA 0x00168b00) belongs to DeclareAttributes (MA
// 0x00168bb0) and is not ported.

#include "game/mission/actions/MAAction.h"

namespace ma::game {

// The payload of the application's message 2 (the original's 12-byte stack
// record, its address the message's first argument; the second is 0). The
// receiver copies what it needs during the call.
struct PopupMenuMessage {
    std::uint32_t captionTextId = 0; // +0x00
    std::uint32_t bodyTextId = 0;    // +0x04
    bool flag = true;                // +0x08 (MAActionPopupMenu +0x7c; meaning not known)
};

class MAActionPopupMenu : public MAAction {
public:
    // MA 0x00168b60 (unnamed; the constructor), inlined in MA 0x00168d70:
    // MAAction's, flag 0x8, both text ids 0 and +0x7c set.
    MAActionPopupMenu();
    // MA 0x00168d70 MAActionPopupMenu::Create (0x80 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x00168b90 (scalar deleting), MA 0x00168a90 (the destructor)
    ~MAActionPopupMenu() override;
    // slot 4 (+0x10) MA 0x00168af0: "Popup Menu".
    const char* typeName() const override;
    // slot 14 (+0x38) MA 0x00168ab0 MAActionPopupMenu::CopyFrom: the two
    // text ids unless keepIdentity (not +0x7c), then MAAction's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00168a80 MAActionPopupMenu::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x00168d30 MAActionPopupMenu::Execute: with an
    // application (0x368618), its HandleMessage(2, &{caption, body, +0x7c},
    // 0).
    void perform(engine::MoeEntity* source) override;

    // +0x20 slot 0: MA 0x00168e50 MAActionPopupMenu::SaveProperties
    // (CaptionTextID, BodyTextID; uint32).
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x00168fd0 MAActionPopupMenu::LoadProperties.
    bool loadProperties(const moe::PropertyBag& bag) override;

    std::uint32_t captionTextId() const { return m_captionTextId; }
    void setCaptionTextId(std::uint32_t id) { m_captionTextId = id; }
    std::uint32_t bodyTextId() const { return m_bodyTextId; }
    void setBodyTextId(std::uint32_t id) { m_bodyTextId = id; }
    bool flag7c() const { return m_flag7c; }

protected:
    std::uint32_t m_captionTextId = 0; // +0x74 CaptionTextID
    std::uint32_t m_bodyTextId = 0;    // +0x78 BodyTextID
    bool m_flag7c = true;              // +0x7c (no key; only Execute reads it)
};

} // namespace ma::game
