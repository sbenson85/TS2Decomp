// cTSWinProcPIP (src/ui/cTSWinProcPIP.h).
#include "ui/cTSWinProcPIP.h"

#include "game/original.h"
#include "game/vtable.h"
#include "gz/LoadUIScript.h"
#include "gz/cFloatEvents.h"
#include "gz/cGZMessageServer.h"
#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZCursor.h"
#include "ifaces/ObjectTracker.h"
#include "ifaces/ObjectTrackerHost.h"
#include "ifaces/cTSObject.h"
#include "misc/SmallVirtuals.h" // cBranchNodesIIDFilter
#include "misc/UtilitiesC.h"    // GetCachedServiceObjectD
#include "misc/UtilitiesE.h"    // PostWindowMessageWords
#include "gz/cGZClipboardManagerClipboard.h" // GetMessageServer
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "sg/SgSystemService.h"
#include "sg/cITSCameraControllerManager.h"
#include "sg/cITSSGSystem.h"
#include "sg/cObject.h"
#include "sg/cRenderableNodeImpl.h"
#include "sg/cSceneManager.h"
#include "sg/cTSCameraSmoothSims1Controller.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSObjectSelector.h"
#include "ui/BoolSettings.h"
#include "ui/SceneNodeRanges.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIKeyboardAndMouseRouter.h"
#include "world/WorldTileMath.h"

#include <cmath>

using nGZCompGeom::Vec3;
using nGZSceneGraph::cRigidTransform;

namespace {

constexpr uint32_t kWindowScript = 0x49010000;

// The window's controls.
constexpr uint32_t kViewControl = 0xa1;
constexpr uint32_t kFrameControl = 0xa2; // a button: dragging it moves the window
constexpr uint32_t kCloseButton = 0xa3;
constexpr uint32_t kMarginControl = 0xa4; // its place is the window's distance from the main window's corner
constexpr uint32_t kGoToButton = 0xa5;

// The panel the window keeps clear of, and the part of it that counts.
constexpr uint32_t kPanelWindow = 0x77d986a1;
constexpr uint32_t kPanelBody = 0xa94e97ea;

constexpr uint32_t kUpdateMessage = 0xa2bf8acd; // each frame
constexpr uint32_t kIdleMessage = 0xa2bf8acf;

// Commands (message 3, the first word).
constexpr uint32_t kCommand = 3;
constexpr uint32_t kCommandMouseEnter = 0x1000;
constexpr uint32_t kCommandMouseExit = 0x2000;
constexpr uint32_t kCommandStopFollowing = 0xcbf96c9;
constexpr uint32_t kCommandButtonPressed = 0x287259f0;
constexpr uint32_t kCommandButtonClick = 0x287259f6;
constexpr uint32_t kCommandButtonHeld = 0x287259f8; // the third word: held or let go
constexpr uint32_t kCommandPanelMode = 0x4c3220e7;  // the toolbar's panel mode changed
constexpr uint32_t kCommandMoveTo = 0xecc077c5;

constexpr uint32_t kShownMessage = 0x8ecc276b; // posted when the window is shown
constexpr int32_t kLiveMode = 2;
constexpr uint32_t kMoveCursor = 0x1a;
constexpr uint32_t kUnclippedFlag = 0x800; // held while the window is brought to the front (name tentative)
constexpr float kFollowDistance = 15.0f;
constexpr float kMainViewLimit = 0.7f; // of the way from the main view's middle to its edges

constexpr uint32_t kObjectModelClass = 0xfa1c39f7;
constexpr uint32_t kObjectTrackerIid = 0x5a6216f6;

cIGZWinMgr *WindowManager() { return static_cast<cIGZWinMgr *>(GetCachedServiceObjectD()); }
ifaces::cIGZWin *MainWindow() { return As<ifaces::cIGZWin>(WindowManager()->GetMainWindow()); }
ifaces::cIGZWin *Child(ifaces::cIGZWin *window, uint32_t id)
{
    return static_cast<ifaces::cIGZWin *>(window->GetChildWindowFromID(id));
}
cITSMainToolbar *Toolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }
nTSSG::cITSSGSystem *StateSystem() { return static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService()); }
cITSCameraGenericController *ActiveController()
{
    return static_cast<cITSCameraControllerManager *>(StateSystem()->GetViewService())->GetActiveController();
}

