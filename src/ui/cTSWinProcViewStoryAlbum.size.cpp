// nTSUI::cTSWinProcViewStoryAlbum (src/ui/cTSWinProcViewStoryAlbum.h). Built /O1 as the game's.
#include "ui/cTSWinProcViewStoryAlbum.h"

#include "gz/LoadUIScript.h"
#include "gz/cGZLegacyControl.h" // cIGZWinProcHost
#include "gz/cGZMessageServer2.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cGZWin.h" // SetChildFlagNotify
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinText.h"
#include "gz/cRZCursor.h"
#include "gz/cRZKeyboard.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "misc/HexParse.h"
#include "misc/UtilitiesC.h"
#include "misc/UtilitiesD.h"
#include "rz/DirectoryScan.h"
#include "rz/MiscHelpersA.h" // ServiceCallWithHeld
#include "rz/PathFileOps.h"
#include "rz/TopCallersA.h" // SetWindowEnabled
#include "rz/cRZFile.h"
#include "rz/cRZFileName.h"
#include "ts/cTSFamily.h"
#include "ts/cTSFamilyManager.h"
#include "ts/cTSGameStateController.h" // the game's modes
#include "ts/cTSLotInfo.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ui/AlbumPictures.h"
#include "ui/VacationDialogParts.h" // CenterInMainWindow
#include "ui/cAlbumEntry.h"
#include "ui/cAlbumManager.h"
#include "ui/cAlbumManagerHelpers.h"
#include "ui/cAlbumManagerImages.h"
#include "ui/cIGZWinBitmap.h"

#include <algorithm>
#include <ctime>
#include <iterator>

#pragma comment(linker, "/alternatename:_ts2_nTSUI_cTSWinProcViewStoryAlbum_vftable=??_7cTSWinProcViewStoryAlbum@nTSUI@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_nTSUI_cTSWinProcViewStoryAlbum_face_vftable=??_7cTSWinProcViewStoryAlbum@nTSUI@@6BcITSWinProcViewStoryAlbum@1@@")
#pragma comment(linker, "/alternatename:_ts2_nTSUI_cTSWinProcViewStoryAlbum_msgtarget2_vftable=??_7cTSWinProcViewStoryAlbum@nTSUI@@6BcIGZMessageTarget2@@@")
#pragma comment(linker, "/alternatename:_nTSUI_cTSWinProcViewStoryAlbum_Constructor=??0cTSWinProcViewStoryAlbum@nTSUI@@QAE@XZ")
#pragma comment(linker, "/alternatename:_nTSUI_cTSWinProcViewStoryAlbum_Destructor=??1cTSWinProcViewStoryAlbum@nTSUI@@UAE@XZ")

using Window = ifaces::cIGZWin;

