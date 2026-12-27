// cGZWinGrid's helpers: the pools and tables of its contents, moving and sizing cells, the windows in cells, the layout
// and the scrollbars. The window's slots and the drawing are in cGZWinGridWin.cpp.
#include "gz/cGZWinGrid.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <new>

#include "game/owned.h"
#include "game/vtable.h"
#include "gz/cGZWinCtrlMgr.h"
#include "rz/MiscHelpersB.h"
#include "rz/RZMemory.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinScrollbar.h"

// The pools, constructed by the image's static initialisers (0x1c bytes 0x13e205, 0x24 bytes 0x13e21d), and how deep
// UpdateLayout has called itself.
TS2_OWNED_STATIC(wingrid::Pool, 106222c);
TS2_OWNED_STATIC(wingrid::Pool, 106220c);
TS2_OWNED_STATIC(int32_t, 10f4e14);

namespace {

wingrid::Pool &ContentPool() { return ts2_rva_106222c; }
wingrid::Pool &StylePool() { return ts2_rva_106220c; }

cIGZWinCtrlMgr *ControlManager() { return static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB()); }

int32_t Height(const cGZRect &rect) { return rect.bottom - rect.top; }
int32_t Width(const cGZRect &rect) { return rect.right - rect.left; }

} // namespace

