// cGZWinGrid as a window: the slots it overrides of cGZWin (activation, keys, mouse) and its drawing. The helpers are in
// cGZWinGridHelpers.cpp.
#include "gz/cGZWinGrid.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "app/AppInit.h"
#include "game/vtable.h"
#include "gz/cDraw2D.h"
#include "gz/cGZDrawContext.h"
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cIGZMessageTarget.h"
#include "ifaces/cIGZWinMgr.h"
#include "rz/MiscHelpersB.h"
#include "ui/GZWinHelpers.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinScrollbar.h"

using nGZGraphic4::cDraw2D;
using wingrid::kColorNone;

namespace {

constexpr uint32_t kFillLock = 0x8001; // cIGZBuffer::Lock's flags for a fill and for a copy
constexpr uint32_t kCopyLock = 0x8010;

enum KeyCode : uint32_t {
    kKeyEscape = 0x1b,
    kKeyPageUp = 0x21,
    kKeyPageDown = 0x22,
    kKeyEnd = 0x23,
    kKeyHome = 0x24,
    kKeyLeft = 0x25,
    kKeyUp = 0x26,
    kKeyRight = 0x27,
    kKeyDown = 0x28,
    kKeyInsert = 0x2d,
};
enum Modifier : uint32_t { kShift = 1, kControl = 2, kAlt = 4 };         // a mouse message's
constexpr uint32_t kKeyModifierControl = 4;                              // a key message's

template <class Object> void ReleaseAndClear(Object *&object)
{
    if (!object) return;
    object->Release();
    object = nullptr;
}

cGZRect Offset(const cGZRect &rect, int32_t x, int32_t y)
{
    return {rect.left + x, rect.top + y, rect.right + x, rect.bottom + y};
}

} // namespace

// ---- activation ----

bool cGZWinGrid::Activate()
{
    if (IsActivated()) return true;
    cGZWin::Activate();
    cIGZLanguageManager *const languages = appinit::LanguageManager();
    mLanguage = languages ? languages->GetLanguage() : 1;
    InitDefaultStyles();
    auto *const controls = static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB());
    if (controls && !mCellStyle.mFont)
        SetFontObject(static_cast<cIGZFont *>(controls->GetFont(mFontId ? mFontId : kDefaultFontId)));
    UpdateLayout();
    return true;
}

bool cGZWinGrid::Teardown()
{
    DeleteAllContents();
    ReleaseAndClear(mBackgroundImage);
    ReleaseAndClear(mDrawHook);
    ReleaseAndClear(mCellStyle.mFont);
    ReleaseAndClear(mHeaderStyle.mFont);
    ReleaseAndClear(mVerticalScrollbar);
    ReleaseAndClear(mHorizontalScrollbar);
    ReleaseAndClear(mVerticalScrollImage);
    ReleaseAndClear(mHorizontalScrollImage);
    return cGZWin::Teardown();
}

void cGZWinGrid::SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    cGZWin::SetArea(left, top, right, bottom);
    if (!IsActivated()) return;
    cGZRect grid, cells;
    GetGridArea(&grid);
    GetCellsArea(&cells);
    mGridWidth = grid.right - grid.left;
    mGridHeight = grid.bottom - grid.top;
    mCellsWidth = cells.right - cells.left;
    mCellsHeight = cells.bottom - cells.top;
    mLayoutDirty = true;
    RequestRedraw();
}

uint32_t cGZWinGrid::SetFlag(uint32_t mask, uint32_t value)
{
    if (mask == kFlagEnabled) {
        if (mVerticalScrollbar) wingrid::WindowOf(mVerticalScrollbar)->SetFlag(kFlagEnabled, value);
        if (mHorizontalScrollbar) wingrid::WindowOf(mHorizontalScrollbar)->SetFlag(kFlagEnabled, value);
    }
    return cGZWin::SetFlag(mask, value);
}

