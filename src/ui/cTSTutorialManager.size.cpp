// cTSTutorialManager and its cTSEdithWinEventListener (src/ui/cTSTutorialManager.h). Built /O1 as the game's.
#include "ui/cTSTutorialManager.h"

#include "app/AppInit.h"
#include "game/vtable.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cGZWin.h"
#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZExceptionBase.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZCursor.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cIGZVariant.h"
#include "ifaces/cTSTreeSim.h"
#include "misc/UtilitiesC.h"
#include "rz/GameAllocator.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "rz/cRZVariant.h"
#include "ts/cITSGameStateController.h"
#include "ts/cTSCatalog.h" // GZStringList
#include "ts/cTSFamily.h"
#include "ts/cTSFamilyManager.h"
#include "ts/cTSGameStateController.h"
#include "ts/cTSGameStateControllerParts.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSPersistSystem.h"
#include "ts/cTSSimulator.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cTSUICommandManager.h" // IsWindowVisibleInHierarchy
#include "ui/cTSUIPaintingService.h"

#include <algorithm>
#include <bit>

#pragma comment(linker, "/alternatename:_ts2_cTSEdithWinEventListener_vftable=??_7cTSEdithWinEventListener@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cTSTutorialManager_vftable=??_7cTSTutorialManager@@6BcTSUIService@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSTutorialManager_manager_vftable=??_7cTSTutorialManager@@6BcITSTutorialManager@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSTutorialManager_msgtarget_vftable=??_7cTSTutorialManager@@6BcIGZMessageTarget2@@@")

namespace {

using Controller = cTSGameStateController;

constexpr uint32_t kEpisodeFilesOption = 0x0cd9e045; // the application's option with the episodes' definition files

// An episode whose lot is called this is played in Create-A-Sim, which has no lot to ask how it went.
constexpr const char *kCasLotName = "CAS!";
constexpr const char *kDefaultFamilyName = "Sims"; // a family's before the player gives it one
constexpr uint32_t kSimulatorClass = 0x53494d49;   // 'SIMI', also its resource type
constexpr uint32_t kSimulatorInstance = 1;
constexpr int32_t kTutorialStateGlobal = 0x1a; // EpisodeState, in a lot's saved simulator
constexpr uint32_t kOpenExisting = 4;          // cITSObjectFileRef::BindFile's mode

// 0x2000: the neighbourhood's animation is saved too (cTSGameStateController::FinishLeavingLot sends 0xd7).
constexpr uint32_t kLeaveForTutorial =
    Controller::kFlagAskPlayer | Controller::kFlagSaveLot | Controller::kFlagSaveNeighborhood | 0x2000;
constexpr int32_t kNoFamily = -1, kMoveFamilyIn = -2; // a lot request's second word

constexpr int32_t kButtonCommand = 0x287259f6; // the first parameter of the command a button sends; its id is the second
constexpr uint32_t kWasEnabledProperty = 0xacdb44d4;

// UNKNOWN: 3 is the word every tree is started with (cITSTreeSim::StartTree).
constexpr uint32_t kUnidentifiedTreeWord = 3;

// The arrow's pictures, by where it is from the window it points at.
constexpr uint32_t kArrowAboveRight = 0x8cd80000, kArrowAboveLeft = 0x8cd80001, kArrowBelow = 0x8cd80002;
constexpr uint32_t kArrowGroup = 0x499db772;
constexpr uint32_t kArrowRoom = 0x40; // the pixels the arrow needs between the window and the screen's edge
constexpr int32_t kArrowGap = 0x12;
constexpr float kBounceTime = 1300.0f; // milliseconds up and down
constexpr double kBounceHeight = 25.0;
constexpr int32_t kStopwatchMilliseconds = 4;

using FamilyIds = std::vector<int16_t, GZServiceAllocator<int16_t>>;

cIGZWinMgr *WindowManager() { return static_cast<cIGZWinMgr *>(GetCachedServiceObjectD()); }
cIGZWin *MainWindow() { return As<cIGZWin>(WindowManager()->GetMainWindow()); }
cIGZCursorManager *CursorManager() { return static_cast<cIGZCursorManager *>(WindowManager()->GetCursorManager()); }

// The window a control's commands go to.
cIGZWin *NotifyTarget(cIGZWin *control) { return std::bit_cast<cIGZWin *>(control->GetUserData()); }

bool IsText(const cIGZString *text, const char *token)
{
    return text->IsEqual(token, static_cast<uint32_t>(-1), false);
}

// The episode's neighbourhood and lot, as "neighbourhood<separator>lot".
cRZString EpisodeLotName(cITSTutorialEpisodeInfo *episode, const char *separator)
{
    const cRZString lot(*episode->GetLotName());
    const cRZString neighborhood(*episode->GetNeighborhoodPrefix());
    return cRZString(neighborhood.mString + separator + lot.mString);
}

} // namespace

