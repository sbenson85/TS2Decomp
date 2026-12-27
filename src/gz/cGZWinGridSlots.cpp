// cGZWinGrid's construction and destruction and its own interface (ui/cIGZWinGrid.h): flags, styles, scrolling, selection,
// contents, user data and sorting. The helpers are in cGZWinGridHelpers.cpp, the window's slots in cGZWinGridWin.cpp.
#include "gz/cGZWinGrid.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <new>
#include <numeric>

#include "game/vtable.h"
#include "gz/cGZSndSys.h"
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cIGZMessageTarget.h"
#include "rz/MiscHelpersB.h"
#include "rz/ServiceGetters.h"
#include "ui/cGZWinTextEdit.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinScrollbar.h"

using wingrid::ContentMatrix;
using wingrid::FormatMatrix;
using wingrid::kColorNone;

namespace {

constexpr int32_t kClickTimerMs = 4; // cRZStopwatch's mode that counts milliseconds

// A counted object kept in place of another; either may be null.
template <class Object> void Replace(Object *&held, Object *object)
{
    if (object) object->AddRef();
    if (held) held->Release();
    held = object;
}

// The style kept in place of another, with its font counted.
void Replace(wingrid::CellStyle &held, const wingrid::CellStyle &style)
{
    Replace(held.mFont, style.mFont);
    held = style;
}

// What a length of 0 or -1 stands for: the text up to its end.
uint32_t LengthOf(const char *text, uint32_t length)
{
    return length == 0 || length == UINT32_MAX ? uint32_t(std::strlen(text)) : length;
}

// The format of a column (line 0) or a row (entry 0), made when there is none yet.
wingrid::LineFormat &FormatOf(FormatMatrix &formats, int32_t entry, int32_t line)
{
    wingrid::LineFormat *format;
    if (!formats.Find(entry, line, &format)) {
        const wingrid::LineFormat unset;
        formats.Set(entry, line, &unset, nullptr);
        formats.Find(entry, line, &format);
    }
    return *format;
}

// The fields `over` sets, put over those of `style`.
void Overlay(wingrid::CellStyle &style, const wingrid::CellStyle &over)
{
    using wingrid::CellStyle;
    const auto setColor = [](uint32_t &color, uint32_t value) {
        if (value != kColorNone) color = value;
    };
    const auto setChoice = [](uint8_t &choice, uint8_t value, uint8_t unset) {
        if (value != unset) choice = value;
    };
    if (over.mFont) style.mFont = over.mFont;
    setColor(style.mTextColor, over.mTextColor);
    setColor(style.mBackColor, over.mBackColor);
    setColor(style.mDisabledTextColor, over.mDisabledTextColor);
    setColor(style.mDisabledBackColor, over.mDisabledBackColor);
    setColor(style.mSelectedTextColor, over.mSelectedTextColor);
    setColor(style.mSelectedBackColor, over.mSelectedBackColor);
    setChoice(style.mWrap, over.mWrap, CellStyle::kWrapUnset);
    setChoice(style.mHorizontalAlign, over.mHorizontalAlign, CellStyle::kUnset);
    setChoice(style.mVerticalAlign, over.mVerticalAlign, CellStyle::kUnset);
    setChoice(style.mUnidentified1f, over.mUnidentified1f, CellStyle::kUnset);
    setColor(style.mUnidentified20, over.mUnidentified20);
}

// The first line in view, kept between 0 and `limit`, and moved back while the lines from it on leave room in `available`.
template <class SizeOf> int32_t FirstInView(int32_t first, int32_t limit, int32_t available, SizeOf sizeOf)
{
    first = std::max(std::min(first, limit - 1), 0);
    const auto leavesRoom = [&](int32_t from) {
        int32_t used = 0;
        for (int32_t line = from; line < limit && used < available; ++line) used += sizeOf(line);
        return used < available;
    };
    if (first > 0)
        while (first >= 0 && leavesRoom(first)) --first;
    return std::max(first, 0);
}

} // namespace

// 0x9453a8's, 0x9481fc's and 0x9475e0's numbering
uint32_t &wingrid::CellStyle::Color(uint32_t index)
{
    static constexpr uint32_t CellStyle::*kColors[kColorCount] = {
        &CellStyle::mTextColor,         &CellStyle::mBackColor,         &CellStyle::mDisabledTextColor,
        &CellStyle::mDisabledBackColor, &CellStyle::mSelectedTextColor, &CellStyle::mSelectedBackColor,
    };
    return this->*kColors[index];
}

// ---- construction ----

// 0x940ae3
cGZWinGrid::cGZWinGrid(uint32_t flags) : mGridFlags(flags) { mClickTimer.Construct(kClickTimerMs); }

// 0x940d9b
cGZWinGrid::~cGZWinGrid() noexcept { cGZWinGrid::Teardown(); }

// 0x92f659
cIGZWinGrid *__cdecl cGZWinGrid::Create() { return new cGZWinGrid; }

// 0x9467ee
bool cGZWinGrid::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid != cIGZWinGrid::kIID) return cGZWin::QueryInterface(riid, ppv);
    *ppv = static_cast<cIGZWinGrid *>(this);
    AddRef();
    return true;
}

// 0x946ae8
uint32_t cGZWinGrid::Release()
{
    if (mRefCount > 1) return --mRefCount;
    TeardownAndDelete();
    return 0;
}

// 0x1c04e0 (folded)
ifaces::cIGZWin *cGZWinGrid::GetWindow() { return As<ifaces::cIGZWin>(static_cast<cGZWin *>(this)); }

// ---- areas ----

void cGZWinGrid::RequestLayout()
{
    mLayoutDirty = true;
    RequestRedraw();
}

// 0x946ad5
bool cGZWinGrid::LayOutNow()
{
    UpdateLayout();
    mLayoutDirty = true;
    return true;
}

// 0x945430
bool cGZWinGrid::GetGridArea(cGZRect *out)
{
    const int32_t height = GetHeight();
    const int32_t width = GetWidth();
    *out = {mMargins.left, mMargins.top, width - mMargins.right, height - mMargins.bottom};
    return true;
}

// 0x94496b
bool cGZWinGrid::GetCellsArea(cGZRect *out)
{
    const int32_t height = GetHeight();
    const int32_t width = GetWidth();
    *out = {mMargins.left, mMargins.top, width - mMargins.right, height - mMargins.bottom};
    if (mGridFlags & kShowColumnHeaders) out->top += mColumnHeaderHeight;
    if (mGridFlags & kShowRowHeaders) out->left += mRowHeaderWidth;
    if (mVerticalScrollbar) out->right -= wingrid::WindowOf(mVerticalScrollbar)->GetWidth();
    if (mHorizontalScrollbar) out->bottom -= wingrid::WindowOf(mHorizontalScrollbar)->GetHeight();
    return true;
}

// ---- flags ----

// 0x948824
void cGZWinGrid::SetFlags(uint32_t mask)
{
    // ORIGINAL-BUG: 0x948828: with one of the flags set already, the others are not set.
    if (!(mGridFlags & mask)) SetGridFlags(mGridFlags | mask);
}

// 0x94883f
void cGZWinGrid::SetGridFlags(uint32_t flags)
{
    const uint32_t changed = mGridFlags ^ flags;
    if (!changed) return;
    mGridFlags = flags;
    if (changed & (kHorizontalScroll | kVerticalScroll)) {
        DestroyScrollbars(!(flags & kVerticalScroll), !(flags & kHorizontalScroll));
        RequestLayout();
    }
    if (changed & kDragSelect) {
        if (flags & kDragSelect) {
            if (!HasCapture()) SetCapture();
        } else if (HasCapture()) {
            ReleaseCapture();
        }
    }
}

// 0x9417fb
void cGZWinGrid::ClearFlags(uint32_t mask)
{
    if (mGridFlags & mask) SetGridFlags(mGridFlags & ~mask);
}

