#include "gz/HTMLTableElements.h"

#include "gz/cRZCursor.h" // GetGraphicSystem
#include "ifaces/cIGZGraphicSystem.h"
#include "gz/TiledBlit.h" // TileBlit

#include <algorithm>

namespace {

constexpr int32_t kMostPasses = 8;
constexpr uint32_t kLockForImage = 0x8010;
constexpr uint32_t kLockForFill = 0x8001;
constexpr uint8_t kLightGrey = 0xc6;
constexpr uint8_t kDarkGrey = 0x8c;

int32_t Width(const cGZRect &rect) { return rect.right - rect.left; }
int32_t Height(const cGZRect &rect) { return rect.bottom - rect.top; }

void Shrink(cGZRect &rect, int32_t by)
{
    rect.left += by;
    rect.top += by;
    rect.right -= by;
    rect.bottom -= by;
}

uint32_t NativeGrey(uint8_t level)
{
    return GetGraphicSystem()->ConvertRGBToNative(level, level, level);
}

// The border along the inside of a rectangle.
void DrawBorder(cIGZBuffer *buffer, const cGZRect &rect, int32_t thickness, uint32_t topLeft, uint32_t bottomRight)
{
    buffer->DrawLine(rect.left, rect.top, rect.right, rect.top, topLeft, thickness);
    buffer->DrawLine(rect.left, rect.top, rect.left, rect.bottom, topLeft, thickness);
    buffer->DrawLine(rect.right - thickness, rect.top, rect.right - thickness, rect.bottom, bottomRight, thickness);
    buffer->DrawLine(rect.left, rect.bottom - thickness, rect.right, rect.bottom - thickness, bottomRight, thickness);
}

// The background of a table, a row or a cell: its image, else its colour, else nothing.
void DrawBackground(cIGZBuffer *buffer, const cGZRect &rect, cIGZBuffer *image, bool hasColor, uint32_t color)
{
    if (image) {
        if (!buffer->Lock(kLockForImage)) return;
        TileBlit(buffer, image, image->GetBoundsPtr(), &rect, 0, 0, nullptr);
        buffer->Unlock(kLockForImage);
    } else if (hasColor) {
        if (!buffer->Lock(kLockForFill)) return;
        buffer->FillRect(color, &rect, nullptr);
        buffer->Unlock(kLockForFill);
    }
}

} // namespace

// --- cHTMLTABLE ----------------------------------------------------------------------------------------------------

cHTMLTABLE::cHTMLTABLE()
    : cHTMLContainerElement(kTable), mBorder(0), mWidth{kNoLength, 0}, mCellPadding{kNoLength, 0},
      mCellSpacing{kNoLength, 0}, mBackgroundColor(0), mHasBackgroundColor(false), mLightBorderColor(0),
      mHasLightBorderColor(false), mDarkBorderColor(0), mHasDarkBorderColor(false), mSource(nullptr)
{
}

cHTMLTABLE::~cHTMLTABLE() noexcept
{
    if (mSource) mSource->CancelImage(this);
}

void cHTMLTABLE::ListChildren(std::vector<cHTMLElement *> *children)
{
    children->assign(mRows.begin(), mRows.end());
}

void cHTMLTABLE::SetImageSource(cHTMLImageSource *source)
{
    mSource = source;
}

bool cHTMLTABLE::SetImage(cIGZBuffer *image, const cRZString *, uint32_t)
{
    mImage = image;
    mSource = nullptr;
    return false;
}

void cHTMLTABLE::SetBorder(const cRZString &text)
{
    htmltext::ParseNumber(text, &mBorder);
}

void cHTMLTABLE::SetWidth(const cRZString &text)
{
    htmltext::ParseLength(text, &mWidth);
}

void cHTMLTABLE::SetColor(const cRZString &text, uint32_t *color, bool *isSet)
{
    *color = htmltext::ParseNativeColor(text);
    *isSet = true;
}