namespace wingrid {

// ---- pools ----

void Pool::Grow()
{
    auto *const chunk = static_cast<startupobj::PoolChunk *>(RZMemory::Malloc(chunkBytes + 2 * sizeof(void *)));
    chunk->next = chunks;
    chunks = chunk;

    auto *const items = static_cast<uint8_t *>(static_cast<void *>(chunk + 1));
    const uint32_t last = chunkBytes / elementSize - 1;
    const auto item = [&](uint32_t index) { return static_cast<Item *>(static_cast<void *>(items + index * elementSize)); };
    for (uint32_t i = 0; i < last; ++i) item(i)->next = item(i + 1);
    item(last)->next = nullptr;
    freeItems = item(0);
}

void *Pool::Take()
{
    if (!freeItems) Grow();
    Item *const item = freeItems;
    freeItems = item->next;
    return item;
}

void Pool::Return(void *memory)
{
    if (!memory) return;
    auto *const item = static_cast<Item *>(memory);
    item->next = freeItems;
    freeItems = item;
}

// 0x940e89
void *CellStyle::operator new(size_t) { return StylePool().Take(); }
// 0x940ec0
void CellStyle::operator delete(void *style) { StylePool().Return(style); }
// 0x940e68
void *CellContent::operator new(size_t) { return ContentPool().Take(); }
// 0x940eaa
void CellContent::operator delete(void *content) { ContentPool().Return(content); }

cIGZWin *WindowOf(cIGZWinScrollbar *scrollbar) { return static_cast<cIGZWin *>(scrollbar->GetWindow()); }

// ---- rectangles and order ----

bool IsRectEmpty(const cGZRect &rect) { return rect.right <= rect.left || rect.bottom <= rect.top; }

bool UniteRects(cGZRect *out, const cGZRect &a, const cGZRect &b)
{
    const cGZRect both = {std::min(a.left, b.left), std::min(a.top, b.top), std::max(a.right, b.right),
                          std::max(a.bottom, b.bottom)};
    *out = both;
    return both.left != both.right && both.top != both.bottom;
}

// 0x940fa3
bool ContentOrder::operator()(const int32_t &a, const int32_t &b) const
{
    const std::vector<CellContent *> &contents = *mContents;
    if (mAscending) return mCompare(contents[a], contents[b]) < 0;
    return mCompare(contents[b], contents[a]) < 0;
}

// ---- the sparse tables ----

template <class Value> bool Matrix<Value>::FindEntry(Line &line, int32_t entry, Entry **out)
{
    const auto it = line.mEntries.find(entry);
    if (it == line.mEntries.end()) return false;
    *out = &it->second;
    return true;
}

template <class Value> bool Matrix<Value>::FindLine(int32_t line, Line **out)
{
    const auto it = mLines.find(line);
    if (it == mLines.end()) return false;
    *out = &it->second;
    return true;
}

template <class Value> bool Matrix<Value>::Find(int32_t entry, int32_t line, Value **out)
{
    Line *foundLine;
    Entry *found;
    if (!FindLine(line, &foundLine) || !FindEntry(*foundLine, entry, &found)) return false;
    if (out) *out = &found->mValue;
    return true;
}

template <class Value> bool Matrix<Value>::Set(int32_t entry, int32_t line, const Value *value, Value *previous)
{
    if (line < this->mLineMin || entry < this->mEntryMin || line > this->mLineMax || entry > this->mEntryMax) return false;

    Entries &entries = mLines.try_emplace(line, line).first->second.mEntries;
    const auto [at, added] = entries.try_emplace(entry, entry, *value);
    if (added) {
        ++mCount;
        return true;
    }
    if (previous) *previous = at->second.mValue;
    at->second.mValue = *value;
    return true;
}

template <class Value> bool Matrix<Value>::Remove(int32_t entry, int32_t line, Value *removed)
{
    const auto at = mLines.find(line);
    if (at == mLines.end()) return false;
    Entries &entries = at->second.mEntries;
    const auto it = entries.find(entry);
    if (it == entries.end()) return false;

    if (removed) *removed = it->second.mValue;
    entries.erase(it);
    --mCount;
    if (entries.empty()) mLines.erase(at);
    return true;
}

template <class Value> bool Matrix<Value>::RemoveEntries(int32_t first, int32_t count)
{
    for (auto line = mLines.begin(); line != mLines.end();) {
        Entries &entries = line->second.mEntries;
        for (int32_t entry = first; entry < first + count; ++entry) mCount -= uint32_t(entries.erase(entry));
        line = entries.empty() ? mLines.erase(line) : std::next(line);
    }
    return true;
}

template <class Value> bool Matrix<Value>::RemoveLines(int32_t first, int32_t count)
{
    for (int32_t line = first; line < first + count; ++line) {
        const auto at = mLines.find(line);
        if (at == mLines.end()) continue;
        mCount -= uint32_t(at->second.mEntries.size());
        mLines.erase(at);
    }
    return true;
}

template <class Value> bool Matrix<Value>::ClearIfFlagged()
{
    if (this->mFlag) this->Clear();
    return true;
}

template <class Value> int32_t Matrix<Value>::MaxEntry(int32_t *line)
{
    int32_t highest = kNoIndex;
    *line = kNoIndex;
    for (const auto &[index, at] : mLines) {
        const int32_t last = at.mEntries.rbegin()->second.mIndex;
        if (last > highest || highest == kNoIndex) {
            highest = last;
            *line = at.mIndex;
        }
    }
    return highest;
}

template <class Value> int32_t Matrix<Value>::MinEntry(int32_t *line)
{
    int32_t lowest = kNoIndex;
    *line = kNoIndex;
    for (const auto &[index, at] : mLines) {
        const int32_t first = at.mEntries.begin()->second.mIndex;
        if (first < lowest || lowest == kNoIndex) {
            lowest = first;
            *line = at.mIndex;
        }
    }
    return lowest;
}

template <class Value> int32_t Matrix<Value>::LastLine(int32_t *entry)
{
    *entry = kNoIndex;
    if (mLines.empty()) return kNoIndex;
    const Line &last = mLines.rbegin()->second;
    *entry = last.mEntries.begin()->second.mIndex;
    return last.mIndex;
}

template <class Value> int32_t Matrix<Value>::FirstLine(int32_t *entry)
{
    *entry = kNoIndex;
    if (mLines.empty()) return kNoIndex;
    const Line &first = mLines.begin()->second;
    *entry = first.mEntries.begin()->second.mIndex;
    return first.mIndex;
}

template <class Value> bool Matrix<Value>::EntrySpan(int32_t line, int32_t *first, int32_t *last)
{
    *first = INT32_MAX;
    *last = kNoIndex;
    Line *at;
    if (!FindLine(line, &at)) return false;
    *first = at->mEntries.begin()->second.mIndex;
    *last = at->mEntries.rbegin()->second.mIndex;
    return true;
}

template <class Value> bool Matrix<Value>::LineSpan(int32_t entry, int32_t *first, int32_t *last)
{
    *first = INT32_MAX;
    *last = kNoIndex;
    const auto holds = [entry](const typename Lines::value_type &line) { return line.second.mEntries.contains(entry); };
    const auto from = std::find_if(mLines.begin(), mLines.end(), holds);
    if (from == mLines.end()) return false;
    *first = from->second.mIndex;
    *last = std::find_if(mLines.rbegin(), mLines.rend(), holds)->second.mIndex;
    return true;
}

template <class Value> int32_t Matrix<Value>::CountInLine(int32_t line)
{
    Line *at;
    return FindLine(line, &at) ? int32_t(at->mEntries.size()) : 0;
}

template <class Value> int32_t Matrix<Value>::CountInColumn(int32_t entry)
{
    int32_t count = 0;
    for (const auto &[index, line] : mLines) count += line.mEntries.contains(entry) ? 1 : 0;
    return count;
}

template <class Value>
int32_t Matrix<Value>::CountInRange(int32_t firstEntry, int32_t lastEntry, int32_t firstLine, int32_t lastLine)
{
    return Collect(firstEntry, lastEntry, firstLine, lastLine, nullptr);
}

template <class Value>
int32_t Matrix<Value>::Collect(int32_t firstEntry, int32_t lastEntry, int32_t firstLine, int32_t lastLine, Item *out)
{
    int32_t count = 0;
    for (const auto &[index, line] : mLines) {
        if (line.mIndex < firstLine) continue;
        if (line.mIndex > lastLine) break;
        for (const auto &[at, entry] : line.mEntries) {
            if (entry.mIndex < firstEntry) continue;
            if (entry.mIndex > lastEntry) break;
            if (out) out[count] = {entry.mIndex, line.mIndex, entry.mValue};
            ++count;
        }
    }
    return count;
}

template <class Value> typename Matrix<Value>::ColumnIterator &Matrix<Value>::ColumnIterator::operator++()
{
    const int32_t column = mEntry->mIndex;
    mEntry = nullptr;
    while (++mLine != mMatrix->mLines.end())
        if (FindEntry(mLine->second, column, &mEntry)) break;
    return *this;
}

template <class Value> bool Matrix<Value>::ColumnIterator::operator==(const ColumnIterator &other) const
{
    if (!mEntry && !other.mEntry) return true;
    return mLine == other.mLine && mEntry == other.mEntry;
}

template <class Value> bool Matrix<Value>::LineIterator::operator==(const LineIterator &other) const
{
    if (!mLine && !other.mLine) return true;
    return mLine == other.mLine && mEntry == other.mEntry;
}

template <class Value> typename Matrix<Value>::CellIterator &Matrix<Value>::CellIterator::operator++()
{
    if (++mEntry != mLine->second.mEntries.end()) return *this;
    while (++mLine != mMatrix->mLines.end()) {
        if (mLine->second.mEntries.empty()) continue;
        mEntry = mLine->second.mEntries.begin();
        break;
    }
    return *this;
}

template <class Value> typename Matrix<Value>::ColumnIterator Matrix<Value>::ColumnBegin(int32_t entry)
{
    for (auto line = mLines.begin(); line != mLines.end(); ++line) {
        Entry *found;
        if (FindEntry(line->second, entry, &found)) return {this, line, found};
    }
    return ColumnEnd();
}

template <class Value> typename Matrix<Value>::ColumnIterator Matrix<Value>::ColumnEnd()
{
    return {this, mLines.end(), nullptr};
}

template <class Value> typename Matrix<Value>::LineIterator Matrix<Value>::LineBegin(int32_t line)
{
    Line *at;
    if (!FindLine(line, &at)) return {this, nullptr, {}};
    return {this, at, at->mEntries.begin()};
}

template <class Value> typename Matrix<Value>::LineIterator Matrix<Value>::LineEnd(int32_t line)
{
    Line *at;
    if (!FindLine(line, &at)) return {this, nullptr, {}};
    return {this, at, at->mEntries.end()};
}

template <class Value> typename Matrix<Value>::CellIterator Matrix<Value>::CellBegin()
{
    for (auto line = mLines.begin(); line != mLines.end(); ++line)
        if (!line->second.mEntries.empty()) return {this, line, line->second.mEntries.begin()};
    return {this, mLines.end(), {}};
}

template class Matrix<CellContent *>;
template class Matrix<LineFormat>;

} // namespace wingrid

