#include "ui/cTSWinSceneGraphPIP.h"

#include "game/vtable.h"
#include "gz/cGZDrawContext.h"
#include "gz/cIGZBuffer.h" // cGZRect
#include "ifaces/cIGZWinMgr.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h" // GZCOM
#include "sg/SgSystemService.h"
#include "sg/cITSSGSystem.h"
#include "sg/cLotImposterDisplay.h"
#include "sg/cSceneManager.h"
#include "sg/cViewerRefNodeBaseImpl.h" // cViewerTargetSize
#include "simantics/SimGeometry.h"
#include "ts/cTSEffectsManager.h"
#include "ts/nTSSGNHoodOccupantManager.h"

#pragma comment(linker, "/alternatename:_ts2_cTSWinSceneGraphPIP_vftable=??_7cTSWinSceneGraphPIP@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinSceneGraphPIP_view_vftable=??_7cTSWinSceneGraphPIP@@6BcITSWinSceneGraphPIP@@@")

using nGZSceneGraph::cIViewerRefNode;
using nGZSceneGraph::cRigidTransform;
using nGZSceneGraph::cViewerTargetSize;

namespace {

constexpr uint32_t kViewerClass = 0xdca76dbb;
constexpr uint32_t kViewerIid = 0x5ca76db6;
constexpr uint32_t kRenderType = 0xb;

const cGZRect &AreaOf(const int32_t *area) { return *reinterpret_cast<const cGZRect *>(area); }

cITSEffectsManager *Effects() { return static_cast<cITSEffectsManager *>(GetCachedEffectsManager()); }
nTSSG::cITSSGSystem *SceneSystem() { return static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService()); }

} // namespace

// ---- life cycle ----

// 0x62a86b
cITSWinSceneGraphPIP *__cdecl cTSWinSceneGraphPIP::Create() { return new cTSWinSceneGraphPIP; }

// 0x62a72d
cTSWinSceneGraphPIP::cTSWinSceneGraphPIP()
{
    GZCOM()->GetClassObject(kViewerClass, kViewerIid, mCamera.AsPPVoid());
    mCamera->SetRenderType(kRenderType);
    mCamera->ResizeEntries(1);
}

// 0x62a7ea
cTSWinSceneGraphPIP::~cTSWinSceneGraphPIP() noexcept {}

// 0x62aafe
bool cTSWinSceneGraphPIP::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid != cITSWinSceneGraphPIP::kIid) return cGZWin::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinSceneGraphPIP *>(this);
    AddRef();
    return true;
}

// 0x62aae6
bool cTSWinSceneGraphPIP::Activate() { return IsActivated() || cGZWin::Activate(); }

// 0x62acdd
bool cTSWinSceneGraphPIP::Teardown()
{
    if (mCamera && mTarget) SetTarget(nullptr);
    return cGZWin::Teardown();
}

// 0x5c6af5 (folded with cTSWinPictureDialog::SetArea)
void cTSWinSceneGraphPIP::SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    const cGZRect area{left, top, right, bottom};
    if (!(area == AreaOf(GetAreaPtr()))) cGZWin::SetArea(left, top, right, bottom);
}

// ---- the view ----

// 0x62ab69
void cTSWinSceneGraphPIP::SetFlags(uint32_t mask, bool on)
{
    mViewFlags = on ? mViewFlags | mask : mViewFlags & ~mask;
}

// 0x62ab87: the camera goes from the old scene to the new one.
void cTSWinSceneGraphPIP::SetTarget(nGZSceneGraph::cISceneNode *scene)
{
    if (mTarget && mCamera) mTarget->RemoveChild(mCamera.Get());
    mTarget = scene;
    if (mTarget && mCamera) mTarget->AddChild(mCamera.Get());
    Invalidate();
}

// 0x62abda
void cTSWinSceneGraphPIP::UpdateCamera(const cRigidTransform *view, const nGZCompGeom::Vec3 *point, float distance)
{
    mCamera->SetNearFar(0, mNearClip, mFarClip);
    mCamera->SetPerspective(0, mFieldOfView);

    nGZCompGeom::Vec3 offset{0.0f, -distance, 0.0f}; // a viewer looks along its y axis
    simgeom::RotateByQuaternion(&offset.x, view->Rotation());

    cRigidTransform placement = *view;
    float *const position = placement.Translation();
    position[0] = offset.x + point->x;
    position[1] = offset.y + point->y;
    position[2] = offset.z + point->z;
    mCamera->SetEntryPlacement(0, &placement);
}

// 0x62ab50
void cTSWinSceneGraphPIP::SetCameraOffset(float nearClip, float farClip)
{
    mNearClip = nearClip;
    mFarClip = farClip;
}

// 0x62a8b4
bool cTSWinSceneGraphPIP::Draw()
{
    mDrawContext->BeginBatch();
    if (mCamera && mTarget) DrawScene();
    mDrawContext->EndBatch();
    SetNeedsRedraw();
    return true;
}

// The effects, the lot imposters and the neighbourhood's fading props all depend on where they are seen from: they are told
// of this view's camera while it draws, then of the main view's again.
__forceinline void cTSWinSceneGraphPIP::DrawScene()
{
    cViewerTargetSize size;
    const float targetWidth = static_cast<float>(mCamera->GetTargetSize(&size)->mWidth);
    const float targetHeight = static_cast<float>(mCamera->GetTargetSize(&size)->mHeight);

    const cRZAutoRefCount<cIGZUnknown> mainEffectsCamera(Effects()->GetCamera());
    Effects()->SetCameraAndRefresh(mCamera.Get());

    cGZRect area = AreaOf(mScreenArea);
    GetWinMgr()->ScaleRectUp(&area.left);
    mCamera->SetViewport(0, static_cast<float>(area.left) / targetWidth, static_cast<float>(area.top) / targetHeight,
                         static_cast<float>(area.right - area.left) / targetWidth,
                         static_cast<float>(area.bottom - area.top) / targetHeight);

    auto *const imposters = static_cast<nTSSG::cLotImposterDisplay::Face *>(SceneSystem()->GetLotImposterDisplay());
    auto *const occupants = static_cast<nTSSG::cINHoodOccupantManager *>(SceneSystem()->GetNHoodOccupants());
    if (imposters) imposters->Update(mCamera.Get());
    if (occupants) occupants->UpdateFade(mCamera.Get());
    mCamera->Render();

    Effects()->SetCamera(mainEffectsCamera.Get());
    cIViewerRefNode *const mainViewer = static_cast<nTSSG::cISceneManager *>(SceneSystem()->GetSceneManager())->GetViewer();
    if (imposters) imposters->Update(mainViewer);
    if (occupants) occupants->UpdateFade(mainViewer);
}
