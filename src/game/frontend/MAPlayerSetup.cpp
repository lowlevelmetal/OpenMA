#include "game/frontend/MAPlayerSetup.h"

#include "engine/bootstrap/Registry.h"
#include "engine/gogui/GoGuiComponent.h"
#include "engine/gogui/GoGuiForm.h"
#include "engine/gogui/GoGuiRootComponent.h"
#include "game/frontend/FrontEnd.h"
#include "game/frontend/G33Pending.h"
#include "game/frontend/MACampaignManager.h"
#include "game/frontend/PlayerProfile.h"
#include "game/gui/MAComponentCycle.h"
#include "game/gui/MAComponentDebugText.h"
#include "game/world/World.h"

#include <algorithm>

namespace ma::game {

namespace pending = g33_pending;
using engine::GoGuiComponent;

namespace {

// Slot 22 (+0x58) of the texts: MAComponentDebugText::SetText(id).
void setText(GoGuiComponent* c, std::int32_t id) {
    if (MAComponentDebugText* t = MAComponentDebugText::from(c))
        t->setText(static_cast<std::uint32_t>(id));
}

void setTextW(GoGuiComponent* c, std::u16string_view text) {
    if (MAComponentDebugText* t = MAComponentDebugText::from(c))
        t->setTextW(text); // MA 0x0008ced0
}

void setVisibleFlag(GoGuiComponent* c, bool on) {
    if (c == nullptr)
        return;
    const std::uint32_t flags = c->componentFlags();
    c->setComponentFlags(on ? (flags | GoGuiComponent::kVisible) : (flags & ~GoGuiComponent::kVisible));
}

// The modal boxes' style of the profile screens (MA 0x00084f00 copied by MA
// 0x00091f40, then the size).
PopupStyle boxStyle(std::int32_t width, std::int32_t height) {
    PopupStyle style;
    style.width = width;
    style.height = height;
    return style;
}

// 0x0034b1e4: the on-screen keyboard's keys (MA 0x000982c0 searches it).
// Each row's sixth dword (its number, 2..44) is not read.
constexpr std::array<MAKeyboardNameEntry::Key, 44> kKeys = {{
    {0x7c1f, 0x7c1f, 0x7c1f, 0x7c1f, 4},
    {0x7c20, 0x7c20, 0x7c20, 0x7c20, 11},
    {0x7c21, 0x7c21, 0x7c21, 0x7c21, 12},
    {0x7c22, 0x7c22, 0x7c22, 0x7c22, 13},
    {0x7c23, 0x7c23, 0x7c23, 0x7c23, 14},
    {0x7c24, 0x7c24, 0x7c24, 0x7c24, 15},
    {0x7c25, 0x7c25, 0x7c25, 0x7c25, 16},
    {0x7c26, 0x7c26, 0x7c26, 0x7c26, 17},
    {0x7c27, 0x7c27, 0x7c27, 0x7c27, 18},
    {0x7c28, 0x7c28, 0x7c28, 0x7c28, 19},
    {0x7c29, 0x7c29, 0x7c29, 0x7c29, 20},
    {0x7c2a, 0x7c2a, 0x7c2a, 0x7c2a, 8},
    {0x7c2b, 0x7d47, 0x7dd6, 0x7df0, 22},
    {0x7c2c, 0x7d48, 0x7dd7, 0x7df1, 23},
    {0x7c2d, 0x7d49, 0x7dd8, 0x7df2, 24},
    {0x7c2e, 0x7d4a, 0x7dd9, 0x7df3, 25},
    {0x7c2f, 0x7d4b, 0x7dda, 0x7df4, 26},
    {0x7c30, 0x7d4c, 0x7ddb, 0x7df5, 27},
    {0x7c31, 0x7d4d, 0x7ddc, 0x7df6, 28},
    {0x7c32, 0x7d4e, 0x7ddd, 0x7df7, 29},
    {0x7c33, 0x7d4f, 0x7dde, 0x7df8, 30},
    {0x7c34, 0x7d50, 0x7ddf, 0x7df9, 31},
    {0x7c47, 0x7c47, 0x7c47, 0x7c47, 9},
    {0x7c35, 0x7d51, 0x7de0, 0x7dfa, 33},
    {0x7c36, 0x7d52, 0x7de1, 0x7dfb, 34},
    {0x7c37, 0x7d53, 0x7de2, 0x7dfc, 35},
    {0x7c38, 0x7d54, 0x7de3, 0x7dfd, 36},
    {0x7c39, 0x7d55, 0x7de4, 0x7dfe, 37},
    {0x7c3a, 0x7d56, 0x7de5, 0x7dff, 38},
    {0x7c3b, 0x7d57, 0x7de6, 0x7e00, 39},
    {0x7c3c, 0x7d58, 0x7de7, 0x7e01, 40},
    {0x7c3d, 0x7d59, 0x7de8, 0x7e02, 41},
    {0x7c3e, 0x7d5a, 0x7de9, 0x7e03, 42},
    {0x7c3f, 0x7d5b, 0x7dea, 0x7e04, 43},
    {0x7c40, 0x7d5c, 0x7deb, 0x7e05, 44},
    {0x7c41, 0x7d5d, 0x7dec, 0x7e06, 45},
    {0x7c42, 0x7d5e, 0x7ded, 0x7e07, 46},
    {0x7c43, 0x7d5f, 0x7dee, 0x7e08, 47},
    {0x7c44, 0x7d60, 0x7def, 0x7e09, 48},
    {0x7c45, 0x7c45, 0x7c45, 0x7c45, 7},
    {0x7c48, 0x7c48, 0x7c48, 0x7c48, 50},
    {-1, -1, -1, -1, 5},
    {-1, -1, -1, -1, 6},
    {0x7e0a, 0x7e0a, 0x7e0a, 0x7e0a, 3},
}};

} // namespace

// --- MAPlayerSetupEdit -------------------------------------------------------------------------

// MA 0x00097cb0 MAPlayerSetupEdit::ctor
MAPlayerSetupEdit::MAPlayerSetupEdit() {
    m_showBackground = true; // +0x1c
}

// MA 0x00097c20 MAPlayerSetupEdit::dtor, MA 0x00097cd0 MAPlayerSetupEdit::ScalarDeletingDtor
MAPlayerSetupEdit::~MAPlayerSetupEdit() {
    delete m_form;
    m_form = nullptr;
}

// MA 0x00097d70 MAPlayerSetupEdit::Create
std::unique_ptr<engine::RuntimeObj> MAPlayerSetupEdit::create() {
    return std::make_unique<MAPlayerSetupEdit>();
}

std::uint32_t MAPlayerSetupEdit::staticClassId() {
    static const std::uint32_t id = engine::classId("MAPlayerSetupEdit"); // 0x00383fe0
    return id;
}

// MA 0x00097c10 MAPlayerSetupEdit::GetRuntimeClass
const moe::ClassInfo& MAPlayerSetupEdit::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAPlayerSetupEdit");
    return info;
}

