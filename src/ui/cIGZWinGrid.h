#pragma once

#include <cstddef>
#include <cstdint>

#include "gz/cIGZUnknown.h"

class cIGZBuffer;
class cIGZFont;
class cIGZLegacyImage;
class cIGZMessageTarget;
class cIGZString;
class cIGZWin;
struct cGZRect;
namespace ifaces {
class cIGZWin;
} // namespace ifaces

namespace wingrid {

struct CellContent;
struct LineFormat;
template <class Value> class Matrix;
using ContentMatrix = Matrix<CellContent *>;

// A colour no style sets (the bits of 2.0f): nothing is drawn in it.
constexpr uint32_t kColorNone = 0x40000000;

struct CellIndex {
    int32_t column;
    int32_t row;
    bool operator==(const CellIndex &) const = default;
};

// How a cell, a column, a row or the headers are drawn. A cell's own style is kept in the style pool.
struct CellStyle {
    static constexpr uint8_t kUnset = 0;
    static constexpr uint8_t kLeft = 2;
    static constexpr uint8_t kCenter = 3;
    static constexpr uint8_t kRight = 4;
    static constexpr uint8_t kTop = 5;
    static constexpr uint8_t kMiddle = 6;
    static constexpr uint8_t kBottom = 7;
    static constexpr uint8_t kWrapUnset = 0xff;

    CellStyle() {}                            // 0x940a6e: everything unset
    static void *operator new(size_t size);   // 0x940e89: from the style pool
    static void operator delete(void *style); // 0x940ec0

    static constexpr uint32_t kColorCount = 6;
    uint32_t &Color(uint32_t index); // the colours below by their index, 0 to 5

    cIGZFont *mFont = nullptr;                // +0x00 counted where the style is kept
    uint32_t mTextColor = kColorNone;         // +0x04
    uint32_t mBackColor = kColorNone;         // +0x08
    uint32_t mDisabledTextColor = kColorNone; // +0x0c
    uint32_t mDisabledBackColor = kColorNone; // +0x10
    uint32_t mSelectedTextColor = kColorNone; // +0x14
    uint32_t mSelectedBackColor = kColorNone; // +0x18
    uint8_t mWrap = kWrapUnset;               // +0x1c
    uint8_t mHorizontalAlign = kUnset;        // +0x1d
    uint8_t mVerticalAlign = kUnset;          // +0x1e
    // 0: unset, InitDefaultStyles' default too (0x9484d2). Unused: set by slot 100, read by nothing in the grid.
    uint8_t mUnidentified1f = 0; // +0x1f
    // A colour that InitDefaultStyles makes black (0x9484e1, 0x9485f9). Unused: set by slot 100, read by nothing in the
    // grid.
    uint32_t mUnidentified20 = kColorNone; // +0x20
};
static_assert(sizeof(CellStyle) == 0x24 && offsetof(CellStyle, mVerticalAlign) == 0x1e, "CellStyle layout");

} // namespace wingrid

// The script handler's own spelling of a cell's style (cGZLegacyHandlers5: the cell attribute's font and five words).
struct GridCellFont {
    cIGZFont *font = nullptr;
    uint32_t words[6] = {wingrid::kColorNone, wingrid::kColorNone, wingrid::kColorNone,
                         wingrid::kColorNone, wingrid::kColorNone, wingrid::kColorNone};
    uint8_t style[4] = {wingrid::CellStyle::kWrapUnset, 0, 0, 0}; // the wrap, the two alignments, mUnidentified1f
    uint32_t last = wingrid::kColorNone;

    wingrid::CellStyle ToStyle() const
    {
        wingrid::CellStyle out;
        out.mFont = font;
        out.mTextColor = words[0];
        out.mBackColor = words[1];
        out.mDisabledTextColor = words[2];
        out.mDisabledBackColor = words[3];
        out.mSelectedTextColor = words[4];
        out.mSelectedBackColor = words[5];
        out.mWrap = style[0];
        out.mHorizontalAlign = style[1];
        out.mVerticalAlign = style[2];
        out.mUnidentified1f = style[3];
        out.mUnidentified20 = last;
        return out;
    }
};

