#pragma once
#include <cstddef>
#include <cstdint>
#include <list>
#include <map>
#include <set>
#include <vector>

#include "gz/cGZLegacyGridMatrix.h"
#include "gz/cGZWin.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZFont.h"
#include "misc/StartupObjects.h"
#include "rz/cRZStopwatch.h"
#include "rz/cRZString.h"
#include "ui/cIGZWinGrid.h"

class cIGZDrawContext;
class cIGZWinScrollbar;
class cIGZWinTextEdit;

// cGZWinGrid (RVAs 1.18.0.187): the grid window, a scrolling table of cells holding text, images or child windows, with
// column and row headers, grid lines, a selection and two scrollbars that come and go. Created by 0x92f659 (0x2f0 bytes).
//
// Its helpers are in cGZWinGridHelpers.cpp, the slots it overrides of cGZWin and its drawing in cGZWinGridWin.cpp, its own
// interface (ui/cIGZWinGrid.h), construction and destruction in cGZWinGridSlots.cpp. The constructor is hooked, so every
// grid has our vtables.

namespace wingrid {

// A column's or a row's style and size: the size set for it, else the size measured for it (-1: none).
struct LineFormat {
    static constexpr int16_t kNoSize = -1;

    LineFormat() {}                                                // 0x940abe
    explicit LineFormat(const CellStyle &style) : mStyle(style) {} // 0x940a96

    CellStyle mStyle;
    int16_t mSize = kNoSize;     // +0x24
    int16_t mAutoSize = kNoSize; // +0x26
};
static_assert(sizeof(LineFormat) == 0x28 && offsetof(LineFormat, mAutoSize) == 0x26, "LineFormat layout");

// What a cell holds. The grid owns it (from the content pool) through the matrix of the cells.
struct CellContent {
    enum Type : uint32_t { kNone = 0, kWindow = 1, kText = 2, kImage = 4 };
    static constexpr uint32_t kFitWidth = 1; // a window takes the cell's width
    static constexpr uint32_t kFitHeight = 2;

    CellContent() = default;
    // 0x940a3e
    CellContent(uint32_t type, int32_t column, int32_t row, void *object, CellStyle *style, void *userData)
        : mType(type), mColumn(column), mRow(row), mObject(object), mStyle(style), mUserData(userData)
    {
    }
    static void *operator new(size_t size);     // 0x940e68: from the content pool
    static void operator delete(void *content); // 0x940eaa

    uint32_t mType = kNone; // +0x00 a Type
    int32_t mColumn = 0;    // +0x04
    int32_t mRow = 0;       // +0x08
    union {
        void *mObject = nullptr; // +0x0c by mType: a counted window or image, an owned text
        cIGZWin *mWindow;
        cRZString *mText;
        cIGZBuffer *mImage;
    };
    CellStyle *mStyle = nullptr; // +0x10 owned; null: the column's, the row's or the grid's
    void *mUserData = nullptr;   // +0x14 a counted object when the grid's mUserDataMode says so
    uint32_t mFlags = 0;         // +0x18
};
static_assert(sizeof(CellContent) == 0x1c && offsetof(CellContent, mObject) == 0xc, "CellContent layout");

// The order of the grid's child windows: by the window's address.
struct ByWindow {
    bool operator()(const CellContent &a, const CellContent &b) const { return a.mWindow < b.mWindow; }
};

// Where in the grid a point lies (slot 116, HitTest).
struct GridHit {
    enum Place : int32_t { kNowhere = 0, kOutside = 1, kRowHeader = 2, kColumnHeader = 3, kCorner = 4, kCell = 5 };

    GridHit() {} // 0x940ad5: nowhere, no cell
    GridHit(int32_t place, CellIndex cell) : mPlace(place), mCell(cell) {}

    int32_t mPlace = kNowhere;
    CellIndex mCell = {-1, -1};
    bool operator==(const GridHit &) const = default;
};
static_assert(sizeof(GridHit) == 0xc, "GridHit layout");

// What a cell, a header or a grid line is drawn from; the draw hook gets it with its message.
struct DrawItem {
    const void *mGrid;           // +0x00 the grid's own interface
    int32_t mColumn;             // +0x04 -1: a row header
    int32_t mRow;                // +0x08 -1: a column header
    const cGZRect *mRect;        // +0x0c
    const cGZRect *mClip;        // +0x10
    const cGZRect *mCells;       // +0x14 the cells' area
    cIGZBuffer *mTarget;         // +0x18
    cIGZDrawContext *mContext;   // +0x1c
    const CellStyle *mStyle;     // +0x20 null: a grid line
    const CellContent *mContent; // +0x24 null: an empty cell, a header or a line
    bool mSelected;              // +0x28
    bool mEnabled;               // +0x29
};
static_assert(sizeof(DrawItem) == 0x2c && offsetof(DrawItem, mSelected) == 0x28, "DrawItem layout");

// 0x940fa3: how a column's contents are sorted (the grid's sort, 0x94934c, sorts their indices): `compare` orders two
// contents, and a descending sort asks it the other way round.
struct ContentOrder {
    using Compare = int(__cdecl *)(const CellContent *a, const CellContent *b);
    Compare mCompare;
    const std::vector<CellContent *> *mContents;
    bool mAscending;
    bool operator()(const int32_t &a, const int32_t &b) const;
};

// A pool of the contents or the styles: the image's fixed-size pool with the list of its free items.
struct Pool : startupobj::FixedPool {
    struct Item {
        Item *next;
    };
    void Grow(); // 0x945b09: one more chunk, all of it free
    void *Take();
    void Return(void *item);

