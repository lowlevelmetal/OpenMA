#pragma once

// OpenMA's own option screens, in the game's Options menu (front end) and
// pause menu (in a mission): Video, Keyboard & Mouse (with Key Bindings) and
// Advanced, the pages of OpenMA's settings model (ui/SettingsModel.h). Not in
// the original, whose only options are its Volume, Controller Options and
// Controller Configuration menus; these follow them:
//
//   * they are GoGui screens (MAGoGuiDispatch) made by the menu stack by
//     class id like the original's (GoGuiManager::registerOpenMADispatch),
//     reached from buttons added to Menus\Options\Options.ggf and
//     Menus\pause\pause.ggf (their activatecommand is the screen's class id),
//     and left with B (the back stack);
//   * their components are copies of the original's own, from its forms on
//     the disc (engine/gogui/GoGuiClone.h): the title, labels and legends of
//     the Volume menu (Menus\Volume\Volume.ggf, in a mission
//     Menus\pause\p_volume.ggf with its dimmed screen and frame), its sliders
//     for ranges, the Controller Options menu's barrels
//     (Menus\ControllerOptions\ControllerOptions.ggf,
//     Menus\pause\p_controller.ggf) for choices and toggles (as its NO/YES barrels), the Options and pause
//     menus' buttons for actions, each with its fonts, colours, highlight
//     sprite and sounds; only the texts are OpenMA's (its own strings: the
//     game's string tables have none for these);
//   * the rows scroll (the screen holds more rows than fit), the focused
//     row's help shows under them;
//   * as the Volume menu: a change applies at once; A on a value accepts the
//     screen's changes (saved to openma.ini) and goes back, B goes back and
//     puts back what the screen found. The Key Bindings screen takes each new
//     binding as it is pressed (A on a cell, then the key; X clears a cell)
//     and keeps them.
//
// The settings model is the app's (setSettings); without one the screens
// show their title only.

#include "game/frontend/MAGoGuiDispatch.h"
#include "ui/SettingsModel.h"

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace ma::engine {
class GoGuiForm;
class GoGuiComponent;
} // namespace ma::engine

namespace ma::game {

namespace openma_menus {

// The settings the screens show (the app's; null for none).
void setSettings(ui::SettingsModel* model);
ui::SettingsModel* settings();

// The class id of a page's screen, the front end's or the pause menu's.
std::uint32_t screenClassId(ui::SettingsPage page, bool inGame);
// Registers the screens' classes with the menu stack (unit G33's
// registration calls it).
void registerScreens();

// The front end's Options menu: VIDEO, KEYBOARD & MOUSE and ADVANCED after
// its own buttons, copies of its first button (36 pixels apart, as its own).
void addOptionsEntries(engine::GoGuiForm* form);
// The pause menu: VIDEO, KEYBOARD & MOUSE and ADVANCED after its VOLUME
// (copies of it, 34 pixels apart, as its own), the buttons below it moved
// down and the box grown downwards.
void addPauseEntries(engine::GoGuiForm* form);

// The text of a menu: upper case (as the original's menus), as UTF-16.
std::u16string menuText(std::string_view utf8, bool upperCase = true);

} // namespace openma_menus

class OpenMAMenuSettings : public MAGoGuiDispatch {
public:
    // The geometry of the list in the 640x480 screen.
    struct Layout {
        int labelLeft = 24;
        int labelRight = 279; // labels are right-justified up to here (the Volume menu's)
        int widgetLeft = 311; // barrels and sliders start here (the Volume menu's sliders)
        int barrelWidth = 262;
        int listTop = 92;
        int rowSpacing = 31;
        int visibleRows = 8;
        int helpTop = 358;
        int helpHeight = 44;
        int helpLeft = 64;
        int helpWidth = 512;
        int legendY = -1; // the legends' row (-1: the template's)
        // A binding row's cells: the first's left edge, the step between them, their widths.
        int cellLeft = 226;
        int cellStep = 124;
        int cellWidth = 118;
        int padCellWidth = 140;
        engine::GoGuiRect box{}; // in a mission, the frame (pause box)
    };
    static Layout layoutFor(ui::SettingsPage page, bool inGame);

    OpenMAMenuSettings(ui::SettingsPage page, bool inGame);
    ~OpenMAMenuSettings() override;

