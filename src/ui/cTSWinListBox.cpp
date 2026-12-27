#include "ui/cTSWinListBox.h"

#include <algorithm>
#include <cstring>

#include "gz/GZCOM.h"
#include "gz/cGZSndSys.h"
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZFont.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZString.h"
#include "gz/WrapInt.h"
#include "misc/UtilitiesE.h"
#include "rz/MiscHelpersB.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZString.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cWinListBoxRow.h"

namespace {

ifaces::cIGZWin *AsWinIface(cIGZWin *win) { return reinterpret_cast<ifaces::cIGZWin *>(win); }
cIGZWin *AsGZWin(ifaces::cIGZWin *win) { return reinterpret_cast<cIGZWin *>(win); }

} // namespace

#pragma comment(linker, "/alternatename:_ts2_cTSWinListBox_face_vftable=??_7cTSWinListBox@@6BcITSWinListBox@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinListBox_vftable=??_7cTSWinListBox@@6BcGZWin@@@")

// ---------------------------------------------------------------------------------------------------------
// cWinListBoxRow::Cell constructors (0xb67280, 0xb67150)

// 0xb67280
cWinListBoxRow::Cell::Cell()
    : mText(),
      mUnidentified20(),
      mImage(nullptr),
      // DEVIATION(init): 0xb67280 leaves mUnidentified44, mFourStateImage, mFont, mColumnWidth, and mAlignment
      // uninitialised (every caller immediately overwrites them); zero-initialised here to avoid UB.
      mUnidentified44(0),
      mFourStateImage(false),
      mFont(nullptr),
      mColumnWidth(0),
      mTextColors{0xff000000u, 0xff000000u, 0xff000000u, 0xff000000u},
      mAlignment(0)
{
}

// 0xb67150
cWinListBoxRow::Cell::Cell(const Cell &other)
    : mText(other.mText),
      mUnidentified20(other.mUnidentified20),
      mImage(other.mImage),
      mUnidentified44(other.mUnidentified44),
      mFourStateImage(other.mFourStateImage),
      mFont(other.mFont),
      mColumnWidth(other.mColumnWidth),
      mTextColors{other.mTextColors[0], other.mTextColors[1], other.mTextColors[2], other.mTextColors[3]},
      mAlignment(other.mAlignment)
{
    if (mImage != nullptr) {
        mImage->AddRef();
    }
}

// ---------------------------------------------------------------------------------------------------------
// cWinListBoxRow cell/row helpers called by cTSWinListBox

// 0xb687f0
cRZString __stdcall cWinListBoxRow::ClipCellText(cIGZFont *font, const cRZString &text, uint32_t maxWidth)
{
    cRZString result(text);
    if (font == nullptr) {
        return result;
    }
    if (maxWidth == 0) {
        result.mString.clear();
        return result;
    }

    cRZString fallbackEllipsis("...");
    const cIGZString *ellipsis = &fallbackEllipsis;
    if (GetCachedServiceObjectB() != nullptr) {
        auto *const ctrlMgr = static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB());
        ellipsis = reinterpret_cast<const cIGZString *>(ctrlMgr->GetUnidentified8C(cTSWinListBox::kEllipsisStringId));
    }

    cGZRect measured{0, 0, 0, 0};
    const int32_t lineHeight = font->GetLineSpacing();
    if (!font->FitRect(result.ToChar(), result.Strlen(), &measured, 0, static_cast<int32_t>(maxWidth), lineHeight)) {
        const cGZRect clipRect{0, 0, static_cast<int32_t>(maxWidth), lineHeight};
        font->ClipText(&result, ellipsis, &clipRect, false);
    }
    return result;
}

// 0xb67b60
bool cWinListBoxRow::AddTextCell(const cIGZString *text, uint32_t cellData, cIGZFont *font, uint32_t alignment,
                                 uint32_t colWidth, const uint32_t *textColors)
{
    if (mCellsWidth + colWidth > static_cast<uint32_t>(GetWidth())) {
        return false;
    }

    Cell cell;
    cell.mUnidentified20 = *text;
    const uint32_t len = text->Strlen();
    const char *const data = text->Data();
    const cRZString raw(data, len);
    const cRZString clipped = ClipCellText(font, raw, colWidth);
    cell.mText.mString = clipped.mString;
    cell.mUnidentified44 = cellData;
    cell.mFont = font;
    cell.mAlignment = alignment;
    cell.mColumnWidth = colWidth;
    for (int i = 0; i < 4; ++i) {
        cell.mTextColors[i] = textColors[i];
    }
    cell.mFourStateImage = false;
    mCells.push_back(cell);
    mCellsWidth += colWidth;
    return true;
}

// 0xb67d20
bool cWinListBoxRow::AddImageCell(cIGZBuffer *image, uint32_t cellData, uint32_t alignment, uint32_t colWidth,
                                  bool fourStateImage)
{
    if (mCellsWidth + colWidth > static_cast<uint32_t>(GetWidth())) {
        return false;
    }

    Cell cell;
    cell.mText.mString.clear();
    cell.mUnidentified44 = cellData;
    cell.mFont = nullptr;
    if (image != nullptr) {
        image->AddRef();
        cell.mImage = image;
    }
    cell.mColumnWidth = colWidth;
    cell.mAlignment = alignment;
    cell.mFourStateImage = fourStateImage;
    mCells.push_back(cell);
    mCellsWidth += colWidth;
    return true;
}

// 0xb693b0
uint32_t cWinListBoxRow::GetCellCount() const
{
    return static_cast<uint32_t>(mCells.size());
}

// 0xb69640
bool cWinListBoxRow::GetCellText(uint32_t column, cIGZString *outText) const
{
    if (column >= mCells.size()) {
        return false;
    }
    *outText = mCells[column].mUnidentified20;
    return true;
}

// 0xb69490
bool cWinListBoxRow::GetCellImage(uint32_t column, cIGZBuffer **outImage) const
{
    if (column >= mCells.size()) {
        return false;
    }
    *outImage = mCells[column].mImage;
    return true;
}

// 0xb69690
bool cWinListBoxRow::GetCellData(uint32_t column, uint32_t *outData) const
{
    if (column >= mCells.size()) {
        return false;
    }
    *outData = mCells[column].mUnidentified44;
    return true;
}

