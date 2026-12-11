#include "game/gui/MAComponentList.h"

#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/render/mgTexture.h"
#include "engine/sprite/Sprite2DMgr.h"
#include "engine/text/TextManager.h"
#include "engine/text/TextWriter.h"
#include "engine/text/mgFont.h"
#include "game/world/World.h"

namespace ma::game {

namespace {

// The colours the constructor writes: {1, 0.3984375 x 3} (0x3ecc0000) and
// {1, 0.30078125, 0.2578125, 0.12109375} (0x3e9a0000, 0x3e840000,
// 0x3df80000) for the selected row and the header.
constexpr MAComponentList::Colour kGrey = {1.0f, 0.3984375f, 0.3984375f, 0.3984375f};
constexpr MAComponentList::Colour kRed = {1.0f, 0.30078125f, 0.2578125f, 0.12109375f};

// The shadow colour Initialize gives the writer: {1, 0, 0, 0}.
constexpr std::array<float, 4> kShadowColour = {1.0f, 0.0f, 0.0f, 0.0f};

// The 255 the icon colour is scaled by (0x002e8518).
constexpr float k255 = 255.0f;

// The editor outline's colour: 0x00 0xff 0xff 0x80.
constexpr engine::ColorBytes kOutline = {0x00, 0xff, 0xff, 0x80};

// The empty string 0x0052ab14.
const std::u16string& emptyText() {
    static const std::u16string empty;
    return empty;
}

// wcslen: the text up to its first NUL.
std::u16string_view upToNul(std::u16string_view text) {
    const std::size_t nul = text.find(u'\0');
    return nul == std::u16string_view::npos ? text : text.substr(0, nul);
}

engine::TextRect textRect(std::int32_t x, std::int32_t y, std::int32_t w, std::int32_t h) {
    return {x, y, w, h};
}

} // namespace

// MA 0x000ac070 MAComponentList::ctor
MAComponentList::MAComponentList() {
    m_headerColour = kRed;
    for (std::size_t i = 0; i < kColours; ++i)
        m_colours[i] = i == kSelectedColour ? kRed : kGrey;
    m_flags |= kNodeFlag1 | kNodeFlag10;
}

// MA 0x000ac230 MAComponentList::dtor, MA 0x000ac490 MAComponentList::ScalarDeletingDtor
MAComponentList::~MAComponentList() = default;

// MA 0x000ac430 MAComponentList::Create
std::unique_ptr<engine::RuntimeObj> MAComponentList::create() {
    return std::make_unique<MAComponentList>();
}

std::uint32_t MAComponentList::staticClassId() {
    static const std::uint32_t id = engine::classId("MAComponentList");
    return id;
}

MAComponentList* MAComponentList::from(engine::GoGuiComponent* component) {
    return component != nullptr && component->isKindOf(staticClassId())
               ? static_cast<MAComponentList*>(component)
               : nullptr;
}

// MA 0x000aa1e0 MAComponentList::GetRuntimeClass
const moe::ClassInfo& MAComponentList::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAComponentList");
    return info;
}

// MA 0x000ac620 MAComponentList::Initialize
bool MAComponentList::initialize() {
    if (!GoGuiComponent::initialize())
        return false;
    if (!m_fontPath.empty()) {
        engine::FontManager* fonts = World::get().fontManager(); // MA 0x0007b3e0 on the World: +0x30
        m_writer = std::make_unique<engine::TextWriter>();       // MA 0x0007b4d0
        engine::mgFont* font = nullptr;
        // MA 0x0021cb90 FontManager::LoadFont(path, &font, 0). OpenMA: no font
        // without a font manager.
        if (fonts == nullptr || !fonts->loadFont(m_fontPath, &font, false) || font == nullptr) {
            m_writer.reset(); // MA 0x0007b380
            return false;
        }
        m_writer->setFont(font);                 // MA 0x0007b540
        font->release();                         // the font's slot 3 (+0x0c)
        m_writer->setHAlign(0);                  // MA 0x0007b4b0
        m_writer->setVAlign(0);                  // MA 0x00207df0
        m_writer->setBlend(1);                   // MA 0x0007b3d0
        m_writer->setShadow(true);               // MA 0x0007b490
        m_writer->setShadowColor(kShadowColour); // MA 0x0007b420
        m_writer->setShadowOffset(1, 2);         // MA 0x0007b450
    }
    m_rows.clear(); // MA 0x000ac4b0
    m_selected = -1;
    m_firstShown = 0;
    return true;
}