// ---- cTSEdithWinEventListener ----

cTSEdithWinEventListener::cTSEdithWinEventListener(int32_t command, int32_t controlId, int16_t objectId, int16_t treeId)
    : mCommand(command), mControlId(controlId), mObjectId(objectId), mTreeId(treeId)
{
}

cTSEdithWinEventListener::~cTSEdithWinEventListener() = default;

bool cTSEdithWinEventListener::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != cIGZWinMessageFilter::kIid) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cTSEdithWinEventListener::AddRef() { return ++mRefCount; }

uint32_t cTSEdithWinEventListener::Release()
{
    if (mRefCount > 1) return --mRefCount;
    delete this;
    return 0;
}

bool cTSEdithWinEventListener::FilterMessage(ifaces::cIGZWin *, WindowMessage *message)
{
    if (message->id == WindowMessage::kCommand && message->param1 == mCommand && message->param2 == mControlId) {
        auto *const press = new cRZMessage2Standard;
        press->SetType(cTSTutorialManager::kMsgRunObjectTree);
        press->SetData1(static_cast<uint32_t>(mObjectId));
        press->SetData2(static_cast<uint32_t>(mTreeId));
        gsc::Post(press);
    }
    return false;
}

// ---- cTSTutorialManager: the service ----

void cTSTutorialManager::CheckLayout()
{
    static_assert(sizeof(cTSTutorialManager) == kSize, "layout");
    static_assert(offsetof(cTSTutorialManager, mEpisodes) == 0x10, "layout");
    static_assert(offsetof(cTSTutorialManager, mListeners) == 0x1c, "layout");
    static_assert(offsetof(cTSTutorialManager, mUnidentified3c) == 0x3c, "layout");
    static_assert(offsetof(cTSTutorialManager, mArrow) == 0x4c, "layout");
    static_assert(offsetof(cTSTutorialManager, mHighlightWindow) == 0x50, "layout");
    static_assert(offsetof(cTSTutorialManager, mTargetX) == 0x54, "layout");
    static_assert(offsetof(cTSTutorialManager, mArrowSideX) == 0x5c, "layout");
    static_assert(offsetof(cTSTutorialManager, mArrowWatch) == 0x68, "layout");
    static_assert(offsetof(cTSTutorialManager, mArrowDistance) == 0x80, "layout");
    static_assert(offsetof(cTSTutorialManager, mCurrentEpisode) == 0x84, "layout");
    static_assert(offsetof(cTSTutorialManager, mDialogControls) == 0x88, "layout");
    static_assert(offsetof(cTSTutorialManager, mDialog) == 0x8c, "layout");
    static_assert(offsetof(cTSTutorialManager, mMessagePanel) == 0x90, "layout");
    static_assert(offsetof(cTSTutorialManager, mMessageIds) == 0x94, "layout");
    static_assert(offsetof(cTSTutorialManager, mReturnNeighborhood) == 0x9c, "layout");
    static_assert(offsetof(cTSTutorialManager, mLoaded) == 0xa0, "layout");
    static_assert(offsetof(cTSTutorialManager, mMessagesEnabled) == 0xa1, "layout");
}

cTSTutorialManager::cTSTutorialManager()
{
    mArrowWatch.Construct(kStopwatchMilliseconds);
    mMessageIds.insert(kMsgRunObjectTree);
    mMessageIds.insert(kMsgClearListeners);
}

