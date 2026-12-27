// cTSWinProcNeighborhoodThumbnail: one neighbourhood of the chooser (src/ui/cTSWinProcNeighborhoodThumbnail.h).
#include "ui/cTSWinProcNeighborhoodThumbnail.h"

#include "game/vtable.h"
#include "gz/cGZRESIDtoExtensionMap.h"
#include "gz/cGZWin.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistDBSegmentDirectoryFiles.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "misc/UtilitiesE.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/cRZFile.h"
#include "rz/cRZFileName.h"
#include "ts/TSNeighborhoodPaths.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSNeighborhoodManager.h"
#include "ui/NeighborhoodDialogParts.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cGZWinTextEdit.h"

#include <cstring>

#pragma comment(linker, "/alternatename:_cTSWinProcNeighborhoodThumbnail_Constructor=??0cTSWinProcNeighborhoodThumbnail@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcNeighborhoodThumbnail_Destructor=??1cTSWinProcNeighborhoodThumbnail@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNeighborhoodThumbnail_vftable=??_7cTSWinProcNeighborhoodThumbnail@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNeighborhoodThumbnail_face_vftable=??_7cTSWinProcNeighborhoodThumbnail@@6BcITSWinProcNeighborhoodThumbnail@@@")

namespace {

using Face = cITSWinProcNeighborhoodThumbnail;

constexpr uint32_t kDirectoryFilesClass = 0xa079ce1b;
constexpr uint32_t kMovieType = 0x0bc614e;
constexpr char kMovieExtension[] = "reia";
constexpr int32_t kEnterKey = 0xd;
// The scripts' winflag_moveable, which windows have from the start; 0x767185 clears it for the movie's.
constexpr uint32_t kFlagMoveable = 0x100;

ifaces::cIGZWin *WindowOf(cIGZWinBitmap *picture) { return static_cast<ifaces::cIGZWin *>(picture->GetWindow()); }
ifaces::cIGZWin *WindowOf(cIGZWinTextEdit *edit) { return static_cast<ifaces::cIGZWin *>(edit->GetWindow()); }
ifaces::cIGZWin *WindowOf(cIGZWinBtn *button) { return As<ifaces::cIGZWin>(button->GetWindow()); }

} // namespace

cTSWinProcNeighborhoodThumbnail::cTSWinProcNeighborhoodThumbnail() {}

cTSWinProcNeighborhoodThumbnail::~cTSWinProcNeighborhoodThumbnail() noexcept {}

bool cTSWinProcNeighborhoodThumbnail::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != Face::kIID) return cRZWinProc4::QueryInterface(riid, ppv);
    *ppv = static_cast<Face *>(this);
    AddRef();
    return true;
}

// Enter in the name gives the focus back to the cell; the name losing the focus renames the neighbourhood.
bool cTSWinProcNeighborhoodThumbnail::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id == cGZWinTextEdit::kNotifyKey) {
        if (message->param2 == kEnterKey) {
            const nhood_ui::WindowManagerRef manager;
            manager->SetFocus(mWindow.Get());
        }
        return true;
    }
    if (message->id != cGZWinTextEdit::kNotifyFocusLost) return cRZWinProc4::DoWinProcMessage(window, message);

    if (!mName || message->object != mName.Get()) return false;
    mName->SetSelection(0, 0);
    mName->ScrollToTop();
    cRZString name;
    mName->GetText(name);
    if (!name.IsEmpty() && TSGlobals() && nhood_ui::NeighborhoodManager()) {
        const cRZString oldName(static_cast<const cIGZString &>(*mInfo->GetName()));
        if (std::strcmp(oldName.ToChar(), name.ToChar()) != 0) {
            mInfo->SetName(name.ToChar());
            nhood_ui::PostMessage(nhood_ui::NewMessage(kMsgNeighborhoodRenamed));
        }
    }
    static_cast<Face *>(this)->Refresh();
    return true;
}

bool cTSWinProcNeighborhoodThumbnail::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = window;
    if (!mWindow) return false;
    mWindow->GetChildInterface(kButton, cIGZWinBtn::kIID, mButton.AsPPVoid());
    mWindow->GetChildInterface(kPicture, cIGZWinBitmap::kIID, mPicture.AsPPVoid());
    mWindow->GetChildInterface(kFrame, cIGZWinBitmap::kIID, mFrame.AsPPVoid());
    mWindow->GetChildInterface(kName, cIGZWinTextEdit::kIID, mName.AsPPVoid());

    // ORIGINAL-BUG: the default picture is only scaled when there is one already, and nothing else sets it, so a
    // neighbourhood without a picture of its own shows none.
    cRZAutoRefCount<cIGZBuffer> picture;
    nhood_ui::LoadPicture(nhood_ui::kDefaultPicture, picture);
    if (picture && mDefaultPicture) nhood_ui::ScaleToWindow(picture.Get(), WindowOf(mPicture.Get()), mDefaultPicture);

    if (mButton) WindowOf(mButton.Get())->SetFlag(cGZWin::kFlagRaisable, 1);
    if (mName) mName->SetFlagBits(cGZWinTextEdit::kStyleNotifyFocusLost);
    mWindow->SetFlag(cGZWin::kFlagTimerWindow, 1); // for OnTick
    return true;
}

