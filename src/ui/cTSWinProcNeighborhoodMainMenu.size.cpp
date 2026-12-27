// cTSWinProcNeighborhoodMainMenu: the neighbourhood chooser (src/ui/cTSWinProcNeighborhoodMainMenu.h).
#include "ui/cTSWinProcNeighborhoodMainMenu.h"

#include "game/vtable.h"
#include "gz/LoadUIScript.h"
#include "gz/PadSlots.h"
#include "gz/cFileParser.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cGZWin.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cRZCursor.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "misc/UtilitiesE.h"
#include "rz/MiscHelpersA.h"
#include "rz/RZMessageServer.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/StringKeyParser.h"
#include "rz/TopCallersA.h"
#include "rz/cRZIniFile.h"
#include "rz/cRZRandom.h"
#include "ts/cITSGameStateController.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSGameStateController.h"
#include "ts/cTSGameStateControllerParts.h"
#include "ts/cTSNeighborhoodManager.h"
#include "ui/LivePanelHelpers.h"
#include "ui/NeighborhoodPreviewParts.h"
#include "ui/cGZWinGen.h"
#include "ui/cGZWinMsgBox.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinGen.h"
#include "ui/cITSWinAnimatedBMP.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSWinProcNeighborhoodImport.h"
#include "ui/cTSWinProcNeighborhoodLearn.h"
#include "ui/cTSWinProcNeighborhoodPreview.h"
#include "ui/cTSWinProcSubNeighborhoodPreview.h"
#include "ui/cTSTutorialParser.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSWinProcNeighborhoodCreateNeighborhood.h"
#include "ui/cTSWinProcNeighborhoodThumbnail.h"
#include "ui/cTSWinProcTutorialProgressDialog.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <ctime>

#pragma comment(linker, "/alternatename:_cTSWinProcNeighborhoodMainMenu_Constructor=??0cTSWinProcNeighborhoodMainMenu@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcNeighborhoodMainMenu_Destructor=??1cTSWinProcNeighborhoodMainMenu@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNeighborhoodMainMenu_vftable=??_7cTSWinProcNeighborhoodMainMenu@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNeighborhoodMainMenu_grid_vftable=??_7cTSWinProcNeighborhoodMainMenu@@6BcITSWinProcGrid@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNeighborhoodMainMenu_msgtarget_vftable=??_7cTSWinProcNeighborhoodMainMenu@@6BcIGZMessageTarget@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNeighborhoodMainMenu_face_vftable=??_7cTSWinProcNeighborhoodMainMenu@@6BcITSWinProcNeighborhoodMainMenu@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNeighborhoodMainMenu_msgtarget2_vftable=??_7cTSWinProcNeighborhoodMainMenu@@6BcIGZMessageTarget2@@@")

using namespace nhood_ui;

// The UI's dialogs (the UI's service 2).
class cITSNeighborhoodDialogs : public padslots::PadAfter<cIGZUnknown, 18> {
public:
    virtual cITSWinProcNeighborhoodCreateNeighborhood *NewCreateNeighborhoodDialog() = 0; // slot 21, 0x6c9bcb
};

// The tutorials (cTSTutorialManager, the UI's service 10).
class cITSTutorialStarter : public padslots::PadAfter<cIGZUnknown, 3> {
public:
    virtual void StartTutorial(cITSTutorialEpisodeInfo *episode) = 0; // slot 6, 0x72354b
};

namespace {

using Face = cITSWinProcNeighborhoodMainMenu;
using Thumbnail = cTSWinProcNeighborhoodThumbnail;
using ThumbnailFace = cITSWinProcNeighborhoodThumbnail;
using Controller = cTSGameStateController;

constexpr uint32_t kLayoutWindow = 0x90870a69; // of the layout script: this window's scripts
constexpr uint32_t kDefaultScript = 0x49001017;
constexpr uint32_t kModalWindow = 0x1000;  // the window flag DoModal sets
constexpr uint32_t kDoubleClickTime = 250; // milliseconds
constexpr int32_t kStopwatchMilliseconds = 4;
constexpr int32_t kEscape = 0x1b;
constexpr uint32_t kImportQuestionPicture = 0xccc30045;
constexpr int kLastPicturesBelow = 0x1999; // of rand()'s 0x7fff: every fifth time

// 0x2000: the neighbourhood's animation is saved too (cTSGameStateController::FinishLeavingLot sends 0xd7).
constexpr uint32_t kSaveAndLeave =
    Controller::kFlagAskPlayer | Controller::kFlagSaveLot | Controller::kFlagSaveNeighborhood | 0x2000;

ifaces::cIGZWin *WindowOf(cIGZWinBitmap *picture) { return static_cast<ifaces::cIGZWin *>(picture->GetWindow()); }
cITSMainToolbar *MainToolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }
cIGZMessageServer2 *MessageServer() { return static_cast<cIGZMessageServer2 *>(GetCachedMessageServer()); }