void cHTMLTABLE::SetBackgroundURL(const cRZString &text)
{
    mBackgroundURL = new cRZString(text);
}

int32_t cHTMLTABLE::GetCellInset() const
{
    const int32_t border = mBorder > 0 ? 1 : 0;
    return border + static_cast<int32_t>(mCellPadding.value);
}

uint32_t cHTMLTABLE::GetLightBorderColor() const
{
    return mHasLightBorderColor ? mLightBorderColor : NativeGrey(kLightGrey);
}

uint32_t cHTMLTABLE::GetDarkBorderColor() const
{
    return mHasDarkBorderColor ? mDarkBorderColor : NativeGrey(kDarkGrey);
}

int32_t cHTMLTABLE::CountColumns() const
{
    size_t most = 0;
    for (const cHTMLTR *row : mRows) most = std::max(most, row->mCells.size());
    return static_cast<int32_t>(most);
}

void cHTMLTABLE::AddGivenWidth(int32_t column, int32_t width)
{
    Column &place = mColumns[column];
    place.givenMaximum = std::max(place.givenMaximum, width);
    place.givenMinimum = std::min(place.givenMinimum, width);
}

void cHTMLTABLE::AddContentWidth(int32_t column, int32_t width)
{
    Column &place = mColumns[column];
    place.content = std::max(place.content, width);
}

void cHTMLTABLE::RaiseMaximum(int32_t column, int32_t width)
{
    Column &place = mColumns[column];
    place.maximum = std::max({place.maximum, width, place.minimum});
}

void cHTMLTABLE::RaiseMinimum(int32_t column, int32_t width)
{
    Column &place = mColumns[column];
    place.minimum = std::max(place.minimum, width);
    place.maximum = std::max(place.maximum, place.minimum);
}

void cHTMLTABLE::AddRowHeight(int32_t row, int32_t height)
{
    Row &place = mRowPlaces[row];
    place.height = std::max(place.height, height);
}

int32_t cHTMLTABLE::SpreadColumns(int32_t left, int32_t extra, int32_t stretch)
{
    int32_t used = 0;
    for (Column &column : mColumns) {
        int32_t growth = 0;
        if (column.stretch > 0) {
            growth = (column.stretch * extra + stretch - 1) / stretch; // rounded up
            stretch -= column.stretch;
            extra -= growth;
        }
        const int32_t width = std::min(column.minimum + growth, column.maximum);
        column.left = left;
        column.right = left + width;
        left = column.right + static_cast<int32_t>(mCellSpacing.value);
        used += width;
    }
    return used;
}

int32_t cHTMLTABLE::WidenColumns(int32_t width, int32_t used)
{
    const auto isOpen = [](const Column &column) { return column.givenMaximum < column.givenMinimum; };
    const auto openCount = static_cast<int32_t>(std::count_if(mColumns.begin(), mColumns.end(), isOpen));
    int32_t seen = 0;
    int32_t shift = 0;
    for (Column &column : mColumns) {
        column.left += shift;
        if (isOpen(column)) {
            const bool isLast = ++seen == openCount;
            shift += isLast ? width - used - shift : (width - used) / openCount;
        }
        column.right += shift;
    }
    return used + shift;
}

void cHTMLTABLE::PlaceRows(int32_t top)
{
    for (Row &row : mRowPlaces) {
        row.top = top;
        row.bottom = top + row.height;
        top = row.bottom + static_cast<int32_t>(mCellSpacing.value);
    }
}

bool cHTMLTABLE::ContentFits() const
{
    return std::none_of(mColumns.begin(), mColumns.end(),
                        [](const Column &column) { return column.content > column.right - column.left; });
}

