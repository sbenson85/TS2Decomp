// The photo album dialogs (src/ui/cTSWinProcPhotoAlbumDialogs.h). Built /O1 as the game's.
#include "ui/cTSWinProcPhotoAlbumDialogs.h"

#include "gz/GZCOM.h"
#include "gz/cGZBuffer.h"
#include "gz/cGZLegacyControl.h" // cIGZWinProcHost
#include "gz/cGZMessageServer2.h"
#include "gz/cGZWin.h" // SetChildFlagNotify
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinText.h"
#include "gz/cRZCursor.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "misc/HexParse.h"
#include "misc/UtilitiesC.h"
#include "misc/UtilitiesD.h"
#include "rz/DirectoryScan.h"
#include "rz/MiscHelpersA.h" // ServiceCallWithHeld
#include "rz/PathFileOps.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/TopCallersA.h" // SetWindowEnabled
#include "rz/cRZFile.h"
#include "rz/cRZFileName.h"
#include "sg/cObject.h"
#include "sg/cTextureManager.h"
#include "simantics/PrimAA.h"
#include "simantics/cTSBehavior.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSObjectHeld.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSSimulator.h"
#include "ts/cTSString.h"
#include "ui/AlbumPictures.h"
#include "ui/CustomPaintingHelpers.h"
#include "ui/VacationDialogParts.h" // LoadScriptWindow, CenterInMainWindow
#include "ui/cAlbumEntry.h"
#include "ui/cAlbumManager.h"
#include "ui/cAlbumManagerHelpers.h"
#include "ui/cAlbumManagerImages.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUICASComponent.h"
#include "ui/cTSWinProcViewStoryAlbum.h" // the names of a picture's two files
#include "ui/cTSWinSceneGraph.h"         // UIMakeMoneyString

#include <algorithm>
#include <ctime>

#pragma comment(linker, "/alternatename:_cTSWinProcCreatePhotoAlbum_Constructor=??0cTSWinProcCreatePhotoAlbum@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcCreatePhotoAlbum_Destructor=??1cTSWinProcCreatePhotoAlbum@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCreatePhotoAlbum_vftable=??_7cTSWinProcCreatePhotoAlbum@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCreatePhotoAlbum_msgtarget2_vftable=??_7cTSWinProcCreatePhotoAlbum@@6BcIGZMessageTarget2@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCreatePhotoAlbum_objectdialog_vftable=??_7cTSWinProcCreatePhotoAlbum@@6BcITSObjectDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCreatePhotoAlbum_face_vftable=??_7cTSWinProcCreatePhotoAlbum@@6BcITSWinProcCreatePhotoAlbum@@@")

#pragma comment(linker, "/alternatename:_cTSWinProcViewPhotoAlbum_Constructor=??0cTSWinProcViewPhotoAlbum@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcViewPhotoAlbum_Destructor=??1cTSWinProcViewPhotoAlbum@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcViewPhotoAlbum_vftable=??_7cTSWinProcViewPhotoAlbum@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcViewPhotoAlbum_msgtarget2_vftable=??_7cTSWinProcViewPhotoAlbum@@6BcIGZMessageTarget2@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcViewPhotoAlbum_objectdialog_vftable=??_7cTSWinProcViewPhotoAlbum@@6BcITSObjectDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcViewPhotoAlbum_face_vftable=??_7cTSWinProcViewPhotoAlbum@@6BcITSWinProcViewPhotoAlbum@@@")

using Window = ifaces::cIGZWin;
using namespace nTSUI;
using namespace nTSUI::album;