// 0x936a5c
bool cGZWinGrid::HasFlags(uint32_t mask) { return (mGridFlags & mask) != 0; }
// 0x255140 (folded)
uint32_t cGZWinGrid::GetGridFlags() { return mGridFlags; }
// 0x946046
bool cGZWinGrid::EnableDragSelect()
{
    SetFlags(kDragSelect);
    return true;
}

// ---- the cells' font and colours ----

// 0x9481b9
void cGZWinGrid::SetFontObject(cIGZFont *font)
{
    if (font == mCellStyle.mFont) return;
    Replace(mCellStyle.mFont, font);
    RequestLayout();
}

// 0x945380
cIGZFont *cGZWinGrid::GetFontObject() { return mCellStyle.mFont; }

// 0x948369
bool cGZWinGrid::SetFontId(uint32_t id)
{
    mFontId = id;
    if (IsActivated() || mCellStyle.mFont) {
        auto *const controls = static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB());
        SetFontObject(static_cast<cIGZFont *>(controls->GetFont(mFontId ? mFontId : kDefaultFontId)));
    }
    return true;
}

// 0x9453d6
bool cGZWinGrid::GetFontId(uint32_t *id)
{
    *id = mFontId;
    return true;
}

// 0x9481fc
bool cGZWinGrid::SetColorRGB(uint32_t index, uint32_t rgb)
{
    if (index >= CellStyle::kColorCount) return false;
    mCellStyle.Color(index) = ColorFromRGB(rgb);
    return true;
}

// 0x94822a
bool cGZWinGrid::SetColor(uint32_t color, uint32_t index)
{
    if (index >= CellStyle::kColorCount) return false;
    mCellStyle.Color(index) = color;
    return true;
}

// 0x9453a8
bool cGZWinGrid::GetColorRGB(uint32_t index, uint32_t *rgb)
{
    if (index >= CellStyle::kColorCount) return false;
    *rgb = ColorToRGB(mCellStyle.Color(index));
    return true;
}

// 0x945387
bool cGZWinGrid::GetColor(uint32_t *color, uint32_t index)
{
    if (index >= CellStyle::kColorCount) return false;
    *color = mCellStyle.Color(index);
    return true;
}

// 0x948247
bool cGZWinGrid::SetColumnColor(uint32_t color, uint32_t index, int32_t first, int32_t count)
{
    if (index >= CellStyle::kColorCount) return false;
    for (int32_t column = first; column < first + count; ++column)
        FormatOf(mColumnFormats, column, 0).mStyle.Color(index) = color;
    return true;
}

// 0x9482d8
bool cGZWinGrid::SetRowColor(uint32_t color, uint32_t index, int32_t first, int32_t count)
{
    if (index >= CellStyle::kColorCount) return false;
    for (int32_t row = first; row < first + count; ++row) FormatOf(mRowFormats, 0, row).mStyle.Color(index) = color;
    return true;
}

// ---- looks ----

// 0x9486e5
bool cGZWinGrid::SetSingleLine(bool on)
{
    if (on != HasFlags(kSingleLine)) {
        TurnFlags(kSingleLine, on);
        RequestLayout();
    }
    return true;
}

// 0x9453ee
bool cGZWinGrid::IsSingleLine() { return HasFlags(kSingleLine); }

// 0x9454a7
bool cGZWinGrid::GetMargins(int32_t *left, int32_t *top, int32_t *right, int32_t *bottom)
{
    *left = mMargins.left;
    *top = mMargins.top;
    *right = mMargins.right;
    *bottom = mMargins.bottom;
    return true;
}

// 0x9488fe
bool cGZWinGrid::SetMargins(int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    mMargins = {left, top, right, bottom};
    RequestLayout();
    return true;
}

// 0x944d6e
bool cGZWinGrid::GetCellPadding(int32_t *left, int32_t *top, int32_t *right, int32_t *bottom)
{
    *left = mCellPadding.left;
    *top = mCellPadding.top;
    *right = mCellPadding.right;
    *bottom = mCellPadding.bottom;
    return true;
}

// 0x947b35
bool cGZWinGrid::SetCellPadding(int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    mCellPadding = {left, top, right, bottom};
    return true;
}

// 0x9489ab
void cGZWinGrid::SetOuterFrame(bool on, uint32_t color)
{
    if (on) mGridFlags |= kOuterFrame;
    else mGridFlags &= ~kOuterFrame;
    mFrameColor = color;
}

// 0x945798
bool cGZWinGrid::ReadFrameColor(uint32_t *color)
{
    *color = mFrameColor;
    return true;
}

// 0x1427a0 (folded)
uint32_t cGZWinGrid::GetFrameColor() { return mFrameColor; }

// 0x94899c
bool cGZWinGrid::SetFrameColor(uint32_t color)
{
    mFrameColor = color;
    return true;
}

// 0x9465a2
void cGZWinGrid::LockLayout(bool lock) { mLayoutLocks += lock ? 1 : -1; }

// 0x94105a
bool cGZWinGrid::SetUpList(int32_t columns, int32_t maxSelection, bool allowNoSelection)
{
    constexpr uint32_t kListFlags = kHorizontalScroll | kVerticalScroll | kColumnLines | kInsertMode | kBackground |
                                    kOuterFrame | kSingleLine | kFixColumnCount;
    constexpr uint32_t kDroppedFlags = kRedrawOnFocus | kShowColumnHeaders | kShowRowHeaders | kRowLines | kInnerFrame |
                                       kAllowNoSelection | kFixRowCount | kFixedColumns | kFixedRows | kOverflow;
    mColumnCount = columns;
    mRowCount = -1;
    mGridFlags = (mGridFlags & ~kDroppedFlags) | kListFlags;
    mSelectionRule = kSelectsRow;
    mMaxSelection = maxSelection;
    if (allowNoSelection) {
        mGridFlags |= kAllowNoSelection;
        return true;
    }
    if (mMaxSelection <= 0) {
        ClearSelection();
        return true;
    }
    int32_t column, row;
    if (!GetFirstSelectedCell(&column, &row)) mSelection.push_back({0, 0});
    return true;
}

// ---- scrolling ----

bool cGZWinGrid::GetScrollLimit(int32_t count, bool fixed, int32_t cGZRect::*last, int32_t *limit)
{
    if (fixed) {
        *limit = count;
        return IsLimited(count);
    }
    cGZRect bounds = {};
    GetCellBounds(&bounds);
    *limit = bounds.*last + 1;
    return true;
}

// 0x946f55
bool cGZWinGrid::ScrollRows(int32_t delta)
{
    const int32_t before = mTopRow;
    mTopRow += delta;
    int32_t limit;
    if (GetScrollLimit(mRowCount, HasRowsFixed(), &cGZRect::bottom, &limit))
        mTopRow = FirstInView(mTopRow, limit, mCellsHeight, [this](int32_t row) { return GetRowHeight(row); });
    mTopRow = std::max(mTopRow, 0);
    if (mTopRow != before) RequestLayout();
    return true;
}

// 0x946e31
bool cGZWinGrid::ScrollColumns(int32_t delta)
{
    const int32_t before = mLeftColumn;
    mLeftColumn += delta;
    const bool endless = HasColumnsFixed() && !IsLimited(mColumnCount);
    if (!endless) {
        // ORIGINAL-BUG: 0x946e74: whether the number of columns is the set one is asked of the rows' flag.
        int32_t limit = mColumnCount;
        if (!HasRowsFixed()) GetScrollLimit(mColumnCount, false, &cGZRect::right, &limit);
        mLeftColumn = FirstInView(mLeftColumn, limit, mCellsWidth, [this](int32_t column) { return GetColumnWidth(column); });
    }
    mLeftColumn = std::max(mLeftColumn, 0);
    if (mLeftColumn != before) RequestLayout();
    return true;
}

// 0x94708c
bool cGZWinGrid::ScrollRowsFast(int32_t delta) { return ScrollRows(delta * 4); }
// 0x947079
bool cGZWinGrid::ScrollColumnsFast(int32_t delta) { return ScrollColumns(delta * 4); }