    Item *freeItems; // +0xc
};
static_assert(sizeof(Pool) == 0x10, "Pool layout");

// The window of a scrollbar, which hands it out without its type.
cIGZWin *WindowOf(cIGZWinScrollbar *scrollbar);

// 0x5c69b3: whether a rectangle holds nothing.
bool IsRectEmpty(const cGZRect &rect);
// 0x5c9060: the smallest rectangle around a and b; false when it has no width or no height.
bool UniteRects(cGZRect *out, const cGZRect &a, const cGZRect &b);

// The grid's sparse tables (columns' formats, rows' formats, cells' contents): legacygrid's matrix with the searches the
// grid makes. An entry is a column, a line a row. Defined, and instantiated for the two kinds, in cGZWinGridHelpers.cpp;
// the image's instances for the two kinds are folded where the value's type makes no difference.
template <class Value> class Matrix : public legacygrid::GridMatrix<Value> {
public:
    using Entry = legacygrid::MatrixEntry<Value>;
    using Line = legacygrid::MatrixLine<Value>;
    using Entries = std::map<int32_t, Entry>;
    using Lines = std::map<int32_t, Line>;
    using legacygrid::GridMatrix<Value>::mLines;
    using legacygrid::GridMatrix<Value>::mCount;

    static constexpr int32_t kNoIndex = INT32_MIN;

    // A value with its place, as Collect lists it.
    struct Item {
        int32_t entry;
        int32_t line;
        Value value;
    };

    // The values of one entry, line by line. The end has no entry.
    struct ColumnIterator {
        ColumnIterator &operator++();                       // 0x940f4d
        bool operator==(const ColumnIterator &other) const; // 0x940ed6
        Matrix *mMatrix;
        typename Lines::iterator mLine;
        Entry *mEntry;
    };
    // The values of one line. For a line that is not there, begin and end are equal and hold none.
    struct LineIterator {
        bool operator==(const LineIterator &other) const; // 0x940f06
        Matrix *mMatrix;
        Line *mLine;
        typename Entries::iterator mEntry;
    };
    // Every value, line by line.
    struct CellIterator {
        CellIterator &operator++(); // 0x86e505
        Matrix *mMatrix;
        typename Lines::iterator mLine;
        typename Entries::iterator mEntry;
    };

    static bool FindEntry(Line &line, int32_t entry, Entry **out); // 0x9454f9
    bool FindLine(int32_t line, Line **out);                       // 0x945531
    bool Find(int32_t entry, int32_t line, Value **out);           // 0x944e28 (out may be null)
    // 0x945c08 (contents), 0x945d0e (formats): as legacygrid's Set.
    bool Set(int32_t entry, int32_t line, const Value *value, Value *previous);
    bool Remove(int32_t entry, int32_t line, Value *removed); // 0x946b05 (removed may be null)
    bool RemoveEntries(int32_t first, int32_t count);         // 0x946b5f: from every line
    bool RemoveLines(int32_t first, int32_t count);           // 0x946bfe
    bool ClearIfFlagged();                                    // 0x949253 (contents), 0x94926d (formats)

    // The highest and the lowest entry of any line, and the first line that has it; kNoIndex for both when empty.
    int32_t MaxEntry(int32_t *line); // 0x945555
    int32_t MinEntry(int32_t *line); // 0x945703
    // The last and the first line, and its first entry; kNoIndex for both when empty.
    int32_t LastLine(int32_t *entry);  // 0x9455b8
    int32_t FirstLine(int32_t *entry); // 0x945752
    // The first and the last entry of a line, and the first and the last line with an entry; false when there is none.
    bool EntrySpan(int32_t line, int32_t *first, int32_t *last); // 0x9455eb
    bool LineSpan(int32_t entry, int32_t *first, int32_t *last); // 0x94563e
    int32_t CountInLine(int32_t line);                           // 0x945190
    int32_t CountInColumn(int32_t entry);                        // 0x9457c1
    int32_t CountInRange(int32_t firstEntry, int32_t lastEntry, int32_t firstLine, int32_t lastLine); // 0x944a5d
    // 0x944e68: the values in the range, line by line, to `out` (null: only counted); returns how many.
    int32_t Collect(int32_t firstEntry, int32_t lastEntry, int32_t firstLine, int32_t lastLine, Item *out);

    ColumnIterator ColumnBegin(int32_t entry); // 0x949ddc
    ColumnIterator ColumnEnd();
    LineIterator LineBegin(int32_t line); // 0x949e51
    LineIterator LineEnd(int32_t line);   // 0x949e92
    CellIterator CellBegin();             // 0x86e9ea
};
using ContentMatrix = Matrix<CellContent *>;
using FormatMatrix = Matrix<LineFormat>;
extern template class Matrix<CellContent *>;
extern template class Matrix<LineFormat>;
static_assert(sizeof(ContentMatrix) == 0x20 && sizeof(FormatMatrix) == 0x20, "Matrix layout");
static_assert(sizeof(ContentMatrix::Item) == 0xc && sizeof(ContentMatrix::ColumnIterator) == 0xc, "Matrix layout");

} // namespace wingrid

class cGZWinGrid : public cIGZWinGrid, public cGZWin {
public:
    // What a new grid starts with: all but the flags no reader is known of, the frame and the last ones.
    static constexpr uint32_t kDefaultFlags = 0x19bff;

    using CellIndex = wingrid::CellIndex;
    using CellStyle = wingrid::CellStyle;
    using LineFormat = wingrid::LineFormat;
    using CellContent = wingrid::CellContent;
    using GridHit = wingrid::GridHit;
    using DrawItem = wingrid::DrawItem;

    static constexpr uint32_t kDefaultFontId = 0x68963c4c;
    static constexpr uint32_t kHorizontalScrollbarId = 0x1a7c4510;
    static constexpr uint32_t kVerticalScrollbarId = 0x1a7c4511;
    static constexpr int32_t kScrollbarMoved = int32_t(0x887113a3); // a scrollbar's kCommand message (param2: which one)