// 0xb6a620
bool cWinListBoxRow::SetCellText(uint32_t column, const cIGZString *text)
{
    if (column >= mCells.size()) {
        return false;
    }
    Cell &cell = mCells[column];
    cell.mUnidentified20 = *text;
    const uint32_t len = text->Strlen();
    const char *const data = text->Data();
    const cRZString raw(data, len);
    const cRZString clipped = ClipCellText(cell.mFont, raw, cell.mColumnWidth);
    cell.mText.mString = clipped.mString;
    return true;
}

// 0xb6a2c0
bool cWinListBoxRow::SetCellImage(uint32_t column, cIGZBuffer *image)
{
    if (column >= mCells.size()) {
        return false;
    }
    Cell &cell = mCells[column];
    if (image != cell.mImage) {
        cIGZBuffer *const old = cell.mImage;
        if (image != nullptr) {
            image->AddRef();
        }
        cell.mImage = image;
        if (old != nullptr) {
            old->Release();
        }
    }
    return true;
}

// 0xb6a810
bool cWinListBoxRow::SetCellData(uint32_t column, uint32_t data)
{
    if (column >= mCells.size()) {
        return false;
    }
    mCells[column].mUnidentified44 = data;
    return true;
}

// 0xb69c10
bool cWinListBoxRow::SetColumnWidth(uint32_t column, uint32_t width)
{
    if (column >= mCells.size()) {
        return false;
    }
    Cell &cell = mCells[column];
    cell.mColumnWidth = width;
    if (cell.mFont != nullptr) {
        const cRZString clipped = ClipCellText(cell.mFont, cell.mUnidentified20, width);
        cell.mText.mString = clipped.mString;
    }
    return true;
}

// 0xb6a3c0
void cWinListBoxRow::SetSelected(bool selected)
{
    mSelected = selected;
    SetNeedsRedraw();
}

// 0xb69580
bool cWinListBoxRow::IsSelected() const
{
    return mSelected;
}

// 0xb6a2a0
void cWinListBoxRow::SetEnabled(bool enabled)
{
    mDisabled = !enabled;
    SetNeedsRedraw();
}

// 0xb69f70
void cWinListBoxRow::SetTextColors(const uint32_t *colors)
{
    for (Cell &cell : mCells) {
        for (int i = 0; i < 4; ++i) {
            cell.mTextColors[i] = colors[i];
        }
    }
}

// 0xb6a400
void cWinListBoxRow::SetSelectedBgColor(uint32_t color, bool enabled)
{
    mDrawSelectedBg = enabled;
    if (enabled) {
        SetBackgroundColor(static_cast<uint8_t>((color >> 16) & 0xffu), static_cast<uint8_t>((color >> 8) & 0xffu),
                           static_cast<uint8_t>(color & 0xffu));
    }
}

// 0xb69ed0
void cWinListBoxRow::SetHoverBgColor(uint32_t color, bool enabled)
{
    mDrawHoveredBg = enabled;
    if (enabled) {
        mHoverBgColor = color;
    }
}

// 0xb69f10
void cWinListBoxRow::SetNormalBgColor(uint32_t color, bool enabled)
{
    mDrawNormalBg = enabled;
    if (enabled) {
        mNormalBgColor = color;
    }
}

// 0xb69e90
void cWinListBoxRow::SetDisabledBgColor(uint32_t color, bool enabled)
{
    mDrawDisabledBg = enabled;
    if (enabled) {
        mDisabledBgColor = color;
    }
}

// ---------------------------------------------------------------------------------------------------------
// cTSWinListBox::RowComparator (0xb67770)

// 0xb67770
bool cTSWinListBox::RowComparator::operator()(const cRZAutoRefCount<cWinListBoxRow> &aRef,
                                              const cRZAutoRefCount<cWinListBoxRow> &bRef) const
{
    cWinListBoxRow *const a = aRef.Get();
    cWinListBoxRow *const b = bRef.Get();
    if (a == nullptr || b == nullptr) {
        return false;
    }

    for (const SortCriterion &criterion : mCriteria) {
        if (criterion.mCompare != nullptr) {
            uint32_t dataA = 0;
            uint32_t dataB = 0;
            if (a->GetCellData(criterion.mColumn, &dataA) && b->GetCellData(criterion.mColumn, &dataB)) {
                const int8_t cmp =
                    criterion.mCompare(dataA, dataB, a->GetRowKey(), b->GetRowKey(), criterion.mAscending);
                if (cmp < 0) {
                    return true;
                }
                if (cmp > 0) {
                    return false;
                }
            }
        } else {
            cRZString textA;
            cRZString textB;
            if (a->GetCellText(criterion.mColumn, &textA) && b->GetCellText(criterion.mColumn, &textB) &&
                textA.Strlen() != 0 && textB.Strlen() != 0) {
                const int cmp = _stricmp(textA.ToChar(), textB.ToChar());
                if (cmp != 0) {
                    return criterion.mAscending ? (cmp < 0) : (cmp > 0);
                }
            }
        }
    }
    return false;
}

// ---------------------------------------------------------------------------------------------------------
// cTSWinListBox lifecycle & COM (0xb689b0, 0xb66da0, 0xb67420, 0xb67a60, 0xb697c0)

// 0xb689b0
cITSWinListBox *__cdecl cTSWinListBox::Create()
{
    return new cTSWinListBox();
}

// 0xb66da0
cTSWinListBox::cTSWinListBox()
    : mRows(),
      mColumns(),
      mScrollbar(),
      mScrollbarContainerImage(),
      mScrollbarArrowsImage(),
      mScrollbarThumbImage(),
      mScrollbarPadding(0),
      mVisibleRowCount(1),
      mTopRow(0),
      mRowHeight(0),
      mMultiSelect(false),
      mMaxSelections(0xffffffffu),
      mSelectedRows(),
      mMultiSelectRequiresModifier(true),
      mEnableAutoScrollbar(true),
      mAlwaysShowScrollbar(false),
      mTransparentBg(false),
      // DEVIATION(init): 0xb66da0 leaves mDefaultFont (+0x14c) uninitialised when cIGZWinCtrlMgr is unavailable;
      // zero-initialised here so callers never dereference garbage.
      mDefaultFont(nullptr),
      mBackgroundImage(),
      mBackgroundImageTiled(false),
      mHorizontalMargin(0),
      mVerticalMargin(0),
      mUseSelectedBgColor(false),
      mSelectedBgColor(0xff000000u),
      mUseHoverBgColor(false),
      mUseNormalBgColor(false),
      mUseDisabledBgColor(false),
      mHoverBgColor(0xff000000u),
      mDisabledBgColor(0xff000000u),
      mNormalBgColor(0xff000000u),
      mDefaultTextColors{0xfff7e891u, 0xfffac88cu, 0xffffffffu, 0xff818181u},
      mLayoutDirty(false),
      mSortCriteria(),
      mSortDirty(false),
      mKeyToRowIndex()
{
    ScopedRef winCtrlMgr{};
    if (cIGZFrameWork *const framework = RZFramework()) {
        framework->GetSystemService(cGZWinCtrlMgr::kServiceId, cIGZWinCtrlMgr::kIid, &winCtrlMgr.mObject);
    }
    if (winCtrlMgr.mObject != nullptr) {
        auto *const ctrlMgr = static_cast<cIGZWinCtrlMgr *>(winCtrlMgr.mObject);
        mDefaultFont = static_cast<cIGZFont *>(ctrlMgr->GetFont(kDefaultFontId));
    }
    winCtrlMgr.ReleaseObject();
}