// 0x9470c2
bool cGZWinGrid::SetLeftColumn(int32_t column)
{
    if (column == mLeftColumn) return true;
    int32_t limit;
    if (GetScrollLimit(mColumnCount, HasColumnsFixed(), &cGZRect::right, &limit)) column = std::min(column, limit - 1);
    mLeftColumn = column;
    RequestRedraw();
    return true;
}

// 0x94713a
bool cGZWinGrid::SetTopRow(int32_t row)
{
    if (row == mTopRow) return true;
    int32_t limit;
    if (GetScrollLimit(mRowCount, HasRowsFixed(), &cGZRect::bottom, &limit)) row = std::min(row, limit - 1);
    mTopRow = row;
    RequestRedraw();
    return true;
}

// 0x94709f
bool cGZWinGrid::ScrollTo(int32_t column, int32_t row)
{
    SetLeftColumn(column);
    SetTopRow(row);
    return true;
}

// 0x945ea0
bool cGZWinGrid::IsCellVisible(int32_t column, int32_t row)
{
    return mLeftColumn <= column && float(column) < float(mLeftColumn) + mVisibleColumns && mTopRow <= row &&
           float(row) < float(mTopRow) + mVisibleRows;
}

// 0x945fdd
bool cGZWinGrid::EnsureCellVisible(int32_t column, int32_t row)
{
    if (mLayoutDirty) UpdateLayout();
    if (IsCellVisible(column, row)) return true;
    ScrollRows(row - mTopRow);
    if (!IsCellVisible(column, row)) ScrollColumns(column - mLeftColumn);
    return true;
}

// 0x945413
bool cGZWinGrid::GetFirstVisibleCell(int32_t *column, int32_t *row)
{
    *column = mLeftColumn;
    *row = mTopRow;
    return true;
}

// 0x948795
bool cGZWinGrid::SetFirstVisibleCell(int32_t column, int32_t row)
{
    if (mLeftColumn != column || mTopRow != row) {
        mLeftColumn = column;
        mTopRow = row;
        RequestLayout();
    }
    return true;
}

// 0x945aec
bool cGZWinGrid::GetVisibleCounts(float *columns, float *rows)
{
    *columns = mVisibleColumns;
    *rows = mVisibleRows;
    return true;
}

// 0x945103
bool cGZWinGrid::GetVisibleCells(cGZRect *out)
{
    *out = {mLeftColumn, mTopRow, mLeftColumn + int32_t(mVisibleColumns), mTopRow + int32_t(mVisibleRows)};
    return true;
}

// ---- selection ----

// 0x945acf
bool cGZWinGrid::GetSelectionRules(int32_t *rule, int32_t *maximum)
{
    *rule = int32_t(mSelectionRule);
    *maximum = mMaxSelection;
    return true;
}

// 0x948fe2
bool cGZWinGrid::SetSelectionRules(int32_t rule, int32_t maximum)
{
    mSelectionRule = uint32_t(rule);
    mMaxSelection = maximum;
    ClearSelection();
    return true;
}

// 0x945ac8
uint32_t cGZWinGrid::GetSelectionCount() { return uint32_t(mSelection.size()); }

// 0x945a7f
bool cGZWinGrid::GetSelectedCells(wingrid::CellIndex *out, int32_t *count)
{
    *count = std::min(*count, int32_t(mSelection.size()));
    if (out) std::copy_n(mSelection.begin(), *count, out);
    return true;
}

// 0x945a4b
bool cGZWinGrid::GetFirstSelectedCell(int32_t *column, int32_t *row)
{
    if (mSelection.empty()) return false;
    *column = mSelection.front().column;
    *row = mSelection.front().row;
    return true;
}

// 0x948f8a
bool cGZWinGrid::SelectCell(int32_t column, int32_t row)
{
    if (mMaxSelection <= 0 || (IsCellSelected(column, row) && mSelection.size() == 1)) return false;
    ClearSelection();
    SetCellSelected(column, row, true);
    RequestRedraw();
    return true;
}

namespace {

// Whether two cells count as the same one of the selection.
bool SelectsSame(uint32_t rule, const wingrid::CellIndex &a, const wingrid::CellIndex &b)
{
    if (rule == cGZWinGrid::kSelectsColumn) return a.column == b.column;
    if (rule == cGZWinGrid::kSelectsRow) return a.row == b.row;
    return a == b;
}

} // namespace

// 0x9410f5
bool cGZWinGrid::SetCellSelected(int32_t column, int32_t row, bool selected)
{
    const CellIndex cell = {column, row};
    bool changed = false;
    if (IsCellSelected(column, row) != selected) {
        if (!selected) {
            const auto same = [&](const CellIndex &held) { return SelectsSame(mSelectionRule, held, cell); };
            changed = mSelection.remove_if(same) != 0;
        } else if (int32_t(mSelection.size()) < mMaxSelection) {
            mSelection.push_back(cell);
            changed = true;
        }
    }
    RequestRedraw();
    return changed;
}

// 0x944da3
bool cGZWinGrid::IsCellSelected(int32_t column, int32_t row)
{
    const CellIndex cell = {column, row};
    return std::any_of(mSelection.begin(), mSelection.end(),
                       [&](const CellIndex &held) { return SelectsSame(mSelectionRule, held, cell); });
}

// 0x941818
bool cGZWinGrid::ClearSelection()
{
    if (!mSelection.empty()) {
        mSelection.clear();
        RequestRedraw();
    }
    return true;
}

// ---- columns and rows ----

// 0x942d31
bool cGZWinGrid::SetCountsFixed(bool columns, bool rows)
{
    TurnFlags(kFixColumnCount, columns);
    if (!columns) mColumnCount = -1;
    TurnFlags(kFixRowCount, rows);
    if (!rows) mRowCount = -1;
    return true;
}

// 0x947b62
bool cGZWinGrid::SetCounts(int32_t columns, int32_t rows)
{
    mColumnCount = columns;
    mRowCount = rows;
    return true;
}

// 0x944e0b
bool cGZWinGrid::GetCounts(int32_t *columns, int32_t *rows)
{
    *columns = mColumnCount;
    *rows = mRowCount;
    return true;
}

// 0x94509d
bool cGZWinGrid::GetCellBounds(cGZRect *out)
{
    int32_t other;
    const int32_t left = mContents.MinEntry(&other);
    if (left == ContentMatrix::kNoIndex) {
        *out = {};
        return false;
    }
    const int32_t top = mContents.FirstLine(&other);
    const int32_t right = mContents.MaxEntry(&other);
    const int32_t bottom = mContents.LastLine(&other);
    *out = {left, top, right, bottom};
    return true;
}

// 0x945f2a
bool cGZWinGrid::IsValidColumn(int32_t column)
{
    return !IsLimited(mColumnCount) || (column >= 0 && column < mColumnCount);
}

// 0x945f4f
bool cGZWinGrid::IsValidRow(int32_t row) { return !IsLimited(mRowCount) || (row >= 0 && row < mRowCount); }
// 0x945efb
bool cGZWinGrid::IsValidCell(int32_t column, int32_t row) { return IsValidColumn(column) && IsValidRow(row); }

// 0x945777
bool cGZWinGrid::GetLastSetCell(int32_t *column, int32_t *row)
{
    *column = mLastSetCell.column;
    *row = mLastSetCell.row;
    return *column != -1;
}

// ---- background, lines and sizes ----

// 0x94726d
bool cGZWinGrid::SetFillColor(uint32_t color)
{
    SetNativeBackgroundColor(color);
    return true;
}

// 0x94723e
bool cGZWinGrid::SetBackgroundImage(cIGZBuffer *image)
{
    Replace(mBackgroundImage, image);
    return true;
}

// 0x9488c8
bool cGZWinGrid::SetLineColors(uint32_t column, uint32_t row)
{
    mColumnLineColor = ColorToRGB(column);
    mRowLineColor = ColorToRGB(row);
    return true;
}