cTSTutorialManager::~cTSTutorialManager() noexcept = default;

cITSTutorialManager *__cdecl cTSTutorialManager::Create() { return new cTSTutorialManager; }

bool cTSTutorialManager::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    if (riid == cITSTutorialManager::kIid) {
        *out = static_cast<cITSTutorialManager *>(this);
        AddRef();
        return true;
    }
    return cTSUIService::QueryInterface(riid, out);
}

bool cTSTutorialManager::Init()
{
    mMessageIds.AddNotifications(this, nullptr);
    return true;
}

bool cTSTutorialManager::Shutdown()
{
    mEpisodes.clear();
    mCurrentEpisode = nullptr;
    mReturnNeighborhood = nullptr;
    mDialogControls = nullptr;
    mDialog = nullptr;
    if (mMessagePanel) {
        mMessagePanel->Dismiss();
        mMessagePanel = nullptr;
    }
    mMessageIds.RemoveNotifications(this, nullptr);
    SetHighlightWindow(nullptr);
    return true;
}

bool cTSTutorialManager::OnTick(uint32_t)
{
    UpdateArrow();
    return true;
}

bool cTSTutorialManager::DoMessage(void *message)
{
    if (!message) return false;
    cRZAutoRefCount<cIGZMessage2Standard> request;
    if (!static_cast<cIGZUnknown *>(message)->QueryInterface(cIGZMessage2Standard::kIid, request.AsPPVoid())) return false;
    switch (request->GetType()) {
    case kMsgClearListeners:
        ClearWindowEventListeners();
        return true;
    case kMsgRunObjectTree: {
        auto *const objects = TSGlobals()->GetObjectTable();
        auto *const object = static_cast<ifaces::cTSObject *>(objects->FindObject(static_cast<int32_t>(request->GetData1())));
        if (object) {
            uint16_t arguments[4] = {};
            object->GetTreeSim()->CallTree(object->GetTreeOwner(), 0, request->GetData2(), request->GetData1(),
                                           kUnidentifiedTreeWord, arguments, 0, 0);
        }
        return true;
    }
    default:
        return false;
    }
}

// ---- The episodes ----

// ORIGINAL-BUG: without any episode 0x723807 leaves the wait cursor on.
bool cTSTutorialManager::Load()
{
    if (mLoaded) return false;
    CursorManager()->PushAutoCursor(cRZCursorManager::kWait);
    if (!LoadEpisodes()) return false;

    if (cITSPersistSystem *const persist = gsc::PersistSystem()) {
        bool locked = false; // everything after the first episode that is not complete
        for (const auto &episode : mEpisodes) {
            if (!episode) continue;
            LoadEpisodeState(persist, episode.Get());
            if (locked)
                episode->SetUnidentified90(kLocked);
            else if (episode->GetUnidentified90() != kComplete)
                locked = true;
        }
    }
    mLoaded = true;
    CursorManager()->PopAutoCursor();
    return true;
}

bool cTSTutorialManager::LoadEpisodes()
{
    if (!mEpisodes.empty()) return true;

    GZStringList files;
    if (!appinit::GetAppOptionList(kEpisodeFilesOption, &files, 1, 0, -1)) return false;
    const cRZAutoRefCount<cTSTutorialParser> parser(new cTSTutorialParser);
    if (!parser->Initialise(false)) return false;
    for (const GZString &file : files) {
        const cRZString path(file.c_str());
        try {
            parser->RunFile(path.ToChar(), 0);
        } catch (const cIGZExceptionBase &) {
            // The episodes read before the error count.
        }
        for (uint32_t i = 0; i < parser->GetEpisodeCount(); ++i) {
            const cRZAutoRefCount<cITSTutorialEpisodeInfo> episode(parser->GetEpisodeAt(i));
            if (episode) mEpisodes.push_back(episode);
        }
    }
    return !mEpisodes.empty();
}

