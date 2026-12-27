// cTSMainToolbar: the slots that drive the lot view (level, wall view, camera, picking) and the message box
// (src/ui/cTSMainToolbar.h).
#include "ui/cTSMainToolbar.h"

#include "compgeom/Linear3.h"
#include "gz/PadSlots.h"
#include "gz/cFloatEvents.h"
#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZCOM.h"
#include "gz/cRZCursor.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "misc/SmallVirtuals.h"    // cBranchNodesIIDFilter
#include "misc/UtilitiesC.h"       // GetCachedServiceObjectD
#include "rz/Singleton_20ddfb.h"   // TSGlobals
#include "rz/StaticGetters.h"      // AcquireWorldDBRef, GZCOM
#include "rz/StaticGetters2.h"     // GetCachedSceneGraphSystem
#include "sg/SGNodeInterfaces.h"
#include "sg/cFloorManager.h"
#include "sg/cObject.h"
#include "sg/cQueryStrategyManager.h"
#include "sg/cSceneManager.h"
#include "sg/cTSCameraGenericController.h"
#include "sg/cWallManager.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSSimSystem.h" // GetCachedWinMgr
#include "ui/SceneNodeRanges.h"
#include "ui/cTSMainToolbarInternal.h"
#include "ui/cTSWinPictureDialog.h"
#include "ui/cTSWinSceneGraph.h"
#include "world/WorldService.h"
#include "world/WorldTileMath.h"
#include "world/cPartitionManager.h"
#include "world/cWorldDB.h"
#include "world/cWorldOutsideSupport.h"
#include "world/cWorldRoof.h"

#include <cfloat>
#include <cstring>

using namespace toolbar;

namespace {

constexpr uint32_t kViewChanged = 0xcb46c21d;  // sent for each level stepped up, and by a view change
constexpr uint32_t kLevelChanged = 0xece20be8;
constexpr uint32_t kLevelNote = 0x953bb4a;     // to the control panel
constexpr uint32_t kViewNote = 0x8953bb69;
constexpr uint32_t kRedrawNote = 0x4d116b43;   // to the lot view, after a dialog closes
constexpr uint32_t kPictureDialogClass = 0x2797d85a;
constexpr uint32_t kDialogFailed = 0x80000000;
constexpr uint32_t kObjectModelClass = 0xfa1c39f7;

// The face of a scene node that shows by the level and the walls. nTSSG::cIPerson (iid 0x1a34f3f4); only slot 14,
// SetLevelView, is used here.
struct cILevelViewPadding : public virtual cIGZUnknown {};
class cILevelViewFace : public padslots::PadAfter<cILevelViewPadding, 14> {
public:
    static constexpr uint32_t kIid = 0x1a34f3f4;
    virtual void SetLevelView(bool overridden, bool wallsUp, bool wallsCutAway) = 0; // slot 14
};

nTSSG::cISceneManager *SceneManager() { return static_cast<nTSSG::cISceneManager *>(nTSSG::GetCachedSceneManager()); }
cITSCameraGenericController *ActiveCamera() { return Cameras()->GetActiveController(); }

// Takes a camera to where `model` stands.
nGZEvent::cVector3fEvent MoveTo(nTSSG::cIObject *model)
{
    const nGZSceneGraph::cRigidTransform transform = model->GetWorldTransform();
    const float *const at = transform.Translation();
    return nGZEvent::cVector3fEvent(at[0], at[1], at[2]);
}

} // namespace

void **__cdecl cTSMainToolbar::QueryCameraInterface(void **out, cITSCameraGenericController *camera, uint32_t iid)
{
    *out = nullptr;
    camera->QueryInterface(iid, out);
    return out;
}

void cTSMainToolbar::TellControlPanel(uint32_t note, uint32_t value)
{
    if (!mControlPanel) return;
    cGZMessage message{3, note};
    message.mNumber = value;
    mControlPanel->DoMessage(&message);
}

// One level at a time, with a message for each level going up.
void cTSMainToolbar::SetLevel(int32_t level)
{
    nTSSG::cISceneManager *const scene = SceneManager();
    const int32_t first = scene->FirstFrame();
    const int32_t last = scene->LastFrame();
    if (mLevelViewOverride) return;
    if (level < first && level <= last) return;

    cITSCameraSmoothSims1Controller *const camera = AcquireLotCamera();
    if (camera) camera->SetFollowEnabled(false);

    while (mLevel < level && mLevel < last) {
        const cRZAutoRefCount<cIGZMessage2Standard> message = NewMessage(kViewChanged);
        message->SetData1(static_cast<uint32_t>(mLevel));
        message->SetData2(1);
        message->SetData3(static_cast<uint32_t>(View()));
        message->SetData4(static_cast<uint32_t>(level));
        MessageServer()->MessageSend(message.Get());
        ++mLevel;
        scene->SetFrameFlag(mLevel, 1);
    }
    while (mLevel > level && mLevel > first) {
        if (mLevel <= last) scene->SetFrameFlag(mLevel, 0);
        --mLevel;
    }

    SetView(mView);
    auto *const floors = static_cast<nTSSG::cIFloorManager *>(SceneSystem()->GetFloorManager());
    if (floors && PanelMode() != kNeighborhoodMode) floors->ShowActiveLevel(mLevel);
    TellControlPanel(kLevelNote, static_cast<uint32_t>(mLevel));
    {
        const cRZAutoRefCount<cIGZMessage2Standard> message = NewMessage(kLevelChanged);
        message->SetData1(static_cast<uint32_t>(level));
        message->SetData2(static_cast<uint32_t>(first));
        message->SetData3(static_cast<uint32_t>(last));
        MessageServer()->MessagePost(message.Get(), 0);
        worldsvc::GetWorldDB()->GetOutsideSupport()->SetShownLevel(level);
    }
    if (camera) camera->Release();
}