    // Bits of mGridFlags (slots 10 to 13).
    static constexpr uint32_t kRedrawOnFocus = 0x1;
    static constexpr uint32_t kHorizontalScroll = 0x2; // a horizontal scrollbar when the columns do not fit
    static constexpr uint32_t kVerticalScroll = 0x4;
    static constexpr uint32_t kShowColumnHeaders = 0x8;
    static constexpr uint32_t kShowRowHeaders = 0x10;
    static constexpr uint32_t kColumnLines = 0x20;
    static constexpr uint32_t kRowLines = 0x40;
    static constexpr uint32_t kInsertMode = 0x80; // turned by the Insert key
    static constexpr uint32_t kBackground = 0x100;
    static constexpr uint32_t kOuterFrame = 0x200;
    static constexpr uint32_t kInnerFrame = 0x400;
    static constexpr uint32_t kSingleLine = 0x800;         // a row is one line of text high (the scripts call it cell wrap)
    // Nothing in the grid reads these three; the names are the scripts' (fallownosel, ffixcolcnt, ffixrowcnt).
    static constexpr uint32_t kAllowNoSelection = 0x1000;
    static constexpr uint32_t kFixColumnCount = 0x2000;
    static constexpr uint32_t kFixRowCount = 0x4000;
    static constexpr uint32_t kFixedColumns = 0x8000;      // the columns are mColumnCount, not those with contents
    static constexpr uint32_t kFixedRows = 0x10000;
    static constexpr uint32_t kOverflow = 0x20000;         // text runs over the cells to its right
    static constexpr uint32_t kDragSelect = 0x40000;       // the grid keeps the mouse and selects what it moves over
    static constexpr uint32_t kTextHighlight = 0x80000;    // a selected cell's colour goes behind its text only
    static constexpr uint32_t kDefaultCaptions = 0x100000; // headers without a caption show their number

    // The messages to the window that takes the grid's (FocusFallback): the grid, then what is named here.
    static constexpr uint32_t kNotifyMoved = 0x9a1552d2;         // the CellIndex that is current now
    static constexpr uint32_t kNotifyClicked = 0x9a1552d3;       // the GridHit
    static constexpr uint32_t kNotifyDoubleClicked = 0x9a1552d4; // the GridHit
    static constexpr uint32_t kNotifyKey = 0x9a1552d5;           // the key
    static constexpr uint32_t kNotifyHover = 0x9a1552d6;         // the GridHit
    static constexpr uint32_t kNotifyClickedOutside = 0x9a1552d7;
    // The messages to mDrawHook, with the DrawItem: true lets the grid draw it.
    static constexpr uint32_t kDrawColumnLine = 0xfa785cb0;
    static constexpr uint32_t kDrawRowLine = 0xfa785cb1;
    static constexpr uint32_t kDrawCell = 0xfa785cb2;

    static constexpr uint32_t kSoundNoFurther = 2; // slot 147: an arrow key at the edge of the grid
    static constexpr uint32_t kDoubleClickMs = 500;
    // mUserDataMode: the contents' user data are numbers or pointers, or counted objects.
    static constexpr uint32_t kPlainUserData = 1;
    static constexpr uint32_t kCountedUserData = 2;

    static constexpr uint32_t kEventSoundType = 5; // the sound event slot 147 asks for, and its interface
    static constexpr uint32_t kEventSoundIid = 0x5b523ba4;

    // What a selected cell selects (slots 45, 50 and 51).
    enum SelectionRule : int32_t { kSelectsColumn = 0, kSelectsRow = 1, kSelectsCell = 2 }; // any other is a cell, too

    // How ShiftCells moves the cells of a column or a row.
    enum ShiftMode : uint32_t {
        kClearOnly = 0, // the cell's content is dropped, and nothing moves
        kClearOnlyToo = 1,
        kDeleteLeft = 2,  // the cells to the right move left
        kDeleteUp = 3,    // the cells below move up
        kInsertRight = 4, // the cells from it on move right
        kInsertDown = 5,
    };

    explicit cGZWinGrid(uint32_t flags = kDefaultFlags); // 0x940ae3
    ~cGZWinGrid() noexcept override;                     // 0x940d9b (deleting: window slot 170, 0x941038)
    cGZWinGrid(const cGZWinGrid &) = delete;
    cGZWinGrid &operator=(const cGZWinGrid &) = delete;
    static cIGZWinGrid *__cdecl Create(); // 0x92f659: the window class's factory

    static int __cdecl CompareTexts(const CellContent *a, const CellContent *b); // 0x941e31: the sorts' own order

    using cGZWin::IsFlagSet; // the window's flags; the grid's own are HasFlags'