namespace {

constexpr uint32_t kCreateScript = 0xacdc4000;
constexpr uint32_t kViewScript = 0xacdc4001;

constexpr int32_t kEscape = 0x1b;
constexpr uint32_t kCommandButtonClick = 0x287259f6;

// The message server's.
constexpr uint32_t kMsgCancelTool = 0x8ca297e2;
constexpr uint32_t kMsgPictureAdded = 0x6d067282;     // sent by cAlbumManager::SnapPicture; heard, and not acted on
// the main window has another size; the constructor (0x7092d6) adds it, but DoMessage has no case for it
constexpr uint32_t kMsgMainWindowResized = 0x8dde6e6f;

// The windows of the scripts. The viewer has its shots where the other dialog has the snapshots.
constexpr uint32_t kPictureFrame = 0x4ded4ca8;
constexpr uint32_t kPictureImage = 0x6ded4cb5; // its own image is the mask of the pictures shown in it
constexpr uint32_t kSnapshotBin = 0x6c855807;
constexpr uint32_t kViewerShotsBin = 0x6c855807;
constexpr uint32_t kShotsBin = 0x4debc7e1;
constexpr uint32_t kNoSnapshotsText = 0xcd869748;
constexpr uint32_t kDeleteSnapshotButton = 0xec80057a;
constexpr uint32_t kAddToAlbumButton = 0x2c8006bf;
constexpr uint32_t kRemoveShotButton = 0xecbce67f;
constexpr uint32_t kCloseButton = 0xcc800571;
constexpr uint32_t kMakePaintingButton = 0x71;
constexpr uint32_t kMakeAlbumButton = 0x72;

constexpr uint32_t kSnapshotRows = 2;
constexpr uint32_t kMostShots = 15;
constexpr uint32_t kSnapshotsCursor = 0xf;

// The family's own snapshots, but only those with a kind letter: the ones taken at home are not offered.
constexpr uint32_t kOfferedSnapshots = kSnapshotsOfAlbum | kSnapshotsTropical | kSnapshotsFarEast | kSnapshotsMountain |
                                       kSnapshotsElsewhere;

// The objects the family buys here, and the field of their definitions that is the price.
constexpr uint32_t kPaintingObject = 0xb34f535f;
constexpr uint32_t kAlbumObject = 0xb2ddef6b;
constexpr uint32_t kFieldPrice = 0x12;

// The target's arguments (cITSObject::GetArgument). The viewer finds the album's id in the first two.
enum CreateArgument : uint32_t {
    kIsPainting = 0,
    kAlbumIdLow = 1,
    kAlbumIdHigh = 2,
    kPictureIdLow = 4,
    kPictureIdHigh = 5,
};
enum ViewArgument : uint32_t { kShownAlbumIdLow = 0, kShownAlbumIdHigh = 1 };

// The arguments of the object the painting goes on: which part of its model that is, and whose text table names it.
constexpr uint32_t kArgumentSubset = 0;
constexpr uint32_t kArgumentSubsetScope = 1;
enum SubsetScope : int16_t { kSemiGlobalSubset = 1, kGlobalSubset = 2 }; // else the object's own

constexpr uint16_t kMaterialTextTable = 0x88;
constexpr uint16_t kTemplateMaterialEntry = 1;
constexpr uint16_t kSubsetTextTable = 0x87;
constexpr uint32_t kGlobalsGroup = 0x7fd46cd0;
constexpr uint8_t kLoadLocalized = 1; // UNKNOWN: what cTSString's load flag 1 does; 0x709d9e gives it
constexpr uint32_t kModelClassId = 0xfa1c39f7;
constexpr uint32_t kColorFormat8888 = 9;

ifaces::cIGZWinMgr *WindowManager() { return static_cast<ifaces::cIGZWinMgr *>(GetCachedServiceObjectD()); }

ifaces::GscObjectTable *ObjectTable()
{
    cITSGlobals *const globals = TSGlobals();
    return globals ? globals->GetObjectTable() : nullptr;
}

cITSObjectSelector *FindDefinition(uint32_t guid)
{
    return static_cast<cITSObjectSelector *>(TSGlobals()->GetObjectDefTable()->FindRecord(guid));
}

int16_t PriceOf(cITSObjectSelector &object) { return static_cast<int16_t>(object.GetDefinition()->GetField(kFieldPrice)); }

// Puts the price of an object behind the tooltip of the button that buys it.
void ShowPrice(Window *window, uint32_t id, uint32_t guid)
{
    cRZAutoRefCount<cIGZWinBtn> button;
    if (!window->GetChildInterfaceRecursive(id, cIGZWinBtn::kIID, button.AsPPVoid())) return;
    cRZString tooltip;
    button->GetTooltip(&tooltip);
    if (cITSObjectSelector *const object = FindDefinition(guid)) {
        tooltip.mString += " " + UIMakeMoneyString(PriceOf(*object))->mString;
    }
    button->SetTooltip(&tooltip);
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

// Whether the album directory has an older snapshot with the number of the one named `snapshot`: then that one is a copy
// the album took over from another's.
// ORIGINAL-BUG: 0x70a2fe asks for names that begin with "snapshot_", and those of the snapshots this dialog offers have a
// kind letter before that. So it only ever finds others, and the copies stay on the disk.
bool IsCopy(const cRZString &snapshot, const cRZString &path)
{
    cRZString rest(snapshot);
    SplitOff(rest, kSnapshotPrefix);
    SplitOff(rest, "_");
    const cRZString number = SplitOff(rest, ".");
    const uint32_t time = PathFileTime(&path, 2);

    const cRZString directory(*CurrentAlbumDirectory());
    const cRZString prefix(kSnapshotPrefix);
    dscan::PathList files;
    DirectoryScan(&directory, false, false, false).ListFiles(&files);
    return std::any_of(files.begin(), files.end(), [&](const dscan::Path &file) {
        cRZString name(file.s);
        if (!name.StartsWith(prefix, true) || SplitOff(name, number.ToChar()).IsEmpty()) return false;
        const cRZString other = Joined(directory, file.s);
        return PathFileTime(&other, 2) < time;
    });
}

// Hands a new bin to the control that is to have it as its window procedure.
template <class Bin> void PutInControl(Window *window, uint32_t id, Bin *bin)
{
    cRZAutoRefCount<cIGZWinProcHost> host;
    if (!window->GetChildInterfaceRecursive(id, cIGZWinProcHost::kIID, host.AsPPVoid())) return;
    cRZAutoRefCount<cIGZWinProc> procedure;
    if (bin->QueryInterface(cIGZWinProc::kIid, procedure.AsPPVoid())) host->SetWinProc(procedure.Get());
}

template <class Bin> void DestroyBin(Window *window, cRZAutoRefCount<Bin> &bin)
{
    if (!bin) return;
    window->DestroyWindow(bin->GetWindow());
    bin = nullptr;
}

// A text of an object's own string tables.
class ObjectText : public cTSString {
public:
    ObjectText(uint16_t table, uint16_t entry, uint32_t group)
    {
        Construct(table, entry, group, kLoadLocalized, kStringTableType);
    }
    ~ObjectText() { Destruct(); }
};

} // namespace

// ---- What the two dialogs do alike ----------------------------------------------------------------------------------

template <class Face> PhotoAlbumDialog<Face>::PhotoAlbumDialog() {}

template <class Face> PhotoAlbumDialog<Face>::~PhotoAlbumDialog() noexcept {}

template <class Face> bool PhotoAlbumDialog<Face>::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    switch (riid) {
    case cITSObjectDialog::kIID: *ppv = static_cast<cITSObjectDialog *>(this); break;
    case Face::kIid: *ppv = static_cast<Face *>(this); break;
    default: return cRZWinProc4::QueryInterface(riid, ppv);
    }
    AddRef();
    return true;
}

