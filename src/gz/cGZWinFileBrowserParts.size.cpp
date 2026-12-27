// The controls cGZWinFileBrowser is made of: the lists, the lines to type and choose in, the buttons and the labels.
#include "gz/cGZWinFileBrowser.h"

#include "gz/cGZWinCtrlMgr.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFont.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinText.h"
#include "gz/cRZCursor.h" // GetGraphicSystem
#include "ifaces/cIGZGraphicSystem.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "rz/MiscHelpersB.h"
#include "rz/StaticGetters.h"
#include "ui/cGZWinBtn.h"
#include "ui/cGZWinCombo.h"
#include "ui/cGZWinText.h"
#include "ui/cGZWinTextEdit.h"

#include <algorithm>

using wingrid::kColorNone;

namespace {

// The window classes of the controls that have no name for theirs.
constexpr uint32_t kGridClass = 0xdaa6b9bf;
constexpr uint32_t kButtonClass = 0x22ecfc47;
constexpr uint32_t kTextClass = 0x592;

constexpr uint32_t kArrowImageId = 0x68963ed8; // the control manager's
constexpr uint32_t kFourStates = 2;            // cIGZWinBtn::SetImage: an image with the button's states side by side

constexpr int32_t kGridBorder = 2;       // the height of a grid's frame

// Where the parts are at first, by cGZWinFileBrowser::Part.
constexpr cGZRect kPartAreas[cGZWinFileBrowser::kPartCount] = {
    {64, 4, 310, 26},
    {}, // the list of drives goes below the drive
    {312, 7, 326, 25},
    {335, 4, 356, 26},
    {360, 4, 381, 26},
    {4, 32, 390, 170},
    {86, 180, 302, 200},
    {86, 210, 302, 230},
    {316, 178, 390, 200},
    {316, 208, 390, 230},
    {8, 4, 64, 24},
    {8, 180, 86, 200},
    {8, 210, 86, 230},
};

template <class Control> cIGZWin *WindowOf(Control *control) { return As<cIGZWin>(control->GetWindow()); }

template <class Control> ifaces::cIGZWin *AsPart(Control *control) { return As<ifaces::cIGZWin>(control->GetWindow()); }

// A control of the framework's class, else one of ours; counted.
template <class Control, class Interface, class... Args>
void CreateControl(Interface *&control, uint32_t classId, Args... args)
{
    void *object = nullptr;
    if (!uint8_t(GZCOM()->GetClassObject(classId, Interface::kIID, &object))) {
        control = new Control(args...);
        control->AddRef();
        return;
    }
    control = static_cast<Interface *>(object);
}

void CreateGrid(cIGZWinGrid *&grid) { CreateControl<cGZWinGrid>(grid, kGridClass, uint32_t(cGZWinGrid::kDefaultFlags)); }

template <class Control> void PlacePart(Control *control, cGZWinFileBrowser::Part part)
{
    WindowOf(control)->SetID(cGZWinFileBrowser::PartId(part));
    WindowOf(control)->SetAreaRect(&kPartAreas[part].left);
}

// Keeps a part at its distance from the bottom of the browser.
template <class Control> void AnchorToBottom(Control *control)
{
    WindowOf(control)->SetFlag(cGZWin::kFlagAnchorBottom, 1);
    WindowOf(control)->UpdateAnchors();
}

template <class Control> void SetPartCaption(Control *control, const char *caption)
{
    const cRZString text(caption);
    WindowOf(control)->SetCaption(&text);
}

} // namespace

template <class Control> void cGZWinFileBrowser::InsertPart(Control *control) { InsertChild(AsPart(control)); }

// ---- parts that come and go ----

// 0x965d0d
ifaces::cIGZWin *cGZWinFileBrowser::GetPartWindow(uint32_t id) { return GetChildWindowFromID(id); }

// 0x965571
void cGZWinFileBrowser::ShowPart(uint32_t id, bool shown)
{
    const uint32_t part = id - kFirstPartId;
    if (part >= kPartCount || mPartShown[part] == shown) return;
    mPartShown[part] = shown;
    if (shown) return; // slot 112 makes it
    const auto takeAway = [this](auto *&control) {
        if (!control) return;
        RemoveChild(AsPart(control));
        control->Release();
        control = nullptr;
    };
    switch (part) {
    case kDrivePart: takeAway(mDriveGrid); break;
    case kDriveArrowPart: takeAway(mDriveArrowButton); break;
    case kUpFolderPart: takeAway(mUpFolderButton); break;
    case kNewFolderPart: takeAway(mNewFolderButton); break;
    case kNamePart: takeAway(mNameEdit); break;
    case kFilterPart: takeAway(mFilterCombo); break;
    case kOkPart: takeAway(mOkButton); break;
    case kCancelPart: takeAway(mCancelButton); break;
    case kLookInPart: takeAway(mLookInLabel); break;
    case kNameLabelPart: takeAway(mNameLabel); break;
    case kFilterLabelPart: takeAway(mFilterLabel); break;
    // The lists stay: FillFiles needs the files' grid, and the drives' is only there while it is dropped down.
    }
}

