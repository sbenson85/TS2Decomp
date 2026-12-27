// The camera tools' base and the hand (src/ts/cTSUserToolCamera.h). Built for size, as the original is.
#include "ts/cTSUserToolCamera.h"

#include "gz/cFloatEvents.h"
#include "gz/cGZWin.h"
#include "gz/cGZWinMgrW32.h"
#include "sg/SgSystemService.h"
#include "sg/cITSCameraControllerManager.h"
#include "sg/cITSSGSystem.h"
#include "sg/cTSCameraGenericController.h"
#include "sg/cTSCameraSmoothSims1Controller.h"
#include "ui/cTSWinSceneGraph.h"

namespace {

constexpr uint32_t kMouseMoved = 3;
constexpr uint32_t kCursorArrow = 1;
constexpr uint32_t kCursorHand = 0x2a;

} // namespace

// 0x682db7
cTSUserToolCameraBase::cTSUserToolCameraBase() : mDragging(false) {}

// 0x682e81
cTSUserToolCameraBase::~cTSUserToolCameraBase() noexcept = default;

// 0x68436b
bool cTSUserToolCameraBase::SetSceneGraphWin(cIGZUnknown *win)
{
    if (!cTSUserToolBase::SetSceneGraphWin(win)) return false;
    auto *const system = static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService());
    mCameras = static_cast<cITSCameraControllerManager *>(system->GetViewService());
    return true;
}

cIGZWin *cTSUserToolCameraBase::SceneWindow() const { return mSceneGraphWin->AsIGZWin(); }

cIGZWinMgr *cTSUserToolCameraBase::WindowManager() const { return As<cIGZWinMgr>(SceneWindow()->GetWinMgr()); }

void cTSUserToolCameraBase::CaptureInput() const { WindowManager()->SetCapture(As<cIGZUnknown>(SceneWindow())); }

void cTSUserToolCameraBase::ReleaseInput() const { WindowManager()->ReleaseCapture(As<cIGZUnknown>(SceneWindow())); }

void cTSUserToolCameraBase::SendToCamera(const nGZEvent::cEventAttribute &event, nGZEvent::cIEventHeader *data) const
{
    const cRZAutoRefCount<cITSCameraGenericController> active(mCameras->GetActiveController());
    cRZAutoRefCount<cITSCameraSmoothSims1Controller> camera;
    if (active->QueryInterface(cITSCameraSmoothSims1Controller::kIid, camera.AsPPVoid()))
        camera->OnQuery(event.mId, 0, data);
}

void cTSUserToolCameraBase::MoveCameraBy(float x, float y) const
{
    nGZEvent::cVector3fEvent distance(x, y, 0.0f);
    SendToCamera(camevents::kMoveToRelative, &distance);
}

void cTSUserToolCameraBase::CentreWindowAt(cIGZWin *window, int32_t x, int32_t y)
{
    window->MoveTo(x - window->GetWidth() / 2, y - window->GetHeight() / 2);
}

// 0x683616
cIGZUnknown *__cdecl cTSUserToolCameraHandDrag::Create() { return new cTSUserToolCameraHandDrag; }

// 0x6836be
uint32_t cTSUserToolCameraHandDrag::UnidentifiedSlot15() { return kClassId; }

// 0x682fb5
bool cTSUserToolCameraHandDrag::SetActive(uint32_t active)
{
    const bool isActive = static_cast<uint8_t>(active) != 0;
    mSceneGraphWin->SetCursor(isActive ? kCursorHand : kCursorArrow);
    if (isActive)
        mFirstEvent = true;
    else
        MoveCameraBy(0.0f, 0.0f);
    return true;
}

// 0x6838db
uint32_t cTSUserToolCameraHandDrag::OnMouseEvent(uint32_t, uint32_t eventType, const int32_t *pos, uint32_t)
{
    if (mFirstEvent) {
        mStartX = pos[0];
        mStartY = pos[1];
        mFirstEvent = false;
    }
    if (eventType != kMouseMoved) return false;
    MoveCameraBy(static_cast<float>(mStartX - pos[0]), static_cast<float>(mStartY - pos[1]));
    mStartX = pos[0];
    mStartY = pos[1];
    return true;
}