template <class Face> cRZString &PhotoAlbumDialog<Face>::GetName()
{
    static cRZString name;
    return name;
}

template <class Face> bool PhotoAlbumDialog<Face>::LoadWindow(uint32_t script)
{
    if (!mWindow) vacation_ui::LoadScriptWindow(script, this);
    return mWindow.Get() != nullptr;
}

template <class Face> void PhotoAlbumDialog<Face>::Attach(Window *window, MessageIdSet &heard)
{
    mWindow = window;
    heard.AddNotifications(this, nullptr);
    mManager = AlbumManager();
}

template <class Face> void PhotoAlbumDialog<Face>::Detach(MessageIdSet &heard)
{
    mManager = nullptr;
    mWindow = nullptr;
    heard.RemoveNotifications(this, nullptr);
    mPicture = "";
}

template <class Face> void PhotoAlbumDialog<Face>::RunModally(ifaces::cIGZWinMgr *windows)
{
    mWindow->SetVisible(1);
    mWindow->BringToFront();
    auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    if (toolbar) toolbar->PushPause();
    windows->DoModal(mWindow.Get());
    if (toolbar) toolbar->PopPause();
}

template <class Face> void PhotoAlbumDialog<Face>::Hide()
{
    if (!mWindow) return;
    mWindow->Hide();
    mIsShowing = false;
}

template <class Face> void PhotoAlbumDialog<Face>::Close()
{
    Hide();
    ServiceCallWithHeld(mWindow.Get(), 1);
}