void cHTMLTABLE::Layout(cHTMLLayout *layout)
{
    layout->Flush(true);

    const auto rowCount = static_cast<int32_t>(mRows.size());
    const int32_t columnCount = CountColumns();
    const int32_t space = layout->mRight - layout->mLeft;
    const auto border = static_cast<int32_t>(mBorder);
    const auto spacing = static_cast<int32_t>(mCellSpacing.value);
    const int32_t left = layout->mX - layout->mArea.left + layout->mView.left;
    const int32_t top = layout->mY - layout->mArea.top + layout->mView.top;

    mRowPlaces.assign(rowCount, Row{});
    mColumns.assign(columnCount, Column{});
    for (Column &column : mColumns) column.givenMinimum = space;
    for (int32_t row = 0; row < rowCount; ++row) {
        mRows[row]->LayoutCells(layout, row, false, cHTMLTR::Pass::kNaturalWidth);
    }

    const int32_t frame = 2 * border + (columnCount + 1) * spacing; // all that is not in a column
    for (int32_t pass = 0; pass < kMostPasses; ++pass) {
        int32_t minimum = 0;
        int32_t stretch = 0;
        for (Column &column : mColumns) {
            column.content = 0;
            column.stretch = std::max(column.maximum - column.minimum, 0);
            minimum += column.minimum;
            stretch += column.stretch;
        }

        int32_t width = space - frame;
        int32_t given = 0;
        if (mWidth.isPercent != kNoLength) {
            const auto value = static_cast<int32_t>(mWidth.value);
            // ORIGINAL-BUG: 0x98ac4d takes the frame off a percentage a second time, so a table of 100% is too narrow
            width = (mWidth.isPercent == 1 ? static_cast<int32_t>(static_cast<float>(value * width) / 100.0f) : value) - frame;
            given = std::max(width, 0);
        }
        width = std::max(width, 0);

        int32_t used = SpreadColumns(left + border + spacing, std::max(width - minimum, 0), stretch);
        if (used < given) used = WidenColumns(width, used);

        PlaceRows(top + border + spacing);
        for (int32_t row = 0; row < rowCount; ++row) {
            mRowPlaces[row].height = 0;
            mRows[row]->LayoutCells(layout, row, false, cHTMLTR::Pass::kFit);
        }
        // Content that did not fit has raised its column's minimum; the next pass takes that into account.
        if (ContentFits() || used > width || stretch == 0) break;
    }

    PlaceRows(top + border + spacing);
    for (int32_t row = 0; row < rowCount; ++row) {
        layout->mY = mRowPlaces[row].top - layout->mView.top + layout->mArea.top;
        mRows[row]->LayoutCells(layout, row, true, cHTMLTR::Pass::kPlace);
    }

    mHasBounds = true;
    mBounds.left = left;
    mBounds.top = top;
    mBounds.right = (columnCount ? mColumns.back().right : left) + border + spacing;
    mBounds.bottom = (rowCount ? mRowPlaces.back().bottom : top) + border + spacing;
    mLaidOut = true;
    layout->mY = mBounds.bottom - layout->mView.top + layout->mArea.top;
}

void cHTMLTABLE::Draw(cHTMLLayout *layout)
{
    if (!mLaidOut) Layout(layout);
    cGZRect rect;
    layout->ToWindow(&mBounds, &rect);
    if (const auto border = static_cast<int32_t>(mBorder)) {
        const uint32_t light = GetLightBorderColor();
        const uint32_t dark = GetDarkBorderColor();
        DrawBorder(layout->mBuffer, rect, border, light, dark);
        Shrink(rect, border);
    }
    DrawBackground(layout->mBuffer, rect, mImage.Get(), mHasBackgroundColor, mBackgroundColor);
    DrawChildren(layout);
}

// --- cHTMLTR -------------------------------------------------------------------------------------------------------

cHTMLTR::cHTMLTR()
    : cHTMLContainerElement(kTableRow), mTable(nullptr), mBackgroundColor(0), mHasBackgroundColor(false), mSource(nullptr)
{
}

cHTMLTR::~cHTMLTR() noexcept
{
    if (mSource) mSource->CancelImage(this);
}