    // ---- both interfaces' ----
    bool QueryInterface(uint32_t riid, void **ppv) override;                         // 0x9467ee
    uint32_t AddRef() override { return cGZWin::AddRef(); }                          // folded, 0x146a40
    uint32_t Release() override;                                                     // 0x946ae8
    bool Activate() override;                                                        // 0x945b54
    bool Teardown() override;                                                        // 0x949287
    void SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom) override; // 0x9471b2

    // ---- the grid's own (ui/cIGZWinGrid.h says what they do) ----
    ifaces::cIGZWin *GetWindow() override;                                                           // 5, 0x1c04e0 (folded)
    bool LayOutNow() override;                                                                       // 6, 0x946ad5
    bool GetGridArea(cGZRect *out) override;                                                         // 8, 0x945430
    bool GetCellsArea(cGZRect *out) override;                                                        // 9, 0x94496b
    void SetFlags(uint32_t mask) override;                                                           // 10, 0x948824
    void SetGridFlags(uint32_t flags) override;                                                      // 11, 0x94883f
    void ClearFlags(uint32_t mask) override;                                                         // 12, 0x9417fb
    bool HasFlags(uint32_t mask) override;                                                           // 13, 0x936a5c
    uint32_t GetGridFlags() override;                                                                // 14, 0x255140
    void SetFontObject(cIGZFont *font) override;                                                     // 15, 0x9481b9
    cIGZFont *GetFontObject() override;                                                              // 16, 0x945380
    bool SetFontId(uint32_t id) override;                                                            // 17, 0x948369
    bool GetFontId(uint32_t *id) override;                                                           // 18, 0x9453d6
    bool SetColorRGB(uint32_t index, uint32_t rgb) override;                                         // 19, 0x9481fc
    bool SetColor(uint32_t color, uint32_t index) override;                                          // 20, 0x94822a
    bool GetColorRGB(uint32_t index, uint32_t *rgb) override;                                        // 21, 0x9453a8
    bool GetColor(uint32_t *color, uint32_t index) override;                                         // 22, 0x945387
    bool SetColumnColor(uint32_t color, uint32_t index, int32_t first, int32_t count) override;      // 23, 0x948247
    bool SetRowColor(uint32_t color, uint32_t index, int32_t first, int32_t count) override;         // 24, 0x9482d8
    bool SetSingleLine(bool on) override;                                                            // 25, 0x9486e5
    bool IsSingleLine() override;                                                                    // 26, 0x9453ee
    bool GetMargins(int32_t *left, int32_t *top, int32_t *right, int32_t *bottom) override;          // 27, 0x9454a7
    bool SetMargins(int32_t left, int32_t top, int32_t right, int32_t bottom) override;              // 28, 0x9488fe
    bool GetCellPadding(int32_t *left, int32_t *top, int32_t *right, int32_t *bottom) override;      // 29, 0x944d6e
    bool SetCellPadding(int32_t left, int32_t top, int32_t right, int32_t bottom) override;          // 30, 0x947b35
    void SetOuterFrame(bool on, uint32_t color) override;                                            // 31, 0x9489ab
    bool ReadFrameColor(uint32_t *color) override;                                                   // 32, 0x945798
    uint32_t GetFrameColor() override;                                                               // 33, 0x1427a0
    bool SetFrameColor(uint32_t color) override;                                                     // 34, 0x94899c
    void LockLayout(bool lock) override;                                                             // 35, 0x9465a2
    bool SetUpList(int32_t columns, int32_t maxSelection, bool allowNoSelection) override;           // 36, 0x94105a
    bool ScrollRows(int32_t delta) override;                                                         // 37, 0x946f55
    bool ScrollColumns(int32_t delta) override;                                                      // 38, 0x946e31
    bool ScrollRowsFast(int32_t delta) override;                                                     // 39, 0x94708c
    bool ScrollColumnsFast(int32_t delta) override;                                                  // 40, 0x947079
    bool SetLeftColumn(int32_t column) override;                                                     // 41, 0x9470c2
    bool SetTopRow(int32_t row) override;                                                            // 42, 0x94713a
    bool ScrollTo(int32_t column, int32_t row) override;                                             // 43, 0x94709f
    bool GetSelectionRules(int32_t *rule, int32_t *maximum) override;                                // 44, 0x945acf
    bool SetSelectionRules(int32_t rule, int32_t maximum) override;                                  // 45, 0x948fe2
    uint32_t GetSelectionCount() override;                                                           // 46, 0x945ac8
    bool GetSelectedCells(wingrid::CellIndex *out, int32_t *count) override;                         // 47, 0x945a7f
    bool GetFirstSelectedCell(int32_t *column, int32_t *row) override;                               // 48, 0x945a4b
    bool SelectCell(int32_t column, int32_t row) override;                                           // 49, 0x948f8a
    bool SetCellSelected(int32_t column, int32_t row, bool selected) override;                       // 50, 0x9410f5
    bool IsCellSelected(int32_t column, int32_t row) override;                                       // 51, 0x944da3
    bool ClearSelection() override;                                                                  // 52, 0x941818
    bool SetCountsFixed(bool columns, bool rows) override;                                           // 53, 0x942d31
    bool SetCounts(int32_t columns, int32_t rows) override;                                          // 54, 0x947b62
    bool GetCounts(int32_t *columns, int32_t *rows) override;                                        // 55, 0x944e0b
    bool GetCellBounds(cGZRect *out) override;                                                       // 56, 0x94509d
    bool GetVisibleCells(cGZRect *out) override;                                                     // 57, 0x945103
    bool IsValidColumn(int32_t column) override;                                                     // 58, 0x945f2a
    bool IsValidRow(int32_t row) override;                                                           // 59, 0x945f4f
    bool IsValidCell(int32_t column, int32_t row) override;                                          // 60, 0x945efb
    bool GetLastSetCell(int32_t *column, int32_t *row) override;                                     // 61, 0x945777
    bool SetFillColor(uint32_t color) override;                                                      // 62, 0x94726d
    bool SetBackgroundImage(cIGZBuffer *image) override;                                             // 63, 0x94723e
    bool SetLineColors(uint32_t column, uint32_t row) override;                                      // 64, 0x9488c8
    void GetLineColors(uint32_t *column, uint32_t *row) override;                                    // 65, 0x94548c
    bool SetTextAlign(int32_t align) override;                                                       // 66, 0x948602
    bool SetColumnAlign(int32_t first, int32_t count, uint8_t align) override;                       // 67, 0x948611
    bool SetRowAlign(int32_t first, int32_t count, uint8_t align) override;                          // 68, 0x94867b
    int32_t GetTextAlign() override;                                                                 // 69, 0x9453e7
    void SetDefaultColumnWidth(int32_t width) override;                                              // 70, 0x7d8d4e
    bool SetColumnWidth(int32_t first, int32_t count, int32_t width) override;                       // 71, 0x948143
    void SetDefaultRowHeight(int32_t height) override;                                               // 72, 0x7c5b30
    bool SetRowHeight(int32_t first, int32_t count, int32_t height) override;                        // 73, 0x948a86
    int32_t GetDefaultColumnWidth() override;                                                        // 74, 0x75d5f7
    int32_t GetDefaultRowHeight() override;                                                          // 75, 0x142844
    int32_t GetColumnsWidth(int32_t first, int32_t count) override;                                  // 76, 0x9452e1
    int32_t GetRowsHeight(int32_t first, int32_t count) override;                                    // 77, 0x945900
    bool GetColumnHeaderRect(int32_t column, cGZRect *out) override;                                 // 78, 0x94520a
    bool GetRowHeaderRect(int32_t row, cGZRect *out) override;                                       // 79, 0x94582c
    bool ShowHeaders(bool columns, bool rows) override;                                              // 80, 0x942d76
    bool GetHeaderSizes(int32_t *columnHeight, int32_t *rowWidth) override;                          // 81, 0x9454dc
    bool SetHeaderSizes(int32_t columnHeight, int32_t rowWidth) override;                            // 82, 0x948937
    bool SetHeaderStyle(const wingrid::CellStyle *style) override;                                   // 83, 0x94895c
    bool GetColumnCaption(int32_t column, cIGZString *out) override;                                 // 84, 0x9452af
    bool SetColumnCaption(int32_t column, const cIGZString *text) override;                          // 85, 0x948112
    bool GetRowCaption(int32_t row, cIGZString *out) override;                                       // 86, 0x9458ce
    bool SetRowCaption(int32_t row, const cIGZString *text) override;                                // 87, 0x948a55
    bool ClearRowCaptions() override;                                                                // 88, 0x941622
    bool ClearColumnCaptions() override;                                                             // 89, 0x941614
    bool GetCellStyle(int32_t column, int32_t row, wingrid::CellStyle *out) override;                // 90, 0x944b50
    bool SetCellStyle(int32_t column, int32_t row, const wingrid::CellStyle *style) override;        // 91, 0x947917
    bool ClearCellStyle(int32_t column, int32_t row) override;                                       // 92, 0x941691
    bool FindColumnFormat(int32_t column, wingrid::LineFormat **out) override;                       // 93, 0x945178
    bool FindRowFormat(int32_t row, wingrid::LineFormat **out) override;                             // 94, 0x9457a9
    bool FindLineFormat(int32_t column, int32_t row, wingrid::LineFormat **out) override;            // 95, 0x9451b2
    bool SetCellFont(int32_t column, int32_t row, cIGZFont *font) override;                          // 96, 0x9477fa
    bool SetCellColor(int32_t column, int32_t row, uint32_t index, uint32_t color) override;         // 97, 0x9475e0
    bool SetCellWrap(int32_t column, int32_t row, uint8_t wrap) override;                            // 98, 0x947fdb
    bool SetCellAlign(int32_t column, int32_t row, uint8_t horizontal, uint8_t vertical) override;   // 99, 0x947281
    // 100, 0x9474e0
    bool SetCellUnidentified(int32_t column, int32_t row, uint8_t unidentified1f, uint32_t unidentified20) override;
    bool GetCellType(int32_t column, int32_t row, uint32_t *type) override;                          // 101, 0x94506a
    bool ClearCell(int32_t column, int32_t row) override;                                            // 102, 0x941630
    bool ClearCells(int32_t column, int32_t row, int32_t columns, int32_t rows) override;            // 103, 0x941720
    bool ClearAllCells() override;                                                                   // 104, 0x9415bc
    bool Unidentified105(uint32_t, uint32_t, uint32_t, uint32_t) override;                           // 105, 0x147110
    bool DeleteColumns(int32_t first, int32_t count, uint32_t mode) override;                        // 106, 0x941e78
    bool DeleteRows(int32_t first, int32_t count, uint32_t mode) override;                           // 107, 0x941fb8
    bool MoveColumns(int32_t from, int32_t to, int32_t count, bool move) override;                   // 108, 0x941ac7
    bool MoveRows(int32_t from, int32_t to, int32_t count, bool move) override;                      // 109, 0x941c7c
    bool IsCellVisible(int32_t column, int32_t row) override;                                        // 110, 0x945ea0
    bool EnsureCellVisible(int32_t column, int32_t row) override;                                    // 111, 0x945fdd
    bool GetCellRect(int32_t column, int32_t row, cGZRect *out) override;                            // 112, 0x944f13
    bool GetFirstVisibleCell(int32_t *column, int32_t *row) override;                                // 113, 0x945413
    bool SetFirstVisibleCell(int32_t column, int32_t row) override;                                  // 114, 0x948795
    bool GetVisibleCounts(float *columns, float *rows) override;                                     // 115, 0x945aec
    bool HitTest(int32_t x, int32_t y, int32_t *place, wingrid::CellIndex *cell) override;           // 116, 0x9424fb
    bool GetCellText(int32_t column, int32_t row, cIGZString *out) override;                         // 117, 0x944fce
    // 118, 0x947b7b
    bool SetCellText(int32_t column, int32_t row, const char *text, uint32_t length, uint32_t mode, bool editable) override;
    bool GetCellImage(int32_t column, int32_t row, cIGZLegacyImage **out) override;                  // 119, 0x944a24
    bool SetCellImage(int32_t column, int32_t row, cIGZLegacyImage *image, uint32_t mode) override;  // 120, 0x947381
    bool GetCellWindow(int32_t column, int32_t row, cIGZWin **out) override;                         // 121, 0x94513f
    // 122, 0x947e2d
    bool SetCellWindow(int32_t column, int32_t row, cIGZWin *window, bool fitWidth, bool fitHeight, uint32_t mode) override;
    bool FindCellWindow(const cIGZWin *window, uint32_t id, int32_t *column, int32_t *row) override; // 123, 0x945f74
    void FitColumnsToWindows(int32_t first, int32_t count) override;                                 // 124, 0x946cd4
    bool SetCellData(int32_t column, int32_t row, void *data) override;                              // 125, 0x9476d4
    void *GetCellData(int32_t column, int32_t row) override;                                         // 126, 0x944ade
    bool SetColumnData(int32_t column, void *data) override;                                         // 127, 0x9480c5
    void *GetColumnData(int32_t column) override;                                                    // 128, 0x9451e3
    bool SetRowData(int32_t row, void *data) override;                                               // 129, 0x948a08
    void *GetRowData(int32_t row) override;                                                          // 130, 0x945805
    void SetGridData(void *data) override;                                                           // 131, 0x948722
    void *GetGridData() override;                                                                    // 132, 0x9453f9
    bool GetCellObject(int32_t column, int32_t row, uint32_t iid, void **out) override;              // 133, 0x944b0f
    bool SetCellObject(int32_t column, int32_t row, cIGZUnknown *object) override;                   // 134, 0x947772
    bool GetGridObject(uint32_t iid, void **out) override;                                           // 135, 0x945400
    bool SetGridObject(cIGZUnknown *object) override;                                                // 136, 0x948738
    void SortRows(int32_t column, int32_t order, bool wholeRows, CompareContents compare) override;  // 137, 0x94934c
    void SortColumns(int32_t row, int32_t order, bool wholeColumns, CompareContents compare) override; // 138, 0x949703
    // 139, 0x942dbe
    bool FindText(const char *text, uint32_t length, int32_t firstColumn, int32_t columnCount, int32_t firstRow,
                  int32_t rowCount, int32_t *column, int32_t *row, bool whole) override;
    bool SetDrawHook(cIGZMessageTarget *hook) override;                                              // 140, 0x9489d9
    bool GetDrawTarget(cIGZBuffer **buffer, cGZRect *area) override;                                 // 141, 0x94494b
    bool SetVerticalScrollImage(cIGZLegacyImage *image, uint32_t unused) override;                   // 142, 0x948b6c
    bool SetHorizontalScrollImage(cIGZLegacyImage *image, uint32_t unused) override;                 // 143, 0x948afc
    bool SetEventSound(int32_t event, uint32_t soundId) override;                                    // 144, 0x949236
    bool EnableDragSelect() override;                                                                // 145, 0x946046
    bool GetContents(wingrid::ContentMatrix **out) override;                                         // 146, 0x945520
    bool PlayEventSound(uint32_t event) override;                                                    // 147, 0x9448da

    // ---- the window's ----
    bool DoMessage(cGZMessage *message) override;                   // slot 3, 0x9426a1
    uint32_t SetFlag(uint32_t mask, uint32_t value) override;       // slot 83, 0x9487ca
    bool Draw() override;                                           // slot 101, 0x943aed
    void SetNativeBackgroundColor(uint32_t native) override;        // slot 119, 0x948771
    bool OnKeyDown(uint32_t key, uint32_t modifiers) override;      // slot 151, 0x942ea7
    bool OnKeyUp(uint32_t key, uint32_t modifiers) override;        // slot 152, 0x9430ac
    bool OnFocusGained(ifaces::cIGZWin *previous) override;         // slot 153, 0x943aca
    bool OnFocusLost(ifaces::cIGZWin *next) override;               // slot 154, 0x9430e5
    bool OnMouseDown(int32_t x, int32_t y, uint32_t keys) override; // slot 155, 0x943108
    bool OnMouseUp(int32_t x, int32_t y, uint32_t keys) override;   // slot 157, 0x9438ba
    bool OnMouseMove(int32_t x, int32_t y, uint32_t keys) override; // slot 159, 0x9435e6
    bool OnMouseWheel(int32_t x, int32_t y, uint32_t keys, int32_t delta) override; // slot 160, 0x943aab

    // ---- helpers: contents ----
    bool DeleteAllContents(); // 0x9420f9
    // 0x942184: lets go of what `content` (null: the cell's) holds, and with `release` of the content itself; false when
    // there is none. The matrix keeps its pointer.
    bool DeleteContent(int32_t column, int32_t row, CellContent *content, bool release);
    // 0x9419c9: `target` gets a copy of `source`, without its user data; false for a window, which is in one cell only.
    bool CopyContent(int32_t column, int32_t row, const CellContent *source, int32_t toColumn, int32_t toRow,
                     CellContent *target);
    bool MoveCell(int32_t column, int32_t row, int32_t toColumn, int32_t toRow, bool copy); // 0x94183a
    // 0x946053: makes room for `count` cells at a cell (kInsert*) or closes the gap of the `count` cells before it
    // (kDelete*); a negative count works from the other side. False for an unknown mode.
    bool ShiftCells(int32_t column, int32_t row, int32_t count, uint32_t mode);
    // The same in every row (every column) with contents. Mode 0 closes a gap; false for a mode of the other direction.
    bool ShiftCellsInRows(int32_t column, int32_t count, uint32_t mode); // 0x946477
    bool ShiftCellsInColumns(int32_t row, int32_t count, uint32_t mode); // 0x9464fd

    // ---- helpers: windows in cells ----
    void AddChildWindow(int32_t column, int32_t row, cIGZWin *window, bool fitWidth, bool fitHeight);   // 0x94278d
    void RemoveChildWindow(int32_t column, int32_t row, cIGZWin *window);                               // 0x942804
    void UpdateChildWindowCell(const CellContent *content);                                             // 0x9424ae
    void PlaceChildWindow(int32_t column, int32_t row, cIGZWin *window, bool fitWidth, bool fitHeight); // 0x946704
    void PlaceChildWindows();                                                                           // 0x9465ba

    // ---- helpers: sizes ----
    int32_t GetColumnWidth(int32_t column);                                             // 0x94530e
    int32_t GetRowHeight(int32_t row);                                                  // 0x94592d
    int32_t MeasureCellHeight(int32_t column, int32_t row, const CellContent *content); // 0x94148c
    // The measured size of `count` columns or rows. LineFormat::kNoSize forgets it, with count INT_MAX for every line.
    void SetColumnAutoWidth(int32_t first, int32_t count, int32_t width); // 0x949003
    void SetRowAutoHeight(int32_t first, int32_t count, int32_t height);  // 0x94911c

    // ---- helpers: layout ----
    bool UpdateLayout();                                    // 0x946818
    bool CreateScrollbars(bool vertical, bool horizontal);  // 0x941216
    bool DestroyScrollbars(bool vertical, bool horizontal); // 0x946c4c
    bool DecideScrollbars();                                // 0x949aac
    bool UpdateScrollbarRanges();                           // 0x948d44
    bool PlaceScrollbars();                                 // 0x948bdc
    void RequestRedraw();                                   // 0x945e84
    void InitDefaultStyles();                               // 0x9483ba
    void TeardownAndDelete();                               // 0x942da7

    // ---- helpers: keys ----
    void MoveSelection(uint32_t key, uint32_t modifiers); // 0x94224d: an arrow key
    void ScrollPageColumns(bool back);                    // 0x942731
    void ScrollPageRows(bool back);                       // 0x942767
    void PageDown();                                      // 0x942721
    void PageLeft();                                      // 0x942729
    void PageRight();                                     // 0x942757
    void PageUp();                                        // 0x94275f

    // ---- helpers: drawing ----
    void DrawItemBackground(const DrawItem *item); // 0x942c43
    void DrawCellItem(const DrawItem *item);       // 0x94285b
    // 0x9413ad: moves `rect` to the line of text, and gives the text's alignment and colours.
    void PrepareText(const cIGZString *text, const DrawItem *item, cGZRect *rect, uint32_t *align, uint32_t *color,
                     uint32_t *background);