using wingrid::ContentMatrix;
using wingrid::FormatMatrix;
using wingrid::WindowOf;

// ---- contents ----

bool cGZWinGrid::DeleteAllContents()
{
    std::vector<ContentMatrix::Item> items(mContents.mCount);
    const int32_t count = mContents.Collect(0, INT32_MAX, 0, INT32_MAX, items.data());
    for (int32_t i = 0; i < count; ++i) DeleteContent(items[i].entry, items[i].line, items[i].value, true);
    mContents.mLines.clear();
    mContents.mCount = 0;
    return true;
}

bool cGZWinGrid::DeleteContent(int32_t column, int32_t row, CellContent *content, bool release)
{
    if (!content) {
        CellContent **held;
        if (!mContents.Find(column, row, &held) || !*held) return false;
        content = *held;
    }

    switch (content->mType) {
    case CellContent::kWindow:
        RemoveChildWindow(column, row, content->mWindow);
        content->mObject = nullptr;
        break;
    case CellContent::kText:
        delete content->mText;
        content->mObject = nullptr;
        break;
    case CellContent::kImage:
        // DEVIATION(ub-fix): 0x9421d4: a window's copy over an image (0x9419c9) leaves none here, and the original asks it still.
        if (content->mImage) content->mImage->Release();
        content->mObject = nullptr;
        break;
    default: break;
    }
    if (content->mStyle) {
        if (content->mStyle->mFont) content->mStyle->mFont->Release();
        delete content->mStyle;
        content->mStyle = nullptr;
    }
    if (content->mUserData) {
        if (mUserDataMode == kCountedUserData) static_cast<cIGZUnknown *>(content->mUserData)->Release();
        content->mUserData = nullptr;
    }
    if (release) delete content;
    return true;
}

bool cGZWinGrid::CopyContent(int32_t, int32_t, const CellContent *source, int32_t toColumn, int32_t toRow,
                             CellContent *target)
{
    if (target) DeleteContent(toColumn, toRow, target, false);
    if (source->mType == CellContent::kWindow) return false;
    // ORIGINAL-BUG: 0x9419c9: a content made here is known to nobody afterwards: the copy is lost.
    if (!target) target = new CellContent;

    *target = CellContent(source->mType, toColumn, toRow, nullptr, nullptr, nullptr);
    target->mFlags = source->mFlags;
    if (source->mType == CellContent::kText) {
        target->mText = source->mText ? new cRZString(*source->mText) : new cRZString;
    } else if (source->mType == CellContent::kImage) {
        if (source->mImage) source->mImage->AddRef();
        target->mImage = source->mImage;
    }
    if (source->mStyle) {
        target->mStyle = new CellStyle(*source->mStyle);
        if (target->mStyle->mFont) target->mStyle->mFont->AddRef();
    }
    return true;
}

bool cGZWinGrid::MoveCell(int32_t column, int32_t row, int32_t toColumn, int32_t toRow, bool copy)
{
    if (!IsValidCell(column, row)) return false;
    if (column == toColumn && row == toRow) return true;
    if (!IsValidCell(toColumn, toRow)) {
        if (!copy) ClearCell(column, row);
        return true;
    }

    CellContent *source = nullptr;
    if (copy) {
        CellContent **held;
        if (mContents.Find(column, row, &held)) source = *held;
    } else {
        mContents.Remove(column, row, &source);
    }
    if (!source) {
        ClearCell(toColumn, toRow);
        return true;
    }

    CellContent **held;
    const bool known = mContents.Find(toColumn, toRow, &held);
    CellContent *target = known ? *held : nullptr;
    // DEVIATION(ub-fix): 0x94195f: a cell whose content ShiftCells has dropped is known and holds null, and the original
    // moves a content through that null pointer. (A copy it only loses, in CopyContent.)
    if (!known || (!target && !copy)) {
        target = new CellContent;
        mContents.Set(toColumn, toRow, &target, nullptr);
    }
    if (copy) {
        CopyContent(column, row, source, toColumn, toRow, target);
        return true;
    }
    DeleteContent(toColumn, toRow, target, false);
    *target = *source;
    target->mColumn = toColumn;
    target->mRow = toRow;
    if (target->mType == CellContent::kWindow) UpdateChildWindowCell(target);
    delete source;
    return true;
}