// 0xb67420 (deleting: 0xb67a60, +4 thunk 0xb67a4e)
cTSWinListBox::~cTSWinListBox() noexcept = default;

// 0xb697c0 (+4 thunk 0xb697f5)
bool cTSWinListBox::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) {
        return false;
    }
    if (riid == cITSWinListBox::kIid) {
        *ppv = static_cast<cITSWinListBox *>(this);
        AddRef();
        return true;
    }
    return cGZWin::QueryInterface(riid, ppv);
}

// ---------------------------------------------------------------------------------------------------------
// cITSWinListBox slots (+0 face)

// 0xb6a9e0 (slot 4)
bool cTSWinListBox::SetVisibleRowCount(uint32_t count)
{
    mVisibleRowCount = count;
    UpdateWindowHeight();
    return true;
}

// 0xb6a3b0 (slot 5)
bool cTSWinListBox::SetRowHeight(uint32_t height)
{
    mRowHeight = height;
    return true;
}

// 0xb6a160 (slot 6)
bool cTSWinListBox::SetFont(cIGZFont *font)
{
    mDefaultFont = font;
    mRowHeight = (font != nullptr) ? static_cast<uint32_t>(font->GetLineSpacing()) : 0u;
    return true;
}

// 0xb6a800 (slot 7)
bool cTSWinListBox::SetTransparentBackground(bool transparent)
{
    mTransparentBg = transparent;
    return true;
}

// 0xb69f30 (slot 8)
void cTSWinListBox::SetBackgroundImage(cIGZBuffer *image, bool tiled)
{
    mBackgroundImage.Assign(image);
    mBackgroundImageTiled = tiled;
}

// 0xb6a740 (slot 9)
void cTSWinListBox::SetHorizontalMargin(int32_t margin)
{
    if (mHorizontalMargin != margin) {
        mHorizontalMargin = margin;
        UpdateWindowHeight();
        if (IsActivated()) {
            Invalidate();
        }
    }
}

// 0xb6a780 (slot 10)
void cTSWinListBox::SetVerticalMargin(int32_t margin)
{
    if (mVerticalMargin != margin) {
        mVerticalMargin = margin;
        if (IsActivated()) {
            Invalidate();
        }
    }
}

// 0xb67ac0 (slot 13)
bool cTSWinListBox::AddColumn(uint32_t width)
{
    uint32_t totalWidth = width + static_cast<uint32_t>(mHorizontalMargin * 2);
    for (const ColumnInfo &col : mColumns) {
        totalWidth += col.mWidth;
    }
    if (totalWidth > static_cast<uint32_t>(GetWidth())) {
        return false;
    }
    mColumns.push_back(ColumnInfo{width, 0u});
    return true;
}

// 0xb69370 (slot 14)
uint32_t cTSWinListBox::GetColumnCount()
{
    return static_cast<uint32_t>(mColumns.size());
}

// 0xb69840 (slot 15)
void cTSWinListBox::ClearColumns()
{
    mColumns.clear();
}

// 0xb6a040 (slot 16)
bool cTSWinListBox::SetColumnWidth(uint32_t column, uint32_t width)
{
    if (column >= mColumns.size()) {
        return false;
    }
    uint32_t totalWidth = width;
    for (uint32_t i = 0; i < mColumns.size(); ++i) {
        if (i != column) {
            totalWidth += mColumns[i].mWidth;
        }
    }
    const uint32_t available = static_cast<uint32_t>(GetWidth() - mHorizontalMargin * 2);
    if (totalWidth > available) {
        return false;
    }
    mColumns[column].mWidth = width;
    for (uint32_t i = 0; i < mRows.size(); ++i) {
        cRZAutoRefCount<cWinListBoxRow> row = mRows[i];
        if (row) {
            row->SetColumnWidth(column, width);
        }
    }
    return true;
}

// 0xb69380 (slot 17)
uint32_t cTSWinListBox::GetColumnWidth(uint32_t column)
{
    if (column >= mColumns.size()) {
        return 0u;
    }
    return mColumns[column].mWidth;
}

// 0xb6a010 (slot 18)
bool cTSWinListBox::SetColumnAlignment(uint32_t column, uint32_t alignment)
{
    if (column >= mColumns.size()) {
        return false;
    }
    mColumns[column].mAlignment = alignment;
    return true;
}

// 0xb69530 (slot 19)
uint32_t cTSWinListBox::GetRowCount()
{
    return static_cast<uint32_t>(mRows.size());
}

// 0xb680f0 (slot 20)
bool cTSWinListBox::AddImageRow(cIGZBuffer *image, uint32_t cellData, uint32_t rowKey, bool fourStateImage)
{
    if (mColumns.empty()) {
        return false;
    }

    cRZAutoRefCount<cWinListBoxRow> row(new cWinListBoxRow(rowKey));

    int32_t rowWidth = GetWidth() - mHorizontalMargin * 2;
    if (mScrollbar) {
        rowWidth -= mScrollbar->GetWindow()->GetWidth() + mScrollbarPadding;
    }
    row->SetWidth(rowWidth);
    row->SetHeight(static_cast<int32_t>(mRowHeight));
    row->SetID(static_cast<uint32_t>(mRows.size()));

    if (InsertChild(AsWinIface(row.Get()))) {
        if (row->AddImageCell(image, cellData, mColumns[0].mAlignment, mColumns[0].mWidth, fourStateImage)) {
            if (mUseSelectedBgColor) {
                row->SetSelectedBgColor(mSelectedBgColor, true);
            }
            if (mUseHoverBgColor) {
                row->SetHoverBgColor(mHoverBgColor, true);
            }
            if (mUseDisabledBgColor) {
                row->SetDisabledBgColor(mDisabledBgColor, true);
            }
            if (mUseNormalBgColor) {
                row->SetNormalBgColor(mNormalBgColor, true);
            }
            mRows.push_back(row);
            if (rowKey != 0) {
                mKeyToRowIndex[rowKey] = static_cast<uint32_t>(mRows.size() - 1);
            }
            UpdateScrollbar();
            mSortDirty = true;
            mLayoutDirty = true;
            Invalidate();
            return true;
        }
    }
    return false;
}