bool cTSWinProcNeighborhoodThumbnail::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = nullptr;
    if (mPlayer) {
        window->DestroyWindow(mPlayer->GetWindow());
        mPlayer = nullptr;
    }
    mButton = nullptr;
    mName = nullptr;
    mPicture = nullptr;
    mFrame = nullptr;
    mInfo = nullptr;
    return true;
}

bool cTSWinProcNeighborhoodThumbnail::OnCommand(ifaces::cIGZWin *, WindowMessage *message)
{
    if (message->param1 != static_cast<int32_t>(kCommandButtonClick)) return false;
    if (message->param2 == kButton) {
        static_cast<Face *>(this)->SetSelected(true);
        PostWindowMessageWords(As<cIGZWin>(mWindow->GetParent()), WindowMessage::kCommand, kCommandCellClicked, mIndex, 0);
    }
    return true;
}

bool cTSWinProcNeighborhoodThumbnail::OnTick(ifaces::cIGZWin *)
{
    if (mPlayer && !mPlayer->IsPlaying()) mPlayer->Play(&mMovieKey);
    return true;
}

void cTSWinProcNeighborhoodThumbnail::SetNewNeighborhoodLook(uint32_t imageId, const cIGZString *tooltip)
{
    mNewImageId = imageId;
    mNewTooltip = *tooltip;
}

void cTSWinProcNeighborhoodThumbnail::SetInfo(cITSNeighborhoodInfo *info)
{
    mInfo = info;
    if (!mWindow) return;
    mWindow->SetFlag(cGZWin::kFlagVisible, mInfo ? 1 : 0);
    static_cast<Face *>(this)->Refresh();
}

void cTSWinProcNeighborhoodThumbnail::SetSelected(bool selected)
{
    if (mWindow) {
        const nhood_ui::WindowManagerRef manager;
        if (manager) manager->SetFocus(mWindow.Get());
    }
    if (mButton) mButton->SetStyle(cIGZWinBtn::kStyleOn, selected);
    if (!selected && mName) mName->SetSelection(0, 0);
}

void cTSWinProcNeighborhoodThumbnail::Refresh()
{
    if (!mWindow || !mInfo) return;
    if (mName) mName->SetText(mInfo->GetName(), false);
    if (!mPicture) return;
    WindowOf(mPicture.Get())->Hide();

    cRZAutoRefCount<cIGZWinBtn> button;
    mWindow->GetChildInterfaceRecursive(kButton, cIGZWinBtn::kIID, button.AsPPVoid());
    if (mInfo->GetNumber() == kNewNeighborhood && button) {
        ShowNewNeighborhood(button.Get());
        return;
    }

    {
        const nhood_ui::TableText tooltip(0x86, 0x3f);
        if (button) button->SetTooltip(tooltip.AsInterface());
    }
    if (mName) WindowOf(mName.Get())->SetVisible(1);
    if (mFrame) WindowOf(mFrame.Get())->SetVisible(1);
    if (mPlayer) {
        mPlayer->GetWindow()->Hide();
        mWindow->DestroyWindow(mPlayer->GetWindow());
        mPlayer = nullptr;
    }
    if (PlayMovie()) return;

    const nhood_ui::UIServicesRef services;
    if (auto *const thumbnails = services.Thumbnails()) {
        cRZAutoRefCount<cIGZBuffer> picture;
        ifaces::cIGZWin *const frame = WindowOf(mPicture.Get());
        if (thumbnails->GetScaledNeighborhoodThumbnail(mInfo.Get(), frame->GetWidth(), frame->GetHeight(), cIGZBuffer::kIid,
                                                       picture.AsPPVoid()))
            ShowPicture(picture.Get());
        else if (mDefaultPicture)
            ShowPicture(mDefaultPicture.Get());
    }
    mWindow->Invalidate();
}

