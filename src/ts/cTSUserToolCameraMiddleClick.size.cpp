// The tool that turns the camera (src/ts/cTSUserToolCamera.h). Built for size, as the original is.
#include "ts/cTSUserToolCamera.h"

#include "gz/cIGZCOM.h"
#include "gz/cEventFaces.h"
#include "gz/cGZWin.h"
#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZBuffer.h"
#include "gz/cVectorEvent.h"
#include "misc/UtilitiesC.h" // GetCachedServiceObjectD
#include "rz/StaticGetters.h" // GZCOM
#include "rz/StaticGetters2.h"
#include "sg/cTSCameraSmoothSims1Controller.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIPaintingService.h" // LoadUIImageResource
#include "ui/cTSWinSceneGraph.h"

namespace {

constexpr uint32_t kMouseMoved = 3;
constexpr uint32_t kButtonDown = 4;
constexpr uint32_t kButtonUp = 5;
constexpr uint32_t kMouseCancelled = 6;

constexpr uint32_t kIconGroup = 0x499db772;
constexpr uint32_t kLiveModeIcon = 0xcf092010;
constexpr uint32_t kBuildModeIcon = 0xcf092011; // in a neighbourhood too

cITSMainToolbar *Toolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }

uint32_t IconForMode()
{
    cITSMainToolbar *const toolbar = Toolbar();
    if (!toolbar) return kLiveModeIcon;
    const bool isOnLot = toolbar->PanelMode() != cITSMainToolbar::kNeighborhoodMode &&
                         toolbar->PanelMode() != cITSMainToolbar::kTripMode;
    return isOnLot && !toolbar->IsBuildMode() ? kLiveModeIcon : kBuildModeIcon;
}

cIGZWin *WindowOf(const cRZAutoRefCount<cIGZWinBitmap> &icon) { return static_cast<cIGZWin *>(icon->GetWindow()); }

} // namespace

// 0x682dd3
cTSUserToolCameraMiddleClick::cTSUserToolCameraMiddleClick() : mHideCount(0) {}

// 0x682e8c
cTSUserToolCameraMiddleClick::~cTSUserToolCameraMiddleClick() noexcept { RemoveIcon(); }

// 0x683657
cIGZUnknown *__cdecl cTSUserToolCameraMiddleClick::Create() { return new cTSUserToolCameraMiddleClick; }

// 0x6836c4
uint32_t cTSUserToolCameraMiddleClick::UnidentifiedSlot15() { return kClassId; }

// 0x68459f
bool cTSUserToolCameraMiddleClick::Shutdown()
{
    EndRotation();
    return cTSUserToolCameraBase::Shutdown();
}

// 0x6830a7
bool cTSUserToolCameraMiddleClick::SetActive(uint32_t active)
{
    if (!static_cast<uint8_t>(active)) EndRotation();
    return true;
}

// 0x683a0e
uint32_t cTSUserToolCameraMiddleClick::OnMouseEvent(uint32_t, uint32_t eventType, const int32_t *pos, uint32_t modifiers)
{
    switch (eventType) {
    case kButtonDown:
        if (static_cast<uint8_t>(modifiers)) {
            EndRotation();
            return true;
        }
        mStartX = mLastX = pos[0];
        mStartY = mLastY = pos[1];
        mDragging = true;
        CaptureInput();
        WindowManager()->ShowCursor(false);
        mSceneGraphWin->SetUseFrozenCursor(true);
        ++mHideCount;
        ShowIcon(pos);
        {
            nGZEvent::cVectorEvent noMovement(0, 0);
            SendToCamera(s1camevents::kStartRotMovement, &noMovement);
        }
        return true;

    case kButtonUp:
    case kMouseCancelled:
        EndRotation();
        return true;

    case kMouseMoved:
        if (mIgnoreMove) {
            mIgnoreMove = false;
        } else if (mDragging) {
            nGZEvent::cVectorEvent movement(pos[0] - mLastX, pos[1] - mLastY);
            cITSMainToolbar *const toolbar = Toolbar();
            if (toolbar && !toolbar->RotatesCameraSims1Way()) movement.mX = -movement.mX;
            SendToCamera(s1camevents::kContinueRotMovement, &movement);
            WindowManager()->SetCursorPos(mStartX, mStartY);
            mIgnoreMove = true;
        }
        return true;
    }
    return false;
}

// 0x6831aa
void cTSUserToolCameraMiddleClick::EndRotation()
{
    if (mSceneGraphWin) ReleaseInput();
    if (mHideCount > 0) {
        --mHideCount;
        WindowManager()->ShowCursor(true);
        mSceneGraphWin->SetUseFrozenCursor(false);
    }
    RemoveIcon();
    mDragging = false;
    if (mCameras) {
        rzface::cNullEvent nothing;
        SendToCamera(s1camevents::kEndRotMovement, &nothing);
    }
}

// 0x684397
void cTSUserToolCameraMiddleClick::ShowIcon(const int32_t *pos)
{
    if (!mIcon &&
        static_cast<uint8_t>(GZCOM()->GetClassObject(cIGZWinBitmap::kClassID, cIGZWinBitmap::kIID, mIcon.AsPPVoid()))) {
        cRZAutoRefCount<cIGZBuffer> image;
        if (ui_image::LoadUIImageResource(IconForMode(), cIGZBuffer::kIid, image.AsPPVoid(), kIconGroup)) {
            image->SetTransparency(image->ConvertRGBValueToNative(0xff, 0, 0xff));
            mIcon->SetFlag(cIGZWinBitmap::kFlagClickThrough, true);
            mIcon->SetFlag(cIGZWinBitmap::kFlagTransparentBack, true);
            mIcon->SetImage(reinterpret_cast<cIGZLegacyImage *>(image.Get()));
            WindowOf(mIcon)->SetFlag(cGZWin::kFlagIgnoresMouse, true);
            WindowOf(mIcon)->SetSize(image->GetWidth(), image->GetHeight());
            SceneWindow()->InsertChild(As<ifaces::cIGZWin>(WindowOf(mIcon)));
        } else {
            mIcon = nullptr;
        }
    }

    int32_t x = pos[0];
    int32_t y = pos[1];
    static_cast<cIGZWinMgr *>(GetCachedServiceObjectD())->ScaleDown(&x, &y);
    if (mIcon) CentreWindowAt(WindowOf(mIcon), x, y);
}

// 0x6836e2
void cTSUserToolCameraMiddleClick::RemoveIcon()
{
    if (!mIcon) return;
    if (auto *const parent = As<cIGZWin>(WindowOf(mIcon)->GetParent())) parent->DestroyWindow(As<ifaces::cIGZWin>(WindowOf(mIcon)));
    mIcon = nullptr;
}