void cHTMLTR::ListChildren(std::vector<cHTMLElement *> *children)
{
    children->assign(mCells.begin(), mCells.end());
}

void cHTMLTR::SetImageSource(cHTMLImageSource *source)
{
    mSource = source;
}

bool cHTMLTR::SetImage(cIGZBuffer *image, const cRZString *, uint32_t)
{
    mImage = image;
    mSource = nullptr;
    return false;
}

void cHTMLTR::SetBackgroundColor(const cRZString &text)
{
    SetNativeBackgroundColor(htmltext::ParseNativeColor(text));
}

void cHTMLTR::SetNativeBackgroundColor(uint32_t color)
{
    mBackgroundColor = color;
    mHasBackgroundColor = true;
}

bool cHTMLTR::GetBackgroundColor(uint32_t *color) const
{
    *color = mBackgroundColor;
    return mHasBackgroundColor;
}

void cHTMLTR::SetBackgroundURL(const cRZString &text)
{
    mBackgroundURL = new cRZString(text);
}

void cHTMLTR::LayoutCells(cHTMLLayout *layout, int32_t row, bool fillRow, Pass pass)
{
    const auto cellCount = static_cast<int32_t>(mCells.size());
    const int32_t windowX = layout->mArea.left - layout->mView.left;
    const int32_t windowY = layout->mArea.top - layout->mView.top;

    if (pass == Pass::kNaturalWidth) {
        for (int32_t column = 0; column < cellCount; ++column) {
            cHTMLTD *const cell = mCells[column];
            mLayout.ContinueFrom(*layout);
            if (!cell->HasNoPixelWidth()) {
                const auto given = static_cast<int32_t>(cell->mWidth.value);
                mTable->AddGivenWidth(column, given);
                mTable->RaiseMinimum(column, given);
                mLayout.PushLeft(windowX, cHTMLLayout::kForever);
                mLayout.PushRight(windowX + given, cHTMLLayout::kForever);
                mLayout.mX = windowX;
            }
            cell->Layout(&mLayout);
            mTable->AddRowHeight(row, Height(cell->mBounds));
            mTable->RaiseMaximum(column, Width(cell->mBounds));
        }
        return;
    }

    const int32_t top = mTable->mRowPlaces[row].top + windowY;
    const int32_t bottom = mTable->mRowPlaces[row].bottom + windowY;
    mHasBounds = false;
    mBounds = {};
    for (int32_t column = 0; column < cellCount; ++column) {
        cHTMLTD *const cell = mCells[column];
        const cHTMLTABLE::Column &place = mTable->mColumns[column];
        const cGZRect rect{place.left + windowX, top, place.right + windowX, bottom};
        mLayout.ContinueFrom(*layout);
        mLayout.PushLeft(rect.left, cHTMLLayout::kForever);
        mLayout.PushRight(rect.right, cHTMLLayout::kForever);
        mLayout.mX = rect.left;
        mLayout.mY = rect.top;
        if (fillRow) {
            cell->LayoutIn(&mLayout, &rect);
        } else {
            cell->Layout(&mLayout);
        }
        const int32_t width = Width(cell->mBounds);
        mTable->AddRowHeight(row, Height(cell->mBounds));
        mTable->AddContentWidth(column, width);
        if (width > Width(rect)) mTable->RaiseMinimum(column, width);
        AddBounds(cell->mBounds);
    }
    mLaidOut = true;
}

void cHTMLTR::Draw(cHTMLLayout *layout)
{
    cGZRect rect;
    layout->ToWindow(&mBounds, &rect);
    DrawBackground(layout->mBuffer, rect, mImage.Get(), mHasBackgroundColor, mBackgroundColor);
    DrawChildren(layout);
}

// --- cHTMLTD -------------------------------------------------------------------------------------------------------