bool cGZWinGrid::ShiftCells(int32_t column, int32_t row, int32_t count, uint32_t mode)
{
    if (mode > kInsertDown) return false;

    if (mode == kClearOnly || mode == kClearOnlyToo) {
        if (count > 0) {
            SetRowAutoHeight(row, 1, LineFormat::kNoSize);
            CellContent **held;
            if (mContents.Find(column, row, &held)) {
                DeleteContent(column, row, *held, true);
                *held = nullptr;
            }
        }
    } else if (count != 0) {
        SetRowAutoHeight(row, 1, LineFormat::kNoSize);
        const bool vertical = mode == kInsertDown || mode == kDeleteUp;
        const int32_t place = vertical ? row : column;
        const int32_t limit = vertical ? mRowCount : mColumnCount;
        int32_t first, last;
        const bool any = vertical ? mContents.LineSpan(column, &first, &last) : mContents.EntrySpan(row, &first, &last);
        // One cell of the column or the row to another place in it.
        const auto move = [&](int32_t from, int32_t to, int32_t remeasured) {
            if (vertical) {
                SetRowAutoHeight(remeasured, 1, LineFormat::kNoSize);
                MoveCell(column, from, column, to, false);
            } else {
                SetColumnAutoWidth(remeasured, 1, LineFormat::kNoSize);
                MoveCell(from, row, to, row, false);
            }
        };
        if (!any) {
            // nothing to move
        } else if (mode == kInsertDown || mode == kInsertRight) {
            if (count > 0) {
                // ORIGINAL-BUG: 0x9460ee, 0x9461e4: right behind the last cell, that one moves to the place to be freed.
                int32_t to = last + count;
                if (limit != -1) to = std::min(to, limit);
                for (; to >= place; --to) move(to - count, to, to);
            } else {
                for (int32_t from = place - 1; from >= first; --from) move(from, from - count, from);
            }
        } else if (count > 0) {
            for (int32_t to = std::max(first - count, 0); to < place; ++to) move(to + count, to, to);
        } else {
            for (int32_t from = place - count; from <= last; ++from) move(from, from + count, from);
        }
    }
    mLayoutDirty = true;
    return true;
}

bool cGZWinGrid::ShiftCellsInRows(int32_t column, int32_t count, uint32_t mode)
{
    if (!mode) mode = kDeleteLeft;
    if (mode != kClearOnlyToo && mode != kDeleteLeft && mode != kInsertRight) return false;
    cGZRect bounds;
    if (!GetCellBounds(&bounds)) return true;
    for (int32_t row = bounds.top; row <= bounds.bottom; ++row)
        if (mContents.CountInLine(row)) ShiftCells(column, row, count, mode);
    return true;
}

bool cGZWinGrid::ShiftCellsInColumns(int32_t row, int32_t count, uint32_t mode)
{
    if (!mode) mode = kDeleteUp;
    if (mode != kClearOnlyToo && mode != kDeleteUp && mode != kInsertDown) return false;
    cGZRect bounds;
    if (!GetCellBounds(&bounds)) return true;
    for (int32_t column = bounds.left; column <= bounds.right; ++column)
        if (mContents.CountInColumn(column)) ShiftCells(column, row, count, mode);
    return true;
}

// ---- windows in cells ----

void cGZWinGrid::AddChildWindow(int32_t column, int32_t row, cIGZWin *window, bool fitWidth, bool fitHeight)
{
    window->AddRef();
    window->MoveToEnd();
    window->SetFlag(kFlagRaisable, 0);
    InsertChild(As<ifaces::cIGZWin>(window));
    mChildWindows.insert(CellContent(CellContent::kWindow, column, row, window, nullptr, nullptr));
    PlaceChildWindow(column, row, window, fitWidth, fitHeight);
}

void cGZWinGrid::RemoveChildWindow(int32_t column, int32_t row, cIGZWin *window)
{
    const auto it = mChildWindows.find(CellContent(CellContent::kWindow, column, row, window, nullptr, nullptr));
    if (it == mChildWindows.end()) return;
    mChildWindows.erase(it);
    RemoveChild(As<ifaces::cIGZWin>(window));
    window->Release();
}

void cGZWinGrid::UpdateChildWindowCell(const CellContent *content)
{
    if (content->mType != CellContent::kWindow) return;
    const auto it = std::find_if(mChildWindows.begin(), mChildWindows.end(), [content](const CellContent &child) {
        return child.mType == CellContent::kWindow && child.mObject == content->mObject;
    });
    if (it == mChildWindows.end()) return;
    CellContent &child = const_cast<CellContent &>(*it); // the cell is no part of the set's order
    child.mColumn = content->mColumn;
    child.mRow = content->mRow;
}

cGZRect cGZWinGrid::PlaceInCell(int32_t column, int32_t row, cIGZWin *window, bool fitWidth, bool fitHeight)
{
    cGZRect rect;
    GetCellRect(column, row, &rect);
    rect.left += mCellPadding.left;
    rect.top += mCellPadding.top;
    rect.right -= mCellPadding.right;
    rect.bottom -= mCellPadding.bottom;
    window->SetVisible(1);
    window->MoveTo(rect.left, rect.top);
    if (fitWidth) window->SetWidth(Width(rect));
    if (fitHeight) window->SetHeight(Height(rect));
    return rect;
}

void cGZWinGrid::PlaceChildWindow(int32_t column, int32_t row, cIGZWin *window, bool fitWidth, bool fitHeight)
{
    if (!IsActivated()) return;
    cGZRect visible;
    GetVisibleCells(&visible);
    if (!visible.Contains({column, row})) {
        window->Hide();
        return;
    }
    const cGZRect rect = PlaceInCell(column, row, window, fitWidth, fitHeight);
    window->SetArea(rect.left, rect.top, rect.right, rect.bottom);
}

void cGZWinGrid::PlaceChildWindows()
{
    if (!IsActivated()) return;
    cGZRect visible;
    GetVisibleCells(&visible);
    for (const CellContent &child : mChildWindows) {
        CellContent **held;
        if (child.mType != CellContent::kWindow || !mContents.Find(child.mColumn, child.mRow, &held)) continue;
        const CellContent *const content = *held;
        // DEVIATION(ub-fix): 0x94662c: a content put over a window that ShiftCells left in the way is taken for a window,
        // whatever it is.
        if (!content || content->mType != CellContent::kWindow || !content->mWindow) continue;
        if (visible.Contains({content->mColumn, content->mRow})) {
            PlaceInCell(content->mColumn, content->mRow, content->mWindow, content->mFlags & CellContent::kFitWidth,
                        content->mFlags & CellContent::kFitHeight);
        } else {
            content->mWindow->Hide();
        }
    }
}

// ---- sizes ----