void cGZWinGrid::SetNativeBackgroundColor(uint32_t native)
{
    cGZWin::SetNativeBackgroundColor(native);
    if (mGridFlags & kBackground) RequestRedraw();
}

// ---- messages ----

bool cGZWinGrid::DoMessage(cGZMessage *message)
{
    const WindowMessage &command = *AsWindowMessage(message);
    if (command.id == WindowMessage::kCommand && command.param1 == kScrollbarMoved) {
        const auto follow = [this](cIGZWinScrollbar *scrollbar, int32_t &first) {
            if (!scrollbar) return;
            const int32_t value = scrollbar->GetValue();
            if (value == first) return;
            first = value;
            mLayoutDirty = true;
            RequestRedraw();
        };
        if (uint32_t(command.param2) == kVerticalScrollbarId) follow(mVerticalScrollbar, mTopRow);
        else if (uint32_t(command.param2) == kHorizontalScrollbarId) follow(mHorizontalScrollbar, mLeftColumn);
    }
    return cGZWin::DoMessage(message);
}

bool cGZWinGrid::OnFocusGained(ifaces::cIGZWin *previous)
{
    if (mGridFlags & kRedrawOnFocus) RequestRedraw();
    return cGZWin::OnFocusGained(previous);
}

bool cGZWinGrid::OnFocusLost(ifaces::cIGZWin *next)
{
    if (mGridFlags & kRedrawOnFocus) RequestRedraw();
    return cGZWin::OnFocusLost(next);
}

bool cGZWinGrid::OnKeyDown(uint32_t key, uint32_t modifiers)
{
    if (!IsFlagSet(kFlagEnabled)) return true;
    const bool sideways = modifiers & kKeyModifierControl;
    switch (key) {
    case kKeyEscape: {
        WindowMessage message;
        message.id = WindowMessage::kKeyDown;
        message.param1 = int32_t(key);
        message.param2 = int32_t(modifiers);
        message.param3 = 0;
        SendMessageStruct(FocusFallback(), &message);
        break;
    }
    case kKeyPageUp:
        if (sideways) PageLeft();
        else PageUp();
        break;
    case kKeyPageDown:
        if (sideways) PageRight();
        else PageDown();
        break;
    case kKeyEnd: {
        cGZRect bounds = {};
        if ((mGridFlags & (kFixedColumns | kFixedRows)) != (kFixedColumns | kFixedRows)) GetCellBounds(&bounds);
        if (!(mGridFlags & kFixedColumns)) SetLeftColumn(bounds.right);
        else if (IsLimited(mColumnCount)) SetLeftColumn(mColumnCount - 1);
        if (!(mGridFlags & kFixedRows)) SetTopRow(bounds.bottom);
        else if (IsLimited(mRowCount)) SetTopRow(mRowCount - 1);
        break;
    }
    case kKeyHome: ScrollTo(0, 0); break;
    case kKeyLeft:
    case kKeyUp:
    case kKeyRight:
    case kKeyDown: MoveSelection(key, modifiers); break;
    case kKeyInsert: mGridFlags ^= kInsertMode; break;
    }

    WindowMessage message;
    message.id = kNotifyKey;
    message.object = static_cast<cIGZWinGrid *>(this);
    message.param2 = int32_t(key);
    message.param3 = 0;
    SendMessageStruct(FocusFallback(), &message);
    return true;
}

bool cGZWinGrid::OnKeyUp(uint32_t key, uint32_t modifiers)
{
    if (key != kKeyEscape) return true;
    WindowMessage message;
    message.id = WindowMessage::kKeyUp;
    message.param1 = int32_t(key);
    message.param2 = int32_t(modifiers);
    message.param3 = 0;
    return SendMessageStruct(FocusFallback(), &message);
}

// ---- mouse ----

bool cGZWinGrid::KeepsMouse() { return HasCapture() && HasFlags(kDragSelect); }

