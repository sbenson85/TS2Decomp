#include "ui/cTSWinProcMain.h"

#include "app/AppInit.h" // GetOptionMask
#include "app/cTSWinCheatConsole.h"
#include "game/vtable.h"
#include "gz/GraphicHelpers.h"
#include "gz/LoadUIScript.h"
#include "gz/PadSlots.h"
#include "gz/cGZRealtimeDebugDisplay.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cGZWin.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cRZCursor.h"
#include "ifaces/cIGZWinMgr.h"
#include "misc/ClassesRound4.h" // BitMask
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h" // RZFramework, TSGlobals
#include "rz/StaticGetters.h"    // GZCOM
#include "rz/StaticGetters2.h"
#include "rz/cRZString.h"
#include "rz/cRZVariant.h"
#include "ts/cITSGameStateController.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSGameStateController.h"
#include "ts/cTSGameStateControllerParts.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ts/cTSNeighborhoodManager.h"
#include "ts/cTSSimSystem.h" // GetCachedWinMgr
#include "ts/cTSSimulator.h"
#include "ui/BoolSettings.h"
#include "ui/NeighborhoodDialogParts.h"
#include "ui/WinGenHelpers.h"
#include "ui/cGZWinGen.h"
#include "ui/cIGZWinFlatRect.h"
#include "ui/cITSWinProcTransitionScreen.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUINotificationService.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUserToolHandler.h"
#include "ui/cTSWinPictureDialog.h"
#include "ui/cTSWinProcCustomObjectDialog.h"
#include "ui/cTSWinProcGameLoad.h"
#include "ui/cTSWinProcNeighborhoodMainMenu.h"
#include "ui/cTSWinSceneGraph.h" // LoadAcceleratorResource

#include <iterator>

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcMain_vftable=??_7cTSWinProcMain@@6BcIGZWinProc@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcMain_main_vftable=??_7cTSWinProcMain@@6BcITSWinProcMain@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcMain_target_vftable=??_7cTSWinProcMain@@6BcIGZMessageTarget2@@@")

// The UI's dialogs (cTSUIDialogManager, the UI's service 2).
class cITSUIGraphicsOptions : public padslots::PadAfter<cIGZUnknown, 1> {
public:
    virtual void ShowGraphicsOptions() = 0; // slot 4, 0x6ca4c0
};
class cITSUIOptionDialogs : public padslots::PadAfter<cITSUIGraphicsOptions, 1> {
public:
    // The UI browser, cTSWinProcUITool (Ctrl+U): the script 0x8baff56f with a procedure of class 0xebaffbbd (0x675df2).
    virtual void ShowUITool() = 0;             // slot 6, 0x6ca849
};

// The service 0x6778039a, which no class of the game implements. It sits beside the cheat console, and one of the
// commands shows and hides it likewise.
class cITSUnidentifiedConsole : public cIGZUnknown {
public:
    virtual void SetVisible(bool visible) = 0; // slot 3
    virtual bool IsVisible() = 0;              // slot 4
};