// 0xb67ea0 (slot 21)
bool cTSWinListBox::AddTextRowWithColors(const cIGZString *text, const uint32_t *textColors, cIGZFont *font,
                                         uint32_t cellData, uint32_t rowKey)
{
    if (mColumns.empty()) {
        return false;
    }

    cRZAutoRefCount<cWinListBoxRow> row(new cWinListBoxRow(rowKey));

    int32_t rowWidth = GetWidth() - mHorizontalMargin * 2;
    if (mScrollbar) {
        rowWidth -= mScrollbar->GetWindow()->GetWidth() + mScrollbarPadding;
    }
    row->SetWidth(rowWidth);
    row->SetHeight(static_cast<int32_t>(mRowHeight));
    if (font == nullptr) {
        font = mDefaultFont;
    }
    row->SetID(static_cast<uint32_t>(mRows.size()));

    if (InsertChild(AsWinIface(row.Get()))) {
        if (row->AddTextCell(text, cellData, font, mColumns[0].mAlignment, mColumns[0].mWidth, textColors)) {
            if (mUseSelectedBgColor) {
                row->SetSelectedBgColor(mSelectedBgColor, true);
            }
            if (mUseHoverBgColor) {
                row->SetHoverBgColor(mHoverBgColor, true);
            }
            if (mUseDisabledBgColor) {
                row->SetDisabledBgColor(mDisabledBgColor, true);
            }
            if (mUseNormalBgColor) {
                row->SetNormalBgColor(mNormalBgColor, true);
            }
            mRows.push_back(row);
            if (rowKey != 0) {
                mKeyToRowIndex[rowKey] = static_cast<uint32_t>(mRows.size() - 1);
            }
            UpdateScrollbar();
            mSortDirty = true;
            mLayoutDirty = true;
            Invalidate();
            return true;
        }
    }
    return false;
}

// 0xb67e70 (slot 22)
bool cTSWinListBox::AddTextRow(const cIGZString *text, cIGZFont *font, uint32_t cellData, uint32_t rowKey)
{
    return AddTextRowWithColors(text, mDefaultTextColors, font, cellData, rowKey);
}

// 0xb68480 (slot 23)
bool cTSWinListBox::AddImageCell(uint32_t rowIndex, cIGZBuffer *image, uint32_t cellData, bool fourStateImage)
{
    if (rowIndex >= mRows.size()) {
        return false;
    }
    cRZAutoRefCount<cWinListBoxRow> row = mRows[rowIndex];
    if (row) {
        const uint32_t colIndex = row->GetCellCount();
        if (colIndex != mColumns.size()) {
            if (row->AddImageCell(image, cellData, mColumns[colIndex].mAlignment, mColumns[colIndex].mWidth,
                                  fourStateImage)) {
                row = nullptr;
                mSortDirty = true;
                Invalidate();
                return true;
            }
        }
    }
    return false;
}

// 0xb68360 (slot 24)
bool cTSWinListBox::AddTextCellWithColors(uint32_t rowIndex, const cIGZString *text, const uint32_t *textColors,
                                          cIGZFont *font, uint32_t cellData)
{
    if (rowIndex >= mRows.size()) {
        return false;
    }
    cRZAutoRefCount<cWinListBoxRow> row = mRows[rowIndex];
    if (row) {
        const uint32_t colIndex = row->GetCellCount();
        if (colIndex != mColumns.size()) {
            if (font == nullptr) {
                font = mDefaultFont;
            }
            if (row->AddTextCell(text, cellData, font, mColumns[colIndex].mAlignment, mColumns[colIndex].mWidth,
                                 textColors)) {
                row = nullptr;
                mSortDirty = true;
                Invalidate();
                return true;
            }
        }
    }
    return false;
}

// 0xb68330 (slot 25)
bool cTSWinListBox::AddTextCell(uint32_t rowIndex, const cIGZString *text, cIGZFont *font, uint32_t cellData)
{
    return AddTextCellWithColors(rowIndex, text, mDefaultTextColors, font, cellData);
}

// 0xb69860 (slot 26)
bool cTSWinListBox::ClearRows(bool sendSelectionMessage)
{
    SelectRow(-1, false, sendSelectionMessage, false);
    mTopRow = 0;
    for (uint32_t i = 0; i < mRows.size(); ++i) {
        cRZAutoRefCount<cWinListBoxRow> row = mRows[i];
        if (row) {
            DestroyWindow(AsWinIface(row.Get()));
        }
    }
    mRows.clear();
    mKeyToRowIndex.clear();
    if (mScrollbar) {
        mScrollbar->SetMinValue(0, true);
        mScrollbar->SetMaxValue(0, true);
        mScrollbar->SetValue(0, false);
    }
    UpdateScrollbar();
    Invalidate();
    return true;
}

// 0xb699b0 (slot 27)
bool cTSWinListBox::RemoveRow(uint32_t rowIndex)
{
    if (rowIndex >= mRows.size()) {
        return false;
    }
    SelectRow(static_cast<int32_t>(rowIndex), false, true, false);
    cRZAutoRefCount<cWinListBoxRow> row = mRows[rowIndex];
    if (!row) {
        return false;
    }
    mRows.erase(mRows.begin() + static_cast<std::ptrdiff_t>(rowIndex));
    // ORIGINAL-BUG: 0xb699b0 erases the removed row's key from mKeyToRowIndex but does not decrement stored indices
    // of subsequent rows until the next SortRows().
    mKeyToRowIndex.erase(row->GetRowKey());
    DestroyWindow(AsWinIface(row.Get()));
    for (uint32_t i = rowIndex; i < mRows.size(); ++i) {
        cRZAutoRefCount<cWinListBoxRow> shifted = mRows[i];
        if (shifted) {
            shifted->SetID(i);
        }
    }
    const uint32_t count = static_cast<uint32_t>(mRows.size());
    if (count > mVisibleRowCount && mTopRow >= count - mVisibleRowCount) {
        --mTopRow;
    }
    if (count <= mVisibleRowCount) {
        mTopRow = 0;
    }
    UpdateScrollbar();
    mLayoutDirty = true;
    Invalidate();
    return true;
}

