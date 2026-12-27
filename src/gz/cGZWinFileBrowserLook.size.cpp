// cGZWinFileBrowser's look as it is set from outside: the columns, the fonts and colours of the lists, the pictures and the
// background. What the list of files shows is only redone when the control is drawn next (RefillFiles).
#include "gz/cGZWinFileBrowser.h"

#include "gz/cGZWinCtrlMgr.h"
#include "gz/cIGZFont.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinText.h"
#include "ifaces/cIGZWin.h"
#include "rz/MiscHelpersB.h"

#include <algorithm>

namespace {

constexpr uint32_t kDefaultFontId = 0x68963c4c; // the control manager's

// Keeps a counted object in place of another. False when it is the same one.
template <class Object> bool Replace(Object *&held, Object *object)
{
    if (object == held) return false;
    if (object) object->AddRef();
    if (held) held->Release();
    held = object;
    return true;
}

// The control manager's font for a style's id; not counted.
cIGZFont *FindFont(uint32_t id)
{
    auto *const controls = static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB());
    return static_cast<cIGZFont *>(controls->GetFont(id ? id : kDefaultFontId));
}

} // namespace

void cGZWinFileBrowser::RefillFiles()
{
    mFilesDirty = true;
    Invalidate();
}

// ---- the pictures ----

// 0x967e77
void cGZWinFileBrowser::SetIcon(uint32_t icon, cIGZBuffer *image)
{
    if (icon < winfilebrowser::kListIconCount) Replace(mIcons[icon], image);
}

// 0x967773
void cGZWinFileBrowser::SetButtonImage(uint32_t button, cIGZBuffer *strip)
{
    cIGZWinBtn *const buttons[winfilebrowser::kButtonImageCount] = {mOkButton, mCancelButton, mUpFolderButton, mNewFolderButton};
    if (button >= winfilebrowser::kButtonImageCount || !Replace(mButtonImages[button], strip)) return;
    if (buttons[button]) buttons[button]->SetImageResource(As<cIGZLegacyImage>(strip));
}

// ---- the order and the columns of the list of files ----

// 0x965eb3
bool cGZWinFileBrowser::GetFileSort(uint32_t *files, uint32_t *second)
{
    *files = mOrder.mFiles;
    *second = mOrder.mSecond;
    return true;
}

// 0x967d1e
bool cGZWinFileBrowser::SetFileSort(uint32_t files, uint32_t second)
{
    mOrder.mFiles = files;
    mOrder.mSecond = second;
    RefillFiles();
    return true;
}

// 0x965da8
bool cGZWinFileBrowser::GetFolderSort(uint32_t *folders)
{
    *folders = mOrder.mFolders;
    return true;
}

// 0x967ae1
bool cGZWinFileBrowser::SetFolderSort(uint32_t folders)
{
    mOrder.mFolders = folders;
    RefillFiles();
    return true;
}

// 0x965e17
bool cGZWinFileBrowser::GetColumns(uint32_t *first, uint32_t *second, uint32_t *third)
{
    uint32_t columns[] = {kGapColumn, kGapColumn, kGapColumn};
    uint32_t count = uint32_t(std::size(columns));
    GetColumnOrder(columns, &count);
    *first = columns[0];
    *second = columns[1];
    *third = columns[2];
    return true;
}

// 0x965e5e
bool cGZWinFileBrowser::GetColumnOrder(uint32_t *columns, uint32_t *count)
{
    std::fill_n(columns, *count, uint32_t(kGapColumn));
    *count = std::min(*count, uint32_t(mColumnCount));
    for (uint32_t column = 0; column < kColumnCount; ++column) {
        const winfilebrowser::ColumnPlace &place = mColumns[column];
        if (place.mVisible && uint32_t(place.mColumn) < *count) columns[place.mColumn] = column;
    }
    return true;
}

// 0x967c31
bool cGZWinFileBrowser::SetColumns(uint32_t first, uint32_t second, uint32_t third)
{
    const uint32_t columns[] = {first, second, third};
    return SetColumnOrder(columns, uint32_t(std::size(columns)));
}