namespace {

// ---- commands ----

enum Command : uint32_t {
    kToggleWindowCaption = 0x6ca03a36,
    // Ctrl+Shift+E, "activate Edith", and Ctrl+Alt+Q, "toggle quadtree display": both only send a message on (0x61472a,
    // 0x61478b)
    kCommandActivateEdith = 0x0ca03a08,
    kCommandToggleQuadtree = 0x2ca039f0,
    kShowGraphicsOptions = 0x2ca03a66,
    kUnidentifiedCommandEca168dc = 0xeca168dc, // cITSUIOptionDialogs::ShowUITool
    kToggleCheatConsole = 0x6818c3c7,
    kToggleUnidentifiedConsole = 0x6818c3c8,
    kAddFunds = 0xaca03a67,
    kTakeFunds = 0xeca03a43,
    kToggleDebugDisplay = 0xeca039c8,
    kPlaceNeighborhoodObjects = 0x6ca03a8b,
};
constexpr uint32_t kWindowSized = 0x6ca03a37; // the main toolbar's; asked for here too, but not answered

constexpr int32_t kFundsStep = 10000;

constexpr uint32_t kCheatKeysResource = 0x6a9362f1;
constexpr uint32_t kKeysResource = 0x6a9362f2;

// A key that no window had a use for: param2 and param3 are the window message's id and the message itself (0x613c55
// takes only keys). cTSWinProcGameLoad gets it too.
constexpr uint32_t kUnhandledKey = 0x1b;

// ---- messages ----

constexpr uint32_t kMsgLoadingScreenWanted = 0x6ca3d06e; // cTSStartupController's; the loading screen answers it
constexpr uint32_t kMsgLeavingCas = 0x8cb67b84; // back to the neighbourhood, once it is saved
constexpr uint32_t kMsgLotShown = 0xcc;
// nothing in the program hears this one, nor the next (sent by 0x6145fe)
constexpr uint32_t kMsgActivateEdith = 0x0b466aa7;
constexpr uint32_t kMsgToggleQuadtree = 0xc2;

// The types asked for: where the game is, then the commands.
constexpr uint32_t kMessageTypes[] = {
    kMsgLoadingScreenWanted,
    gsc::kNotifyNeighborhoodEntered,
    gsc::kNotifyNeighborhoodInTransition,
    gsc::kNotifyToLot,
    gsc::kNotifyLotEntered,
    gsc::kNotifyToChooser,
    gsc::kNotifyEnteringChooser,
    gsc::kNotifyQuitting,
    gsc::kNotifyToCas,
    kMsgLeavingCas,
    gsc::kNotifyCasEntered,
    gsc::kNotifyToNeighborhood,
    gsc::kNotifyMakingNeighborhood,
    cTSWinProcMain::kMsgTransitionOver,
    kToggleCheatConsole,
    kToggleUnidentifiedConsole,
    kToggleDebugDisplay,
    kCommandActivateEdith,
    kCommandToggleQuadtree,
    kToggleWindowCaption,
    kWindowSized,
    kTakeFunds,
    kAddFunds,
    kShowGraphicsOptions,
    kPlaceNeighborhoodObjects,
    kUnidentifiedCommandEca168dc,
    cTSWinProcMain::kMsgCoverScreen,
};

// ---- windows ----

// The ids of what the main window shows.
enum ScreenWindow : uint32_t {
    kLoadingWindow = 0x8cb512ed, // the loading screen's; it goes by itself
    kSceneWindow = 0x480e8304,   // a lot's or create-a-Sim's
    kNeighborhoodWindow = 0xc9615a3f,
    kLotTransitionWindow = 0x4ca3dbbe,
    kNeighborhoodTransitionWindow = 0x6cb67bdb,
    kChooserWindow = 0xcda360ce,
    kUnidentifiedWindow6cb5069e = 0x6cb5069e, // laid out (0x614f6e) and taken away (0x61453c), but never made
};
constexpr uint32_t kLaidOutWindows[] = {kLoadingWindow,          kSceneWindow,
                                        kNeighborhoodWindow,     kLotTransitionWindow,
                                        kUnidentifiedWindow6cb5069e, kNeighborhoodTransitionWindow,
                                        kChooserWindow};
constexpr uint32_t kClearedWindows[] = {kSceneWindow,         kNeighborhoodWindow,
                                        kLotTransitionWindow, kUnidentifiedWindow6cb5069e,
                                        kNeighborhoodTransitionWindow, kChooserWindow};

// What the game is on its way to, for the transition screen's slot 3.
enum Transition : uint32_t {
    kToLot = 0,
    kToCas = 1,
    kStartup = 2,
    kToNeighborhood = 3,
    kMakingNeighborhood = 5,
    kFromCas = 6, // with the neighbourhood saved
    kToChooser = 7,
};
// Every screen gets it in its slot 4 (0x61445d), and none of them reads it.
constexpr uint32_t kUnidentifiedTransitionValue = 0x19;

constexpr uint32_t kGenericWindowClass = 0xe2ba00ee;
constexpr uint32_t kSceneProcClass = 0x380bff24;         // cTSWinProcSceneGraph
constexpr uint32_t kNeighborhoodProcClass = 0x17f5752a;
constexpr uint32_t kLotIntroProcClass = 0x2ca3dcdb;      // cTSWinProcLotIntro

constexpr uint32_t kNeighborhoodScript = 0x49000000;
constexpr uint32_t kNeighborhoodInTransitionScript = 0x49001020;

constexpr uint32_t kChooserBackground = 0xff01233e;

// Taken off the window with the graphic system (0x614fd1); nothing in the program attaches it.
constexpr uint32_t kUnidentifiedAttachment = 0x27c9c67d;

constexpr uint32_t kGraphicSystemService = 0x85522803, kGraphicSystemFace = 0xa55227bb;
constexpr uint32_t kUnidentifiedConsoleId = 0x6778039a, kUnidentifiedConsoleIid = 0x477803bd;

// ---- the notices ----

// The expansion and stuff packs, as bits of GetOptionMask.
constexpr uint32_t kAllPacks = 0x7ffff;
constexpr uint32_t kFirstPack = 1; // 0 is the base game
constexpr uint32_t kPackCount = 18;

constexpr uint16_t kMissingPackTable = 0xff;
constexpr uint16_t kNoText = 0xffff; // no neighbourhood needs this pack
constexpr uint32_t kMissingPackGroup = 0x7fa7dc7c;
constexpr uint16_t kMissingPackTexts[kPackCount] = {kNoText, 1,       6,    7,       kNoText, kNoText, 8,       9,  kNoText,
                                                    kNoText, 0xa,     kNoText, kNoText, 0xb,  kNoText, kNoText, 0xc, 0xd};

constexpr uint16_t kQuitTable = 0x86, kGoOnTable = 0xcb; // the buttons' texts
constexpr uint16_t kButtonEntry = 3;
constexpr uint32_t kGoOn = 1, kQuit = 2;
// the neighbourhood's animation is saved (cTSGameStateController::FinishLeavingLot sends 0xd7)
constexpr uint32_t kQuitFlags = 0x2000;

ifaces::cIGZWin *View(cIGZWin *window) { return As<ifaces::cIGZWin>(window); }

cITSMainToolbar *MainToolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }

cIGZCursorManager *CursorManagerOf(cIGZWin *window)
{
    return static_cast<cIGZCursorManager *>(window->GetWinMgr()->GetCursorManager());
}

// A new object of the COM class.
template <class Interface> bool CreateObject(uint32_t classId, uint32_t iid, cRZAutoRefCount<Interface> &object)
{
    return static_cast<uint8_t>(GZCOM()->GetClassObject(classId, iid, object.AsPPVoid())) != 0;
}

void LeavePanelMode()
{
    cITSMainToolbar *const toolbar = MainToolbar();
    if (toolbar && toolbar->PanelMode() != cITSMainToolbar::kNoMode) toolbar->SetPanelMode(cITSMainToolbar::kNoMode, true);
}

// Puts the window that shows the scene into the main window.
void AddSceneWindow(cIGZWin *window, cIGZWin *scene)
{
    scene->SetID(kSceneWindow);
    window->InsertChild(View(scene));
    UpdateWinGenLayout(window);
    window->MoveToEnd();
    window->SetFlag(cGZWin::kFlagRaisable, 0);
}

// To the front or to the back of its siblings, which only a raisable window goes.
void Raise(cIGZWin *window)
{
    window->SetFlag(cGZWin::kFlagRaisable, 1);
    window->BringToFront();
    window->SetFlag(cGZWin::kFlagRaisable, 0);
}
void Lower(cIGZWin *window)
{
    window->SetFlag(cGZWin::kFlagRaisable, 1);
    window->MoveToEnd();
    window->SetFlag(cGZWin::kFlagRaisable, 0);
}

void AddToFamilyFunds(int32_t amount)
{
    cITSGlobals *const globals = TSGlobals();
    if (!globals) return;
    if (auto *const simulator = static_cast<cITSSimulator *>(globals->GetSimulator()))
        simulator->SetActiveFamilyFunds(simulator->GetFamilyFunds() + amount);
}

cITSUIOptionDialogs *OptionDialogs()
{
    cITSUIServiceManager *const services = GetUIServiceManager();
    return services ? static_cast<cITSUIOptionDialogs *>(services->GetService2()) : nullptr;
}

