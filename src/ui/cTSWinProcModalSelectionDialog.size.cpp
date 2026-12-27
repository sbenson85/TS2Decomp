// cTSWinProcModalSelectionDialog (src/ui/cTSWinProcModalSelectionDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcModalSelectionDialog.h"

#include "gz/cIGZWinBtn.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "rz/MiscHelpersA.h"
#include "ui/NeighborhoodPreviewParts.h"
#include "ui/cGZWinGen.h"

#include <bit>

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcModalSelectionDialog_vftable=??_7cTSWinProcModalSelectionDialog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcModalSelectionDialog_face_vftable=??_7cTSWinProcModalSelectionDialog@@6BcITSWinProcModalSelectionDialog@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcModalSelectionDialog_Constructor=??0cTSWinProcModalSelectionDialog@@QAE@XZ")

namespace {

constexpr uint32_t kFadesWindowFlag = 0x20;        // cGZWin::kFlagFades: the window is shown and hidden by fading

} // namespace

cITSWinProcModalSelectionDialog *__cdecl cTSWinProcModalSelectionDialog::Create()
{
    return new cTSWinProcModalSelectionDialog;
}

cTSWinProcModalSelectionDialog::cTSWinProcModalSelectionDialog() {}

bool cTSWinProcModalSelectionDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcModalSelectionDialog::kIid) return cRZWinProc4::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcModalSelectionDialog *>(this);
    AddRef();
    return true;
}

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSWinProcModalSelectionDialog::LoadWindow(uint32_t scriptId, cIGZScriptableControlSet **controls)
{
    return controls && nhood_preview::LoadDialogWindow(scriptId, this, controls);
}

bool cTSWinProcModalSelectionDialog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = window;
    if (mWindow) mWindow->SetFlag(kFadesWindowFlag, 1);
    return true;
}

bool cTSWinProcModalSelectionDialog::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mWindow = nullptr;
    return true;
}

void cTSWinProcModalSelectionDialog::MoveWindow(const cGZPoint *position, uint32_t anchor)
{
    if (!mWindow) return;
    const int32_t width = mWindow->GetWidth();
    const int32_t height = mWindow->GetHeight();
    int32_t left = position->x;
    int32_t top = position->y;
    switch (anchor) {
    case kTop: case kBottom: left -= width / 2; break;
    case kTopRight: case kRight: case kBottomRight: left -= width; break;
    default: break;
    }
    switch (anchor) {
    case kLeft: case kRight: top -= height / 2; break;
    case kBottomLeft: case kBottom: case kBottomRight: top -= height; break;
    default: break;
    }
    mWindow->MoveTo(left, top);
    mWindow->BringToFront();
}

void cTSWinProcModalSelectionDialog::ShowSelection(uint32_t selected, uint32_t count)
{
    if (!mWindow) return;
    for (uint32_t id = 1; id <= count; ++id) {
        cRZAutoRefCount<cIGZWinBtn> button;
        if (!mWindow->GetChildInterface(id, cIGZWinBtn::kIID, button.AsPPVoid())) continue;
        button->SetStyle(cIGZWinBtn::kStyleOn, id == selected);
        As<ifaces::cIGZWin>(button->GetWindow())->Invalidate();
    }
}

void cTSWinProcModalSelectionDialog::HideWindow()
{
    if (mWindow) mWindow->Hide();
}

uint32_t cTSWinProcModalSelectionDialog::Choose(uint32_t selected, uint32_t count, const cGZPoint *position,
                                                uint32_t anchor)
{
    if (!mWindow || mBusy) return kNothingChosen;
    mBusy = true;
    ShowSelection(selected, count);
    MoveWindow(position, anchor);
    const nhood_preview::WindowManagerRef manager;
    if (!manager) return kNothingChosen; // ORIGINAL-BUG: 0x6321ec leaves the dialog busy, so it never opens again
    const uint32_t chosen = manager->DoModal(mWindow);
    mBusy = false;
    HideWindow();
    return chosen;
}

// ---- the player's side -----------------------------------------------------------------------------------------------

bool cTSWinProcModalSelectionDialog::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id != cGZWinGen::kHitTestMessage) return cRZWinProc4::DoWinProcMessage(window, message);
    if (auto *const isHit = std::bit_cast<bool *>(message->param2); isHit && window->IsVisible()) *isHit = true;
    return true;
}

bool cTSWinProcModalSelectionDialog::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    return message->param1 == nhood_preview::kCommandButtonClick && OnButtonClick(window, message);
}

bool cTSWinProcModalSelectionDialog::OnButtonClick(ifaces::cIGZWin *, WindowMessage *message)
{
    if (mWindow) ServiceCallWithHeld(mWindow, static_cast<uint32_t>(message->param2));
    return false;
}

bool cTSWinProcModalSelectionDialog::OnMouseDown(ifaces::cIGZWin *window, int32_t x, int32_t y, uint32_t)
{
    if (!window || !mWindow) return true;
    const bool inside = x >= 0 && x <= window->GetWidth() && y >= 0 && y <= window->GetHeight();
    if (!inside) ServiceCallWithHeld(mWindow, kNothingChosen);
    return true;
}

bool cTSWinProcModalSelectionDialog::OnMouseDownR(ifaces::cIGZWin *window, int32_t x, int32_t y, uint32_t keys)
{
    return cTSWinProcModalSelectionDialog::OnMouseDown(window, x, y, keys);
}