void PostCommand(ifaces::cIGZWin *window, uint32_t command, int32_t a = 0, int32_t b = 0)
{
    PostWindowMessageWords(As<cIGZWin>(window), kCommand, command, static_cast<uint32_t>(a), static_cast<uint32_t>(b));
}

float Length(float x, float y, float z) { return static_cast<float>(std::sqrt(static_cast<double>(y * y + x * x + z * z))); }

// The object's model, counted.
struct ObjectModel {
    nTSSG::cIObject *mModel = nullptr;
    explicit ObjectModel(ifaces::cTSObject *object)
    {
        void *found = nullptr;
        if (object->FindModelInterface(kObjectModelClass, nTSSG::cIObject::kIid, &found))
            mModel = static_cast<nTSSG::cIObject *>(found);
    }
    ObjectModel(const ObjectModel &) = delete;
    ObjectModel &operator=(const ObjectModel &) = delete;
    ~ObjectModel()
    {
        if (mModel) static_cast<cIEdithObjectAggregate *>(mModel)->Release();
    }
};

math::Quaternion RotationOf(nGZSceneGraph::cIViewerRefNode *camera)
{
    cRigidTransform view;
    const float *const rotation = camera->GetView(&view, 0)->Rotation();
    return {rotation[0], rotation[1], rotation[2], rotation[3]};
}

} // namespace

bool cTSWinProcPIP::MovesAbout(ifaces::cTSObject *object)
{
    return As<cITSObjectSelector>(object->GetObjectInfo())->IsPortalType();
}

nGZCompGeom::Vec3 cTSWinProcPIP::GroundPosition(ifaces::cTSObject *object)
{
    int32_t fixed[2] = {};
    Vec3 position{};
    object->GetFixedPositionCopy(fixed);
    worldmath::FixedToPosition(&position.x, fixed, 1);
    return position;
}

cTSWinProcPIP::cTSWinProcPIP() {}

cTSWinProcPIP::~cTSWinProcPIP() noexcept {}

bool cTSWinProcPIP::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    if (riid != cITSWinProcPIP::kIid) return cRZWinProc4::QueryInterface(riid, out);
    *out = static_cast<cITSWinProcPIP *>(this);
    AddRef();
    return true;
}

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSWinProcPIP::Load()
{
    if (!WindowManager() || !WindowManager()->GetMainWindow()) return false;
    return LoadUIScript(kWindowScript, WindowManager()->GetMainWindow(), this, nullptr, true);
}

bool cTSWinProcPIP::Unload()
{
    if (!mWindow || !mWindow->GetParent()) return false;
    return static_cast<ifaces::cIGZWin *>(mWindow->GetParent())->DestroyWindow(mWindow.Get());
}

ifaces::GscObjectTable *cTSWinProcPIP::ObjectTable() const { return As<ifaces::GscObjectTable>(mObjectTable.Get()); }

bool cTSWinProcPIP::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = window;
    if (!mWindow) return false;
    mWindow->Hide();
    mWindow->GetChildInterface(kViewControl, cITSWinSceneGraphPIP::kIid, mView.AsPPVoid());
    if (ifaces::cIGZWin *const margin = Child(mWindow.Get(), kMarginControl)) {
        mMarginX = margin->GetLeft();
        mMarginY = margin->GetTop();
    }
    if (cITSGlobals *const globals = TSGlobals()) mObjectTable = As<cIGZUnknown>(globals->GetObjectTable());

    const cRZAutoRefCount<cTSUIKeyboardAndMouseRouter> router(new cTSUIKeyboardAndMouseRouter);
    router->mTarget = As<cIGZMessageTarget>(mWindow.Get());
    cRZAutoRefCount<cIGZWinBtn> frame;
    mWindow->GetChildInterface(kFrameControl, cIGZWinBtn::kIID, frame.AsPPVoid());
    router->Attach(As<ifaces::cIGZWin>(frame->GetWindow()));
    return true;
}