// 0xb6a380 (slot 28)
bool cTSWinListBox::SetRowEnabled(uint32_t rowIndex, bool enabled)
{
    if (rowIndex >= mRows.size()) {
        return false;
    }
    mRows[rowIndex]->SetEnabled(enabled);
    return true;
}

// 0xb6a350 (slot 29)
bool cTSWinListBox::SetRowTextColors(uint32_t rowIndex, const uint32_t *colors)
{
    if (rowIndex >= mRows.size()) {
        return false;
    }
    mRows[rowIndex]->SetTextColors(colors);
    return true;
}

// 0xb69540 (slot 30)
bool cTSWinListBox::GetRowKey(uint32_t rowIndex, uint32_t *outKey)
{
    if (rowIndex >= mRows.size()) {
        return false;
    }
    *outKey = mRows[rowIndex]->GetRowKey();
    return true;
}

// 0xb694e0 (slot 31)
bool cTSWinListBox::FindRowByKey(uint32_t rowKey, uint32_t *outRowIndex)
{
    const auto it = mKeyToRowIndex.find(rowKey);
    if (it == mKeyToRowIndex.end()) {
        return false;
    }
    *outRowIndex = it->second;
    return true;
}

// 0xb69410 (slot 32)
bool cTSWinListBox::GetCellText(uint32_t rowIndex, uint32_t column, cIGZString *outText)
{
    if (rowIndex >= mRows.size()) {
        return false;
    }
    return mRows[rowIndex]->GetCellText(column, outText);
}

// 0xb693d0 (slot 33)
bool cTSWinListBox::GetCellImage(uint32_t rowIndex, uint32_t column, cIGZBuffer **outImage)
{
    if (rowIndex >= mRows.size()) {
        return false;
    }
    return mRows[rowIndex]->GetCellImage(column, outImage);
}

// 0xb69450 (slot 34)
bool cTSWinListBox::GetCellData(uint32_t rowIndex, uint32_t column, uint32_t *outData)
{
    if (rowIndex >= mRows.size()) {
        return false;
    }
    return mRows[rowIndex]->GetCellData(column, outData);
}

// 0xb6a200 (slot 35)
bool cTSWinListBox::SetCellText(uint32_t rowIndex, uint32_t column, const cIGZString *text)
{
    if (rowIndex >= mRows.size()) {
        return false;
    }
    if (mRows[rowIndex]->SetCellText(column, text)) {
        mSortDirty = true;
        return true;
    }
    return false;
}

// 0xb6a1c0 (slot 36)
bool cTSWinListBox::SetCellImage(uint32_t rowIndex, uint32_t column, cIGZBuffer *image)
{
    if (rowIndex >= mRows.size()) {
        return false;
    }
    return mRows[rowIndex]->SetCellImage(column, image);
}

// 0xb6a250 (slot 37)
bool cTSWinListBox::SetCellData(uint32_t rowIndex, uint32_t column, uint32_t data)
{
    if (rowIndex >= mRows.size()) {
        return false;
    }
    if (mRows[rowIndex]->SetCellData(column, data)) {
        mSortDirty = true;
        return true;
    }
    return false;
}

// 0xb6a330 (slot 38)
void cTSWinListBox::SetMultiSelect(bool enabled, bool requiresModifier)
{
    mMultiSelect = enabled;
    mMultiSelectRequiresModifier = requiresModifier;
}

// 0xb6a430 (slot 41)
bool cTSWinListBox::SelectRow(int32_t rowIndex, bool selected, bool sendMessage, bool playSound)
{
    if (playSound && FindSelectedRow(rowIndex, nullptr) != selected) {
        PlayListBoxSound("ui_secondary_button");
    }
    if (rowIndex < 0 || rowIndex >= static_cast<int32_t>(mRows.size())) {
        rowIndex = -1;
    }

    const int32_t prevSelected = GetFirstSelectedRow();
    if (!mMultiSelect && prevSelected != -1 && selected) {
        mRows[static_cast<size_t>(prevSelected)]->SetSelected(false);
    }

    if (rowIndex == -1) {
        ClearSelection();
    } else {
        bool scrollIntoView = false;
        if (!mMultiSelect) {
            ClearSelection();
            if (selected) {
                mSelectedRows.insert(mSelectedRows.begin(), rowIndex);
                scrollIntoView = true;
            }
        } else {
            int32_t *foundSlot = nullptr;
            if (FindSelectedRow(rowIndex, &foundSlot)) {
                const auto erasePos = mSelectedRows.begin() + (foundSlot - mSelectedRows.data());
                mSelectedRows.erase(erasePos);
                if (selected) {
                    mSelectedRows.insert(mSelectedRows.begin(), rowIndex);
                    scrollIntoView = true;
                }
            } else if (selected) {
                mSelectedRows.insert(mSelectedRows.begin(), rowIndex);
                if (mSelectedRows.size() > mMaxSelections) {
                    mRows[static_cast<size_t>(mSelectedRows.back())]->SetSelected(false);
                    mSelectedRows.pop_back();
                }
                scrollIntoView = true;
            }
        }

        if (scrollIntoView) {
            if (rowIndex < static_cast<int32_t>(mTopRow)) {
                SetTopRowAndSync(static_cast<uint32_t>(rowIndex));
            } else if (rowIndex >= static_cast<int32_t>(mTopRow + mVisibleRowCount)) {
                SetTopRowAndSync(static_cast<uint32_t>(rowIndex) - mVisibleRowCount + 1u);
            }
        }
        mRows[static_cast<size_t>(rowIndex)]->SetSelected(selected);
    }

    if (sendMessage) {
        const uint32_t selfId = GetID();
        cIGZWin *const parent = AsGZWin(GetParent());
        PostWindowMessageWords(parent, 3u, kNotifySelectionChanged, selfId, static_cast<uint32_t>(rowIndex));
    }
    Invalidate();
    return true;
}

// 0xb69760 (slot 42)
bool cTSWinListBox::IsSelectionEmpty()
{
    return mSelectedRows.empty();
}