// MA 0x00097cf0 MAPlayerSetupEdit::Open
void MAPlayerSetupEdit::open() {
    if (m_form == nullptr) {
        m_form = loadForm("menus\\EditProfile\\EditProfile.ggf");
        // OpenMA: a form that does not load leaves no components (the
        // original walks it regardless).
        for (engine::DBNode* node = m_form != nullptr ? m_form->firstNode() : nullptr; node != nullptr;
             node = node->nextNode()) {
            if (node->isKindOf(engine::GoGuiRootComponent::staticClassId())) // 0x003685c4
                continue;
            GoGuiComponent* c = GoGuiComponent::fromNode(node);
            if (c != nullptr && c->tabId() == 5)
                m_nameText = c;
        }
    }
    MAGoGuiDispatch::open();
    focusFirstComponent();
    if (m_nameText != nullptr)
        setTextW(m_nameText, profiles::name(0).view()); // 0x00384078
}

// MA 0x00097ca0 MAPlayerSetupEdit::UpdateForm
std::uint32_t MAPlayerSetupEdit::updateForm(engine::GoGuiForm* form) {
    if (!form->isEnabled()) // +0x40 bit 2
        return engine::kCommandNone;
    return form->update(); // the form's slot 9
}

// MA 0x00097df0 MAPlayerSetupEdit::OnAccept (assembly read)
void MAPlayerSetupEdit::onAccept(GoGuiComponent* component) {
    if (component == nullptr || component->tabId() != 4) // OpenMA: the original reads +0x68 unchecked
        return;
    PopupStyle style = boxStyle(0x140, 0xf0);
    const bool saved = MACampaignManager::saveProfile(profiles::name(0).view(), 0);
    frontend::runModalMessageBox(this, World::get().getText(saved ? 0x7dcf : 0x7dd3), std::nullopt, kPopupOk,
                                 &style, nullptr, 0, false, 0);
    clearPressed();
    setFocus(component, 0);
}

