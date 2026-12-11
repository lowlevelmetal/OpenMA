#pragma once

// MAComponentList (RuntimeClass, parent MAComponent; vtable 0x2f5db0, 22
// slots, 0x14c bytes, descriptor 0x34b9c8; frontend map 8.2: "List Item
// Component"): a table of rows of cells under an optional header row, one
// row selected (drawn over a highlight rectangle) and the rows scrolled so
// that it shows. A cell has a text, an icon (a texture drawn at its left,
// the row's height square unless the icons keep their size) and a
// highlight flag. The screens fill it (the scoreboards, the network
// player and friend lists): it has no attributes of its own (slots 4 and 5
// are jumps to MAComponent's, MA 0x000aa2b0 and MA 0x000aa2c0, shared with
// MAComponentMsnMovie) and its font is the screen's.
//
// The rows and cells are STLport vectors in the original; the STLport
// helpers that build, copy, insert and free them are std::vector's and
// std::u16string's here: MA 0x000aaaf0, 0x000aad50, 0x000aad90, 0x000aae10,
// 0x000aae40, 0x000aaf70, 0x000aaff0, 0x000ab050, 0x000ab140, 0x000ab220,
// 0x000ab2af, 0x000ab2d0, 0x000ab3fb, 0x000ab430, 0x000ab4c0, 0x000abbf0,
// 0x000abc50, 0x000abd80, 0x000abdb0, 0x000abe40, 0x000ac010, 0x000ac2d0,
// 0x000ac3fb and 0x000ac4b0.
//
// Frame rate (PLAN 4.11): the original's Render also clamps the scroll
// (no rows above the first when all fit) and drops a selection past the last
// row, which the screens read in game frames; OpenMA does that at the end of
// update for a list the form draws (MAComponent::isDrawnByForm), and Render
// (drawn frames) draws with the same values. The original's slot 14 is the
// shared body MA 0x0008b690 (MAComponentHealth::Update's), which answers
// GoGuiComponent's Update (MA 0x00011690) as a bool.

#include "game/gui/MAComponent.h"

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace ma::engine {
class TextWriter;
class mgTexture;
} // namespace ma::engine

namespace ma::game {

class MAComponentList : public MAComponent {
public:
    // A cell (0x14 bytes): its icon, its text, its flags (bit 0: the
    // highlight rectangle behind the text).
    struct Cell {
        engine::mgTexture* texture = nullptr; // +0x00 (not referenced)
        std::u16string text;                  // +0x04 (an STLport wstring)
        std::uint32_t flags = 0;              // +0x10
    };
    // A row (0x14 bytes): its cells and two words the screens keep with it.
    struct Row {
        std::vector<Cell> cells; // +0x00
        std::uint32_t data = 0;  // +0x0c (the player index of a scoreboard row)
        std::uint32_t data2 = 0; // +0x10 (OpenMA: 0; AddRow leaves it unset)
    };
    using Colour = std::array<float, 4>;

    static constexpr std::uint32_t kCellHighlight = 0x1;
    // The six colours (+0xb0); 1 is the rows' text, 3 the selected row's.
    static constexpr std::size_t kColours = 6;
    static constexpr std::size_t kRowColour = 1;
    static constexpr std::size_t kSelectedColour = 3;

    // MA 0x000ac070 MAComponentList::ctor: MAComponent's; no rows, header or
    // writer; the colours {1, 0.3984375, 0.3984375, 0.3984375} but 3 and the
    // header's {1, 0.30078125, 0.2578125, 0.12109375}; the highlight 0x2e
    // 0x41 0x80 0x15; no font, no columns, rows 32 high, icons the row's
    // height, the header shown, the selected row in the rows' colour, +0x143
    // set; nothing selected, the first row first; DBNode flags |= 0x11.
    MAComponentList();
    // MA 0x000ac230 MAComponentList::dtor, MA 0x000ac490 (deleting).
    ~MAComponentList() override;