// The tool that places neighbourhood objects, on the left button and on the Control key. False outside a neighbourhood.
bool PlaceNeighborhoodObjects()
{
    constexpr uint32_t kPlaceObjectTool = 0x8c6582d2; // cTSUserToolPlopNeighborhoodObject
    constexpr uint32_t kButtonView = 0x10001, kControlView = 0x10002;
    using Handler = cITSUserToolHandler;

    cITSGlobals *const globals = TSGlobals();
    if (!globals) return false;
    auto *const controller = As<cITSGameStateController>(globals->GetGameStateController());
    if (!controller || controller->GetModeId() != cTSGameStateController::kModeNeighborhood) return false;
    cITSMainToolbar *const toolbar = MainToolbar();
    if (!toolbar) return false;
    Handler *const tools = toolbar->GetToolHandler();
    if (!tools) return false;

    tools->UnregisterTool(0, 0);
    tools->UnregisterTool(Handler::kLeftButtonKey, 0);
    const cRZAutoRefCount<cRZVariant> object(new cRZVariant);
    object->SetValUint32(0);
    tools->RegisterTool(0, kPlaceObjectTool, object.Get(), kButtonView);
    tools->SetToolView(0, Handler::kControlKey, kControlView);
    tools->SetToolView(0, Handler::kLeftButtonKey, kButtonView);
    tools->SetToolView(0, Handler::kControlKey | Handler::kLeftButtonKey, kControlView);
    return true;
}

} // namespace

// ---- life cycle ----

// 0x6144be
cITSWinProcMain *__cdecl cTSWinProcMain::Create() { return new cTSWinProcMain; }

// 0x613856
cTSWinProcMain::cTSWinProcMain() {}

// 0x6138af
cTSWinProcMain::~cTSWinProcMain() noexcept {}

// 0x614d81
bool cTSWinProcMain::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != 1 && riid != cIGZWinProc::kIid) return false; // 1: cIGZUnknown
    *ppv = static_cast<cIGZWinProc *>(this);
    AddRef();
    return true;
}

// 0x23d140 (folded)
uint32_t cTSWinProcMain::Release()
{
    if (mRefCount > 1) return --mRefCount;
    delete this;
    return 0;
}

// ---- the window's messages ----

// 0x613c55
bool cTSWinProcMain::DoWinProcMessage(ifaces::cIGZWin *sender, WindowMessage *message)
{
    if (!sender) return false;
    cIGZWin *const window = As<cIGZWin>(sender);
    switch (message->id) {
    case WindowMessage::kCommand:
        return OnCommand(message->param1);
    case kUnhandledKey: {
        const bool isKey = message->param2 == WindowMessage::kKeyDown || message->param2 == WindowMessage::kKeyUp;
        if (mCover || !mHasScreen || mIsInTransition || !isKey || !mAccelerators) return false;
        return mAccelerators->TranslateWindowMessage(reinterpret_cast<const WindowMessage *>(message->param3));
    }
    case cGZWinGen::kActivateMessage:
        return OnActivated(window, message);
    case cGZWinGen::kTeardownMessage:
        return OnTeardown(window, message);
    case cGZWinGen::kLayoutMessage:
        return message->param1 == 0 || OnLayout(window, reinterpret_cast<const int32_t *>(message->param1));
    case cGZWinGen::kAttachedMessage:
        return OnAttached(window, message);
    case cGZWinGen::kDetachedMessage:
        return OnDetached(window, message);
    case cGZWinGen::kPaintedMessage:
        if (mShowsWaitCursor) {
            CursorManagerOf(window)->PopAutoCursor();
            mShowsWaitCursor = false;
        }
        return true;
    case cGZWinGen::kPaintMessage:
    case cGZWinGen::kPaintFinishedMessage:
        return true;
    default:
        return false;
    }
}

// 0x614db9 (the graphic system through 0x20dc22, an instance of QueryServiceInto)
bool cTSWinProcMain::OnAttached(cIGZWin *window, const WindowMessage *)
{
    window->SetFlag(cGZWin::kFlagRaisable, 0);
    SetWinGenFlag(window, cIGZWinGen::kFlagMoveable, false);
    SetWinGenFlag(window, cIGZWinGen::kFlagSizeable, false);
    SetWinGenFlag(window, cIGZWinGen::kFlagNoTitleBar, true);
    SetWinGenFlag(window, cIGZWinGen::kFlagDefaultKeys, false);
    SetWinGenGutters(window, 0, 0);

    cRZAutoRefCount<cIGZUnknown> graphicSystem;
    QueryServiceInto<kGraphicSystemService, kGraphicSystemFace>(graphicSystem.AsPPVoid());
    if (graphicSystem) mGraphicSystem = graphicSystem;

    if (cITSUIServiceManager *const services = GetUIServiceManager())
        mAccelerators = static_cast<cITSUIAcceleratorManager *>(services->GetService6());
    if (mAccelerators) {
        mAccelerators->AddNotifications(this, kMessageTypes, std::size(kMessageTypes));
        if (TSGlobals()->TestingCheatsEnabled() && LoadAcceleratorResource(kCheatKeysResource, mCheatKeys.AsPPVoid()))
            mAccelerators->AddAccelerator(mCheatKeys.Get(), false);
        if (LoadAcceleratorResource(kKeysResource, mKeys.AsPPVoid())) mAccelerators->AddAccelerator(mKeys.Get(), true);
    }
    window->GetWinMgr()->SetFocus(window);
    return true;
}