// 0x967c5b
bool cGZWinFileBrowser::SetColumnOrder(const uint32_t *columns, uint32_t count)
{
    for (winfilebrowser::ColumnPlace &place : mColumns) {
        place.mVisible = false;
        place.mColumn = -1;
    }
    for (uint32_t i = 0; i < count; ++i) {
        if (columns[i] >= kColumnCount) continue;
        mColumns[columns[i]].mVisible = true;
        mColumns[columns[i]].mColumn = int32_t(i);
    }
    mColumnCount = int32_t(count);

    const bool valid = count != 0 && mColumns[kNameColumn].mVisible;
    if (!valid) {
        mColumns[kIconColumn].mVisible = true;
        mColumns[kIconColumn].mColumn = 0;
        mColumns[kNameColumn].mVisible = true;
        mColumns[kNameColumn].mColumn = 1;
        mColumnCount = 2;
    }
    RefillFiles();
    return valid;
}

// ---- the styles ----

bool cGZWinFileBrowser::SetStyleFont(CellStyle &style, cIGZFont *font)
{
    if (Replace(style.mFont, font)) RefillFiles();
    return true;
}

bool cGZWinFileBrowser::SetStyleColor(CellStyle &style, uint32_t index, uint32_t color)
{
    style.Color(index) = color;
    RefillFiles();
    return true;
}

bool cGZWinFileBrowser::SetStyleAlign(CellStyle &style, uint32_t align)
{
    style.mHorizontalAlign = uint8_t(align);
    RefillFiles();
    return true;
}

bool cGZWinFileBrowser::NeedsFontNow(uint32_t &heldId, uint32_t id, const CellStyle &style)
{
    if (id == heldId) return false;
    heldId = id;
    return IsActivated() || style.mFont;
}

// 0x96604e
cIGZFont *cGZWinFileBrowser::GetNameFont() { return mNameStyle.mFont; }

// 0x966055
bool cGZWinFileBrowser::GetNameFontId(uint32_t *id)
{
    *id = mNameFontId;
    return true;
}

// 0x966025
bool cGZWinFileBrowser::GetNameColorRGB(uint32_t index, uint32_t *rgb)
{
    *rgb = ColorToRGB(GetNameColor(index));
    return true;
}

// 0x966017
uint32_t cGZWinFileBrowser::GetNameColor(uint32_t index) { return mNameStyle.Color(index); }

// 0x96600f
int32_t cGZWinFileBrowser::GetNameAlign() { return int8_t(mNameStyle.mHorizontalAlign); }

// 0x96805f
bool cGZWinFileBrowser::SetNameFont(cIGZFont *font) { return SetStyleFont(mNameStyle, font); }

// 0x9680a8
bool cGZWinFileBrowser::SetNameFontId(uint32_t id)
{
    if (NeedsFontNow(mNameFontId, id, mNameStyle)) SetNameFont(FindFont(id));
    return true;
}

// 0x968038
bool cGZWinFileBrowser::SetNameColorRGB(uint32_t index, uint32_t rgb) { return SetNameColor(index, ColorFromRGB(rgb)); }

// 0x968012
bool cGZWinFileBrowser::SetNameColor(uint32_t index, uint32_t color) { return SetStyleColor(mNameStyle, index, color); }

// 0x967ff1
bool cGZWinFileBrowser::SetNameAlign(uint32_t align) { return SetStyleAlign(mNameStyle, align); }

// Slot 54, folded with other classes' getters (0x5fd7a4).
cIGZFont *cGZWinFileBrowser::GetExtensionFont() { return mExtensionStyle.mFont; }

// 0x9662c7
bool cGZWinFileBrowser::GetExtensionFontId(uint32_t *id)
{
    *id = mExtensionFontId;
    return true;
}

// 0x96629e
bool cGZWinFileBrowser::GetExtensionColorRGB(uint32_t index, uint32_t *rgb)
{
    *rgb = ColorToRGB(GetExtensionColor(index));
    return true;
}

// 0x966290
uint32_t cGZWinFileBrowser::GetExtensionColor(uint32_t index) { return mExtensionStyle.Color(index); }

// 0x966288
int32_t cGZWinFileBrowser::GetExtensionAlign() { return int8_t(mExtensionStyle.mHorizontalAlign); }

// 0x96837f
bool cGZWinFileBrowser::SetExtensionFont(cIGZFont *font) { return SetStyleFont(mExtensionStyle, font); }

// 0x9683c8
bool cGZWinFileBrowser::SetExtensionFontId(uint32_t id)
{
    if (NeedsFontNow(mExtensionFontId, id, mExtensionStyle)) SetExtensionFont(FindFont(id));
    return true;
}

// 0x968358
bool cGZWinFileBrowser::SetExtensionColorRGB(uint32_t index, uint32_t rgb)
{
    return SetExtensionColor(index, ColorFromRGB(rgb));
}

