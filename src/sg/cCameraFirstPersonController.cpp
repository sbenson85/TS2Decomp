// nTSSG::cCameraFirstPersonController as a whole class (lane 261125b). Layout, faces and hook decisions:
// src/sg/cCameraFirstPersonController.h.
#include "sg/cCameraFirstPersonController.h"

#include "compgeom/Matrix4.h" // QuaternionToEulerAngles
#include "game/game.h"
#include "game/original.h"
#include "game/vtable.h"
#include "gz/cIGZMessage2Standard.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/StaticGetters2.h"   // GetGameStateController
#include "sg/SGUtilities.h"      // GetNodeTag, NameCrc
#include "sg/cITSCameraControllerManager.h"
#include "sg/cSceneGraphSystem.h" // cISceneNodeIterator
#include "ts/cTSGlobals.h"

#include <new>

// 0x35bdd0's hook target: our constructor's code (see the generic controller's note on /alternatename).
#pragma comment(linker,                                                                                                \
                "/alternatename:_L261125b_nTSSG_cCameraFirstPersonController_Constructor=??0cCameraFirstPersonController@nTSSG@@QAE@XZ")

using nTSSG::cCameraFirstPersonController;
using FP = cTSCameraSmoothFirstPersonController;
using nGZCompGeom::Vec3;
using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cISceneNodeIterator;
using nGZSceneGraph::cITransformNode;

static_assert(sizeof(cCameraFirstPersonController) == cCameraFirstPersonController::kSize,
              "cCameraFirstPersonController size");

namespace {

// The three counted iterators a composition node's slot 44 fills (the cursor, the begin, the end), released end first.
struct NodeRange {
    cISceneNodeIterator *mCursor = nullptr;
    cISceneNodeIterator *mBegin = nullptr;
    cISceneNodeIterator *mEnd = nullptr;
    NodeRange() = default;
    NodeRange(const NodeRange &) = delete;
    NodeRange &operator=(const NodeRange &) = delete;
    ~NodeRange()
    {
        if (mEnd) mEnd->Release();
        if (mBegin) mBegin->Release();
        if (mCursor) mCursor->Release();
    }
    bool AtEnd() { return mCursor->IsEqual(mEnd); }
    cIGZUnknown *Get() { return reinterpret_cast<cIGZUnknown *>(mCursor->Get()); }
    void Next() { mCursor->Next(); }
};

// The math helpers (nGZCompGeom, __cdecl).
// 0x1a77c0: a rotation quaternion's three Euler angles (ours).
void EulerAngles(float *angles, const math::Quaternion *rotation) { nGZCompGeom::QuaternionToEulerAngles(angles, &rotation->x); }
// 0x1a72c0: the rotation quaternion of three Euler angles (ours).
void RotationOf(math::Quaternion *rotation, const float *angles)
{
    nGZCompGeom::EulerAnglesToQuaternion(&rotation->x, angles);
}

constexpr math::Quaternion kIdentity = {0.0f, 0.0f, 0.0f, 1.0f};

} // namespace

// ---- construction ----

// 0x35bdd0: the first-person controller's constructor, the class's tables (the compiler's), both members null.
cCameraFirstPersonController::cCameraFirstPersonController() = default;

// 0x35c0c0: a new object (the library's operator new; null when it fails), answered as itself.
nGZEvent::cIAbstractBehavior *__cdecl cCameraFirstPersonController::Create()
{
    cCameraFirstPersonController *const object = new (std::nothrow) cCameraFirstPersonController;
    return static_cast<nGZEvent::cIAbstractBehavior *>(static_cast<cITSCameraSmoothFirstPersonController *>(object));
}

// ---- the head ----

