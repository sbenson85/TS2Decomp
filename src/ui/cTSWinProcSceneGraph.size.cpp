// The lot view (src/ui/cTSWinProcSceneGraph.h). Built /O1 as the game's.
#include "ui/cTSWinProcSceneGraph.h"

#include "app/ReportFinish.h" // cRZVersion
#include "game/vtable.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZRealtimeDebugDisplay.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cGZWin.h"
#include "gz/cGZWinDebugDisplay.h"
#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZWinText.h"
#include "gz/cRZCursor.h"
#include "misc/UtilitiesC.h"       // GetCachedServiceObjectD
#include "rz/ServiceGetters.h"     // GetCachedRealtimeDebugDisplay
#include "rz/Singleton_20ddfb.h"   // TSGlobals
#include "rz/StaticGetters.h"      // GZCOM
#include "rz/StaticGetters2.h"     // GetCachedSingletonB
#include "rz/cRZString.h"
#include "ts/cITSGlobals.h"
#include "ui/WinGenHelpers.h"
#include "ui/cITSWinProcCASSimChooser.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIPauseIndicator.h"
#include "ui/cTSWinSceneGraph.h"

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSceneGraph_vftable=??_7cTSWinProcSceneGraph@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSceneGraph_face_vftable=??_7cTSWinProcSceneGraph@@6BcITSWinProcSceneGraph@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSceneGraph_msgtarget_vftable=??_7cTSWinProcSceneGraph@@6BcIGZMessageTarget2@@@")

using Window = ifaces::cIGZWin;

namespace {

constexpr uint32_t kPanelClass = 0x37d5d3d7; // cTSWinProcUCP
constexpr uint32_t kPanelScript = 0x4905f85b;

constexpr int32_t kVersionMargin = 5; // between the version and the view's top and right sides

constexpr const char *kDebugFont = "Letter Gothic Std";
constexpr int32_t kDebugLeft = 4, kDebugTop = 4, kDebugSide = 4;

cITSMainToolbar *Toolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }

// Create-a-Sim has its own panel and chooser, and shows no version.
bool IsCreateASim(cITSMainToolbar *toolbar) { return toolbar->PanelMode() == cITSMainToolbar::kCASMode; }

// The live mode's column of Sims, which the toolbar keeps.
cITSWinProcSimChooser *SimChooser(cITSMainToolbar *toolbar)
{
    return static_cast<cITSWinProcSimChooser *>(toolbar->UnidentifiedD8());
}

cIGZCursorManager *CursorManager()
{
    return static_cast<cIGZCursorManager *>(static_cast<cIGZWinMgr *>(GetCachedServiceObjectD())->GetCursorManager());
}

// A new object of a class, for its face T, in place of what `object` held.
template <class T> bool MakeObject(uint32_t classId, cRZAutoRefCount<T> &object)
{
    return static_cast<uint8_t>(GZCOM()->GetClassObject(classId, T::kIid, object.AsPPVoid())) != 0;
}

} // namespace

// ---- life ------------------------------------------------------------------------------------------------------------

cTSWinProcSceneGraph::cTSWinProcSceneGraph() { mMessageIds.insert(kMsgDisplayModeChanged); }

cTSWinProcSceneGraph::~cTSWinProcSceneGraph() noexcept {}

cITSWinProcSceneGraph *__cdecl cTSWinProcSceneGraph::Create() { return new cTSWinProcSceneGraph; }

bool cTSWinProcSceneGraph::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcSceneGraph::kIid) return cRZWinProc4::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcSceneGraph *>(this);
    AddRef();
    return true;
}

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSWinProcSceneGraph::OnGenMessage5(Window *window, WindowMessage *)
{
    mWindow = window;
    if (!mWindow) return false;
    mMessageIds.AddNotifications(this, nullptr);

    mWindow->SetFlag(cGZWin::kFlagRaisable, 0);
    mWindow->SetBackgroundColor(0, 0, 0);
    auto *const generic = As<cIGZUnknown>(mWindow.Get());
    SetWinGenFlag(generic, cIGZWinGen::kFlagMoveable, false);
    SetWinGenFlag(generic, cIGZWinGen::kFlagSizeable, false);
    SetWinGenFlag(generic, cIGZWinGen::kFlagMinMaxVisible, false);
    SetWinGenFlag(generic, cIGZWinGen::kFlagDefaultKeys, false);
    SetWinGenFlag(generic, cIGZWinGen::kFlagNoPaint, true);
    SetWinGenFlag(generic, cIGZWinGen::kFlagNoTitleBar, true);
    SetWinGenGutters(generic, 0, 0);

    MakeScene();
    MakeDebugDisplay();
    MakePanel();
    AttachSimChooser();
    ShowGameVersion();
    if (mScene) static_cast<cIGZWinMgr *>(mWindow->GetWinMgr())->SetFocus(mScene->AsIGZWin());
    if (cITSMainToolbar *const toolbar = Toolbar()) {
        if (cITSUIPauseIndicator *const paused = toolbar->GetPauseIndicator()) paused->Attach(As<cIGZWin>(mWindow.Get()));
    }
    return true;
}

bool cTSWinProcSceneGraph::OnGenMessage6(Window *, WindowMessage *)
{
    mMessageIds.RemoveNotifications(this, nullptr);
    if (cITSMainToolbar *const toolbar = Toolbar()) {
        if (cITSUIPauseIndicator *const paused = toolbar->GetPauseIndicator()) paused->Detach();
        if (cITSWinProcSimChooser *const chooser = SimChooser(toolbar)) chooser->Detach();
    }
    mWindow = nullptr;
    mPanel = nullptr;
    mControls = nullptr;
    mVersionText = nullptr;
    mScene = nullptr;
    return true;
}