// 0x968332
bool cGZWinFileBrowser::SetExtensionColor(uint32_t index, uint32_t color) { return SetStyleColor(mExtensionStyle, index, color); }

// 0x968311
bool cGZWinFileBrowser::SetExtensionAlign(uint32_t align) { return SetStyleAlign(mExtensionStyle, align); }

// 0x965df8
cIGZFont *cGZWinFileBrowser::GetDriveFont() { return mDriveStyle.mFont; }

// 0x965dff
bool cGZWinFileBrowser::GetDriveFontId(uint32_t *id)
{
    *id = mDriveFontId;
    return true;
}

// 0x965dcf
bool cGZWinFileBrowser::GetDriveColorRGB(uint32_t index, uint32_t *rgb)
{
    *rgb = ColorToRGB(GetDriveColor(index));
    return true;
}

// 0x965dc1
uint32_t cGZWinFileBrowser::GetDriveColor(uint32_t index) { return mDriveStyle.Color(index); }

// 0x965db9
int32_t cGZWinFileBrowser::GetDriveAlign() { return int8_t(mDriveStyle.mHorizontalAlign); }

// 0x967b70
bool cGZWinFileBrowser::SetDriveFont(cIGZFont *font) { return SetStyleFont(mDriveStyle, font); }

// 0x967bb9
bool cGZWinFileBrowser::SetDriveFontId(uint32_t id)
{
    if (NeedsFontNow(mDriveFontId, id, mDriveStyle)) SetDriveFont(FindFont(id));
    return true;
}

// 0x967b49
bool cGZWinFileBrowser::SetDriveColorRGB(uint32_t index, uint32_t rgb) { return SetDriveColor(index, ColorFromRGB(rgb)); }

// 0x967b23
bool cGZWinFileBrowser::SetDriveColor(uint32_t index, uint32_t color) { return SetStyleColor(mDriveStyle, index, color); }

// 0x967b02
bool cGZWinFileBrowser::SetDriveAlign(uint32_t align) { return SetStyleAlign(mDriveStyle, align); }

// 0x965fae: the name's, as slot 89 gives all of them the same.
bool cGZWinFileBrowser::GetSelectedColors(uint32_t *text, uint32_t *background)
{
    *text = mNameStyle.mSelectedTextColor;
    *background = mNameStyle.mSelectedBackColor;
    return true;
}

// 0x967e28
bool cGZWinFileBrowser::SetSelectedColors(uint32_t text, uint32_t background)
{
    for (CellStyle *style : {&mNameStyle, &mExtensionStyle, &mIconStyle, &mDriveStyle}) {
        style->mSelectedTextColor = text;
        style->mSelectedBackColor = background;
    }
    RefillFiles();
    return true;
}

// 0x965d7c
cIGZFont *cGZWinFileBrowser::GetDefaultFont() { return mFont; }

// 0x967a5e
bool cGZWinFileBrowser::SetDefaultFont(cIGZFont *font)
{
    // ORIGINAL-BUG: 0x967a62 neither counts the font nor lets the last one go, though Teardown releases it (0x968569).
    mFont = font;
    RefillFiles();
    return true;
}

// ---- sizes ----

// 0x965fcb
int32_t cGZWinFileBrowser::GetIconColumnWidth() { return mColumns[kIconColumn].mWidth; }

// 0x967eba
bool cGZWinFileBrowser::SetIconColumnWidth(int32_t width)
{
    mColumns[kIconColumn].mWidth = width;
    RefillFiles();
    return true;
}

// 0x966281
int32_t cGZWinFileBrowser::GetExtensionColumnWidth() { return mColumns[kExtensionColumn].mWidth; }

// 0x9682f0
bool cGZWinFileBrowser::SetExtensionColumnWidth(int32_t width)
{
    mColumns[kExtensionColumn].mWidth = width;
    RefillFiles();
    return true;
}

// Slot 78, folded with other classes' getters (0x534030).
int32_t cGZWinFileBrowser::GetRowHeight() { return mRowHeight; }

// 0x96816b
bool cGZWinFileBrowser::SetRowHeight(int32_t height)
{
    mRowHeight = height;
    RefillFiles();
    return true;
}

// 0x965e10
uint32_t cGZWinFileBrowser::GetVisibleDrives() { return mVisibleDrives; }

// 0x967c15
bool cGZWinFileBrowser::SetVisibleDrives(uint32_t rows)
{
    constexpr uint32_t kFewestVisibleDrives = 4;
    mVisibleDrives = std::max(rows, kFewestVisibleDrives);
    return true;
}

// ---- lines and outline ----