template <class Face> void PhotoAlbumDialog<Face>::ShowPicture()
{
    if (mPicture.IsEmpty()) return;
    const auto picture = LoadedPicture(mPicture);
    if (!picture) return;
    SetChildFlagNotify(mWindow.Get(), kPictureFrame, true, false);
    cRZAutoRefCount<cIGZWinBitmap> bitmap;
    mWindow->GetChildInterfaceRecursive(kPictureImage, cIGZWinBitmap::kIID, bitmap.AsPPVoid());
    if (!bitmap) return;
    cRZAutoRefCount<cIGZBuffer> mask;
    bitmap->GetImage(cIGZBuffer::kIid, mask.AsPPVoid());
    if (mask) album::ShowPicture(bitmap.Get(), picture.Get(), mask->GetWidth(), mask->GetHeight(), mask.Get());
}

template class PhotoAlbumDialog<cITSWinProcCreatePhotoAlbum>;
template class PhotoAlbumDialog<cITSWinProcViewPhotoAlbum>;

// ---- cTSWinProcCreatePhotoAlbum -------------------------------------------------------------------------------------

cITSWinProcCreatePhotoAlbum *__cdecl cTSWinProcCreatePhotoAlbum::Create() { return new cTSWinProcCreatePhotoAlbum; }

cTSWinProcCreatePhotoAlbum::cTSWinProcCreatePhotoAlbum()
{
    for (const uint32_t heard : {uint32_t(kMsgSnapshotPicked), uint32_t(kMsgDeleteSnapshot), uint32_t(kMsgShotPicked),
                                 kMsgPictureAdded, kMsgMainWindowResized, kMsgCancelTool}) {
        mHeardMessages.insert(heard);
    }
}

cTSWinProcCreatePhotoAlbum::~cTSWinProcCreatePhotoAlbum() noexcept
{
    mBin = nullptr;
    mShots = nullptr;
    mWindow = nullptr;
}

void cTSWinProcCreatePhotoAlbum::SetTarget(cTSObject *target)
{
    mState = kIdle;
    mTarget = As<cITSObject>(target);
}

cTSObject *cTSWinProcCreatePhotoAlbum::GetTarget() { return As<cTSObject>(mTarget); }

void cTSWinProcCreatePhotoAlbum::Bind(cITSObjectHandle *object, const void *)
{
    mState = kIdle;
    if (!mTarget || !object) return;
    if (ifaces::GscObjectTable *const objects = ObjectTable()) {
        mObject = static_cast<cITSObject *>(objects->FindObject(object->GetObjectId()));
    }
}

bool cTSWinProcCreatePhotoAlbum::Show()
{
    ifaces::cIGZWinMgr *const windows = WindowManager();
    if (LoadWindow(kCreateScript) && !mIsShowing && windows) {
        mIsShowing = true;
        mState = kOpen;
        if (mManager) {
            uint32_t id = 0;
            GZCOM()->CreateGuid(&id);
            mManager->SelectAlbum(id);
            mAlbum = mManager->GetCurrentAlbum();
            mManager->SaveAlbum();
        }
        vacation_ui::CenterInMainWindow(windows, mWindow.Get());
        ShowSnapshots(true);
        RefillShots();
        UpdateMakeButtons();
        UpdateButtons();
        RunModally(windows);
    }
    mIsShowing = false; // also when it is showing, as the original's
    return true;
}

bool cTSWinProcCreatePhotoAlbum::OnGenMessage5(Window *window, WindowMessage *)
{
    Attach(window, mHeardMessages);
    mBin = new cTSWinProcSnapshotBin(kSnapshotRows);
    PutInControl(window, kSnapshotBin, mBin.Get());
    mShots = new cTSWinProcAlbumShotsBin;
    PutInControl(window, kShotsBin, mShots.Get());
    ShowPrice(window, kMakePaintingButton, kPaintingObject);
    ShowPrice(window, kMakeAlbumButton, kAlbumObject);
    CreatePainting();
    return true;
}

bool cTSWinProcCreatePhotoAlbum::OnGenMessage6(Window *window, WindowMessage *)
{
    mAlbum = nullptr;
    DestroyBin(window, mBin);
    DestroyBin(window, mShots);
    Detach(mHeardMessages);
    return true;
}

