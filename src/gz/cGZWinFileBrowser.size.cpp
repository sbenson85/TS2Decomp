// cGZWinFileBrowser's life cycle, its messages and its drawing.
#include "gz/cGZWinFileBrowser.h"

#include "gz/cGZDrawContext.h"
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cIGZFont.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinText.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "rz/MiscHelpersB.h"
#include "ui/cGZWinCombo.h"
#include "ui/cGZWinTextEdit.h"
#include "ui/cIGZWinGen.h"

#include <new>

#pragma comment(linker, "/alternatename:_ts2_cGZWinFileBrowser_vftable=??_7cGZWinFileBrowser@@6BcIGZWinFileBrowser@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZWinFileBrowser_cGZWin_vftable=??_7cGZWinFileBrowser@@6BcGZWin@@@")

extern "C" const uint8_t ts2_cGZWinFileBrowser_vftable;
extern "C" const uint8_t ts2_cGZWinFileBrowser_cGZWin_vftable;

using winfilebrowser::SelectionInfo;

namespace {

constexpr uint32_t kModalFlag = 0x1000;    // a modal loop runs for the window
constexpr uint32_t kEndModalEvent = 0xf;   // the manager's input event that ends it, with the result
constexpr uint32_t kButtonClicked = 0x287259f6; // a button's command (cGZWinBtn), param2 its id

constexpr uint32_t kKeyReturn = 0xd;
constexpr uint32_t kKeyEscape = 0x1b;

constexpr uint32_t kDefaultFontId = 0x68963c4c;     // the control manager's
constexpr uint32_t kUpFolderImageId = 0x683db4e5;
constexpr uint32_t kNewFolderImageId = 0x683db4e6;

// What the control looks like until it is told otherwise.
constexpr int32_t kStartWidth = 396;
constexpr int32_t kStartHeight = 236;
constexpr uint32_t kStartBackColor = 0xff7c90ff;

template <class Object> void ReleaseAndClear(Object *&object)
{
    if (!object) return;
    object->Release();
    object = nullptr;
}

} // namespace

const void *cGZWinFileBrowser::OwnVTable() { return &ts2_cGZWinFileBrowser_vftable; }

const void *cGZWinFileBrowser::OwnWinVTable() { return &ts2_cGZWinFileBrowser_cGZWin_vftable; }

// ---- life cycle ----

// 0x92f76f
cGZWin *__cdecl cGZWinFileBrowser::Create() { return new cGZWinFileBrowser; }

// 0x962283
cGZWinFileBrowser::cGZWinFileBrowser() : mUpFolderText(ts2_rva_106225c), mNewFolderName(ts2_rva_1062264)
{
    for (bool &shown : mPartShown) shown = true;
    mColumns[kIconColumn] = {true, 0, 10};
    mColumns[kGapColumn] = {true, 1, 2};
    mColumns[kNameColumn] = {true, 2, 10};
    for (CellStyle *style : {&mNameStyle, &mExtensionStyle, &mIconStyle, &mDriveStyle}) style->mWrap = 0;
    mSelection.mKind = winfilebrowser::Selection::kUpFolder;
    mSelection.mNumber = 0;
    // Whoever is given them (SelectionInfo) may count them: they are the browser's members and are never let go to 0.
    mSelection.mPath.AddRef();
    mSelection.mDirectory.AddRef();
    mSelection.mName.AddRef();
}

// 0x9625eb
cGZWinFileBrowser::~cGZWinFileBrowser() noexcept {}

// 0x967419
bool cGZWinFileBrowser::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid != cIGZWinFileBrowser::kIID) return cGZWin::QueryInterface(riid, ppv);
    *ppv = static_cast<cIGZWinFileBrowser *>(this);
    AddRef();
    return true;
}

// 0x96744b
uint32_t cGZWinFileBrowser::Release()
{
    if (mRefCount > 1) return --mRefCount;
    OnFinalRelease();
    return 0;
}

// 0x93c6cf
void cGZWinFileBrowser::OnFinalRelease()
{
    Teardown();
    delete this;
}

