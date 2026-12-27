// nTSUI::cAlbumManager::DoMessage (0x609ae3): the messages the manager answers.
#include "ui/cAlbumManager.h"

#include "app/SpecialFolders.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZMessage2Standard.h"
#include "rz/StaticGetters.h"
#include "rz/cRZCmdLine.h"
#include "ts/TSNeighborhoodPaths.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ts/cTSNeighborhoodManager.h"
#include "ui/cAlbumManagerHelpers.h"
#include "ui/cITSWinProcNeighborhoodUCP.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSWinProcViewStoryAlbum.h"

#include <string>

namespace nTSUI {
using namespace album;
namespace {

// The messages the manager answers. The names are this project's, from what the cases do.
enum Message : uint32_t {
    kMsgNeighborhoodOpened = 0xb6,
    kMsgNeighborhoodLoading = 0xc5,  // the text: its file prefix
    kMsgNeighborhoodDeleting = 0xc6, // data 1: its number
    kMsgFamilyCreated = 0xda,
    kMsgShowAlbum = 0x2cbfccef,
    kMsgCameraClosed = 0x6d1bb700,
    kMsgTakePicture = 0x6dade3b4, // the text, when there is one: a path for a copy
    kMsgRenumberAlbums = 0x72b20b2c,
    kMsgCameraCancelled = 0x8ca297e2,
    kMsgShowWelcome = 0xad0cfda4,
    kMsgTakeLargePicture = 0xad98d9d9, // as kMsgTakePicture; data 1: 2 for 800x600, 3 for 1024x768
    kMsgPictureTaken = 0xcc7ab4bd,     // cScreenGrabber's, with the picture's path
    kMsgTakePictureNow = 0xccbf5043,
    kMsgAlbumClosed = 0xcd63f35c,
    kMsgUserFolderNeeded = 0xcde2cc2d,
    kMsgTakePictureOfSize = 0xecbf5058, // as kMsgTakePicture; data 1: the size, data 2: the quality
};

bool StandardFace(cIGZMessage2 *message, cRZAutoRefCount<cIGZMessage2Standard> &standard)
{
    return message->QueryInterface(cIGZMessage2Standard::kIid, standard.AsPPVoid());
}

// A message that asks for a picture: its text is where a copy goes.
struct PictureRequest {
    cRZAutoRefCount<cIGZString> copyTo;
    cRZAutoRefCount<cIGZMessage2Standard> standard;