void cTSTutorialManager::LoadEpisodeState(cITSPersistSystem *persist, cITSTutorialEpisodeInfo *episode)
{
    episode->SetUnidentified90(kNotStarted);
    if (IsText(episode->GetLotName(), kCasLotName)) {
        if (IsCasTutorialComplete()) episode->SetUnidentified90(kComplete);
        return;
    }

    cRZString lotFile = EpisodeLotName(episode, "_");
    cRZAutoRefCount<cITSObjectFileRef> file;
    if (!static_cast<uint8_t>(GZCOM()->GetClassObject(cTSObjectFileRef::kClassId, cITSObjectFileRef::kIid, file.AsPPVoid()))) return;
    if (file->BindFile(&lotFile, kOpenExisting) != 0) return;
    cRZAutoRefCount<cITSSimulator> simulator;
    if (!static_cast<uint8_t>(GZCOM()->GetClassObject(kSimulatorClass, cITSSimulator::kIid, simulator.AsPPVoid()))) return;
    if (persist->ReadResourceFromSegment(simulator.Get(), file.Get(), kSimulatorInstance, 0) != 0) return;
    episode->SetUnidentified90(static_cast<uint32_t>(simulator->GetGlobal(kTutorialStateGlobal)));
}

bool cTSTutorialManager::IsCasTutorialComplete()
{
    cRZAutoRefCount<cITSFamilyManager> families;
    GZCOM()->GetClassObject(gsc::kFamilyManagerClass, gsc::kFamilyManagerIid, families.AsPPVoid());

    cRZString neighborhood(gsc::kTutorial);
    neighborhood.mString += "_Neighborhood";
    const uint32_t group = gsc::PersistSystem()->GetGroupIdForPath(&neighborhood);
    families->RegisterMessages();
    families->Load(group);
    FamilyIds ids;
    families->GetFamilyIds(&ids);
    auto familiesMade = static_cast<int32_t>(ids.size());
    for (const int16_t id : ids) {
        cITSFamily *const family = families->GetFamily(id);
        if (IsText(family->GetName(), kDefaultFamilyName) || id == 0 || id > static_cast<int32_t>(gsc::kLastPlayableFamily))
            --familiesMade;
    }
    families->Unload();
    families->UnregisterMessages();
    return familiesMade == 1;
}

cITSTutorialEpisodeInfo *cTSTutorialManager::GetEpisode(uint32_t index)
{
    return index < mEpisodes.size() ? mEpisodes[index].Get() : nullptr;
}

bool cTSTutorialManager::StartTutorial(cITSTutorialEpisodeInfo *episode)
{
    if (!episode || episode->GetNeighborhoodPrefix()->Strlen() == 0 || episode->GetLotName()->Strlen() == 0) return false;

    mCurrentEpisode = episode;
    if (auto *const controller = static_cast<cITSGameStateController *>(GetGameStateController())) {
        mReturnNeighborhood = controller->GetNeighborhoodInfo();
        if (mReturnNeighborhood && mReturnNeighborhood->GetNumber() < 0) mReturnNeighborhood = nullptr;
    }

    const gsc::MessageRef message(new cRZMessage2Standard);
    if (!message) return false;
    message->SetType(gsc::kMsgRequestLot);
    message->SetData1(kLeaveForTutorial);
    message->SetData2(static_cast<uint32_t>(episode->GetAutoMoveInFamily() ? kMoveFamilyIn : kNoFamily));
    message->SetString(new cRZString(EpisodeLotName(episode, ";")));
    gsc::Post(message);
    return true;
}

bool cTSTutorialManager::ChooseTutorial(int32_t selected, uint32_t *result)
{
    if (!mDialog) {
        mDialog = new cTSWinProcTutorialDialog;
        mDialog->LoadWindow(mDialogControls.AsOut());
    }
    mDialog->SetSelected(selected);
    void *episode = nullptr;
    if (mMessagesEnabled && mDialog->Show(&episode, result)) StartTutorial(static_cast<cITSTutorialEpisodeInfo *>(episode));
    return true;
}

// ---- The windows a tutorial changes ----