// 0x966924
bool cGZWinFileBrowser::Activate()
{
    SetFlag(kFlagStretchWidth, 1);
    SetFlag(kFlagStretchHeight, 1);
    cIGZWinGen *frame = nullptr;
    if (ifaces::cIGZWin *parent = GetParent()) {
        void *object = nullptr;
        if (parent->QueryInterface(cIGZWinGen::kIID, &object)) {
            frame = static_cast<cIGZWinGen *>(object);
            frame->SetGenFlag(cIGZWinGen::kFlagSizeable, true);
            UpdateAnchors();
        }
    }

    if (!IsActivated()) {
        auto *const controls = static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB());
        cGZWin::Activate();
        SetWidth(kStartWidth);
        SetHeight(kStartHeight);

        for (uint32_t icon = 0; icon < winfilebrowser::kListIconCount; ++icon) CreateListIcon(icon);
        FillDrives();
        ChooseDefaultDirectory();
        if (mDirectory.mString.empty()) mDirectory.mString = mDefaultDirectory.mString;

        mBackColor = kStartBackColor;
        SetColumns(kIconColumn, kGapColumn, kNameColumn);
        if (!mFont && controls) {
            mFont = static_cast<cIGZFont *>(controls->GetFont(kDefaultFontId));
            if (mFont) {
                mFont->AddRef();
                if (mFont->GetLineHeight(0, 0) > uint32_t(mRowHeight)) mRowHeight = int32_t(mFont->GetLineHeight(0, 0));
            }
        }
        SetUnidentified188(5, 5, 5);
        SetIconColumnWidth(mFirstColumnWidth);
        SetExtensionColumnWidth(mFirstColumnWidth);
        SetRowHeight(mRowHeight);
        SetRowLines(false, 0);
        SetColumnLines(false, 0);
        mIconStyle.mVerticalAlign = CellStyle::kMiddle;
        mDriveStyle.mVerticalAlign = CellStyle::kMiddle;
        const uint32_t selectedBack = ConvertRGBToNative(8, 36, 107);
        const uint32_t selectedText = ConvertRGBToNative(255, 255, 255);
        SetSelectedColors(selectedText, selectedBack);
        SetOutline(true);

        UseOwnBuffer(HasFlags(kUsesOwnBuffer));
        LoadButtonImage(winfilebrowser::kUpFolderButton, controls, kUpFolderImageId);
        LoadButtonImage(winfilebrowser::kNewFolderButton, controls, kNewFolderImageId);
        if (CreateParts()) {
            SetFilterGroup(mFilterGroup);
            OnBeforeRefresh();
            Refresh();
        }
        mFilesDirty = false;
    }
    if (frame) frame->Release();
    return true;
}

void cGZWinFileBrowser::UseOwnBuffer(bool on)
{
    SetFlag(kFlagTransparent, !on);
    SetFlag(kFlagClearBuffer, !on);
    if (on) SetFlag(kFlagOwnBuffer, 1);
}

void cGZWinFileBrowser::LoadButtonImage(uint32_t button, cIGZWinCtrlMgr *controls, uint32_t imageId)
{
    // DEVIATION(ub-fix): for the second button the original does not look whether there is a control manager (0x966bf8).
    auto *image = controls ? static_cast<cIGZBuffer *>(controls->GetImage(imageId)) : nullptr;
    if (image) {
        image->AddRef();
    } else {
        CreateButtonStrip(button, &image);
    }
    SetButtonImage(button, image);
    image->Release();
}

// 0x968424
bool cGZWinFileBrowser::Teardown()
{
    ClearFiles();
    ClearDrives();
    ClearFilters();
    ReleaseAndClear(mDriveGrid);
    ReleaseAndClear(mDriveListGrid);
    ReleaseAndClear(mDriveArrowButton);
    ReleaseAndClear(mUpFolderButton);
    ReleaseAndClear(mNewFolderButton);
    ReleaseAndClear(mFileGrid);
    ReleaseAndClear(mNameEdit);
    ReleaseAndClear(mFilterCombo);
    ReleaseAndClear(mOkButton);
    ReleaseAndClear(mCancelButton);
    ReleaseAndClear(mLookInLabel);
    ReleaseAndClear(mNameLabel);
    ReleaseAndClear(mFilterLabel);
    ReleaseAndClear(mFont);
    for (cIGZBuffer *&icon : mIcons) ReleaseAndClear(icon);
    for (cIGZBuffer *&image : mButtonImages) ReleaseAndClear(image);
    ReleaseAndClear(mBackImage);
    ReleaseAndClear(mNameStyle.mFont);
    ReleaseAndClear(mExtensionStyle.mFont);
    ReleaseAndClear(mDriveStyle.mFont);
    return cGZWin::Teardown();
}

// 0x96587b
void cGZWinFileBrowser::Close(uint32_t result)
{
    const auto window = std::bit_cast<uint32_t>(GetWindow());
    if (IsFlagSet(kModalFlag)) {
        mWinMgr->SendInputEvent(kEndModalEvent, window, result);
    } else {
        PostWindowMessage(mParent, WindowMessage::kDestroy, window, 0, 0);
    }
}

// ---- what the browser does ----

// 0x967d4e
void cGZWinFileBrowser::SetFlags(uint32_t mask)
{
    // ORIGINAL-BUG: nothing is set when one of them is already (0x967d59).
    if (!(mBrowserFlags & mask)) SetBrowserFlags(mBrowserFlags | mask);
}

// 0x967d69
void cGZWinFileBrowser::SetBrowserFlags(uint32_t flags)
{
    const uint32_t changed = flags ^ mBrowserFlags;
    mBrowserFlags = flags;
    if (changed & kUsesOwnBuffer) {
        UseOwnBuffer(flags & kUsesOwnBuffer);
        Invalidate();
    } else if (changed & (kListsUpFolder | kListsFolders | kListsFiles)) {
        Refresh();
    }
}

// 0x96385a
void cGZWinFileBrowser::ClearFlags(uint32_t mask)
{
    if (mBrowserFlags & mask) SetBrowserFlags(mBrowserFlags & ~mask);
}