bool cTSWinProcPIP::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mWindow = nullptr;
    mView = nullptr;
    mObjectTable = nullptr;
    mCamera = nullptr;
    return true;
}

bool cTSWinProcPIP::OnGenMessage3(ifaces::cIGZWin *, int32_t)
{
    if (mWindow && mWindow->IsVisible() && !mDragging) MoveToCorner(true);
    return true;
}

bool cTSWinProcPIP::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    switch (message->id) {
    case kUpdateMessage:
        if (ifaces::cIGZWin *const main = MainWindow()) {
            KeepInside(main);
            UpdateCamera();
        }
        return false;
    case kIdleMessage:
        if (mDragging) DragToPointer();
        else MoveToCorner(true);
        return true;
    default: return cRZWinProc4::DoWinProcMessage(window, message);
    }
}

void cTSWinProcPIP::KeepInside(ifaces::cIGZWin *main)
{
    if (mWindow->GetLeft() < 0) mWindow->MoveTo(main->GetLeft(), mWindow->GetTop());
    else if (mWindow->GetRight() > main->GetRight())
        mWindow->MoveTo(main->GetRight() - mWindow->GetWidth(), mWindow->GetTop());

    if (mWindow->GetTop() < 0) mWindow->MoveTo(mWindow->GetLeft(), main->GetTop());
    else if (mWindow->GetBottom() > main->GetBottom())
        mWindow->MoveTo(mWindow->GetLeft(), main->GetBottom() - mWindow->GetHeight());
}

void cTSWinProcPIP::DragToPointer()
{
    if (!WindowManager()) return;
    int32_t x = 0, y = 0;
    WindowManager()->GetCursorPos(&x, &y);
    x -= mDragX;
    y -= mDragY;
    if (x == mWindow->GetLeft() && y == mWindow->GetTop()) return;
    mPlacedByUser = true;
    PostCommand(mWindow.Get(), kCommandMoveTo, x, y);
}

void cTSWinProcPIP::MoveToCorner(bool post)
{
    if (mPlacedByUser) return;
    ifaces::cIGZWin *const main = MainWindow();
    if (!mWindow || !main) return;
    int32_t x = main->GetWidth() - mMarginX;
    int32_t y = main->GetHeight() - mMarginY;
    if (ifaces::cIGZWin *const panel = static_cast<ifaces::cIGZWin *>(main->GetChildWindowFromIDRecursive(kPanelWindow))) {
        if (auto *const body = static_cast<ifaces::cIGZWin *>(panel->GetChildWindowFromIDRecursive(kPanelBody))) {
            // Areas are left, top, right, bottom.
            const int32_t right = panel->GetScreenAreaPtr()[2];
            const int32_t top = body->GetScreenAreaPtr()[1];
            if (x <= right) {
                x = right - mMarginX;
                y = top - mMarginY;
            }
        }
    }
    if (x == mWindow->GetLeft() && y == mWindow->GetTop()) return;
    if (post) PostCommand(mWindow.Get(), kCommandMoveTo, x, y);
    else mWindow->MoveTo(x, y);
}

// ---- commands --------------------------------------------------------------------------------------------------------

bool cTSWinProcPIP::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    switch (static_cast<uint32_t>(message->param1)) {
    case kCommandMouseEnter:
        if (message->param2 == kFrameControl) {
            if (ifaces::cIGZWin *const frame = Child(window, kFrameControl)) {
                ServiceQueryHolder manager{};
                manager.QueryWithIdsA();
                auto *const cursors =
                    static_cast<cIGZCursorManager *>(static_cast<cIGZWinMgr *>(manager.mObject)->GetCursorManager());
                frame->SetCursor(cursors->GetCursor(kMoveCursor), true);
                manager.ReleaseObject();
            }
        }
        return true;
    case kCommandMouseExit:
        if (message->param2 == kFrameControl) {
            if (ifaces::cIGZWin *const frame = Child(window, kFrameControl)) frame->SetCursor(nullptr, true);
        }
        return true;
    case kCommandStopFollowing: StopFollowing(); return true;
    case kCommandButtonPressed: return OnButtonPressed(window, message);
    case kCommandButtonClick: return OnButtonClick(window, message);
    case kCommandButtonHeld:
        if (message->param2 != kFrameControl) return true;
        mDragging = message->param3 != 0;
        if (mDragging && WindowManager() && mWindow) {
            int32_t x = 0, y = 0;
            WindowManager()->GetCursorPos(&x, &y);
            mDragX = x - mWindow->GetLeft();
            mDragY = y - mWindow->GetTop();
        }
        return true;
    case kCommandPanelMode:
        if (message->param2 == kLiveMode && !mView->HasNoTarget()) mWindow->SetVisible(1);
        else mWindow->Hide();
        return true;
    case kCommandMoveTo: mWindow->MoveTo(message->param2, static_cast<int32_t>(message->param3)); return true;
    default: return false;
    }
}