int32_t cGZWinGrid::GetColumnWidth(int32_t column)
{
    LineFormat *format;
    if (mColumnFormats.Find(column, 0, &format)) {
        if (format->mSize != LineFormat::kNoSize) return format->mSize;
        if (format->mAutoSize != LineFormat::kNoSize) return format->mAutoSize;
    } else if (!mContents.CountInColumn(column)) {
        return mDefaultColumnWidth;
    }
    const int32_t width = mDefaultColumnWidth;
    SetColumnAutoWidth(column, 1, width);
    return width;
}

int32_t cGZWinGrid::GetRowHeight(int32_t row)
{
    LineFormat *format;
    if (mRowFormats.Find(0, row, &format)) {
        if (format->mSize != LineFormat::kNoSize) return format->mSize;
        if (format->mAutoSize != LineFormat::kNoSize) return format->mAutoSize;
    } else if (!mContents.CountInLine(row)) {
        return mDefaultRowHeight;
    }

    int32_t height = IsLimited(mRowCount) ? mCellsHeight / mRowCount : mDefaultRowHeight;
    std::vector<ContentMatrix::Item> items(mContents.CountInLine(row));
    if (!items.empty()) mContents.Collect(INT32_MIN, INT32_MAX, row, row, items.data());
    for (const ContentMatrix::Item &item : items)
        height = std::max(height, MeasureCellHeight(item.entry, item.line, item.value));
    SetRowAutoHeight(row, 1, height);
    return height;
}

int32_t cGZWinGrid::MeasureCellHeight(int32_t column, int32_t row, const CellContent *content)
{
    int32_t height = mDefaultRowHeight;
    if (!content) {
        CellContent **held;
        if (mContents.Find(column, row, &held)) content = *held;
    }
    if (content && content->mObject) {
        if (content->mType == CellContent::kWindow) {
            height = content->mWindow->GetHeight();
        } else if (content->mType == CellContent::kImage) {
            height = int32_t(content->mImage->GetHeight());
        } else if (content->mType == CellContent::kText && !content->mText->mString.empty()) {
            const std::string &text = content->mText->mString;
            CellStyle style;
            if (GetCellStyle(column, row, &style) && style.mFont) {
                if (const uint32_t lineHeight = style.mFont->GetLineHeight(0, 0)) {
                    uint32_t lines = 1;
                    if (!(mGridFlags & (kSingleLine | kOverflow)))
                        lines = style.mFont->CountLines(text.c_str(), uint32_t(text.size()), uint32_t(GetColumnWidth(column)));
                    height = int32_t(lines * lineHeight);
                }
            }
        }
    }
    return height + mCellPadding.top + mCellPadding.bottom;
}

namespace {

// How many lines SetColumnAutoWidth and SetRowAutoHeight go through.
int32_t LinesToSize(int32_t first, int32_t count, int32_t limit, bool limited)
{
    if (count != INT32_MAX) return count;
    return limited && limit - 1 < INT32_MAX ? limit - first : INT32_MAX - first;
}

// The measured size of one line of formats, made when it has none yet.
void SetAutoSize(FormatMatrix &formats, int32_t entry, int32_t line, int32_t size)
{
    wingrid::LineFormat *format;
    if (!formats.Find(entry, line, &format)) {
        if (size == wingrid::LineFormat::kNoSize) return;
        const wingrid::LineFormat unset;
        formats.Set(entry, line, &unset, nullptr);
        if (!formats.Find(entry, line, &format)) return;
    }
    format->mAutoSize = int16_t(size);
}

} // namespace

void cGZWinGrid::SetColumnAutoWidth(int32_t first, int32_t count, int32_t width)
{
    if (count == INT32_MAX && width == LineFormat::kNoSize) {
        const FormatMatrix::LineIterator end = mColumnFormats.LineEnd(0);
        for (FormatMatrix::LineIterator it = mColumnFormats.LineBegin(0); !(it == end); ++it.mEntry)
            it.mEntry->second.mValue.mAutoSize = LineFormat::kNoSize;
        return;
    }
    const int32_t lines = LinesToSize(first, count, mColumnCount, IsLimited(mColumnCount));
    for (int32_t i = 0; i != lines; ++i) SetAutoSize(mColumnFormats, first + i, 0, width);
}

void cGZWinGrid::SetRowAutoHeight(int32_t first, int32_t count, int32_t height)
{
    if (count == INT32_MAX && height == LineFormat::kNoSize) {
        const FormatMatrix::ColumnIterator end = mRowFormats.ColumnEnd();
        for (FormatMatrix::ColumnIterator it = mRowFormats.ColumnBegin(0); !(it == end); ++it)
            it.mEntry->mValue.mAutoSize = LineFormat::kNoSize;
        return;
    }
    const int32_t lines = LinesToSize(first, count, mRowCount, IsLimited(mRowCount));
    for (int32_t i = 0; i != lines; ++i) SetAutoSize(mRowFormats, 0, first + i, height);
}

// ---- layout ----

namespace {

// How many lines from `first` up to `end` fit into `available`, the one that fits in part as a fraction of it (nothing
// for less than a twentieth).
template <class SizeOf> float CountFitting(int32_t first, int32_t end, int32_t available, SizeOf sizeOf)
{
    float fitting = 0.0f;
    int32_t used = 0;
    for (int32_t line = first; line < end; ++line) {
        const int32_t before = used;
        used += sizeOf(line);
        if (used > available) {
            const float part = (float(available) - float(before)) / (float(used) - float(before));
            if (std::fabs(part) > 0.05f) fitting += part;
            break;
        }
        fitting += 1.0f;
    }
    return fitting;
}

} // namespace