// 0xb69590 (slot 43)
int32_t cTSWinListBox::GetFirstSelectedRow()
{
    if (!mSelectedRows.empty()) {
        return mSelectedRows.front();
    }
    return -1;
}

// 0xb695b0 (slot 44)
uint32_t cTSWinListBox::GetFirstSelectedRowKey()
{
    uint32_t key = 0;
    const int32_t first = GetFirstSelectedRow();
    if (first >= 0) {
        GetRowKey(static_cast<uint32_t>(first), &key);
    }
    return key;
}

// 0xb68640 (slot 45)
void cTSWinListBox::ClearSelection()
{
    for (int32_t rowIndex : mSelectedRows) {
        mRows[static_cast<size_t>(rowIndex)]->SetSelected(false);
    }
    mSelectedRows.clear();
}

// 0xb695e0 (slot 46)
void cTSWinListBox::GetSelectedRows(std::vector<int32_t> &outRows)
{
    outRows = mSelectedRows;
}

// 0xb6a1a0 (slot 47)
void cTSWinListBox::SetDefaultTextColor(uint32_t state, uint32_t color)
{
    if (state < 4) {
        mDefaultTextColors[state] = color;
    }
}

// 0xb6a3e0 (slot 48)
void cTSWinListBox::SetSelectedBgColor(uint32_t color, bool enabled)
{
    mUseSelectedBgColor = enabled;
    if (enabled) {
        mSelectedBgColor = color;
    }
}

// 0xb69eb0 (slot 49)
void cTSWinListBox::SetHoverBgColor(uint32_t color, bool enabled)
{
    mUseHoverBgColor = enabled;
    if (enabled) {
        mHoverBgColor = color;
    }
}

// 0xb69ef0 (slot 50)
void cTSWinListBox::SetNormalBgColor(uint32_t color, bool enabled)
{
    mUseNormalBgColor = enabled;
    if (enabled) {
        mNormalBgColor = color;
    }
}

// 0xb69e70 (slot 51)
void cTSWinListBox::SetDisabledBgColor(uint32_t color, bool enabled)
{
    mUseDisabledBgColor = enabled;
    if (enabled) {
        mDisabledBgColor = color;
    }
}

// 0xb6a850 (slot 52)
void cTSWinListBox::SetScrollbar(bool autoShow, bool alwaysShow, cIGZLegacyImage *arrowsImage,
                                 cIGZLegacyImage *containerImage, cIGZLegacyImage *thumbImage, int32_t padding)
{
    mEnableAutoScrollbar = autoShow;
    mAlwaysShowScrollbar = alwaysShow;
    mScrollbarContainerImage.Assign(containerImage);
    mScrollbarArrowsImage.Assign(arrowsImage);
    mScrollbarThumbImage.Assign(thumbImage);

    if (mScrollbar) {
        cIGZWin *const sbWinBefore = mScrollbar->GetWindow();
        const int32_t widthBefore = GetWidth();
        const int32_t sbWidthBefore = sbWinBefore->GetWidth();
        SetWidth(widthBefore - mScrollbarPadding - sbWidthBefore);
        mScrollbarPadding = padding;

        if (mScrollbarContainerImage) {
            mScrollbar->SetContainerImage(mScrollbarContainerImage.Get());
        }
        if (mScrollbarArrowsImage) {
            mScrollbar->SetArrowsImage(mScrollbarArrowsImage.Get());
        }
        if (mScrollbarThumbImage) {
            mScrollbar->SetThumbImage(mScrollbarThumbImage.Get());
        }

        cIGZWin *const sbWinAfter = mScrollbar->GetWindow();
        const int32_t widthAfter = GetWidth();
        const int32_t sbWidthAfter = sbWinAfter->GetWidth();
        SetWidth(widthAfter + sbWidthAfter + mScrollbarPadding);
    } else {
        mScrollbarPadding = padding;
    }
    UpdateScrollbar();
}

// 0xb69db0 (slot 53)
bool cTSWinListBox::ScrollUp()
{
    if (static_cast<int32_t>(mTopRow) > 0) {
        SetTopRowAndSync(mTopRow - 1u);
        return true;
    }
    return false;
}

// 0xb69cd0 (slot 54)
bool cTSWinListBox::ScrollDown()
{
    const uint32_t count = static_cast<uint32_t>(mRows.size());
    if (count > mVisibleRowCount && mTopRow < count - mVisibleRowCount) {
        SetTopRowAndSync(mTopRow + 1u);
        return true;
    }
    return false;
}

// 0xb68630 (slot 55)
bool cTSWinListBox::CanScrollUp()
{
    return static_cast<int32_t>(mTopRow) > 0;
}

// 0xb68600 (slot 56)
bool cTSWinListBox::CanScrollDown()
{
    const uint32_t count = static_cast<uint32_t>(mRows.size());
    if (count > mVisibleRowCount) {
        return mTopRow < count - mVisibleRowCount;
    }
    return false;
}

// 0xb69d50 (slot 57)
bool cTSWinListBox::ScrollToRow(uint32_t rowIndex)
{
    const uint32_t count = static_cast<uint32_t>(mRows.size());
    if (count <= mVisibleRowCount || rowIndex >= count) {
        return false;
    }
    uint32_t targetTop = rowIndex;
    if (rowIndex + mVisibleRowCount > count) {
        if (rowIndex < mTopRow + mVisibleRowCount) {
            return true;
        }
        targetTop = rowIndex - mVisibleRowCount + 1u;
    }
    SetTopRowAndSync(targetTop);
    return true;
}

// 0xb6a7b0 (slot 58)
void cTSWinListBox::SetTopRow(uint32_t topRow)
{
    const uint32_t prevTop = mTopRow;
    if (prevTop != topRow) {
        const uint32_t selfId = GetID();
        cIGZWin *const parent = AsGZWin(GetParent());
        PostWindowMessageWords(parent, 3u, kNotifyScrollChanged, selfId, prevTop);
    }
    mTopRow = topRow;
    mLayoutDirty = true;
}

// 0xb68690 (slot 60)
void cTSWinListBox::ClearSortCriteria()
{
    mSortCriteria.clear();
}

// 0xb6aae0 (slot 61)
void cTSWinListBox::Sort()
{
    SortRows();
    mSortDirty = false;
}

// 0xb68590 (slot 62)
void cTSWinListBox::AddSortCriterion(uint32_t column, bool ascending, SortCompareFn compareFn)
{
    mSortCriteria.push_back(SortCriterion{column, ascending, compareFn});
    mSortDirty = true;
}