// 0x94548c
void cGZWinGrid::GetLineColors(uint32_t *column, uint32_t *row)
{
    *column = mColumnLineColor;
    *row = mRowLineColor;
}

// 0x948602
bool cGZWinGrid::SetTextAlign(int32_t align)
{
    mTextAlign = align;
    return true;
}

// 0x9453e7
int32_t cGZWinGrid::GetTextAlign() { return mTextAlign; }

// 0x948611
bool cGZWinGrid::SetColumnAlign(int32_t first, int32_t count, uint8_t align)
{
    for (int32_t column = first; column < first + count; ++column)
        FormatOf(mColumnFormats, column, 0).mStyle.mHorizontalAlign = align;
    return true;
}

// 0x94867b
bool cGZWinGrid::SetRowAlign(int32_t first, int32_t count, uint8_t align)
{
    for (int32_t row = first; row < first + count; ++row) FormatOf(mRowFormats, 0, row).mStyle.mHorizontalAlign = align;
    return true;
}

// 0x7d8d4e (folded)
void cGZWinGrid::SetDefaultColumnWidth(int32_t width) { mDefaultColumnWidth = width; }
// 0x75d5f7 (folded)
int32_t cGZWinGrid::GetDefaultColumnWidth() { return mDefaultColumnWidth; }
// 0x7c5b30 (folded)
void cGZWinGrid::SetDefaultRowHeight(int32_t height) { mDefaultRowHeight = height; }
// 0x142844 (folded)
int32_t cGZWinGrid::GetDefaultRowHeight() { return mDefaultRowHeight; }

// 0x948143
bool cGZWinGrid::SetColumnWidth(int32_t first, int32_t count, int32_t width)
{
    for (int32_t column = first; column < first + count; ++column)
        FormatOf(mColumnFormats, column, 0).mSize = int16_t(std::max(width, 0));
    return true;
}

// 0x948a86
bool cGZWinGrid::SetRowHeight(int32_t first, int32_t count, int32_t height)
{
    for (int32_t row = first; row < first + count; ++row)
        FormatOf(mRowFormats, 0, row).mSize = int16_t(std::max(height, 0));
    return true;
}

// 0x9452e1
int32_t cGZWinGrid::GetColumnsWidth(int32_t first, int32_t count)
{
    int32_t width = 0;
    for (int32_t i = 0; i < count; ++i) width += GetColumnWidth(first + i);
    return width;
}

// 0x945900
int32_t cGZWinGrid::GetRowsHeight(int32_t first, int32_t count)
{
    int32_t height = 0;
    for (int32_t i = 0; i < count; ++i) height += GetRowHeight(first + i);
    return height;
}

// 0x944f13
bool cGZWinGrid::GetCellRect(int32_t column, int32_t row, cGZRect *out)
{
    out->left = GetColumnsWidth(0, column);
    out->right = out->left + GetColumnWidth(column);
    const int32_t scrolledX = mLeftColumn ? GetColumnsWidth(0, mLeftColumn) : 0;
    out->top = GetRowsHeight(0, row);
    out->bottom = out->top + GetRowHeight(row);
    const int32_t scrolledY = mTopRow ? GetRowsHeight(0, mTopRow) : 0;

    cGZRect cells;
    GetCellsArea(&cells);
    out->left += cells.left - scrolledX;
    out->right += cells.left - scrolledX;
    out->top += cells.top - scrolledY;
    out->bottom += cells.top - scrolledY;
    return true;
}

// 0x9424fb
bool cGZWinGrid::HitTest(int32_t x, int32_t y, int32_t *place, wingrid::CellIndex *cell)
{
    *place = GridHit::kNowhere;
    *cell = {0, 0};

    const cGZPoint point = {x, y};
    cGZRect grid;
    GetGridArea(&grid);
    if (!grid.Contains(point)) {
        *place = GridHit::kOutside;
        return true;
    }
    cGZRect cells;
    GetCellsArea(&cells);
    if (cells.Contains(point)) {
        *place = GridHit::kCell;
    } else if ((mGridFlags & kShowColumnHeaders) && (mGridFlags & kShowRowHeaders)) {
        // ORIGINAL-BUG: 0x942562: with only one kind of header shown, a point on it is nowhere, and 0x942576: the headers
        // are taken to end at their size, without the margin before them.
        const bool onColumnHeaders = y >= mMargins.top && y < mColumnHeaderHeight;
        const bool onRowHeaders = x >= mMargins.left && x < mRowHeaderWidth;
        if (onColumnHeaders) *place = onRowHeaders ? GridHit::kCorner : GridHit::kColumnHeader;
        else if (onRowHeaders) *place = GridHit::kRowHeader;
    }
    if (*place == GridHit::kNowhere) return false;
    if (*place == GridHit::kCorner) return true;

    cGZRect rect;
    const int32_t endColumn = mLeftColumn + int32_t(std::ceil(mVisibleColumns));
    for (int32_t column = mLeftColumn; column < endColumn; ++column) {
        GetCellRect(column, 0, &rect);
        if (x >= rect.right) continue;
        cell->column = column;
        break;
    }
    const int32_t endRow = mTopRow + int32_t(std::ceil(mVisibleRows));
    for (int32_t row = mTopRow; row < endRow; ++row) {
        GetCellRect(0, row, &rect);
        if (y >= rect.bottom) continue;
        cell->row = row;
        break;
    }
    if (*place == GridHit::kColumnHeader) cell->row = 0;
    if (*place == GridHit::kRowHeader) cell->column = 0;
    return true;
}

// ---- headers ----

// 0x94520a
bool cGZWinGrid::GetColumnHeaderRect(int32_t column, cGZRect *out)
{
    if (!(mGridFlags & kShowColumnHeaders)) return false;
    if (column == -1) {
        GetGridArea(out);
    } else if (!GetCellRect(column, 0, out)) {
        return false;
    }
    out->top = mMargins.top;
    out->bottom = mMargins.top + mColumnHeaderHeight;
    return true;
}

// 0x94582c
bool cGZWinGrid::GetRowHeaderRect(int32_t row, cGZRect *out)
{
    if (!(mGridFlags & kShowRowHeaders)) return false;
    if (row == -1) {
        GetGridArea(out);
        // ORIGINAL-BUG: 0x945880: the whole band gets the column headers' height for its width.
        out->right = mMargins.left + mColumnHeaderHeight;
        return true;
    }
    if (!GetCellRect(0, row, out)) return false;
    out->left = mMargins.left;
    out->right = mMargins.left + mRowHeaderWidth;
    return true;
}

// 0x942d76
bool cGZWinGrid::ShowHeaders(bool columns, bool rows)
{
    TurnFlags(kShowColumnHeaders, columns);
    TurnFlags(kShowRowHeaders, rows);
    return false;
}

// 0x9454dc
bool cGZWinGrid::GetHeaderSizes(int32_t *columnHeight, int32_t *rowWidth)
{
    *columnHeight = mColumnHeaderHeight;
    *rowWidth = mRowHeaderWidth;
    return true;
}

// 0x948937
bool cGZWinGrid::SetHeaderSizes(int32_t columnHeight, int32_t rowWidth)
{
    mColumnHeaderHeight = columnHeight;
    mRowHeaderWidth = rowWidth;
    RequestLayout();
    return true;
}

// 0x94895c
bool cGZWinGrid::SetHeaderStyle(const wingrid::CellStyle *style)
{
    Replace(mHeaderStyle, *style);
    RequestLayout();
    return true;
}

// 0x9452af
bool cGZWinGrid::GetColumnCaption(int32_t column, cIGZString *out)
{
    *out = mColumnCaptions[column];
    return true;
}

// 0x948112
bool cGZWinGrid::SetColumnCaption(int32_t column, const cIGZString *text)
{
    mColumnCaptions[column] = *text;
    return true;
}