bool cGZWinGrid::UpdateLayout()
{
    int32_t &depth = ts2_rva_10f4e14;
    if (depth >= 2) return true;
    ++depth;
    if (mLayoutLocks <= 0 && IsActivated()) {
        cGZRect grid, cells;
        GetGridArea(&grid);
        GetCellsArea(&cells);
        mVisibleColumns = 0.0f;
        mGridWidth = Width(grid);
        mGridHeight = Height(grid);
        mCellsWidth = Width(cells);
        mCellsHeight = Height(cells);

        int32_t end = IsLimited(mColumnCount) ? mColumnCount : INT32_MAX;
        if (!(mGridFlags & kFixedColumns)) {
            cGZRect bounds = {};
            GetCellBounds(&bounds);
            if (bounds.right <= end) end = bounds.right + 1;
        }
        mVisibleColumns = CountFitting(mLeftColumn, end, mCellsWidth, [this](int32_t column) { return GetColumnWidth(column); });

        mVisibleRows = 0.0f;
        end = IsLimited(mRowCount) ? mRowCount : INT32_MAX;
        if (!(mGridFlags & kFixedRows)) {
            cGZRect bounds = {};
            GetCellBounds(&bounds);
            if (bounds.bottom <= end) end = bounds.bottom + 1;
        }
        mVisibleRows = CountFitting(mTopRow, end, mCellsHeight, [this](int32_t row) { return GetRowHeight(row); });

        // A scrollbar that came or went changes what fits: once more with it.
        const bool hadVertical = mVerticalScrollbar;
        const bool hadHorizontal = mHorizontalScrollbar;
        DecideScrollbars();
        if (hadVertical != bool(mVerticalScrollbar) || hadHorizontal != bool(mHorizontalScrollbar)) UpdateLayout();
        if (depth == 1) PlaceChildWindows();
    }
    --depth;
    mLayoutDirty = false;
    return true;
}

cIGZWinScrollbar *cGZWinGrid::CreateScrollbar(uint32_t id, uint32_t direction)
{
    return static_cast<cIGZWinScrollbar *>(ControlManager()->CreateScrollbar(id, direction, 0, 100, 0));
}

void cGZWinGrid::AdoptScrollbar(cIGZWinScrollbar *scrollbar, cIGZLegacyImage *image, const cGZRect &imageRect)
{
    if (image) scrollbar->SetImage(wingrid::IsRectEmpty(imageRect) ? image->GetRect() : &imageRect.left, image, 0);
    ifaces::cIGZWin *const focus = GetFocus();
    InsertChild(As<ifaces::cIGZWin>(scrollbar->GetWindow()));
    SetFocusTo(focus);
}

bool cGZWinGrid::CreateScrollbars(bool vertical, bool horizontal)
{
    if (vertical && (mGridFlags & kVerticalScroll) && !mVerticalScrollbar) {
        mVerticalScrollbar = CreateScrollbar(kVerticalScrollbarId, cIGZWinScrollbar::kVertical);
        if (mVerticalScrollbar) AdoptScrollbar(mVerticalScrollbar, mVerticalScrollImage, mVerticalScrollImageRect);
        else ClearFlags(kVerticalScroll);
        mLayoutDirty = true;
    }
    if (horizontal && (mGridFlags & kHorizontalScroll) && !mHorizontalScrollbar) {
        mHorizontalScrollbar = CreateScrollbar(kHorizontalScrollbarId, cIGZWinScrollbar::kHorizontal);
        if (mHorizontalScrollbar) AdoptScrollbar(mHorizontalScrollbar, mHorizontalScrollImage, mHorizontalScrollImageRect);
        else ClearFlags(kHorizontalScroll);
        mLayoutDirty = true;
    }
    return true;
}

bool cGZWinGrid::DestroyScrollbars(bool vertical, bool horizontal)
{
    if (vertical && mVerticalScrollbar) {
        DestroyWindow(As<ifaces::cIGZWin>(mVerticalScrollbar->GetWindow()));
        mVerticalScrollbar->Release();
        mVerticalScrollbar = nullptr;
        mLayoutDirty = true;
    }
    if (horizontal && mHorizontalScrollbar) {
        DestroyWindow(As<ifaces::cIGZWin>(mHorizontalScrollbar->GetWindow()));
        mHorizontalScrollbar->Release();
        mHorizontalScrollbar = nullptr;
        mLayoutDirty = true;
    }
    return true;
}

bool cGZWinGrid::DecideScrollbars()
{
    if (mGridFlags & kVerticalScroll) {
        const bool fixed = mGridFlags & kFixedRows;
        if (fixed && !IsLimited(mRowCount)) {
            CreateScrollbars(true, false);
        } else {
            int32_t rows = mRowCount;
            if (!fixed) {
                cGZRect bounds = {};
                GetCellBounds(&bounds);
                rows = bounds.bottom + 1;
            }
            if (float(rows) > mVisibleRows) CreateScrollbars(true, false);
            else DestroyScrollbars(true, false);
        }
    }
    if (mGridFlags & kHorizontalScroll) {
        // ORIGINAL-BUG: 0x949b5b: whether the columns are fixed and have a limit is asked of the rows.
        const bool fixed = mGridFlags & kFixedRows;
        if (fixed && !IsLimited(mRowCount)) {
            CreateScrollbars(false, true);
        } else {
            int32_t columns = mColumnCount;
            if (!fixed) {
                cGZRect bounds = {};
                GetCellBounds(&bounds);
                columns = bounds.right + 1;
            }
            if (float(columns) > mVisibleColumns) CreateScrollbars(false, true);
            else DestroyScrollbars(false, true);
        }
    }
    if (mVerticalScrollbar || mHorizontalScrollbar) {
        UpdateScrollbarRanges();
        PlaceScrollbars();
    }
    return true;
}

namespace {

// A scrollbar's range for `count` lines of which `visible` fit.
void SetScrollRange(cIGZWinScrollbar *scrollbar, int32_t count, float visible)
{
    const int32_t furthest = std::max(count - int32_t(visible), 0);
    scrollbar->SetRange(0, furthest);
    scrollbar->SetLinePageCount(furthest, int32_t(int64_t(float(count) / visible + 1.0f)));
}

// The same without a limit to the lines.
void SetUnlimitedScrollRange(cIGZWinScrollbar *scrollbar, float visible)
{
    scrollbar->SetRange(0, int32_t(visible));
    scrollbar->SetLinePageCount(INT32_MAX, INT32_MAX);
}

} // namespace