void ShowCursor(uint32_t id)
{
    const WindowManagerRef manager;
    static_cast<cIGZCursorManager *>(manager->GetCursorManager())->GetCursor(id)->SetCursor(true);
}

void MoveIfElsewhere(ifaces::cIGZWin *window, int32_t x, int32_t y)
{
    if (window->GetLeft() != x || window->GetTop() != y) window->MoveTo(x, y);
}

// A message box with a text and no title.
void ShowNotice(uint16_t table, uint16_t entry)
{
    cITSMainToolbar *const toolbar = MainToolbar();
    if (!toolbar) return;
    const TableText text(table, entry);
    const cRZString noTitle;
    toolbar->ShowDialog(text.AsInterface(), &noTitle, 0, 0, nullptr);
}

cITSWinProcNeighborhoodPreview *NewPreviewDialog() { return new cTSWinProcNeighborhoodPreview; }
cITSWinProcNeighborhoodLearn *NewLearnDialog() { return new cTSWinProcNeighborhoodLearn; }
cITSWinProcNeighborhoodImport *NewImportDialog() { return new cTSWinProcNeighborhoodImport; }

// The main neighbourhood `info` belongs to.
cITSNeighborhoodInfo *MainNeighborhoodOf(cITSNeighborhoodInfo *info)
{
    return static_cast<cITSNeighborhoodInfo *>(NeighborhoodManager()->GetByName(info->GetFilePrefix()->ToChar()));
}

void ShowPicture(cIGZWinBitmap *control, uint32_t imageId)
{
    cRZAutoRefCount<cIGZBuffer> image;
    LoadPicture(imageId, image);
    if (!control || !image) return;
    control->SetImage(As<cIGZLegacyImage>(image.Get()));
    WindowOf(control)->SetVisible(1);
}

// The ids of the property `key`, which each have a ";" after them.
void ReadPictureIds(const cTSUIPropertyTable &properties, const char *key, std::vector<uint32_t> &ids)
{
    if (!properties.Has(key)) return;
    cRZString rest(properties.GetText(key));
    while (!rest.IsEmpty()) {
        cRZString id;
        rzini::SplitOff(rest, ";", id);
        if (id.IsEmpty()) break;
        ids.push_back(StringKeyParser::ParseNumber(id.ToChar()));
    }
}

} // namespace

cTSWinProcNeighborhoodMainMenu::cTSWinProcNeighborhoodMainMenu()
{
    mSinceClick.Construct(kStopwatchMilliseconds);
}

cTSWinProcNeighborhoodMainMenu::~cTSWinProcNeighborhoodMainMenu() noexcept {}

bool cTSWinProcNeighborhoodMainMenu::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != Face::kIID) return cTSWinProcGrid::QueryInterface(riid, ppv);
    *ppv = static_cast<Face *>(this);
    AddRef();
    return true;
}

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSWinProcNeighborhoodMainMenu::Init(cIGZScriptableControlSet **controls, uint32_t kind, uint32_t category)
{
    mKind = kind;
    mCategory = category;
    if (!controls) return false;
    LoadLayoutProperties(kLayoutWindow, mProperties);
    uint32_t script = mProperties.GetNumber(PropertyName("Script_%d_%d", kind, category).ToChar(), true);
    if (script == 0) script = kDefaultScript;
    if (!LoadUIScript(script, nullptr, nullptr, controls, true)) return false;
    const cRZAutoRefCount<cIGZWinGen> host = TakeDialogWindow(*controls);
    return host && host->SetWinProc(this);
}