// 0x9458ce
bool cGZWinGrid::GetRowCaption(int32_t row, cIGZString *out)
{
    *out = mRowCaptions[row];
    return true;
}

// 0x948a55
bool cGZWinGrid::SetRowCaption(int32_t row, const cIGZString *text)
{
    mRowCaptions[row] = *text;
    return true;
}

// 0x941622
bool cGZWinGrid::ClearRowCaptions()
{
    mRowCaptions.clear();
    return true;
}

// 0x941614
bool cGZWinGrid::ClearColumnCaptions()
{
    mColumnCaptions.clear();
    return true;
}

// ---- styles ----

cGZWinGrid::CellContent *cGZWinGrid::ContentAt(int32_t column, int32_t row)
{
    CellContent **held;
    return mContents.Find(column, row, &held) ? *held : nullptr;
}

cGZWinGrid::CellStyle &cGZWinGrid::OwnStyle(int32_t column, int32_t row)
{
    CellContent *content = ContentAt(column, row);
    if (!content) {
        // ORIGINAL-BUG: 0x947917 and the other setters of a style: an empty cell's new content is not told its cell (it says
        // 0, 0), and the sort takes it for that one.
        content = new CellContent;
        content->mStyle = new CellStyle;
        mContents.Set(column, row, &content, nullptr);
    } else if (!content->mStyle) {
        content->mStyle = new CellStyle;
    }
    return *content->mStyle;
}

// 0x944b50
bool cGZWinGrid::GetCellStyle(int32_t column, int32_t row, wingrid::CellStyle *out)
{
    *out = mCellStyle;
    LineFormat *format = nullptr;
    if (FindRowFormat(row, &format) && format) Overlay(*out, format->mStyle);
    format = nullptr;
    if (FindColumnFormat(column, &format) && format) Overlay(*out, format->mStyle);
    const CellContent *const content = ContentAt(column, row);
    if (content && content->mStyle) Overlay(*out, *content->mStyle);
    return true;
}

// 0x947917
bool cGZWinGrid::SetCellStyle(int32_t column, int32_t row, const wingrid::CellStyle *style)
{
    if (column == -1 && row == -1) {
        Replace(mCellStyle, *style);
        return true;
    }
    if (column == -1 || row == -1) {
        LineFormat &format = column == -1 ? FormatOf(mRowFormats, 0, row) : FormatOf(mColumnFormats, column, 0);
        Replace(format.mStyle, *style);
        // ORIGINAL-BUG: 0x947a07: the sizes set for the line are lost with its old style.
        format = LineFormat(*style);
        return true;
    }
    if (!IsValidCell(column, row)) return false;
    const CellContent *const content = ContentAt(column, row);
    if (!content || !content->mStyle || content->mStyle->mFont || style->mFont) mLayoutDirty = true;
    if (content) Replace(OwnStyle(column, row), *style);
    else OwnStyle(column, row) = *style; // ORIGINAL-BUG: 0x947af9: the font of a style given to an empty cell is not counted.
    RequestRedraw();
    return true;
}

// 0x941691
bool cGZWinGrid::ClearCellStyle(int32_t column, int32_t row)
{
    CellContent *const content = ContentAt(column, row);
    if (content && content->mStyle) {
        if (content->mStyle->mFont) {
            content->mStyle->mFont->Release();
            mLayoutDirty = true;
        }
        delete content->mStyle;
        content->mStyle = nullptr;
        if (!content->mObject) {
            // ORIGINAL-BUG: 0x9416fd: the empty content is taken out of the cell, and never given back to its pool.
            mContents.Remove(column, row, nullptr);
            mLayoutDirty = true;
        }
    }
    RequestRedraw();
    return true;
}

// 0x945178
bool cGZWinGrid::FindColumnFormat(int32_t column, wingrid::LineFormat **out) { return mColumnFormats.Find(column, 0, out); }
// 0x9457a9
bool cGZWinGrid::FindRowFormat(int32_t row, wingrid::LineFormat **out) { return mRowFormats.Find(0, row, out); }
// 0x9451b2
bool cGZWinGrid::FindLineFormat(int32_t column, int32_t row, wingrid::LineFormat **out)
{
    return FindColumnFormat(column, out) || FindRowFormat(row, out);
}

// 0x9477fa
bool cGZWinGrid::SetCellFont(int32_t column, int32_t row, cIGZFont *font)
{
    if (!IsValidCell(column, row)) return false;
    CellStyle &style = OwnStyle(column, row);
    if (!style.mFont && !font) return true;
    Replace(style.mFont, font);
    RequestLayout();
    return true;
}

// 0x9475e0
bool cGZWinGrid::SetCellColor(int32_t column, int32_t row, uint32_t index, uint32_t color)
{
    if (!IsValidCell(column, row)) return false;
    OwnStyle(column, row).Color(index) = color;
    RequestRedraw();
    return true;
}

// 0x947fdb
bool cGZWinGrid::SetCellWrap(int32_t column, int32_t row, uint8_t wrap)
{
    if (!IsValidCell(column, row)) return false;
    OwnStyle(column, row).mWrap = wrap;
    RequestRedraw();
    return true;
}

// 0x947281
bool cGZWinGrid::SetCellAlign(int32_t column, int32_t row, uint8_t horizontal, uint8_t vertical)
{
    if (!IsValidCell(column, row)) return false;
    CellStyle &style = OwnStyle(column, row);
    style.mHorizontalAlign = horizontal;
    style.mVerticalAlign = vertical;
    RequestRedraw();
    return true;
}

// 0x9474e0
bool cGZWinGrid::SetCellUnidentified(int32_t column, int32_t row, uint8_t unidentified1f, uint32_t unidentified20)
{
    if (!IsValidCell(column, row)) return false;
    CellStyle &style = OwnStyle(column, row);
    style.mUnidentified1f = unidentified1f;
    style.mUnidentified20 = unidentified20;
    RequestRedraw();
    return true;
}

// ---- contents ----

// 0x94506a
bool cGZWinGrid::GetCellType(int32_t column, int32_t row, uint32_t *type)
{
    const CellContent *const content = ContentAt(column, row);
    if (!content) return false;
    *type = content->mType;
    return true;
}

// 0x941630
bool cGZWinGrid::ClearCell(int32_t column, int32_t row)
{
    const bool wasSelected = SetCellSelected(column, row, false);
    CellContent *content;
    if (mContents.Remove(column, row, &content)) {
        DeleteContent(column, row, content, true);
        RequestLayout();
    } else if (wasSelected) {
        RequestRedraw();
    }
    return true;
}

// 0x941720
bool cGZWinGrid::ClearCells(int32_t column, int32_t row, int32_t columns, int32_t rows)
{
    if (columns <= 0 || rows <= 0) return true;
    cGZRect bounds;
    GetCellBounds(&bounds);
    // ORIGINAL-BUG: 0x941757: a range that starts before the first column (row) with contents is moved there and keeps its
    // size, so that cells after it are cleared as well.
    const int32_t left = std::max(column, bounds.left);
    const int32_t top = std::max(row, bounds.top);
    const int32_t right = std::min(left + columns, bounds.right + 1);
    const int32_t bottom = std::min(top + rows, bounds.bottom + 1);
    if (left >= right || top >= bottom) return true;
    for (int32_t x = left; x < right; ++x)
        for (int32_t y = top; y < bottom; ++y) ClearCell(x, y);
    RequestRedraw();
    return true;
}

// 0x9415bc
bool cGZWinGrid::ClearAllCells()
{
    cGZRect bounds;
    if (!GetCellBounds(&bounds)) return true;
    ClearCells(bounds.left, bounds.top, bounds.right - bounds.left + 1, bounds.bottom - bounds.top + 1);
    ClearSelection();
    RequestRedraw();
    return true;
}

// 0x147110 (folded)
bool cGZWinGrid::Unidentified105(uint32_t, uint32_t, uint32_t, uint32_t) { return false; }