namespace nTSUI {
namespace {

using namespace album;

constexpr uint32_t kViewerScript = 0x0c7fe4bf;

constexpr uint32_t kEscape = 0x1b;
constexpr uint32_t kControlKey = 0x11;

// Messages of the text edits (param 1 the edit).
constexpr uint32_t kEditChanged = 0x9b1552d8;
constexpr uint32_t kEditLeft = 0x9b1552d9;
constexpr uint32_t kEditEntered = 0x9b1552da;

constexpr uint32_t kCommandButtonClick = 0x287259f6;

// The message server's.
constexpr uint32_t kMsgCancelTool = 0x8ca297e2;
constexpr uint32_t kMsgModeChange = 0xcdafda21;
constexpr uint32_t kMsgPictureAdded = 0x6d067282; // sent by cAlbumManager::SnapPicture; heard, and not acted on
// the main window has another size; the constructor (0x60e7b8) adds it, but DoMessage (0x60f2c0) has no case for it
constexpr uint32_t kMsgMainWindowResized = 0x8dde6e6f;

// The three panels, and the buttons above them.
constexpr uint32_t kSnapshotsPanel = 0xacb252c1;
constexpr uint32_t kAlbumPanel = 0x8cb2529e;
constexpr uint32_t kBlogPanel = 0x4cb2526c;
constexpr uint32_t kSnapshotsButton = 0x0cb23b3c;
constexpr uint32_t kStoryButton = 0x6d4898dd; // back to the album or the blog, as the album's style is
constexpr uint32_t kAlbumButton = 0x2c8006b9;
constexpr uint32_t kBlogButton = 0x2c8006bc;
constexpr uint32_t kCloseButton = 0xcc800571;
constexpr uint32_t kTeleportButton = 0x0c8006a7;     // "Teleport"; never shown; the manager's slot 24 when pressed
constexpr uint32_t kTitleEdit = 0x2c8006c4;

// The album's panel.
constexpr uint32_t kShotsBin = 0x4debc7e1;
constexpr uint32_t kNextButton = 0x6cb795ec;
constexpr uint32_t kPreviousButton = 0xacb79625;
constexpr uint32_t kRemoveShotButton = 0x6cd88190;
constexpr uint32_t kTextEdit = 0x2c8006ca;
constexpr uint32_t kTextFrame = 0xeded3f5c;
constexpr uint32_t kNoShotsText = 0x0d49f038;

// The blog's panel.
constexpr uint32_t kBlogBin = 0x0ded8b21;
constexpr uint32_t kRemoveBlogEntryButton = 0x4ded8b79;
constexpr uint32_t kNoBlogText = 0x4ded8c66;

// The snapshots' panel: the two bins, the buttons of their pages (SnapshotPage) and what goes with each.
constexpr uint32_t kSnapshotBin = 0x6c855807;
constexpr uint32_t kOthersBin = 0x6c855808;
constexpr uint32_t kAllHeading = 0x8cb25796;
constexpr uint32_t kOwnHeading = 0x6cb2578b;
constexpr uint32_t kOthersHeading = 0x8cb25797;
constexpr uint32_t kFarEastButton = 0xacdc2000;
constexpr uint32_t kTropicalButton = 0xacdc2001;
constexpr uint32_t kMountainButton = 0xacdc2002;
constexpr uint32_t kElsewhereButton = 0xacdc2003;
constexpr uint32_t kNoSnapshotsText = 0xcd869748;
constexpr uint32_t kDeleteSnapshotButton = 0xec80057a;
constexpr uint32_t kAddToAlbumButton = 0x2c8006bf;
constexpr uint32_t kRemoveFromAlbumButton = 0xecbce67f;

// A picture is shown in the frame made for its size: the last whose minimum width it has.
struct PictureFrame {
    uint32_t minimumWidth;
    uint32_t image;
    uint32_t frame;
};
constexpr PictureFrame kShotFrames[] = {
    {0, 0x2ded4c85, 0x6ded4bd4}, {400, 0x6ded4cb5, 0x4ded4ca8}, {600, 0x8ded4cdb, 0x6ded4cd2}};
constexpr PictureFrame kPreviewFrames[] = {
    {0, 0x8ded2c0d, 0x4d10e455}, {400, 0x6dec0a62, 0x2d10e441}, {600, 0x8dec0a98, 0x0d10e420}};

constexpr uint32_t kSnapshotsCursor = 0xf;

constexpr uint32_t kDialogYesNo = 3;
constexpr uint32_t kAnswerYes = 0x5301814c;

constexpr uint16_t kAlbumTexts = 0xa9;
constexpr uint16_t kTextPlaceholder = 0x22;

// A family (cITSFamily::GetField0C, slot 57) that the texts call a "household": its title and texts (0x611373) came
// with the University pack, so its students'.
constexpr uint32_t kStudentHousehold = 2;

ifaces::cIGZWinMgr *WindowManager() { return static_cast<ifaces::cIGZWinMgr *>(GetCachedServiceObjectD()); }

cRZString AlbumText(uint16_t entry) { return cRZString(TableText(kAlbumTexts, entry).ToChar()); }

cITSGameStateController *GameStateIfAny()
{
    cITSGlobals *const globals = TSGlobals();
    return globals ? As<cITSGameStateController>(globals->GetGameStateController()) : nullptr;
}

// Asks the player, unless the control key is held. Yes without the UI to ask in.
bool IsConfirmed(uint16_t titleEntry, uint16_t textEntry)
{
    if (cRZKeyboard::AsyncKeyDown(kControlKey)) return true;
    cITSMainToolbar *const toolbar = MainToolbar();
    if (!toolbar) return true;
    const cRZString title = AlbumText(titleEntry);
    const cRZString text = AlbumText(textEntry);
    return toolbar->ShowDialog(&text, &title, kDialogYesNo, 0, nullptr) == kAnswerYes;
}

void DeleteWritableFile(const cRZString &path)
{
    PathSetAttributes(&path, 2, true);
    PathDelete(&path);
}

bool CopyWithNewTime(const cRZString &source, const cRZString &target)
{
    if (!cRZFile::CopyPath(source, target, true)) return false;
    PathSetAttributes(&target, 2, true);
    PathSetTime(&target, 2, int32_t(std::time(nullptr)));
    return true;
}

// Whether the album directory has an older snapshot with the number and the kind letter of the one named `snapshot`: then
// that one is a copy an album took over from another's.
bool IsCopy(const cRZString &snapshot, const cRZString &path)
{
    cRZString rest(snapshot);
    const cRZString pattern(SplitOff(rest, kSnapshotPrefix).mString + kSnapshotPrefix);
    SplitOff(rest, "_");
    const cRZString number = SplitOff(rest, ".");
    const uint32_t time = PathFileTime(&path, 2);

    const cRZString directory(*CurrentAlbumDirectory());
    dscan::PathList files;
    DirectoryScan(&directory, false, false, false).ListFiles(&files);
    return std::any_of(files.begin(), files.end(), [&](const dscan::Path &file) {
        cRZString name(file.s);
        if (!name.StartsWith(pattern, true) || SplitOff(name, number.ToChar()).IsEmpty()) return false;
        const cRZString other = Joined(directory, file.s);
        return PathFileTime(&other, 2) < time;
    });
}

cRZString WithPrefix(cRZString name, const char *from, const char *to, bool inAlbumDirectory)
{
    const cRZString before = SplitOff(name, from);
    const cRZString renamed(before.mString + to + name.mString);
    return cRZString(inAlbumDirectory ? Joined(*CurrentAlbumDirectory(), renamed) : renamed);
}

// Shows a picture in the window made for its size, with the mask the window's own image is.
void ShowInFrame(Window *window, const cRZString &path, const PictureFrame (&frames)[3])
{
    const auto picture = LoadedPicture(path);
    if (!picture) return;
    const cGZRect bounds = *picture->GetBoundsPtr();
    const PictureFrame *frame = std::end(frames) - 1;
    while (uint32_t(bounds.right - bounds.left) < frame->minimumWidth) --frame;
    SetChildFlagNotify(window, frame->frame, true, false);
    cRZAutoRefCount<cIGZWinBitmap> bitmap;
    window->GetChildInterfaceRecursive(frame->image, cIGZWinBitmap::kIID, bitmap.AsPPVoid());
    if (!bitmap) return;
    cRZAutoRefCount<cIGZBuffer> mask;
    bitmap->GetImage(cIGZBuffer::kIid, mask.AsPPVoid());
    if (mask) ShowPicture(bitmap.Get(), picture.Get(), mask->GetWidth(), mask->GetHeight(), mask.Get());
}

// Hands a new bin to the control that is to have it as its window procedure.
template <class Bin> void PutInControl(Window *window, uint32_t id, Bin *bin)
{
    cRZAutoRefCount<cIGZWinProcHost> host;
    if (!window->GetChildInterfaceRecursive(id, cIGZWinProcHost::kIID, host.AsPPVoid())) return;
    cRZAutoRefCount<cIGZWinProc> procedure;
    if (bin->QueryInterface(cIGZWinProc::kIid, procedure.AsPPVoid())) host->SetWinProc(procedure.Get());
}

void FindEdit(Window *window, uint32_t id, cRZAutoRefCount<cIGZWinTextEdit> &edit)
{
    window->GetChildInterfaceRecursive(id, cIGZWinTextEdit::kIID, edit.AsPPVoid());
    if (!edit) return;
    for (const uint32_t flag : {0x800, 0x20000, 0x8000}) edit->SetFlagBits(flag);
}

template <class Bin> void DestroyBin(Window *window, cRZAutoRefCount<Bin> &bin)
{
    if (!bin) return;
    window->DestroyWindow(bin->GetWindow());
    bin = nullptr;
}

cRZString TextOf(cIGZWinTextEdit *edit)
{
    cRZString text;
    edit->GetText(text);
    return text;
}

} // namespace

cTSWinProcViewStoryAlbum::cTSWinProcViewStoryAlbum()
{
    for (const uint32_t heard : {uint32_t(kMsgSnapshotPicked), uint32_t(kMsgDeleteSnapshot), uint32_t(kMsgShotPicked),
                                 kMsgPictureAdded, kMsgMainWindowResized, kMsgCancelTool, kMsgModeChange}) {
        mHeardMessages.insert(heard);
    }
}

cTSWinProcViewStoryAlbum::~cTSWinProcViewStoryAlbum() noexcept
{
    mBin = nullptr;
    mShots = nullptr;
    mBlog = nullptr;
    mWindow = nullptr;
}

cITSWinProcViewStoryAlbum *cTSWinProcViewStoryAlbum::Create() { return new cTSWinProcViewStoryAlbum; }

bool cTSWinProcViewStoryAlbum::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcViewStoryAlbum::kIid) return cRZWinProc4::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcViewStoryAlbum *>(this);
    AddRef();
    return true;
}