bool cTSWinProcNeighborhoodMainMenu::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    mMenuWindow = window;
    mMenuWindow->SetFlag(cGZWin::kFlagTimerWindow, 1);
    mThumbMarginX[0] = mThumbMarginX[1] = 4;
    mThumbMarginY[0] = mThumbMarginY[1] = 20;
    mMaxCells[0] = mMaxCells[1] = 6;
    mRows[0] = mRows[1] = 1;
    SetFlags(kFlagAllowHorizontalResizing | kFlagAllowVerticalResizing, false);

    window->GetChildInterfaceRecursive(kShade, cIGZWinBitmap::kIID, mShade.AsPPVoid());
    window->GetChildInterfaceRecursive(kUpperLeftPicture, cIGZWinBitmap::kIID, mUpperLeft.AsPPVoid());
    window->GetChildInterfaceRecursive(kLowerRightPicture, cIGZWinBitmap::kIID, mLowerRight.AsPPVoid());
    cRZAutoRefCount<cIGZWinBitmap> background;
    window->GetChildInterfaceRecursive(kBackground, cIGZWinBitmap::kIID, background.AsPPVoid());
    if (background) {
        mOriginalWidth = mMenuWindow->GetWidth();
        mOriginalHeight = mMenuWindow->GetHeight();
    }
    cRZAutoRefCount<cITSWinAnimatedBMP> animation;
    if (mMenuWindow->GetChildInterfaceRecursive(kAnimation, cITSWinAnimatedBMP::kIid, animation.AsPPVoid())) {
        animation->Start();
    }

    if (cIGZMessageServer2 *const server = MessageServer()) {
        server->AddNotification(this, kMsgOpenLearn);
        server->AddNotification(this, kMsgShowNotice);
        server->AddNotification(this, kMsgRecenter);
    }

    mUpperLeftImages.clear();
    mLowerRightImages.clear();
    cTSUIPropertyTable pictures;
    if (pictures.LoadFromChild(As<cIGZWin>(mMenuWindow.Get()), kPictureProperties)) {
        ReadPictureIds(pictures, "kUpperLeft", mUpperLeftImages);
        ReadPictureIds(pictures, "kLowerRight", mLowerRightImages);
    }
    if (mKind != kMainNeighborhood) nhood_preview::GetChildCaption(mMenuWindow.Get(), kCaption, &mCaptionFormat);
    return cTSWinProcGrid::OnGenMessage5(window, message);
}

bool cTSWinProcNeighborhoodMainMenu::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mNeighborhoods.clear();
    if (mPreview) {
        window->DestroyWindow(mPreview->GetWindow());
        mPreview = nullptr;
    }
    if (mLearn) {
        window->DestroyWindow(mLearn->GetWindow());
        mLearn = nullptr;
    }
    if (mImport) {
        window->DestroyWindow(mImport->GetWindow());
        mImport = nullptr;
    }
    mUpperLeftImages.clear();
    mLowerRightImages.clear();
    mPreviewControls = nullptr;
    mLearnControls = nullptr;
    mImportControls = nullptr;
    mUpperLeft = nullptr;
    mLowerRight = nullptr;
    mShade = nullptr;
    mMenuWindow = nullptr;
    mSinceClick.Stop();
    if (cIGZMessageServer2 *const server = MessageServer()) {
        server->RemoveNotification(this, kMsgOpenLearn);
        server->RemoveNotification(this, kMsgShowNotice);
        server->RemoveNotification(this, kMsgRecenter);
    }
    return cTSWinProcGrid::OnGenMessage6(window, message);
}

void cTSWinProcNeighborhoodMainMenu::Show(bool modal, bool openLearn)
{
    if (!mMenuWindow || mShown) return;
    mModal = modal;
    const WindowManagerRef manager;
    if (!manager) return;
    mShown = true;

    cITSGameStateController *const controller = GameStateController();
    if (controller) {
        if (mKind == kMainNeighborhood) {
            const bool nothingLoaded = controller->GetModeId() == Controller::kModeNeighborhoodChooser ||
                                       controller->GetModeId() == Controller::kModeEnteringChooser;
            SetChildFlagNotify(mMenuWindow.Get(), kStartScreenPart, nothingLoaded, 0);
            SetChildFlagNotify(mMenuWindow.Get(), kInGamePart, !nothingLoaded, 0);
        }
        if (controller->GetModeId() == Controller::kModeLot) SetWindowEnabled(mMenuWindow.Get(), kQuitButton, 0);
    }
    mMenuWindow->SetWidth(mOriginalWidth);
    if (ifaces::cIGZWin *const mainWindow = manager.GetMainWindow()) MoveToMiddle(mainWindow);
    if (mKind != kMainNeighborhood && !mCaptionFormat.IsEmpty()) ShowMainNeighborhoodName(controller);

    ShowRandomPictures();
    RefreshList();
    mHasSpecifications = false;
    mSpecifications = SpecificationList();
    mUnidentified248.clear();
    if (openLearn) PostMessage(NewMessage(kMsgOpenLearn));
    if (mKind != kMainNeighborhood && mNeighborhoods.size() == 1) {
        // There is only the cell that makes a new one: as if it were clicked.
        PostWindowMessageWords(As<cIGZWin>(mMenuWindow.Get()), WindowMessage::kCommand, Thumbnail::kCommandCellClicked, 0,
                               0);
    }

    if (modal) {
        const uint32_t action = manager->DoModal(mMenuWindow.Get());
        mShown = false;
        DoAction(action);
        return;
    }
    if (!mMenuWindow->GetParent()) manager.GetMainWindow()->InsertChild(mMenuWindow.Get());
    mMenuWindow->BringToFront();
    if (auto *const frame = As<ifaces::cIGZWin>(mMenuWindow->GetChildWindowFromID(kFrame))) {
        frame->SetFlag(cGZWin::kFlagVisible, 1);
    }
}

