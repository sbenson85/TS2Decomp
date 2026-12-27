// cTSWinProcWallChooser (src/ui/cTSWinProcWallChooser.h). Built /O1 as the game's.
#include "ui/cTSWinProcWallChooser.h"

#include "game/vtable.h"
#include "gz/cGZWin.h"
#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZBuffer.h" // cGZRect
#include "misc/UtilitiesC.h" // ServiceQueryHolder
#include "misc/UtilitiesD.h" // FindChildAndSetEnabled
#include "rz/MiscHelpersA.h" // ServiceCallWithHeld
#include "rz/StaticGetters2.h"
#include "ts/UserTools.h" // RectContainsPointInclusive
#include "ui/cGZWinGen.h"
#include "ui/cTSMainToolbar.h"

#include <new>

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcWallChooser_vftable=??_7cTSWinProcWallChooser@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcWallChooser_face_vftable=??_7cTSWinProcWallChooser@@6BcITSWinProcWallChooser@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcWallChooser_Constructor=??0cTSWinProcWallChooser@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcWallChooser_Destructor=??1cTSWinProcWallChooser@@UAE@XZ")

using Window = ifaces::cIGZWin;

namespace {

constexpr uint32_t kCommandButtonClick = 0x287259f6; // param2 the button

constexpr uint32_t kFrame = 5; // the part of the window that is the menu: a click outside it closes the menu

// The button of a view (cITSMainToolbar::View, from 0) is one more than the view.
constexpr int32_t kViewCount = 4;

cITSMainToolbar *MainToolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }

} // namespace

cTSWinProcWallChooser::cTSWinProcWallChooser() {}

cTSWinProcWallChooser::~cTSWinProcWallChooser() noexcept {}

bool cTSWinProcWallChooser::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == cITSWinProcWallChooser::kIid) {
        *ppv = static_cast<cITSWinProcWallChooser *>(this);
        AddRef();
        return true;
    }
    return cRZWinProc4::QueryInterface(riid, ppv);
}

// Ends the modal loop of ChooseView.
void cTSWinProcWallChooser::Close(bool picked) { ServiceCallWithHeld(mWindow.Get(), picked); }

// ---- The window -----------------------------------------------------------------------------------------------------

// While the menu is open it is hit wherever the mouse is, and it closes once the mouse is off its frame.
bool cTSWinProcWallChooser::DoWinProcMessage(Window *window, WindowMessage *message)
{
    if (message->id != cGZWinGen::kHitTestMessage) return cRZWinProc4::DoWinProcMessage(window, message);

    auto *const hit = static_cast<uint8_t *>(message->object2);
    if (!hit || !window->IsVisible()) return true;
    *hit = 1;
    if (!mWindow) return true;
    if (auto *const frame = As<Window>(mWindow->GetChildWindowFromID(kFrame))) {
        const int32_t *const screen = frame->GetScreenAreaPtr();
        const cGZRect area = {screen[0], screen[1], screen[2], screen[3]};
        int32_t x = static_cast<int16_t>(message->param1 >> 16);
        int32_t y = static_cast<int16_t>(message->param1);
        window->AddOffset(&x, &y);
        if (!cTSUserToolPlaceLotHelpers::RectContainsPointInclusive(&area, x, y)) Close(false);
    }
    return true;
}

bool cTSWinProcWallChooser::OnGenMessage5(Window *window, WindowMessage *)
{
    mWindow = window;
    if (!mWindow) return false;
    mWindow->SetFlag(cGZWin::kFlagFades, true);
    mWindow->Hide();
    return true;
}

bool cTSWinProcWallChooser::OnGenMessage6(Window *, WindowMessage *)
{
    mWindow = nullptr;
    return true;
}

bool cTSWinProcWallChooser::OnCommand(Window *window, WindowMessage *message)
{
    return uint32_t(message->param1) == kCommandButtonClick && OnButtonClick(window, message);
}

bool cTSWinProcWallChooser::OnMouseDown(Window *, int32_t, int32_t, uint32_t)
{
    if (mWindow) Close(false);
    return false;
}

bool cTSWinProcWallChooser::OnMouseDownR(Window *, int32_t, int32_t, uint32_t)
{
    if (mWindow) Close(false);
    return false;
}

bool cTSWinProcWallChooser::OnButtonClick(Window *, WindowMessage *message)
{
    cITSMainToolbar *const toolbar = MainToolbar();
    const int32_t view = message->param2 - 1;
    if (!toolbar || view < 0 || view >= kViewCount) return false;
    toolbar->SetView(view);
    Close(true);
    return true;
}

// ---- cITSWinProcWallChooser -----------------------------------------------------------------------------------------

bool cTSWinProcWallChooser::ChooseView()
{
    if (!mWindow || mWindow->IsVisible()) return false;

    bool picked = false;
    ServiceQueryHolder windows;
    windows.QueryWithIdsA();
    if (auto *const manager = static_cast<cIGZWinMgr *>(windows.mObject)) {
        if (cITSMainToolbar *const toolbar = MainToolbar()) {
            for (const int32_t view : {3, 0, 2, 1})
                FindChildAndSetEnabled(mWindow.Get(), view + 1, toolbar->View() == view);
        }
        mWindow->SetVisible(true);
        picked = manager->DoModal(As<cIGZUnknown>(mWindow.Get())) != 0;
        mWindow->Hide();
    }
    windows.ReleaseObject();
    return picked;
}

// ---- The hooks' entry points ----------------------------------------------------------------------------------------

using Adapters = cTSWinProcWallChooserAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
bool __fastcall Adapters::DoWinProcMessage(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::DoWinProcMessage(window, message);
}
Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if (flags & 1) operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall Adapters::OnGenMessage5(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall Adapters::OnMouseDown(Self *self, void *, Window *window, int32_t x, int32_t y, uint32_t keys)
{
    return self->Self::OnMouseDown(window, x, y, keys);
}
bool __fastcall Adapters::OnButtonClick(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnButtonClick(window, message);
}
bool __fastcall Adapters::ChooseView(Face *face) { return static_cast<Self *>(face)->Self::ChooseView(); }