// ---- The window ---------------------------------------------------------------------------------------------------

bool cTSWinProcViewStoryAlbum::CreateViewWindow(void **controls)
{
    if (!controls) return false;
    cIGZScriptableControlSet *set = nullptr;
    const bool isLoaded = LoadUIScript(kViewerScript, nullptr, nullptr, &set, true);
    *controls = set;
    if (!isLoaded || !set) return false;
    auto *const made = As<Window>(set->GetWindowAt(0));
    if (!made) return false;
    if (auto *const parent = static_cast<Window *>(made->GetParent())) parent->RemoveChild(made);
    cRZAutoRefCount<cIGZWinProcHost> host;
    if (!made->QueryInterface(cIGZWinProcHost::kIID, host.AsPPVoid())) return false;
    return host->SetWinProc(static_cast<cRZWinProc4 *>(this));
}

bool cTSWinProcViewStoryAlbum::RemoveWindow()
{
    auto *const parent = mWindow ? static_cast<Window *>(mWindow->GetParent()) : nullptr;
    return parent && parent->RemoveChild(mWindow.Get());
}

bool cTSWinProcViewStoryAlbum::Show()
{
    ifaces::cIGZWinMgr *const windows = WindowManager();
    if (!mWindow || mIsShowing || !windows) {
        mIsShowing = false; // also when it is showing, as the original's (0x610329)
        return true;
    }
    mIsShowing = true;
    if (mManager) mAlbum = mManager->GetCurrentAlbum();
    vacation_ui::CenterInMainWindow(windows, mWindow.Get());
    if (cITSGameStateController *const game = GameState()) {
        switch (game->GetModeId()) {
        case kNeighborhoodMode:
        case cTSGameStateController::kModeStartup:
        case cTSGameStateController::kModeEnteringNeighborhood:
        case cTSGameStateController::kModeLeavingNeighborhood: mOwnerKind = kNeighborhoodAlbum; break;
        default: mOwnerKind = kFamilyAlbum; break;
        }
    }
    SetMode(kSnapshotsMode);
    Refresh();
    mWindow->SetVisible(1);
    mWindow->BringToFront();
    windows->DoModal(mWindow.Get());
    mIsShowing = false;
    return true;
}

bool cTSWinProcViewStoryAlbum::Hide()
{
    if (mWindow) {
        mWindow->Hide();
        mIsShowing = false;
    }
    return true;
}

void cTSWinProcViewStoryAlbum::Close()
{
    Hide();
    ServiceCallWithHeld(mWindow.Get(), 1);
    Post(kMsgViewerClosed);
}

bool cTSWinProcViewStoryAlbum::OnGenMessage5(Window *window, WindowMessage *)
{
    mWindow = window;
    mHeardMessages.AddNotifications(this, nullptr);
    mManager = AlbumManager();

    mBin = new cTSWinProcSnapshotBin;
    PutInControl(window, kSnapshotBin, mBin.Get());
    mShownBin = mBin;
    mOthersBin = new cTSWinProcSnapshotBin(3);
    PutInControl(window, kOthersBin, mOthersBin.Get());
    mShots = new cTSWinProcAlbumShotsBin;
    PutInControl(window, kShotsBin, mShots.Get());
    mBlog = new cTSWinProcAlbumBlogBin;
    PutInControl(window, kBlogBin, mBlog.Get());

    FindEdit(window, kTitleEdit, mTitleEdit);
    FindEdit(window, kTextEdit, mTextEdit);
    return true;
}

