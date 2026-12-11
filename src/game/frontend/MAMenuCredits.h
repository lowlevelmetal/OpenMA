#pragma once

// MAMenuCredits (RuntimeClass, parent MAGoGuiDispatch; vtable 0x2f2dd8, 27
// slots, 0x74 bytes, descriptor 0x34b174; frontend map 5): the credits, the
// pages \Menus\Credits\Credits00.ggf, Credits01.ggf, ... scrolled up the
// 480-line screen one after the other (two on screen at a time), 24 lines a
// second. Any button let go, a pad inserted or removed, or the last page
// gone ends it (command 6, Close Form).
//
// The pages are taken off the screen's form list: the screen updates and
// draws them itself (update in game frames, renderUnderlay in drawn ones).

#include "core/X87.h"
#include "game/frontend/MAGoGuiDispatch.h"

#include <memory>
#include <vector>

namespace ma::game {

class MAMenuCredits : public MAGoGuiDispatch {
public:
    // The screen's height the pages scroll through (0x1e0) and the float
    // constant the step is scaled by (0x002f2dd4, 480.0f).
    static constexpr std::int32_t kScreenLines = 0x1e0;
    static constexpr float kScrollScale = 480.0f;

    // MA 0x000975c0 MAMenuCredits::ctor: no pages, nothing scrolled, the
    // page time 20 seconds (+0x70, 0x41a00000); the background shown.
    MAMenuCredits();
    // MA 0x00097610 MAMenuCredits::dtor, MA 0x00097700 (deleting): the
    // pages deleted (MA 0x000974b0).
    ~MAMenuCredits() override;
    // MA 0x00097670 MAMenuCredits::Create (0x74 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    static std::uint32_t staticClassId();

    // slot 0 MA 0x00097300 MAMenuCredits::GetRuntimeClass (descriptor 0x34b174)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 5 MA 0x00097510 MAMenuCredits::Update: the pages scrolled (MA
    // 0x00097440), MAGoGuiDispatch::Update, the previous and the current
    // page updated (slot 15); 6 once past the last page, or when a button is
    // let go or a pad comes or goes.
    std::uint32_t update() override;
    // slot 7 MA 0x00097310 MAMenuCredits::RenderUnderlay: GoGuiDispatch's,
    // then the previous and the current page drawn (slot 16).
    void renderUnderlay() override;
    // slot 8 MA 0x00097600 MAMenuCredits::GetDescription.
    const char* description() const override { return "MechAssault Credits Menu"; }
    // slot 13 MA 0x00097850 MAMenuCredits::Open: the scroll reset,
    // MAGoGuiDispatch::Open, the pages loaded (MA 0x000977c0).
    void open() override;
    // slot 14 MA 0x000975b0 MAMenuCredits::Close: the pages deleted,
    // MAGoGuiDispatch::Close.
    void close() override;

    // MA 0x00097370 (named maybe_MAMenuCredits::Helper_97370; OpenMA:
    // ScrollStep): this frame's lines, ftol(((1 / page time) * frame time) *
    // 480 + the carried fraction); the new fraction kept (0x0034b18c is set
    // in retail); the offset in the page advanced, the page counted when it
    // passes 480. Returns minus the lines.
    std::int32_t scrollStep();
    // MA 0x000973e0 (named maybe_MAMenuCredits::Helper_973e0; OpenMA:
    // ShiftComponents): every component from `first` (its siblings and
    // children) with the flag 0x8 moved down by `dy` lines.
    static void shiftComponents(engine::GoGuiComponent* first, std::int32_t dy);
    // MA 0x00097440 (named maybe_MAMenuCredits::Helper_97440; OpenMA:
    // Scroll): the step's lines moved off the previous and the current page.
    void scroll();
    // MA 0x000974b0 (named maybe_MAMenuCredits::Helper_974b0; OpenMA:
    // DeletePages): the pages deleted, none counted.
    void deletePages();
    // MA 0x00097720 (named maybe_MAMenuCredits::LoadForms_97720; OpenMA:
    // LoadPage): the page of the current index loaded, its tree initialised,
    // the first button focused, taken off the form list and appended; false
    // when it does not load.
    bool loadPage();
    // MA 0x000977c0 (named maybe_MAMenuCredits::Helper_977c0; OpenMA:
    // LoadPages): every page loaded in turn and put below the screen (480
    // lines down); the page index back to 0.
    void loadPages();

    std::int32_t page() const { return m_page; }
    std::int32_t pageCount() const { return m_pageCount; }
    std::int32_t offset() const { return m_offset; }
    float fraction() const { return m_fraction; }
    const std::vector<engine::GoGuiForm*>& pages() const { return m_pages; }

    // 0x0034b18c: the fraction is carried (1 in retail).
    static bool carryFraction();
    static void setCarryFraction(bool on);

private:
    engine::GoGuiForm* pageAt(std::int32_t index) const;

    bool m_byte50 = false;                   // +0x50 (cleared by Open; no reader)
    float m_fraction = 0.0f;                 // +0x54
    std::vector<engine::GoGuiForm*> m_pages; // +0x58..+0x60, owned
    std::int32_t m_offset = 0;               // +0x64 lines into the current page
    std::int32_t m_page = 0;                 // +0x68
    std::int32_t m_pageCount = 0;            // +0x6c
    float m_pageSeconds = 20.0f;             // +0x70
};

} // namespace ma::game