private:
    // What the parts of Draw share.
    struct DrawFrame {
        cGZRect cells;  // the cells' area on the target
        cGZRect bounds; // GetCellBounds
        uint32_t firstColumn, firstRow;
        uint32_t endColumn, endRow; // past the last one in view
    };
    void DrawBackground();
    void DrawGridLines(const DrawFrame &frame);
    void DrawColumnHeaders(const DrawFrame &frame);
    void DrawRowHeaders(const DrawFrame &frame);
    void DrawHeader(const DrawFrame &frame, int32_t column, int32_t row, cGZRect rect, const cRZString &caption);
    void DrawCells(const DrawFrame &frame);
    void DrawCorner();
    template <class Visit> void VisitCells(const DrawFrame &frame, Visit visit);
    void DrawGridLine(uint32_t color, uint32_t width, int32_t x0, int32_t y0, int32_t x1, int32_t y1);
    bool HookLetsDraw(uint32_t message, DrawItem *item);
    // The rectangle past the grid lines that `item`'s is drawn over, and the part of it to draw in.
    void InsetByLines(const DrawItem &item, cGZRect *rect, cGZRect *clip) const;
    void FillItem(const DrawItem &item, uint32_t color, const cGZRect &clip);
    void DrawCellImage(const DrawItem &item, const cGZRect &rect, cGZRect clip);
    void DrawCellText(const DrawItem &item, cGZRect rect, cGZRect clip);
    void HighlightText(const DrawItem &item, const cGZRect &rect, uint32_t background);

    // Dirty, and to be drawn again.
    void RequestLayout();
    void TurnFlags(uint32_t mask, bool on) { on ? SetFlags(mask) : ClearFlags(mask); }
    // How many columns or rows there are to scroll over: all of them when the count is `fixed` (false: it has none), else
    // up to the last one with contents.
    bool GetScrollLimit(int32_t count, bool fixed, int32_t cGZRect::*last, int32_t *limit);
    // The content of a cell, null for none; its own style, made with an empty content when there is none yet.
    CellContent *ContentAt(int32_t column, int32_t row);
    CellStyle &OwnStyle(int32_t column, int32_t row);
    // Puts the first free column or row in the place of kAppend.
    void ResolveAppend(int32_t *column, int32_t *row);
    void PutContent(int32_t column, int32_t row, uint32_t mode, uint32_t type, void *object, uint32_t flags);
    void PutEditText(int32_t column, int32_t row, const char *text, uint32_t length);

    // The contents of a column, or of a row, from its start on.
    std::vector<CellContent *> ContentsAlong(int32_t index, bool alongRow);
    void SortLines(int32_t key, bool alongRow, int32_t order, bool whole, CompareContents compare);

    bool HasColumnsFixed() const { return (mGridFlags & kFixedColumns) != 0; }
    bool HasRowsFixed() const { return (mGridFlags & kFixedRows) != 0; }
    bool HasColumnLines() const { return (mGridFlags & kColumnLines) && mColumnLineColor != wingrid::kColorNone; }
    bool HasRowLines() const { return (mGridFlags & kRowLines) && mRowLineColor != wingrid::kColorNone; }
    // A column or row count of -1 or 0 sets no limit.
    static bool IsLimited(int32_t count) { return count != -1 && count != 0; }

    // A cell window put into its cell (padded, and as large as it on the sides that fit) and shown.
    cGZRect PlaceInCell(int32_t column, int32_t row, cIGZWin *window, bool fitWidth, bool fitHeight);
    cIGZWinScrollbar *CreateScrollbar(uint32_t id, uint32_t direction);
    void AdoptScrollbar(cIGZWinScrollbar *scrollbar, cIGZLegacyImage *image, const cGZRect &imageRect);
    void SendGridMessage(uint32_t id, const void *detail);
    void SelectClicked(const GridHit &hit, uint32_t keys);
    bool KeepsMouse(); // dragging, with the mouse captured
    // A mouse message handed to the scrollbar under the mouse, which takes the capture for it; false when none is.
    bool SendToScrollbar(uint32_t id, int32_t x, int32_t y, uint32_t keys, bool *handled);