bool cTSWinProcViewStoryAlbum::OnGenMessage6(Window *window, WindowMessage *)
{
    mTitleEdit = nullptr;
    mTextEdit = nullptr;
    mAlbum = nullptr;
    mShownBin = nullptr;
    DestroyBin(window, mBin);
    DestroyBin(window, mOthersBin);
    DestroyBin(window, mShots);
    DestroyBin(window, mBlog);
    mManager = nullptr;
    mWindow = nullptr;
    mHeardMessages.RemoveNotifications(this, nullptr);
    mPicture = "";
    return true;
}

bool cTSWinProcViewStoryAlbum::DoWinProcMessage(Window *window, WindowMessage *message)
{
    const auto *const edit = reinterpret_cast<const void *>(message->param1);
    switch (message->id) {
    case WindowMessage::kKeyDown:
        if (message->param1 == kEscape) {
            OnEscape();
            return false;
        }
        return true;
    case kEditLeft: OnEditLeft(edit); return true;
    case kEditChanged: OnEditChanged(edit); return true;
    case kEditEntered: OnEditEntered(edit); return true;
    default: return cRZWinProc4::DoWinProcMessage(window, message);
    }
}

// Escape leaves the text edit the player types in, or else closes the viewer.
void cTSWinProcViewStoryAlbum::OnEscape()
{
    const cRZAutoRefCount<cIGZUnknown> focus(static_cast<cIGZUnknown *>(WindowManager()->GetFocus()));
    cRZAutoRefCount<cIGZWinTextEdit> edit;
    // DEVIATION(ub-fix): 0x60f8b8 queries a null focus window unchecked; ours closes when nothing has focus.
    if (focus && focus->QueryInterface(cIGZWinTextEdit::kIID, edit.AsPPVoid())) {
        TakeFocus();
    } else {
        Close();
    }
}

// An empty edit gets its placeholder back.
void cTSWinProcViewStoryAlbum::OnEditLeft(const void *edit)
{
    if (edit == mTextEdit.Get()) {
        const cRZString placeholder = AlbumText(kTextPlaceholder);
        if (TextOf(mTextEdit.Get()).IsEmpty()) mTextEdit->SetText(&placeholder, false);
    } else if (edit == mTitleEdit.Get() && TextOf(mTitleEdit.Get()).IsEmpty()) {
        cRZString title;
        if (!MakeTitle(title)) return;
        mTitleEdit->SetText(&title, false);
        mAlbum->SetTitle(title.ToChar());
    }
}

void cTSWinProcViewStoryAlbum::OnEditChanged(const void *edit)
{
    if (edit == mTitleEdit.Get()) {
        const cRZString title = TextOf(mTitleEdit.Get());
        if (!title.IsEmpty() && mAlbum) mAlbum->SetTitle(title.ToChar());
    } else if (edit == mTextEdit.Get()) {
        cRZString text = TextOf(mTextEdit.Get());
        if (text.IsEmpty()) text = AlbumText(kTextPlaceholder).ToChar();
        cIAlbumEntry *const entry = mAlbum ? mAlbum->GetEntry(mShots ? mShots->GetSelected() : -1) : nullptr;
        if (entry) entry->SetText(text.ToChar());
    }
}

void cTSWinProcViewStoryAlbum::OnEditEntered(const void *edit)
{
    if (edit != mTextEdit.Get() || TextOf(mTextEdit.Get()).mString != AlbumText(kTextPlaceholder).mString) return;
    const cRZString nothing;
    mTextEdit->SetText(&nothing, false);
}

bool cTSWinProcViewStoryAlbum::OnCommand(Window *window, WindowMessage *message)
{
    return message->param1 == kCommandButtonClick && OnButton(window, message->param2);
}

bool cTSWinProcViewStoryAlbum::OnButton(Window *window, uint32_t button)
{
    switch (button) {
    case kTeleportButton:
        if (mManager) mManager->UnidentifiedSlot24(window);
        return true;
    case kSnapshotsButton:
        if (mMode == kBlogMode && mAlbum->GetStyle() == 1) mShots->Select(mBlog->GetSelected());
        SetMode(kSnapshotsMode);
        Refresh();
        return true;
    case kAlbumButton:
        if (mAlbum) mAlbum->SetStyle(0);
        SetMode(kAlbumMode);
        ShowAlbumPage();
        return true;
    case kBlogButton:
        if (mAlbum) mAlbum->SetStyle(1);
        SetMode(kBlogMode);
        ShowBlogPage();
        return true;
    case kStoryButton:
        if (!mAlbum) return true;
        if (mAlbum->GetStyle() == 1) {
            SetMode(kBlogMode);
            ShowBlogPage();
        } else {
            SetMode(kAlbumMode);
            ShowAlbumPage();
        }
        return true;

    case kAllPage:
    case kFamilyPage:
    case kNeighborhoodPage:
        ShowControl(kSnapshotBin, true);
        ShowControl(kOthersBin, false);
        mOthersBin->Clear();
        mShownBin = mBin;
        ShowSnapshots(button, true);
        return true;
    case kOthersPage:
        ShowControl(kSnapshotBin, false);
        mBin->Clear();
        ShowControl(kOthersBin, true);
        mShownBin = mOthersBin;
        ShowSnapshots(button, true);
        return false;
    case kFarEastButton:
    case kTropicalButton:
    case kMountainButton:
    case kElsewhereButton: ShowSnapshots(CurrentPage(), true); return false;

    case kNextButton: {
        TakeFocus();
        const int32_t next = mShots ? mShots->GetSelected() + 1 : 0;
        if (mShots && uint32_t(next) < mShots->GetCount()) {
            mShots->Select(next);
            ShowAlbumPage();
        }
        return true;
    }
    case kPreviousButton:
        TakeFocus();
        if (mShots) {
            mShots->Select(mShots->GetSelected() - 1);
            ShowAlbumPage();
        }
        return true;

    case kAddToAlbumButton: AddToAlbum(); return true;
    case kRemoveShotButton:
    case kRemoveBlogEntryButton:
    case kRemoveFromAlbumButton: RemoveShot(); return true;
    case kCloseButton: Close(); return true;
    default: return false;
    }
}