cHTMLTD::cHTMLTD()
    : cHTMLContainerElement(kTableCell), mRow(nullptr), mVerticalAlignment(VerticalAlignment::kNone), mWidth{kNoLength, 0},
      mBackgroundColor(0), mHasBackgroundColor(false), mNoWrap(false), mSource(nullptr)
{
}

cHTMLTD::~cHTMLTD() noexcept
{
    if (mSource) mSource->CancelImage(this);
}

bool cHTMLTD::HasNoPixelWidth() const
{
    return mWidth.isPercent != 0;
}

void cHTMLTD::SetImageSource(cHTMLImageSource *source)
{
    mSource = source;
}

bool cHTMLTD::SetImage(cIGZBuffer *image, const cRZString *, uint32_t)
{
    mImage = image;
    mSource = nullptr;
    return false;
}

void cHTMLTD::SetBackgroundColor(const cRZString &text)
{
    SetNativeBackgroundColor(htmltext::ParseNativeColor(text));
}

void cHTMLTD::SetNativeBackgroundColor(uint32_t color)
{
    mBackgroundColor = color;
    mHasBackgroundColor = true;
}

void cHTMLTD::SetBackgroundURL(const cRZString &text)
{
    mBackgroundURL = new cRZString(text);
}

void cHTMLTD::SetNoWrap(const cRZString &)
{
    mNoWrap = true;
}

void cHTMLTD::LayoutContent(cHTMLLayout *layout)
{
    const int32_t inset = mRow->mTable->GetCellInset();
    layout->mX += inset;
    layout->mY += inset;
    // ORIGINAL-BUG: 0x98af89 leaves mNextLeft alone, so only the first line of a cell keeps off its left edge
    layout->mLeft += inset;
    layout->mRight -= inset;
    LayoutChildren(layout);
    layout->Flush(true);
    mHasBounds = false;
    mBounds = {};
    FinishContent();
}

void cHTMLTD::FinishContent()
{
    FinishChildren();
    Shrink(mBounds, -mRow->mTable->GetCellInset());
}

void cHTMLTD::WidenToGiven(cHTMLLayout *layout)
{
    if (HasNoPixelWidth()) return;
    if (!mHasBounds) {
        const cGZRect start{layout->mX, layout->mY, layout->mX + 1, layout->mY + 1};
        layout->ToDocument(&start, &mBounds);
        mHasBounds = true;
    }
    const int32_t width = static_cast<int32_t>(mWidth.value) + 2 * mRow->mTable->GetCellInset();
    mBounds.right = std::max(mBounds.right, mBounds.left + width);
}

void cHTMLTD::Layout(cHTMLLayout *layout)
{
    LayoutContent(layout);
    WidenToGiven(layout);
}

void cHTMLTD::LayoutIn(cHTMLLayout *layout, const cGZRect *cell)
{
    LayoutContent(layout);
    cGZRect inPage;
    layout->ToDocument(cell, &inPage);
    AddBounds(inPage);
    WidenToGiven(layout);
}

void cHTMLTD::Draw(cHTMLLayout *layout)
{
    const cHTMLTABLE &table = *mRow->mTable;
    cGZRect rect;
    layout->ToWindow(&mBounds, &rect);
    if (table.mBorder) {
        // Sunk into the table: the other way round than its own border.
        const uint32_t light = table.GetLightBorderColor();
        const uint32_t dark = table.GetDarkBorderColor();
        DrawBorder(layout->mBuffer, rect, 1, dark, light);
        Shrink(rect, 1);
    }
    DrawBackground(layout->mBuffer, rect, mImage.Get(), mHasBackgroundColor, mBackgroundColor);

    const auto padding = static_cast<int32_t>(table.mCellPadding.value);
    Shrink(rect, padding);
    cHTMLLayout content(*layout);
    content.PushLeft(rect.left, cHTMLLayout::kForever);
    content.PushRight(rect.right, cHTMLLayout::kForever);
    content.EndLine(padding);
    DrawChildren(&content);
    content.Flush(true);
}