bool cGZWinGrid::SendToScrollbar(uint32_t id, int32_t x, int32_t y, uint32_t keys, bool *handled)
{
    for (cIGZWinScrollbar *const scrollbar : {mVerticalScrollbar, mHorizontalScrollbar}) {
        if (!scrollbar) continue;
        cIGZWin *const window = wingrid::WindowOf(scrollbar);
        int32_t atX = x, atY = y;
        ConvertPointTo(As<ifaces::cIGZWin>(window), &atX, &atY);
        if (atX < 0 || atY < 0 || atX >= window->GetWidth() || atY >= window->GetHeight()) continue;

        mWinMgr->SetCapture(window);
        cGZMessage message;
        message.mId = id;
        message.mData1 = uint32_t(atX);
        message.mNumber = uint32_t(atY);
        message.mData3 = keys;
        *handled = window->DoMessage(&message);
        SetCapture();
        return true;
    }
    return false;
}

void cGZWinGrid::SelectClicked(const GridHit &hit, uint32_t keys)
{
    const CellIndex cell = hit.mCell;
    // DEVIATION(ub-fix): 0x943390, 0x9433e6: the original compares the header's columns and rows unsigned, and never ends when
    // the last one is -1.
    switch (hit.mPlace) {
    case GridHit::kRowHeader: {
        mSelection.clear();
        cGZRect bounds = {};
        GetCellBounds(&bounds);
        for (int32_t column = bounds.left; column <= bounds.right; ++column) SetCellSelected(column, cell.row, true);
        break;
    }
    case GridHit::kColumnHeader: {
        mSelection.clear();
        cGZRect bounds = {};
        GetCellBounds(&bounds);
        for (int32_t row = bounds.top; row <= bounds.bottom; ++row) SetCellSelected(cell.column, row, true);
        break;
    }
    case GridHit::kCell:
        if (keys & kAlt) break;
        if (keys & kShift) {
            if (keys & kControl) break;
            if (mSelection.empty()) {
                mSelection.push_back(cell);
                break;
            }
            const CellIndex from = mSelection.back(); // SetCellSelected changes the list
            const auto [left, right] = std::minmax({cell.column, from.column});
            const auto [top, bottom] = std::minmax({cell.row, from.row});
            for (int32_t column = left; column <= right; ++column)
                for (int32_t row = top; row <= bottom; ++row) SetCellSelected(column, row, true);
        } else if (keys & kControl) {
            SetCellSelected(cell.column, cell.row, !IsCellSelected(cell.column, cell.row));
        } else {
            ClearSelection();
            SetCellSelected(cell.column, cell.row, true);
        }
        break;
    }
}

bool cGZWinGrid::OnMouseDown(int32_t x, int32_t y, uint32_t keys)
{
    if (!IsFlagSet(kFlagEnabled)) return true;
    if (KeepsMouse()) {
        if (!ContainsPoint(uint32_t(x), uint32_t(y))) {
            SendGridMessage(kNotifyClickedOutside, nullptr);
            return true;
        }
        bool handled;
        return SendToScrollbar(WindowMessage::kMouseDown, x, y, keys, &handled) ? handled : true;
    }

    bool doubleClick = mClickTimer.IsRunning() && mClickTimer.Elapsed() < kDoubleClickMs;
    if (doubleClick) {
        mClickTimer.mStart = 0;
        mClickTimer.mAccumulated = 0;
    } else {
        mClickTimer.Restart();
    }

    GridHit hit;
    HitTest(x, y, &hit.mPlace, &hit.mCell);
    SelectClicked(hit, keys);

    const bool moved = !(hit == mLastClick);
    if (moved) doubleClick = false;
    mLastClick = hit;
    if (doubleClick) {
        SendGridMessage(kNotifyDoubleClicked, &mLastClick);
        return true;
    }
    SendGridMessage(kNotifyClicked, &mLastClick);
    if (moved) {
        SendGridMessage(kNotifyMoved, &hit.mCell);
        RequestRedraw();
    }
    return true;
}