// ---------------------------------------------------------------------------------------------------------
// cGZWin overrides (+4 face)

// 0xb686b0 (slot 3)
bool cTSWinListBox::DoMessage(cGZMessage *message)
{
    if (message->mId == kMsgScrollbarValueChanged) {
        if (message->mNumber == kScrollbarWindowId && mScrollbar) {
            SetTopRowAndSync(static_cast<uint32_t>(mScrollbar->Value()));
        }
        return true;
    }

    if (message->mId != kMsgRowClick) {
        return cGZWin::DoMessage(message);
    }

    const uint32_t clickKind = message->mData1;
    if (clickKind == kClickLeft || clickKind == kClickDouble || clickKind == kClickRight) {
        const int32_t rowIndex = static_cast<int32_t>(message->mNumber);
        bool select = true;
        if (mMultiSelect) {
            if ((message->mData3 & 3u) == 0 && mMultiSelectRequiresModifier) {
                ClearSelection();
            } else if (FindSelectedRow(rowIndex, nullptr)) {
                select = false;
            }
        }
        SelectRow(rowIndex, select, true, true);

        uint32_t notifyCode = kNotifyDoubleClick;
        if (clickKind == kClickLeft) {
            notifyCode = kNotifyLeftClick;
        } else if (clickKind == kClickRight) {
            notifyCode = kNotifyRightClick;
        }
        const uint32_t selfId = GetID();
        cIGZWin *const parent = AsGZWin(GetParent());
        PostWindowMessageWords(parent, 3u, notifyCode, selfId, static_cast<uint32_t>(rowIndex));
    }
    return true;
}

// 0xb696e0 (slot 4)
bool cTSWinListBox::Activate()
{
    return cGZWin::Activate();
}

// 0xb6aa00 (slot 5)
bool cTSWinListBox::Teardown()
{
    if (IsActivated()) {
        mScrollbar = nullptr;
        mScrollbarContainerImage = nullptr;
        mScrollbarArrowsImage = nullptr;
        mScrollbarThumbImage = nullptr;
        mBackgroundImage = nullptr;
    }
    return cGZWin::Teardown();
}

// 0xb69dd0 (slot 64)
void cTSWinListBox::SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    cGZWin::SetArea(left, top, right, bottom);
    if (!mScrollbar) {
        return;
    }
    mScrollbar->GetWindow()->SetHeight(
        wrapint::Add(wrapint::Mul(static_cast<int32_t>(mVisibleRowCount), static_cast<int32_t>(mRowHeight)),
                     wrapint::Mul(mVerticalMargin, 2)));
    // The bar's window is asked for twice more: once to measure, once to move.
    cIGZWin *const measured = mScrollbar->GetWindow();
    cIGZWin *const moved = mScrollbar->GetWindow();
    const int32_t barWidth = measured->GetWidth();
    moved->MoveTo(wrapint::Sub(GetWidth(), barWidth), 0);
}

// 0xb68e00 (slot 101)
bool cTSWinListBox::Draw()
{
    if (mSortDirty) {
        SortRows();
        mSortDirty = false;
    }
    if (mLayoutDirty) {
        LayoutVisibleRows();
        mLayoutDirty = false;
    }

    if (!mTransparentBg) {
        const auto *const localRect = reinterpret_cast<const cGZRect *>(mLocalArea);
        if (mBackgroundImage && mTargetBuffer->Lock(kLockBlt)) {
            if (mBackgroundImageTiled) {
                // ORIGINAL-BUG: 0xb68e60..0xb68e67 returns true immediately without unlocking mTargetBuffer when
                // mBackgroundImageTiled (+0x154) is set.
                return true;
            }
            const cGZRect *const srcBounds = mBackgroundImage->GetBoundsPtr();
            mTargetBuffer->Blt(mBackgroundImage.Get(), srcBounds, localRect, nullptr);
            mTargetBuffer->Unlock(kLockBlt);
            return true;
        }
        if (mTargetBuffer->Lock(kLockFill)) {
            const uint32_t nativeColor = GetNativeBackgroundColor();
            mTargetBuffer->FillRect(nativeColor, localRect, nullptr);
            mTargetBuffer->Unlock(kLockFill);
        }
    }
    return true;
}

// 0xb68a20 (slot 151)
bool cTSWinListBox::OnKeyDown(uint32_t key, uint32_t modifiers)
{
    const uint32_t modMask = modifiers & 3u;
    switch (key) {
    case 0x21u: { // VK_PRIOR (PageUp)
        if (mRows.empty()) {
            return true;
        }
        int32_t target = GetFirstSelectedRow() - static_cast<int32_t>(mVisibleRowCount);
        if (target < 0) {
            target = 0;
        }
        if (mMultiSelect && (modMask != 0 || !mMultiSelectRequiresModifier)) {
            return true;
        }
        ClearSelection();
        SelectRow(target, true, true, true);
        return true;
    }
    case 0x22u: { // VK_NEXT (PageDown)
        if (mRows.empty()) {
            return true;
        }
        int32_t target = GetFirstSelectedRow() + static_cast<int32_t>(mVisibleRowCount);
        const int32_t count = static_cast<int32_t>(mRows.size());
        if (target >= count) {
            target = count - 1;
        }
        if (mMultiSelect && (modMask != 0 || !mMultiSelectRequiresModifier)) {
            return true;
        }
        ClearSelection();
        SelectRow(target, true, true, true);
        return true;
    }
    case 0x23u: { // VK_END
        if (!mRows.empty()) {
            const uint32_t last = static_cast<uint32_t>(mRows.size() - 1);
            if (mMultiSelect && (modMask != 0 || !mMultiSelectRequiresModifier)) {
                ScrollToRow(last);
                return true;
            }
            ClearSelection();
            SelectRow(static_cast<int32_t>(last), true, true, true);
            return true;
        }
        break;
    }
    case 0x24u: { // VK_HOME
        if (mRows.empty()) {
            return true;
        }
        if (mMultiSelect && (modMask != 0 || !mMultiSelectRequiresModifier)) {
            ScrollToRow(0u);
            return true;
        }
        ClearSelection();
        SelectRow(0, true, true, true);
        return true;
    }
    case 0x26u: { // VK_UP
        const int32_t current = GetFirstSelectedRow();
        if (current > 0) {
            if (!mMultiSelect || (modMask == 0 && mMultiSelectRequiresModifier)) {
                ClearSelection();
            }
            SelectRow(current - 1, true, true, true);
            return true;
        }
        break;
    }
    case 0x28u: { // VK_DOWN
        const uint32_t current = static_cast<uint32_t>(GetFirstSelectedRow());
        if (current < static_cast<uint32_t>(mRows.size()) - 1u) {
            if (!mMultiSelect || (modMask == 0 && mMultiSelectRequiresModifier)) {
                ClearSelection();
            }
            SelectRow(static_cast<int32_t>(current + 1u), true, true, true);
            return true;
        }
        break;
    }
    default:
        SendWindowMessage(FocusFallback(), 5u, key, modifiers, 0u);
        break;
    }
    return true;
}