bool cTSTutorialManager::SaveWindowEnabledState(cIGZWin *window)
{
    ifaces::cIGZVariant *saved = nullptr;
    if (window->GetProperty(kWasEnabledProperty, &saved)) {
        saved->Release(); // the state from before the first change stays
        return true;
    }
    const bool enabled = window->IsFlagSet(cGZWin::kFlagEnabled);
    window->SetProperty(kWasEnabledProperty, As<ifaces::cIGZVariant>(new cRZVariant(enabled)));
    return true;
}

bool cTSTutorialManager::RestoreWindowEnabledState(cIGZWin *window)
{
    ifaces::cIGZVariant *saved = nullptr;
    if (!window->GetProperty(kWasEnabledProperty, &saved)) return false;
    const bool enabled = *saved->AsBoolRef() != 0;
    saved->Release();
    window->SetFlag(cGZWin::kFlagEnabled, enabled);
    window->SetProperty(kWasEnabledProperty, nullptr);
    return true;
}

bool cTSTutorialManager::SetWindowEnabled(cIGZWin *window, bool enabled)
{
    window->SetFlag(cGZWin::kFlagEnabled, enabled);
    return true;
}

bool cTSTutorialManager::SetWindowVisible(cIGZWin *window, bool visible)
{
    if (visible)
        window->SetVisible(true);
    else
        window->Hide();
    return true;
}

bool cTSTutorialManager::PressButton(cIGZWin *button)
{
    WindowManager()->PostWinMessage(NotifyTarget(button), WindowMessage::kCommand, kButtonCommand, button->GetID(), 0);
    return true;
}

bool cTSTutorialManager::RegisterWindowEventListener(cIGZWin *button, int16_t objectId, int16_t treeId)
{
    if (!button || !WindowManager()->IsWindowRegistered(button)) return false;
    cIGZWin *const target = NotifyTarget(button);
    if (!target) return false;

    const auto old = mListeners.find(button);
    if (old != mListeners.end()) {
        target->RemoveMessageHook(As<ifaces::cIGZWinMessageFilter>(old->second.Get()));
        mListeners.erase(old);
    }

    if (!WindowManager()->IsWindowRegistered(button)) return true;
    cRZAutoRefCount<cIGZWinBtn> face;
    if (!button->QueryInterface(cIGZWinBtn::kIID, face.AsPPVoid())) return true;
    auto *const listener =
        new cTSEdithWinEventListener(kButtonCommand, static_cast<int32_t>(button->GetID()), objectId, treeId);
    target->AddMessageHook(As<ifaces::cIGZWinMessageFilter>(listener));
    mListeners[button] = listener;
    return true;
}

void cTSTutorialManager::ClearWindowEventListeners()
{
    for (const auto &[button, listener] : mListeners) {
        if (!button || !WindowManager()->IsWindowRegistered(button)) continue;
        if (cIGZWin *const target = NotifyTarget(button))
            target->RemoveMessageHook(As<ifaces::cIGZWinMessageFilter>(listener.Get()));
    }
    mListeners.clear();
}

// ---- The arrow ----

bool cTSTutorialManager::SetHighlightWindow(cIGZWin *window)
{
    cIGZWin *const mainWindow = MainWindow();
    mHighlightWindow = window;
    if (!window) {
        mArrowWatch.Stop();
        if (mArrow) {
            mainWindow->DestroyWindow(As<ifaces::cIGZWin>(ArrowWindow()));
            mArrow = nullptr;
        }
        return true;
    }

    int32_t area[4];
    window->GetScreenArea(area);
    const cGZRect target{area[0], area[1], area[2], area[3]};
    const uint32_t pictureId = ChooseArrowSide(target, mainWindow);
    if (!mArrow && !MakeArrow(mainWindow)) return false;
    mArrowDistance = std::min(target.bottom - target.top, target.right - target.left) / 2 + kArrowGap;
    mArrowWatch.Restart();

    cRZAutoRefCount<cIGZBuffer> picture;
    if (ui_image::LoadUIImageResource(pictureId, cIGZBuffer::kIid, picture.AsPPVoid(), kArrowGroup)) ShowArrow(picture.Get());
    return true;
}