bool cTSWinProcViewStoryAlbum::DoMessage(void *message)
{
    cRZAutoRefCount<cIGZMessage2Standard> heard;
    if (!static_cast<cIGZMessage2 *>(message)->QueryInterface(cIGZMessage2Standard::kIid, heard.AsPPVoid())) return false;
    switch (heard->GetType()) {
    case kMsgSnapshotPicked: {
        if (heard->HasData1()) mPickedSnapshot = heard->GetData1();
        cRZAutoRefCount<cIGZString> thumbnail;
        if (heard->GetString(cRZString::kGZIID_cIGZString, thumbnail.AsPPVoid())) {
            mPicture = thumbnail->ToChar();
            ThumbnailToSnapshot(&mPicture, true);
            ShowSnapshots(CurrentPage(), false);
            UpdatePreview();
        }
        return true;
    }
    case kMsgDeleteSnapshot: DeleteSnapshot(); return true;
    case kMsgShotPicked: UpdatePreview(); return true;
    case kMsgCancelTool:
    case kMsgModeChange: Close(); return true;
    default: return false;
    }
}

void cTSWinProcViewStoryAlbum::ShowControl(uint32_t id, bool shown) const
{
    SetChildFlagNotify(mWindow.Get(), id, shown, false);
}

void cTSWinProcViewStoryAlbum::PressButton(uint32_t id, bool pressed) const
{
    FindChildAndSetEnabled(mWindow.Get(), id, pressed);
}

void cTSWinProcViewStoryAlbum::EnableControl(uint32_t id, bool enabled) const
{
    SetWindowEnabled(mWindow.Get(), id, enabled);
}

void cTSWinProcViewStoryAlbum::TakeFocus() const { WindowManager()->SetFocus(mWindow.Get()); }

// ---- What it shows ------------------------------------------------------------------------------------------------

void cTSWinProcViewStoryAlbum::Refresh()
{
    if (mWindow) TakeFocus();
    ShowControl(kSnapshotsPanel, true);
    ShowControl(kAlbumPanel, false);
    ShowControl(kBlogPanel, false);
    ShowControl(kTeleportButton, false);
    PressButton(kSnapshotsButton, true);
    PressButton(kStoryButton, false);
    ShowControl(kAlbumButton, false);
    ShowControl(kBlogButton, false);
    ShowSnapshots(CurrentPage(), true);
    RefillShots();
    UpdatePreview();
    ShowTitle();
}

void cTSWinProcViewStoryAlbum::ShowAlbumPage()
{
    ShowControl(kSnapshotsPanel, false);
    ShowControl(kAlbumPanel, true);
    ShowControl(kBlogPanel, false);
    ShowControl(kTeleportButton, false);
    PressButton(kSnapshotsButton, false);
    PressButton(kStoryButton, true);
    ShowControl(kAlbumButton, true);
    ShowControl(kBlogButton, true);
    PressButton(kAlbumButton, true);
    PressButton(kBlogButton, false);
    ShowShot();
}

void cTSWinProcViewStoryAlbum::ShowBlogPage()
{
    ShowControl(kSnapshotsPanel, false);
    ShowControl(kAlbumPanel, false);
    ShowControl(kBlogPanel, true);
    PressButton(kSnapshotsButton, false);
    PressButton(kStoryButton, true);
    ShowControl(kAlbumButton, true);
    ShowControl(kBlogButton, true);
    PressButton(kAlbumButton, false);
    PressButton(kBlogButton, true);
    ShowBlog();
}

void cTSWinProcViewStoryAlbum::ShowTitle()
{
    if (!mTitleEdit || !mManager || !mAlbum) return;
    cRZString title(*mAlbum->GetTitle());
    if (title.IsEmpty() && !MakeTitle(title)) return;
    mTitleEdit->SetText(&title, false);
}

bool cTSWinProcViewStoryAlbum::MakeTitle(cRZString &title) const
{
    cITSGameStateController *const game = GameStateIfAny();
    if (!game) return false;
    cITSNeighborhoodInfo *const neighborhood = mOwnerKind == kNeighborhoodAlbum ? game->GetNeighborhoodInfo() : nullptr;
    auto *const family = mOwnerKind == kFamilyAlbum ? As<cITSFamily>(game->GetActiveFamily()) : nullptr;
    if (neighborhood) {
        constexpr uint32_t kNeighborhoodTexts = 0x7f3a262a;
        cTSString format;
        format.Construct(0x84, 0xf, kNeighborhoodTexts, cTSString::kStringTableType);
        title.Sprintf(format.mString.ToChar(), neighborhood->GetName()->ToChar());
    } else if (family) {
        const bool isHousehold = family->GetField0C() == kStudentHousehold;
        const cRZString format((isHousehold ? TableText(0xc8, 1) : TableText(0x16, 8)).ToChar());
        title.Sprintf(format.ToChar(), family->GetName()->ToChar());
    }
    return true;
}

void cTSWinProcViewStoryAlbum::RefillShots()
{
    if (mShots) mShots->Refill();
}