bool cTSWinProcSceneGraph::OnGenMessage3(Window *, int32_t param1)
{
    if (!mWindow) return true;
    const auto *const area = reinterpret_cast<const cGZRect *>(param1);
    if (mPanel) {
        if (Window *const panel = mPanel->GetWindow()) panel->MoveTo(0, area->bottom - panel->GetHeight());
    }
    if (mScene) mScene->AsIGZWin()->SetAreaRect(&area->left);
    if (cITSMainToolbar *const toolbar = Toolbar()) {
        if (cITSUIPauseIndicator *const paused = toolbar->GetPauseIndicator()) paused->Layout(&area->left);
        if (cITSWinProcSimChooser *const chooser = SimChooser(toolbar)) chooser->Layout();
    }
    if (mVersionText) {
        cIGZWin *const version = mVersionText->GetWindow();
        version->MoveTo(area->right - area->left - version->GetWidth() - kVersionMargin, kVersionMargin);
    }
    return true;
}

// The window the scene is drawn in, which the toolbar's tools take their events from.
bool cTSWinProcSceneGraph::MakeScene()
{
    if (!mWindow) return false;
    if (!MakeObject(cTSWinSceneGraph::kClassId, mScene)) return false;
    cGZWin *const scene = mScene->AsIGZWin();
    scene->SetFlag(cGZWin::kFlagRaisable, 0);
    scene->SetFlag(cGZWin::kFlagVisible, 1);
    scene->SetBackgroundColor(0, 0, 0);
    if (!mWindow->InsertChild(scene)) return false;
    if (cITSMainToolbar *const toolbar = Toolbar()) toolbar->SetController(scene);
    return true;
}

bool cTSWinProcSceneGraph::MakeDebugDisplay()
{
    if (!mWindow) return false;
    cIGZRealtimeDebugDisplay *const service = GetCachedRealtimeDebugDisplay();
    if (!service) return false;
    auto *const main = static_cast<Window *>(mWindow->GetMainWindow());
    if (!main) return false;
    if (main->HasChildWithID(cGZWinDebugDisplay::kWindowId)) return true;

    auto *const display = new cGZWinDebugDisplay;
    display->SetArea(kDebugLeft, kDebugTop, kDebugLeft + kDebugSide, kDebugTop + kDebugSide); // it grows with its entries
    display->SetGraphWidth(main->GetWidth() - kDebugLeft);
    display->SetGrowsUp(false);
    display->SetFontName(cRZString(kDebugFont));
    if (!main->InsertChild(display)) return false; // ORIGINAL-BUG: 0x5bda73 never frees it then
    service->Hide();
    return true;
}

bool cTSWinProcSceneGraph::MakePanel()
{
    if (!mWindow) return false;
    cITSMainToolbar *const toolbar = Toolbar();
    if (!toolbar) return false;
    if (IsCreateASim(toolbar)) return true;
    if (!MakeObject(kPanelClass, mPanel)) return false;
    if (!LoadUIScript(kPanelScript, As<cIGZUnknown>(mWindow.Get()), mPanel->AsWinProc(), mControls.AsOut(), true)) return false;
    toolbar->SetControlPanel(mPanel->GetWindow());
    return mPanel->RefreshPanels();
}

bool cTSWinProcSceneGraph::AttachSimChooser()
{
    if (!mWindow) return false;
    cITSMainToolbar *const toolbar = Toolbar();
    if (!toolbar) return false;
    if (IsCreateASim(toolbar)) return true;
    cITSWinProcSimChooser *const chooser = SimChooser(toolbar);
    if (!chooser || !chooser->AttachTo(mWindow.Get())) return false;
    Window *const window = chooser->GetWindow();
    if (window && mPanel) {
        window->SetFlag(cGZWin::kFlagRaisable, 1);
        window->MoveNextTo(mPanel->GetWindow(), false);
        window->SetFlag(cGZWin::kFlagRaisable, 0);
    }
    return true;
}

bool cTSWinProcSceneGraph::ShowGameVersion()
{
    if (!mWindow) return false;
    cITSMainToolbar *const toolbar = Toolbar();
    if (toolbar && IsCreateASim(toolbar)) return true;
    if (!TSGlobals()->TestingCheatsEnabled()) return true;
    if (!mWindow->GetChildInterfaceRecursive(kVersionText, cIGZWinText::kIID, mVersionText.AsPPVoid())) return false;

    appbase::cRZVersion executable;
    cRZString number, caption;
    executable.GetFileVersion(&number);
    caption.Sprintf("v%s", number.ToChar());
    mVersionText->SetCaption(&caption);
    mVersionText->SizeToText(true, true);

    cIGZWin *const version = mVersionText->GetWindow();
    version->MoveTo(mWindow->GetWidth() - version->GetWidth() - kVersionMargin, kVersionMargin);
    version->SetVisible(1);
    return true;
}

// ---- messages --------------------------------------------------------------------------------------------------------

// The screen has another size: everything but the scene is made again for it.
bool cTSWinProcSceneGraph::DoMessage(void *message)
{
    auto *const unknown = static_cast<cIGZUnknown *>(message);
    cRZAutoRefCount<cIGZMessage2Standard> standard;
    if (!unknown || !unknown->QueryInterface(cIGZMessage2Standard::kIid, standard.AsPPVoid())) return false;
    if (standard->GetType() != kMsgDisplayModeChanged) return false;

    CursorManager()->PushAutoCursor(cRZCursorManager::kWait);
    mPanel = nullptr;
    mControls = nullptr;
    mVersionText = nullptr;
    MakePanel();
    AttachSimChooser();
    ShowGameVersion();
    OnGenMessage3(mWindow.Get(), reinterpret_cast<int32_t>(mWindow->GetAreaPtr()));
    CursorManager()->PopAutoCursor();
    return true;
}