bool cTSWinProcPIP::OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!window) return false;
    switch (message->param2) {
    case kCloseButton: StopFollowing(); return true;
    case kGoToButton: SwapWithMainView(); return true;
    default: return false;
    }
}

// The main view goes to what the small one shows.
bool cTSWinProcPIP::OnButtonPressed(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!window || message->param2 != kGoToButton) return false;
    if (mFollowedObject != 0) {
        Toolbar()->GoToObject(mFollowedObject);
    } else {
        nGZEvent::cVector3fEvent move(mPosition.x, mPosition.y, mPosition.z);
        static_cast<nGZEvent::cIAbstractBehavior *>(ActiveController())->OnQuery(camevents::kMoveTo.mId, 0, &move);
    }
    return true;
}

// ---- what is shown ---------------------------------------------------------------------------------------------------

// The small view takes the main one's place, and the main camera the small one's.
void cTSWinProcPIP::SwapWithMainView()
{
    const cRZAutoRefCount<cITSCameraGenericController> controller(ActiveController());
    cITSCameraSmoothSims1Controller *smooth = nullptr;
    void *found = nullptr;
    if (controller->QueryInterface(cITSCameraSmoothSims1Controller::kIid, &found)) {
        smooth = static_cast<cITSCameraSmoothSims1Controller *>(found);
        mDistance = smooth->GetZoomCurrent();
        const float nearClip = smooth->GetNearClip();
        mView->SetCameraOffset(nearClip, smooth->GetFarClip());
    }
    if (cITSMainToolbar *const toolbar = Toolbar()) toolbar->SetFollowedPerson(nullptr, 0);
    mFollowedObject = 0;
    mRotation = RotationOf(mCamera.Get());
    if (smooth) {
        mPosition = smooth->GetTargetPoint();
        nGZSceneGraph::cIViewerRefNode *const camera = mView->GetCamera();
        camera->SetPerspective(0, mView->GetFieldOfView());
        smooth->PlaceFromViewer(camera);
        smooth->Release();
    }
}

void cTSWinProcPIP::UpdateCamera()
{
    Vec3 point{};
    if (mCamera && mWindow && mObjectTable && mView) {
        if (mFollowedObject == 0) mFollowedObject = Toolbar()->GetFollowedObject();
        if (mFollowedObject == 0) {
            point = mPosition;
        } else if (auto *object = static_cast<ifaces::cTSObject *>(
                       ObjectTable()->FindObject(static_cast<int32_t>(mFollowedObject)))) {
            if (object->ForwardsPrimitives()) { // part of a larger object: that one's main part
                void *tracker = nullptr;
                object->QueryInterface(kObjectTrackerIid, &tracker);
                object = static_cast<ifaces::ObjectTracker *>(tracker)->GetHost()->GetMainObject();
                static_cast<ifaces::ObjectTracker *>(tracker)->Release();
            }
            point = MovesAbout(object) ? GroundPosition(object) : mCenter;
        }
    }
    if (Length(point.x, point.y, point.z) == 0.0f) {
        PostCommand(mWindow.Get(), kCommandStopFollowing);
        return;
    }
    cRigidTransform view;
    mCamera->GetView(&view, 0);
    float *const rotation = view.Rotation();
    rotation[0] = mRotation.x;
    rotation[1] = mRotation.y;
    rotation[2] = mRotation.z;
    rotation[3] = mRotation.w;
    mView->UpdateCamera(&view, &point, mDistance);
    mWindow->Invalidate();
}