bool cTSWinProcCreatePhotoAlbum::DoWinProcMessage(Window *window, WindowMessage *message)
{
    if (message->id != WindowMessage::kKeyDown) return cRZWinProc4::DoWinProcMessage(window, message);
    if (message->param1 != kEscape) return true;
    // Escape leaves the text edit the player types in, or else closes the dialog.
    const cRZAutoRefCount<cIGZUnknown> focus(static_cast<cIGZUnknown *>(WindowManager()->GetFocus()));
    cRZAutoRefCount<cIGZWinTextEdit> edit;
    // DEVIATION(ub-fix): 0x709bea queries a null focus window unchecked; ours cancels when nothing has focus.
    if (focus && focus->QueryInterface(cIGZWinTextEdit::kIID, edit.AsPPVoid())) {
        WindowManager()->SetFocus(mWindow.Get());
    } else {
        Cancel();
    }
    return false;
}

bool cTSWinProcCreatePhotoAlbum::OnCommand(Window *window, WindowMessage *message)
{
    return message->param1 == static_cast<int32_t>(kCommandButtonClick) && OnButton(window, message);
}

bool cTSWinProcCreatePhotoAlbum::OnButton(Window *, WindowMessage *message)
{
    switch (static_cast<uint32_t>(message->param2)) {
    case kMakePaintingButton: MakePainting(); return true;
    case kMakeAlbumButton: MakeAlbum(); return true;
    case kAddToAlbumButton: AddToAlbum(); return true;
    case kRemoveShotButton: RemoveShot(); return true;
    case kCloseButton: Cancel(); return true;
    default: return false;
    }
}

bool cTSWinProcCreatePhotoAlbum::DoMessage(void *message)
{
    cRZAutoRefCount<cIGZMessage2Standard> heard;
    if (!static_cast<cIGZMessage2 *>(message)->QueryInterface(cIGZMessage2Standard::kIid, heard.AsPPVoid())) return false;
    switch (heard->GetType()) {
    case kMsgSnapshotPicked: {
        if (heard->HasData1()) mPickedSnapshot = heard->GetData1();
        cRZAutoRefCount<cIGZString> thumbnail;
        if (heard->GetString(cRZString::kGZIID_cIGZString, thumbnail.AsPPVoid())) {
            mPicture = thumbnail->ToChar();
            cTSWinProcViewStoryAlbum::ThumbnailToSnapshot(&mPicture, true);
            ShowSnapshots(false);
            ShowPicture();
            UpdateMakeButtons();
            UpdateButtons();
        }
        return true;
    }
    case kMsgCancelTool: Close(); return true;
    default: return false;
    }
}

void cTSWinProcCreatePhotoAlbum::Cancel()
{
    mManager->SelectAlbum(0);
    mManager->DeleteAlbum(mAlbum->GetId());
    mState = kCancelled;
    Close();
}

void cTSWinProcCreatePhotoAlbum::MakePainting()
{
    SavePainting();
    mState = kCommandA;
    mTarget->SetArgument(kIsPainting, 1);
    Close();
}

void cTSWinProcCreatePhotoAlbum::MakeAlbum()
{
    mManager->SaveAlbum();
    mTarget->SetArgument(kAlbumIdHigh, mAlbum->GetId() >> 16);
    mTarget->SetArgument(kAlbumIdLow, mAlbum->GetId());
    mTarget->SetArgument(kIsPainting, 0);
    mState = kCommandA;
    Close();
}

// ---- What the dialog shows ------------------------------------------------------------------------------------------

void cTSWinProcCreatePhotoAlbum::ShowSnapshots(bool readAgain)
{
    if (!mBin || !mManager) return;
    if (mAlbum) mBin->SetAlbum(mAlbum.Get());
    if (readAgain) {
        mBin->Clear();
        auto *const cursors = static_cast<cIGZCursorManager *>(WindowManager()->GetCursorManager());
        cursors->PushAutoCursor(kSnapshotsCursor);
        mBin->Fill(kOfferedSnapshots);
        cursors->PopAutoCursor();
    }

    // The delete button, or a text that says why there is nothing to delete.
    const bool hasSnapshots = int32_t(mBin->GetCount()) > 0;
    SetChildFlagNotify(mWindow.Get(), kDeleteSnapshotButton, hasSnapshots, false);
    if (hasSnapshots) {
        SetChildFlagNotify(mWindow.Get(), kNoSnapshotsText, false, false);
        SetWindowEnabled(mWindow.Get(), kDeleteSnapshotButton, !mPicture.IsEmpty());
        return;
    }
    cRZAutoRefCount<cIGZWinText> label;
    if (!mWindow->GetChildInterfaceRecursive(kNoSnapshotsText, cIGZWinText::kIID, label.AsPPVoid())) return;
    As<Window>(label->GetWindow())->SetVisible(1);
    label->SetCaption(TableText(0xb7, 0x74).AsInterface());
}