public:
    uint32_t mGridFlags;                                   // +0x0fc
    uint32_t mLanguage = 0;                                // +0x100 set by Activate
    bool mLayoutDirty = true;                              // +0x104 Draw lays the grid out first
    int32_t mLayoutLocks = 0;                              // +0x108 above 0: UpdateLayout only clears the dirty mark
    bool mRedrawRequested = false;                         // +0x10c Invalidate called since the last draw
    cGZRect mMargins = {5, 5, 5, 5};                       // +0x110 around the grid, by side
    cGZRect mCellPadding = {1, 1, 1, 1};                   // +0x120 around a cell's content, by side
    int32_t mColumnHeaderHeight = 20;                      // +0x130
    int32_t mRowHeaderWidth = 80;                          // +0x134
    int32_t mGridWidth = 1;                                // +0x138 slot 8's area
    int32_t mGridHeight = 1;                               // +0x13c
    int32_t mCellsWidth = 1;                               // +0x140 slot 9's area
    int32_t mCellsHeight = 1;                              // +0x144
    int32_t mLeftColumn = 0;                               // +0x148 the first column and row in view
    int32_t mTopRow = 0;                                   // +0x14c
    float mVisibleColumns = 1.0f;                          // +0x150 how many are in view, the last one in part
    float mVisibleRows = 1.0f;                             // +0x154
    int32_t mColumnCount = -1;                             // +0x158 -1, 0: no limit
    int32_t mRowCount = -1;                                // +0x15c
    int32_t mDefaultColumnWidth = 100;                     // +0x160
    int32_t mDefaultRowHeight = 20;                        // +0x164
    uint32_t mFrameColor = 0;                              // +0x168
    uint32_t mColumnLineColor = 0;                         // +0x16c
    uint32_t mRowLineColor = 0;                            // +0x170
    uint32_t mColumnLineWidth = 1;                         // +0x174
    uint32_t mRowLineWidth = 1;                            // +0x178
    CellIndex mLastSetCell = {-1, -1};                     // +0x17c -1: none yet (slot 61)
    cIGZBuffer *mBackgroundImage = nullptr;                // +0x184 counted
    cIGZMessageTarget *mDrawHook = nullptr;                // +0x188 counted: asked before a cell or a line is drawn
    uint32_t mUnused18c;                                   // +0x18c none: the stopwatch is 8-aligned in the image
    cRZStopwatch mClickTimer;                              // +0x190 milliseconds since the last click
    uint32_t mUserDataMode = 0;                            // +0x1a8 kPlainUserData, kCountedUserData
    uint32_t mSelectionRule = kSelectsRow;                 // +0x1ac a SelectionRule
    int32_t mMaxSelection = INT32_MAX;                     // +0x1b0
    std::list<CellIndex> mSelection;                       // +0x1b4 the last selected at the end
    int32_t mTextAlign = CellStyle::kLeft;                 // +0x1bc as a CellStyle's; nothing but slots 66 and 69 uses it
    wingrid::FormatMatrix mColumnFormats;                  // +0x1c0 line 0
    wingrid::FormatMatrix mRowFormats;                     // +0x1e0 entry 0
    wingrid::ContentMatrix mContents;                      // +0x200
    CellStyle mCellStyle;                                  // +0x220 what a cell's own, its row's and its column's style leave unset
    std::set<CellContent, wingrid::ByWindow> mChildWindows; // +0x244 the windows in cells (their cell, no flags)
    GridHit mLastClick;                                    // +0x24c
    GridHit mLastHover;                                    // +0x258
    uint32_t mFontId = 0;                                  // +0x264 the cells' font when Activate finds none; 0: the default's
    std::map<uint32_t, void *> mRowData;                   // +0x268 slots 127 to 130
    std::map<uint32_t, void *> mColumnData;                // +0x270
    void *mGridData = nullptr;                             // +0x278 slots 131, 132; a counted object for 135, 136
    cIGZWinScrollbar *mVerticalScrollbar = nullptr;        // +0x27c counted; null while everything fits
    cIGZWinScrollbar *mHorizontalScrollbar = nullptr;      // +0x280
    cIGZLegacyImage *mVerticalScrollImage = nullptr;       // +0x284 counted
    cIGZLegacyImage *mHorizontalScrollImage = nullptr;     // +0x288
    cGZRect mVerticalScrollImageRect = {};                 // +0x28c empty: the whole image
    cGZRect mHorizontalScrollImageRect = {};               // +0x29c
    uint32_t mSounds[3] = {};                              // +0x2ac by event (slot 147)
    std::map<uint32_t, cRZString> mColumnCaptions;         // +0x2b8
    std::map<uint32_t, cRZString> mRowCaptions;            // +0x2c0
    CellStyle mHeaderStyle;                                // +0x2c8
    uint32_t mUnused2ec;                                   // +0x2ec none: the size is a multiple of 8, for the stopwatch
};
static_assert(offsetof(cGZWinGrid, mGridFlags) == 0xfc && offsetof(cGZWinGrid, mRedrawRequested) == 0x10c, "cGZWinGrid layout");
static_assert(offsetof(cGZWinGrid, mCellPadding) == 0x120 && offsetof(cGZWinGrid, mLeftColumn) == 0x148, "cGZWinGrid layout");
static_assert(offsetof(cGZWinGrid, mFrameColor) == 0x168 && offsetof(cGZWinGrid, mBackgroundImage) == 0x184, "cGZWinGrid layout");
static_assert(offsetof(cGZWinGrid, mClickTimer) == 0x190 && offsetof(cGZWinGrid, mUserDataMode) == 0x1a8, "cGZWinGrid layout");
static_assert(offsetof(cGZWinGrid, mSelection) == 0x1b4 && offsetof(cGZWinGrid, mColumnFormats) == 0x1c0, "cGZWinGrid layout");
static_assert(offsetof(cGZWinGrid, mContents) == 0x200 && offsetof(cGZWinGrid, mCellStyle) == 0x220, "cGZWinGrid layout");
static_assert(offsetof(cGZWinGrid, mChildWindows) == 0x244 && offsetof(cGZWinGrid, mLastClick) == 0x24c, "cGZWinGrid layout");
static_assert(offsetof(cGZWinGrid, mFontId) == 0x264 && offsetof(cGZWinGrid, mVerticalScrollbar) == 0x27c, "cGZWinGrid layout");
static_assert(offsetof(cGZWinGrid, mVerticalScrollImageRect) == 0x28c && offsetof(cGZWinGrid, mSounds) == 0x2ac, "cGZWinGrid layout");
static_assert(offsetof(cGZWinGrid, mColumnCaptions) == 0x2b8 && offsetof(cGZWinGrid, mHeaderStyle) == 0x2c8, "cGZWinGrid layout");
static_assert(sizeof(cGZWinGrid) == 0x2f0, "cGZWinGrid: 0x2f0 bytes");