// The grid window's own interface (GZWinGrid, iid 0xdaa6b9be; vtable 0xe557d0, 148 slots), the primary one of cGZWinGrid
// (gz/cGZWinGrid.h). Columns and rows count from 0; a colour is native unless it says RGB. The bool a setter returns says
// that it took the value; most always do.
class cIGZWinGrid : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0xdaa6b9be;

    // How two contents are ordered (slots 137 and 138): below 0, 0 or above 0. Null asks the grid's own order.
    using CompareContents = int(__cdecl *)(const wingrid::CellContent *a, const wingrid::CellContent *b);
    // SetCellText, SetCellImage, SetCellWindow: this column or row is the first free one.
    static constexpr int32_t kAppend = INT32_MAX;

    virtual bool Activate() = 0;                                                        // 3
    virtual bool Teardown() = 0;                                                        // 4
    virtual ifaces::cIGZWin *GetWindow() = 0;                                           // 5: the window, not counted
    virtual bool LayOutNow() = 0;                                                       // 6
    virtual void SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom) = 0; // 7
    virtual bool GetGridArea(cGZRect *out) = 0;                                         // 8: without margins and scrollbars
    virtual bool GetCellsArea(cGZRect *out) = 0;                                        // 9: and without the headers

    // ---- flags (cGZWinGrid's kRedrawOnFocus and on) ----
    virtual void SetFlags(uint32_t mask) = 0;      // 10: nothing when one of them is set already
    virtual void SetGridFlags(uint32_t flags) = 0; // 11: all of them
    virtual void ClearFlags(uint32_t mask) = 0;    // 12
    virtual bool HasFlags(uint32_t mask) = 0;      // 13: any of them
    virtual uint32_t GetGridFlags() = 0;           // 14

    // ---- the cells' font and colours ----
    virtual void SetFontObject(cIGZFont *font) = 0;                       // 15
    virtual cIGZFont *GetFontObject() = 0;                                // 16: not counted
    virtual bool SetFontId(uint32_t id) = 0;                              // 17: 0 is the default font
    virtual bool GetFontId(uint32_t *id) = 0;                             // 18
    virtual bool SetColorRGB(uint32_t index, uint32_t rgb) = 0;           // 19: false for an index above 5
    virtual bool SetColor(uint32_t color, uint32_t index) = 0;            // 20
    virtual bool GetColorRGB(uint32_t index, uint32_t *rgb) = 0;          // 21
    virtual bool GetColor(uint32_t *color, uint32_t index) = 0;           // 22
    virtual bool SetColumnColor(uint32_t color, uint32_t index, int32_t first, int32_t count) = 0; // 23
    virtual bool SetRowColor(uint32_t color, uint32_t index, int32_t first, int32_t count) = 0;    // 24

    // ---- looks ----
    virtual bool SetSingleLine(bool on) = 0;                                                   // 25
    virtual bool IsSingleLine() = 0;                                                           // 26
    virtual bool GetMargins(int32_t *left, int32_t *top, int32_t *right, int32_t *bottom) = 0; // 27
    virtual bool SetMargins(int32_t left, int32_t top, int32_t right, int32_t bottom) = 0;     // 28
    virtual bool GetCellPadding(int32_t *left, int32_t *top, int32_t *right, int32_t *bottom) = 0; // 29
    virtual bool SetCellPadding(int32_t left, int32_t top, int32_t right, int32_t bottom) = 0; // 30
    virtual void SetOuterFrame(bool on, uint32_t color) = 0;                                   // 31
    virtual bool ReadFrameColor(uint32_t *color) = 0;                                          // 32
    virtual uint32_t GetFrameColor() = 0;                                                      // 33
    virtual bool SetFrameColor(uint32_t color) = 0;                                            // 34
    virtual void LockLayout(bool lock) = 0;                                                    // 35: counted
    // 36: made a list of `columns` columns whose rows are selected, one of them at the start unless none may be.
    virtual bool SetUpList(int32_t columns, int32_t maxSelection, bool allowNoSelection) = 0;

    // ---- scrolling ----
    virtual bool ScrollRows(int32_t delta) = 0;             // 37
    virtual bool ScrollColumns(int32_t delta) = 0;          // 38
    virtual bool ScrollRowsFast(int32_t delta) = 0;         // 39: four times as far
    virtual bool ScrollColumnsFast(int32_t delta) = 0;      // 40
    virtual bool SetLeftColumn(int32_t column) = 0;         // 41
    virtual bool SetTopRow(int32_t row) = 0;                // 42
    virtual bool ScrollTo(int32_t column, int32_t row) = 0; // 43

    // ---- selection ----
    virtual bool GetSelectionRules(int32_t *rule, int32_t *maximum) = 0;          // 44: cGZWinGrid::SelectionRule
    virtual bool SetSelectionRules(int32_t rule, int32_t maximum) = 0;            // 45
    virtual uint32_t GetSelectionCount() = 0;                                     // 46
    virtual bool GetSelectedCells(wingrid::CellIndex *out, int32_t *count) = 0;   // 47: `count` is the room, then how many
    virtual bool GetFirstSelectedCell(int32_t *column, int32_t *row) = 0;         // 48
    virtual bool SelectCell(int32_t column, int32_t row) = 0;                     // 49: alone
    virtual bool SetCellSelected(int32_t column, int32_t row, bool selected) = 0; // 50
    virtual bool IsCellSelected(int32_t column, int32_t row) = 0;                 // 51
    virtual bool ClearSelection() = 0;                                            // 52

    // ---- columns and rows ----
    virtual bool SetCountsFixed(bool columns, bool rows) = 0;                    // 53
    virtual bool SetCounts(int32_t columns, int32_t rows) = 0;                   // 54: -1 or 0 is no limit
    virtual bool GetCounts(int32_t *columns, int32_t *rows) = 0;                 // 55
    virtual bool GetCellBounds(cGZRect *out) = 0;                                // 56: the outermost cells with contents
    virtual bool GetVisibleCells(cGZRect *out) = 0;                              // 57: the outermost cells in view
    virtual bool IsValidColumn(int32_t column) = 0;                              // 58
    virtual bool IsValidRow(int32_t row) = 0;                                    // 59
    virtual bool IsValidCell(int32_t column, int32_t row) = 0;                   // 60
    virtual bool GetLastSetCell(int32_t *column, int32_t *row) = 0;              // 61: by slots 118, 120 and 122

    // ---- background, lines and sizes ----
    virtual bool SetFillColor(uint32_t color) = 0;                               // 62: the window's background colour
    virtual bool SetBackgroundImage(cIGZBuffer *image) = 0;                      // 63
    virtual bool SetLineColors(uint32_t column, uint32_t row) = 0;               // 64: kept as RGB
    virtual void GetLineColors(uint32_t *column, uint32_t *row) = 0;             // 65; eax-ignored: 0x94548c leaves an argument, the script writer drops it
    virtual bool SetTextAlign(int32_t align) = 0;                                // 66: only slot 69 reads it
    virtual bool SetColumnAlign(int32_t first, int32_t count, uint8_t align) = 0; // 67: CellStyle::mHorizontalAlign
    virtual bool SetRowAlign(int32_t first, int32_t count, uint8_t align) = 0;   // 68
    virtual int32_t GetTextAlign() = 0;                                          // 69
    virtual void SetDefaultColumnWidth(int32_t width) = 0;                       // 70
    virtual bool SetColumnWidth(int32_t first, int32_t count, int32_t width) = 0; // 71
    virtual void SetDefaultRowHeight(int32_t height) = 0;                        // 72
    virtual bool SetRowHeight(int32_t first, int32_t count, int32_t height) = 0; // 73
    virtual int32_t GetDefaultColumnWidth() = 0;                                 // 74
    virtual int32_t GetDefaultRowHeight() = 0;                                   // 75
    virtual int32_t GetColumnsWidth(int32_t first, int32_t count) = 0;           // 76
    virtual int32_t GetRowsHeight(int32_t first, int32_t count) = 0;             // 77

    // ---- headers ----
    virtual bool GetColumnHeaderRect(int32_t column, cGZRect *out) = 0;          // 78: -1 is the whole band
    virtual bool GetRowHeaderRect(int32_t row, cGZRect *out) = 0;                // 79
    virtual bool ShowHeaders(bool columns, bool rows) = 0;                       // 80: returns false
    virtual bool GetHeaderSizes(int32_t *columnHeight, int32_t *rowWidth) = 0;   // 81
    virtual bool SetHeaderSizes(int32_t columnHeight, int32_t rowWidth) = 0;     // 82
    virtual bool SetHeaderStyle(const wingrid::CellStyle *style) = 0;            // 83
    virtual bool GetColumnCaption(int32_t column, cIGZString *out) = 0;          // 84
    virtual bool SetColumnCaption(int32_t column, const cIGZString *text) = 0;   // 85
    virtual bool GetRowCaption(int32_t row, cIGZString *out) = 0;                // 86
    virtual bool SetRowCaption(int32_t row, const cIGZString *text) = 0;         // 87
    virtual bool ClearRowCaptions() = 0;                                         // 88
    virtual bool ClearColumnCaptions() = 0;                                      // 89

    // ---- styles ----
    virtual bool GetCellStyle(int32_t column, int32_t row, wingrid::CellStyle *out) = 0; // 90: the cell's, filled up
    // 91: a cell's own; with column -1 the row's, with row -1 the column's, with both the grid's.
    virtual bool SetCellStyle(int32_t column, int32_t row, const wingrid::CellStyle *style) = 0;
    virtual bool ClearCellStyle(int32_t column, int32_t row) = 0;                                   // 92
    virtual bool FindColumnFormat(int32_t column, wingrid::LineFormat **out) = 0;                   // 93
    virtual bool FindRowFormat(int32_t row, wingrid::LineFormat **out) = 0;                         // 94
    virtual bool FindLineFormat(int32_t column, int32_t row, wingrid::LineFormat **out) = 0; // 95: the column's, else the row's
    virtual bool SetCellFont(int32_t column, int32_t row, cIGZFont *font) = 0;                      // 96
    virtual bool SetCellColor(int32_t column, int32_t row, uint32_t index, uint32_t color) = 0;     // 97
    virtual bool SetCellWrap(int32_t column, int32_t row, uint8_t wrap) = 0;                        // 98
    virtual bool SetCellAlign(int32_t column, int32_t row, uint8_t horizontal, uint8_t vertical) = 0; // 99
    // 100. 0x9474e0 sets CellStyle's +0x1f and +0x20, which no drawing reads.
    virtual bool SetCellUnidentified(int32_t column, int32_t row, uint8_t unidentified1f, uint32_t unidentified20) = 0;

    // ---- contents ----
    virtual bool GetCellType(int32_t column, int32_t row, uint32_t *type) = 0;              // 101: a CellContent::Type
    virtual bool ClearCell(int32_t column, int32_t row) = 0;                                // 102
    virtual bool ClearCells(int32_t column, int32_t row, int32_t columns, int32_t rows) = 0; // 103
    virtual bool ClearAllCells() = 0;                                                       // 104
    // 105. Does nothing and returns false (0x147110, folded).
    virtual bool Unidentified105(uint32_t, uint32_t, uint32_t, uint32_t) = 0;
    // `mode` is a cGZWinGrid::ShiftMode; 0 is the kDelete* of the direction.
    virtual bool DeleteColumns(int32_t first, int32_t count, uint32_t mode) = 0;                // 106
    virtual bool DeleteRows(int32_t first, int32_t count, uint32_t mode) = 0;                   // 107
    virtual bool MoveColumns(int32_t from, int32_t to, int32_t count, bool move) = 0;           // 108: without `move`, a copy
    virtual bool MoveRows(int32_t from, int32_t to, int32_t count, bool move) = 0;              // 109
    virtual bool IsCellVisible(int32_t column, int32_t row) = 0;                                // 110
    virtual bool EnsureCellVisible(int32_t column, int32_t row) = 0;                            // 111
    virtual bool GetCellRect(int32_t column, int32_t row, cGZRect *out) = 0;                    // 112
    virtual bool GetFirstVisibleCell(int32_t *column, int32_t *row) = 0;                        // 113
    virtual bool SetFirstVisibleCell(int32_t column, int32_t row) = 0;                          // 114
    virtual bool GetVisibleCounts(float *columns, float *rows) = 0;                             // 115
    virtual bool HitTest(int32_t x, int32_t y, int32_t *place, wingrid::CellIndex *cell) = 0;   // 116: writes both in any case
    virtual bool GetCellText(int32_t column, int32_t row, cIGZString *out) = 0;                 // 117
    // 118: `length` 0 or -1 takes the text to its end. With `editable` the text goes into an edit window in the cell.
    virtual bool SetCellText(int32_t column, int32_t row, const char *text, uint32_t length, uint32_t mode, bool editable) = 0;
    virtual bool GetCellImage(int32_t column, int32_t row, cIGZLegacyImage **out) = 0;          // 119: not counted
    virtual bool SetCellImage(int32_t column, int32_t row, cIGZLegacyImage *image, uint32_t mode) = 0; // 120
    virtual bool GetCellWindow(int32_t column, int32_t row, cIGZWin **out) = 0;                 // 121: not counted
    virtual bool SetCellWindow(int32_t column, int32_t row, cIGZWin *window, bool fitWidth, bool fitHeight,
                               uint32_t mode) = 0; // 122
    // 123: by its id without a window.
    virtual bool FindCellWindow(const cIGZWin *window, uint32_t id, int32_t *column, int32_t *row) = 0;
    virtual void FitColumnsToWindows(int32_t first, int32_t count) = 0;                         // 124

    // ---- user data: numbers or pointers (slots 125 to 132), or counted objects (133 to 136) ----
    virtual bool SetCellData(int32_t column, int32_t row, void *data) = 0;             // 125
    virtual void *GetCellData(int32_t column, int32_t row) = 0;                        // 126
    virtual bool SetColumnData(int32_t column, void *data) = 0;                        // 127
    virtual void *GetColumnData(int32_t column) = 0;                                   // 128
    virtual bool SetRowData(int32_t row, void *data) = 0;                              // 129
    virtual void *GetRowData(int32_t row) = 0;                                         // 130
    virtual void SetGridData(void *data) = 0;                                          // 131
    virtual void *GetGridData() = 0;                                                   // 132
    virtual bool GetCellObject(int32_t column, int32_t row, uint32_t iid, void **out) = 0; // 133
    virtual bool SetCellObject(int32_t column, int32_t row, cIGZUnknown *object) = 0;  // 134
    virtual bool GetGridObject(uint32_t iid, void **out) = 0;                          // 135
    virtual bool SetGridObject(cIGZUnknown *object) = 0;                               // 136

    // ---- the rest ----
    // 137: sorted by a column's contents (138: a row's): `order` 0 ascending, else descending; the other columns' contents
    // go along with `wholeRows`.
    virtual void SortRows(int32_t column, int32_t order, bool wholeRows, CompareContents compare) = 0;
    virtual void SortColumns(int32_t row, int32_t order, bool wholeColumns, CompareContents compare) = 0;
    // 139: the first cell in the range whose text has `text` in it (`whole`: and is as long). A count kAppend has no end.
    virtual bool FindText(const char *text, uint32_t length, int32_t firstColumn, int32_t columnCount, int32_t firstRow,
                          int32_t rowCount, int32_t *column, int32_t *row, bool whole) = 0;
    virtual bool SetDrawHook(cIGZMessageTarget *hook) = 0;                              // 140
    virtual bool GetDrawTarget(cIGZBuffer **buffer, cGZRect *area) = 0;                 // 141: not counted
    virtual bool SetVerticalScrollImage(cIGZLegacyImage *image, uint32_t unused) = 0;   // 142
    virtual bool SetHorizontalScrollImage(cIGZLegacyImage *image, uint32_t unused) = 0; // 143
    virtual bool SetEventSound(int32_t event, uint32_t soundId) = 0;                    // 144
    virtual bool EnableDragSelect() = 0;                                                // 145
    virtual bool GetContents(wingrid::ContentMatrix **out) = 0;                         // 146
    virtual bool PlayEventSound(uint32_t event) = 0;                                    // 147

    // The names cGZLegacyHandlers5 and cGZLegacyScriptWriterFL call the slots by (named before the grid was ours).
    bool IsFlagSet(uint32_t mask) { return HasFlags(mask); }
    void SetFont(cIGZFont *font) { SetFontObject(font); }
    void GetFontColor(uint32_t *color, uint32_t index) { GetColor(color, index); }
    void SetFlag800(bool on) { SetSingleLine(on); }
    bool GetTextWrapping() { return IsSingleLine(); }
    void GetGutters(int32_t *left, int32_t *top, int32_t *right, int32_t *bottom) { GetMargins(left, top, right, bottom); }
    void SetHighlight(bool on, uint32_t color) { SetOuterFrame(on, color); }
    uint32_t GetOutlineColor() { return GetFrameColor(); }
    void GetSelection(int32_t *rule, int32_t *maximum) { GetSelectionRules(rule, maximum); }
    void SetSpacing(int32_t rule, int32_t maximum) { SetSelectionRules(rule, maximum); }
    void SetBackColors(uint32_t column, uint32_t row) { SetLineColors(column, row); }
    void GetGridColors(uint32_t *column, uint32_t *row) { GetLineColors(column, row); }
    void SetValue66(int32_t align) { SetTextAlign(align); }
    void SetSizeA(int32_t width) { SetDefaultColumnWidth(width); }
    void SetColumn(int32_t first, int32_t count, int32_t width) { SetColumnWidth(first, count, width); }
    void SetSizeB(int32_t height) { SetDefaultRowHeight(height); }
    void SetRows(int32_t first, int32_t count, int32_t height) { SetRowHeight(first, count, height); }
    void SetScrollbars(bool columns, bool rows) { ShowHeaders(columns, rows); }
    void SetOffset(int32_t columnHeight, int32_t rowWidth) { SetHeaderSizes(columnHeight, rowWidth); }
    void SetCellFont(int32_t column, int32_t row, const GridCellFont *font)
    {
        const wingrid::CellStyle style = font->ToStyle();
        SetCellStyle(column, row, &style);
    }
};