// MA 0x000aa1f0 MAComponentList::Release
void MAComponentList::release() {
    m_writer.reset(); // MA 0x0007b380
    GoGuiComponent::release();
}

// --- rows -----------------------------------------------------------------------------------------

// MA 0x000ab710 (text), MA 0x000ab540 (text by id), MA 0x000ab8d0 (icon):
// their common growth (each new cell built by the STLport helpers, std::
// vector's here)
MAComponentList::Cell& MAComponentList::cellAt(std::vector<Cell>& cells, std::int32_t column) {
    const auto index = static_cast<std::size_t>(static_cast<std::uint32_t>(column));
    while (cells.size() <= index)
        cells.emplace_back();
    return cells[index];
}

// MA 0x000ac500 (the row appended by the STLport insert MA 0x000ac2d0 and
// its helpers, std::vector's here)
std::int32_t MAComponentList::addRow(std::u16string_view text, engine::mgTexture* icon, std::uint32_t data) {
    m_rows.emplace_back();
    Row& row = m_rows.back();
    row.data = data;
    cellAt(row.cells, 0).text = std::u16string(upToNul(text)); // MA 0x000ab710
    cellAt(row.cells, 0).texture = icon;                       // MA 0x000ab8d0
    return rowCount() - 1;
}

// MA 0x000ac5e0
void MAComponentList::clearRows() {
    m_rows.clear(); // MA 0x000ac4b0
    m_selected = -1;
    m_firstShown = 0;
}

namespace {

// The row test the accessors share: unsigned below the count and not
// negative.
bool validRow(std::int32_t row, std::size_t count) {
    return static_cast<std::uint32_t>(row) < count && row >= 0;
}

} // namespace

// MA 0x000aa960
bool MAComponentList::setRowData(std::int32_t row, std::uint32_t data) {
    if (!validRow(row, m_rows.size()))
        return false;
    m_rows[static_cast<std::size_t>(row)].data = data;
    return true;
}

// MA 0x000aa9b0
bool MAComponentList::setRowData2(std::int32_t row, std::uint32_t data) {
    if (!validRow(row, m_rows.size()))
        return false;
    m_rows[static_cast<std::size_t>(row)].data2 = data;
    return true;
}

// MA 0x000aaa70
std::uint32_t MAComponentList::rowData(std::int32_t row) const {
    return validRow(row, m_rows.size()) ? m_rows[static_cast<std::size_t>(row)].data : 0;
}

// MA 0x000aaab0
std::uint32_t MAComponentList::rowData2(std::int32_t row) const {
    return validRow(row, m_rows.size()) ? m_rows[static_cast<std::size_t>(row)].data2 : 0;
}

// MA 0x000abad0 (MA 0x000ab710 on the row's cells)
bool MAComponentList::setCellText(std::int32_t row, std::int32_t column, std::u16string_view text) {
    if (!validRow(row, m_rows.size()))
        return false;
    cellAt(m_rows[static_cast<std::size_t>(row)].cells, column).text = std::u16string(upToNul(text));
    return true;
}

// MA 0x000abb30 (MA 0x000ab540 on the row's cells)
bool MAComponentList::setCellTextId(std::int32_t row, std::int32_t column, std::uint32_t textId) {
    if (!validRow(row, m_rows.size()))
        return false;
    Cell& cell = cellAt(m_rows[static_cast<std::size_t>(row)].cells, column);
    // MA 0x0021c700 TextManager::GetString. OpenMA: empty without a text
    // manager.
    const engine::TextManager* text = World::get().textManager();
    cell.text = text != nullptr ? std::u16string(upToNul(text->getString(textId))) : std::u16string();
    return true;
}

// MA 0x000abb90 (MA 0x000ab8d0 on the row's cells)
bool MAComponentList::setCellIcon(std::int32_t row, std::int32_t column, engine::mgTexture* icon) {
    if (!validRow(row, m_rows.size()))
        return false;
    cellAt(m_rows[static_cast<std::size_t>(row)].cells, column).texture = icon;
    return true;
}