bool cGZWinGrid::OnMouseUp(int32_t x, int32_t y, uint32_t keys)
{
    if (!KeepsMouse() || !ContainsPoint(uint32_t(x), uint32_t(y))) return true;
    bool handled;
    if (SendToScrollbar(WindowMessage::kMouseUp, x, y, keys, &handled)) return handled;

    GridHit hit;
    if (HitTest(x, y, &hit.mPlace, &hit.mCell)) {
        mLastClick = hit;
        SendGridMessage(kNotifyClicked, &mLastClick);
    }
    return true;
}

bool cGZWinGrid::OnMouseMove(int32_t x, int32_t y, uint32_t keys)
{
    GridHit hit;
    if (KeepsMouse()) {
        if (!ContainsPoint(uint32_t(x), uint32_t(y))) return true;
        bool handled;
        if (SendToScrollbar(WindowMessage::kMouseMove, x, y, keys, &handled)) return handled;
        if (!HitTest(x, y, &hit.mPlace, &hit.mCell) || hit.mPlace != GridHit::kCell) return true;
        if (!(hit == mLastClick)) {
            ClearSelection();
            SetCellSelected(hit.mCell.column, hit.mCell.row, true);
        }
        mLastClick = hit;
        return true;
    }

    if (!HitTest(x, y, &hit.mPlace, &hit.mCell)) return true;
    const bool notified =
        hit.mPlace == GridHit::kRowHeader || hit.mPlace == GridHit::kColumnHeader || hit.mPlace == GridHit::kCell;
    if (notified && !(hit == mLastHover)) SendGridMessage(kNotifyHover, &hit);
    mLastHover = hit;
    return true;
}

bool cGZWinGrid::OnMouseWheel(int32_t, int32_t, uint32_t, int32_t delta)
{
    ScrollRows(delta / -100);
    return true;
}

// ---- drawing ----

bool cGZWinGrid::Draw()
{
    if (mLayoutDirty) UpdateLayout();
    mRedrawRequested = false;

    DrawFrame frame = {};
    GetCellsArea(&frame.cells);
    frame.cells = Offset(frame.cells, mLocalArea[0], mLocalArea[1]);
    GetCellBounds(&frame.bounds);
    frame.firstColumn = uint32_t(mLeftColumn);
    frame.firstRow = uint32_t(mTopRow);
    frame.endColumn = frame.firstColumn + uint32_t(int64_t(std::ceil(mVisibleColumns)));
    frame.endRow = frame.firstRow + uint32_t(int64_t(std::ceil(mVisibleRows)));
    if (!(mGridFlags & kFixedColumns) && uint32_t(frame.bounds.right) <= frame.endColumn)
        frame.endColumn = uint32_t(frame.bounds.right) + 1;
    if (!(mGridFlags & kFixedRows) && uint32_t(frame.bounds.bottom) <= frame.endRow)
        frame.endRow = uint32_t(frame.bounds.bottom) + 1;

    if (mGridFlags & kBackground) DrawBackground();
    if (HasColumnLines() || HasRowLines()) DrawGridLines(frame);
    if (mGridFlags & kShowColumnHeaders) DrawColumnHeaders(frame);
    if (mGridFlags & kShowRowHeaders) DrawRowHeaders(frame);
    DrawCells(frame);
    if (mVerticalScrollbar && mHorizontalScrollbar && (mGridFlags & kBackground)) DrawCorner();
    if (mGridFlags & kInnerFrame) GZWinDrawFrame(mDrawContext, &frame.cells.left, mFrameColor, 1);
    if (mGridFlags & kOuterFrame) GZWinDrawFrame(mDrawContext, mLocalArea, mFrameColor, 1);
    return true;
}

void cGZWinGrid::DrawBackground()
{
    const cGZRect area = {mLocalArea[0], mLocalArea[1], mLocalArea[2], mLocalArea[3]};
    if (mBackgroundImage) {
        mDrawContext->DrawTextureClipped(mBackgroundImage, mBackgroundImage->GetBoundsPtr(), &area, 0, 0);
    } else {
        mDrawContext->SetColor(GetBackgroundColor());
        mDrawContext->FillRect(&area);
    }
}