// Puts the current main neighbourhood's name into the caption.
void cTSWinProcNeighborhoodMainMenu::ShowMainNeighborhoodName(cITSGameStateController *controller)
{
    cITSNeighborhoodInfo *const current = controller->GetNeighborhoodInfo();
    cITSNeighborhoodInfo *const main = current ? MainNeighborhoodOf(current) : nullptr;
    if (!main) return;
    cRZString caption;
    caption.Sprintf(mCaptionFormat.ToChar(), main->GetName()->ToChar());
    ui_text::SetChildCaption(mMenuWindow.Get(), kCaption, &caption);
}

// To the middle of the main window, going by the size this one had at first.
void cTSWinProcNeighborhoodMainMenu::MoveToMiddle(ifaces::cIGZWin *mainWindow)
{
    MoveIfElsewhere(mMenuWindow.Get(), (mainWindow->GetWidth() - mOriginalWidth) / 2,
                    (mainWindow->GetHeight() - mOriginalHeight) / 2);
}

void cTSWinProcNeighborhoodMainMenu::Recenter()
{
    const WindowManagerRef manager;
    if (ifaces::cIGZWin *const mainWindow = manager.GetMainWindow()) MoveToMiddle(mainWindow);
    if (mLearn) mLearn->Center();
    if (mPreview) mPreview->Center();
    if (mImport) mImport->Center();
}

bool cTSWinProcNeighborhoodMainMenu::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id == WindowMessage::kKeyChar) {
        if (message->param1 == kEscape) {
            auto *const close = As<ifaces::cIGZWin>(mMenuWindow->GetChildWindowFromID(kCloseButton));
            if (!close || close->IsEnabled()) DoAction(kClose);
        }
        return true;
    }
    if (message->id == cGZWinGen::kPaintMessage && !mModal) {
        const WindowManagerRef manager;
        ifaces::cIGZWin *const mainWindow = manager.GetMainWindow();
        MoveIfElsewhere(mMenuWindow.Get(), (mainWindow->GetWidth() - mMenuWindow->GetWidth()) / 2,
                        (mainWindow->GetHeight() - mMenuWindow->GetHeight()) / 2);
        if (auto *const frame = As<ifaces::cIGZWin>(mMenuWindow->GetChildWindowFromID(kFrame))) {
            int32_t x = (mainWindow->GetWidth() - frame->GetWidth()) / 2;
            int32_t y = (mainWindow->GetHeight() - frame->GetHeight()) / 2;
            mMenuWindow->ScreenToWindow(&x, &y);
            MoveIfElsewhere(frame, x, y);
        }
        if (mLearn) mLearn->Center();
        if (mImport) mImport->Center();
        if (mPreview) mPreview->Center();
    }
    return cTSWinProcGrid::DoWinProcMessage(window, message);
}

void cTSWinProcNeighborhoodMainMenu::ShowRandomPictures()
{
    if (mUpperLeftImages.empty() || mLowerRightImages.empty()) return;
    cRZRandom random;
    random.Construct(ClockSeedAt(0x766af1)); // the original reads the time-stamp counter (seed control keys it by that site)
    std::srand(static_cast<unsigned>(std::time(nullptr)));
    int32_t upperLeft = static_cast<int32_t>(mUpperLeftImages.size()) - 1;
    int32_t lowerRight = static_cast<int32_t>(mLowerRightImages.size()) - 1;
    if (std::rand() > kLastPicturesBelow) {
        upperLeft = RandomSint32RangeNearMiddle(random, 0, upperLeft);
        lowerRight = RandomSint32RangeNearMiddle(random, 0, lowerRight);
    }
    ShowPicture(mUpperLeft.Get(), mUpperLeftImages[upperLeft]);
    ShowPicture(mLowerRight.Get(), mLowerRightImages[lowerRight]);
}