    // MA 0x000ac430 MAComponentList::Create (0x14c bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x0038455c).
    static std::uint32_t staticClassId();
    // OpenMA: the component as this class (IsKindOf), null otherwise.
    static MAComponentList* from(engine::GoGuiComponent* component);

    // slot 0 MA 0x000aa1e0 MAComponentList::GetRuntimeClass (descriptor 0x34b9c8)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 6 (+0x18) MA 0x000ac620 MAComponentList::Initialize: the base's;
    // with a font path, a text writer in the font (false when it does not
    // load) set up left and top, blending 1, with a shadow {1, 0, 0, 0}
    // offset (1, 2); the rows cleared, nothing selected, the first row first.
    bool initialize() override;
    // slot 7 (+0x1c) MA 0x000aa1f0 MAComponentList::Release: the writer
    // freed, then GoGuiComponent's.
    void release() override;
    // slot 8 (+0x20) MA 0x000aa230 MAComponentList::GetTypeName.
    const char* typeDescription() const override { return "List Item Component"; }
    // slot 13 (+0x34) MA 0x000aa7d0 MAComponentList::Render (drawn frames):
    // in the editor's form mode two outlines only; else the header row (when
    // shown) and the rows from the first shown that fit.
    bool render() override;
    // slot 14 (+0x38): OpenMA (the original's is the shared MA 0x0008b690,
    // GoGuiComponent's MA 0x00011690 as a bool): GoGuiComponent's, then
    // Render's clamps (see above).
    bool update() override;
    // slot 15 (+0x3c) MA 0x000aa240 MAComponentList::GetHelpText.
    const char* helpText() const override { return "Displays a list of items (supports multiple columns)"; }

    // --- rows ------------------------------------------------------------------------------------
    // MA 0x000ac500: a row appended with cell 0's text and icon and the row's
    // data; its index.
    std::int32_t addRow(std::u16string_view text, engine::mgTexture* icon, std::uint32_t data);
    // MA 0x000ac5e0: no rows, nothing selected, the first row first.
    void clearRows();
    std::int32_t rowCount() const { return static_cast<std::int32_t>(m_rows.size()); }
    const std::vector<Row>& rows() const { return m_rows; }
    // MA 0x000aa960 / MA 0x000aa9b0: a row's data words; false for no row.
    bool setRowData(std::int32_t row, std::uint32_t data);
    bool setRowData2(std::int32_t row, std::uint32_t data);
    // MA 0x000aaa70 / MA 0x000aaab0: a row's data words, 0 for no row.
    std::uint32_t rowData(std::int32_t row) const;
    std::uint32_t rowData2(std::int32_t row) const;
    // MA 0x000abad0, MA 0x000abb30, MA 0x000abb90: a cell's text, text by
    // id (the text manager's string) or icon, the row's cells grown to
    // reach the column; false for no row.
    bool setCellText(std::int32_t row, std::int32_t column, std::u16string_view text);
    bool setCellTextId(std::int32_t row, std::int32_t column, std::uint32_t textId);
    bool setCellIcon(std::int32_t row, std::int32_t column, engine::mgTexture* icon);
    // MA 0x000aaa00: a cell's text, the empty string 0x0052ab14 for no cell.
    const std::u16string& cellText(std::int32_t row, std::int32_t column) const;
    // MA 0x000aa8d0: a cell's highlight flag set or cleared (the original also
    // writes the cell one past the last; OpenMA ignores that column).
    void setCellHighlight(std::int32_t row, std::int32_t column, bool on);

    // --- the header ------------------------------------------------------------------------------
    // MA 0x000aba70, MA 0x000aba90, MA 0x000abab0: a header cell's text by
    // id, text or icon.
    void setHeaderTextId(std::int32_t column, std::uint32_t textId);
    void setHeaderText(std::int32_t column, std::u16string_view text);
    void setHeaderIcon(std::int32_t column, engine::mgTexture* icon);
    const std::vector<Cell>& header() const { return m_header; }

