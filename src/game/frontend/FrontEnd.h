#pragma once

// The front end's shared helpers (unit G32; MAMenuMain.cpp's helpers MA
// 0x00084dd0-0x00086150 and MAFrontEnd.cpp's MA 0x000814b0-0x00082c20,
// frontend map 4 and 5): the menu fonts, the popup forms (a dimmed panel
// with a heading, a body and a legend of pad buttons) and the modal message
// box with its own frame loop, the XBE relaunch with the menu state, and the
// function that makes one object of every GoGui class.
//
// The popups are built out of unit G34's components (a colour overlay for
// the panel, text components, image components for the button sprites);
// their fields are set through G32Pending.h while G34 is pending.

#include "engine/gogui/GoGuiComponent.h"
#include "game/frontend/FrontEndTypes.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace ma::engine {
class GoGuiDispatch;
class GoGuiForm;
class mgFont;
class TextWriter;
} // namespace ma::engine

namespace ma::game {

// The style of a popup (0x28 bytes on the caller's stack).
struct PopupStyle {
    // MA 0x00084f00 (named maybe_MAFrontEnd::Helper_84f00; OpenMA:
    // PopupStyle::PopupStyle): a 520 x 340 panel, blending 2, a frame 2
    // pixels in and 2 thick, a black panel at 0xcc, the frame colour
    // (0x1c, 0x3c, 0x46, 0xff), grey texts (0x66, 0x66, 0x66, 0xff).
    PopupStyle();
    // The copy is the compiler's (MA 0x00091f40, filed under unit G38's
    // MAMenuNetLan, is that assignment: every field in turn).