// The cell that makes a new neighbourhood: its own picture and tooltip, without a name.
void cTSWinProcNeighborhoodThumbnail::ShowNewNeighborhood(cIGZWinBtn *button)
{
    button->SetTooltip(&mNewTooltip);
    cRZAutoRefCount<cIGZBuffer> picture, scaled;
    nhood_ui::LoadPicture(mNewImageId, picture);
    nhood_ui::ScaleToWindow(picture.Get(), WindowOf(mPicture.Get()), scaled);
    if (scaled) ShowPicture(scaled.Get());
    if (mFrame) WindowOf(mFrame.Get())->Hide();
    if (mName) WindowOf(mName.Get())->Hide();
    if (mPlayer) {
        mPlayer->GetWindow()->Hide();
        mPlayer = nullptr;
    }
}

void cTSWinProcNeighborhoodThumbnail::ShowPicture(cIGZBuffer *picture)
{
    mPicture->SetImage(As<cIGZLegacyImage>(picture));
    WindowOf(mPicture.Get())->SetVisible(1);
}

// Makes the neighbourhood's folder in the user's files a source of resources, with the movie in it. False when it has no
// movie. When there is no such folder or it cannot be registered, *key stays null.
bool cTSWinProcNeighborhoodThumbnail::FindMovie(cGZPersistResourceKey *key,
                                                cRZAutoRefCount<cIGZPersistDBSegmentDirectoryFiles> &files)
{
    cRZString name; // the neighbourhood's package's, without its extension
    cRZAutoRefCount<cIGZPersistDBSegment> package;
    nhood_ui::ResourceManager()->FindSegmentWithKey(mInfo->AsPersistResource()->GetKey(), package.AsOut());
    if (package) {
        cRZString path;
        package->GetPath(path);
        cRZFileName fileName(path);
        name = static_cast<const cIGZString &>(*fileName.GetNameSplit());
    }

    cRZString folder;
    if (!BuildNeighborhoodPath(mInfo->GetFilePrefix(), &folder, true, -1)) return true;
    if (!static_cast<uint8_t>(
            GZCOM()->GetClassObject(kDirectoryFilesClass, cIGZPersistDBSegmentDirectoryFiles::kIid, files.AsPPVoid()))) {
        return true;
    }
    files->SetHashNameInstances(true);
    if (auto *const extensions = files->GetExtensionMap()) extensions->AddExtension(kMovieType, cRZString(kMovieExtension));
    if (!files->Init() || !files->SetPath(folder)) return true;
    if (!static_cast<uint8_t>(nhood_ui::ResourceManager()->AddSegment(files->AsPersistDBSegment()))) return true;

    cRZString moviePath(folder);
    moviePath.Append(name);
    moviePath.Append(".reia");
    if (!cRZFile::PathExists(moviePath)) return false;
    const cRZString extension(kMovieExtension);
    files->KeyFromFileName(&name, &extension, key);
    mMovieKey = *key;
    return true;
}

bool cTSWinProcNeighborhoodThumbnail::PlayMovie()
{
    if (!mInfo) return false;
    if (mPlayer) mPlayer->GetWindow()->Hide();
    if (mInfo->GetNumber() == kNewNeighborhood) {
        mPlayer = nullptr;
        return false;
    }

    cGZPersistResourceKey movie{};
    cRZAutoRefCount<cIGZPersistDBSegmentDirectoryFiles> files;
    // ORIGINAL-BUG: without a movie the folder stays registered with the resource manager (0x767451), so each refresh
    // adds it once more.
    if (!FindMovie(&movie, files)) return false;

    GZCOM()->GetClassObject(cITSWinReiaPlayer::kClassId, cITSWinReiaPlayer::kIID, mPlayer.AsPPVoid());
    if (mPlayer) {
        if (mPlayer->Play(&movie)) {
            ifaces::cIGZWin *const player = mPlayer->GetWindow();
            player->SetFlag(cGZWin::kFlagIgnoresMouse, 1);
            player->SetFlag(cGZWin::kFlagRaisable, 0);
            player->SetFlag(kFlagMoveable, 0);
            player->SetFlag(cGZWin::kFlagBlended, 1);
            if (mPicture) {
                ifaces::cIGZWin *const picture = WindowOf(mPicture.Get());
                picture->Hide();
                player->SetSize(picture->GetWidth() - 2, picture->GetHeight() - 2);
                player->MoveTo(picture->GetLeft(), picture->GetTop());
            }
            if (mWindow) mWindow->InsertChild(player);
            if (mButton) WindowOf(mButton.Get())->BringToFront();
            return true;
        }
        constexpr cGZPersistResourceKey kNoMovie{};
        mPlayer->Play(&kNoMovie);
        mPlayer->GetWindow()->Hide();
        mPlayer = nullptr;
    }
    // DEVIATION(ub-fix): 0x767677 calls the folder's source without a test, though there may be none.
    if (files) {
        nhood_ui::ResourceManager()->RemoveSegment(files->AsPersistDBSegment());
        files->Shutdown();
    }
    return false;
}