// 0x614f15
// ORIGINAL-BUG: without the cheats' keys the others stay with the accelerator manager.
bool cTSWinProcMain::OnDetached(cIGZWin *, const WindowMessage *)
{
    if (!mAccelerators) return true;
    if (mCheatKeys) {
        mAccelerators->RemoveAccelerator(mKeys.Get());
        mAccelerators->RemoveAccelerator(mCheatKeys.Get());
        mCheatKeys = nullptr;
    }
    mAccelerators->RemoveNotifications(this, kMessageTypes, std::size(kMessageTypes));
    mAccelerators = nullptr;
    return true;
}

// 0x614f6e: what is shown fills the window. That takes a moment, so the wait cursor is up until the window is painted.
bool cTSWinProcMain::OnLayout(cIGZWin *window, const int32_t *area)
{
    CursorManagerOf(window)->PushAutoCursor(cRZCursorManager::kWait);
    mShowsWaitCursor = true;
    for (const uint32_t id : kLaidOutWindows) {
        if (cIGZWin *const child = As<cIGZWin>(window->GetChildWindowFromID(id))) child->SetAreaRect(area);
    }
    return true;
}

// 0x614fc7
bool cTSWinProcMain::OnActivated(cIGZWin *, const WindowMessage *) { return static_cast<bool>(mGraphicSystem); }

// 0x614fd1
bool cTSWinProcMain::OnTeardown(cIGZWin *window, const WindowMessage *)
{
    mGraphicSystem = nullptr;
    SetWinGenAttachment(window, kUnidentifiedAttachment, nullptr);
    return true;
}

// ---- the game's messages ----

// 0x61396b
bool cTSWinProcMain::DoMessage(void *object)
{
    auto *const message = static_cast<cIGZMessage2Standard *>(object);
    const nhood_ui::WindowManagerRef windows;
    cIGZWin *const window = As<cIGZWin>(windows->GetMainWindow());
    switch (message->GetType()) {
    // The game is there.
    case gsc::kNotifyEnteringChooser:
        ShowNeighborhoodChooser(window, message->HasData1() && message->GetData1() == 1);
        return true;
    case gsc::kNotifyNeighborhoodEntered:
        ShowNeighborhood(window, false);
        return true;
    case gsc::kNotifyNeighborhoodInTransition:
        ShowNeighborhood(window, true);
        return true;
    case gsc::kNotifyLotEntered:
        ShowLot(window, message->HasData2() && message->GetData2() == 1);
        return true;
    case gsc::kNotifyCasEntered:
        ShowCreateASim(window);
        return true;
    case gsc::kNotifyQuitting:
        ShowBlackScreen(window);
        return true;

    // It is on its way.
    case kMsgLoadingScreenWanted:
        ShowTransitionScreen(window, cTSWinProcGameLoad::kClassId, kLoadingWindow, Transition::kStartup);
        return true;
    case gsc::kNotifyToLot:
        ShowTransitionScreen(window, kLotIntroProcClass, kLotTransitionWindow, Transition::kToLot);
        return true;
    case gsc::kNotifyToCas:
        ShowTransitionScreen(window, kLotIntroProcClass, kLotTransitionWindow, Transition::kToCas);
        return true;
    case kMsgLeavingCas:
        ShowTransitionScreen(window, kLotIntroProcClass, kLotTransitionWindow, Transition::kFromCas);
        return true;
    case gsc::kNotifyToChooser:
        ShowTransitionScreen(window, kLotIntroProcClass, kLotTransitionWindow, Transition::kToChooser);
        return true;
    case gsc::kNotifyToNeighborhood:
        ShowTransitionScreen(window, kLotIntroProcClass, kNeighborhoodTransitionWindow, Transition::kToNeighborhood);
        return true;
    case gsc::kNotifyMakingNeighborhood:
        ShowTransitionScreen(window, kLotIntroProcClass, kNeighborhoodTransitionWindow, Transition::kMakingNeighborhood);
        return true;
    case kMsgTransitionOver:
        mIsInTransition = false;
        return true;

    case kMsgCoverScreen:
        CoverScreen(message->GetData1() != 0);
        return true;
    default:
        return OnCommand(message->GetType());
    }
}