// 0x965811
void cGZWinFileBrowser::SetTypesFilter(bool on)
{
    mTypesFilter = on;
    if (mNameLabel) SetPartCaption(mNameLabel, on ? ts2_rva_1062278 : ts2_rva_1062274);
}

// 0x9626fc
bool cGZWinFileBrowser::CreateParts()
{
    const uint32_t black = GetGraphicSystem()->ConvertRGBToNative(0, 0, 0);
    const uint32_t white = GetGraphicSystem()->ConvertRGBToNative(255, 255, 255);
    if (mPartShown[kDrivePart]) CreateDrivePart(black, white);
    if (mPartShown[kDriveArrowPart]) CreateArrowPart();
    if (mPartShown[kFileListPart]) CreateFileListPart(black, white);
    if (mPartShown[kUpFolderPart])
        CreateToolButton(mUpFolderButton, kUpFolderPart, mButtonImages[winfilebrowser::kUpFolderButton]);
    if (mPartShown[kNewFolderPart])
        CreateToolButton(mNewFolderButton, kNewFolderPart, mButtonImages[winfilebrowser::kNewFolderButton]);
    if (mPartShown[kNamePart]) CreateNamePart(black, white);
    if (mPartShown[kFilterPart]) CreateFilterPart(black, white);
    if (mPartShown[kOkPart])
        CreateDialogButton(mOkButton, kOkPart, ts2_rva_1062268, mButtonImages[winfilebrowser::kOkButton]);
    if (mPartShown[kCancelPart])
        CreateDialogButton(mCancelButton, kCancelPart, ts2_rva_106226c, mButtonImages[winfilebrowser::kCancelButton]);
    if (mPartShown[kLookInPart]) CreateLabel(mLookInLabel, kLookInPart, ts2_rva_1062270, black);
    if (mPartShown[kNameLabelPart]) {
        CreateLabel(mNameLabel, kNameLabelPart, mTypesFilter ? ts2_rva_1062278 : ts2_rva_1062274, black);
        AnchorToBottom(mNameLabel);
    }
    if (mPartShown[kFilterLabelPart]) {
        CreateLabel(mFilterLabel, kFilterLabelPart, ts2_rva_106227c, black);
        AnchorToBottom(mFilterLabel);
    }
    return true;
}

void cGZWinFileBrowser::CreateDrivePart(uint32_t black, uint32_t white)
{
    CreateGrid(mDriveGrid);
    PlacePart(mDriveGrid, kDrivePart);
    mDriveGrid->SetUpList(2, 0, true); // none of its cells can be selected
    if (mFont) mDriveGrid->SetFontObject(mFont);
    mDriveGrid->SetLineColors(kColorNone, kColorNone);
    mDriveGrid->SetFillColor(white);
    mDriveGrid->SetMargins(1, 1, 1, 1);
    mDriveGrid->SetOuterFrame(mHasOutline, black);
    mDriveGrid->SetColor(black, 0);
    mDriveGrid->SetColor(white, 1);
    mDriveGrid->ClearFlags(cGZWinGrid::kSingleLine);
    mDriveGrid->ClearFlags(cGZWinGrid::kHorizontalScroll);
    mDriveGrid->ClearFlags(cGZWinGrid::kVerticalScroll);
    mDriveGrid->SetFlags(cGZWinGrid::kOverflow);
    WindowOf(mDriveGrid)->SetHeight(mRowHeight + kGridBorder);
    mDriveGrid->SetCellStyle(-1, -1, &mDriveStyle);
    InsertPart(mDriveGrid);
}

void cGZWinFileBrowser::CreateArrowPart()
{
    CreateControl<cGZWinBtn>(mDriveArrowButton, kButtonClass);
    PlacePart(mDriveArrowButton, kDriveArrowPart);
    mDriveArrowButton->SetStyle(cIGZWinBtn::kStyleSizeToFit, 0);

    auto *const controls = static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB());
    auto *image = controls ? static_cast<cIGZBuffer *>(controls->GetImage(kArrowImageId)) : nullptr;
    if (image) {
        image->AddRef();
    } else {
        CreateArrowStrip(&image);
    }
    mDriveArrowButton->SetImage(kFourStates, As<cIGZLegacyImage>(image), &image->GetBoundsPtr()->left);
    image->Release();
    InsertPart(mDriveArrowButton);
}

