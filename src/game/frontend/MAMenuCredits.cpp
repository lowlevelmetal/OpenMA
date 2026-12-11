#include "game/frontend/MAMenuCredits.h"

#include "engine/bootstrap/Registry.h"
#include "engine/core/DBNode.h"
#include "engine/core/GameTimer.h"
#include "engine/gogui/GoGuiComponent.h"
#include "engine/gogui/GoGuiForm.h"
#include "game/frontend/MenuInput.h"
#include "game/world/World.h"
#include "input/InputLayer.h"

#include <cstdio>

namespace ma::game {

using engine::GoGuiComponent;

namespace {

bool g_carryFraction = true; // 0x0034b18c

// The first child of a page's root (form +0x2c, root +0x1c).
GoGuiComponent* firstComponent(engine::GoGuiForm* page) {
    engine::DBNode* root = page != nullptr ? page->root() : nullptr;
    return root != nullptr ? GoGuiComponent::fromNode(root->child()) : nullptr;
}

} // namespace

bool MAMenuCredits::carryFraction() {
    return g_carryFraction;
}
void MAMenuCredits::setCarryFraction(bool on) {
    g_carryFraction = on;
}

// MA 0x000975c0 MAMenuCredits::ctor
MAMenuCredits::MAMenuCredits() {
    m_showBackground = true; // +0x1c
}

// MA 0x00097610 MAMenuCredits::dtor, MA 0x00097700 MAMenuCredits::ScalarDeletingDtor
MAMenuCredits::~MAMenuCredits() {
    deletePages();
}

// MA 0x00097670 MAMenuCredits::Create
std::unique_ptr<engine::RuntimeObj> MAMenuCredits::create() {
    return std::make_unique<MAMenuCredits>();
}

std::uint32_t MAMenuCredits::staticClassId() {
    static const std::uint32_t id = engine::classId("MAMenuCredits"); // 0x00383ec4
    return id;
}

// MA 0x00097300 MAMenuCredits::GetRuntimeClass
const moe::ClassInfo& MAMenuCredits::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAMenuCredits");
    return info;
}

engine::GoGuiForm* MAMenuCredits::pageAt(std::int32_t index) const {
    if (index < 0 || static_cast<std::size_t>(index) >= m_pages.size())
        return nullptr;
    return m_pages[static_cast<std::size_t>(index)];
}

// MA 0x00097370 (named maybe_MAMenuCredits::Helper_97370) (assembly read)
std::int32_t MAMenuCredits::scrollStep() {
    // FLD 1.0f, FDIV the page time (float), FMUL the frame time (double
    // 0x00364600), FMUL 480.0f, FADD the fraction: all on the x87 stack.
    const X87 lines =
        ((static_cast<X87>(1.0f) / static_cast<X87>(m_pageSeconds)) * engine::gameTimer().frameDt()) *
            static_cast<X87>(kScrollScale) +
        static_cast<X87>(m_fraction);
    const std::int32_t whole = ftol32(lines);                         // _ftol2
    m_fraction = static_cast<float>(lines - static_cast<X87>(whole)); // FILD, FSUBR, FSTP
    if (!g_carryFraction)
        m_fraction = 0.0f;
    const std::int32_t offset = m_offset + whole;
    m_offset = offset;
    if (offset >= kScreenLines)
        ++m_page;
    m_offset = offset % kScreenLines; // IDIV
    return -whole;
}

// MA 0x000973e0 (named maybe_MAMenuCredits::Helper_973e0)
void MAMenuCredits::shiftComponents(GoGuiComponent* first, std::int32_t dy) {
    // Down the first-child chain, each component's siblings walked the same
    // way.
    for (GoGuiComponent* c = first; c != nullptr; c = GoGuiComponent::fromNode(c->child())) {
        if ((c->componentFlags() & GoGuiComponent::kFlag8) != 0) {
            engine::GoGuiRect r = c->viewport();
            r.y += dy; // ViewportY (+0x5c); X, width and height written back as they were
            c->setViewport(r);
        }
        shiftComponents(GoGuiComponent::fromNode(c->sibling()), dy);
    }
}

// MA 0x00097440 (named maybe_MAMenuCredits::Helper_97440)
void MAMenuCredits::scroll() {
    const std::int32_t dy = scrollStep();
    if (engine::GoGuiForm* previous = pageAt(m_page - 1))
        shiftComponents(firstComponent(previous), dy);
    if (engine::GoGuiForm* current = pageAt(m_page))
        shiftComponents(firstComponent(current), dy);
}

// MA 0x000974b0 (named maybe_MAMenuCredits::Helper_974b0)
void MAMenuCredits::deletePages() {
    for (engine::GoGuiForm*& page : m_pages) {
        delete page; // slot 0 with 1
        page = nullptr;
    }
    m_pages.clear();
    m_pageCount = 0;
}

// MA 0x00097720 (named maybe_MAMenuCredits::LoadForms_97720)
bool MAMenuCredits::loadPage() {
    char path[64];
    std::snprintf(path, sizeof path, "\\Menus\\Credits\\Credits%.2d.ggf", m_page);
    engine::GoGuiForm* page = loadForm(path);
    if (page == nullptr)
        return false;
    engine::DBNode::initializeTree(page->root()); // MA 0x00022c10
    focusFirstComponent();
    removeForm(page);
    m_pages.push_back(page);
    return true;
}

// MA 0x000977c0 (named maybe_MAMenuCredits::Helper_977c0)
void MAMenuCredits::loadPages() {
    // The vector emptied without deleting (Close deleted the pages before).
    m_pages.clear();
    m_pageCount = 0;
    m_page = 0;
    for (;;) {
        const bool loaded = loadPage();
        if (engine::GoGuiForm* page = pageAt(m_page))
            shiftComponents(firstComponent(page), kScreenLines);
        ++m_page;
        if (!loaded)
            break;
        ++m_pageCount;
    }
    m_page = 0;
}

// MA 0x00097850 MAMenuCredits::Open
void MAMenuCredits::open() {
    m_offset = 0;
    m_fraction = 0.0f;
    m_byte50 = false;
    MAGoGuiDispatch::open();
    loadPages();
}

// MA 0x000975b0 MAMenuCredits::Close
void MAMenuCredits::close() {
    deletePages();
    MAGoGuiDispatch::close();
}

// MA 0x00097510 MAMenuCredits::Update
std::uint32_t MAMenuCredits::update() {
    scroll();
    const std::uint32_t command = MAGoGuiDispatch::update();
    if (engine::GoGuiForm* previous = pageAt(m_page - 1))
        updateForm(previous); // slot 15
    if (engine::GoGuiForm* current = pageAt(m_page))
        updateForm(current);
    if (m_page < m_pageCount) {
        const input::ChannelTable* table = menu_input::channels();
        const bool released =
            table != nullptr && table->anyButtonReleased(0); // MA 0x0001c4c0 Input::AnyPressedB
        const input::InputLayer* in = World::inputLayer();
        const bool changed = in != nullptr && in->deviceChanges(nullptr, nullptr); // MA 0x0001c400
        if (!released && !changed)
            return command;
    }
    return engine::kCommandCloseForm;
}

// MA 0x00097310 MAMenuCredits::RenderUnderlay
void MAMenuCredits::renderUnderlay() {
    engine::GoGuiDispatch::renderUnderlay();
    if (engine::GoGuiForm* previous = pageAt(m_page - 1))
        renderForm(previous); // slot 16
    if (engine::GoGuiForm* current = pageAt(m_page))
        renderForm(current);
}

} // namespace ma::game