    const moe::ClassInfo& runtimeClass() const override;
    const char* description() const override;
    // The rows kept in step with the settings (the barrels' and sliders'
    // choices into the model, the model's values, enabled rows and texts
    // back), a binding captured or cleared saved, the help of the focused
    // row; then MAGoGuiDispatch::Update.
    std::uint32_t update() override;
    // The template forms loaded, the screen's form built from the page's
    // rows, MAGoGuiDispatch::Open, the first row focused; the settings as
    // they are kept for B.
    void open() override;
    // B (or another screen) without an accept: the settings put back (not on
    // the Key Bindings screen); MAGoGuiDispatch::Close; the form destroyed.
    void close() override;
    // An accept (A on a value, or going on to the Key Bindings): the changes
    // kept and saved.
    void onAccept(engine::GoGuiComponent* component) override;
    // A on an action row runs it and stays (the Key Bindings row answers
    // its screen); on a binding cell the capture starts.
    std::uint32_t onActivate(engine::GoGuiComponent* component) override;
    // Up and down move through the rows (scrolling them), left and right
    // through a binding row's cells; the d-pad's repeat as the original's.
    void handleNavigation() override;
    void navigatePointer(int step) override;
    // A shown row's band (its label and the space about its widget): the
    // row's barrel, slider or button, a binding row's focused cell (else its
    // first), so that pointing at a label focuses its row.
    engine::GoGuiComponent* pointerFocusAt(const Vec2& point) const override;
    void onFocusChanged(engine::GoGuiComponent* from, engine::GoGuiComponent* to) override;
    void bindMenuButtons() override;

    ui::SettingsPage page() const { return m_page; }
    bool inGame() const { return m_inGame; }
    const ui::OptionList& rows() const { return m_options; }
    engine::GoGuiForm* form() const { return m_form; }
    std::size_t rowCount() const { return m_rows.size(); }
    // The focused row and cell, the first row shown.
    int focusedRow() const { return m_focusRow; }
    int focusedCell() const { return m_focusCell; }
    int firstShownRow() const { return m_first; }
    // A row's focusable widget (a barrel, slider or button; a binding row's
    // cell 0-2), null when it has none.
    engine::GoGuiComponent* rowWidget(std::size_t row, int cell = 0) const;
    // A row's root (its label, or the button of an action), null when none.
    engine::GoGuiComponent* rowRoot(std::size_t row) const;
    const std::u16string& helpText() const { return m_helpText; }

private:
    struct Row {
        const ui::Option* option = nullptr;
        engine::GoGuiComponent* root = nullptr;      // the label (moves and hides the row)
        engine::GoGuiComponent* widget = nullptr;    // the barrel, slider or button
        engine::GoGuiComponent* valueText = nullptr; // a slider's value, a text's, a disabled barrel's
        std::array<engine::GoGuiComponent*, 3> cells{};
        int y = 0; // the row's top in the 640x480 screen
        int index = -1;
        int position = -1;
        int enabled = -1;
        std::u16string value;
        std::array<std::u16string, 3> cellText;
        std::vector<std::u16string> items;
        float labelAlpha = 1.0f;
    };
    struct Templates;

    bool build(Templates& t);
    void destroyForm();
    void addRow(Templates& t, const ui::Option& option, std::size_t index);
    void placeRows();
    void scrollToShow(int row);
    void focusRowCell(int row, int cell, bool sound);
    bool rowFocusable(int row) const;
    void moveRows(int step);
    void syncRows();
    void refreshHelp();
    std::u16string cellText(const Row& row, int cell) const;
    int cellOf(const Row& row, const engine::GoGuiComponent* c) const;
    int rowOf(const engine::GoGuiComponent* c, int* cell = nullptr) const;
    void setText(engine::GoGuiComponent* text, const std::u16string& value, std::u16string& last);

    ui::SettingsPage m_page;
    bool m_inGame;
    Layout m_layout;
    engine::GoGuiForm* m_form = nullptr; // owned
    ui::OptionList m_options;
    std::vector<Row> m_rows;
    engine::GoGuiComponent* m_help = nullptr;
    engine::GoGuiComponent* m_scrollUp = nullptr;
    engine::GoGuiComponent* m_scrollDown = nullptr;
    std::u16string m_helpText;
    int m_focusRow = -1;
    int m_focusCell = 0;
    int m_first = 0;
    bool m_committed = false;
    std::unique_ptr<ui::SettingsSnapshot> m_snapshot;
    const input::ChannelState* m_x = nullptr; // the menu device's X (clears a binding cell)
};

} // namespace ma::game