void cTSWinProcNeighborhoodMainMenu::Shade(bool on)
{
    if (!mShade) return;
    ifaces::cIGZWin *const shade = WindowOf(mShade.Get());
    if (!on) {
        shade->Hide();
        return;
    }
    shade->SetFlag(cGZWin::kFlagRaisable, 1); // only for this: a click on it raises nothing
    shade->BringToFront();
    shade->SetFlag(cGZWin::kFlagRaisable, 0);
    shade->SetVisible(1);
}

// ---- the grid --------------------------------------------------------------------------------------------------------

bool __stdcall cTSWinProcNeighborhoodMainMenu::ComesBefore(cITSNeighborhoodInfo *a, cITSNeighborhoodInfo *b)
{
    return a && b && _stricmp(a->GetFilePrefix()->ToChar(), b->GetFilePrefix()->ToChar()) < 0;
}

void cTSWinProcNeighborhoodMainMenu::RefreshList()
{
    mSelectedNumber = kNoSelection;
    mNeighborhoods.clear();
    ListNeighborhoods();
    std::sort(mNeighborhoods.begin(), mNeighborhoods.end(),
              [](const auto &a, const auto &b) { return ComesBefore(a.Get(), b.Get()); });

    const cRZAutoRefCount<cITSNeighborhoodInfo> newOne(new cTSNeighborhoodInfo);
    newOne->SetNumber(Thumbnail::kNewNeighborhood);
    newOne->SetFilePrefix("zzzz");
    newOne->SetKind(mKind);
    mNeighborhoods.push_back(newOne);
    UpdateLayout();
}

void cTSWinProcNeighborhoodMainMenu::ListNeighborhoods()
{
    cITSGlobals *const globals = TSGlobals();
    auto *const manager = globals ? As<cITSNeighborhoodManager>(globals->GetNeighborhoodManager()) : nullptr;
    if (!manager) return;

    if (mKind == kMainNeighborhood) {
        for (void *next = manager->First(); next; next = manager->Next()) {
            auto *const info = static_cast<cITSNeighborhoodInfo *>(next);
            NeighborhoodList named;
            // Also one that has lost its main neighbourhood.
            if (info->GetKind() == kMainNeighborhood ||
                !manager->GetNamedList(info->GetFilePrefix()->ToChar(), AsServiceList(named))) {
                mNeighborhoods.push_back(cRZAutoRefCount<cITSNeighborhoodInfo>(info));
            }
        }
        return;
    }

    auto *const controller = As<cITSGameStateController>(globals->GetGameStateController());
    cITSNeighborhoodInfo *const current = controller ? controller->GetNeighborhoodInfo() : nullptr;
    if (!current) return;
    NeighborhoodList related;
    manager->GetNamedList(current->GetFilePrefix()->ToChar(), AsServiceList(related));
    for (const auto &info : related) {
        const bool ofKind = mKind == kFirstVacation ? info->IsKind567() : info->GetKind() == mKind;
        if (!ofKind) continue;
        if (mKind == kTemplate && info->GetCategory() != static_cast<int32_t>(mCategory)) continue;
        mNeighborhoods.push_back(info);
    }
}

bool cTSWinProcNeighborhoodMainMenu::CreateCell(ifaces::cIGZWin *parent, GridCell *cell)
{
    const cRZAutoRefCount<ThumbnailFace> thumbnail(new Thumbnail);
    cRZAutoRefCount<cIGZWinProc> procedure;
    if (!thumbnail->QueryInterface(cIGZWinProc::kIid, procedure.AsPPVoid())) return false;
    if (!LoadUIScript(mProperties.GetNumber("ButtonThumbnailScript", true), As<cIGZUnknown>(parent), procedure.Get(), nullptr,
                      true)) {
        return false;
    }
    cell->mWindow = thumbnail->GetWindow();
    cell->mWinProc = procedure;
    return cell->mWindow && cell->mWinProc;
}

bool cTSWinProcNeighborhoodMainMenu::PopulateCell(GridCell *cell, uint32_t index)
{
    if (!cell->mWinProc || index >= mNeighborhoods.size()) return false;
    cRZAutoRefCount<ThumbnailFace> thumbnail;
    if (!cell->mWinProc->QueryInterface(ThumbnailFace::kIID, thumbnail.AsPPVoid())) return false;

    uint16_t table = 0, entry = 0;
    uint32_t group = 0;
    cTSWinProcSubNeighborhoodPreview::GetTextReference(mProperties, PropertyName("TipText_%d_%d", mKind, mCategory).ToChar(),
                                                       &table, &entry, &group);
    const TableText tooltip(table, entry, group);
    const uint32_t image = mProperties.GetNumber(PropertyName("ThumbImage_%d_%d", mKind, mCategory).ToChar(), true);
    thumbnail->SetNewNeighborhoodLook(image, tooltip.AsInterface());
    thumbnail->SetInfo(mNeighborhoods[index].Get());
    thumbnail->SetIndex(index);
    thumbnail->SetSelected(thumbnail->GetInfo() && thumbnail->GetInfo()->GetNumber() == mSelectedNumber);
    return true;
}