bool cCameraFirstPersonController::FindHead(Vec3 *point, math::Quaternion *rotation)
{
    void *const table = reinterpret_cast<void *>(TSGlobals()->GetObjectTable());
    if (!table) return false;
    // receiver: the object table (slot 39: the active object, counted here while the head is looked up)
    const fx::CountedRef<cIGZUnknown> scene(As<cIGZUnknown>(As<ifaces::GscObjectTable>(table)->GetSelectedPerson()));
    if (scene.Get() != mScene.Get()) {
        mScene.Assign(scene.Get());
        mNode.Reset();
        if (mScene.Get()) {
            // receiver: the active object (slot 8: the object its scene node hangs from, not counted; unchecked)
            ifaces::cTSObject *const holder = As<ifaces::cITSPerson>(mScene.Get())->GetSimObject();
            void *nodeRaw = nullptr;
            // receiver: that object (slot 9: the node it keeps under a kind, as the interface asked, counted)
            if (holder->FindModelInterface(kObjectNodeKind, cICompositionTreeNode::kIid, &nodeRaw)) {
                fx::CountedRef<cICompositionTreeNode> node;
                *node.Address() = static_cast<cICompositionTreeNode *>(nodeRaw);
                fx::CountedRef<cITransformNode> joint;
                NodeRange range;
                node->MakeIterator44(&range, 0, nullptr);
                while (!range.AtEnd()) {
                    if (reinterpret_cast<void *>(range.Get()) != reinterpret_cast<void *>(node.Get())) {
                        cIGZUnknown *const each = range.Get();
                        joint.Reset();
                        void *jointRaw = nullptr;
                        const char *tag = nullptr;
                        if (each->QueryInterface(cITransformNode::kIid, &jointRaw)) {
                            *joint.Address() = static_cast<cITransformNode *>(jointRaw);
                            if ((tag = nGZSceneGraph::GetNodeTag(joint.Get())) != nullptr &&
                                nGZSceneGraph::NameCrc(tag) == kHeadJointNameCrc) {
                                mNode.Assign(joint.Get());
                                break;
                            }
                        }
                    }
                    range.Next();
                }
            }
        }
    }
    cITransformNode *const head = mNode.Get();
    if (head) {
        const nGZSceneGraph::cRigidTransform world = head->GetWorldTransform();
        math::Quaternion turned = HeadToCameraRotation();
        const math::Quaternion joint = *turned.PreMultiplyNormalised(
            reinterpret_cast<const math::Quaternion *>(world.Rotation()));
        float angles[3];
        EulerAngles(angles, &joint);
        point->x = world.Translation()[0];
        point->y = world.Translation()[1];
        point->z = world.Translation()[2];
        math::Quaternion camera;
        RotationOf(&camera, angles);
        *rotation = camera;
    }
    return head != nullptr;
}

// ---- own slots ----

// 0x35c7d0: the first-person controller's.
void cCameraFirstPersonController::ApplyToViewer(nGZSceneGraph::cIViewerRefNode *viewer) { FP::ApplyToViewer(viewer); }

// ---- cIGZMessageTarget2 ----

// 0x35c020: either hand-back message activates the lot's camera ("Live") in the lot mode, then (the mode read again) the
// neighbourhood's in the neighbourhood mode; then (and for every other message) the first-person controller's DoMessage.
bool cCameraFirstPersonController::DoMessage(void *data)
{
    const uint32_t type = static_cast<cIGZMessage2Standard *>(data)->GetType();
    if (type == kMessageHandBack || type == kMessageHandBack2) {
        // ORIGINAL-BUG: neither the game's state (GetGameStateController) nor the manager is checked (both are set before any
        // message arrives).
        auto *const manager = static_cast<cITSCameraControllerManager *>(mManager.p);
        if (As<ifaces::cITSGameStateController>(GetGameStateController())->GetModeId() == kModeLot)
            manager->ActivateController("Live");
        if (As<ifaces::cITSGameStateController>(GetGameStateController())->GetModeId() == kModeNeighborhood)
            manager->ActivateController("Neighborhood");
    }
    return FP::DoMessage(data);
}

// ---- cITSCameraGenericController ----