void cTSMainToolbar::SetView(int32_t view)
{
    if (nTSWorld::cIWorldDB *const world = worldsvc::GetWorldDB()) {
        static_cast<nTSWorld::cIWorldRoof *>(world->GetRoofs())->SetVisible(view == 3);
        world->GetOutsideSupport()->SetRoofsShown(view == 3);
    }
    if (!mLevelViewOverride) {
        if (mView == 1) static_cast<nTSSG::cIWallManager *>(SceneSystem()->GetWallManager())->ResetCutaway(mLevel);
        const cRZAutoRefCount<cIGZMessage2Standard> message = NewMessage(kViewChanged);
        message->SetData1(static_cast<uint32_t>(mLevel));
        message->SetData2(view != 0);
        message->SetData3(static_cast<uint32_t>(view));
        message->SetData4(static_cast<uint32_t>(mLevel));
        MessageServer()->MessageSend(message.Get());
        mView = view;
    } else {
        mView = view;
        SetLevelViewOverride(mLevelViewOverride);
    }
    TellControlPanel(kViewNote, static_cast<uint32_t>(view));
}

// Every scene node's level-view option told the override and the wall view; turning it off shows the levels
// again up to the current one and reapplies the wall view.
void cTSMainToolbar::SetLevelViewOverride(bool on)
{
    mLevelViewOverride = on;
    nGZSceneGraph::cISceneGraphSystem *const system = GetCachedSceneGraphSystem();
    if (!system) return;
    {
        SceneWalk scenes;
        scenes.mRange = system->GetSceneNodes();
        for (; !scenes.AtEnd(); scenes->Next()) {
            nRZSceneGraph::cBranchNodesIIDFilter filter(nGZSceneGraph::cIBoundedNode::kIid);
            ChildNodeWalk nodes;
            scenes->Get()->MakeIterator44(&nodes.mRange, 0, &filter);
            for (; !nodes.AtEnd(); nodes->Next()) {
                cRZAutoRefCount<cILevelViewFace> option;
                if (nodes->Get()->QueryInterface(cILevelViewFace::kIid, option.AsPPVoid()))
                    option->SetLevelView(on, mView == 2, mView == 1);
            }
        }
    }
    if (!on) {
        ScopedRef holder;
        AcquireWorldDBRef(&holder);
        auto *const world = static_cast<nTSWorld::cIWorldDB *>(holder.mObject);
        int32_t level = world->GetMinLevel();
        int32_t const shown = Level();
        int32_t const top = world->GetMaxLevel();
        for (; level <= shown; ++level) SceneManager()->SetFrameFlag(level, 1);
        for (; level <= top; ++level) SceneManager()->SetFrameFlag(level, 0);
        SetView(View());
        holder.ReleaseObject();
    }
}

void cTSMainToolbar::GoToObject(uint32_t objectId)
{
    if (!mGoToObjectEnabled) return;
    auto *const object =
        static_cast<ifaces::cTSObject *>(ObjectTable()->FindObject(static_cast<int32_t>(objectId)));
    if (!object || !object->IsAvailable()) return;
    void *found = nullptr;
    if (object->FindModelInterface(kObjectModelClass, nTSSG::cIObject::kIid, &found)) {
        const int32_t level = object->GetCategory();
        if (IsInRoom(object) && level > 0) SetLevel(level - 1);
        nGZEvent::cVector3fEvent move = MoveTo(static_cast<nTSSG::cIObject *>(found));
        ActiveCamera()->OnQuery(camevents::kMoveTo.mId, 0, &move);
    }
    auto *const model = static_cast<nTSSG::cIObject *>(found);
    if (model) static_cast<cIEdithObjectAggregate *>(model)->Release(); // the base the model's own count is in
}