// Part of 0x61396b.
__forceinline void cTSWinProcMain::CoverScreen(bool on)
{
    const nhood_ui::WindowManagerRef windows;
    cIGZWin *const window = As<cIGZWin>(windows->GetMainWindow());
    cIGZCursorManager *const cursors = CursorManagerOf(window);
    if (!on) {
        if (!mCover) return;
        window->DestroyWindow(View(mCover.Get()));
        mCover = nullptr;
        cursors->SetCurrentCursorById(cRZCursorManager::kArrow);
        return;
    }
    if (mCover || !CreateObject(kGenericWindowClass, cIGZWin::kIid, mCover)) return;
    cIGZCursor *const waitCursor = cursors->GetCursor(cRZCursorManager::kWait);
    mCover->SetArea(0, 0, window->GetWidth(), window->GetHeight());
    window->InsertChild(View(mCover.Get()));
    Raise(mCover.Get());
    mCover->SetCursor(waitCursor, true);
    cursors->SetCurrentCursorById(cRZCursorManager::kWait);
}

// 0x6145fe (the consoles through 0x61380c and 0x613831, instances of QueryServiceInto)
bool cTSWinProcMain::OnCommand(uint32_t command)
{
    switch (command) {
    case kToggleWindowCaption:
        nGZGraphic4::ToggleWindowCaption();
        return true;
    case kCommandActivateEdith:
        gsc::Send(gsc::NewMessage(kMsgActivateEdith));
        return true;
    case kCommandToggleQuadtree:
        gsc::Send(gsc::NewMessage(kMsgToggleQuadtree));
        return true;
    case kShowGraphicsOptions:
        if (cITSUIOptionDialogs *const dialogs = OptionDialogs()) dialogs->ShowGraphicsOptions();
        return true;
    case kUnidentifiedCommandEca168dc:
        if (cITSUIOptionDialogs *const dialogs = OptionDialogs()) dialogs->ShowUITool();
        return true;
    case kToggleCheatConsole: {
        using Console = appdebugger::cITSWinCheatConsole;
        cRZAutoRefCount<Console> console;
        QueryServiceInto<appdebugger::cTSWinCheatConsole::kServiceId, Console::kIid>(console.AsPPVoid());
        console->SetVisible(!console->IsVisible());
        return true;
    }
    case kToggleUnidentifiedConsole: {
        cRZAutoRefCount<cITSUnidentifiedConsole> console;
        QueryServiceInto<kUnidentifiedConsoleId, kUnidentifiedConsoleIid>(console.AsPPVoid());
        console->SetVisible(!console->IsVisible());
        return true;
    }
    case kAddFunds:
        AddToFamilyFunds(kFundsStep);
        return true;
    case kTakeFunds:
        AddToFamilyFunds(-kFundsStep);
        return true;
    case kToggleDebugDisplay:
        if (cIGZRealtimeDebugDisplay *const display = GetCachedRealtimeDebugDisplay()) {
            if (display->IsVisible())
                display->Hide();
            else
                display->Show();
        }
        return true;
    case kPlaceNeighborhoodObjects:
        return PlaceNeighborhoodObjects();
    default:
        return false;
    }
}

// ---- what the window shows ----

// 0x61453c
void __stdcall cTSWinProcMain::ClearScreen(cIGZWin *window)
{
    const gsc::MessageRef message = gsc::NewMessage(cTSUINotificationService::kMsgClearA);
    gsc::Send(message);
    cITSMainToolbar *const toolbar = MainToolbar();
    toolbar->SetControlPanel(nullptr);
    toolbar->SetController(nullptr);
    for (const uint32_t id : kClearedWindows) {
        if (ifaces::cIGZWin *const child = window->GetChildWindowFromID(id)) window->DestroyWindow(child);
    }
}