// 0x966e5d
bool cGZWinFileBrowser::HasFlags(uint32_t mask) { return (mBrowserFlags & mask) != 0; }

// ---- messages ----

void cGZWinFileBrowser::NotifyParent(uint32_t message, void *object)
{
    WindowMessage notification{};
    notification.id = message;
    notification.param1 = int32_t(GetID());
    notification.object2 = object;
    SendMessageStruct(FocusFallback(), &notification);
}

void cGZWinFileBrowser::NotifySelection(uint32_t message)
{
    SelectionInfo selection;
    GetListSelection(&selection);
    NotifyParent(message, &selection);
}

// 0x96529c
bool cGZWinFileBrowser::DoMessage(cGZMessage *message)
{
    const WindowMessage &what = *AsWindowMessage(message);
    const auto fromGrid = [&](Part part) {
        return static_cast<cIGZWinGrid *>(what.object)->GetWindow()->GetID() == PartId(part);
    };

    switch (what.id) {
    case WindowMessage::kCommand:
        OnCommandMessage(message);
        break;
    case cGZWinGrid::kNotifyMoved:
        if (fromGrid(kFileListPart)) {
            const int32_t row = static_cast<const wingrid::CellIndex *>(what.object2)->row;
            if (row != mFileRow) SelectFileRow(row);
        }
        break;
    case cGZWinGrid::kNotifyClicked:
        if (fromGrid(kDriveListPart)) {
            const auto &hit = *static_cast<const wingrid::GridHit *>(what.object2);
            if (hit.mPlace == wingrid::GridHit::kCell) SelectDriveRow(hit.mCell.row);
            CloseDriveList();
        } else if (fromGrid(kDrivePart)) {
            mDriveGrid->ClearSelection();
            OpenDriveList();
        }
        break;
    case cGZWinGrid::kNotifyDoubleClicked:
        if (fromGrid(kFileListPart)) {
            const auto &hit = *static_cast<const wingrid::GridHit *>(what.object2);
            if (hit.mPlace == wingrid::GridHit::kCell) {
                OpenFileRow(hit.mCell.row);
                OpenFolderRow(hit.mCell.row);
            }
        }
        break;
    case cGZWinGrid::kNotifyKey:
        if (!fromGrid(kDriveListPart)) break;
        if (what.param2 == kKeyReturn) {
            int32_t column = 0, row = 0;
            static_cast<cIGZWinGrid *>(what.object)->GetFirstSelectedCell(&column, &row);
            SelectDriveRow(row);
            CloseDriveList();
        } else if (what.param2 == kKeyEscape) {
            CloseDriveList();
        }
        break;
    case cGZWinGrid::kNotifyClickedOutside:
        if (fromGrid(kDriveListPart)) CloseDriveList();
        break;
    case cGZWinTextEdit::kNotifyTextChanged:
        if (what.object != mNameEdit) break;
        if (mTypesFilter) {
            ApplyTypedFilter();
        } else {
            NotifySelection(kNotifySelected);
        }
        break;
    }
    return cGZWin::DoMessage(message);
}

// A command of one of the buttons or of the line with the filters.
void cGZWinFileBrowser::OnCommandMessage(cGZMessage *message)
{
    WindowMessage *const command = AsWindowMessage(message);
    const auto part = uint32_t(command->param2);
    if (uint32_t(command->param1) == kButtonClicked) {
        switch (part) {
        case PartId(kDriveArrowPart): OpenDriveList(); break;
        case PartId(kUpFolderPart): GoUp(); break;
        case PartId(kNewFolderPart): CreateNewFolder(); break;
        case PartId(kOkPart):
        case PartId(kCancelPart): SendMessageStruct(FocusFallback(), command); break;
        }
    } else if (uint32_t(command->param1) == cGZWinCombo::kNotifySelectionChanged && part == PartId(kFilterPart)) {
        const auto group = uint32_t(mFilterCombo->GetInitialSelection());
        if (group != mFilterGroup) SetFilterGroup(group);
    }
}

// ---- geometry and drawing ----

// 0x96766d
void cGZWinFileBrowser::SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    RefillFiles();
    cGZWin::SetArea(left, top, right, bottom);
}

// 0x965c1f
bool cGZWinFileBrowser::Draw()
{
    if (mHasBackground) {
        const cGZRect area = {mLocalArea[0], mLocalArea[1], mLocalArea[2], mLocalArea[3]};
        if (mBackImage) {
            mDrawContext->DrawTextureClipped(mBackImage, mBackImage->GetBoundsPtr(), &area, 0, 0);
        } else {
            mDrawContext->SetColor(mBackColor);
            mDrawContext->FillRect(&area);
        }
    }
    if (mFilesDirty) {
        OnBeforeRefresh();
        Refresh();
        mFilesDirty = false;
    }
    return true;
}

// ---- the hooks' entry points ----

cGZWinFileBrowser *__fastcall cGZWinFileBrowserAdapters::Construct(void *memory) { return ::new (memory) cGZWinFileBrowser; }