// --- MAPlayerDifficultySelect ------------------------------------------------------------------

// MA 0x00097f30 MAPlayerDifficultySelect::ctor
MAPlayerDifficultySelect::MAPlayerDifficultySelect() {
    m_keepOnBackStack = false; // +0x1d
    m_showBackground = true;   // +0x1c
}

// MA 0x00097eb0 MAPlayerDifficultySelect::dtor, MA 0x00097f70 MAPlayerDifficultySelect::ScalarDeletingDtor
MAPlayerDifficultySelect::~MAPlayerDifficultySelect() {
    delete m_form;
    m_form = nullptr;
}

// MA 0x00098170 MAPlayerDifficultySelect::Create
std::unique_ptr<engine::RuntimeObj> MAPlayerDifficultySelect::create() {
    return std::make_unique<MAPlayerDifficultySelect>();
}

std::uint32_t MAPlayerDifficultySelect::staticClassId() {
    static const std::uint32_t id = engine::classId("MAPlayerDifficultySelect"); // 0x00383fe8
    return id;
}

// MA 0x00097ea0 MAPlayerDifficultySelect::GetRuntimeClass
const moe::ClassInfo& MAPlayerDifficultySelect::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAPlayerDifficultySelect");
    return info;
}

// MA 0x00097f20 MAPlayerDifficultySelect::OnAccept
void MAPlayerDifficultySelect::onAccept(GoGuiComponent* /*component*/) {
    profiles::slot(0).setDifficulty(static_cast<std::uint32_t>(m_selected)); // 0x00386394
}

// MA 0x00097f90 (named maybe_MAPlayerDifficultySelect::Helper_97f90)
void MAPlayerDifficultySelect::classify(GoGuiComponent* c) {
    const auto tab = static_cast<std::int32_t>(c->tabId());
    if (c->classId() == engine::classId("MAComponentCycle")) { // RuntimeObj::IsClass, 0x003845f8
        if (tab != 1)
            return;
        m_barrel = c;
        static_cast<MAComponentCycle*>(c)->clear();
        World::get();
        static_cast<MAComponentCycle*>(c)->addItem(World::get().getText(0x28e), 0, -1, true); // GREEN
        static_cast<MAComponentCycle*>(c)->addItem(World::get().getText(0x28f), 1, -1, true); // REGULAR
        static_cast<MAComponentCycle*>(c)->addItem(World::get().getText(0x290), 2, -1, true); // VETERAN
        static_cast<MAComponentCycle*>(c)->addItem(World::get().getText(0x291), 3, -1, true); // ELITE
        (void)static_cast<MAComponentCycle*>(c)->setSelected(m_selected, true);
    } else if (c->classId() == engine::classId("MAComponentDebugText")) { // 0x00383a80
        if (tab == 2)
            m_description = c;
    } else if (c->classId() == engine::classId("MAComponentImage")) { // 0x00383a88
        if (2 < tab && tab < 7)
            m_pictures[static_cast<std::size_t>(tab - 3)] = c;
    }
}

// MA 0x00098200 (named maybe_MAPlayerDifficultySelect::Helper_98200)
void MAPlayerDifficultySelect::classifyTree(GoGuiComponent* first) {
    for (GoGuiComponent* c = first; c != nullptr; c = GoGuiComponent::fromNode(c->child())) {
        classify(c);
        classifyTree(GoGuiComponent::fromNode(c->sibling()));
    }
}

// MA 0x00098090 (named maybe_MAPlayerDifficultySelect::Helper_98090)
void MAPlayerDifficultySelect::showPicture() {
    if (m_barrel == nullptr)
        return;
    const std::int32_t index =
        static_cast<std::int32_t>(static_cast<MAComponentCycle*>(m_barrel)->selectedId());
    for (std::size_t i = 0; i < m_pictures.size(); ++i)
        setVisibleFlag(m_pictures[i], index == static_cast<std::int32_t>(i));
}

// MA 0x00098120 MAPlayerDifficultySelect::Update
std::uint32_t MAPlayerDifficultySelect::update() {
    if (m_barrel != nullptr) {
        m_selected = static_cast<std::int32_t>(static_cast<MAComponentCycle*>(m_barrel)->selectedId());
        if (m_description != nullptr)
            setText(m_description,
                    static_cast<std::int32_t>(static_cast<MAComponentCycle*>(m_barrel)->selectedId()) +
                        0x29b); // slot 22
        showPicture();
    }
    return MAGoGuiDispatch::update();
}