void cGZWinGrid::DrawGridLine(uint32_t color, uint32_t width, int32_t x0, int32_t y0, int32_t x1, int32_t y1)
{
    mDrawContext->SetColor(color);
    mDrawContext->SetLineWidth(float(width));
    mDrawContext->DrawLine(x0, y0, x1, y1);
    mDrawContext->SetLineWidth(1.0f);
}

// Whether the draw hook, when there is one, leaves `item` to the grid.
bool cGZWinGrid::HookLetsDraw(uint32_t message, DrawItem *item)
{
    if (!mDrawHook) return true;
    cGZMessage ask;
    ask.mId = message;
    ask.mData1Ptr = static_cast<cIGZWinGrid *>(this);
    ask.mObject = item;
    ask.mData3 = 0;
    return mDrawHook->DoMessage(&ask);
}

void cGZWinGrid::DrawGridLines(const DrawFrame &frame)
{
    // The lines end with the last row and column, when these end in view.
    int32_t bottom = frame.cells.bottom - 1;
    int32_t right = frame.cells.right - 1;
    const bool endlessRows = (mGridFlags & kFixedRows) && mRowCount == -1;
    if (HasColumnLines() && !endlessRows) {
        const int32_t rows = mGridFlags & kFixedRows ? mRowCount : frame.bounds.bottom + 1;
        const int32_t end = GetRowsHeight(mTopRow, rows - mTopRow) + frame.cells.top;
        if (end < bottom) bottom = end - 1;
    }
    const bool endlessColumns = (mGridFlags & kFixedColumns) && mColumnCount == -1;
    if (HasRowLines() && !endlessColumns) {
        const int32_t columns = mGridFlags & kFixedColumns ? mColumnCount : frame.bounds.right + 1;
        const int32_t end = GetColumnsWidth(mLeftColumn, columns - mLeftColumn) + frame.cells.left;
        if (end < right) right = end - 1;
    }

    // Asks the hook about one line; what it is told of the line is the cell and the column line's place.
    const auto hookLets = [&](uint32_t message, uint32_t column, int32_t x) {
        if (!mDrawHook) return true;
        const cGZRect line = {x, frame.cells.top, x, frame.cells.bottom};
        DrawItem item = {static_cast<cIGZWinGrid *>(this), int32_t(column), 0, &line, &line, &frame.cells,
                         mTargetBuffer, mDrawContext, nullptr, nullptr, false, IsFlagSet(kFlagEnabled)};
        return HookLetsDraw(message, &item);
    };

    // DEVIATION(ub-fix): 0x943d8c, 0x943f3a: with no column or row in view the original's `end - 1` wraps, and it draws lines
    // until the counter does too.
    int32_t x = GetColumnWidth(mLeftColumn) + frame.cells.left;
    for (uint32_t column = frame.firstColumn; column + 1 < frame.endColumn;) {
        if (HasColumnLines() && hookLets(kDrawColumnLine, column, x) && HasColumnLines())
            DrawGridLine(mColumnLineColor, mColumnLineWidth, x, frame.cells.top, x, bottom);

        if (column == frame.firstColumn) {
            int32_t y = GetRowHeight(int32_t(frame.firstRow)) + frame.cells.top;
            for (uint32_t row = frame.firstRow; row + 1 < frame.endRow;) {
                // ORIGINAL-BUG: 0x943f66: the hook is told of a row's line with row 0 and the place of the column's.
                if (HasRowLines() && hookLets(kDrawRowLine, column, x) && HasRowLines())
                    DrawGridLine(mRowLineColor, mRowLineWidth, frame.cells.left, y, right, y);
                y += GetRowHeight(int32_t(++row));
            }
        }
        x += GetColumnWidth(int32_t(++column));
    }
}