void cTSWinProcCreatePhotoAlbum::RefillShots()
{
    if (!mShots) return;
    mShots->SetAlbum(mAlbum.Get());
    mShots->Refill();
}

void cTSWinProcCreatePhotoAlbum::UpdateButtons()
{
    SetWindowEnabled(mWindow.Get(), kAddToAlbumButton, !mPicture.IsEmpty() && mShots && mShots->GetCount() < kMostShots);
    SetWindowEnabled(mWindow.Get(), kRemoveShotButton, mShots->GetSelected() != -1);
    ShowPicture();
}

// A painting is made while the album is empty, the album when it is not, and either only if the family can pay for it.
void cTSWinProcCreatePhotoAlbum::UpdateMakeButtons()
{
    const auto canPayFor = [](uint32_t guid) {
        const int32_t funds = static_cast<cITSSimulator *>(TSGlobals()->GetSimulator())->GetFamilyFunds();
        // DEVIATION(ub-fix): 0x70aa3b and 0x70aa7b use an object that is not found; ours cannot be paid for.
        cITSObjectSelector *const object = FindDefinition(guid);
        return object && PriceOf(*object) <= funds;
    };
    const bool hasShots = mAlbum->GetEntryCount() != 0;
    SetWindowEnabled(mWindow.Get(), kMakeAlbumButton, hasShots && canPayFor(kAlbumObject));
    SetWindowEnabled(mWindow.Get(), kMakePaintingButton, !hasShots && !mPicture.IsEmpty() && canPayFor(kPaintingObject));
}

// ---- The album ------------------------------------------------------------------------------------------------------

void cTSWinProcCreatePhotoAlbum::AddToAlbum()
{
    if (mPicture.IsEmpty() || !mAlbum) return;
    const cRZAutoRefCount<cIAlbumEntry> entry(new cAlbumEntry);

    const auto fileNameOf = [](const cRZString &path) {
        cRZFileName file(path);
        return BuiltString([&](cRZString *out) { file.GetFileName(out); });
    };
    cRZString name = fileNameOf(mPicture);
    cRZFileName file(mPicture);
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
        name = fileNameOf(target).ToChar();
        FormatThumbnailPath(albumId, number, &letter, &source);
        FormatThumbnailPath(ownId, number, &letter, &target);
        CopyWithNewTime(source, target);
    }

    entry->SetSnapshot(name.ToChar());
    cTSWinProcViewStoryAlbum::SnapshotToThumbnail(&name, false);
    entry->SetThumbnailFilename(name.ToChar());
    mAlbum->AddEntry(entry.Get(), mShots ? mShots->GetSelected() : -1);
    mPicture = "";
    ShowSnapshots(true);
    RefillShots();
    UpdateMakeButtons();
    UpdateButtons();
    if (mBin) mBin->ShowIndex(mPickedSnapshot);
}

void cTSWinProcCreatePhotoAlbum::RemoveShot()
{
    if (mAlbum && mShots) {
        const int32_t index = mShots->GetSelected();
        cRZString thumbnail;
        cRZString snapshot;
        cRZString thumbnailPath;
        cRZString snapshotPath;
        if (cIAlbumEntry *const entry = mAlbum->GetEntry(index)) {
            thumbnail = entry->GetThumbnailFilename()->ToChar();
            snapshot = entry->GetSnapshot()->ToChar();
            const cRZString directory(*CurrentAlbumDirectory());
            snapshotPath = Joined(directory, snapshot).ToChar();
            thumbnailPath = Joined(directory, thumbnail).ToChar();
        }
        mAlbum->RemoveEntry(index);

        // The copy the album made of another album's snapshot goes with the entry.
        if (IsCopy(snapshot, snapshotPath)) {
            DeleteWritableFile(snapshotPath);
            DeleteWritableFile(thumbnailPath);
        } else if (mBin && !thumbnail.IsEmpty()) {
            mBin->SelectByName(snapshot.ToChar());
        }
        const uint32_t count = mAlbum->GetEntryCount();
        if (count != 0 && uint32_t(index) >= count) mShots->Select(index - 1);
    }
    MessageServer()->MessageSend(NewMessage(kMsgAlbumEntryRemoved).Get());
    RefillShots();
    ShowSnapshots(true);
    UpdateMakeButtons();
    UpdateButtons();
}