void cTSMainToolbar::FollowPerson(ifaces::cITSPerson *person)
{
    if (!person || !person->GetSimObject()->IsAvailable()) return;
    const cRZAutoRefCount<cITSCameraGenericController> active(ActiveCamera());
    if (!active) return;
    void *found = nullptr;
    QueryCameraInterface(&found, active.Get(), cITSCameraSmoothSims1Controller::kIid);
    if (!found) return;
    auto *const camera = static_cast<cITSCameraSmoothSims1Controller *>(found);
    nTSSG::cIObject *model = nullptr;
    if (person->GetSimObject()->QueryModelInterface(kObjectModelClass, nTSSG::cIObject::kIid, &model)) {
        const int32_t level = person->GetSimObject()->GetCategory();
        if (IsInRoom(person->GetSimObject())) {
            if (level > 0) SetLevel(level - 1);
        } else if (level - 1 > Level()) {
            SetLevel(level - 1);
        }
        camera->SetFollowTarget(static_cast<cIGZUnknown *>(static_cast<nGZSceneGraph::cIBoundedNode *>(model)),
                                "root_trans", 0xf);
        nGZEvent::cVector3fEvent move = MoveTo(model);
        camera->OnQuery(camevents::kMoveTo.mId, 0, &move);
    }
    if (model) static_cast<cIEdithObjectAggregate *>(model)->Release();
    camera->Release();
}

bool cTSMainToolbar::IsInRoom(ifaces::cTSObject *object)
{
    float position[3];
    return worldsvc::GetWorldDB()->GetPartitions()->GetRoomAtPosition(
               static_cast<float *>(object->GetDefinitionKey(position)), 0, false) != 0;
}

// The lot point under the window point (x, y), searched outwards in a spiral of 10 pixel steps (at most 4001
// tries) until the ray through a point hits the ground or a hidden floor; `outPoint` (int32[3], may be null) takes the point.
uint32_t cTSMainToolbar::PickLotPoint(int32_t x, int32_t y, int32_t *outPoint)
{
    const int32_t width = mController->AsIGZWin()->GetWidth();
    const int32_t height = mController->AsIGZWin()->GetHeight();
    auto *const strategies = static_cast<nTSSG::cIQueryStrategyManager *>(SceneSystem()->GetQueryStrategyManager());

    int32_t dx = 0;
    int32_t dy = 0;
    for (int32_t attempt = 0; attempt <= 4000; ++attempt) {
        if (x >= 0 && y >= 0 && x < width && y < height) {
            nGZCompGeom::Ray3 through;
            nGZCompGeom::cRay3 ray(*mController->ScreenToWorldRay(&through, x, y));
            float distance = FLT_MAX;
            auto *const root = static_cast<nGZSceneGraph::cISceneNode *>(mController->GetRootSceneNode());
            if (root->SceneRayCast(&distance, strategies->GetGroundOrHiddenFloorObject(), &ray)) {
                if (outPoint) {
                    nGZCompGeom::Vec3 const hit = ray.PointAt(distance);
                    int32_t bits[3];
                    std::memcpy(bits, &hit, sizeof(bits));
                    int32_t tiled[3];
                    std::memcpy(outPoint, worldmath::WithTileValue(tiled, bits), sizeof(tiled));
                }
                return 1;
            }
        }
        if (dy <= dx) {
            if (dy <= -dx) {
                x -= 10;
                dx -= 10;
            } else {
                dy -= 10;
                y -= 10;
            }
        } else if (dy < -dx) {
            dy += 10;
            y += 10;
        } else {
            dx += 10;
            x += 10;
        }
    }
    return 0;
}

// The game's own dialog, or the window toolkit's plain box when that cannot be made; the game is paused while it is up.
uint32_t cTSMainToolbar::ShowDialog(const cIGZString *body, const cIGZString *title, uint32_t flags, uint32_t dialogId,
                                    cIGZBuffer *picture)
{
    PushPause();
    uint32_t result = kDialogFailed;
    cRZAutoRefCount<cITSWinPictureDialog> dialog;
    if (static_cast<uint8_t>(GZCOM()->GetClassObject(kPictureDialogClass, cITSWinPictureDialog::kIID, dialog.AsPPVoid()))) {
        dialog->GetWindow()->SetID(dialogId);
        if (picture) dialog->SetWholePicture(picture);
        cRZAutoRefCount<cIGZWinMsgBox> box;
        if (dialog->QueryInterface(cIGZWinMsgBox::kIID, box.AsPPVoid())) box->InitTextAndCaption(body, title, flags);
        const cRZAutoRefCount<cIGZCursorManager> cursor(
            static_cast<cIGZCursorManager *>(static_cast<cIGZWinMgr *>(GetCachedWinMgr())->GetCursorManager()));
        if (cursor) {
            const bool visible = cursor->IsCursorVisible();
            cursor->PushAutoCursor(1);
            if (!visible) cursor->ShowCursor();
        }
        result = As<cIGZWinMgr>(dialog->GetWindow()->GetWinMgr())->DoModal(dialog->GetWindow());
        dialog->GetWindow()->Teardown();
    } else if (auto *const windows = static_cast<cIGZWinMgr *>(GetCachedServiceObjectD())) {
        result = windows->DoMessageBox(body, title, flags, 1, 0);
    }
    PopPause();
    if (mController) {
        const cIGZWinMgr::WinMessage redraw{kRedrawNote};
        static_cast<cIGZWinMgr *>(GetCachedServiceObjectD())->PostWinMessageStruct(mController->AsIGZWin(), &redraw);
    }
    return result;
}