    explicit PictureRequest(cIGZMessage2 *message)
    {
        if (StandardFace(message, standard)) standard->GetString(cRZString::kGZIID_cIGZString, copyTo.AsPPVoid());
    }
};

bool InTutorial()
{
    cITSGameStateController *const gameState = GameState();
    return gameState && gameState->GetNeighborhoodInfo() && gameState->GetNeighborhoodInfo()->MatchesName("Tutorial");
}

// A picture is being taken, or the last one's flash still shows.
bool IsCameraBusy(const cAlbumManager &manager)
{
    return manager.mPictureInProgress || (manager.mCameraFlash && manager.mCameraFlash->IsEffectRunning());
}

void ShowWelcome(cAlbumManager &manager)
{
    if (RZFramework()->CommandLine()->IsSwitchPresent(cRZString("nowelcome"))) return;
    auto &welcome = manager.mNeighborhoodWelcome;
    if (!welcome) {
        using Welcome = cITSWinProcViewStoryNeighborhoodWelcome;
        if (static_cast<uint8_t>(GZCOM()->GetClassObject(Welcome::kClassId, Welcome::kIid, welcome.AsPPVoid()))) {
            welcome->Init();
        }
    }
    manager.SelectContextAlbum();

    // Showing the window can change the panel's mode, which is put back.
    // ORIGINAL-BUG (0x60a1b9): a panel that is only there afterwards is given a leftover word (the message's address) as its
    // mode. Ours leaves such a panel alone.
    uint32_t mode = 0;
    auto *const panel = static_cast<cITSWinProcNeighborhoodUCP *>(MainToolbar()->GetNeighborhoodPanel());
    if (panel) {
        mode = panel->GetMode();
        panel->SetMode(cITSWinProcNeighborhoodUCP::kStorytellingMode);
    }
    if (welcome) welcome->Show();
    auto *const panelNow = static_cast<cITSWinProcNeighborhoodUCP *>(MainToolbar()->GetNeighborhoodPanel());
    if (panel && panelNow) panelNow->SetMode(mode);
}

} // namespace

bool cAlbumManager::DoMessage(void *messageObject)
{
    auto *const message = static_cast<cIGZMessage2 *>(messageObject);
    cRZAutoRefCount<cIGZMessage2Standard> standard;
    StandardFace(message, standard);

    switch (message->GetType()) {
    case kMsgNeighborhoodOpened:
        MoveAlbumsToNeighborhood();
        return true;

    case kMsgNeighborhoodLoading: {
        cRZAutoRefCount<cIGZMessage2Standard> loading;
        if (!StandardFace(message, loading)) return true;
        cRZAutoRefCount<cIGZString> prefix;
        if (loading->GetString(cRZString::kGZIID_cIGZString, prefix.AsPPVoid()) &&
            BuildNeighborhoodStorytellingPath(prefix.Get(), &mNeighborhoodDirectory, true, -1)) {
            folders::EnsureDirectory(&mNeighborhoodDirectory);
        }
        return true;
    }
    case kMsgNeighborhoodDeleting: {
        cRZAutoRefCount<cIGZMessage2Standard> deleting;
        if (!StandardFace(message, deleting) || !deleting->HasData1()) return true;
        // DeleteAlbum works in the current neighbourhood's directory.
        const std::string current = mNeighborhoodDirectory.mString;
        auto *const neighborhoods = As<cITSNeighborhoodManager>(TSGlobals()->GetNeighborhoodManager());
        const uint32_t number = deleting->GetData1();
        auto *const info = static_cast<cITSNeighborhoodInfo *>(neighborhoods->GetById(number));
        if (info && BuildNeighborhoodStorytellingPath(info->GetFilePrefix(), &mNeighborhoodDirectory, true, -1)) {
            DeleteAlbum(deleting->GetData1());
            mNeighborhoodDirectory.mString = current;
        }
        return true;
    }
    case kMsgFamilyCreated:
        AddFamilyPortrait();
        return true;

    case kMsgShowAlbum:
        if (InTutorial()) return true;
        ShowAlbum();
        return false;

    case kMsgCameraCancelled:
        mCapturedFile.mString.clear();
        StopCapture();
        return false;

    case kMsgCameraClosed:
        StopCapture();
        return false;

    case kMsgTakePicture:
    case kMsgTakePictureNow: {
        if (IsCameraBusy(*this) || InTutorial()) return true;
        const PictureRequest request(message);
        if (mCaptureActive) {
            SnapPictureWithoutMarker(request.copyTo.Get(), kPlayersChoice, kPlayersChoice);
        } else {
            SnapPicture(request.copyTo.Get(), false, kPlayersChoice, kPlayersChoice);
        }
        mPictureInProgress = true;
        return true;
    }
    case kMsgTakeLargePicture: {
        if (IsCameraBusy(*this)) return true;
        const PictureRequest request(message);
        uint32_t width = 600;
        uint32_t height = 450;
        // ORIGINAL-BUG (0x60a07c): the standard face is used whether or not the message has one.
        if (request.standard->HasData1()) {
            switch (request.standard->GetData1()) {
            case 2:
                width = 800;
                height = 600;
                break;
            case 3:
                width = 1024;
                height = 768;
                break;
            }
        }
        TakePicture(request.copyTo.Get(), kBestQuality, width, height, false);
        mPictureInProgress = true;
        return true;
    }
    case kMsgTakePictureOfSize: {
        const PictureRequest request(message);
        uint32_t size = kPlayersChoice;
        uint32_t quality = 100;
        if (request.standard) {
            if (request.standard->HasData1()) size = request.standard->GetData1();
            if (request.standard->HasData2()) quality = request.standard->GetData2();
        }
        SnapPictureWithoutMarker(request.copyTo.Get(), quality, size);
        return true;
    }
    case kMsgPictureTaken: {
        cRZAutoRefCount<cIGZMessage2Standard> taken;
        if (StandardFace(message, taken) && taken->HasData1() && taken->GetData1()) {
            cRZAutoRefCount<cIGZString> path;
            standard->GetString(cRZString::kGZIID_cIGZString, path.AsPPVoid());
            if (path) mCapturedFile.Copy(*path.Get());
            mCaptureActive = false;
            StopCapture();
        }
        mPictureInProgress = false;
        return false;
    }
    case kMsgRenumberAlbums:
        RenumberAlbums();
        return true;

    case kMsgShowWelcome:
        ShowWelcome(*this);
        return true;

    case kMsgAlbumClosed:
        mViewStoryAlbumWindow = nullptr;
        mViewStoryAlbum = nullptr;
        if (mNeighborhoodWelcome) mNeighborhoodWelcome->OnAlbumClosed();
        return true;

    case kMsgUserFolderNeeded:
        folders::EnsureDirectory(&mUserDirectory);
        return false;
    }
    return false;
}

} // namespace nTSUI