// Above the window unless it is near the top of the screen, and to its right unless it is near the right edge.
uint32_t cTSTutorialManager::ChooseArrowSide(const cGZRect &target, cIGZWin *mainWindow)
{
    mTargetX = (target.left + target.right) / 2;
    mTargetY = (target.top + target.bottom) / 2;
    // Compared as unsigned numbers, as the game does: a window that starts above the screen is not near its top.
    const bool nearRight =
        static_cast<uint32_t>(target.right) > static_cast<uint32_t>(mainWindow->GetRight()) - kArrowRoom;
    const bool nearTop = static_cast<uint32_t>(target.top) < kArrowRoom;
    mArrowSideX = nearRight ? -1 : 1;
    mArrowSideY = nearTop ? 1 : -1;
    if (nearTop) return kArrowBelow;
    return nearRight ? kArrowAboveLeft : kArrowAboveRight;
}

bool cTSTutorialManager::MakeArrow(cIGZWin *mainWindow)
{
    GZCOM()->GetClassObject(cIGZWinBitmap::kClassID, cIGZWinBitmap::kIID, mArrow.AsPPVoid());
    if (!mArrow) return false;
    mainWindow->InsertChild(As<ifaces::cIGZWin>(ArrowWindow()));
    return true;
}

void cTSTutorialManager::ShowArrow(cIGZBuffer *picture)
{
    picture->SetTransparency(picture->ConvertRGBValueToNative(255, 0, 255));
    mArrow->SetImage(As<cIGZLegacyImage>(picture));
    cIGZWin *const arrow = ArrowWindow();
    const int32_t area[4] = {0, 0, static_cast<int32_t>(picture->GetWidth()), static_cast<int32_t>(picture->GetHeight())};
    arrow->SetAreaRect(area);
    arrow->BringToFront();
    arrow->SetVisible(true);
    arrow->SetFlag(cGZWin::kFlagIgnoresMouse, true);
    arrow->SetFlag(cGZWin::kFlagBlended, true);
    mArrow->SetFlag(cIGZWinBitmap::kFlagImageRect, false);
    arrow->Invalidate();
    UpdateArrow();
}

void cTSTutorialManager::UpdateArrow()
{
    if (!mHighlightWindow || !mArrow) return;
    if (static_cast<float>(mArrowWatch.Elapsed()) > kBounceTime) mArrowWatch.Restart();

    // From -1 to 1 over the time of a bounce, squared: a parabola, farthest out in the middle.
    const auto phase = static_cast<float>(2.0 * static_cast<float>(mArrowWatch.Elapsed()) / kBounceTime - 1.0);
    const int32_t reach = static_cast<int32_t>((1.0 - phase * phase) * kBounceHeight) + mArrowDistance;

    cIGZWin *const arrow = ArrowWindow();
    const int32_t top = mTargetY - arrow->GetHeight() / 2;
    const int32_t left = mTargetX - arrow->GetWidth() / 2;
    arrow->MoveTo(left + mArrowSideX * reach, top + mArrowSideY * reach);
    arrow->SetFlag(cGZWin::kFlagVisible, IsWindowVisibleInHierarchy(mHighlightWindow.Get()));
}

// ---- The panel with the tutorial's text ----

void cTSTutorialManager::ShowMessage(const cIGZString *title, const cRZString *bodyText, uint32_t pictureInstance,
                                     int32_t step, int32_t total, bool modal)
{
    if (!mMessagesEnabled) return;
    if (!mMessagePanel) {
        mMessagePanel = new cTSWinProcTutorialProgressDialog;
        mMessagePanel->UnidentifiedProgress25();
    }
    cRZString episodeName("<EpisodeName>");
    if (mCurrentEpisode) episodeName = *mCurrentEpisode->GetTitle();
    mMessagePanel->Show(&episodeName, title, bodyText, pictureInstance, step, total, modal);
}

void cTSTutorialManager::HideMessage()
{
    if (!mMessagePanel) return;
    mMessagePanel->Unload();
    mMessagePanel->Dismiss();
    mMessagePanel = nullptr;
}

void cTSTutorialManager::SetMessagesEnabled(bool enabled)
{
    mMessagesEnabled = enabled;
    if (mMessagePanel) mMessagePanel->SetShown(enabled);
}