void cTSWinProcPIP::Follow(uint32_t objectId)
{
    if (!mWindow) return;
    mDistance = kFollowDistance;
    if (objectId == 0) {
        StopFollowing();
        return;
    }
    mCamera = static_cast<nTSSG::cISceneManager *>(StateSystem()->GetSceneManager())->GetViewer();
    auto *const object = static_cast<ifaces::cTSObject *>(ObjectTable()->FindObject(static_cast<int32_t>(objectId)));
    if (!object || !object->IsAvailable()) return;
    mFollowedObject = objectId;
    if (!MovesAbout(object)) {
        const ObjectModel model(object);
        if (model.mModel) mCenter = GetCenter(model.mModel);
    }
    if (IsInMainView(objectId)) {
        StopFollowing();
        return;
    }
    if (mView) {
        bool livePictures = false;
        if (ReadBoolSetting("livePIP", &livePictures)) mView->SetFlags(cITSWinSceneGraphPIP::kHideSelected, !livePictures);
        mView->SetTarget(static_cast<nTSSG::cISceneManager *>(nTSSG::GetCachedSceneManager())->GetScene());
        mRotation = RotationOf(mCamera.Get());
    }
    mWindow->SetFlag(kUnclippedFlag, 1);
    mWindow->BringToFront();
    mWindow->SetFlag(kUnclippedFlag, 0);
    MoveToCorner(false);
    mWindow->SetVisible(1);
    cGZMessage shown{kShownMessage, 0, 0, 0};
    GetMessageServer()->MessagePost(&shown, false);
}

// Dead SecuROM calls (the "-XBreak:1" scan, 0x76d85a, 0x76d90a, 0x76d802, 0x76d0b8, 0x76d7aa) are dropped
// (notes/decisions.md, 2026-12-21).
void cTSWinProcPIP::StopFollowing()
{
    if (!mWindow) return;
    if (mView) mView->SetTarget(nullptr);
    mFollowedObject = 0;
    mDragging = false;
    mWindow->Hide();
}

Vec3 cTSWinProcPIP::GetCenter(nGZSceneGraph::cICompositionTreeNode *model)
{
    nRZSceneGraph::cBranchNodesIIDFilter drawn(nGZSceneGraph::cRenderableNodeImpl::kIid);
    nGZSceneGraph::cBoundBox largest{};
    float largestSize = 0.0f;
    ChildNodeWalk nodes;
    for (model->MakeIterator44(&nodes.mRange, 0, &drawn); !nodes.AtEnd(); nodes->Next()) {
        auto *const node = static_cast<nGZSceneGraph::cIBoundedNode *>(nodes->Get());
        if (node->IsEverywhere()) continue;
        const nGZSceneGraph::cBoundBox box = node->GetBoundBox();
        const float size = Length(box.mMax[0] - box.mMin[0], box.mMax[1] - box.mMin[1], box.mMax[2] - box.mMin[2]);
        if (size > largestSize) {
            largest = box;
            largestSize = size;
        }
    }
    Vec3 center{(largest.mMax[0] + largest.mMin[0]) * 0.5f, (largest.mMax[1] + largest.mMin[1]) * 0.5f,
                (largest.mMax[2] + largest.mMin[2]) * 0.5f};
    center.z += center.z * 0.5f;
    return center;
}

bool cTSWinProcPIP::IsInMainView(uint32_t objectId)
{
    if (!mCamera) return true;
    auto *const object = static_cast<ifaces::cTSObject *>(ObjectTable()->FindObject(static_cast<int32_t>(objectId)));
    if (!object) return false;
    const ObjectModel model(object);
    const Vec3 point = model.mModel ? GetCenter(model.mModel) : GroundPosition(object);
    float onScreen[3] = {};
    mCamera->WorldToClip(onScreen, &point.x, 0);
    return std::fabs(onScreen[0]) < kMainViewLimit && std::fabs(onScreen[1]) < kMainViewLimit;
}