void cTSWinProcViewStoryAlbum::ShowBlog()
{
    if (!mAlbum) return;
    if (mWindow) TakeFocus();
    const bool hasEntries = mAlbum->GetEntryCount() != 0;
    ShowControl(kTeleportButton, false);
    ShowControl(kRemoveBlogEntryButton, hasEntries);
    ShowControl(kNoBlogText, !hasEntries);
    if (!mBlog) return;
    mBlog->Refill();
    if (mShots) mBlog->Select(mShots->GetSelected());
}

void cTSWinProcViewStoryAlbum::ShowShot()
{
    if (!mManager) return;
    ShowControl(kNextButton, false);
    ShowControl(kPreviousButton, false);
    ShowControl(kNoShotsText, false);
    if (!mAlbum) return;
    if (mAlbum->GetEntryCount() == 0) {
        for (const PictureFrame &frame : kShotFrames) ShowControl(frame.frame, false);
        for (const uint32_t id : {kTeleportButton, kRemoveShotButton, kTextEdit, kTextFrame}) ShowControl(id, false);
        ShowControl(kNoShotsText, true);
        return;
    }
    if (!mShots) return;
    int32_t selected = mShots->GetSelected();
    if (selected == -1) {
        selected = 0;
        mShots->Select(selected);
    }
    ShowControl(kTeleportButton, false);
    ShowControl(kRemoveShotButton, true);
    if (selected != 0) ShowControl(kPreviousButton, true);
    if (uint32_t(selected) < mShots->GetCount() - 1) ShowControl(kNextButton, true);
    ShowControl(kTextEdit, true);
    ShowControl(kTextFrame, true);

    cIAlbumEntry *const entry = mAlbum->GetEntry(selected);
    if (!entry) return;
    cRZString text(*entry->GetText());
    if (text.IsEmpty()) text = AlbumText(kTextPlaceholder).ToChar();
    if (mTextEdit) {
        mTextEdit->SetText(&text, false);
        mTextEdit->ScrollToTop();
        mTextEdit->ScrollToBottom();
        mTextEdit->SetInsertIndex(text.Strlen());
    }
    const cRZString snapshot(*entry->GetSnapshot());
    if (!snapshot.IsEmpty()) ShowShotPicture(Joined(*CurrentAlbumDirectory(), snapshot));
}

void cTSWinProcViewStoryAlbum::ShowShotPicture(const cRZString &path)
{
    if (path.IsEmpty()) return;
    for (const PictureFrame &frame : kShotFrames) ShowControl(frame.frame, false);
    ShowInFrame(mWindow.Get(), path, kShotFrames);
}

void cTSWinProcViewStoryAlbum::ShowPreview() { ShowInFrame(mWindow.Get(), mPicture, kPreviewFrames); }

void cTSWinProcViewStoryAlbum::UpdatePreview()
{
    EnableControl(kAddToAlbumButton, !mPicture.IsEmpty());
    EnableControl(kRemoveFromAlbumButton, mShots->GetSelected() != -1);
    for (const PictureFrame &frame : kPreviewFrames) ShowControl(frame.frame, false);
    ShowControl(kTeleportButton, false);
    if (!mPicture.IsEmpty()) ShowPreview();
}

uint32_t cTSWinProcViewStoryAlbum::CurrentPage() const
{
    for (const uint32_t page : {kOthersPage, kFamilyPage, kNeighborhoodPage, kAllPage}) {
        if (FindChildIsOn(mWindow.Get(), page)) return page;
    }
    return kNoPage;
}

uint32_t cTSWinProcViewStoryAlbum::PictureKinds() const
{
    const auto isPressed = [this](uint32_t id) { return FindChildIsOn(mWindow.Get(), id) != 0; };
    if (isPressed(kAllPage)) return 0;
    if (isPressed(kFamilyPage)) return kSnapshotsOfAlbum | kSnapshotsAtHome;
    uint32_t kinds = kSnapshotsOfAlbum;
    if (mOwnerKind == kNeighborhoodAlbum) kinds |= kSnapshotsOfOthers;
    if (isPressed(kFarEastButton)) kinds |= kSnapshotsFarEast;
    if (isPressed(kTropicalButton)) kinds |= kSnapshotsTropical;
    if (isPressed(kMountainButton)) kinds |= kSnapshotsMountain;
    if (isPressed(kElsewhereButton)) kinds |= kSnapshotsElsewhere;
    return kinds;
}

void cTSWinProcViewStoryAlbum::ShowSnapshots(uint32_t page, bool readAgain)
{
    if (!mShownBin) return;
    const bool isAll = page == kAllPage;
    const bool isOwn = page == kFamilyPage || page == kNeighborhoodPage;
    const bool isOthers = page == kOthersPage;
    ShowControl(kAllHeading, isAll);
    ShowControl(kOwnHeading, isOwn);
    ShowControl(kOthersHeading, isOthers);
    PressButton(kAllPage, isAll);
    PressButton(kFamilyPage, isOwn);
    PressButton(kNeighborhoodPage, isOwn);
    PressButton(kOthersPage, isOthers);
    ShowControl(kFamilyPage, mOwnerKind == kFamilyAlbum);
    ShowControl(kNeighborhoodPage, mOwnerKind == kNeighborhoodAlbum);
    for (const uint32_t id : {kTropicalButton, kFarEastButton, kMountainButton, kElsewhereButton}) ShowControl(id, isOthers);
    const uint32_t kinds = PictureKinds();
    ShowOwnerTooltip();

    if (!mManager) return;
    if (mAlbum) mShownBin->SetAlbumId(mAlbum->GetId());
    if (readAgain) {
        mShownBin->Clear();
        auto *const cursors = static_cast<cIGZCursorManager *>(WindowManager()->GetCursorManager());
        cursors->PushAutoCursor(kSnapshotsCursor);
        mShownBin->Fill(kinds);
        cursors->PopAutoCursor();
    }
    ShowSnapshotCount(page);
}