// 0x941e78
bool cGZWinGrid::DeleteColumns(int32_t first, int32_t count, uint32_t mode)
{
    if (mode == kClearOnly) mode = kDeleteLeft;
    else if (mode != kDeleteLeft && mode != kInsertRight) mode = kClearOnlyToo;
    if (count < 0) return false;
    if (count == 0) return true;

    const int32_t last = first + count - 1;
    std::vector<ContentMatrix::Item> items(mContents.CountInRange(first, last, 0, INT32_MAX));
    mContents.Collect(first, last, 0, INT32_MAX, items.data());
    for (const ContentMatrix::Item &item : items) DeleteContent(item.entry, item.line, item.value, true);
    mContents.RemoveEntries(first, count);

    if (mode == kClearOnlyToo) {
        SetColumnAutoWidth(first, 1, LineFormat::kNoSize);
    } else {
        if (mode == kDeleteLeft) SetColumnAutoWidth(first, INT32_MAX, LineFormat::kNoSize);
        else SetColumnAutoWidth(0, first + 1, LineFormat::kNoSize);
        ShiftCellsInRows(first, -count, mode);
    }
    RequestLayout();
    return true;
}

// 0x941fb8
bool cGZWinGrid::DeleteRows(int32_t first, int32_t count, uint32_t mode)
{
    if (mode == kClearOnly) mode = kDeleteUp;
    else if (mode != kDeleteUp && mode != kInsertDown) mode = kClearOnlyToo;
    if (count < 0) return false;
    if (count == 0) return true;

    const int32_t last = first + count - 1;
    std::vector<ContentMatrix::Item> items(mContents.CountInRange(0, INT32_MAX, first, last));
    mContents.Collect(0, INT32_MAX, first, last, items.data());
    for (const ContentMatrix::Item &item : items) DeleteContent(item.entry, item.line, item.value, true);
    mContents.RemoveLines(first, count);

    if (mode == kClearOnlyToo) {
        SetRowAutoHeight(first, 1, LineFormat::kNoSize);
    } else {
        if (mode == kDeleteUp) SetRowAutoHeight(first, INT32_MAX, LineFormat::kNoSize);
        else SetRowAutoHeight(0, first + 1, LineFormat::kNoSize);
        ShiftCellsInColumns(first, -count, mode);
    }
    RequestLayout();
    return true;
}

namespace {

// `count` lines moved from `from` to `to`, in the order that reads each one before it is written over.
template <class MoveLine> void ForEachMove(int32_t from, int32_t to, int32_t count, MoveLine moveLine)
{
    if (from < to && to <= from + count - 1) {
        for (int32_t i = count - 1; i >= 0; --i) moveLine(from + i, to + i);
    } else {
        for (int32_t i = 0; i < count; ++i) moveLine(from + i, to + i);
    }
}

// What the user gave a column or a row, its data and its caption, moved or copied to another.
void MoveUserData(std::map<uint32_t, void *> &data, int32_t from, int32_t to, bool move)
{
    const auto held = data.find(from);
    if (held == data.end()) return;
    data[to] = held->second;
    if (move) data.erase(from);
}

void MoveCaption(std::map<uint32_t, cRZString> &captions, int32_t from, int32_t to, bool move)
{
    const cIGZString &text = captions[from];
    captions[to] = text;
    if (move) captions.erase(from);
}

} // namespace

// 0x941ac7
bool cGZWinGrid::MoveColumns(int32_t from, int32_t to, int32_t count, bool move)
{
    if (from == to) return true;
    ForEachMove(from, to, count, [&](int32_t source, int32_t target) {
        int32_t first, last;
        if (mContents.LineSpan(source, &first, &last)) {
            for (int32_t row = first; row <= last; ++row) {
                SetRowAutoHeight(row, 1, LineFormat::kNoSize);
                MoveCell(source, row, target, row, !move);
            }
        }
        MoveUserData(mColumnData, source, target, move);
        MoveCaption(mColumnCaptions, source, target, move);
    });
    mLayoutDirty = true;
    return true;
}

// 0x941c7c
bool cGZWinGrid::MoveRows(int32_t from, int32_t to, int32_t count, bool move)
{
    if (from == to) return true;
    ForEachMove(from, to, count, [&](int32_t source, int32_t target) {
        int32_t first, last;
        if (mContents.EntrySpan(source, &first, &last)) {
            for (int32_t column = first; column <= last; ++column) {
                SetColumnAutoWidth(column, 1, LineFormat::kNoSize);
                MoveCell(column, source, column, target, !move);
            }
        }
        MoveUserData(mRowData, source, target, move);
        MoveCaption(mRowCaptions, source, target, move);
    });
    mLayoutDirty = true;
    return true;
}

// ---- what a cell holds ----

// kAppend for both: a new last row of the last column with contents.
void cGZWinGrid::ResolveAppend(int32_t *column, int32_t *row)
{
    int32_t first, last;
    if (*column == kAppend) {
        if (*row == kAppend) {
            *column = mContents.MaxEntry(&last);
            if (*column == ContentMatrix::kNoIndex) *column = 0;
        } else {
            *column = mContents.EntrySpan(*row, &first, &last) ? last + 1 : 0;
        }
    }
    if (*row == kAppend) *row = mContents.LineSpan(*column, &first, &last) ? last + 1 : 0;
}

void cGZWinGrid::PutContent(int32_t column, int32_t row, uint32_t mode, uint32_t type, void *object, uint32_t flags)
{
    ShiftCells(column, row, 1, mode);
    auto *content = new CellContent(type, column, row, object, nullptr, nullptr);
    content->mFlags = flags;
    mContents.Set(column, row, &content, nullptr);
}

// 0x944fce
bool cGZWinGrid::GetCellText(int32_t column, int32_t row, cIGZString *out)
{
    const CellContent *const content = ContentAt(column, row);
    // DEVIATION(ub-fix): 0x944ff9, 0x945043: a content left without its text or its window (0x9419c9) is read all the same.
    if (content && content->mType == CellContent::kText && content->mText) {
        out->FromChar(content->mText->Data(), content->mText->Strlen());
        return true;
    }
    cIGZWin *window = nullptr;
    void *edit = nullptr;
    if (!GetCellWindow(column, row, &window) || !window || !window->QueryInterface(cIGZWinTextEdit::kIID, &edit)) return false;
    static_cast<cIGZWinTextEdit *>(edit)->GetText(*out);
    static_cast<cIGZWinTextEdit *>(edit)->Release();
    return true;
}

// The text in the edit window of the cell, which is made when there is none.
void cGZWinGrid::PutEditText(int32_t column, int32_t row, const char *text, uint32_t length)
{
    cIGZWin *held = nullptr;
    if (column != kAppend && row != kAppend && GetCellWindow(column, row, &held) && held) { // (0x947be5: null as well)
        void *edit = nullptr;
        if (held->QueryInterface(cIGZWinTextEdit::kIID, &edit)) {
            static_cast<cIGZWinTextEdit *>(edit)->SetTextRaw(text, length, false);
            static_cast<cIGZWinTextEdit *>(edit)->Release();
            return;
        }
        ClearCell(column, row);
    }

    cIGZWinTextEdit *const edit = cGZWinTextEdit::Create();
    edit->SetTextRaw(text, length, false);
    void *window = nullptr;
    if (!edit->QueryInterface(cIGZWin::kIid, &window)) return;
    SetCellWindow(column, row, static_cast<cIGZWin *>(window), true, true, kClearOnlyToo);
    static_cast<cIGZWin *>(window)->Release();
}