bool cGZWinGrid::UpdateScrollbarRanges()
{
    cGZRect bounds = {-1, -1, -1, -1};
    if (mVerticalScrollbar && mVisibleRows > 0.0f) {
        const bool fixed = mGridFlags & kFixedRows;
        if (fixed && !IsLimited(mRowCount)) {
            SetUnlimitedScrollRange(mVerticalScrollbar, mVisibleRows);
        } else {
            if (!fixed) GetCellBounds(&bounds);
            SetScrollRange(mVerticalScrollbar, fixed ? mRowCount : bounds.bottom + 1, mVisibleRows);
        }
        mVerticalScrollbar->SetValue(mTopRow);
    }
    if (mHorizontalScrollbar && mVisibleColumns != 0.0f) {
        const bool fixed = mGridFlags & kFixedColumns;
        if (fixed && !IsLimited(mColumnCount)) {
            SetUnlimitedScrollRange(mHorizontalScrollbar, mVisibleColumns);
        } else {
            if (!fixed && bounds.left == -1) GetCellBounds(&bounds);
            SetScrollRange(mHorizontalScrollbar, fixed ? mColumnCount : bounds.right + 1, mVisibleColumns);
        }
        mHorizontalScrollbar->SetValue(mLeftColumn);
    }
    return true;
}

bool cGZWinGrid::PlaceScrollbars()
{
    const int32_t frame = mGridFlags & kOuterFrame ? 1 : 0;
    if (mVerticalScrollbar) {
        cIGZWin *const window = WindowOf(mVerticalScrollbar);
        int32_t bottom = GetHeight();
        const int32_t right = GetWidth();
        const int32_t width = window->GetWidth();
        const int32_t left = GetWidth() - width;
        const int32_t top = mGridFlags & kShowColumnHeaders ? mColumnHeaderHeight + mMargins.top + frame : 0;
        if (mHorizontalScrollbar) bottom -= WindowOf(mHorizontalScrollbar)->GetHeight();
        WindowOf(mVerticalScrollbar)->SetArea(left, top, right, bottom);
    }
    if (mHorizontalScrollbar) {
        cIGZWin *const window = WindowOf(mHorizontalScrollbar);
        const int32_t bottom = GetHeight();
        int32_t right = GetWidth();
        const int32_t height = window->GetHeight();
        const int32_t top = GetHeight() - height;
        const int32_t left = mGridFlags & kShowRowHeaders ? mMargins.left + 1 + mRowHeaderWidth + frame : 0;
        if (mVerticalScrollbar) right -= WindowOf(mVerticalScrollbar)->GetWidth();
        WindowOf(mHorizontalScrollbar)->SetArea(left, top, right, bottom);
    }
    return true;
}

void cGZWinGrid::RequestRedraw()
{
    if (mRedrawRequested) return;
    mRedrawRequested = true;
    Invalidate();
}

namespace {

cIGZFont *CountedDefaultFont()
{
    auto *const font = static_cast<cIGZFont *>(ControlManager()->GetFont(cGZWinGrid::kDefaultFontId));
    if (font) font->AddRef();
    return font;
}

void SetIfUnset(uint8_t &value, uint8_t unset, uint8_t standard)
{
    if (value == unset) value = standard;
}

} // namespace

void cGZWinGrid::InitDefaultStyles()
{
    using wingrid::kColorNone;
    const auto setIfNone = [](uint32_t &color, uint32_t standard) {
        if (color == kColorNone) color = standard;
    };
    const auto setIfNoneRGB = [this](uint32_t &color, uint8_t red, uint8_t green, uint8_t blue) {
        if (color == kColorNone) color = ConvertRGBToNative(red, green, blue);
    };

    if (!mCellStyle.mFont) mCellStyle.mFont = CountedDefaultFont();
    const uint32_t black = ConvertRGBToNative(0, 0, 0);
    const uint32_t white = ConvertRGBToNative(0xff, 0xff, 0xff);
    mFrameColor = black;
    mColumnLineColor = 0xff000000;
    mRowLineColor = 0xff000000;
    setIfNone(mCellStyle.mTextColor, black);
    setIfNone(mCellStyle.mBackColor, white);
    setIfNone(mCellStyle.mSelectedTextColor, white);
    setIfNone(mCellStyle.mSelectedBackColor, black);
    setIfNoneRGB(mCellStyle.mDisabledTextColor, 0xc0, 0xc0, 0xc0);
    setIfNone(mCellStyle.mDisabledBackColor, white);
    SetIfUnset(mCellStyle.mWrap, CellStyle::kWrapUnset, 1);
    SetIfUnset(mCellStyle.mHorizontalAlign, CellStyle::kUnset, CellStyle::kLeft);
    SetIfUnset(mCellStyle.mVerticalAlign, CellStyle::kUnset, CellStyle::kTop);
    setIfNone(mCellStyle.mUnidentified20, black);

    if (!mHeaderStyle.mFont) mHeaderStyle.mFont = CountedDefaultFont();
    setIfNone(mHeaderStyle.mTextColor, black);
    setIfNone(mHeaderStyle.mBackColor, white);
    setIfNone(mHeaderStyle.mSelectedTextColor, black);
    setIfNoneRGB(mHeaderStyle.mSelectedBackColor, 0xdc, 0xdc, 0xff);
    setIfNoneRGB(mHeaderStyle.mDisabledTextColor, 0x80, 0x80, 0x80);
    setIfNoneRGB(mHeaderStyle.mDisabledBackColor, 0xdc, 0xdc, 0xdc);
    SetIfUnset(mHeaderStyle.mWrap, CellStyle::kWrapUnset, 1);
    SetIfUnset(mHeaderStyle.mHorizontalAlign, CellStyle::kUnset, CellStyle::kLeft);
    SetIfUnset(mHeaderStyle.mVerticalAlign, CellStyle::kUnset, CellStyle::kMiddle);
    setIfNone(mHeaderStyle.mUnidentified20, black);
}