    std::int32_t width;        // +0x00
    std::int32_t height;       // +0x04
    std::int32_t blending;     // +0x08 the panel's "OverlayBlending"
    bool frame;                // +0x0c the panel's "EnableFrame"
    bool panel;                // +0x0d whether the panel component is made
    std::int32_t inset;        // +0x10 "FrameInset", also the text margin
    std::int32_t thickness;    // +0x14 "FrameThickNess"
    ColourBytes panelColour;   // +0x18
    ColourBytes frameColour;   // +0x1c
    ColourBytes bodyColour;    // +0x20
    ColourBytes headingColour; // +0x24
};

// The buttons a popup lists in its legend and a modal box answers to
// (MA 0x000854c0, MA 0x00085d20). The A buttons answer 1, the B buttons 2.
enum PopupButtons : std::uint32_t {
    kPopupOk = 0x01,         // A, text 8
    kPopupA2 = 0x02,         // A, text 0xb9
    kPopupA3 = 0x04,         // A, text 5
    kPopupBack = 0x08,       // B, text 0x1c
    kPopupB2 = 0x10,         // B, text 0xba
    kPopupB3 = 0x20,         // B, text 0x10
    kPopupB4 = 0x40,         // B only (not Back), text 0x7d8a; answers 0x40
    kPopupX = 0x80,          // X, text 0x7d8a; answers 0x80
    kPopupStartOnly = 0x100, // the A buttons answer to Start only
};

// The modal box's frame hook (0x00383880, set by GameSession to its App+8
// interface, MA 0x00084e40): during a game session the box runs the game's
// own frame and draws through it instead of running a frame of its own.
class ModalFrameHook {
public:
    ModalFrameHook(const ModalFrameHook&) = delete;
    ModalFrameHook& operator=(const ModalFrameHook&) = delete;
    // slot 0: one game frame (input, simulation).
    virtual void runFrame() = 0;
    // slot 1 (+0x04): draws the frame with the box's form on top.
    virtual void renderFrame(engine::GoGuiForm* form) = 0;

protected:
    ModalFrameHook() = default;
    ~ModalFrameHook() = default;
};

// The modal box's callback: (form, phase 0 update / 1 before drawing / 2
// after drawing, argument) -> 0 to go on, else the box's answer.
using ModalCallback = std::uint32_t (*)(engine::GoGuiForm* form, int phase, std::uintptr_t arg);

namespace frontend {

// MA 0x00084dd0 MAFrontEnd::GetMenuFontPath, MA 0x00084de0
// MAFrontEnd::GetListFontPath.
inline constexpr const char* kMenuFontPath = "\\Fonts\\English\\EurostileXboxThin16.mgFont";
inline constexpr const char* kListFontPath = "\\Fonts\\English\\ArialUnicodeMSBold14.mgFont";
// The popups' heading font (0x002f0b30).
inline constexpr const char* kHeadingFontPath = "\\Fonts\\English\\EigenstateReg16.mgFont";
const char* menuFontPath();
const char* listFontPath();

// The last popup's layout (0x003838a0, five rectangles: 0 the panel, 1 the
// text area, 2 the heading, 3 the body, 4 the legend row) and pieces
// (0x00383884 the panel, 0x00383888 the heading, 0x0038388c the body,
// 0x00383890 the legend's left edge).
int legendLeft();                              // MA 0x00084df0
const engine::GoGuiRect& popupRect(int index); // MA 0x00084e00
engine::GoGuiComponent* popupPanel();          // MA 0x00084e10
engine::GoGuiComponent* popupHeading();        // MA 0x00084e20
engine::GoGuiComponent* popupBody();           // MA 0x00084e30
// MA 0x00084e40: the modal box's frame hook (null for none).
void setModalFrameHook(ModalFrameHook* hook);
ModalFrameHook* modalFrameHook();
// MA 0x00084e50: 0x00383894, the modal box runs frames of its own even with
// a hook.
void setModalOwnFrames(bool on);

// Small setters the original keeps among the front end's helpers, used by
// other units' screens and components:
// MA 0x00082e80 (named maybe_MASingleHUDScreen::Helper_82e80): a form's
// enabled flag (2) set or cleared.
void setFormEnabled(engine::GoGuiForm* form, bool on);
// MA 0x00082ea0 (named maybe_MASingleHUDScreen::Helper_82ea0): a
// MAComponentList's row count (its rows are 20 bytes).
int listRowCount(engine::GoGuiComponent* list);
// MA 0x00084e60 (named maybe_MAFrontEnd::Helper_84e60): a text component's
// colour of one state, with the alpha as byte * 1/255.
void setTextColour(engine::GoGuiComponent* text, const ColourBytes& colour, int state);
// MA 0x00084eb0 (named maybe_MAFrontEnd::Helper_84eb0): a colour overlay's
// colour, with the alpha as byte * 1/255.
void setOverlayColour(engine::GoGuiComponent* overlay, const ColourBytes& colour);

// MA 0x00084f60 (named MAFrontEnd::GetListFont): the list font's line
// height in pixels; 0 when the font does not load.
int listFontHeight();
// MA 0x00084fc0 MAFrontEnd::GetMenuFont: the menu font (held; the caller
// releases it).
bool menuFont(engine::mgFont** out);

// MA 0x00085150 (named maybe_MAFrontEnd::Helper_85150) with its visitor MA
// 0x00085100: the form's GoGuiComponent (that very class) described
// "legend" with that tab id, pre-order from the root; null when none.
engine::GoGuiComponent* findLegend(engine::GoGuiForm* form, std::uint32_t tabId);

// MA 0x000851a0 MAFrontEnd::CreateTextForm(form, text, colour, font): a
// MAComponentDebugText made in the form and appended to its root's
// children, with the text, the font (the menu font when null) and the
// colour of its normal state. Null when the class cannot be made (OpenMA:
// the original faults).
engine::GoGuiComponent* createTextForm(engine::GoGuiForm* form, std::u16string_view text,
                                       const ColourBytes& colour, const char* fontPath);

// MA 0x00085280 MAFrontEnd::CreateButtonLegend(row, form, writer, text,
// right, fontHeight, sprite, tabId, colour): one entry of a legend, right
// aligned at `right` in the row (its y and height): the form's "legend"
// component of the tab id (made when missing), a text in the list font as
// its child, and with a sprite a 32 x 32 image before the text, centred on
// the font's height. Returns the next entry's right edge (20 pixels left of
// this one).
int createButtonLegend(const engine::GoGuiRect& row, engine::GoGuiForm* form, engine::TextWriter* writer,
                       std::u16string_view text, int right, int fontHeight, const char* sprite,
                       std::uint32_t tabId, const ColourBytes& colour);

// MA 0x000854c0 MAFrontEnd::CreatePopupForm(body, heading, buttons, style,
// dim): a new form centred on the 640 x 480 screen: optionally a full-screen
// black overlay (dim), the style's panel, the heading (one line of 32
// pixels, the heading font) and the body below it, the legend of the
// buttons along the bottom from the right; the layout kept for the getters
// above. The caller owns the form.
engine::GoGuiForm* createPopupForm(const std::optional<std::u16string>& body,
                                   const std::optional<std::u16string>& heading, std::uint32_t buttons,
                                   const PopupStyle* style, bool dim);

// MA 0x00085000 (named maybe_MAFrontEnd::Helper_85000): one drawn frame of
// the modal box: clear, begin, the owner's underlay, the callback's phases
// 1 and 2 around the box's form and the owner's controller overlay, end,
// the 2D batch flushed, present. False when a callback answered (stored in
// `result`); while the controller overlay is up only Game (4) counts.
bool renderModalFrame(std::uint32_t& result, bool controllerRemoved, engine::GoGuiDispatch* owner,
                      engine::GoGuiForm* form, ModalCallback callback, std::uintptr_t arg);

// MA 0x00085d20 MAFrontEnd::RunModalMessageBox(owner, body, heading,
// buttons, style, callback, arg, dim, port): a popup run in a loop of its
// own until one of its buttons is let go on the port (0 any): 1 for the A
// buttons, 2 for the B buttons, 0x40 or 0x80; or the callback's answer. 0
// without buttons. The popup is destroyed before it returns.
std::uint32_t runModalMessageBox(engine::GoGuiDispatch* owner, const std::optional<std::u16string>& body,
                                 const std::optional<std::u16string>& heading, std::uint32_t buttons,
                                 const PopupStyle* style, ModalCallback callback, std::uintptr_t arg, bool dim,
                                 int port);

// MA 0x000814b0 MAFrontEnd::SaveMenuStateForRelaunch: the launch store's
// "menu_start" and "menu_queued" for the menus to come back to, the
// profiles' names, and in a network game the session's keys.
void saveMenuStateForRelaunch();
// MA 0x00081810 MAFrontEnd::RelaunchXbe(cmd): "cmd" stored when not empty,
// the menu state saved, the store serialised and the executable relaunched
// with it (the app's in-process relaunch in OpenMA).
void relaunchXbe(std::string_view cmd);
// MA 0x000818e0 (named maybe_MAFrontEnd::Startup; OpenMA:
// ConstructAllGuiClasses): one object of each of the 87 GoGui classes made
// and destroyed in turn (it keeps the classes linked in the original). Only
// the constructors' and destructors' side effects remain; OpenMA makes the
// classes whose factory is ported. Returns true.
bool constructAllGuiClasses();

} // namespace frontend
} // namespace ma::game