// 0xb68da0 (slot 160)
bool cTSWinListBox::OnMouseWheel(int32_t /*x*/, int32_t /*y*/, uint32_t /*keys*/, int32_t delta)
{
    if (delta < 0) {
        ScrollDown();
    } else {
        ScrollUp();
    }
    return true;
}

// ---------------------------------------------------------------------------------------------------------
// Internal helpers (0xb69720, 0xb69770, 0xb69800, 0xb69d10, 0xb6ab00, 0xb6adc0, 0xb6ae50)

// 0xb69720
bool cTSWinListBox::FindSelectedRow(int32_t rowIndex, int32_t **outSlot)
{
    for (int32_t &slot : mSelectedRows) {
        if (slot == rowIndex) {
            if (outSlot != nullptr) {
                *outSlot = &slot;
            }
            return true;
        }
    }
    return false;
}

// 0xb69770
void cTSWinListBox::PlayListBoxSound(const char *soundName)
{
    if (soundName == nullptr) {
        return;
    }
    if (GetCachedSoundProbe() == nullptr) {
        return;
    }
    auto *const snd = static_cast<cIGZSndSys *>(GetCachedSoundProbe());
    const uint32_t soundId = StringKeyParser::Crc24(soundName, false) | 0xff000000u;
    snd->PostEvent(1u, soundId, 0u, 0u, 0u);
}

// 0xb69800
void cTSWinListBox::UpdateWindowHeight()
{
    if (IsActivated()) {
        SetHeight(static_cast<int32_t>(mRowHeight * mVisibleRowCount) + mVerticalMargin * 2);
    }
}

// 0xb69d10
void cTSWinListBox::SetTopRowAndSync(uint32_t topRow)
{
    SetTopRow(topRow);
    if (mScrollbar) {
        mScrollbar->SetValue(static_cast<int32_t>(topRow), false);
    }
    Invalidate();
}

// 0xb6ab00
void cTSWinListBox::SortRows()
{
    if (mSortCriteria.empty() || mRows.empty()) {
        return;
    }
    mSelectedRows.clear();
    mKeyToRowIndex.clear();
    std::sort(mRows.begin(), mRows.end(), RowComparator{mSortCriteria});

    for (uint32_t i = 0; i < mRows.size(); ++i) {
        cWinListBoxRow *const row = mRows[i].Get();
        if (row == nullptr) {
            continue;
        }
        row->SetID(i);
        if (row->IsSelected()) {
            mSelectedRows.push_back(static_cast<int32_t>(i));
        }
        const uint32_t key = row->GetRowKey();
        if (key != 0) {
            mKeyToRowIndex[key] = i;
        }
    }
    mLayoutDirty = true;
}

// 0xb6adc0
void cTSWinListBox::LayoutVisibleRows()
{
    if (mRows.empty()) {
        return;
    }
    int32_t y = 0;
    for (uint32_t i = 0; i < mRows.size(); ++i) {
        if (i < mTopRow || i >= mTopRow + mVisibleRowCount) {
            mRows[i]->Hide();
        } else {
            mRows[i]->MoveTo(0, y);
            mRows[i]->SetVisible(true);
            y += static_cast<int32_t>(mRowHeight);
        }
    }
}

// 0xb6ae50
void cTSWinListBox::UpdateScrollbar()
{
    const bool show = (mRows.size() > mVisibleRowCount && mEnableAutoScrollbar) || mAlwaysShowScrollbar;
    if (!show) {
        if (mScrollbar) {
            mScrollbar->GetWindow()->Hide();
        }
        return;
    }

    if (!mScrollbar) {
        cIGZCOM *const com = GZCOM();
        if (static_cast<uint8_t>(
                com->GetClassObject(kScrollbarClassId, cIGZWinScrollbar2::kIID, mScrollbar.AsPPVoid())) != 0) {
            mScrollbar->GetWindow()->SetFlag(kFlagBlended, true);
            mScrollbar->SetVertical(1u);
            mScrollbar->GetWindow()->SetID(kScrollbarWindowId);
            if (mScrollbarContainerImage) {
                mScrollbar->SetContainerImage(mScrollbarContainerImage.Get());
            }
            if (mScrollbarArrowsImage) {
                mScrollbar->SetArrowsImage(mScrollbarArrowsImage.Get());
            }
            if (mScrollbarThumbImage) {
                mScrollbar->SetThumbImage(mScrollbarThumbImage.Get());
            }
            mScrollbar->GetWindow()->SetHeight(static_cast<int32_t>(mRowHeight * mVisibleRowCount) +
                                               mVerticalMargin * 2);
            if (!InsertChild(AsWinIface(mScrollbar->GetWindow()))) {
                mScrollbar = nullptr;
            } else {
                cIGZWin *const sbWin = mScrollbar->GetWindow();
                const int32_t selfWidth = GetWidth();
                const int32_t sbWidth = sbWin->GetWidth();
                SetWidth(selfWidth + sbWidth + mScrollbarPadding);

                cIGZWin *const measured = mScrollbar->GetWindow();
                cIGZWin *const moved = mScrollbar->GetWindow();
                const int32_t updatedWidth = GetWidth();
                const int32_t barWidth = measured->GetWidth();
                moved->MoveTo(updatedWidth - barWidth, 0);
                mScrollbar->GetWindow()->Hide();
            }
        }
    }

    if (mScrollbar) {
        mScrollbar->GetWindow()->SetVisible(true);
        mScrollbar->SetMinValue(0, true);
        mScrollbar->SetMaxValue(static_cast<int32_t>(mRows.size()), true);
        mScrollbar->SetVisibleRange(static_cast<int32_t>(mVisibleRowCount), true);
        mScrollbar->SetValue(static_cast<int32_t>(mTopRow), false);
    }
}