void cGZWinGrid::TeardownAndDelete()
{
    Teardown();
    delete static_cast<cGZWin *>(this);
}

// ---- keys ----

void cGZWinGrid::MoveSelection(uint32_t key, uint32_t modifiers)
{
    enum Key : uint32_t { kLeft = 0x25, kUp = 0x26, kRight = 0x27, kDown = 0x28 };

    cGZRect bounds = {};
    GetCellBounds(&bounds);
    CellIndex cell = mSelection.empty() ? CellIndex{0, 1} : mSelection.back();
    // One further along `at`: false at the last of a fixed number of lines. (At the last line with contents of a grid
    // without one it stays where it is.)
    const auto further = [this](int32_t &at, int32_t count, uint32_t fixedFlag, int32_t lastUsed) {
        const bool fixed = mGridFlags & fixedFlag;
        const bool unlimited = fixed && !IsLimited(count);
        if (unlimited || at < (fixed ? count - 1 : lastUsed)) {
            ++at;
            return true;
        }
        return !fixed;
    };
    bool moved;
    switch (key) {
    case kLeft:
        moved = cell.column > 0;
        if (moved) --cell.column;
        break;
    case kUp:
        moved = cell.row > 0;
        if (moved) --cell.row;
        break;
    case kRight: moved = further(cell.column, mColumnCount, kFixedColumns, bounds.right); break;
    case kDown: moved = further(cell.row, mRowCount, kFixedRows, bounds.bottom); break;
    default: return;
    }
    if (!moved) {
        PlayEventSound(kSoundNoFurther);
        return;
    }

    const bool extends = modifiers & 1; // Shift
    if (!mSelection.empty() && !extends) mSelection.clear();
    SendGridMessage(kNotifyMoved, &cell);
    SetCellSelected(cell.column, cell.row, true);
    switch (key) {
    case kLeft:
        if (cell.column < mLeftColumn) SetLeftColumn(cell.column);
        break;
    case kUp:
        if (cell.row < mTopRow) SetTopRow(cell.row);
        break;
    case kRight:
        if (float(cell.column) >= float(mLeftColumn) + mVisibleColumns)
            SetLeftColumn(int32_t(float(cell.column) - mVisibleColumns + 1.0f));
        break;
    case kDown:
        if (float(cell.row) >= float(mTopRow) + mVisibleRows) SetTopRow(int32_t(float(cell.row) - mVisibleRows + 1.0f));
        break;
    }
    UpdateScrollbarRanges();
    mLayoutDirty = true;
    RequestRedraw();
}

void cGZWinGrid::ScrollPageColumns(bool back) { ScrollColumns(int32_t(back ? -mVisibleColumns : mVisibleColumns)); }
void cGZWinGrid::ScrollPageRows(bool back) { ScrollRows(int32_t(back ? -mVisibleRows : mVisibleRows)); }
void cGZWinGrid::PageDown() { ScrollPageRows(false); }
void cGZWinGrid::PageLeft() { ScrollPageColumns(true); }
void cGZWinGrid::PageRight() { ScrollPageColumns(false); }
void cGZWinGrid::PageUp() { ScrollPageRows(true); }

void cGZWinGrid::SendGridMessage(uint32_t id, const void *detail)
{
    WindowMessage message;
    message.id = id;
    message.object = static_cast<cIGZWinGrid *>(this);
    message.object2 = const_cast<void *>(detail);
    message.param3 = 0;
    SendMessageStruct(FocusFallback(), &message);
}

// ---- hook entry points ----

wingrid::CellStyle *__fastcall cGZWinGridAdapters::ConstructStyle(void *memory) { return ::new (memory) wingrid::CellStyle; }
wingrid::LineFormat *__fastcall cGZWinGridAdapters::ConstructFormat(void *memory)
{
    return ::new (memory) wingrid::LineFormat;
}
wingrid::LineFormat *__fastcall cGZWinGridAdapters::ConstructFormatFrom(void *memory, void *,
                                                                        const wingrid::CellStyle *style)
{
    return ::new (memory) wingrid::LineFormat(*style);
}
wingrid::GridHit *__fastcall cGZWinGridAdapters::ConstructHit(void *memory) { return ::new (memory) wingrid::GridHit; }
wingrid::CellContent *__fastcall cGZWinGridAdapters::ConstructContent(void *memory, void *, uint32_t type,
                                                                      int32_t column, int32_t row, void *object,
                                                                      wingrid::CellStyle *style, void *userData)
{
    return ::new (memory) wingrid::CellContent(type, column, row, object, style, userData);
}
cRZString *__fastcall cGZWinGridAdapters::ConstructString(void *memory, void *, const char *text, uint32_t length)
{
    return ::new (memory) cRZString(text, length);
}
void *__cdecl cGZWinGridAdapters::NewContent(uint32_t size) { return wingrid::CellContent::operator new(size); }
void *__cdecl cGZWinGridAdapters::NewStyle(uint32_t size) { return wingrid::CellStyle::operator new(size); }
void __cdecl cGZWinGridAdapters::DeleteContent(void *content) { wingrid::CellContent::operator delete(content); }
void __cdecl cGZWinGridAdapters::DeleteStyle(void *style) { wingrid::CellStyle::operator delete(style); }
bool __fastcall cGZWinGridAdapters::IsRectEmpty(const cGZRect *rect) { return wingrid::IsRectEmpty(*rect); }
bool __fastcall cGZWinGridAdapters::UniteRects(cGZRect *out, void *, const cGZRect *a, const cGZRect *b)
{
    return wingrid::UniteRects(out, *a, *b);
}
bool __fastcall cGZWinGridAdapters::FindEntry(ContentMatrix::Line *line, void *, int32_t entry, ContentMatrix::Entry **out)
{
    return ContentMatrix::FindEntry(*line, entry, out);
}