void cGZWinGrid::DrawColumnHeaders(const DrawFrame &frame)
{
    cGZRect visible;
    GetVisibleCells(&visible);
    for (int32_t column = visible.left; column <= visible.right; ++column) {
        cRZString &caption = mColumnCaptions[column];
        if (caption.mString.empty() && (mGridFlags & kDefaultCaptions)) caption.Sprintf("Column #%d", column);
        cGZRect rect;
        GetColumnHeaderRect(column, &rect);
        DrawHeader(frame, column, -1, Offset(rect, mLocalArea[0], mLocalArea[1]), caption);
    }
}

void cGZWinGrid::DrawRowHeaders(const DrawFrame &frame)
{
    cGZRect visible;
    GetVisibleCells(&visible);
    // DEVIATION(ub-fix): 0x944301: the original compares the rows unsigned, and never ends when the last one is -1.
    for (int32_t row = visible.top; row <= visible.bottom; ++row) {
        cRZString &caption = mRowCaptions[row];
        if (caption.mString.empty() && (mGridFlags & kDefaultCaptions)) caption.Sprintf("Row #%d", row);
        cGZRect rect;
        GetRowHeaderRect(row, &rect);
        DrawHeader(frame, -1, row, Offset(rect, mLocalArea[0], mLocalArea[1]), caption);
    }
}

void cGZWinGrid::DrawHeader(const DrawFrame &frame, int32_t column, int32_t row, cGZRect rect, const cRZString &caption)
{
    const cGZRect clip = rect;
    const DrawItem item = {static_cast<cIGZWinGrid *>(this), column, row, &rect, &rect, &frame.cells,
                           mTargetBuffer, mDrawContext, &mHeaderStyle, nullptr, false, IsFlagSet(kFlagEnabled)};
    DrawItemBackground(&item);
    uint32_t align, color, background;
    PrepareText(&caption, &item, &rect, &align, &color, &background);
    mHeaderStyle.mFont->DrawBox(mTargetBuffer, &rect, caption.mString.c_str(), uint32_t(caption.mString.size()), align,
                                color, background, &clip, nullptr);
}

// Every cell in view, column by column, with its rectangle on the target.
template <class Visit> void cGZWinGrid::VisitCells(const DrawFrame &frame, Visit visit)
{
    cGZRect cell;
    cell.left = frame.cells.left;
    cell.right = cell.left + GetColumnWidth(int32_t(frame.firstColumn));
    for (uint32_t column = frame.firstColumn; column < frame.endColumn;) {
        cell.top = frame.cells.top;
        cell.bottom = cell.top + GetRowHeight(int32_t(frame.firstRow));
        for (uint32_t row = frame.firstRow; row < frame.endRow;) {
            visit(int32_t(column), int32_t(row), cell);
            cell.top = cell.bottom;
            cell.bottom += GetRowHeight(int32_t(++row));
        }
        cell.left = cell.right;
        cell.right += GetColumnWidth(int32_t(++column));
    }
}

void cGZWinGrid::DrawCells(const DrawFrame &frame)
{
    // With texts that run over their neighbours every background comes before the first text.
    if (mGridFlags & kOverflow) {
        VisitCells(frame, [&](int32_t column, int32_t row, const cGZRect &cell) {
            CellStyle style;
            GetCellStyle(column, row, &style);
            cGZRect clip;
            cDraw2D::Intersect(&clip, &cell, &frame.cells);
            const bool selected = IsCellSelected(column, row);
            const DrawItem item = {static_cast<cIGZWinGrid *>(this), column, row, &cell, &clip, &frame.cells,
                                   mTargetBuffer, mDrawContext, &style, nullptr, selected, IsFlagSet(kFlagEnabled)};
            DrawItemBackground(&item);
        });
    }
    VisitCells(frame, [&](int32_t column, int32_t row, const cGZRect &cell) {
        cGZRect clip;
        cDraw2D::Intersect(&clip, &cell, &frame.cells);
        CellStyle style;
        GetCellStyle(column, row, &style);
        CellContent **held;
        const CellContent *const content = mContents.Find(column, row, &held) ? *held : nullptr;
        const bool selected = IsCellSelected(column, row);
        DrawItem item = {static_cast<cIGZWinGrid *>(this), column, row, &cell, &clip, &frame.cells,
                         mTargetBuffer, mDrawContext, &style, content, selected, IsFlagSet(kFlagEnabled)};
        if (HookLetsDraw(kDrawCell, &item)) DrawCellItem(&item);
    });
}