// MA 0x00098230 MAPlayerDifficultySelect::Open
void MAPlayerDifficultySelect::open() {
    if (m_form == nullptr)
        m_form = loadForm("menus\\PlayerDiffSelect\\PlayerDifficultySelect.ggf");
    m_selected = static_cast<std::int32_t>(profiles::slot(0).difficulty()); // 0x00386394
    if (m_form != nullptr) {
        engine::DBNode* root = m_form->root();
        classifyTree(root != nullptr ? GoGuiComponent::fromNode(root->child()) : nullptr);
    }
    if (m_barrel != nullptr)
        (void)static_cast<MAComponentCycle*>(m_barrel)->setSelected(m_selected, true);
    if (m_barrel != nullptr && m_description != nullptr)
        setText(m_description,
                static_cast<std::int32_t>(static_cast<MAComponentCycle*>(m_barrel)->selectedId()) + 0x29b);
    showPicture();
    MAGoGuiDispatch::open();
    focusFirstComponent();
}

// --- MAKeyboardNameEntry -----------------------------------------------------------------------

const std::array<MAKeyboardNameEntry::Key, 44>& MAKeyboardNameEntry::keys() {
    return kKeys;
}

// MA 0x00098b30 MAKeyboardNameEntry::ctor
MAKeyboardNameEntry::MAKeyboardNameEntry() {
    m_keepOnBackStack = false; // +0x1d
    m_showBackground = true;   // +0x1c
}

// MA 0x000986c0 MAKeyboardNameEntry::dtor, MA 0x00098740 MAKeyboardNameEntry::ScalarDeletingDtor
MAKeyboardNameEntry::~MAKeyboardNameEntry() {
    delete m_form;
    m_form = nullptr;
}

// MA 0x00098d30 MAKeyboardNameEntry::Create
std::unique_ptr<engine::RuntimeObj> MAKeyboardNameEntry::create() {
    return std::make_unique<MAKeyboardNameEntry>();
}

std::uint32_t MAKeyboardNameEntry::staticClassId() {
    static const std::uint32_t id = engine::classId("MAKeyboardNameEntry"); // 0x00383ff0
    return id;
}

// MA 0x000982b0 MAKeyboardNameEntry::GetRuntimeClass
const moe::ClassInfo& MAKeyboardNameEntry::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAKeyboardNameEntry");
    return info;
}

// MA 0x000982c0 (named maybe_MAKeyboardNameEntry::Helper_982c0)
std::int32_t MAKeyboardNameEntry::keyText(std::uint32_t tab, bool shifted) const {
    for (const Key& key : kKeys) {
        if (key.tab != tab)
            continue;
        if (m_symbols)
            return shifted ? key.symbolUpper : key.symbolLower;
        return shifted ? key.upper : key.lower;
    }
    return 0;
}

// MA 0x00098370 (named maybe_MAKeyboardNameEntry::Helper_98370)
void MAKeyboardNameEntry::relabelKeys(bool shifted) {
    for (engine::DBNode* node = m_form != nullptr ? m_form->firstNode() : nullptr; node != nullptr;
         node = node->nextNode()) {
        if (node->isKindOf(engine::GoGuiRootComponent::staticClassId()))
            continue;
        if (!node->isKindOf(engine::classId("MAComponentDebugText"))) // 0x00383a80
            continue;
        GoGuiComponent* c = GoGuiComponent::fromNode(node);
        if (c != nullptr && c->tabId() > 9)
            setText(c, keyText(c->tabId(), shifted)); // slot 22
    }
}

void MAKeyboardNameEntry::showName() {
    if (m_nameText != nullptr)
        setTextW(m_nameText, m_name);
}

// MA 0x00098bd0 MAKeyboardNameEntry::Open
void MAKeyboardNameEntry::open() {
    if (m_form == nullptr) {
        m_name = u"MechWarrior";
        m_cursor = 0xb;
        m_form = loadForm("menus\\NameKeyboard\\EnterNameKeyboard.ggf");
        for (engine::DBNode* node = m_form != nullptr ? m_form->firstNode() : nullptr; node != nullptr;
             node = node->nextNode()) {
            if (node->isKindOf(engine::GoGuiRootComponent::staticClassId()))
                continue;
            GoGuiComponent* c = GoGuiComponent::fromNode(node);
            if (c == nullptr)
                continue;
            if (c->tabId() == 3)
                m_nameText = c;
            if (c->tabId() == 3000)
                m_capsLamp = c;
            if (c->tabId() == 0xbb9)
                m_symbolsLamp = c;
        }
        MAGoGuiDispatch::open();
        focusFirstComponent();
        // OpenMA: the lamps are checked (the original clears their flags
        // unchecked).
        setVisibleFlag(m_capsLamp, false);
        setVisibleFlag(m_symbolsLamp, false);
        showName();
        return;
    }
    if (m_name.empty()) {
        m_name = u"MechWarrior";
        m_cursor = 0xb;
    }
    MAGoGuiDispatch::open();
    focusFirstComponent();
    showName();
}