void cGZWinFileBrowser::CreateFileListPart(uint32_t black, uint32_t white)
{
    CreateGrid(mFileGrid);
    PlacePart(mFileGrid, kFileListPart);
    mFileGrid->SetUpList(mColumnCount, 1, false);
    if (mFont) mFileGrid->SetFontObject(mFont);
    const uint32_t rowLines = NativeLineColor(mHidesRowLines, mRowLineColor);
    const uint32_t columnLines = NativeLineColor(mHidesColumnLines, mColumnLineColor);
    mFileGrid->SetLineColors(columnLines, rowLines);
    mFileGrid->SetFillColor(white);
    mFileGrid->SetColor(black, 0);
    mFileGrid->SetColor(white, 1);
    mFileGrid->SetMargins(1, 1, 1, 1);
    mFileGrid->SetOuterFrame(mHasOutline, black);
    mFileGrid->ClearFlags(cGZWinGrid::kHorizontalScroll);
    mFileGrid->SetFlags(cGZWinGrid::kOverflow);
    InsertPart(mFileGrid);
    WindowOf(mFileGrid)->SetFlag(kFlagStretchHeight, 1);
    WindowOf(mFileGrid)->SetFlag(kFlagStretchWidth, 1);
    WindowOf(mFileGrid)->UpdateAnchors();
}

// The up folder's and the new folder's button.
void cGZWinFileBrowser::CreateToolButton(cIGZWinBtn *&button, Part part, cIGZBuffer *image)
{
    CreateControl<cGZWinBtn>(button, kButtonClass);
    PlacePart(button, part);
    button->SetStyle(cIGZWinBtn::kStyleSizeToFit, 0);
    if (image) {
        button->SetImageResource(As<cIGZLegacyImage>(image));
        button->SetImage(kFourStates, As<cIGZLegacyImage>(image), nullptr);
    }
    InsertPart(button);
}

void cGZWinFileBrowser::CreateNamePart(uint32_t black, uint32_t white)
{
    CreateControl<cGZWinTextEdit>(mNameEdit, cIGZWinTextEdit::kClassID, uint32_t(cGZWinTextEdit::kDefaultFlags));
    PlacePart(mNameEdit, kNamePart);
    mNameEdit->SetFlagBits(cGZWinTextEdit::kStyleSingleLine);
    mNameEdit->SetFlagBits(cGZWinTextEdit::kStyleNotifyChange);
    mNameEdit->SetFontObject(mFont);
    mNameEdit->SetColor(0, black);
    mNameEdit->SetColor(1, white);
    mNameEdit->SetColor(4, white);
    mNameEdit->SetColor(5, black);
    InsertPart(mNameEdit);
    AnchorToBottom(mNameEdit);
}

void cGZWinFileBrowser::CreateFilterPart(uint32_t black, uint32_t white)
{
    CreateControl<cGZWinCombo>(mFilterCombo, cIGZWinCombo::kClassID, true);
    PlacePart(mFilterCombo, kFilterPart);
    mFilterCombo->SetEditable(false);
    mFilterCombo->SetFontObject(mFont);
    WindowOf(mFilterCombo)->SetNativeBackgroundColor(white);
    InsertPart(mFilterCombo);
    AnchorToBottom(mFilterCombo);
    mFilterCombo->SetColor(0, black);
    mFilterCombo->SetColor(2, white);
    mFilterCombo->SetHighlightColor(black);
    if (mFilterGroupNames.empty()) return;
    for (uint32_t group = 0; group < mFilterGroupNames.size(); ++group)
        mFilterCombo->AddElement(&mFilterGroupNames[group], int32_t(group), 0);
    mFilterCombo->SetInitialSelection(int32_t(mFilterGroup), false);
}

// The buttons that end the dialog.
void cGZWinFileBrowser::CreateDialogButton(cIGZWinBtn *&button, Part part, const char *caption, cIGZBuffer *image)
{
    CreateControl<cGZWinBtn>(button, kButtonClass);
    PlacePart(button, part);
    SetPartCaption(button, caption);
    button->SetImage(kFourStates, nullptr, nullptr);
    button->SetStyle(cIGZWinBtn::kStyleSizeToFit, 0);
    if (image) button->SetImageResource(As<cIGZLegacyImage>(image));
    InsertPart(button);
    WindowOf(button)->SetFlag(kFlagAnchorBottom, 1);
    WindowOf(button)->SetFlag(kFlagAnchorRight, 1);
    WindowOf(button)->UpdateAnchors();
}