// MA 0x000aaa00
const std::u16string& MAComponentList::cellText(std::int32_t row, std::int32_t column) const {
    if (!validRow(row, m_rows.size()))
        return emptyText();
    const std::vector<Cell>& cells = m_rows[static_cast<std::size_t>(row)].cells;
    if (!validRow(column, cells.size()))
        return emptyText();
    return cells[static_cast<std::size_t>(column)].text;
}

// MA 0x000aa8d0
void MAComponentList::setCellHighlight(std::int32_t row, std::int32_t column, bool on) {
    if (!validRow(row, m_rows.size()))
        return;
    std::vector<Cell>& cells = m_rows[static_cast<std::size_t>(row)].cells;
    // The original takes a column up to the count (one past the last cell);
    // OpenMA only the cells there are.
    if (static_cast<std::uint32_t>(column) >= cells.size())
        return;
    std::uint32_t& flags = cells[static_cast<std::size_t>(column)].flags;
    flags = on ? (flags | kCellHighlight) : (flags & ~kCellHighlight);
}

// --- the header -----------------------------------------------------------------------------------

// MA 0x000aba70 (MA 0x000ab540 on the header)
void MAComponentList::setHeaderTextId(std::int32_t column, std::uint32_t textId) {
    Cell& cell = cellAt(m_header, column);
    const engine::TextManager* text = World::get().textManager();
    cell.text = text != nullptr ? std::u16string(upToNul(text->getString(textId))) : std::u16string();
}

// MA 0x000aba90 (MA 0x000ab710 on the header)
void MAComponentList::setHeaderText(std::int32_t column, std::u16string_view text) {
    cellAt(m_header, column).text = std::u16string(upToNul(text));
}

// MA 0x000abab0 (MA 0x000ab8d0 on the header)
void MAComponentList::setHeaderIcon(std::int32_t column, engine::mgTexture* icon) {
    cellAt(m_header, column).texture = icon;
}

// --- columns and selection ------------------------------------------------------------------------

// MA 0x000aab40
void MAComponentList::setColumnWidth(std::int32_t column, std::int32_t width) {
    const auto index = static_cast<std::size_t>(static_cast<std::uint32_t>(column));
    while (m_columnWidths.size() <= index)
        m_columnWidths.push_back(width);
    m_columnWidths[index] = width;
}

std::int32_t MAComponentList::rowsShown() const {
    const std::int32_t header = m_showHeader ? m_rowHeight : 0;
    // OpenMA: a row height of 0 (the original divides by zero) shows none.
    if (m_rowHeight == 0)
        return 0;
    return (m_viewportHeight - header) / m_rowHeight;
}

// MA 0x000aa4f0
void MAComponentList::scrollToRow(std::int32_t row) {
    if (!validRow(row, m_rows.size()))
        return;
    const std::int32_t shown = rowsShown();
    if (row < m_firstShown) {
        m_firstShown = row;
        return;
    }
    if (m_firstShown - 1 + shown < row) {
        const std::int32_t first = row - shown + 1;
        m_firstShown = first < 1 ? 0 : first;
    }
}

// MA 0x000aa580
void MAComponentList::selectRow(std::int32_t row) {
    m_selected = row;
    scrollToRow(row);
}

// --- drawing --------------------------------------------------------------------------------------

