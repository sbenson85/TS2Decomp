// The neighbourhood view (src/ui/cTSWinProcNeighborhood.h). Built /O1 as the game's.
#include "ui/cTSWinProcNeighborhood.h"

#include "game/vtable.h"
#include "gz/CommandParser.h" // nGZCommandParser::cError
#include "gz/EvalFunctionTable.h"
#include "gz/ExpressionEvaluator.h"
#include "gz/cGZAny.h"
#include "gz/cGZRealtimeDebugDisplay.h"
#include "gz/cGZWin.h"
#include "gz/cGZWinDebugDisplay.h"
#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZWin.h"
#include "rz/ServiceGetters.h" // GetCachedRealtimeDebugDisplay
#include "rz/StaticGetters.h" // GZCOM
#include "rz/cRZWinProc4.h"
#include "ts/cTSSimSystem.h" // GetCachedWinMgr
#include "ui/NeighborhoodPanelParts.h"
#include "ui/WinGenHelpers.h"
#include "ui/cTSMainToolbarInternal.h"
#include "ui/cTSWinProcNeighborhoodUCP.h"
#include "ui/cTSWinSceneGraph.h"

#include <cstring>

#pragma comment(linker, "/alternatename:_cTSWinProcNeighborhood_Constructor=??0cTSWinProcNeighborhood@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcNeighborhood_Destructor=??1cTSWinProcNeighborhood@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNeighborhood_vftable=??_7cTSWinProcNeighborhood@@6BcIGZWinProc@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNeighborhood_msgtarget_vftable=??_7cTSWinProcNeighborhood@@6BcIGZMessageTarget2@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNeighborhood_refcount_vftable=??_7cTSWinProcNeighborhood@@6BcRZRefCount@@@")

using Window = ifaces::cIGZWin;

namespace {

constexpr uint32_t kMsgLotRemoved = 0xaf;       // a lot was removed; DoMessage (0x674ddf) does nothing with it

constexpr uint32_t kMsgFillColorChanged = 0xebd7920c; // void 2: the setting's value
constexpr const char *kFillColorSetting = "neighborhoodWindowFillColor";
constexpr const char *kDefaultFillColor = "(0.5, 0.5, 0.5)";

constexpr const char *kDebugFont = "Letter Gothic Std";
constexpr int32_t kDebugLeft = 4, kDebugTop = 0x3a, kDebugSide = 8;

Window *Child(Window *window, uint32_t id) { return static_cast<Window *>(window->GetChildWindowFromID(id)); }

// A colour's part, 0 to 1, as a byte: adding 1.5 * 2^15 leaves the number of 1/256ths in the low bits.
uint8_t ColorByte(float part)
{
    const float biased = part + 49152.0f;
    int32_t value;
    std::memcpy(&value, &biased, sizeof value);
    value -= 0x47400000;
    if (value < 0) return 0;
    return value > 0xff ? 0xff : static_cast<uint8_t>(value);
}

} // namespace

// ---- life ------------------------------------------------------------------------------------------------------------

cTSWinProcNeighborhood::cTSWinProcNeighborhood() { mMessageIds.insert(kMsgLotRemoved); }

cTSWinProcNeighborhood::~cTSWinProcNeighborhood() noexcept {}

cTSWinProcNeighborhood *__cdecl cTSWinProcNeighborhood::Create() { return new cTSWinProcNeighborhood; }

bool cTSWinProcNeighborhood::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid != 1 && riid != cIGZWinProc::kIid) return false;
    *ppv = static_cast<cIGZWinProc *>(this);
    AddRef();
    return true;
}

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSWinProcNeighborhood::DoWinProcMessage(Window *window, WindowMessage *message)
{
    switch (static_cast<uint32_t>(message->id)) {
    case cRZWinProc4::kGenMessage3: LayOut(window); return true; // it has another size
    case cRZWinProc4::kGenMessage5: OnAttached(window); return true;
    case cRZWinProc4::kGenMessage6: OnDetached(); return true;
    default: return false;
    }
}

void cTSWinProcNeighborhood::LayOut(Window *window)
{
    if (Window *const panel = Child(window, kPanelWindow)) panel->MoveTo(0, window->GetHeight() - panel->GetHeight());
    if (Window *const top = Child(window, kChooserWindow)) {
        auto *const main = As<Window>(static_cast<cIGZWinMgr *>(GetCachedWinMgr())->GetMainWindow());
        const uint32_t space = static_cast<uint32_t>(main->GetWidth() - top->GetWidth());
        top->MoveTo(static_cast<int32_t>(space / 2), 0);
    }
}