// MA 0x00098cf0 MAKeyboardNameEntry::Close
void MAKeyboardNameEntry::close() {
    m_name.clear();
    m_cursor = 0;
    MAGoGuiDispatch::close();
}

// MA 0x00097ca0 MAPlayerSetupEdit::UpdateForm
std::uint32_t MAKeyboardNameEntry::updateForm(engine::GoGuiForm* form) {
    if (!form->isEnabled())
        return engine::kCommandNone;
    return form->update();
}

// MA 0x00098850 MAKeyboardNameEntry::OnActivate. The name is a wide string
// the original edits with STLport's insert (MA 0x00098760 with MA 0x000983f0
// and its fill MA 0x00098330) and erase (MA 0x000987d0).
std::uint32_t MAKeyboardNameEntry::onActivate(GoGuiComponent* component) {
    PopupStyle style = boxStyle(400, 0x78);
    World::get();
    if (component == nullptr)
        return MAGoGuiDispatch::onActivate(component); // MA 0x001a9f80
    const std::uint32_t tab = component->tabId();
    if (tab < 10) {
        switch (tab) {
        case 2: // space
            if (m_cursor < 0xc && m_cursor != 0) {
                m_name.insert(std::min<std::size_t>(m_cursor, m_name.size()), 1, u' ');
                ++m_cursor;
            }
            break;
        case 3: // the symbols
            m_symbols = !m_symbols;
            setVisibleFlag(m_symbolsLamp, m_symbols); // unchecked in the original
            relabelKeys(m_shift || m_caps);
            break;
        case 4: {                         // done
            std::uint32_t error = 0x7dd0; // no name
            if (!m_name.empty()) {
                profiles::name(0).assign(m_name); // wcscpy(0x00384078, name)
                const std::uint32_t answer =
                    frontend::runModalMessageBox(nullptr, World::get().getText(0x7dd1), std::nullopt,
                                                 kPopupA2 | kPopupB2, &style, nullptr, 0, false, 0);
                if (answer != 1)
                    break;
                if (!MACampaignManager::saveGameExists(profiles::name(0).view())) {
                    MACampaignManager::resetProfile();
                    MACampaignManager::saveProfile(profiles::name(0).view(), 0);
                    return MAPlayerSetupEdit::staticClassId(); // 0x00383fe0
                }
                error = 0x7dd2; // the name is taken
            }
            frontend::runModalMessageBox(nullptr, World::get().getText(error), std::nullopt, kPopupOk, &style,
                                         nullptr, 0, false, 0);
            break;
        }
        case 5: // left
            if (m_cursor != 0)
                --m_cursor;
            break;
        case 6: // right
            if (m_cursor < m_name.size())
                ++m_cursor;
            break;
        case 7: // back space
            if (m_cursor != 0) {
                --m_cursor;
                if (m_cursor < m_name.size())
                    m_name.erase(m_cursor, 1);
            }
            break;
        case 8: // shift
            if (!m_caps) {
                m_shift = !m_shift;
                relabelKeys(m_shift);
            }
            break;
        case 9: // caps lock
            m_shift = false;
            m_caps = !m_caps;
            relabelKeys(m_caps);
            setVisibleFlag(m_capsLamp, m_caps); // unchecked in the original
            break;
        default:
            break;
        }
    } else if (m_name.size() < kMaxLength) {
        // A character key: the first character of its label's text.
        const std::int32_t id = keyText(tab, m_caps || m_shift);
        World::get();
        const std::u16string label = World::get().getText(static_cast<std::uint32_t>(id));
        // OpenMA: an empty text types nothing (the original types its NUL).
        if (!label.empty()) {
            m_name.insert(std::min<std::size_t>(m_cursor, m_name.size()), 1, label[0]);
            ++m_cursor;
        }
        if (m_shift) {
            m_shift = false;
            relabelKeys(false);
        }
    }
    showName();
    return MAGoGuiDispatch::onActivate(component);
}

} // namespace ma::game