// The hooks' entry points where a member's own address does not do: constructors, the pools' cdecl functions, and the one
// virtual function the image calls directly.
struct cGZWinGridAdapters {
    static cGZWinGrid *__fastcall Construct(void *memory, void *, uint32_t flags); // 0x940ae3
    static wingrid::CellStyle *__fastcall ConstructStyle(void *memory);
    static wingrid::LineFormat *__fastcall ConstructFormat(void *memory);
    static wingrid::LineFormat *__fastcall ConstructFormatFrom(void *memory, void *, const wingrid::CellStyle *style);
    static wingrid::GridHit *__fastcall ConstructHit(void *memory);
    static wingrid::CellContent *__fastcall ConstructContent(void *memory, void *, uint32_t type, int32_t column,
                                                             int32_t row, void *object, wingrid::CellStyle *style,
                                                             void *userData);
    static cRZString *__fastcall ConstructString(void *memory, void *, const char *text, uint32_t length); // 0x940d28
    static void *__cdecl NewContent(uint32_t size);
    static void *__cdecl NewStyle(uint32_t size);
    static void __cdecl DeleteContent(void *content);
    static void __cdecl DeleteStyle(void *style);
    static bool __fastcall IsRectEmpty(const cGZRect *rect);
    static bool __fastcall UniteRects(cGZRect *out, void *, const cGZRect *a, const cGZRect *b);
    static bool __fastcall FindEntry(wingrid::ContentMatrix::Line *line, void *, int32_t entry,
                                     wingrid::ContentMatrix::Entry **out);

    static bool __fastcall HasFlags(cGZWinGrid *self, void *, uint32_t mask); // 0x936a5c, the buttons' style test as well
};