// ---- The painting ---------------------------------------------------------------------------------------------------

void cTSWinProcCreatePhotoAlbum::CreatePainting()
{
    cRZAutoRefCount<cIGZWinBitmap> bitmap;
    if (!mWindow->GetChildInterfaceRecursive(kPictureImage, cIGZWinBitmap::kIID, bitmap.AsPPVoid())) return;
    Window *const frame = WindowOf(bitmap.Get());
    GZCOM()->GetClassObject(cGZBuffer::kClassId, cIGZBuffer::kIid, mPainting.AsPPVoid());
    mPainting->Init(frame->GetWidth(), frame->GetHeight(), kColorFormat8888, ColorFormatBits(kColorFormat8888));
}

void cTSWinProcCreatePhotoAlbum::SavePainting()
{
    ChooseNames();
    if (SaveTexture() && SaveMaterial()) ShowOnObject();
}

void cTSWinProcCreatePhotoAlbum::ChooseNames()
{
    if (mPictureId != 0) return;
    GZCOM()->CreateGuid(&mPictureId);
    mTarget->SetArgument(kPictureIdHigh, mPictureId >> 16);
    mTarget->SetArgument(kPictureIdLow, mPictureId & 0xffff);
    mPictureName.Sprintf("painting_%08lx", mPictureId);
    nGZSceneGraph::ResolveResourceName(&mMaterialName, mPictureName.ToChar(), nTSUICAS::CurrentLotGroup(), nullptr);

    cITSObjectSelector *const info = mObject ? mObject->GetObjectInfo() : nullptr;
    if (!info) return;
    const uint32_t ownGroup = info->GetBehavior()->GetPrivateGroup();
    mTemplateMaterial = *ObjectText(kMaterialTextTable, kTemplateMaterialEntry, ownGroup).AsInterface();

    const auto subset = static_cast<uint16_t>(mObject->GetArgument(kArgumentSubset) + 1);
    uint32_t group = ownGroup;
    switch (mObject->GetArgument(kArgumentSubsetScope)) {
    case kSemiGlobalSubset: group = info->GetFileRef()->GetGroup(); break;
    case kGlobalSubset: group = kGlobalsGroup; break;
    default: break;
    }
    mSubset = *ObjectText(kSubsetTextTable, subset, group).AsInterface();
}

bool cTSWinProcCreatePhotoAlbum::SaveTexture()
{
    using namespace custom_painting;
    if (mPicture.IsEmpty() || !mPainting) return false;
    LoadPictureFile(mPicture, mPainting.Get(), kFitMayShrink | kFitKeepAspect | kFitLetterbox, mBackground);
    cRZAutoRefCount<cIGZUnknown> lot;
    GetCurrentLotSegment(lot.AsPPVoid());
    return custom_painting::SaveTexture(mPainting.Get(), mPictureName, lot.Get());
}

bool cTSWinProcCreatePhotoAlbum::SaveMaterial()
{
    cRZAutoRefCount<cIGZUnknown> lot;
    GetCurrentLotSegment(lot.AsPPVoid());
    return custom_painting::SaveMaterial(mTemplateMaterial, mPictureName, lot.Get());
}

bool cTSWinProcCreatePhotoAlbum::ShowOnObject()
{
    if (!mObject) return false;
    tsobject_held::HeldVirtualBase model;
    if (!mObject->QueryComponent(kModelClassId, nTSSG::cIObject::kIid, model.Out())) return false;
    static_cast<nTSSG::cIObject *>(model.Get())->ForEachSkinExtension(mMaterialName.ToChar(), mSubset.ToChar(), true);
    mObject->SetPhaseState(1);
    return true;
}

// ---- cTSWinProcViewPhotoAlbum ---------------------------------------------------------------------------------------

cITSWinProcViewPhotoAlbum *__cdecl cTSWinProcViewPhotoAlbum::Create() { return new cTSWinProcViewPhotoAlbum; }

cTSWinProcViewPhotoAlbum::cTSWinProcViewPhotoAlbum()
{
    mHeardMessages.insert(kMsgShotPicked);
    mHeardMessages.insert(kMsgCancelTool);
}