void cTSWinProcNeighborhoodMainMenu::HideCell(GridCell *cell)
{
    if (cell->mWindow) cell->mWindow->Hide();
    if (!cell->mWinProc) return;
    cRZAutoRefCount<ThumbnailFace> thumbnail;
    if (cell->mWinProc->QueryInterface(ThumbnailFace::kIID, thumbnail.AsPPVoid())) thumbnail->SetInfo(nullptr);
}

// ---- what the player does --------------------------------------------------------------------------------------------

bool cTSWinProcNeighborhoodMainMenu::OnGridCommand(ifaces::cIGZWin *window, const WindowMessage *message)
{
    if (!window) return cTSWinProcGrid::OnGridCommand(window, message);
    switch (message->param2) {
    case kLearnButton:
        nGZCommandParser::ResetStopwatch(&mSinceClick);
        RunLearn();
        return true;
    case kCloseButton:
        nGZCommandParser::ResetStopwatch(&mSinceClick);
        DoAction(kClose);
        return true;
    case kQuitButton:
    case kOtherQuitButton:
        nGZCommandParser::ResetStopwatch(&mSinceClick);
        DoAction(kQuit);
        return true;
    default:
        return cTSWinProcGrid::OnGridCommand(window, message);
    }
}

bool cTSWinProcNeighborhoodMainMenu::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param1 != static_cast<int32_t>(Thumbnail::kCommandCellClicked)) {
        return cTSWinProcGrid::OnCommand(window, message);
    }
    const uint32_t index = message->param2;
    if (index >= mNeighborhoods.size()) {
        mSelectedNumber = kNoSelection;
        return true;
    }
    if (mNeighborhoods[index]->GetNumber() == Thumbnail::kNewNeighborhood) {
        AskForNewNeighborhood();
        return true;
    }
    mSelectedIndex = index;
    mSelectedNumber = mNeighborhoods[index]->GetNumber();
    if (!mSinceClick.IsRunning()) {
        mSinceClick.Restart();
    } else if (mSinceClick.Elapsed() <= kDoubleClickTime) {
        mGoPending = true;
        nGZCommandParser::ResetStopwatch(&mSinceClick);
    }
    return true;
}

void cTSWinProcNeighborhoodMainMenu::AskForNewNeighborhood()
{
    if (mKind != kMainNeighborhood) {
        cITSWinProcNeighborhoodCreateNeighborhood *const dialog =
            As<cITSNeighborhoodDialogs>(GetUIServiceManager()->GetService2())->NewCreateNeighborhoodDialog();
        if (!dialog) return;
        Shade(true);
        dialog->Run(mKind, mCategory, &mSpecifications, &mNewCount);
        Shade(false);
        if (mNewCount == 0) return;
        mHasSpecifications = true;
        DoAction(kCreate);
        return;
    }

    cITSMainToolbar *const toolbar = MainToolbar();
    if (!toolbar) return;
    const TableText question(0x86, 0x41);
    const cRZString noTitle;
    cRZAutoRefCount<cIGZBuffer> picture;
    LoadPicture(kImportQuestionPicture, picture);
    const uint32_t answer =
        toolbar->ShowDialog(question.AsInterface(), &noTitle, 3, 0, picture.Get());
    if (answer == cGZWinMsgBox::kButtonYes) RunImport();
}

// Acts on a double click at once, on a single click when no second one has come.
bool cTSWinProcNeighborhoodMainMenu::OnTick(ifaces::cIGZWin *)
{
    if (mGoPending) {
        if (mMenuWindow) {
            DoAction(kGo);
            mGoPending = false;
        }
    } else if (mSinceClick.IsRunning() && mSinceClick.Elapsed() > kDoubleClickTime) {
        nGZCommandParser::ResetStopwatch(&mSinceClick);
        RunPreview(mSelectedIndex);
    }
    return true;
}