void cTSWinProcNeighborhood::OnAttached(Window *window)
{
    auto *const generic = As<cIGZUnknown>(window);
    SetWinGenFlag(generic, cIGZWinGen::kFlagMoveable, false);
    SetWinGenFlag(generic, cIGZWinGen::kFlagSizeable, false);
    SetWinGenFlag(generic, cIGZWinGen::kFlagMinMaxVisible, false);
    SetWinGenFlag(generic, cIGZWinGen::kFlagNoTitleBar, true);
    SetWinGenFlag(generic, cIGZWinGen::kFlagDefaultKeys, false);

    mNeighborhood = TSGlobals()->GetNeighborhood();
    {
        const toolbar::SettingsManager settings;
        const GZServiceString key(kFillColorSetting);
        gz::AnyString otherwise(kDefaultFillColor);
        settings->AddNotification(this, kMsgFillColorChanged, &key, &otherwise);
    }
    MakeScene(window);

    cRZAutoRefCount<cIGZWinGen> child;
    if (window->GetChildInterface(kPanelWindow, cIGZWinGen::kIID, child.AsPPVoid())) {
        mPanel = new cTSWinProcNeighborhoodUCP;
        nhood_panel::GiveWinProc(child.Get(), mPanel.Get());
    }
    if (window->GetChildInterface(kNameWindow, cIGZWinGen::kIID, child.AsPPVoid())) {
        mNameBar = new cTSWinProcNeighborhoodName;
        nhood_panel::GiveWinProc(child.Get(), mNameBar.Get());
    }
    mMessageIds.AddNotifications(this, nullptr);
}

// The window the scene is drawn in: as large as this one, behind its other children, and with the keyboard focus.
void cTSWinProcNeighborhood::MakeScene(Window *window)
{
    cRZAutoRefCount<cITSWinSceneGraph> scene;
    GZCOM()->GetClassObject(cTSWinSceneGraph::kClassId, cITSWinSceneGraph::kIid, scene.AsPPVoid());
    if (scene) {
        cGZWin *const sceneWindow = scene->AsIGZWin();
        sceneWindow->SetArea(0, 0, window->GetWidth(), window->GetHeight());
        window->InsertChild(sceneWindow);
        window->MoveChildToEnd(sceneWindow);
        sceneWindow->SetID(kSceneWindow);
        sceneWindow->SetFlag(cGZWin::kFlagRaisable, 0);
        sceneWindow->SetBackgroundColor(mRed, mGreen, mBlue);
        if (cITSMainToolbar *const toolbar = nhood_panel::Toolbar()) toolbar->SetController(sceneWindow);
    }
    ShowDebugDisplay(window);
    if (scene) static_cast<cIGZWinMgr *>(window->GetWinMgr())->SetFocus(scene->AsIGZWin());
}

bool cTSWinProcNeighborhood::ShowDebugDisplay(Window *window)
{
    cIGZRealtimeDebugDisplay *const service = GetCachedRealtimeDebugDisplay();
    if (service == nullptr) return true;
    auto *const main = static_cast<Window *>(window->GetMainWindow());
    if (main->GetChildWindowFromID(cGZWinDebugDisplay::kWindowId)) return true;
    cRZAutoRefCount<::cIGZWin> made;
    if (!static_cast<uint8_t>(GZCOM()->GetClassObject(cGZWinDebugDisplay::kClassId, ::cIGZWin::kIid, made.AsPPVoid())))
        return true;
    auto *const display = static_cast<cGZWinDebugDisplay *>(made.Get());
    display->SetArea(kDebugLeft, kDebugTop, kDebugLeft + kDebugSide, kDebugTop + kDebugSide); // it grows with its entries
    display->SetGraphWidth(main->GetWidth() - kDebugLeft);
    display->SetGrowsUp(false);
    display->SetFontName(cRZString(kDebugFont));
    main->InsertChild(display);
    service->Hide();
    return true;
}

void cTSWinProcNeighborhood::OnDetached()
{
    mMessageIds.RemoveNotifications(this, nullptr);
    mPanel = nullptr;
    mNameBar = nullptr;
    const toolbar::SettingsManager settings;
    const GZServiceString key(kFillColorSetting);
    settings->RemoveNotification(this, kMsgFillColorChanged, &key);
}

// ---- messages --------------------------------------------------------------------------------------------------------

bool cTSWinProcNeighborhood::DoMessage(void *message)
{
    auto *const unknown = static_cast<cIGZUnknown *>(message);
    cRZAutoRefCount<cIGZMessage2Standard> standard;
    if (unknown == nullptr || !unknown->QueryInterface(cIGZMessage2Standard::kIid, standard.AsPPVoid())) return false;
    if (standard->GetType() != kMsgFillColorChanged || !standard->HasData2()) return false;
    const auto *const value = static_cast<const gz::AnyString *>(standard->GetVoid2());
    if (value && value->mString) SetFillColor(value->mString->ToChar());
    return true;
}

// `text` is an expression with three or four parts, such as "(0.5, 0.5, 0.5)". Any other leaves the colour as it is.
void cTSWinProcNeighborhood::SetFillColor(const char *text)
{
    using namespace nGZCommandParser;
    try {
        EvalFunctionTable functions;
        Value color;
        ExpressionEvaluator::Of(&functions)->Evaluate(&color, text);
        if (color.type != 3 && color.type != 4) return;
        mRed = ColorByte(color.v[0]);
        mGreen = ColorByte(color.v[1]);
        mBlue = ColorByte(color.v[2]);
    } catch (const cError &) {
    }
}

// ---- The game's RVAs ------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcNeighborhoodAdapters;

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
bool __fastcall Adapters::DoMessage(cIGZMessageTarget2 *face, void *, void *message)
{
    return static_cast<Self *>(face)->Self::DoMessage(message);
}