// The corner between the two scrollbars, in the grid's background.
void cGZWinGrid::DrawCorner()
{
    const cGZRect area = {mLocalArea[0], mLocalArea[1], mLocalArea[2], mLocalArea[3]};
    cGZRect corner = area;
    corner.left = corner.right - wingrid::WindowOf(mVerticalScrollbar)->GetWidth();
    // ORIGINAL-BUG: 0x9447bf: the height of the vertical scrollbar, where the horizontal one's is wanted: the corner
    // reaches up behind the whole vertical scrollbar.
    corner.top = corner.bottom - wingrid::WindowOf(mVerticalScrollbar)->GetHeight();
    if (mGridFlags & kOuterFrame) {
        --corner.right;
        --corner.bottom;
    }
    if (mBackgroundImage) {
        // ORIGINAL-BUG: 0x9447fd: the state pushed here holds the colours and not the clip, so whatever is drawn after the
        // corner (the frames) is clipped to it.
        mDrawContext->PushState();
        mDrawContext->IntersectClip(&corner);
        mDrawContext->DrawTextureClipped(mBackgroundImage, mBackgroundImage->GetBoundsPtr(), &area, 0, 0);
        mDrawContext->PopState();
    } else {
        mDrawContext->SetColor(GetBackgroundColor());
        mDrawContext->FillRect(&corner);
    }
}

void cGZWinGrid::InsetByLines(const DrawItem &item, cGZRect *rect, cGZRect *clip) const
{
    *rect = *item.mRect;
    if (HasColumnLines()) rect->left += int32_t(mColumnLineWidth);
    if (HasRowLines()) rect->top += int32_t(mRowLineWidth);
    *clip = *rect;
    if (item.mClip) cDraw2D::Intersect(clip, clip, item.mClip);
}

void cGZWinGrid::FillItem(const DrawItem &item, uint32_t color, const cGZRect &clip)
{
    if (color == kColorNone || !item.mTarget->Lock(kFillLock)) return;
    item.mTarget->FillRect(color, &clip, nullptr);
    item.mTarget->Unlock(kFillLock);
}

void cGZWinGrid::DrawItemBackground(const DrawItem *item)
{
    cGZRect rect, clip;
    InsetByLines(*item, &rect, &clip);
    if (!item->mSelected) FillItem(*item, item->mStyle->mBackColor, clip);
    else if (!(mGridFlags & kTextHighlight)) FillItem(*item, item->mStyle->mSelectedBackColor, clip);
}

void cGZWinGrid::DrawCellItem(const DrawItem *item)
{
    cGZRect rect, clip;
    InsetByLines(*item, &rect, &clip);
    if (!(mGridFlags & kOverflow))
        FillItem(*item, item->mSelected ? item->mStyle->mSelectedBackColor : item->mStyle->mBackColor, clip);
    rect.left += mCellPadding.left;
    rect.top += mCellPadding.top;
    rect.right -= mCellPadding.right;
    rect.bottom -= mCellPadding.bottom;

    const CellContent *const content = item->mContent;
    if (!content || !content->mObject) return;
    if (content->mType == CellContent::kText) DrawCellText(*item, rect, clip);
    else if (content->mType == CellContent::kImage) DrawCellImage(*item, rect, clip);
}