// The name of the album's owner, on the button of its own snapshots.
void cTSWinProcViewStoryAlbum::ShowOwnerTooltip() const
{
    const bool isFamily = mOwnerKind == kFamilyAlbum;
    cRZAutoRefCount<cIGZWinBtn> button;
    mWindow->GetChildInterfaceRecursive(isFamily ? kFamilyPage : kNeighborhoodPage, cIGZWinBtn::kIID, button.AsPPVoid());
    if (!button) return;
    if (!isFamily) {
        cITSNeighborhoodInfo *const neighborhood = GameState()->GetNeighborhoodInfo();
        if (neighborhood) button->SetTooltip(neighborhood->GetName());
    } else if (cITSLotInfo *const lot = GameState()->CurrentLot()) {
        auto *const families = As<cITSFamilyManager>(TSGlobals()->GetFamilyManager());
        cITSFamily *const family = families->FindFamilyByLot(lot->GetLotNumber());
        if (family) button->SetTooltip(family->GetName());
    }
}

// The delete button, or a text that says why there is nothing to delete.
void cTSWinProcViewStoryAlbum::ShowSnapshotCount(uint32_t page)
{
    const bool hasSnapshots = int32_t(mShownBin->GetCount()) > 0;
    ShowControl(kDeleteSnapshotButton, hasSnapshots);
    if (hasSnapshots) {
        ShowControl(kNoSnapshotsText, false);
        // Of all the snapshots only those of the default album can go. The path ends in "<album>_<number>.jpg".
        bool canDelete = !mPicture.IsEmpty();
        if (canDelete && page == kAllPage) {
            const std::string &path = mPicture.mString;
            const std::string album = path.substr(path.size() - std::min<size_t>(path.size(), 21), 8);
            canDelete = hexparse::ParseHex32(album.c_str()) == cAlbumManager::kDefaultAlbumId;
        }
        EnableControl(kDeleteSnapshotButton, canDelete);
        return;
    }

    cRZAutoRefCount<cIGZWinText> label;
    if (!mWindow->GetChildInterfaceRecursive(kNoSnapshotsText, cIGZWinText::kIID, label.AsPPVoid())) return;
    As<Window>(label->GetWindow())->SetVisible(1);
    cRZString text;
    if (page == kOthersPage) {
        text = TableText(0xb7, 0x75).ToChar();
    } else if (page == kAllPage || mOwnerKind != kFamilyAlbum) {
        text = AlbumText(0x2e).ToChar();
    } else {
        cITSGameStateController *const game = GameStateIfAny();
        auto *const family = game ? As<cITSFamily>(game->GetActiveFamily()) : nullptr;
        if (!family) return;
        const bool isHousehold = family->GetField0C() == kStudentHousehold;
        text = (isHousehold ? TableText(0xcb, 2) : TableText(kAlbumTexts, 0x2d)).ToChar();
    }
    label->SetCaption(&text);
}

// ---- What the buttons do ------------------------------------------------------------------------------------------

void cTSWinProcViewStoryAlbum::ThumbnailToSnapshot(cRZString *name, bool inAlbumDirectory)
{
    *name = WithPrefix(cRZString(*name), kThumbnailPrefix, kSnapshotPrefix, inAlbumDirectory).ToChar();
}

void cTSWinProcViewStoryAlbum::SnapshotToThumbnail(cRZString *name, bool inAlbumDirectory)
{
    *name = WithPrefix(cRZString(*name), kSnapshotPrefix, kThumbnailPrefix, inAlbumDirectory).ToChar();
}

void cTSWinProcViewStoryAlbum::AddToAlbum()
{
    if (mPicture.IsEmpty() || !mAlbum) return;
    const cRZAutoRefCount<cIAlbumEntry> entry(new cAlbumEntry);

    cRZFileName file(mPicture);
    cRZString name = BuiltString([&](cRZString *out) { file.GetFileName(out); });
    cRZString ids(*file.GetName()); // "<letter>snapshot_<album>_<number>"
    const cRZString letter = SplitOff(ids, kSnapshotPrefix);
    const uint32_t albumId = hexparse::ParseHex32(ids.ToChar());
    SplitOff(ids, "_");
    const uint32_t number = hexparse::ParseHex32(ids.ToChar());
    const uint32_t ownId = mAlbum->GetId();
    if (albumId != 0 && albumId != ownId) {
        cRZString source;
        cRZString target;
        FormatSnapshotPath(albumId, number, &letter, &source);
        FormatSnapshotPath(ownId, number, &letter, &target);
        if (!cRZFile::PathExists(target) && !CopyWithNewTime(source, target)) return;
        FormatThumbnailPath(albumId, number, &letter, &source);
        FormatThumbnailPath(ownId, number, &letter, &target);
        CopyWithNewTime(source, target);
        FormatSnapshotFilename(ownId, number, &name, false);
        if (!letter.IsEmpty()) name = Joined(letter, name).ToChar();
    }

    entry->SetSnapshot(name.ToChar());
    SnapshotToThumbnail(&name, false);
    entry->SetThumbnailFilename(name.ToChar());
    mAlbum->AddEntry(entry.Get(), mShots ? mShots->GetSelected() : -1);
    mPicture = "";
    Refresh();
    if (mShownBin) mShownBin->ShowIndex(mPickedSnapshot);
}