bool cTSWinProcNeighborhoodMainMenu::DoMessage(void *message)
{
    auto *const received = static_cast<cIGZMessage2 *>(message);
    cRZAutoRefCount<cIGZMessage2Standard> standard;
    if (!received->QueryInterface(cIGZMessage2Standard::kIid, standard.AsPPVoid())) return false;
    switch (received->GetType()) {
    case kMsgOpenLearn:
        RunLearn();
        return true;
    case kMsgRecenter:
        Recenter();
        return true;
    case kMsgShowNotice:
        if (cITSMainToolbar *const toolbar = MainToolbar()) {
            const TableText text(0x82, 0xc);
            const TableText title(0x82, 0xb);
            toolbar->ShowDialog(text.AsInterface(), title.AsInterface(), 0, 0, nullptr);
        }
        return true;
    default:
        return false;
    }
}

// ---- the dialogs -----------------------------------------------------------------------------------------------------

void cTSWinProcNeighborhoodMainMenu::RunPreview(uint32_t)
{
    if (!mPreview) {
        mPreview = NewPreviewDialog();
        mPreview->Init(mPreviewControls.AsOut());
    }
    Shade(true);
    mPreview->SetNeighborhood(mNeighborhoods[mSelectedIndex].Get());
    const uint32_t choice = mPreview->Run();
    mSinceClick.Stop();
    mNeighborhoods[mSelectedIndex] = mPreview->GetNeighborhood();
    switch (choice) {
    case cITSWinProcNeighborhoodPreview::kCancelled:
        FocusWindow(mMenuWindow.Get());
        break;
    case cITSWinProcNeighborhoodPreview::kLoad:
        if (!mMenuWindow) break;
        if (mPreview->GetNeighborhood()) mSelectedNumber = mPreview->GetNeighborhood()->GetNumber();
        DoAction(kGo);
        break;
    case cITSWinProcNeighborhoodPreview::kDelete:
        if (mMenuWindow) DoAction(kDelete);
        break;
    default:
        break;
    }
    Shade(false);
}

void cTSWinProcNeighborhoodMainMenu::RunLearn()
{
    if (!mLearn) {
        mLearn = NewLearnDialog();
        mLearn->Init(mLearnControls.AsOut());
    }
    Shade(true);
    switch (mLearn->Run()) {
    case cITSWinProcNeighborhoodLearn::kCancelled:
        FocusWindow(mMenuWindow.Get());
        break;
    case cITSWinProcNeighborhoodLearn::kPlay:
        DoAction(kStartTutorial);
        break;
    default:
        break;
    }
    Shade(false);
}

void cTSWinProcNeighborhoodMainMenu::RunImport()
{
    if (!mImport) {
        mImport = NewImportDialog();
        mImport->Init(mImportControls.AsOut(), mKind, mCategory);
    }
    Shade(true);
    switch (mImport->Run()) {
    case cITSWinProcNeighborhoodImport::kCancelled:
        FocusWindow(mMenuWindow.Get());
        break;
    case cITSWinProcNeighborhoodImport::kCreate:
        CreateImported();
        break;
    default:
        break;
    }
    Shade(false);
}

// Makes the main neighbourhood the import dialog describes.
void cTSWinProcNeighborhoodMainMenu::CreateImported()
{
    cRZAutoRefCount<cITSNewNeighborhoodSpecification> added;
    GZCOM()->GetClassObject(cITSNewNeighborhoodSpecification::kClassId, cITSNewNeighborhoodSpecification::kIID,
                            added.AsPPVoid());
    if (added) mSpecifications.push_back(added);
    cRZString terrainFile;
    if (!mImport->GetTerrainFile(&terrainFile)) return;
    // ORIGINAL-BUG: 0x768f11 fills in and makes the first specification again when an earlier import left one behind.
    cITSNewNeighborhoodSpecification *const specification = mSpecifications[0].Get();
    if (!specification) return;
    mHasSpecifications = true;
    cRZString name, description, terrainType;
    mImport->GetName(&name);
    mImport->GetDescription(&description);
    mImport->GetTerrainType(&terrainType);
    cIGZUnknown *const thumbnail = mImport->GetThumbnail();
    specification->SetName(&name);
    specification->SetDescription(&description);
    specification->SetTerrainType(&terrainType);
    specification->SetTerrainFile(&terrainFile);
    specification->SetThumbnail(thumbnail);
    specification->SetKind(kMainNeighborhood);
    mNewCount = 1;
    DoAction(kCreate);
}

bool cTSWinProcNeighborhoodMainMenu::GetSpecification(cITSNewNeighborhoodSpecification **out, uint32_t index)
{
    if (!mHasSpecifications || !mSpecifications[index]) return false;
    *out = mSpecifications[index].Get();
    (*out)->AddRef();
    return true;
}

