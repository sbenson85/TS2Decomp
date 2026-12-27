// A dialog's view of a Sim and the buttons that turn and zoom it (src/ui/cTSUISimViewCtrl.h).
#include "ui/cTSUISimViewCtrl.h"

#include "gz/cGZWinProcMgr.h"
#include "ifaces/cIGZWin.h"
#include "ui/cIGZWinGen.h"

#pragma comment(linker, "/alternatename:_cTSUISimViewCtrl_Constructor=??0cTSUISimViewCtrl@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSUISimViewCtrl_Destructor=??1cTSUISimViewCtrl@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSUISimViewCtrl_vftable=??_7cTSUISimViewCtrl@@6B@")

namespace {

constexpr float kWholeBodyZoom = 1.0f; // from here on the view shows the whole Sim, and does not look up or down

} // namespace

cTSUISimViewCtrl::cTSUISimViewCtrl() {}

cTSUISimViewCtrl::~cTSUISimViewCtrl() {}

bool cTSUISimViewCtrl::Attach(ifaces::cIGZWin *window)
{
    if (!window->GetChildInterfaceRecursive(kSimView, cITSWinSimView::kIID, mSimView.AsPPVoid())) return false;
    mSimView->LoadProperties();
    cRZAutoRefCount<cIGZWinGen> buttons;
    if (window->GetChildInterfaceRecursive(kCameraButtons, cGZWinProcMgr::kWinIid, buttons.AsPPVoid()))
        mCameraCtrl = new cTSWinProcCameraCtrl(buttons.Get());
    return true;
}

void cTSUISimViewCtrl::Detach()
{
    mSimView = nullptr;
    mCameraCtrl = nullptr;
}

void cTSUISimViewCtrl::SetOutfit(cIGZUnknown *outfit, uint32_t category, uint32_t outfitFlags, bool rotateHalfPi)
{
    if (mSimView) mSimView->SetOutfit(outfit, category, outfitFlags, rotateHalfPi);
}

void cTSUISimViewCtrl::ApplySpeciesSettings()
{
    if (mSimView) mSimView->ApplySpeciesSettings();
}

void cTSUISimViewCtrl::Update()
{
    if (!mSimView || !mCameraCtrl) return;
    const float turn = mCameraCtrl->GetTurnSpeed();
    if (turn != 0.0f) mSimView->RotateYaw(turn);
    if (mCameraCtrl->GetZoomSpeed() != 0.0f) {
        const float zoom = mCameraCtrl->GetZoom(true);
        mSimView->SetCameraTilt(zoom, zoom >= kWholeBodyZoom ? 0.0f : mCameraCtrl->GetVerticalOffset(), true);
    }
}

bool __fastcall cTSUISimViewCtrlAdapters::Attach(Self *self, void *, ifaces::cIGZWin *window) { return self->Attach(window); }

void __fastcall cTSUISimViewCtrlAdapters::Detach(Self *self) { self->Detach(); }

void __fastcall cTSUISimViewCtrlAdapters::Update(Self *self) { self->Update(); }

void __fastcall cTSUISimViewCtrlAdapters::SetOutfit(Self *self, void *, cIGZUnknown *outfit, uint32_t category,
                                                    uint32_t outfitFlags, bool rotateHalfPi)
{
    self->SetOutfit(outfit, category, outfitFlags, rotateHalfPi);
}