// 0x947b7b
bool cGZWinGrid::SetCellText(int32_t column, int32_t row, const char *text, uint32_t length, uint32_t mode, bool editable)
{
    if (editable) {
        PutEditText(column, row, text, length);
        return true;
    }
    cIGZWin *window = nullptr;
    if (column != kAppend && row != kAppend && GetCellWindow(column, row, &window) && window) ClearCell(column, row);

    ResolveAppend(&column, &row);
    if (!IsValidCell(column, row)) {
        ClearCell(column, row);
        return true;
    }
    if (text) {
        auto *const held = new cRZString(text, LengthOf(text, length));
        PutContent(column, row, mode ? mode : kClearOnlyToo, CellContent::kText, held, 0);
        RequestLayout();
    } else {
        ClearCell(column, row);
    }
    mLastSetCell = {column, row};
    return true;
}

// 0x944a24
bool cGZWinGrid::GetCellImage(int32_t column, int32_t row, cIGZLegacyImage **out)
{
    const CellContent *const content = ContentAt(column, row);
    if (!content || content->mType != CellContent::kImage) return false;
    *out = As<cIGZLegacyImage>(content->mImage);
    return true;
}

// 0x947381
bool cGZWinGrid::SetCellImage(int32_t column, int32_t row, cIGZLegacyImage *image, uint32_t mode)
{
    ResolveAppend(&column, &row);
    if (!IsValidCell(column, row)) {
        ClearCell(column, row);
        return false;
    }
    if (image) {
        image->AddRef();
        PutContent(column, row, mode ? mode : kClearOnlyToo, CellContent::kImage, image, 0);
        RequestLayout();
    } else {
        ClearCell(column, row);
    }
    mLastSetCell = {column, row};
    return true;
}

// 0x94513f
bool cGZWinGrid::GetCellWindow(int32_t column, int32_t row, cIGZWin **out)
{
    const CellContent *const content = ContentAt(column, row);
    if (!content || content->mType != CellContent::kWindow) return false;
    *out = content->mWindow;
    return true;
}

// 0x947e2d
bool cGZWinGrid::SetCellWindow(int32_t column, int32_t row, cIGZWin *window, bool fitWidth, bool fitHeight, uint32_t mode)
{
    if (FindCellWindow(window, 0, nullptr, nullptr)) return false;
    ResolveAppend(&column, &row);
    if (!IsValidCell(column, row)) {
        ClearCell(column, row);
        return false;
    }
    if (window) {
        window->AddRef();
        const uint32_t fit = (fitWidth ? CellContent::kFitWidth : 0) | (fitHeight ? CellContent::kFitHeight : 0);
        PutContent(column, row, mode ? mode : kClearOnlyToo, CellContent::kWindow, window, fit);
        AddChildWindow(column, row, window, fitWidth, fitHeight);
        window->Release();
        RequestLayout();
    } else {
        ClearCell(column, row);
    }
    mLastSetCell = {column, row};
    return true;
}

// 0x945f74
bool cGZWinGrid::FindCellWindow(const cIGZWin *window, uint32_t id, int32_t *column, int32_t *row)
{
    const auto it = std::find_if(mChildWindows.begin(), mChildWindows.end(), [&](const CellContent &child) {
        return window ? child.mWindow == window : child.mWindow->GetID() == id;
    });
    if (it == mChildWindows.end()) return false;
    if (column) *column = it->mColumn;
    if (row) *row = it->mRow;
    return true;
}

// 0x946cd4
void cGZWinGrid::FitColumnsToWindows(int32_t first, int32_t count)
{
    bool widened = false;
    for (int32_t column = first; column < first + count; ++column) {
        int32_t widest = LineFormat::kNoSize;
        const ContentMatrix::ColumnIterator end = mContents.ColumnEnd();
        for (ContentMatrix::ColumnIterator it = mContents.ColumnBegin(column); !(it == end); ++it) {
            const CellContent *const content = it.mEntry->mValue;
            if (content && content->mType == CellContent::kWindow && content->mWindow)
                widest = std::max(widest, content->mWindow->GetWidth());
        }
        if (widest == LineFormat::kNoSize) continue;
        LineFormat &format = FormatOf(mColumnFormats, column, 0);
        if (format.mAutoSize != LineFormat::kNoSize && format.mAutoSize >= widest) continue;
        format.mAutoSize = int16_t(widest);
        widened = true;
    }
    if (!widened) return;
    SetRowAutoHeight(0, INT32_MAX, LineFormat::kNoSize);
    RequestLayout();
}

// ---- user data ----

// 0x9476d4
bool cGZWinGrid::SetCellData(int32_t column, int32_t row, void *data)
{
    mUserDataMode = kPlainUserData;
    if (!IsValidCell(column, row)) return false;
    CellContent **held;
    if (mContents.Find(column, row, &held)) {
        if (!*held) return false;
        (*held)->mUserData = data;
    } else if (data) {
        auto *content = new CellContent;
        content->mUserData = data;
        mContents.Set(column, row, &content, nullptr);
    }
    return true;
}

// 0x944ade
void *cGZWinGrid::GetCellData(int32_t column, int32_t row)
{
    const CellContent *const content = ContentAt(column, row);
    return content ? content->mUserData : nullptr;
}

// 0x9480c5
bool cGZWinGrid::SetColumnData(int32_t column, void *data)
{
    mUserDataMode = kPlainUserData;
    if (!IsValidColumn(column)) return false;
    mColumnData[column] = data;
    return true;
}

// 0x9451e3
void *cGZWinGrid::GetColumnData(int32_t column) { return mColumnData[column]; }

// 0x948a08
bool cGZWinGrid::SetRowData(int32_t row, void *data)
{
    mUserDataMode = kPlainUserData;
    if (!IsValidRow(row)) return false;
    mRowData[row] = data;
    return true;
}

// 0x945805
void *cGZWinGrid::GetRowData(int32_t row) { return mRowData[row]; }

// 0x948722
void cGZWinGrid::SetGridData(void *data)
{
    mGridData = data;
    mUserDataMode = kPlainUserData;
}

// 0x9453f9
void *cGZWinGrid::GetGridData() { return mGridData; }

// 0x944b0f
bool cGZWinGrid::GetCellObject(int32_t column, int32_t row, uint32_t iid, void **out)
{
    auto *const object = static_cast<cIGZUnknown *>(GetCellData(column, row));
    mUserDataMode = kCountedUserData;
    return object && object->QueryInterface(iid, out);
}

// 0x947772
bool cGZWinGrid::SetCellObject(int32_t column, int32_t row, cIGZUnknown *object)
{
    mUserDataMode = kCountedUserData;
    if (!IsValidCell(column, row)) return false;
    if (object) object->AddRef();
    auto *const old = static_cast<cIGZUnknown *>(GetCellData(column, row));
    if (old) old->Release();
    // ORIGINAL-BUG: 0x9477cb: the cell gets the grid's object, not the one given (which stays counted).
    SetCellData(column, row, mGridData);
    mUserDataMode = kCountedUserData;
    return true;
}

// 0x945400
bool cGZWinGrid::GetGridObject(uint32_t iid, void **out)
{
    return mGridData && static_cast<cIGZUnknown *>(mGridData)->QueryInterface(iid, out);
}

// 0x948738
bool cGZWinGrid::SetGridObject(cIGZUnknown *object)
{
    mUserDataMode = kCountedUserData;
    auto *held = static_cast<cIGZUnknown *>(mGridData);
    Replace(held, object);
    mGridData = held;
    return true;
}

// ---- sorting ----

// 0x941e31: texts in order, their case ignored; anything else is equal.
int __cdecl cGZWinGrid::CompareTexts(const CellContent *a, const CellContent *b)
{
    if (a->mType != b->mType || !a->mObject || !b->mObject || a->mType != CellContent::kText) return 0;
    return _stricmp(a->mText->Data(), b->mText->Data());
}