cITSTutorialEpisodeInfo *cTSWinProcNeighborhoodMainMenu::GetSelectedTutorial()
{
    return mLearn ? mLearn->GetEpisode() : nullptr;
}

// ---- what comes of it ------------------------------------------------------------------------------------------------

bool cTSWinProcNeighborhoodMainMenu::GetSelectedNeighborhood(uint32_t iid, void **out)
{
    auto *const info = static_cast<cITSNeighborhoodInfo *>(NeighborhoodManager()->GetById(mSelectedNumber));
    return info && info->QueryInterface(iid, out);
}

void cTSWinProcNeighborhoodMainMenu::DoAction(uint32_t action)
{
    if (mMenuWindow->IsFlagSet(kModalWindow)) {
        ServiceCallWithHeld(mMenuWindow.Get(), action); // ends DoModal, after which Show comes back here
        return;
    }
    switch (action) {
    case kQuit: {
        const auto message = NewMessage(gsc::kMsgQuitRequest);
        message->SetData1(kSaveAndLeave);
        PostMessage(message);
        return;
    }
    case kCreate:
        CreateNeighborhoods();
        return;
    case kStartTutorial: {
        const UIServicesRef services;
        if (!services.Get()) return;
        if (auto *const tutorials = As<cITSTutorialStarter>(services.Get()->GetService10())) {
            tutorials->StartTutorial(GetSelectedTutorial());
        }
        return;
    }
    default:
        break;
    }

    cRZAutoRefCount<cITSNeighborhoodInfo> selected;
    if (!GetSelectedNeighborhood(cTSNeighborhoodInfo::kInterfaceId, selected.AsPPVoid())) return;
    if (action == kGo) GoTo(selected.Get());
    if (action == kDelete) Delete(selected.Get());
}

// Asks for the first now; the controller keeps the rest until that one is made.
void cTSWinProcNeighborhoodMainMenu::CreateNeighborhoods()
{
    for (uint32_t i = 0; i < mNewCount; ++i) {
        cRZAutoRefCount<cITSNewNeighborhoodSpecification> specification;
        if (!GetSpecification(specification.AsOut(), i)) continue;
        if (i == 0) {
            const auto message = NewMessage(gsc::kMsgNewNeighborhood);
            message->SetIGZUnknown(specification.Get());
            PostMessage(message);
        } else {
            GameStateController()->AddUnidentifiedItem(cRZAutoRefCount<cIGZUnknown>(specification.Get()));
        }
    }
}

void cTSWinProcNeighborhoodMainMenu::GoTo(cITSNeighborhoodInfo *info)
{
    uint32_t flags = 0;
    cITSGlobals *const globals = TSGlobals();
    if (auto *const controller = globals ? As<cITSGameStateController>(globals->GetGameStateController()) : nullptr) {
        const bool onLot = controller->GetModeId() == Controller::kModeLot;
        if (controller->GetNeighborhoodInfo() == info && !onLot) return;
        if (onLot) flags = kSaveAndLeave;
    }
    const auto message = NewMessage(gsc::kMsgGoToNeighborhood);
    message->SetData1(flags);
    message->SetIGZUnknown(info);
    PostMessage(message);
}

// Not the current neighbourhood, nor the main one it belongs to.
void cTSWinProcNeighborhoodMainMenu::Delete(cITSNeighborhoodInfo *info)
{
    cITSGlobals *const globals = TSGlobals();
    if (!globals) return;
    auto *const controller = As<cITSGameStateController>(globals->GetGameStateController());
    if (cITSNeighborhoodInfo *const current = controller ? controller->GetNeighborhoodInfo() : nullptr) {
        if (current == info) {
            ShowNotice(0x83, 0x19);
            return;
        }
        if (MainNeighborhoodOf(current) == info) {
            ShowNotice(0xc9, 0x1c);
            return;
        }
    }
    // ORIGINAL-BUG: the cell for a new neighbourhood is counted too (0x76801e), so this never keeps the last one.
    if (mNeighborhoods.size() == 1) {
        ShowNotice(0x83, 0x21);
        return;
    }
    ShowCursor(cRZCursorManager::kWait);
    if (auto *const manager = As<cITSNeighborhoodManager>(globals->GetNeighborhoodManager())) manager->Remove(info);
    if (!mMenuWindow->IsFlagSet(kModalWindow)) RefreshList();
    ShowCursor(cRZCursorManager::kArrow);
}
