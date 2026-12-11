#include "game/frontend/OpenMAMenus.h"

#include "core/Log.h"
#include "core/StringUtil.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/gogui/GoGuiClone.h"
#include "engine/gogui/GoGuiComponent.h"
#include "engine/gogui/GoGuiForm.h"
#include "engine/gogui/GoGuiManager.h"
#include "engine/gogui/GoGuiRootComponent.h"
#include "engine/text/TextWriter.h"
#include "game/audio/ChatterBox.h"
#include "game/frontend/MenuInput.h"
#include "game/gui/MAComponentCycle.h"
#include "game/gui/MAComponentCycleArrow.h"
#include "game/gui/MAComponentDebugText.h"
#include "game/gui/MAComponentSlider.h"
#include "game/world/World.h"
#include "input/Channels.h"
#include "input/Pads.h"
#include "platform/Input.h"
#include "platform/Platform.h"
#include "ui/SettingsPages.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>

namespace ma::game {

using engine::DBNode;
using engine::GoGuiComponent;
using engine::GoGuiForm;
using engine::GoGuiRect;
using ui::Option;

namespace {

ui::SettingsModel* g_settings = nullptr;

// The barrels' arrow sprites, up and down (the disc's \Sprites\Controls).
constexpr const char* kSelectionUp = "\\Sprites\\Controls\\SelectionUp.mgv";
constexpr const char* kSelectionDown = "\\Sprites\\Controls\\SelectionDown.mgv";

// --- the screens' classes ---------------------------------------------------------------------

struct ScreenClass {
    ui::SettingsPage page;
    bool inGame;
    const char* name;
    const char* description;
};

constexpr std::array<ScreenClass, 8> kScreens = {{
    {ui::SettingsPage::Video, false, "OpenMAMenuVideo", "OpenMA Video Menu"},
    {ui::SettingsPage::Controls, false, "OpenMAMenuControls", "OpenMA Controls Menu"},
    {ui::SettingsPage::KeyBindings, false, "OpenMAMenuKeyBindings", "OpenMA Key Bindings Menu"},
    {ui::SettingsPage::Advanced, false, "OpenMAMenuAdvanced", "OpenMA Advanced Menu"},
    {ui::SettingsPage::Video, true, "OpenMAMenuInGameVideo", "OpenMA In-Game Video Menu"},
    {ui::SettingsPage::Controls, true, "OpenMAMenuInGameControls", "OpenMA In-Game Controls Menu"},
    {ui::SettingsPage::KeyBindings, true, "OpenMAMenuInGameKeyBindings", "OpenMA In-Game Key Bindings Menu"},
    {ui::SettingsPage::Advanced, true, "OpenMAMenuInGameAdvanced", "OpenMA In-Game Advanced Menu"},
}};

std::size_t screenIndex(ui::SettingsPage page, bool inGame) {
    return static_cast<std::size_t>(page) + (inGame ? 4u : 0u);
}

const std::array<moe::ClassInfo, kScreens.size()>& screenInfos() {
    static const std::array<moe::ClassInfo, kScreens.size()> infos = [] {
        std::array<moe::ClassInfo, kScreens.size()> out{};
        for (std::size_t i = 0; i < kScreens.size(); ++i)
            out[i] = moe::ClassInfo{moe::ClassFamily::Runtime,
                                    kScreens[i].name,
                                    "MAGoGuiDispatch",
                                    engine::classId(kScreens[i].name),
                                    engine::classId("MAGoGuiDispatch"),
                                    sizeof(OpenMAMenuSettings),
                                    0};
        return out;
    }();
    return infos;
}

template <std::size_t I>
std::unique_ptr<engine::RuntimeObj> makeScreen() {
    return std::make_unique<OpenMAMenuSettings>(kScreens[I].page, kScreens[I].inGame);
}

template <std::size_t... I>
void registerAllScreens(std::index_sequence<I...>) {
    (engine::GoGuiManager::registerOpenMADispatch(screenInfos()[I], &makeScreen<I>), ...);
}

// --- texts --------------------------------------------------------------------------------------

std::u16string utf16(std::string_view s) {
    std::u16string out;
    out.reserve(s.size());
    for (std::size_t i = 0; i < s.size();) {
        const auto c = static_cast<unsigned char>(s[i]);
        char32_t cp = c;
        std::size_t n = 1;
        if (c >= 0xf0 && i + 3 < s.size()) {
            cp = ((c & 0x07u) << 18) | ((static_cast<unsigned char>(s[i + 1]) & 0x3fu) << 12) |
                 ((static_cast<unsigned char>(s[i + 2]) & 0x3fu) << 6) |
                 (static_cast<unsigned char>(s[i + 3]) & 0x3fu);
            n = 4;
        } else if (c >= 0xe0 && i + 2 < s.size()) {
            cp = ((c & 0x0fu) << 12) | ((static_cast<unsigned char>(s[i + 1]) & 0x3fu) << 6) |
                 (static_cast<unsigned char>(s[i + 2]) & 0x3fu);
            n = 3;
        } else if (c >= 0xc0 && i + 1 < s.size()) {
            cp = ((c & 0x1fu) << 6) | (static_cast<unsigned char>(s[i + 1]) & 0x3fu);
            n = 2;
        }
        out.push_back(cp > 0xffff ? u'?' : static_cast<char16_t>(cp));
        i += n;
    }
    return out;
}

char16_t upper16(char16_t c) {
    if ((c >= u'a' && c <= u'z') || (c >= 0xe0 && c <= 0xfe && c != 0xf7))
        return static_cast<char16_t>(c - 0x20);
    return c;
}

// A barrel item's text, cut to what its width holds (the font's capitals are about 10 pixels wide).
std::u16string itemText(const std::string& text, int width) {
    std::u16string t = openma_menus::menuText(text);
    const std::size_t most = static_cast<std::size_t>(std::max(4, width / 10));
    if (t.size() > most)
        t = t.substr(0, most - 3) + u"...";
    return t;
}

// The text cut (with "...") to what the component's width holds in its font.
std::u16string fitted(GoGuiComponent* c, std::u16string text) {
    MAComponentDebugText* t = MAComponentDebugText::from(c);
    if (t == nullptr || t->writer() == nullptr)
        return text;
    const int width = c->viewport().width;
    if (engine::measureTextWidth(*t->writer(), text) <= width)
        return text;
    while (text.size() > 1 && engine::measureTextWidth(*t->writer(), text + u"...") > width)
        text.pop_back();
    return text + u"...";
}

// --- the templates' components --------------------------------------------------------------------

GoGuiComponent* findOfClass(DBNode* node, std::uint32_t classId) {
    if (node == nullptr)
        return nullptr;
    if (GoGuiComponent* c = GoGuiComponent::fromNode(node); c != nullptr && c->isKindOf(classId))
        return c;
    for (DBNode* child = node->child(); child != nullptr; child = child->sibling())
        if (GoGuiComponent* found = findOfClass(child, classId))
            return found;
    return nullptr;
}

// The arrows of a form linked (LinkedID) to the component of tab id `tab`.
void findArrows(DBNode* node, std::uint32_t classId, std::uint32_t tab, std::vector<GoGuiComponent*>& out) {
    if (node == nullptr)
        return;
    if (GoGuiComponent* c = GoGuiComponent::fromNode(node); c != nullptr && c->isKindOf(classId)) {
        std::uint32_t linked = 0;
        if (c->isKindOf(MAComponentCycleArrow::staticClassId()))
            linked = static_cast<MAComponentCycleArrow*>(c)->linkedId();
        else if (c->isKindOf(MAComponentSliderArrow::staticClassId()))
            linked = static_cast<MAComponentSliderArrow*>(c)->linkedId();
        if (linked == tab)
            out.push_back(c);
    }
    for (DBNode* child = node->child(); child != nullptr; child = child->sibling())
        findArrows(child, classId, tab, out);
}

// A form loaded as MAGoGuiDispatch::LoadForm loads one (not shown: its components are prototypes).
std::unique_ptr<GoGuiForm> loadTemplate(std::string_view path) {
    auto form = std::make_unique<GoGuiForm>();
    engine::SerializeObj* first = form->loadFile(World::defaultFileManager(), path);
    if (first == nullptr) {
        log::warn("frontend: {} does not load; OpenMA's option screens need it", path);
        return nullptr;
    }
    form->setRoot(static_cast<DBNode*>(first));
    return form;
}

void setVisible(GoGuiComponent* c, bool on) {
    if (c == nullptr)
        return;
    const std::uint32_t f = c->componentFlags();
    c->setComponentFlags(on ? (f | GoGuiComponent::kVisible) : (f & ~GoGuiComponent::kVisible));
}

void setButton(GoGuiComponent* c, bool on) {
    if (c != nullptr)
        c->setButton(on);
}

void placeAt(GoGuiComponent* c, int x, int y, int width, int height) {
    if (c != nullptr)
        c->setViewport({x, y, width, height});
}

void setJustification(GoGuiComponent* c, int horizontal) {
    if (MAComponentDebugText* t = MAComponentDebugText::from(c))
        t->setJustification(horizontal, t->verticalJustification());
}

// The prototype's own focus sprite (its child of the sprite class whose ParentStateRequiredToShow shows it
// while the parent is focused).
GoGuiComponent* focusSpriteOf(GoGuiComponent* button) {
    if (button == nullptr)
        return nullptr;
    for (DBNode* child = button->child(); child != nullptr; child = child->sibling())
        if (GoGuiComponent* c = GoGuiComponent::fromNode(child);
            c != nullptr && str::iequals(c->description(), "FOCUS"))
            return c;
    return nullptr;
}

// The focus sprite of a copied button placed about the area (x, y, width) of its row, as the original's
// sprites sit about theirs: 21 pixels above the row's top, 64 high.
void placeFocus(GoGuiComponent* button, int x, int y, int width) {
    if (GoGuiComponent* focus = focusSpriteOf(button))
        placeAt(focus, x, y - 21, width, 64);
}

} // namespace

// --- openma_menus ---------------------------------------------------------------------------------

namespace openma_menus {

void setSettings(ui::SettingsModel* model) {
    g_settings = model;
}

ui::SettingsModel* settings() {
    return g_settings;
}

std::uint32_t screenClassId(ui::SettingsPage page, bool inGame) {
    return screenInfos()[screenIndex(page, inGame)].id;
}

void registerScreens() {
    registerAllScreens(std::make_index_sequence<kScreens.size()>{});
}

std::u16string menuText(std::string_view utf8, bool upperCase) {
    std::u16string t = utf16(utf8);
    if (upperCase)
        for (char16_t& c : t)
            c = upper16(c);
    return t;
}

namespace {

// Copies of `prototype` (a button with its focus sprite and sound) below `anchor`, `spacing` apart, one per
// (text, command); returns how many were added.
int addEntries(GoGuiForm& form, GoGuiComponent& prototype, const GoGuiComponent& anchor, int spacing,
               std::initializer_list<std::pair<const char*, std::uint32_t>> entries, std::uint32_t firstTab) {
    int n = 0;
    DBNode* parent = prototype.parent() != nullptr ? prototype.parent() : form.root();
    for (const auto& [text, command] : entries) {
        GoGuiComponent* copy = engine::cloneComponent(form, prototype, parent);
        if (copy == nullptr)
            continue;
        ++n;
        engine::offsetComponentTree(*copy, 0, anchor.viewport().y + spacing * n - prototype.viewport().y);
        copy->setActivateCommand(command);
        copy->setTabId(firstTab == 0 ? 0 : firstTab + static_cast<std::uint32_t>(n - 1));
        copy->setDescription(text);
        if (MAComponentDebugText* t = MAComponentDebugText::from(copy))
            t->setTextW(menuText(text));
    }
    return n;
}

} // namespace

void addOptionsEntries(GoGuiForm* form) {
    if (form == nullptr || form->root() == nullptr)
        return;
    // The buttons are the root's children with a tab id: VOLUME 1, CREDITS 2, GAME DEMOS 3.
    GoGuiComponent* first = nullptr;
    GoGuiComponent* last = nullptr;
    for (DBNode* node = form->root()->child(); node != nullptr; node = node->sibling()) {
        GoGuiComponent* c = GoGuiComponent::fromNode(node);
        if (c == nullptr || !c->isButton())
            continue;
        if (first == nullptr || c->tabId() < first->tabId())
            first = c;
        if (last == nullptr || c->tabId() > last->tabId())
            last = c;
    }
    if (first == nullptr || last == nullptr)
        return;
    addEntries(*form, *first, *last, 36,
               {{"Video", screenClassId(ui::SettingsPage::Video, false)},
                {"Keyboard & mouse", screenClassId(ui::SettingsPage::Controls, false)},
                {"Advanced", screenClassId(ui::SettingsPage::Advanced, false)}},
               last->tabId() + 1);
}

void addPauseEntries(GoGuiForm* form) {
    if (form == nullptr || form->root() == nullptr)
        return;
    // The VOLUME OPTIONS button (its command is the in-game volume menu's class id) is the copies' model.
    GoGuiComponent* volume = nullptr;
    std::vector<GoGuiComponent*> buttons;
    std::vector<DBNode*> stack{form->root()};
    while (!stack.empty()) {
        DBNode* node = stack.back();
        stack.pop_back();
        for (DBNode* child = node->child(); child != nullptr; child = child->sibling()) {
            stack.push_back(child);
            GoGuiComponent* c = GoGuiComponent::fromNode(child);
            if (c != nullptr && c->activateCommand() == engine::classId("MAMenuInGameVolume"))
                volume = c;
        }
    }
    if (volume == nullptr || volume->parent() == nullptr)
        return;
    GoGuiComponent* box = GoGuiComponent::fromNode(volume->parent());
    constexpr int kSpacing = 34;
    constexpr int kAdded = 3;
    // What is below VOLUME OPTIONS (QUIT, the legends) moves down to make room.
    const int below = volume->viewport().y;
    for (DBNode* child = volume->parent()->child(); child != nullptr; child = child->sibling())
        if (GoGuiComponent* c = GoGuiComponent::fromNode(child);
            c != nullptr && c != volume && c->viewport().y > below)
            engine::offsetComponentTree(*c, 0, kSpacing * kAdded);
    addEntries(*form, *volume, *volume, kSpacing,
               {{"Video", screenClassId(ui::SettingsPage::Video, true)},
                {"Keyboard & mouse", screenClassId(ui::SettingsPage::Controls, true)},
                {"Advanced", screenClassId(ui::SettingsPage::Advanced, true)}},
               0);
    // The box grows downwards (the current objective is shown above it).
    if (box != nullptr && box != GoGuiComponent::fromNode(form->root())) {
        GoGuiRect r = box->viewport();
        r.height += kSpacing * kAdded;
        box->setViewport(r);
    }
}

} // namespace openma_menus

// --- the screen -----------------------------------------------------------------------------------

// The original's components the screen copies, from its forms.
struct OpenMAMenuSettings::Templates {
    std::unique_ptr<GoGuiForm> volume;  // Volume.ggf / p_volume.ggf
    std::unique_ptr<GoGuiForm> barrels; // ControllerOptions.ggf / p_controller.ggf
    std::unique_ptr<GoGuiForm> buttons; // Options.ggf / pause.ggf
    GoGuiComponent* title = nullptr;
    GoGuiComponent* label = nullptr;
    GoGuiComponent* sliderBkg = nullptr;
    GoGuiComponent* slider = nullptr;
    std::vector<GoGuiComponent*> sliderArrows;
    GoGuiComponent* barrel = nullptr;
    std::vector<GoGuiComponent*> barrelArrows;
    GoGuiComponent* button = nullptr;
    GoGuiComponent* legendA = nullptr;
    GoGuiComponent* legendB = nullptr;
    GoGuiComponent* screenOverlay = nullptr; // in a mission: the dimmed screen
    GoGuiComponent* box = nullptr;           // in a mission: the frame
    GoGuiComponent* smallText = nullptr;     // a legend's text (the list font)
};

OpenMAMenuSettings::Layout OpenMAMenuSettings::layoutFor(ui::SettingsPage page, bool inGame) {
    Layout l;
    if (page == ui::SettingsPage::KeyBindings) {
        l.labelRight = 214;
        l.listTop = 104; // under the column heads
        // A row fewer, so that the list (and its down arrow under it) ends above the help as the others do.
        l.visibleRows = 7;
    }
    if (inGame) {
        l.box = {40, 36, 560, 408};
        l.labelLeft = 44;
        l.helpLeft = 56;
        l.helpWidth = 528;
        l.helpTop = 356;
        l.legendY = 402;
        if (page == ui::SettingsPage::KeyBindings) {
            l.cellStep = 120;
            l.cellWidth = 114;
            l.padCellWidth = 128;
        }
    }
    l.cellLeft = l.labelRight + 12;
    return l;
}

OpenMAMenuSettings::OpenMAMenuSettings(ui::SettingsPage page, bool inGame)
    : m_page(page), m_inGame(inGame), m_layout(layoutFor(page, inGame)) {
    if (inGame) {
        // As MAMenuInGameVolume (MA 0x00097230): the menu device kept, no background, the controllers
        // watched.
        m_resetDeviceOnOpen = false;
        m_showBackground = false;
        m_watchControllers = true;
    } else {
        m_showBackground = true; // as MAMenuVolume (MA 0x000a2fc0)
    }
    m_x = menu_input::bind(input::kChX, 0);
}

OpenMAMenuSettings::~OpenMAMenuSettings() {
    destroyForm();
}

const moe::ClassInfo& OpenMAMenuSettings::runtimeClass() const {
    return screenInfos()[screenIndex(m_page, m_inGame)];
}

const char* OpenMAMenuSettings::description() const {
    return kScreens[screenIndex(m_page, m_inGame)].description;
}

void OpenMAMenuSettings::bindMenuButtons() {
    MAGoGuiDispatch::bindMenuButtons();
    m_x = menu_input::bind(input::kChX, menuDevice());
}

void OpenMAMenuSettings::destroyForm() {
    removeAllForms();
    delete m_form;
    m_form = nullptr;
    m_rows.clear();
    m_help = nullptr;
    m_scrollUp = nullptr;
    m_scrollDown = nullptr;
    m_pointerPressed = nullptr;
    m_pointerSlider = nullptr;
    m_pointerLegend = nullptr;
}

GoGuiComponent* OpenMAMenuSettings::rowWidget(std::size_t row, int cell) const {
    if (row >= m_rows.size())
        return nullptr;
    const Row& r = m_rows[row];
    if (r.option != nullptr && r.option->kind == Option::Kind::Binding)
        return cell >= 0 && cell < 3 ? r.cells[static_cast<std::size_t>(cell)] : nullptr;
    return cell == 0 ? r.widget : nullptr;
}

GoGuiComponent* OpenMAMenuSettings::rowRoot(std::size_t row) const {
    return row < m_rows.size() ? m_rows[row].root : nullptr;
}

int OpenMAMenuSettings::cellOf(const Row& row, const GoGuiComponent* c) const {
    for (int i = 0; i < 3; ++i)
        if (row.cells[static_cast<std::size_t>(i)] == c && c != nullptr)
            return i;
    return row.widget == c && c != nullptr ? 0 : -1;
}

int OpenMAMenuSettings::rowOf(const GoGuiComponent* c, int* cell) const {
    for (std::size_t i = 0; i < m_rows.size(); ++i) {
        const int at = cellOf(m_rows[i], c);
        if (at >= 0) {
            if (cell != nullptr)
                *cell = at;
            return static_cast<int>(i);
        }
    }
    return -1;
}

bool OpenMAMenuSettings::build(Templates& t) {
    const bool game = m_inGame;
    t.volume = loadTemplate(game ? "menus\\pause\\p_volume.ggf" : "menus\\Volume\\Volume.ggf");
    t.barrels = loadTemplate(game ? "menus\\pause\\p_controller.ggf"
                                  : "menus\\ControllerOptions\\ControllerOptions.ggf");
    t.buttons = loadTemplate(game ? "Menus\\pause\\pause.ggf" : "menus\\Options\\Options.ggf");
    if (!t.volume || !t.barrels || !t.buttons)
        return false;
    DBNode* volumeRoot = t.volume->root();
    const std::uint32_t textClass = MAComponentDebugText::staticClassId();
    t.title = engine::findComponentNamed(volumeRoot, "VOLUME TEXT", textClass);
    t.label = engine::findComponentNamed(volumeRoot, "SOUND", textClass);
    t.sliderBkg = engine::findComponentNamed(volumeRoot, "sound slider BKG");
    t.slider = engine::findComponentNamed(volumeRoot, "sound SLIDER", MAComponentSlider::staticClassId());
    t.legendA = engine::findComponentNamed(volumeRoot, "Button A");
    t.legendB = engine::findComponentNamed(volumeRoot, "Button B");
    t.smallText = engine::findComponentNamed(volumeRoot, "accept text", textClass);
    if (game) {
        t.box = engine::findComponentNamed(volumeRoot, "pause box");
        t.screenOverlay = t.box != nullptr ? GoGuiComponent::fromNode(t.box->parent()) : nullptr;
    }
    if (t.slider != nullptr)
        findArrows(volumeRoot, MAComponentSliderArrow::staticClassId(), t.slider->tabId(), t.sliderArrows);
    t.barrel = findOfClass(t.barrels->root(), MAComponentCycle::staticClassId());
    if (t.barrel != nullptr)
        findArrows(t.barrels->root(), MAComponentCycleArrow::staticClassId(), t.barrel->tabId(),
                   t.barrelArrows);
    // The first button of the Options / pause menu.
    for (DBNode* n = t.buttons->firstNode(); n != nullptr && t.button == nullptr; n = n->nextNode())
        if (GoGuiComponent* c = GoGuiComponent::fromNode(n);
            c != nullptr && c->isButton() && focusSpriteOf(c) != nullptr)
            t.button = c;
    if (t.title == nullptr || t.label == nullptr || t.slider == nullptr || t.barrel == nullptr ||
        t.button == nullptr || t.smallText == nullptr) {
        log::warn("frontend: the forms OpenMA's option screens copy lack a component they need");
        return false;
    }

    m_form = new GoGuiForm();
    DBNode* root = m_form->createNode(engine::GoGuiRootComponent::staticClassId());
    if (root == nullptr)
        return false;
    root->setId(m_form->nextFreeId());
    m_form->setRoot(root);
    addForm(m_form);

    const Layout& l = m_layout;
    if (game && t.screenOverlay != nullptr) {
        engine::cloneComponent(*m_form, *t.screenOverlay, nullptr, false);
        if (t.box != nullptr) {
            GoGuiComponent* box = engine::cloneComponent(*m_form, *t.box, nullptr, false);
            placeAt(box, l.box.x, l.box.y, l.box.width, l.box.height);
        }
    }
    // The title, centred over the screen (or the box).
    if (GoGuiComponent* title = engine::cloneComponent(*m_form, *t.title, nullptr, false)) {
        const GoGuiRect r = t.title->viewport();
        if (game)
            placeAt(title, l.box.x, l.box.y + 12, l.box.width, r.height);
        else
            placeAt(title, 0, r.y, 640, r.height);
        setJustification(title, 1);
        if (MAComponentDebugText* text = MAComponentDebugText::from(title))
            text->setTextW(openma_menus::menuText(ui::settingsPageName(m_page)));
    }
    // The legends: the Volume menu's (A Accept, B Cancel); the Key Bindings' A Select, X Clear, B Back.
    const auto legend = [&](GoGuiComponent* proto, const char* text, int dx, const char* texture) {
        if (proto == nullptr)
            return;
        GoGuiComponent* copy = engine::cloneComponent(
            *m_form, *proto, nullptr, true, [texture](GoGuiComponent& from, moe::DBPropertyBag& bag) {
                if (texture != nullptr && from.isKindOf(engine::classId("MAComponentImage")))
                    bag.set("TextureName", moe::Variant::makeString(texture));
            });
        if (copy == nullptr)
            return;
        engine::offsetComponentTree(*copy, dx, l.legendY >= 0 ? l.legendY - proto->viewport().y : 0);
        if (text != nullptr)
            for (DBNode* n = copy->child(); n != nullptr; n = n->sibling())
                if (MAComponentDebugText* t2 = MAComponentDebugText::from(GoGuiComponent::fromNode(n)))
                    t2->setTextW(openma_menus::menuText(text, false));
    };
    if (m_page == ui::SettingsPage::KeyBindings) {
        legend(t.legendB, "Back", 0, nullptr);
        legend(t.legendA, "Select", 0, nullptr);
        legend(t.legendA, "Clear", game ? -250 : -280, "\\Sprites\\Controls\\button_X.tif");
    } else {
        legend(t.legendB, nullptr, 0, nullptr);
        legend(t.legendA, nullptr, 0, nullptr);
    }
    // The help under the rows, in the legends' font.
    m_help = engine::cloneComponent(*m_form, *t.smallText, nullptr, false);
    placeAt(m_help, l.helpLeft, l.helpTop, l.helpWidth, l.helpHeight);
    setJustification(m_help, 1);
    // The scroll arrows: the barrels' up and down arrow sprites (SelectionUp, SelectionDown), shown as plain
    // sprites (copies of a button's focus sprite, always shown, blended as the arrows are).
    if (GoGuiComponent* proto = focusSpriteOf(t.button)) {
        const auto scrollArrow = [&](const char* sprite, int y) {
            GoGuiComponent* copy = engine::cloneComponent(
                *m_form, *proto, nullptr, false, [sprite](GoGuiComponent&, moe::DBPropertyBag& bag) {
                    bag.set("SpriteFile", moe::Variant::makeString(sprite));
                    bag.set("ParentStateRequiredToShow", moe::Variant::makeInt32(0));
                    bag.set("SpriteBlending", moe::Variant::makeInt32(2));
                });
            placeAt(copy, 312, y, 16, 16);
            return copy;
        };
        m_scrollUp = scrollArrow(kSelectionUp, l.listTop - 18);
        m_scrollDown = scrollArrow(kSelectionDown, l.listTop + l.visibleRows * l.rowSpacing - 4);
    }

    // The column heads of the key bindings.
    if (m_page == ui::SettingsPage::KeyBindings) {
        const std::array<const char*, 3> heads = {"Key", "Alternate", "Gamepad"};
        for (int i = 0; i < 3; ++i) {
            GoGuiComponent* head = engine::cloneComponent(*m_form, *t.smallText, nullptr, false);
            const int x = l.cellLeft + i * l.cellStep;
            placeAt(head, x, l.listTop - 24, i == 2 ? l.padCellWidth : l.cellWidth, 20);
            setJustification(head, 1);
            if (MAComponentDebugText* text = MAComponentDebugText::from(head))
                text->setTextW(openma_menus::menuText(heads[static_cast<std::size_t>(i)]));
        }
    }

    // The rows.
    for (std::size_t i = 0; i < m_options.rows().size(); ++i)
        addRow(t, m_options.rows()[i], i);
    return true;
}

void OpenMAMenuSettings::addRow(Templates& t, const ui::Option& option, std::size_t index) {
    const Layout& l = m_layout;
    Row row;
    row.option = &option;
    const int y = l.listTop + static_cast<int>(index) * l.rowSpacing;
    row.y = y;
    const std::uint32_t tab = static_cast<std::uint32_t>(index * 3 + 1);
    const auto label = [&](int right) {
        GoGuiComponent* c = engine::cloneComponent(*m_form, *t.label, nullptr, false);
        placeAt(c, l.labelLeft, y, right - l.labelLeft, t.label->viewport().height);
        setJustification(c, 2);
        if (MAComponentDebugText* text = MAComponentDebugText::from(c)) {
            text->setTextW(openma_menus::menuText(option.label + ":"));
            row.labelAlpha = text->stateAlpha(GoGuiComponent::kStateNormal);
        }
        return c;
    };
    const auto valueText = [&](GoGuiComponent* parent, int x, int width, bool small) {
        GoGuiComponent* c = engine::cloneComponent(*m_form, small ? *t.smallText : *t.label, parent, false);
        placeAt(c, x, small ? y + 6 : y, width, small ? 20 : t.label->viewport().height);
        setJustification(c, 0);
        return c;
    };
    // The arrows are copied apart (linked to this row's widget), wherever the template has them.
    const engine::CloneSkip isArrow = [](GoGuiComponent& c) {
        return c.isKindOf(MAComponentCycleArrow::staticClassId()) ||
               c.isKindOf(MAComponentSliderArrow::staticClassId());
    };
    const auto button = [&](GoGuiComponent* parent, int x, int width, const std::string& text) {
        GoGuiComponent* c = engine::cloneComponent(*m_form, *t.button, parent, true);
        if (c == nullptr)
            return c;
        placeAt(c, x, y, width, t.button->viewport().height);
        placeFocus(c, 64, y, 512);
        c->setTabId(tab);
        c->setActivateCommand(engine::kCommandNone);
        c->setButton(true);
        if (MAComponentDebugText* d = MAComponentDebugText::from(c))
            d->setTextW(openma_menus::menuText(text));
        return c;
    };

    switch (option.kind) {
    case Option::Kind::Section: {
        GoGuiComponent* c = engine::cloneComponent(*m_form, *t.label, nullptr, false);
        placeAt(c, 64, y, 512, t.label->viewport().height);
        setJustification(c, 1);
        if (MAComponentDebugText* text = MAComponentDebugText::from(c)) {
            text->setTextW(openma_menus::menuText(option.label));
            // The heading in the colour the menus press a button in (the briefings' headings' orange).
            if (const MAComponentDebugText* proto = MAComponentDebugText::from(t.button))
                text->setStateColour(GoGuiComponent::kStateNormal,
                                     proto->stateColour(GoGuiComponent::kStatePressed),
                                     proto->stateAlpha(GoGuiComponent::kStatePressed));
        }
        row.root = c;
        break;
    }
    case Option::Kind::Text: {
        row.root = label(l.labelRight);
        row.valueText =
            valueText(row.root, l.widgetLeft, 640 - 24 - l.widgetLeft - (m_inGame ? 26 : 0), true);
        break;
    }
    case Option::Kind::Action: {
        row.root = button(nullptr, 64, 512, option.label);
        row.widget = row.root;
        break;
    }
    case Option::Kind::Choice:
    case Option::Kind::Toggle: {
        row.root = label(l.labelRight);
        const int width = l.barrelWidth;
        GoGuiComponent* barrel = engine::cloneComponent(*m_form, *t.barrel, row.root, true, {}, isArrow);
        if (barrel != nullptr) {
            placeAt(barrel, l.widgetLeft, y, width, t.barrel->viewport().height);
            placeFocus(barrel, 64, y, 512);
            barrel->setTabId(tab);
            barrel->setActivateCommand(
                engine::kCommandReject); // as the original's barrels: A accepts and goes back
            if (MAComponentCycle* c = MAComponentCycle::from(barrel)) {
                c->clear();
                for (std::size_t i = 0; i < option.choices.size(); ++i)
                    c->addItem(itemText(option.choices[i], width), static_cast<std::uint32_t>(i + 1),
                               static_cast<std::int32_t>(i), true);
                c->setSelectedIndex(std::max(0, option.index()), false);
            }
        }
        for (GoGuiComponent* proto : t.barrelArrows) {
            const bool up = static_cast<MAComponentCycleArrow*>(proto)->upArrow();
            GoGuiComponent* arrow = engine::cloneComponent(
                *m_form, *proto, row.root, false, [tab](GoGuiComponent&, moe::DBPropertyBag& bag) {
                    bag.set("LinkedID", moe::Variant::makeUInt32(tab));
                });
            placeAt(arrow, up ? l.widgetLeft - 17 : l.widgetLeft + width + 1, y + 2, 16, 16);
        }
        row.widget = barrel;
        row.valueText = valueText(row.root, l.widgetLeft, width, false);
        setJustification(row.valueText, 1);
        setVisible(row.valueText, false);
        break;
    }
    case Option::Kind::Slider: {
        row.root = label(l.labelRight);
        if (t.sliderBkg != nullptr) {
            GoGuiComponent* bkg = engine::cloneComponent(*m_form, *t.sliderBkg, row.root, false);
            placeAt(bkg, l.widgetLeft, y + 3, t.sliderBkg->viewport().width, t.sliderBkg->viewport().height);
        }
        const int positions = option.positions();
        GoGuiComponent* slider = engine::cloneComponent(
            *m_form, *t.slider, row.root, true,
            [&](GoGuiComponent& from, moe::DBPropertyBag& bag) {
                if (&from == t.slider)
                    bag.set("NumValues", moe::Variant::makeInt32(positions));
            },
            isArrow);
        const int width = t.slider->viewport().width;
        if (slider != nullptr) {
            placeAt(slider, l.widgetLeft, y + 3, width, t.slider->viewport().height);
            placeFocus(slider, 64, y, 512);
            slider->setTabId(tab);
            slider->setActivateCommand(engine::kCommandReject); // the Volume menu's: A accepts and goes back
        }
        for (GoGuiComponent* proto : t.sliderArrows) {
            const bool up = static_cast<MAComponentSliderArrow*>(proto)->upArrow();
            GoGuiComponent* arrow = engine::cloneComponent(
                *m_form, *proto, row.root, false, [tab](GoGuiComponent&, moe::DBPropertyBag& bag) {
                    bag.set("LinkedID", moe::Variant::makeUInt32(tab));
                });
            placeAt(arrow, up ? l.widgetLeft - 17 : l.widgetLeft + width + 1, y + 2, 16, 16);
        }
        row.widget = slider;
        row.valueText = valueText(row.root, l.widgetLeft + width + 24, 90, false);
        break;
    }
    case Option::Kind::Binding: {
        row.root = label(l.labelRight);
        for (int i = 0; i < 3; ++i) {
            const int x = l.cellLeft + i * l.cellStep;
            const int width = i == 2 ? l.padCellWidth : l.cellWidth;
            const bool exists = input::slotExists({option.control, i == 2 ? input::kPadColumn : i});
            if (!exists)
                continue;
            GoGuiComponent* cell = button(row.root, x, width, "");
            if (cell == nullptr)
                continue;
            cell->setTabId(tab + static_cast<std::uint32_t>(i));
            placeFocus(cell, x - 30, y, width + 60);
            row.cells[static_cast<std::size_t>(i)] = cell;
        }
        row.widget = row.cells[0];
        break;
    }
    }
    m_rows.push_back(std::move(row));
}

bool OpenMAMenuSettings::rowFocusable(int row) const {
    if (row < 0 || row >= static_cast<int>(m_rows.size()))
        return false;
    const Row& r = m_rows[static_cast<std::size_t>(row)];
    return r.option != nullptr && r.option->focusable() && r.option->isEnabled() && r.widget != nullptr;
}

void OpenMAMenuSettings::placeRows() {
    const Layout& l = m_layout;
    const int n = static_cast<int>(m_rows.size());
    for (int i = 0; i < n; ++i) {
        Row& r = m_rows[static_cast<std::size_t>(i)];
        if (r.root == nullptr)
            continue;
        const bool shown = i >= m_first && i < m_first + l.visibleRows;
        const int y = l.listTop + (i - m_first) * l.rowSpacing;
        if (y != r.y) {
            engine::offsetComponentTree(*r.root, 0, y - r.y);
            r.y = y;
        }
        setVisible(r.root, shown);
        // A row out of view takes neither the d-pad nor the pointer.
        if (r.option != nullptr && r.option->kind == Option::Kind::Binding) {
            for (GoGuiComponent* cell : r.cells)
                setButton(cell, shown);
        } else if (r.widget != nullptr) {
            setButton(r.widget, shown && rowFocusable(i));
        }
    }
    setVisible(m_scrollUp, m_first > 0);
    setVisible(m_scrollDown, m_first + l.visibleRows < n);
}

void OpenMAMenuSettings::scrollToShow(int row) {
    const int n = static_cast<int>(m_rows.size());
    const int visible = m_layout.visibleRows;
    int first = m_first;
    if (row < first)
        first = row;
    if (row >= first + visible)
        first = row - visible + 1;
    // A heading just above the first row shown comes into view with it.
    if (first > 0 && first == row && m_rows[static_cast<std::size_t>(first - 1)].option != nullptr &&
        m_rows[static_cast<std::size_t>(first - 1)].option->kind == Option::Kind::Section)
        --first;
    first = std::clamp(first, 0, std::max(0, n - visible));
    if (first != m_first) {
        m_first = first;
        placeRows();
    }
}

void OpenMAMenuSettings::focusRowCell(int row, int cell, bool sound) {
    if (!rowFocusable(row))
        return;
    Row& r = m_rows[static_cast<std::size_t>(row)];
    GoGuiComponent* target = r.widget;
    if (r.option->kind == Option::Kind::Binding) {
        // The nearest cell there is to the one asked.
        int best = -1;
        for (int d = 0; d < 3 && best < 0; ++d)
            for (int c : {cell - d, cell + d})
                if (best < 0 && c >= 0 && c < 3 && r.cells[static_cast<std::size_t>(c)] != nullptr)
                    best = c;
        if (best < 0)
            return;
        cell = best;
        target = r.cells[static_cast<std::size_t>(cell)];
    } else {
        cell = 0;
    }
    m_focusRow = row;
    m_focusCell = cell;
    scrollToShow(row);
    if (target != m_focus) {
        setFocus(target, 1);
        if (sound)
            ChatterBox::get()->playEvent(("FE_MoveHighlight"), nullptr, false);
    }
}

void OpenMAMenuSettings::moveRows(int step) {
    for (int row = m_focusRow + step; row >= 0 && row < static_cast<int>(m_rows.size()); row += step) {
        if (rowFocusable(row)) {
            focusRowCell(row, m_focusCell, true);
            return;
        }
    }
    // Nothing further that way: the headings and texts past the last row come into view.
    scrollToShow(step < 0 ? 0 : static_cast<int>(m_rows.size()) - 1);
    scrollToShow(m_focusRow);
}

void OpenMAMenuSettings::onFocusChanged(GoGuiComponent* /*from*/, GoGuiComponent* to) {
    int cell = 0;
    const int row = rowOf(to, &cell);
    if (row >= 0) {
        m_focusRow = row;
        m_focusCell = cell;
    }
}

// The d-pad as MA 0x000865a0 MAGoGui::HandleNavigation reads it (the same repeat), the rows' moves OpenMA's.
void OpenMAMenuSettings::handleNavigation() {
    if (m_pressed != nullptr)
        return;
    const float dt = static_cast<float>(engine::gameTimer().frameDt());
    const input::ChannelTable* table = menu_input::channels();
    const int device = menuDevice();
    const auto step = [&](input::MenuRepeat& repeat, bool (input::ChannelTable::*pressedFn)(int) const,
                          bool (input::ChannelTable::*heldFn)(int) const) {
        const bool isPressed = table != nullptr && (table->*pressedFn)(device);
        const bool isHeld = !isPressed && !(input::MenuRepeat::kInterval <= repeat.held) &&
                            table != nullptr && (table->*heldFn)(device);
        return repeat.step(isPressed, isHeld, dt);
    };
    int dy = 0;
    int dx = 0;
    if (step(m_repeatUp, &input::ChannelTable::menuUpPressed, &input::ChannelTable::menuUpHeld))
        dy = -1;
    if (step(m_repeatDown, &input::ChannelTable::menuDownPressed, &input::ChannelTable::menuDownHeld))
        dy = 1;
    if (step(m_repeatLeft, &input::ChannelTable::menuLeftPressed, &input::ChannelTable::menuLeftHeld))
        dx = -1;
    if (step(m_repeatRight, &input::ChannelTable::menuRightPressed, &input::ChannelTable::menuRightHeld))
        dx = 1;
    if (dx == 0 && dy == 0)
        return;
    setLastInputTime(engine::gameTimer().gameTimeMs());
    if (m_focusRow < 0) {
        for (int row = 0; row < static_cast<int>(m_rows.size()); ++row)
            if (rowFocusable(row)) {
                focusRowCell(row, 0, false);
                break;
            }
        return;
    }
    if (dy != 0) {
        moveRows(dy);
        return;
    }
    // Left and right: a binding row's cells (a barrel or slider takes them itself).
    const Row& r = m_rows[static_cast<std::size_t>(m_focusRow)];
    if (r.option->kind != Option::Kind::Binding)
        return;
    for (int c = m_focusCell + dx; c >= 0 && c < 3; c += dx)
        if (r.cells[static_cast<std::size_t>(c)] != nullptr) {
            focusRowCell(m_focusRow, c, true);
            return;
        }
}

void OpenMAMenuSettings::navigatePointer(int step) {
    if (step != 0 && m_focusRow >= 0)
        moveRows(step < 0 ? -1 : 1);
}

GoGuiComponent* OpenMAMenuSettings::pointerFocusAt(const Vec2& point) const {
    const Layout& l = m_layout;
    if (point.x < static_cast<float>(l.labelLeft) || point.x >= static_cast<float>(640 - l.labelLeft))
        return nullptr;
    const int last = std::min(static_cast<int>(m_rows.size()), m_first + l.visibleRows);
    for (int i = m_first; i < last; ++i) {
        const Row& r = m_rows[static_cast<std::size_t>(i)];
        if (point.y < static_cast<float>(r.y) || point.y >= static_cast<float>(r.y + l.rowSpacing))
            continue;
        if (!rowFocusable(i))
            return nullptr;
        if (r.option->kind != Option::Kind::Binding)
            return r.widget;
        if (i == m_focusRow && r.cells[static_cast<std::size_t>(m_focusCell)] != nullptr)
            return r.cells[static_cast<std::size_t>(m_focusCell)];
        for (GoGuiComponent* cell : r.cells)
            if (cell != nullptr)
                return cell;
        return nullptr;
    }
    return nullptr;
}

void OpenMAMenuSettings::open() {
    destroyForm();
    m_committed = false;
    m_first = 0;
    m_focusRow = -1;
    m_focusCell = 0;
    m_helpText.clear();
    ui::SettingsModel* model = openma_menus::settings();
    m_options = model != nullptr ? model->page(m_page, m_inGame) : ui::OptionList{};
    m_snapshot = model != nullptr ? std::make_unique<ui::SettingsSnapshot>(model->snapshot()) : nullptr;
    Templates t;
    if (!build(t) && m_form == nullptr) {
        // Without the forms the screen is empty; B still goes back.
        m_form = new GoGuiForm();
        DBNode* root = m_form->createNode(engine::GoGuiRootComponent::staticClassId());
        if (root != nullptr) {
            root->setId(m_form->nextFreeId());
            m_form->setRoot(root);
        }
        addForm(m_form);
    }
    MAGoGuiDispatch::open(); // the tree initialised (fonts, sprites, the arrows' links)
    // A label longer than its place is cut (its font is known now), rather than wrapped onto the next row.
    for (const Row& r : m_rows)
        if (r.option != nullptr && r.option->kind != Option::Kind::Action &&
            r.option->kind != Option::Kind::Section)
            if (MAComponentDebugText* label = MAComponentDebugText::from(r.root))
                label->setTextW(fitted(r.root, openma_menus::menuText(r.option->label + ":")));
    placeRows();
    syncRows();
    for (int row = 0; row < static_cast<int>(m_rows.size()); ++row)
        if (rowFocusable(row)) {
            focusRowCell(row, 0, false);
            break;
        }
    refreshHelp();
}

void OpenMAMenuSettings::close() {
    ui::SettingsModel* model = openma_menus::settings();
    if (model != nullptr) {
        model->capture().cancel();
        if (m_page == ui::SettingsPage::KeyBindings || m_committed)
            model->saveIfChanged();
        else if (m_snapshot)
            model->restore(*m_snapshot);
    }
    m_inputLocked = false;
    MAGoGuiDispatch::close();
    destroyForm();
}

void OpenMAMenuSettings::onAccept(GoGuiComponent* /*component*/) {
    m_committed = true;
    if (ui::SettingsModel* model = openma_menus::settings())
        model->saveIfChanged();
}

std::uint32_t OpenMAMenuSettings::onActivate(GoGuiComponent* component) {
    int cell = 0;
    const int row = rowOf(component, &cell);
    if (row < 0)
        return engine::kCommandNone;
    const Option& o = *m_rows[static_cast<std::size_t>(row)].option;
    ui::SettingsModel* model = openma_menus::settings();
    switch (o.kind) {
    case Option::Kind::Action:
        if (o.id == ui::kKeyBindingsId)
            return openma_menus::screenClassId(ui::SettingsPage::KeyBindings,
                                               m_inGame); // accepted on the way
        if (o.activate) {
            o.activate();
            if (model != nullptr)
                model->markChanged();
        }
        return kActivateHandled;
    case Option::Kind::Binding:
        if (model != nullptr)
            model->capture().begin({o.control, cell == 2 ? input::kPadColumn : cell});
        return kActivateHandled;
    default:
        return engine::kCommandNone; // the value's own command: accept and go back
    }
}

std::u16string OpenMAMenuSettings::cellText(const Row& row, int cell) const {
    ui::SettingsModel* model = openma_menus::settings();
    if (model == nullptr || model->context().pads == nullptr)
        return {};
    const input::BindingSlot slot{row.option->control, cell == 2 ? input::kPadColumn : cell};
    const ui::BindingCapture& capture = model->capture();
    if (capture.active() && capture.slot() == slot)
        return capture.duplicate()
                   ? openma_menus::menuText(input::sourceLabel(capture.pending()) + "?", false)
                   : u"...";
    const input::Source s = input::slotSource(model->context().pads->settings(), slot);
    // A gamepad control by the first gamepad's names ("A (South)"), the keys and buttons as the original's
    // lists write their items (mixed case).
    const platform::Input* in = model->context().input;
    const platform::GamepadState* pad =
        in != nullptr && !in->gamepads().empty() ? &in->gamepads().front() : nullptr;
    return s.none() ? u"-" : openma_menus::menuText(input::sourceLabel(s, pad), false);
}

void OpenMAMenuSettings::setText(GoGuiComponent* component, const std::u16string& value,
                                 std::u16string& last) {
    if (component == nullptr || value == last)
        return;
    last = value;
    if (MAComponentDebugText* t = MAComponentDebugText::from(component))
        t->setTextW(fitted(component, value));
}

void OpenMAMenuSettings::syncRows() {
    ui::SettingsModel* model = openma_menus::settings();
    for (Row& r : m_rows) {
        const Option* o = r.option;
        if (o == nullptr)
            continue;
        const bool enabled = o->isEnabled();
        if (r.enabled != static_cast<int>(enabled)) {
            r.enabled = enabled;
            // A row switched off is dimmed (its label at a third of its alpha) and shows its value as text.
            if (MAComponentDebugText* label = MAComponentDebugText::from(r.root);
                label != nullptr && o->hasValue())
                label->setStateColour(GoGuiComponent::kStateNormal,
                                      label->stateColour(GoGuiComponent::kStateNormal),
                                      enabled ? r.labelAlpha : r.labelAlpha * 0.35f);
            if (o->kind == Option::Kind::Choice || o->kind == Option::Kind::Toggle) {
                setVisible(r.widget, enabled);
                setVisible(r.valueText, !enabled);
                if (MAComponentDebugText* value = MAComponentDebugText::from(r.valueText))
                    value->setStateColour(GoGuiComponent::kStateNormal,
                                          value->stateColour(GoGuiComponent::kStateNormal),
                                          r.labelAlpha * 0.35f);
            }
        }
        switch (o->kind) {
        case Option::Kind::Choice:
        case Option::Kind::Toggle: {
            MAComponentCycle* barrel = MAComponentCycle::from(r.widget);
            if (barrel == nullptr)
                break;
            // The barrel's choice into the model, then the model's value back.
            const int chosen = barrel->selectedIndex();
            if (r.index >= 0 && chosen != r.index && chosen >= 0 && o->assign(static_cast<float>(chosen)) &&
                model != nullptr)
                model->markChanged();
            const int now = o->index();
            if (now >= 0 && now != barrel->selectedIndex())
                barrel->setSelectedIndex(now, false);
            r.index = now;
            if (!enabled)
                setText(r.valueText, openma_menus::menuText(o->valueText()), r.value);
            break;
        }
        case Option::Kind::Slider: {
            MAComponentSlider* slider = MAComponentSlider::from(r.widget);
            if (slider == nullptr)
                break;
            const int position = slider->position();
            if (r.position >= 0 && position != r.position && o->assign(o->positionValue(position)) &&
                model != nullptr)
                model->markChanged();
            const int now = o->position();
            if (now != slider->position()) {
                const int n = o->positions();
                slider->setValueSnapped(n > 1 ? static_cast<float>(now) / static_cast<float>(n - 1) : 0.0f);
            }
            r.position = slider->position();
            setText(r.valueText, openma_menus::menuText(o->valueText()), r.value);
            break;
        }
        case Option::Kind::Text:
            // A name as it is written (the graphics device, a file's path: Linux's are case-sensitive), in the
            // legends' small mixed-case font.
            setText(r.valueText, openma_menus::menuText(o->valueText(), false), r.value);
            break;
        case Option::Kind::Binding:
            for (int i = 0; i < 3; ++i)
                setText(r.cells[static_cast<std::size_t>(i)], cellText(r, i),
                        r.cellText[static_cast<std::size_t>(i)]);
            break;
        case Option::Kind::Action:
        case Option::Kind::Section:
            break;
        }
    }
}

void OpenMAMenuSettings::refreshHelp() {
    std::u16string text;
    ui::SettingsModel* model = openma_menus::settings();
    if (model != nullptr && model->capture().active()) {
        const int left = static_cast<int>(std::ceil(model->capture().secondsLeft(platform::nowSeconds())));
        text = openma_menus::menuText(std::format("{} ({})", model->capture().message(), left), false);
    } else if (m_focusRow >= 0 && m_focusRow < static_cast<int>(m_rows.size())) {
        const Option& o = *m_rows[static_cast<std::size_t>(m_focusRow)].option;
        std::string help = o.help;
        if (o.note) {
            const std::string note = o.note();
            if (!note.empty())
                help += "\n" + note;
        }
        if (model != nullptr && m_page == ui::SettingsPage::KeyBindings &&
            !model->capture().message().empty() && !model->capture().active())
            help = model->capture().message();
        text = openma_menus::menuText(help, false);
    }
    if (text == m_helpText)
        return;
    m_helpText = text;
    if (MAComponentDebugText* t = MAComponentDebugText::from(m_help))
        t->setTextW(text);
}

std::uint32_t OpenMAMenuSettings::update() {
    ui::SettingsModel* model = openma_menus::settings();
    if (model != nullptr) {
        ui::BindingCapture& capture = model->capture();
        switch (capture.takeOutcome()) {
        case ui::BindingCapture::Outcome::Assigned:
        case ui::BindingCapture::Outcome::Moved:
        case ui::BindingCapture::Outcome::Cleared:
            model->markChanged();
            model->saveIfChanged();
            ChatterBox::get()->playEvent(("FE_Activate"), nullptr, false);
            break;
        case ui::BindingCapture::Outcome::Cancelled:
            ChatterBox::get()->playEvent(("FE_Back"), nullptr, false);
            break;
        case ui::BindingCapture::Outcome::None:
            break;
        }
        // While a binding is captured the menu takes no input (the app keeps the devices from the game too).
        m_inputLocked = capture.active();
        // X clears the focused binding cell.
        if (!m_inputLocked && m_page == ui::SettingsPage::KeyBindings && menu_input::released(m_x) &&
            m_focusRow >= 0) {
            const Row& r = m_rows[static_cast<std::size_t>(m_focusRow)];
            if (r.option->kind == Option::Kind::Binding)
                capture.clear({r.option->control, m_focusCell == 2 ? input::kPadColumn : m_focusCell});
        }
    }
    syncRows();
    refreshHelp();
    return MAGoGuiDispatch::update();
}

} // namespace ma::game