    // --- columns and selection -------------------------------------------------------------------
    // MA 0x000aab40: column `column`'s width, the columns before it added
    // with the same width when missing.
    void setColumnWidth(std::int32_t column, std::int32_t width);
    const std::vector<std::int32_t>& columnWidths() const { return m_columnWidths; }
    // MA 0x000aa580: the row selected and scrolled into view.
    void selectRow(std::int32_t row);
    // MA 0x000aa4f0: the rows scrolled so that `row` shows.
    void scrollToRow(std::int32_t row);
    std::int32_t selectedRow() const { return m_selected; }
    std::int32_t firstShownRow() const { return m_firstShown; }
    // The rows that fit under the header: (height - header) / row height.
    std::int32_t rowsShown() const;

    // --- what the screens write --------------------------------------------------------------------
    const std::string& fontPath() const { return m_fontPath; }
    void setFontPath(std::string_view path) { m_fontPath = path; } // +0x124
    std::int32_t rowHeight() const { return m_rowHeight; }
    void setRowHeight(std::int32_t height) { m_rowHeight = height; } // +0x13c
    // +0x142: the selected row's text in the rows' colour (else colour 3).
    void setSelectedInRowColour(bool on) { m_selectedInRowColour = on; }
    bool selectedInRowColour() const { return m_selectedInRowColour; }
    void setShowHeader(bool on) { m_showHeader = on; }     // +0x141
    void setIconsFillRow(bool on) { m_iconsFillRow = on; } // +0x140
    const Colour& colour(std::size_t i) const { return m_colours[i]; }
    void setColour(std::size_t i, const Colour& c) { m_colours[i] = c; }
    const Colour& headerColour() const { return m_headerColour; }
    bool flag143() const { return m_unknown143; } // +0x143
    const Rgba8& highlightColour() const { return m_highlight; }
    engine::TextWriter* writer() const { return m_writer.get(); }

private:
    // MA 0x000ab710, MA 0x000ab540, MA 0x000ab8d0: cells grown to reach the
    // column (empty cells), then the column's text, text by id or icon.
    static Cell& cellAt(std::vector<Cell>& cells, std::int32_t column);
    // MA 0x000aa2d0: a cell at (x, y) `width` wide: its icon, then its
    // highlight and text in what remains of the width.
    void drawCell(std::int32_t x, std::int32_t y, std::int32_t width, const Cell& cell, const Colour& colour);
    // MA 0x000aa5a0: a row's cells along the columns at y (the highlight
    // rectangle first when `highlight`); the next row's y (y itself for a
    // row without cells).
    std::int32_t drawRow(std::int32_t y, const std::vector<Cell>& cells, const Colour& colour,
                         bool highlight);
    // MA 0x000aa680: the clamps, then the rows shown from y.
    void drawRows(std::int32_t y);
    // The clamps of MA 0x000aa680: the first row 0 when all rows fit, no
    // selection past the last row.
    void clampForDraw();

    std::vector<Row> m_rows;                      // +0x94..+0x9c
    std::vector<Cell> m_header;                   // +0xa0..+0xa8
    std::unique_ptr<engine::TextWriter> m_writer; // +0xac (0x40 bytes)
    std::array<Colour, kColours> m_colours;       // +0xb0
    Colour m_headerColour;                        // +0x110
    Rgba8 m_highlight = {0x2e, 0x41, 0x80, 0x15}; // +0x120
    std::string m_fontPath;                       // +0x124
    std::vector<std::int32_t> m_columnWidths;     // +0x130..+0x138
    std::int32_t m_rowHeight = 0x20;              // +0x13c
    bool m_iconsFillRow = true;                   // +0x140
    bool m_showHeader = true;                     // +0x141
    bool m_selectedInRowColour = true;            // +0x142
    bool m_unknown143 = true;                     // +0x143, set by the constructor; nothing reads it
    std::int32_t m_selected = -1;                 // +0x144
    std::int32_t m_firstShown = 0;                // +0x148
};

} // namespace ma::game