cTSWinProcViewPhotoAlbum::~cTSWinProcViewPhotoAlbum() noexcept
{
    mShots = nullptr;
    mWindow = nullptr;
}

void cTSWinProcViewPhotoAlbum::SetTarget(cTSObject *target)
{
    mState = kIdle;
    mTarget = As<cITSObject>(target);
}

cTSObject *cTSWinProcViewPhotoAlbum::GetTarget() { return As<cTSObject>(mTarget); }

void cTSWinProcViewPhotoAlbum::Bind(cITSObjectHandle *object, const void *)
{
    mState = kIdle;
    if (!mTarget || !object) return;
    if (ifaces::GscObjectTable *const objects = ObjectTable()) {
        mObject = static_cast<cITSObject *>(objects->FindObject(object->GetObjectId()));
    }
}

bool cTSWinProcViewPhotoAlbum::Show()
{
    ifaces::cIGZWinMgr *const windows = WindowManager();
    if (LoadWindow(kViewScript) && !mIsShowing && windows) {
        mIsShowing = true;
        mState = kOpen;
        if (mManager) {
            const auto high = static_cast<uint16_t>(mTarget->GetArgument(kShownAlbumIdHigh));
            const auto low = static_cast<uint16_t>(mTarget->GetArgument(kShownAlbumIdLow));
            mManager->SelectAlbum(uint32_t(high) << 16 | low);
            mAlbum = mManager->GetCurrentAlbum();
        }
        vacation_ui::CenterInMainWindow(windows, mWindow.Get());
        RefillShots();
        ShowSelectedShot();
        RunModally(windows);
    }
    mIsShowing = false; // also when it is showing, as the original's
    return true;
}

bool cTSWinProcViewPhotoAlbum::OnGenMessage5(Window *window, WindowMessage *)
{
    Attach(window, mHeardMessages);
    mShots = new cTSWinProcAlbumShotsBin(cTSWinProcAlbumShotsBin::kViewLayout);
    PutInControl(window, kViewerShotsBin, mShots.Get());
    return true;
}

bool cTSWinProcViewPhotoAlbum::OnGenMessage6(Window *window, WindowMessage *)
{
    mAlbum = nullptr;
    DestroyBin(window, mShots);
    Detach(mHeardMessages);
    return true;
}

bool cTSWinProcViewPhotoAlbum::DoWinProcMessage(Window *window, WindowMessage *message)
{
    if (message->id != WindowMessage::kKeyDown) return cRZWinProc4::DoWinProcMessage(window, message);
    if (message->param1 != kEscape) return true;
    Cancel();
    return false;
}

bool cTSWinProcViewPhotoAlbum::OnCommand(Window *window, WindowMessage *message)
{
    return message->param1 == static_cast<int32_t>(kCommandButtonClick) && OnButton(window, message);
}

bool cTSWinProcViewPhotoAlbum::OnButton(Window *, WindowMessage *message)
{
    if (static_cast<uint32_t>(message->param2) != kCloseButton) return false;
    Cancel();
    return true;
}

bool cTSWinProcViewPhotoAlbum::DoMessage(void *message)
{
    cRZAutoRefCount<cIGZMessage2Standard> heard;
    if (!static_cast<cIGZMessage2 *>(message)->QueryInterface(cIGZMessage2Standard::kIid, heard.AsPPVoid())) return false;
    switch (heard->GetType()) {
    case kMsgShotPicked:
        if (!mShots) return false;
        RefillShots();
        ShowSelectedShot();
        return true;
    case kMsgCancelTool: Close(); return true;
    default: return false;
    }
}

void cTSWinProcViewPhotoAlbum::Cancel()
{
    mManager->SelectAlbum(0);
    mState = kCancelled;
    Close();
}

void cTSWinProcViewPhotoAlbum::RefillShots()
{
    if (!mShots) return;
    mShots->SetAlbum(mAlbum.Get());
    mShots->Refill();
}

void cTSWinProcViewPhotoAlbum::ShowSelectedShot()
{
    if (!mShots) return;
    cRZString thumbnail;
    mShots->GetSelectedThumbnail(&thumbnail);
    mPicture = thumbnail.ToChar();
    cTSWinProcViewStoryAlbum::ThumbnailToSnapshot(&mPicture, true);
    ShowPicture();
}
