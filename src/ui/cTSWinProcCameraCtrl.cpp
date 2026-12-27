// The buttons that turn and zoom a view of a Sim (src/ui/cTSWinProcCameraCtrl.h).
#include "ui/cTSWinProcCameraCtrl.h"

#include "game/vtable.h"
#include "gz/cIGZWin.h"
#include "ifaces/cIGZWin.h"
#include "ui/cIGZWinGen.h"
#include "ui/cTSUIPropertyTable.h"

#include <algorithm>

#pragma comment(linker, "/alternatename:_cTSWinProcCameraCtrl_Constructor=??0cTSWinProcCameraCtrl@@QAE@PAVcIGZWinGen@@@Z")
#pragma comment(linker, "/alternatename:_cTSWinProcCameraCtrl_Destructor=??1cTSWinProcCameraCtrl@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCameraCtrl_vftable=??_7cTSWinProcCameraCtrl@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCameraCtrl_face_vftable=??_7cTSWinProcCameraCtrl@@6BcITSWinProcCameraCtrl@@@")

namespace {

// The number the script gives for `key`, if it has one.
void LoadNumber(const cTSUIPropertyTable &properties, const char *key, float &value)
{
    if (properties.Has(key)) value = properties.GetFloat(key);
}

} // namespace

cTSWinProcCameraCtrl::cTSWinProcCameraCtrl(cIGZWinGen *window)
{
    if (window) AttachTo(window);
}

cTSWinProcCameraCtrl::~cTSWinProcCameraCtrl() noexcept {}

bool cTSWinProcCameraCtrl::AttachTo(cIGZWinGen *window)
{
    if (!window) return false;
    window->SetWinProc(static_cast<cIGZWinProc *>(this));
    return true;
}

bool __fastcall cTSWinProcCameraCtrlAdapters::AttachTo(cTSWinProcCameraCtrl *self, void *, cIGZWinGen *window)
{
    return self->AttachTo(window);
}

bool cTSWinProcCameraCtrl::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcCameraCtrl::kIid) return cRZWinProc4::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcCameraCtrl *>(this);
    AddRef();
    return true;
}

bool cTSWinProcCameraCtrl::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cRZWinProc4::OnGenMessage5(window, message)) return false;
    mWindow = window;
    cTSUIPropertyTable properties;
    properties.LoadFromChild(As<cIGZWin>(mWindow.Get()), kPropertyHost);
    LoadNumber(properties, "kUpAxisRotationSpeed", mUpAxisRotationSpeed);
    LoadNumber(properties, "kZoomSpeed", mZoomStep);
    LoadNumber(properties, "kZoomMin", mZoomMin);
    LoadNumber(properties, "kZoomMax", mZoomMax);
    LoadNumber(properties, "kVerticalOffset", mVerticalOffset);
    return true;
}

bool cTSWinProcCameraCtrl::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mWindow = nullptr;
    return cRZWinProc4::OnGenMessage6(window, message);
}

bool cTSWinProcCameraCtrl::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param1 != kCommandButtonHeld) return cRZWinProc4::OnCommand(window, message);
    const bool held = message->param3 != 0;
    switch (static_cast<uint32_t>(message->param2)) {
    case kTurnLeft: mTurnSpeed = held ? mUpAxisRotationSpeed : 0.0f; return true;
    case kTurnRight: mTurnSpeed = held ? -mUpAxisRotationSpeed : 0.0f; return true;
    case kZoomOut: mZoomSpeed = held ? -mZoomStep : 0.0f; return true;
    case kZoomIn: mZoomSpeed = held ? mZoomStep : 0.0f; return true;
    default: return cRZWinProc4::OnCommand(window, message);
    }
}

float cTSWinProcCameraCtrl::GetZoom(bool advance)
{
    if (advance && mZoomSpeed != 0.0f) mZoom = std::min(std::max(mZoom + mZoomSpeed, mZoomMin), mZoomMax);
    return mZoom;
}