void cGZWinGrid::DrawCellImage(const DrawItem &item, const cGZRect &rect, cGZRect clip)
{
    cIGZBuffer *const image = item.mContent->mImage;
    const cGZRect source = image->GetBounds();
    const int32_t width = source.right - source.left;
    const int32_t height = source.bottom - source.top;

    int32_t left = rect.left;
    if (item.mStyle->mHorizontalAlign == CellStyle::kCenter) left += (rect.right - rect.left) / 2 - width / 2;
    else if (item.mStyle->mHorizontalAlign == CellStyle::kRight) left = rect.right - width;
    int32_t top = rect.top;
    if (item.mStyle->mVerticalAlign == CellStyle::kMiddle) top += (rect.bottom - rect.top) / 2 - height / 2;
    else if (item.mStyle->mVerticalAlign == CellStyle::kBottom) top = rect.bottom - height;
    const cGZRect place = {left, top, left + width, top + height};

    if (mGridFlags & kOverflow) clip.right = item.mCells->right;
    if (!item.mTarget->Lock(kCopyLock)) return;
    item.mTarget->Blt(image, &source, &place, &clip);
    item.mTarget->Unlock(kCopyLock);
}

void cGZWinGrid::DrawCellText(const DrawItem &item, cGZRect rect, cGZRect clip)
{
    const cRZString &text = *item.mContent->mText;
    uint32_t align, color, background;
    PrepareText(&text, &item, &rect, &align, &color, &background);
    if (mGridFlags & kOverflow) {
        rect.right = item.mCells->right;
        clip.right = item.mCells->right;
    }
    if (background != kColorNone && (mGridFlags & kTextHighlight)) HighlightText(item, rect, background);
    item.mStyle->mFont->DrawBox(item.mTarget, &rect, text.mString.c_str(), uint32_t(text.mString.size()), align, color,
                                background, &clip, nullptr);
}

// The background behind each line of a cell's text, as wide as the line (all of them at the first line's place).
void cGZWinGrid::HighlightText(const DrawItem &item, const cGZRect &rect, uint32_t background)
{
    const std::string &text = item.mContent->mText->mString;
    const char *at = text.c_str();
    const char *const end = at + text.size();
    while (at < end) {
        uint32_t width;
        at += item.mStyle->mFont->BreakLine(at, uint32_t(end - at), uint32_t(rect.right - rect.left), &width, 2);
        const cGZRect line = {rect.left, rect.top, rect.left + int32_t(width), rect.bottom};
        mDrawContext->SetColor(ColorToRGB(background));
        mDrawContext->FillRect(&line);
    }
}

// (The text itself makes no difference: a font's line height is the same for every text.)
void cGZWinGrid::PrepareText(const cIGZString *, const DrawItem *item, cGZRect *rect, uint32_t *align, uint32_t *color,
                             uint32_t *background)
{
    const CellStyle &style = *item->mStyle;
    const int32_t height = int32_t(style.mFont->GetLineHeight(0, 0));
    switch (style.mHorizontalAlign) { // cIGZFont::DrawBox's alignments
    case CellStyle::kCenter: *align = 1; break;
    case CellStyle::kRight: *align = 2; break;
    default: *align = 0; break;
    }
    if (style.mVerticalAlign == CellStyle::kMiddle) {
        rect->top = (rect->top + rect->bottom) / 2 - height / 2;
        rect->bottom = rect->top + height;
    } else if (style.mHorizontalAlign != CellStyle::kTop) {
        // ORIGINAL-BUG: 0x94142e: the horizontal alignment is asked whether the text is at the top, which it never is: such
        // a text goes to the bottom of its cell.
        rect->top = rect->bottom - height;
    }
    if (item->mSelected) {
        *color = style.mSelectedTextColor;
        *background = style.mSelectedBackColor;
    } else if (item->mEnabled) {
        *color = style.mTextColor;
        *background = style.mBackColor;
    } else {
        *color = style.mDisabledTextColor;
        *background = style.mDisabledBackColor;
    }
}

// ---- hook entry point ----

bool __fastcall cGZWinGridAdapters::HasFlags(cGZWinGrid *self, void *, uint32_t mask)
{
    return self->cGZWinGrid::HasFlags(mask);
}