// 0x614187
void cTSWinProcMain::ShowNeighborhoodChooser(cIGZWin *window, bool openLearn)
{
    mHasScreen = true;
    mIsInTransition = false;
    ClearScreen(window);

    const cRZAutoRefCount<cITSWinProcNeighborhoodMainMenu> chooser(new cTSWinProcNeighborhoodMainMenu);
    if (cRZAutoRefCount<cIGZWin> background; CreateObject(cIGZWinFlatRect::kClassID, cIGZWin::kIid, background)) {
        background->SetArea(0, 0, window->GetWidth(), window->GetHeight());
        background->SetBackgroundColorValue(kChooserBackground);
        background->SetID(kChooserWindow);
        window->InsertChild(View(background.Get()));

        constexpr uint32_t kAnyCategory = 0;
        cRZAutoRefCount<cIGZScriptableControlSet> controls;
        if (chooser->Init(controls.AsOut(), nhood_ui::kMainNeighborhood, kAnyCategory)) {
            cIGZWin *const menu = As<cIGZWin>(controls->GetWindowAt(0));
            controls->SetOwnsWindows(false);
            background->InsertChild(View(menu));
            menu->BringToFront();
            chooser->Show(false, openLearn);
        }
    }

    // The loading screen fades out over it.
    if (cIGZWin *const loading = As<cIGZWin>(window->GetChildWindowFromID(kLoadingWindow))) Raise(loading);
    ShowStartNotices();
}

// 0x613f76
void cTSWinProcMain::ShowNeighborhood(cIGZWin *window, bool isInTransition)
{
    mHasScreen = true;
    ClearScreen(window);

    cRZAutoRefCount<cIGZWinProc> proc;
    if (!CreateObject(kNeighborhoodProcClass, cIGZWinProc::kIid, proc)) return;
    cRZAutoRefCount<cIGZScriptableControlSet> controls;
    if (!LoadUIScript(isInTransition ? kNeighborhoodInTransitionScript : kNeighborhoodScript, window, proc.Get(),
                      controls.AsOut(), true))
        return;
    controls->SetOwnsWindows(false);
    cIGZWin *const neighborhood = As<cIGZWin>(controls->GetWindowAt(0));
    neighborhood->SetArea(0, 0, window->GetWidth(), window->GetHeight());
    window->InsertChild(View(neighborhood));
    window->MoveToEnd();
    window->SetFlag(cGZWin::kFlagRaisable, 0);
    neighborhood->SetID(kNeighborhoodWindow);
}

// 0x613e64
void cTSWinProcMain::ShowLot(cIGZWin *window, bool startPaused)
{
    constexpr int16_t kNormalSpeed = 2;

    mHasScreen = true;
    ClearScreen(window);
    auto *const simulator = static_cast<cITSSimulator *>(GetCachedSimulator());
    if (startPaused)
        simulator->Pause(true);
    else
        simulator->SetGameSpeed(kNormalSpeed, true);

    cRZAutoRefCount<cIGZWin> scene;
    CreateProcWithWindow(kSceneProcClass, cIGZWin::kIid, scene.AsPPVoid());
    if (!scene) return;
    AddSceneWindow(window, scene.Get());
    gsc::Send(gsc::NewMessage(kMsgLotShown));
}

// 0x613d82
void cTSWinProcMain::ShowCreateASim(cIGZWin *window)
{
    mHasScreen = true;
    cITSMainToolbar *const toolbar = MainToolbar();
    if (!toolbar) return;
    ClearScreen(window);
    toolbar->SetPanelMode(cITSMainToolbar::kCASMode, true);
    cRZAutoRefCount<cIGZWin> scene;
    CreateProcWithWindow(kSceneProcClass, cIGZWin::kIid, scene.AsPPVoid());
    toolbar->UnregisterCameraTools();
    if (!scene) return;
    AddSceneWindow(window, scene.Get());
    Lower(scene.Get());
}

// 0x614096
void cTSWinProcMain::ShowBlackScreen(cIGZWin *window)
{
    mHasScreen = true;
    ClearScreen(window);
    cIGZWin *const mainWindow = As<cIGZWin>(static_cast<ifaces::cIGZWinMgr *>(GetCachedWinMgr())->GetMainWindow());
    if (!mainWindow) return;
    cRZAutoRefCount<cIGZWinFlatRect> black;
    CreateObject(cIGZWinFlatRect::kClassID, cIGZWinFlatRect::kIID, black);
    if (black) {
        mainWindow->InsertChild(View(black->GetWindow()));
        black->GetWindow()->SetSize(mainWindow->GetWidth(), mainWindow->GetHeight());
        black->SetBackgroundColor(0, 0, 0);
    }
    LeavePanelMode();
}