namespace {

// The lines of a sorted column's (row's) contents in their new order: a line goes to its place in it, and a line without a
// content there behind them all.
class LineOrder {
public:
    // DEVIATION(ub-fix): 0x940fa3, asked by 0x94934c and 0x949703 for line numbers, takes them for indices of the contents:
    // with a gap in the lines it reads other contents, or past the end. Here the indices are sorted. Without a gap from line
    // 0 on both are the same.
    LineOrder(const std::vector<wingrid::CellContent *> &contents, int32_t wingrid::CellContent::*line,
              const wingrid::ContentOrder &order)
        : mNext(int32_t(contents.size()))
    {
        std::vector<int32_t> indices(contents.size());
        std::iota(indices.begin(), indices.end(), 0);
        std::stable_sort(indices.begin(), indices.end(), order);
        for (const int32_t index : indices) mLines.push_back(contents[index]->*line);
    }

    // `next` is the first free line behind them.
    int32_t PlaceOf(int32_t line, int32_t *next) const
    {
        const auto it = std::find(mLines.begin(), mLines.end(), line);
        return it != mLines.end() ? int32_t(it - mLines.begin()) : (*next)++;
    }
    int32_t FirstFree() const { return mNext; }

private:
    std::vector<int32_t> mLines;
    int32_t mNext;
};

} // namespace

std::vector<cGZWinGrid::CellContent *> cGZWinGrid::ContentsAlong(int32_t index, bool alongRow)
{
    std::vector<CellContent *> contents;
    const auto add = [&](CellContent *content) {
        if (content) contents.push_back(content);
    };
    if (alongRow) {
        const ContentMatrix::LineIterator end = mContents.LineEnd(index);
        for (ContentMatrix::LineIterator it = mContents.LineBegin(index); !(it == end); ++it.mEntry)
            add(it.mEntry->second.mValue);
    } else {
        const ContentMatrix::ColumnIterator end = mContents.ColumnEnd();
        for (ContentMatrix::ColumnIterator it = mContents.ColumnBegin(index); !(it == end); ++it) add(it.mEntry->mValue);
    }
    return contents;
}

void cGZWinGrid::SortLines(int32_t key, bool alongRow, int32_t order, bool whole, CompareContents compare)
{
    cGZRect before = {};
    GetCellBounds(&before);

    // Sorting rows by a column renumbers the rows; sorting columns by a row, the columns.
    int32_t CellContent::*const line = alongRow ? &CellContent::mColumn : &CellContent::mRow;
    int32_t CellIndex::*const selectedLine = alongRow ? &CellIndex::column : &CellIndex::row;
    int32_t CellIndex::*const selectedAcross = alongRow ? &CellIndex::row : &CellIndex::column;

    const std::vector<CellContent *> sorted = ContentsAlong(key, alongRow);
    const LineOrder places(sorted, line, {compare ? compare : &CompareTexts, &sorted, order == 0});

    const int32_t first = !whole ? key : alongRow ? before.top : before.left;
    const int32_t last = !whole ? key : alongRow ? before.bottom : before.right;
    for (int32_t across = first; across <= last; ++across) {
        const std::vector<CellContent *> contents = ContentsAlong(across, alongRow);
        for (const CellContent *content : contents) mContents.Remove(content->mColumn, content->mRow, nullptr);
        int32_t next = places.FirstFree();
        for (CellContent *content : contents) {
            content->*line = places.PlaceOf(content->*line, &next);
            mContents.Set(content->mColumn, content->mRow, &content, nullptr);
        }
    }

    int32_t next = places.FirstFree();
    std::list<CellIndex> selection;
    for (CellIndex cell : mSelection) {
        // ORIGINAL-BUG: 0x9499bf: sorted columns look the selection's row up as well, and select the column of that place.
        if (cell.*selectedAcross == key || whole) cell.*selectedLine = places.PlaceOf(cell.row, &next);
        selection.push_back(cell);
    }
    mSelection = selection;

    cGZRect after;
    GetCellBounds(&after);
    wingrid::UniteRects(&before, before, after);
    SetRowAutoHeight(before.top, before.bottom - before.top + 1, LineFormat::kNoSize);
    RequestLayout();
}

// 0x94934c
void cGZWinGrid::SortRows(int32_t column, int32_t order, bool wholeRows, CompareContents compare)
{
    SortLines(column, false, order, wholeRows, compare);
}

// 0x949703
void cGZWinGrid::SortColumns(int32_t row, int32_t order, bool wholeColumns, CompareContents compare)
{
    SortLines(row, true, order, wholeColumns, compare);
}

// ---- the rest ----

// 0x942dbe
bool cGZWinGrid::FindText(const char *text, uint32_t length, int32_t firstColumn, int32_t columnCount, int32_t firstRow,
                          int32_t rowCount, int32_t *column, int32_t *row, bool whole)
{
    if (!text) return false;
    length = LengthOf(text, length);
    const auto isIn = [](int32_t line, int32_t first, int32_t count) {
        return line >= first && (count == kAppend || line < first + count);
    };
    // DEVIATION(ub-fix): 0x942e09: the original only knows the end of an empty table, and reads on behind the last content
    // when none has the text.
    for (ContentMatrix::CellIterator it = mContents.CellBegin(); it.mLine != mContents.mLines.end(); ++it) {
        const CellContent *const content = it.mEntry->second.mValue;
        if (!content || content->mType != CellContent::kText || !content->mText) continue;
        if (!isIn(content->mColumn, firstColumn, columnCount) || !isIn(content->mRow, firstRow, rowCount)) continue;
        const std::string &held = content->mText->mString;
        if ((whole && held.size() != length) || held.find(text, 0, length) >= held.size()) continue;
        *column = content->mColumn;
        *row = content->mRow;
        return true;
    }
    return false;
}

// 0x9489d9
bool cGZWinGrid::SetDrawHook(cIGZMessageTarget *hook)
{
    Replace(mDrawHook, hook);
    return true;
}

// 0x94494b
bool cGZWinGrid::GetDrawTarget(cIGZBuffer **buffer, cGZRect *area)
{
    *buffer = mTargetBuffer;
    *area = {mLocalArea[0], mLocalArea[1], mLocalArea[2], mLocalArea[3]};
    return true;
}

namespace {

void SetScrollImage(cIGZLegacyImage *&held, cIGZLegacyImage *image, const cGZRect &rect, cIGZWinScrollbar *scrollbar)
{
    Replace(held, image);
    if (image && scrollbar) scrollbar->SetImage(wingrid::IsRectEmpty(rect) ? image->GetRect() : &rect.left, image, 0);
}

} // namespace

// 0x948b6c
bool cGZWinGrid::SetVerticalScrollImage(cIGZLegacyImage *image, uint32_t)
{
    SetScrollImage(mVerticalScrollImage, image, mVerticalScrollImageRect, mVerticalScrollbar);
    return true;
}

// 0x948afc
bool cGZWinGrid::SetHorizontalScrollImage(cIGZLegacyImage *image, uint32_t)
{
    SetScrollImage(mHorizontalScrollImage, image, mHorizontalScrollImageRect, mHorizontalScrollbar);
    return true;
}

// 0x949236
bool cGZWinGrid::SetEventSound(int32_t event, uint32_t soundId)
{
    if (event >= int32_t(std::size(mSounds))) return false;
    mSounds[event] = soundId;
    return true;
}

// 0x945520
bool cGZWinGrid::GetContents(wingrid::ContentMatrix **out)
{
    *out = &mContents;
    return true;
}

// 0x9448da
bool cGZWinGrid::PlayEventSound(uint32_t event)
{
    if (!mSounds[event]) return false;
    auto *const sounds = static_cast<cIGZSndSys *>(GetCachedSoundProbe());
    if (!sounds) return false;
    void *created = nullptr;
    const bool made = sounds->CreateEvent(kEventSoundType, kEventSoundIid, &created, mSounds[event], 0, 0, 0);
    auto *const sound = static_cast<cIGZUnknown *>(created);
    const bool played = made && sound && sounds->QueueEvent(sound);
    if (sound) sound->Release();
    return played;
}

// ---- hook entry point ----

cGZWinGrid *__fastcall cGZWinGridAdapters::Construct(void *memory, void *, uint32_t flags)
{
    return ::new (memory) cGZWinGrid(flags);
}