// MA 0x000aa2d0
void MAComponentList::drawCell(std::int32_t x, std::int32_t y, std::int32_t width, const Cell& cell,
                               const Colour& colour) {
    if (cell.texture != nullptr) {
        std::int32_t w = 0;
        std::int32_t h = 0;
        cell.texture->getSize(&w, &h); // slot 3
        const std::int32_t iconHeight = m_iconsFillRow ? m_rowHeight : h;
        const std::int32_t top = (m_rowHeight / 2 - iconHeight / 2) + y;
        const std::array<std::int32_t, 4> source = {0, 0, w, h};
        std::array<std::int32_t, 4> rect = {x, top, w, h};
        if (m_iconsFillRow) {
            rect[2] = rect[3] = m_rowHeight;
            w = h = m_rowHeight;
        }
        // The colour's bytes from its floats (ftol(c * 255), the low byte
        // each): blue, green, red, alpha from v[3] down to v[0].
        const auto byte = [](float c) {
            return static_cast<std::uint8_t>(ftol32(static_cast<X87>(c) * static_cast<X87>(k255)));
        };
        const engine::ColorBytes bytes = {byte(colour[3]), byte(colour[2]), byte(colour[1]), byte(colour[0])};
        engine::Sprite2DMgr::get()->drawTexture(cell.texture, source.data(), rect.data(),
                                                engine::packColor(bytes), 2); // MA 0x000111d0, MA 0x00048d00
        x += w;
        width -= w;
    }
    const std::array<std::int32_t, 4> textBox = {x, y, width, m_rowHeight};
    if ((cell.flags & kCellHighlight) != 0)
        engine::Sprite2DMgr::get()->drawRect(textBox.data(), m_highlight, nullptr); // MA 0x00047a20
    if (cell.text.empty() || m_writer == nullptr)
        return;
    // The writer's colour kept and put back (MA 0x0007b410, 0x0007b3f0).
    const std::array<float, 4> saved = m_writer->color();
    m_writer->setColor(colour);
    engine::drawText(textRect(x, y, width, m_rowHeight), textRect(0, 0, width, m_rowHeight), *m_writer,
                     cell.text); // MA 0x0007ae90
    m_writer->setColor(saved);
}

// MA 0x000aa5a0
std::int32_t MAComponentList::drawRow(std::int32_t y, const std::vector<Cell>& cells, const Colour& colour,
                                      bool highlight) {
    std::int32_t x = m_viewportX;
    if (cells.empty())
        return y;
    if (highlight) {
        const std::array<std::int32_t, 4> rect = {m_viewportX, y, m_viewportWidth, m_rowHeight};
        engine::Sprite2DMgr::get()->drawRect(rect.data(), m_highlight, nullptr); // MA 0x00047a20
    }
    for (std::size_t i = 0; i < cells.size() && i < m_columnWidths.size(); ++i) {
        drawCell(x, y, m_columnWidths[i], cells[i], colour);
        x += m_columnWidths[i];
    }
    return m_rowHeight + y;
}

// The clamps of MA 0x000aa680
void MAComponentList::clampForDraw() {
    const auto shown = static_cast<std::uint32_t>(rowsShown());
    if (m_rows.size() < shown)
        m_firstShown = 0;
    if (m_rows.size() <= static_cast<std::uint32_t>(m_selected))
        m_selected = -1;
}

// MA 0x000aa680
void MAComponentList::drawRows(std::int32_t y) {
    clampForDraw();
    const auto shown = static_cast<std::uint32_t>(rowsShown());
    for (auto i = static_cast<std::uint32_t>(m_firstShown);; ++i) {
        std::uint32_t end = shown + static_cast<std::uint32_t>(m_firstShown);
        if (m_rows.size() < end)
            end = static_cast<std::uint32_t>(m_rows.size());
        if (end <= i)
            break;
        const bool selected = i == static_cast<std::uint32_t>(m_selected);
        const Colour& colour =
            (!selected || m_selectedInRowColour) ? m_colours[kRowColour] : m_colours[kSelectedColour];
        y = drawRow(y, m_rows[i].cells, colour, selected);
    }
}

// MA 0x000aa7d0 MAComponentList::Render
bool MAComponentList::render() {
    if (!MAComponent::render())
        return false;
    std::array<std::int32_t, 4> rect = {m_viewportX, m_viewportY, m_viewportWidth, m_viewportHeight};
    if (formShowsOutlines()) {
        engine::Sprite2DMgr* sprites = engine::Sprite2DMgr::get(); // MA 0x000111d0
        sprites->drawRect(rect.data(), kOutline, nullptr);         // MA 0x00047a20
        rect = {rect[0] + 2, rect[1] + 2, rect[2] - 2, rect[3] - 2};
        sprites->drawRect(rect.data(), kOutline, nullptr);
        return true;
    }
    std::int32_t y = m_viewportY;
    if (m_showHeader)
        y = drawRow(y, m_header, m_headerColour, false);
    drawRows(y);
    return true;
}

// OpenMA (slot 14; the original's is the shared MA 0x0008b690, which answers
// GoGuiComponent's Update, MA 0x00011690)
bool MAComponentList::update() {
    if (!GoGuiComponent::update())
        return false;
    if (isDrawnByForm() && !formShowsOutlines())
        clampForDraw();
    return true;
}

} // namespace ma::game