// 0x614373
void cTSWinProcMain::ShowTransitionScreen(cIGZWin *window, uint32_t procClass, uint32_t windowId, uint32_t transition)
{
    mHasScreen = true;
    mIsInTransition = true;
    if (windowId != kLoadingWindow) ClearScreen(window); // nothing was up before the loading screen
    LeavePanelMode();
    UpdateScriptScreenSize();

    cRZAutoRefCount<cIGZWinProc> proc;
    if (CreateObject(procClass, cIGZWinProc::kIid, proc)) {
        cRZAutoRefCount<cITSWinProcTransitionScreen> screen;
        if (proc->QueryInterface(cITSWinProcTransitionScreen::kIid, screen.AsPPVoid())) {
            screen->SetTransition(transition);
            screen->UnidentifiedSlot4(kUnidentifiedTransitionValue);
        }
    }
    cRZAutoRefCount<cIGZWin> screenWindow;
    AttachProcToNewWindow(proc.Get(), cIGZWin::kIid, screenWindow.AsPPVoid());
    if (!screenWindow) return;
    screenWindow->SetID(windowId);
    window->InsertChild(View(screenWindow.Get()));
    UpdateWinGenLayout(window);
    window->BringToFront();
    window->SetFlag(cGZWin::kFlagRaisable, 0);
}

// ---- the chooser's notices ----

// 0x6149d7
void cTSWinProcMain::ShowStartNotices()
{
    if (!ts2_rva_101e234) return;
    ts2_rva_101e234 = false;
    if (RZFramework()->CommandLine()->IsSwitchPresent(cRZString("autoTimeoutDialogs"))) return;

    // The original uses the settings service without asking whether it is there.
    bool showsCustomContent = false;
    ReadBoolSetting("displayCustomObjectInfo", &showsCustomContent);
    if (showsCustomContent) {
        const cRZAutoRefCount<cTSWinProcCustomObjectDialog> dialog(new cTSWinProcCustomObjectDialog);
        dialog->LoadDialog();
        dialog->ShowModal(false);
    }
    WarnAboutMissingPacks();
}

// 0x614b22
void cTSWinProcMain::WarnAboutMissingPacks()
{
    const uint32_t installed = appinit::GetOptionMask();
    if ((installed & kAllPacks) == kAllPacks) return;
    const uint32_t missing = GetNeededPacks() & ~installed;
    for (uint32_t pack = kFirstPack; pack < kPackCount; ++pack) {
        if ((missing & BitMask(pack)) == 0) continue;
        const nhood_ui::TableText text(kMissingPackTable, kMissingPackTexts[pack], kMissingPackGroup);
        if (!ConfirmMissingPack(text.AsInterface())) return;
    }
}

// 0x614501
uint32_t __cdecl cTSWinProcMain::GetNeededPacks()
{
    uint32_t packs = 0;
    auto *const neighborhoods = As<cITSNeighborhoodManager>(TSGlobals()->GetNeighborhoodManager());
    for (void *info = neighborhoods->First(); info; info = neighborhoods->Next())
        packs |= BitMask(static_cast<cITSNeighborhoodInfo *>(info)->GetCategory());
    return packs;
}

// 0x614be8
bool __stdcall cTSWinProcMain::ConfirmMissingPack(const cIGZString *text)
{
    const nhood_ui::TableText quit(kQuitTable, kButtonEntry);
    const nhood_ui::TableText goOn(kGoOnTable, kButtonEntry);
    cRZAutoRefCount<cITSWinPictureDialog> dialog;
    if (!CreateObject(cITSWinPictureDialog::kIID, cITSWinPictureDialog::kIID, dialog)) return true;

    cITSMainToolbar *const toolbar = MainToolbar();
    dialog->SetTitle(toolbar->GetGameTitle());
    dialog->SetMessage(text);
    dialog->AddButton(goOn.AsInterface(), kGoOn);
    dialog->AddButton(quit.AsInterface(), kQuit);
    const uint32_t answer = toolbar->RunPaused(dialog->GetWindow(), true, 0);
    dialog->GetWindow()->Teardown();
    if (answer != kQuit) return true;

    const gsc::MessageRef message = gsc::NewMessage(gsc::kMsgQuitRequest);
    message->SetData1(kQuitFlags);
    gsc::Post(message);
    return false;
}