uint32_t cGZWinFileBrowser::NativeLineColor(bool hidden, uint32_t rgb)
{
    return hidden ? wingrid::kColorNone : ColorFromRGB(rgb);
}

void cGZWinFileBrowser::UpdateLineColors()
{
    if (mFileGrid) {
        const uint32_t row = NativeLineColor(mHidesRowLines, mRowLineColor);
        const uint32_t column = NativeLineColor(mHidesColumnLines, mColumnLineColor);
        mFileGrid->SetLineColors(column, row);
    }
    RefillFiles();
}

// 0x965fd2
bool cGZWinFileBrowser::GetRowLines(bool *hidden, uint32_t *color)
{
    *color = ColorFromRGB(mRowLineColor);
    *hidden = mHidesRowLines;
    return true;
}

// 0x967edb
bool cGZWinFileBrowser::SetRowLines(bool hidden, uint32_t color)
{
    mHidesRowLines = hidden;
    mRowLineColor = ColorToRGB(color);
    UpdateLineColors();
    return true;
}

// 0x965ffe
bool cGZWinFileBrowser::GetRowLineColorRGB(uint32_t *rgb)
{
    *rgb = mRowLineColor;
    return true;
}

// 0x967f71
bool cGZWinFileBrowser::SetRowLineColorRGB(uint32_t rgb)
{
    mRowLineColor = rgb;
    UpdateLineColors();
    return true;
}

// 0x965d18
bool cGZWinFileBrowser::GetColumnLines(bool *hidden, uint32_t *color)
{
    *color = ColorFromRGB(mColumnLineColor);
    *hidden = mHidesColumnLines;
    return true;
}

// 0x9677f1
bool cGZWinFileBrowser::SetColumnLines(bool hidden, uint32_t color)
{
    mHidesColumnLines = hidden;
    mColumnLineColor = ColorToRGB(color);
    UpdateLineColors();
    return true;
}

// 0x965d44
bool cGZWinFileBrowser::GetColumnLineColorRGB(uint32_t *rgb)
{
    *rgb = mColumnLineColor;
    return true;
}

// 0x96788a
bool cGZWinFileBrowser::SetColumnLineColorRGB(uint32_t rgb)
{
    mColumnLineColor = rgb;
    UpdateLineColors();
    return true;
}

// 0x966066
bool cGZWinFileBrowser::HasOutline() { return mHasOutline; }

// 0x968118
bool cGZWinFileBrowser::SetOutline(bool on)
{
    if (on != mHasOutline) {
        mHasOutline = on;
        RefillFiles();
    }
    return true;
}

// ---- the background ----

// 0x965cea
bool cGZWinFileBrowser::GetBackColorRGB(uint32_t *rgb)
{
    *rgb = mBackColor;
    return true;
}

// 0x965cd6
uint32_t cGZWinFileBrowser::GetBackColor() { return ColorFromRGB(mBackColor); }

// 0x9676cd
bool cGZWinFileBrowser::SetBackColorRGB(uint32_t rgb)
{
    mBackColor = rgb;
    mHasBackground = true;
    Invalidate();
    return true;
}

// 0x96769a
bool cGZWinFileBrowser::SetBackColor(uint32_t color) { return cGZWinFileBrowser::SetBackColorRGB(ColorToRGB(color)); }

// 0x965cfb
cIGZBuffer *cGZWinFileBrowser::GetBackImage() { return mBackImage; }

// 0x9676ee
bool cGZWinFileBrowser::SetBackImage(cIGZBuffer *image)
{
    if (Replace(mBackImage, image)) {
        mHasBackground = true;
        Invalidate();
    }
    return true;
}

// 0x965d02
bool cGZWinFileBrowser::IsBackgroundTransparent() { return !mHasBackground; }

// 0x967737
void cGZWinFileBrowser::SetBackgroundTransparent(bool on)
{
    mHasBackground = !on;
    if (on) UseOwnBuffer(false);
}

// ---- kept for others ----

// 0x965f85
bool cGZWinFileBrowser::GetUnidentified188(uint32_t *first, uint32_t *second, uint32_t *third)
{
    *first = mUnidentified188[0];
    *second = mUnidentified188[1];
    *third = mUnidentified188[2];
    return true;
}

// 0x967df3
bool cGZWinFileBrowser::SetUnidentified188(uint32_t first, uint32_t second, uint32_t third)
{
    mUnidentified188[0] = first;
    mUnidentified188[1] = second;
    mUnidentified188[2] = third;
    RefillFiles();
    return true;
}