void cTSWinProcViewStoryAlbum::RemoveShot()
{
    if (!IsConfirmed(0x27, 0x28)) return;
    if (mAlbum && mShots) {
        const int32_t index = mShots->GetSelected();
        cRZString thumbnail;
        cRZString snapshot;
        if (cIAlbumEntry *const entry = mAlbum->GetEntry(index)) {
            thumbnail = entry->GetThumbnailFilename()->ToChar();
            snapshot = entry->GetSnapshot()->ToChar();
        }
        const cRZString directory(*CurrentAlbumDirectory());
        const cRZString thumbnailPath = Joined(directory, thumbnail);
        const cRZString snapshotPath = Joined(directory, snapshot);
        mAlbum->RemoveEntry(index);

        // The copy the album made of another album's snapshot goes with the entry.
        const bool isCopy = IsCopy(snapshot, snapshotPath);
        if (isCopy) {
            DeleteWritableFile(snapshotPath);
            DeleteWritableFile(thumbnailPath);
        }
        if (mMode == kSnapshotsMode) {
            ShowSnapshots(CurrentPage(), true);
            if (!isCopy && mShownBin && !thumbnail.IsEmpty()) mShownBin->SelectByName(snapshot.ToChar());
        }
        const uint32_t count = mAlbum->GetEntryCount();
        if (count != 0 && uint32_t(index) >= count) mShots->Select(index - 1);
    }
    MessageServer()->MessageSend(NewMessage(kMsgAlbumEntryRemoved).Get());
    RefillShots();
    ShowShot();
    ShowBlog();
    UpdatePreview();
}

void cTSWinProcViewStoryAlbum::DeleteSnapshot()
{
    if (!mShownBin) return;
    cRZString thumbnail;
    if (mShownBin->GetSelectedName(&thumbnail)) {
        thumbnail = Joined(*CurrentAlbumDirectory(), thumbnail).ToChar();
        if (!cRZFile::PathExists(thumbnail) || !IsConfirmed(0x25, 0x26)) return;
        DeleteWritableFile(thumbnail);
        // ORIGINAL-BUG: 0x60f21c puts the album directory in front a second time, so that the snapshot itself is not found
        // and stays on the disk.
        cRZString snapshot(thumbnail);
        ThumbnailToSnapshot(&snapshot, true);
        if (cRZFile::PathExists(snapshot)) DeleteWritableFile(snapshot);
        mPicture = "";
        Refresh();
    }
    mShownBin->ShowIndex(mPickedSnapshot);
}

// ---- The game's RVAs ------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcViewStoryAlbumAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if ((flags & 1) != 0) operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall Adapters::DoWinProcMessage(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::DoWinProcMessage(window, message);
}
bool __fastcall Adapters::OnGenMessage5(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall Adapters::OnGenMessage6(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
bool __fastcall Adapters::OnCommand(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnCommand(window, message);
}
bool __fastcall Adapters::CreateViewWindow(Face *face, void *, void **controls)
{
    return static_cast<Self *>(face)->Self::CreateViewWindow(controls);
}
bool __fastcall Adapters::Hide(Face *face, void *) { return static_cast<Self *>(face)->Self::Hide(); }
bool __fastcall Adapters::Show(Face *face, void *) { return static_cast<Self *>(face)->Self::Show(); }
bool __fastcall Adapters::DoMessage(cIGZMessageTarget2 *face, void *, void *message)
{
    return static_cast<Self *>(face)->Self::DoMessage(message);
}
void __fastcall Adapters::Close(Self *self, void *) { self->Close(); }
bool __fastcall Adapters::OnButton(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->OnButton(window, message->param2);
}
void __fastcall Adapters::Refresh(Self *self, void *) { self->Refresh(); }
void __fastcall Adapters::ShowAlbumPage(Self *self, void *) { self->ShowAlbumPage(); }
void __fastcall Adapters::ShowBlogPage(Self *self, void *) { self->ShowBlogPage(); }
void __fastcall Adapters::ShowTitle(Self *self, void *) { self->ShowTitle(); }
void __fastcall Adapters::ShowBlog(Self *self, void *) { self->ShowBlog(); }
void __fastcall Adapters::ShowShot(Self *self, void *) { self->ShowShot(); }
void __fastcall Adapters::ShowShotPicture(Self *self, void *, const cRZString *path) { self->ShowShotPicture(*path); }
void __fastcall Adapters::ShowPreview(Self *self, void *) { self->ShowPreview(); }
void __fastcall Adapters::UpdatePreview(Self *self, void *) { self->UpdatePreview(); }
void __fastcall Adapters::RefillShots(Self *self, void *) { self->RefillShots(); }
void __fastcall Adapters::ShowSnapshots(Self *self, void *, uint32_t page, bool readAgain)
{
    self->ShowSnapshots(page, readAgain);
}
uint32_t __fastcall Adapters::CurrentPage(Self *self, void *) { return self->CurrentPage(); }
uint32_t __fastcall Adapters::PictureKinds(Self *self, void *) { return self->PictureKinds(); }
void __fastcall Adapters::AddToAlbum(Self *self, void *) { self->AddToAlbum(); }
void __fastcall Adapters::RemoveShot(Self *self, void *) { self->RemoveShot(); }
void __fastcall Adapters::DeleteSnapshot(Self *self, void *) { self->DeleteSnapshot(); }
void __fastcall Adapters::ThumbnailToSnapshot(Self *, void *, cRZString *name, bool inAlbumDirectory)
{
    Self::ThumbnailToSnapshot(name, inAlbumDirectory);
}
void __fastcall Adapters::SnapshotToThumbnail(Self *, void *, cRZString *name, bool inAlbumDirectory)
{
    Self::SnapshotToThumbnail(name, inAlbumDirectory);
}

} // namespace nTSUI