void cGZWinFileBrowser::CreateLabel(cIGZWinText *&label, Part part, const char *caption, uint32_t color)
{
    CreateControl<cGZWinText>(label, kTextClass);
    PlacePart(label, part);
    SetPartCaption(label, caption);
    label->SetTextColor(color);
    label->SetStyle(cIGZWinText::kStyleFill, false);
    InsertPart(label);
}

// ---- the list of drives ----

// 0x966fbd
bool cGZWinFileBrowser::OpenDriveList()
{
    constexpr int32_t kMostPathFolders = 8;    // columns for them, when the path has more than the list was made for
    constexpr int32_t kNameColumnWidth = 300;  // more than the list is wide

    CreateGrid(mDriveListGrid);
    const auto rows = int32_t(std::min(uint32_t(mDrives.size()), mVisibleDrives));
    WindowOf(mDriveListGrid)->SetID(PartId(kDriveListPart));
    mDriveListGrid->SetUpList(mDriveColumnCount + kMostPathFolders, 1, false);
    if (mFont) mDriveListGrid->SetFontObject(mFont);
    mDriveListGrid->SetLineColors(kColorNone, kColorNone);
    mDriveListGrid->SetFillColor(ConvertRGBToNative(255, 255, 255));
    mDriveListGrid->SetMargins(1, 1, 1, 1);
    mDriveListGrid->SetOuterFrame(mHasOutline, 0);
    mDriveListGrid->ClearFlags(cGZWinGrid::kSingleLine);
    mDriveListGrid->ClearFlags(cGZWinGrid::kHorizontalScroll);
    mDriveListGrid->SetFlags(cGZWinGrid::kOverflow);
    mDriveListGrid->SetFlags(cGZWinGrid::kTextHighlight);

    // As wide as the drive, and right below it.
    WindowOf(mDriveListGrid)->SetHeight(mRowHeight * rows + kGridBorder);
    WindowOf(mDriveListGrid)->SetWidth(WindowOf(mDriveGrid)->GetWidth());
    const int32_t bottom = WindowOf(mDriveGrid)->GetBottom();
    WindowOf(mDriveListGrid)->MoveTo(WindowOf(mDriveGrid)->GetLeft(), bottom - 1);

    // A folder is half an icon further right than the one it is in.
    mDriveListGrid->SetColumnWidth(0, mDriveColumnCount, int32_t(uint32_t(mColumns[kIconColumn].mWidth * 9) / 16));
    mDriveListGrid->SetColumnWidth(mDriveColumnCount, 1, kNameColumnWidth);
    int32_t row = 0;
    for (const winfilebrowser::DriveEntry *drive : mDrives) FillDriveListRow(row++, *drive);
    mDriveListGrid->SetRowHeight(0, int32_t(mDrives.size()), mRowHeight);
    InsertPart(mDriveListGrid);

    mDriveListGrid->SetTopRow(0);
    mDriveListGrid->SelectCell(0, mDriveRow);
    mDriveListGrid->LayOutNow();
    if (!mDriveListGrid->IsCellVisible(0, mDriveRow)) mDriveListGrid->SetTopRow(mDriveRow - rows + 1);
    mWinMgr->SetFocus(AsPart(mDriveListGrid));
    mDriveListGrid->EnableDragSelect();
    return true;
}

void cGZWinFileBrowser::FillDriveListRow(int32_t row, const winfilebrowser::DriveEntry &drive)
{
    mDriveListGrid->SetCellStyle(-1, row, &mDriveStyle);
    if (drive.mIcon) {
        mDriveListGrid->SetCellImage(drive.mDepth, row, As<cIGZLegacyImage>(drive.mIcon), 1);
        mDriveListGrid->SetCellStyle(drive.mDepth, row, &mIconStyle);
    }
    int32_t width = WindowOf(mDriveListGrid)->GetWidth() - (drive.mDepth + 1) * mColumns[kIconColumn].mWidth - 2;
    if (mDrives.size() > mVisibleDrives) width -= mScrollbarWidth;
    cRZString name(drive.mName);
    winfilebrowser::FitText(&name, width, FontOf(mDriveStyle));
    mDriveListGrid->SetCellText(drive.mDepth + 2, row, name.Data(), name.Strlen(), 1, false);
}

// 0x9673e3
bool cGZWinFileBrowser::CloseDriveList()
{
    if (mDriveListGrid) {
        DestroyWindow(AsPart(mDriveListGrid));
        mDriveListGrid->Release();
        mDriveListGrid = nullptr;
    }
    return true;
}