// 0x35c480: the first-person controller's Init (false stops here), then both hand-back messages added.
bool cCameraFirstPersonController::Init()
{
    if (!FP::Init()) return false;
    AddMessageId(kMessageHandBack);
    AddMessageId(kMessageHandBack2);
    return true;
}

// 0x35c570: the active object and the joint dropped (each slot cleared, then released), then the first-person
// controller's.
void cCameraFirstPersonController::Reset()
{
    mScene.Reset();
    mNode.Reset();
    FP::Reset();
}

// 0x35c5d0: the first-person controller's; when enabled and the active object has a head, the eye and the orientation
// put on it (current and target; the mouse look not applied).
void cCameraFirstPersonController::EnableMessages(bool enable, void *context)
{
    FP::EnableMessages(enable, context);
    if (!enable) return;
    Vec3 point;
    math::Quaternion rotation = kIdentity;
    if (!FindHead(&point, &rotation)) return;
    mPoint.mCurrent = point;
    mPoint.SetTarget(point);
    mRotation.mCurrent = rotation;
    mRotation.SetTarget(rotation);
}

// 0x35c6e0: with a head, the eye aimed at it and the orientation at its rotation with the mouse look on top (the current
// values jump there too when the active object changed); then the first-person controller's smoothers stepped and the
// viewer set (both called directly, not through the table).
void cCameraFirstPersonController::Update(uint32_t ms, nGZSceneGraph::cIViewerRefNode *viewer)
{
    cIGZUnknown *const before = mScene.Get();
    Vec3 point;
    math::Quaternion rotation = kIdentity;
    if (FindHead(&point, &rotation)) {
        const math::Quaternion look = *rotation.PreMultiplyNormalised(&mLook);
        mPoint.SetTarget(point);
        mRotation.SetTarget(look);
        if (mScene.Get() != before) {
            mPoint.mCurrent = point;
            mRotation.mCurrent = look;
        }
    }
    FP::StepSmoothers(ms);
    FP::ApplyToViewer(viewer);
}

// ---- the hooks' entry points ----

using A = cCameraFirstPersonControllerAdapters;

void *__fastcall A::Delete(Self *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->nTSSG::cCameraFirstPersonController::~cCameraFirstPersonController();
    if (flags & 1) ::operator delete(self, sizeof(Self)); // sized, 0x2f8, as the original
    return self;
}

void __fastcall A::ApplyToViewer(Self *self, void *, nGZSceneGraph::cIViewerRefNode *viewer)
{
    [[msvc::forceinline_calls]] self->nTSSG::cCameraFirstPersonController::ApplyToViewer(viewer);
}

bool __fastcall A::FindHead(Self *self, void *, Vec3 *point, math::Quaternion *rotation)
{
    [[msvc::forceinline_calls]] return self->FindHead(point, rotation);
}

bool __fastcall A::DoMessage2(void *face, void *, void *message)
{
    [[msvc::forceinline_calls]] return At(face, Self::kMessage2Offset)->nTSSG::cCameraFirstPersonController::DoMessage(message);
}

bool __fastcall A::Init(void *face, void *)
{
    [[msvc::forceinline_calls]] return At(face, Self::kGenericOffset)->nTSSG::cCameraFirstPersonController::Init();
}

void __fastcall A::EnableMessages(void *face, void *, bool enable, void *context)
{
    [[msvc::forceinline_calls]] At(face, Self::kGenericOffset)->nTSSG::cCameraFirstPersonController::EnableMessages(enable, context);
}

void __fastcall A::Reset(void *face, void *)
{
    [[msvc::forceinline_calls]] At(face, Self::kGenericOffset)->nTSSG::cCameraFirstPersonController::Reset();
}

void __fastcall A::Update(void *face, void *, uint32_t ms, nGZSceneGraph::cIViewerRefNode *viewer)
{
    [[msvc::forceinline_calls]] At(face, Self::kGenericOffset)->nTSSG::cCameraFirstPersonController::Update(ms, viewer);
}
