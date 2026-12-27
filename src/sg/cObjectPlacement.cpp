#include "sg/cObjectPlacement.h"

#include "compgeom/Matrix4.h" // QuaternionToEulerAngles
#include "game/game.h"
#include "game/owned.h"
#include "gz/cIGZCOM.h"
#include "misc/Quaternion.h"  // PreMultiplyConjugateNormalised
#include "ifaces/ObjectTracker.h"
#include "ifaces/ObjectTrackerHost.h"
#include "ifaces/cILightingManager.h"
#include "ifaces/cIPerson.h"
#include "ifaces/cITSObjectSelector.h"
#include "ifaces/cITSRoutingSlot.h"
#include "ifaces/cTSObject.h"
#include "ifaces/TokenObjectInfo.h"
#include "ts/cTSObjectFileRef.h"
#include "ifaces/cITSPersistDBRecord.h"
#include "ifaces/cITSPersistSystem.h"
#include "rz/RZMemory.h"
#include "rz/ServiceGetters.h"   // CachedServiceGetter (the persist system)
#include "rz/RZMessageServer.h"    // GetCachedMessageServer
#include "rz/StaticGetters.h"     // GZCOM
#include "rz/StaticGetters2.h"    // GetCachedSingletonB
#include "misc/SmallVirtuals.h"   // cBranchNodesMaskBitAndIIDFilter
#include "sg/RoofFaces.h"         // GetCachedLevelService
#include "sg/cDataListExtension.h"
#include "sg/cSceneGraphSystem.h" // cISceneNodeIterator
#include "sg/cSceneManager.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "sg/cTSSGSystem.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZIniFile.h"      // cRZIniStringHelpers::TrimBoth
#include "rz/cRZString.h"
#include "sg/SgSystemService.h"   // GetCachedStateService, GetCachedSceneManager
#include "sg/cObjectModule.h"     // cIObjectModule::AddPending
#include "ts/cTSString.h"
#include "ts/cTSObjectFootprint.h" // FacingPointerToNotch
#include "simantics/SimGeometry.h" // NotchQuaternion
#include "sg/SGLightingReceivers.h" // cIPartitionManager
#include "sg/DesignMode.h"         // ObjectById
#include "sg/SGUtilities.h"       // FindNodeByName
#include "sg/cObjectBones.h"      // SendWorldChangedMessage
#include "sg/cShadow.h"           // cIShadow, FindSubsetMaterial
#include "sg/cShadowManager.h"    // FindRootBone
#include "sg/cSkinExtension.h"    // NextSkinExtension
#include "ts/cITSEffectsExtension.h"
#include "ui/cTSMainToolbar.h"
#include "world/ObjectPlacement.h" // ValidateFacing, ValidatePosition
#include "world/WorldHeights.h"   // WithLevelOfGround
#include "world/WorldService.h"   // CachedWorldDB
#include "world/WorldTileMath.h"  // AngleToNotch, FacingQuaternion
#include "world/cWorldDB.h"
#include "world/cWorldOutsideSupport.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include "ifaces/cITSPerson.h"
#include "ifaces/cIGZMessageServer2.h"
#include "ifaces/cIWorldOutsideSupport.h"
#include "ifaces/cTSBehavior.h"

TS2_OWNED_STATIC(uint8_t, ff81e0); // u8: a held object outside casts the type-3 shadow (only read in PlacedShadowMode)

namespace nTSSG {

namespace {

using nGZSceneGraph::cIExtension;
using nGZSceneGraph::cITransformNode;
using nGZSceneGraph::cITSEffectsExtension;

constexpr uint32_t kAggregateFace = 0x13c; // `this` of the aggregate bodies

constexpr int32_t kPersonKind = 2;           // ifaces::cTSObject::ObjectKind of a person
constexpr uint32_t kObjectKind = 0xfa1c39f7; // the class a holder's slot 9 is asked for
constexpr uint32_t kEdithObjectIid = 0x9b25d761; // the owner's interface SetEdithObject keeps
constexpr uint32_t kShadowTypeAttribute = 0x44;
constexpr int32_t kSkipFlags = 0xf; // FindNodeByName's skip flag for the object's own nodes

// The shadow modes ShadowMode answers (cIShadow::SetMode).
constexpr int32_t kNoShadow = 0, kPersonShadow = 1, kObjectShadow = 2, kSubsetShadow = 3, kType3Shadow = 4;

inline uint8_t &HeldObjectShadowEnabled() { return ts2_rva_ff81e0; }

cObjectMembers *FromAggregate(void *aggregate)
{
    return reinterpret_cast<cObjectMembers *>(static_cast<uint8_t *>(aggregate) - kAggregateFace);
}
// The cIObject face as the cIObject bodies reach it: null for a null object (`this` = 0x144), as a cast compiles.
cIObject *FaceOrNull(void *face)
{
    return face == reinterpret_cast<void *>(cObjectMembers::kObjectFace) ? nullptr : cObjectMembers::FromFace(face)->Face();
}

uint8_t HolderObject(void *holder, cIObject **out)
{
    return As<ifaces::cTSObject>(holder)->FindModelInterface(kObjectKind, cIObject::kIid, reinterpret_cast<void **>(out));
}

// Show / Hide on each held object, each kept counted around the call.
template <void (cIObject::*Pass)()> void PassToHeld(void *object)
{
    const int32_t count = cObjectPlacementBodies::HeldObjectCount(object, nullptr);
    for (int32_t i = 0; i < count; ++i) {
        cIObject *const held = cObjectPlacementBodies::HeldObjectAt(object, nullptr, i);
        if (held) static_cast<cIEdithObjectAggregate *>(held)->AddRef();
        if (held) (held->*Pass)();
        if (held) static_cast<cIEdithObjectAggregate *>(held)->Release();
    }
}

// The face's effects extension, uncounted (released before use, as the original does).
cITSEffectsExtension *EffectsExtension(cIObject *face)
{
    cITSEffectsExtension *extension = nullptr;
    face->FindExtension(cITSEffectsExtension::kIid, reinterpret_cast<void **>(&extension), nullptr);
    if (extension) static_cast<cIExtension *>(extension)->Release();
    return extension;
}

// ---- UpdateTransform's and UpdateShadowMode's ----
// The face the object's aggregate answers for 0x1a34f3f4 (the component interface other callers ask holders for):
// its slot 19's slot 21 is 0 when the person's transform has not changed. Counted, released through its virtual base.
constexpr uint32_t kComponentIid = 0x1a34f3f4;
constexpr float kMoved = 0.02f;                  // 0xda74ec: how far the transform moves before the shadow follows
constexpr int32_t kIgnoreShadowFlag = 1 << 13;   // the owner's attribute 0x2a: no shadow shown
constexpr uint32_t kFlagsAttribute = 0x2a;
constexpr int32_t kFollowsTerrainFlag = 1 << 14; // the owner's attribute 0x2a: raised to the terrain (RaiseToTerrain)
constexpr int32_t kNoShadowKind = 0x13;           // an owner of this kind never shows its shadow

void ReleaseThroughBase(void *face)
{
    uint8_t *const vbptr = static_cast<uint8_t *>(face) + 4;
    const int32_t *vbtable = nullptr;
    std::memcpy(&vbtable, vbptr, sizeof(vbtable));
    reinterpret_cast<cIGZUnknown *>(vbptr + vbtable[1])->Release();
}

// The length of the difference of two N-float vectors (`from` - `to`), the squares summed in float, its root in double.
template <int N> float Distance(const float *from, const float *to)
{
    float sum = 0.0f;
    for (int i = 0; i != N; ++i) {
        const float d = from[i] - to[i];
        sum += d * d;
    }
    return static_cast<float>(std::sqrt(static_cast<double>(sum)));
}

// ---- SyncPlacement's callees ----
// The scene the objects hang under (0x211ce1, ours: the cached scene manager).
cISceneManager *Scene() { return static_cast<cISceneManager *>(nTSSG::GetCachedSceneManager()); }
// 0x1a77c0 (__cdecl, returns `out`): a rotation quaternion's three Euler angles (ours).
const float *QuaternionAngles(float *out, const float *quaternion)
{
    return nGZCompGeom::QuaternionToEulerAngles(out, quaternion);
}
constexpr int32_t kFacingAttribute = 1; // the owner's attribute SyncPlacement turns the object by (a notch)

// The owner's slot 187 (0x542b90 in cTSObject): where the object is. Every word is written.
struct OwnerPlacement {
    uint32_t position[2];          // the tile (unread here)
    int32_t level;                 // the level (the owner's step count word)
    ifaces::cTSObject *container;  // the object it is put in (its slot 71), or null
    int16_t slot;                  // the container's slot (its slot 74)
    uint8_t inWorld;               // the owner is available (slot 188)
};
// ---- the cIPlaceable slots' (lane 261125q) ----
constexpr uint32_t kPlaceableFace = object_faces::kPlaceableFace; // `this` of the cIPlaceable bodies
constexpr uint32_t kMoveTypeAttribute = 0x3b;   // the owner's attribute MoveTo compares with kAnnouncedMoveType
constexpr uint16_t kAnnouncedMoveType = 0x9c;   // an owner of this type announces each move (kMovedMessage)
constexpr uint32_t kMovedMessage = 0x118853d5;  // the message posted, carrying the owner's object id
constexpr uint32_t kSceneFlagsAttribute = 0x62; // the owner's attribute: bit 6 puts the moved object at level 0
constexpr uint16_t kLevelZeroFlag = 0x40;
constexpr float kUnplacedCoordinate = -1.0f;   // 0xda03e8: the placed x and y of an unplaced object
constexpr int32_t kUnplacedFacing = 2;

cObjectMembers *FromPlaceable(void *placeable)
{
    return reinterpret_cast<cObjectMembers *>(static_cast<uint8_t *>(placeable) - kPlaceableFace);
}
// The cIObject face as the cIPlaceable bodies reach it: null for a null object (`this` = 0x70).
cIObject *PlaceableFaceOrNull(void *placeable)
{
    void *const obj = object_faces::ObjectOf(placeable, kPlaceableFace);
    return obj ? static_cast<cObjectMembers *>(obj)->Face() : nullptr;
}

// Whether the owner's footprint follows the object: not a person's (kind 2), nor kinds 0xd and 0x12. The owner's kind
// is asked twice, as the original does.
bool OwnerHasFootprint(cIObject *face)
{
    const int32_t kind = face->GetOwner()->ObjectKind();
    const int32_t again = face->GetOwner()->ObjectKind();
    const bool footprintless = again == 0x12 || again == 0xd;
    return kind != kPersonKind && !footprintless;
}

// 0x256d10 (NodeInterfaceRef::AssignNearestOfKind, ours since lane 261126e): the nearest of `node` and its ancestors
// that is of kind `iid` (slot 25), its `iid` interface counted into *out; when none is, the root's answer (null for a
// null node).
void NearestOfKind(cIObject **out, nGZSceneGraph::cICompositionTreeNode *node, uint32_t iid)
{
    reinterpret_cast<nGZSceneGraph::NodeInterfaceRef *>(out)->AssignNearestOfKind(node, iid);
}
// 0x1a71a0 (thiscall on `rotation`, returns it; ours): `rotation` made relative to `frame` (multiplied by its
// conjugate).
float *RelativeRotation(float *rotation, const float *frame)
{
    return &reinterpret_cast<math::Quaternion *>(rotation)
                ->PreMultiplyConjugateNormalised(reinterpret_cast<const math::Quaternion *>(frame))
                ->x;
}
// 0x7e8a30 and 0x7e8c10 (ours since lane 261126e, src/world/ObjectPlacement.cpp): whether the owner's placement allows
// its footprint at the facing / at the point (with its own facing), `size` being its slot 44.
bool PlacementAllowsFacing(ifaces::cTSObject *owner, const int32_t *facing, float size)
{
    return ObjectPlacement::ValidateFacing(owner, facing, size, 0);
}
bool PlacementAllowsPoint(ifaces::cTSObject *owner, const float *point, float size)
{
    return ObjectPlacement::ValidatePosition(owner, point, size, 0.0f, 0, 0);
}
// The level word of a MoveTo point (x, y as floats, then the level).
int32_t PointLevel(const float *point) { return reinterpret_cast<const int32_t *>(point)[2]; }

// The message's reference, released when it goes (on an exception too).
struct HeldMessage {
    cRZMessage2Standard *mMessage;
    explicit HeldMessage(cRZMessage2Standard *message) : mMessage(message) {}
    HeldMessage(const HeldMessage &) = delete;
    HeldMessage &operator=(const HeldMessage &) = delete;
    ~HeldMessage()
    {
        if (mMessage) mMessage->Release();
    }
};

constexpr const char *kShadowSubsets[] = {"groundshadow",    "wallshadow",     "northwallshadow",
                                          "southwallshadow", "eastwallshadow", "westwallshadow"};

// ---- the cutout's and HangUnderSlotNode's (lane 261126m) ----
using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cIDataListExtension;
using nGZSceneGraph::cISceneNodeIterator;
using nGZSceneGraph::cIShape;
using nGZSceneGraph::cIShapeRefNode;

constexpr uint32_t kCutoutBranchMask = 0xf;           // the branch filter's mask bit for the shape refs walked
constexpr uint16_t kLoweredMoveType = 8;              // an owner of this move type (attribute 0x3b) is lowered
constexpr float kLowering = -0.15f;                   // 0xdb09b8: by this much
constexpr uint32_t kTreeBoundDataId = 0xf06cfe3c;     // IsTreeBoundObject's data id
constexpr int32_t kHeldViewMode = 1;                  // the view mode a person's held object is not put directly in
constexpr uint32_t kBoundTreeFlag = 1, kBoundBranchFlag = 0xb; // the TestFlag bits an ancestor is checked for

// The three counted iterators slot 44 fills (the cursor, the begin, the end), released end first.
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
    bool AtEnd() { return mCursor->IsEqual(mEnd); } // receiver: cISceneNodeIterator (slot 4)
    cICompositionTreeNode *Get() { return reinterpret_cast<cICompositionTreeNode *>(mCursor->Get()); } // slot 5
    void Next() { mCursor->Next(); } // slot 6
};

// The level service's slot 22 (ret 4, a byte; cObjectBones' LevelShown) for the level word of the owner's position.
bool LevelAnswers(cISceneManager *levels, ifaces::cTSObject *owner)
{
    uint32_t position[3];
    const int32_t level = static_cast<const int32_t *>(owner->GetDefinitionKey(position))[2];
    return levels->FrameFlag(level) != 0;
}
// Whether the world DB has the owner's position in the world (its slot 69).
bool InWorld(nTSWorld::cIWorldDB *world, ifaces::cTSObject *owner)
{
    uint32_t position[3];
    return world->IsInWorldPoint(static_cast<const nTSWorld::WorldPoint *>(owner->GetDefinitionKey(position)));
}

} // namespace

const char *__cdecl DataListFirstItemName(cICompositionTreeNode *node, const char *listName)
{
    cIExtension *extension = node->GetFirstExtensionConst();
    if (extension) extension->AddRef();
    while (extension) {
        cIDataListExtension *list = nullptr;
        if (extension->QueryInterface(cIDataListExtension::kIid, reinterpret_cast<void **>(&list)) &&
            std::strcmp(list->GetListName(), listName) == 0) {
            const char *const item = list->GetItemName(0);
            if (list) static_cast<cIExtension *>(list)->Release();
            extension->Release();
            return item;
        }
        if (list) static_cast<cIExtension *>(list)->Release();
        // An extension that is its own next is asked again (as the original).
        cIExtension *const next = extension->GetNext();
        if (next != extension) {
            cIExtension *const previous = extension;
            if (next) next->AddRef();
            extension = next;
            if (previous) previous->Release();
        }
    }
    return nullptr;
}

const char *__stdcall CutoutSubsetName(cICompositionTreeNode *node)
{
    return DataListFirstItemName(node, "cutoutSubset");
}

// The material is the last shape's answer when none names one (null or empty, as it came), null with no shapes.
void __stdcall ApplyCutout(cICompositionTreeNode *node, const char *cutout)
{
    const char *const subset = CutoutSubsetName(node);
    if (!subset || !*subset) return;
    cIObject *found = nullptr;
    NearestOfKind(&found, node, cIObject::kIid);
    cIObject *const object = found;
    if (object) static_cast<cIEdithObjectAggregate *>(object)->AddRef();
    if (found) static_cast<cIEdithObjectAggregate *>(found)->Release();
    if (!object) return;
    {
        const char *material = nullptr;
        nRZSceneGraph::cBranchNodesMaskBitAndIIDFilter shapeRefs(kCutoutBranchMask,
            cIShapeRefNode::kIid);
        NodeRange range;
        object->MakeIterator44(&range, 0, &shapeRefs);
        bool named = false;
        while (!range.AtEnd()) {
            cIShapeRefNode *shapeRef = nullptr;
            // The answer is not read, nor the interface null-checked (as the original): the filter passes shape refs.
            range.Get()->QueryInterface(cIShapeRefNode::kIid, reinterpret_cast<void **>(&shapeRef));
            const nGZSceneGraph::cShapeRange shapes = shapeRef->GetShapes();
            for (cIShape **shape = shapes.mFirst; shape != shapes.mEnd; ++shape) {
                material = (*shape)->MaterialNameOf(subset);
                if (material && *material) {
                    named = true;
                    break;
                }
            }
            if (shapeRef) shapeRef->Release();
            if (named) break;
            range.Next();
        }
        object->ApplySubsetCutout(subset, material, cutout);
    }
    static_cast<cIEdithObjectAggregate *>(object)->Release();
}

bool __cdecl IsTreeBoundObject(ifaces::cTSObject *owner)
{
    return owner && owner->GetObjectInfo() && owner->GetObjectInfo()->GetDataId() == kTreeBoundDataId;
}

const char *__fastcall cObjectPlacementBodies::CutoutName(void *object, void *)
{
    auto *const self = static_cast<cObjectMembers *>(object);
    if (!self->Face()->HasChildren()) return nullptr;
    const nGZSceneGraph::cChildRange children = self->Face()->GetChildrenConst();
    if (!children.mCurrent) return nullptr;
    return DataListFirstItemName(children.mCurrent, "objectCutout");
}

void __fastcall cObjectPlacementBodies::AttachCutout(void *object, void *, cICompositionTreeNode *parent)
{
    if (const char *const cutout = CutoutName(object, nullptr)) ApplyCutout(parent, cutout);
}

void __fastcall cObjectPlacementBodies::DetachCutout(void *object, void *, cICompositionTreeNode *parent)
{
    if (CutoutName(object, nullptr)) ApplyCutout(parent, "0");
}

void __fastcall cObjectPlacementBodies::PlacePostTransform(void *object, void *, cITransformNode *node, const float *point,
                                                           float height)
{
    auto *const self = static_cast<cObjectMembers *>(object);
    float lift = 0.0f;
    ifaces::cTSObject *const owner = self->Face()->GetOwner();
    if (owner && owner->GetAttribute(kMoveTypeAttribute) == kLoweredMoveType) lift = kLowering;
    const nTSWorld::WorldPoint above = {point[0], point[1], PointLevel(point) + 1};
    const float ground = static_cast<float>(worldheights::GroundHeightAt(&above));
    const nGZSceneGraph::cRigidTransform local = node->GetLocalTransform();
    const float translation[3] = {local.Translation()[0], local.Translation()[1], ground - height + lift};
    node->SetTranslation(translation);
}

void __fastcall cObjectPlacementBodies::MovePostTransform(void *object, void *, const float *point, float height)
{
    cIObject *const face = object ? static_cast<cObjectMembers *>(object)->Face() : nullptr;
    cITransformNode *const node = nGZSceneGraph::FindNodeByName("post_trans", face, -1);
    if (node) {
        node->AddRef();
        PlacePostTransform(object, nullptr, node, point, height);
    }
    if (node) node->Release();
}

// The container is null-checked only for the first test (as the original): with the object's flag 0x82 and owner set,
// the later steps call it.
void __fastcall cObjectPlacementBodies::HangUnderSlotNode(void *object, void *, cITransformNode *node, cIObject *container)
{
    auto *const self = static_cast<cObjectMembers *>(object);
    auto *const levels = static_cast<cISceneManager *>(GetCachedLevelService());
    if (container) {
        ifaces::cTSObject *const owner = container->GetOwner();
        if (owner && InWorld(worldsvc::CachedWorldDB(), owner) && !LevelAnswers(levels, owner) &&
            !(owner->GetAttribute(kSceneFlagsAttribute) & kLevelZeroFlag)) {
            node->AddChild(self->Face());
            return;
        }
    }
    if (self->mAllOptionsShown && self->mOwner && self->mOwner->ObjectKind() == kPersonKind &&
        static_cast<cITSSGSystem *>(GetCachedStateService())->GetRenderInsideVisibleObjects() != 0 &&
        static_cast<cITSMainToolbar *>(GetCachedSingletonB())->PanelMode() != kHeldViewMode) {
        for (cICompositionTreeNode *at = node; at; at = at->GetParent()) {
            if (!at->TestFlag(kBoundTreeFlag)) continue;
            if (at->TestFlag(kBoundBranchFlag)) nGZSceneGraph::SetBoundFlagInTree(self->Face(), 1, 0, 0, ~0u, ~0u);
            break;
        }
        node->AddChild(self->Face());
        return;
    }
    levels->AddChildNode(node, self->Face());
    if (!self->mAllOptionsShown || !self->mOwner) return;
    if (self->mOwner->ObjectKind() != kPersonKind) {
        if (!HasFlag4bKind93(container->GetOwner())) return;
        if (!self->mOwner->IsSlotBlocked1B() && !IsTreeBoundObject(self->mOwner)) return;
    }
    ifaces::cTSObject *const owner = container->GetOwner();
    if (!owner || !InWorld(worldsvc::GetWorldDB(), owner)) return;
    if (LevelAnswers(levels, owner) || (owner->GetAttribute(kSceneFlagsAttribute) & kLevelZeroFlag))
        nGZSceneGraph::SetBoundFlagInTree(self->Face(), 1, 0, 0, ~0u, ~0u);
}

bool __cdecl HasShadowSubset(cIGZUnknown *node)
{
    for (const char *subset : kShadowSubsets)
        if (FindSubsetMaterial(node, subset)) return true;
    return false;
}

// ---- helpers ----

int32_t __fastcall cObjectPlacementBodies::HeldObjectCount(void *object, void *)
{
    ifaces::cTSObject *const owner = static_cast<cObjectMembers *>(object)->mOwner;
    return owner ? static_cast<int32_t>(owner->GetSlotCount()) : 0;
}

// The held object's cIObject, released before it is returned (its holder keeps it).
cIObject *__fastcall cObjectPlacementBodies::HeldObjectAt(void *object, void *, int32_t index)
{
    cIObject *held = nullptr;
    void *const holder = reinterpret_cast<void *>(static_cast<cObjectMembers *>(object)->mOwner->GetSlotObject(index));
    if (holder) HolderObject(holder, &held);
    if (held) static_cast<cIEdithObjectAggregate *>(held)->Release();
    return held;
}

void __fastcall cObjectPlacementBodies::LoadOnce(void *object, void *)
{
    auto *const self = static_cast<cObjectMembers *>(object);
    if (self->mLoaded) return;
    self->Face()->UpdateRoom();
    CreateShadow(object, nullptr);
    PassObjectIdToHeld(object, nullptr);
    self->mLoaded = 1;
}

// The owner's shadow type is cached first; a shadow is made only when the object gets a mode.
void __fastcall cObjectPlacementBodies::CreateShadow(void *object, void *)
{
    auto *const self = static_cast<cObjectMembers *>(object);
    self->mShadowType = static_cast<int16_t>(self->mOwner->GetAttribute(kShadowTypeAttribute));
    const int32_t mode = ShadowMode(object, nullptr);
    if (mode == kNoShadow) return;
    cIGZCOM *const com = GZCOM();
    if (cIShadow *const old = self->mShadow) {
        self->mShadow = nullptr;
        old->Release();
    }
    com->GetClassObject(cShadow::kClass, cShadow::kIid, reinterpret_cast<void **>(&self->mShadow));
    self->mShadow->Init();
    self->mShadow->SetMode(mode);
    self->mShadow->SetObject(reinterpret_cast<cIGZUnknown *>(self->Face()));
}

// A person: 1. A wall object (kinds 8-12): the subset shadow (3) when it has a shadow subset (before the load step)
// or a shadow (after). Anything else: none unless it may cast one; 3 when the owner's slots 189 and 144 both say so
// or its shadow type is 2, 4 for type 3, else 2.
int32_t __fastcall cObjectPlacementBodies::ShadowMode(void *object, void *)
{
    auto *const self = static_cast<cObjectMembers *>(object);
    ifaces::cTSObject *const owner = self->mOwner;
    switch (owner->ObjectKind()) {
    case kPersonKind:
        return kPersonShadow;
    case 8:
    case 9:
    case 10:
    case 11:
    case 12:
        if (!self->mLoaded)
            return HasShadowSubset(reinterpret_cast<cIGZUnknown *>(self->Face())) ? kSubsetShadow : kNoShadow;
        return self->mShadow ? kSubsetShadow : kNoShadow;
    default:
        if (!self->mCastsShadow) return kNoShadow;
        if (owner->UnidentifiedSlot189() && owner->UnidentifiedSlot144()) return kSubsetShadow;
        if (self->mShadowType == 2) return kSubsetShadow;
        return self->mShadowType == 3 ? kType3Shadow : kObjectShadow;
    }
}

// A person's object id, to each object it holds (their slot 109, SetHolderId).
void __fastcall cObjectPlacementBodies::PassObjectIdToHeld(void *object, void *)
{
    ifaces::cTSObject *const owner = static_cast<cObjectMembers *>(object)->Face()->GetOwner();
    if (!owner || owner->ObjectKind() != kPersonKind) return;
    const uint16_t id = owner->GetObjectId();
    const int32_t count = static_cast<int32_t>(owner->GetSlotCount());
    for (int32_t i = 0; i < count; ++i) {
        void *const holder = reinterpret_cast<void *>(owner->GetSlotObject(i));
        if (!holder) continue;
        cIObject *held = nullptr;
        if (HolderObject(holder, &held)) held->SetHolderId(id);
        if (held) static_cast<cIEdithObjectAggregate *>(held)->Release();
    }
}

// The cache is compared with the world transform of the person's root bone (FindRootBone), or of the person itself
// when it has none; it and the shadow follow when the translation or the rotation (as a quaternion) moved by more than
// 0.02.
void __fastcall cObjectPlacementBodies::UpdateTransform(void *object, void *)
{
    auto *const self = static_cast<cObjectMembers *>(object);
    if (self->mOwner->ObjectKind() != kPersonKind) return;
    void *component = nullptr;
    if (!self->Aggregate()->QueryInterface(kComponentIid, &component) ||
        static_cast<int32_t>(As<ifaces::cIPerson>(component)->GetSimPerson()->BodyKind()) != 0) {
        cITransformNode *node =
            static_cast<cITransformNode *>(FindRootBone(reinterpret_cast<cIGZUnknown *>(self->Face())));
        if (!node) node = self->Face();
        const nGZSceneGraph::cRigidTransform world = node->GetWorldTransform();
        if (Distance<3>(self->mTransform.Translation(), world.Translation()) > kMoved ||
            Distance<4>(self->mTransform.Rotation(), world.Rotation()) > kMoved) {
            self->mTransform = world;
            if (cIShadow *const shadow = self->mShadow) shadow->Refresh();
        }
    }
    if (component) ReleaseThroughBase(component);
}

// The mode is set again (or the shadow disabled, when it comes out none) only when something changed. The shadow then
// shows unless the shadow type is 1, the object's +0x82 is clear, or the owner's attribute 0x2a has bit 13; a held
// object's shows only when, outside and not as the subset shadow, its holder's does; an owner of kind 0x13 never.
void __fastcall cObjectPlacementBodies::UpdateShadowMode(void *object, void *)
{
    auto *const self = static_cast<cObjectMembers *>(object);
    if (self->mDirty || static_cast<int16_t>(self->mOwner->GetAttribute(kShadowTypeAttribute)) != self->mShadowType) {
        self->mShadowType = static_cast<int16_t>(self->mOwner->GetAttribute(kShadowTypeAttribute));
        const int32_t mode = PlacedShadowMode(object, nullptr);
        if (mode == kNoShadow) {
            self->mDirty = 0;
            self->mShadow->SetEnabled(0);
            return;
        }
        self->mShadow->SetMode(mode);
        self->mDirty = 0;
    }
    uint8_t enabled = 0;
    if (self->mShadowType != 1 && self->mAllOptionsShown &&
        !(self->mOwner->GetAttribute(kFlagsAttribute) & kIgnoreShadowFlag)) {
        enabled = 1;
        if (self->Face()->HasHolderId()) {
            enabled = 0;
            if (self->mOutside && self->mShadow->Mode() != kSubsetShadow) {
                if (void *const holder = DesignMode::ObjectById(static_cast<int16_t>(self->Face()->GetHolderId()))) {
                    cIObject *held = nullptr;
                    if (HolderObject(holder, &held)) enabled = held->IsShadowEnabled();
                    if (held) static_cast<cIEdithObjectAggregate *>(held)->Release();
                }
            }
        }
    }
    if (self->mOwner->ObjectKind() == kNoShadowKind) enabled = 0;
    self->mShadow->SetEnabled(enabled);
}

int32_t __fastcall cObjectPlacementBodies::PlacedShadowMode(void *object, void *)
{
    auto *const self = static_cast<cObjectMembers *>(object);
    const int32_t mode = ShadowMode(object, nullptr);
    if (self->mShadowType == 1) return kNoShadow;
    if (mode != kObjectShadow) return mode;
    const bool held = self->Face()->HasHolderId();
    if (self->mOutside) return !held ? kObjectShadow : HeldObjectShadowEnabled() ? kType3Shadow : kNoShadow;
    return held ? kNoShadow : kSubsetShadow;
}

// ---- cIObject slots ----

// In a container's slot: the object goes under the container's node named for the slot (the slot's entry's id, named
// by the container's slot 82), at the slot's position (slot 78), turned by its facing less the node's. In the world:
// under the scene at its level, at its owner's attributes. In neither: off its parent, at the origin, unturned.
void __fastcall cObjectPlacementBodies::SyncPlacement(void *face, void *, uint8_t apply)
{
    cObjectMembers *const self = cObjectMembers::FromFace(face);
    if (!self->Face()->GetOwner()) return;
    OwnerPlacement where;
    where.position[0] = where.position[1] = 0;
    self->Face()->GetOwner()->GetCellPosition(where.position, &where.level, &where.container, &where.slot,
                                              &where.inWorld);
    ifaces::cTSObject *const container = where.container;
    const bool inContainer = container && where.slot >= 0 && where.slot < static_cast<int32_t>(container->GetSlotCount());
    if (!where.inWorld && !inContainer) {
        if (nGZSceneGraph::cICompositionTreeNode *const parent = self->Face()->GetParent())
            parent->RemoveChild(FaceOrNull(face));
        const float origin[3] = {0.0f, 0.0f, 0.0f};
        float rotation[4];
        self->Face()->SetTransformParts(origin, simgeom::NotchQuaternion(rotation, 0));
        return;
    }

    cITransformNode *attach = nullptr; // counted
    float position[3] = {0.0f, 0.0f, 0.0f};
    if (inContainer) {
        void *const entry = container->GetSlot(int32_t(where.slot));
        void *const id = As<ifaces::cITSRoutingSlot>(entry)->GetSlotData();
        cRZString name;
        const char *nodeName = nullptr;
        if (container->GetSlotName(id, 0, &name, 0)) nodeName = name.ToChar();
        cIObject *containerObject = nullptr;
        if (container->QueryModelInterface(kObjectKind, cIObject::kIid, reinterpret_cast<void **>(&containerObject))) {
            if (cITransformNode *const node = containerObject->FindNamedNode(nodeName)) {
                node->AddRef();
                attach = node;
            }
        }
        float at[3];
        const float *const slotPosition = container->GetSlotPosition(at, int32_t(where.slot));
        for (int i = 0; i != 3; ++i) position[i] = slotPosition[i];
        if (self->Face()->GetParent() && self->Face()->GetParent() != attach)
            self->Face()->GetParent()->RemoveChild(FaceOrNull(face));
        if (containerObject) static_cast<cIEdithObjectAggregate *>(containerObject)->Release();
    } else if (self->Face()->GetParent()) {
        // In the world: off any parent that is not the scene's node for its level.
        cISceneManager *const scene = Scene();
        nGZSceneGraph::cICompositionTreeNode *const parent = self->Face()->GetParent();
        if (parent != static_cast<nGZSceneGraph::cICompositionTreeNode *>(scene->FrameNode(where.level - 1)))
            self->Face()->GetParent()->RemoveChild(FaceOrNull(face));
    }

    const uint16_t facing = self->Face()->GetOwner()->GetAttribute(kFacingAttribute);
    nGZSceneGraph::cICompositionTreeNode *const parent = self->Face()->GetParent();
    float rotation[4];
    if (!attach) {
        if (!parent) Scene()->AddNodeToFrame(FaceOrNull(face), where.level - 1);
        if (!apply) return;
        self->Face()->SettleOnGround();
        self->Primary()->ApplyTranslationAttributes();
        if (self->mShadow) self->mShadow->Refresh();
        self->Face()->SetRotation(simgeom::NotchQuaternion(rotation, facing));
        self->Primary()->ApplyRotationAttribute();
        return;
    }
    if (!parent) {
        Scene()->AddChildNode(attach, FaceOrNull(face));
        AttachCutout(self, nullptr, attach);
    }
    if (apply) {
        self->Face()->SetTranslation(position);
        self->Primary()->ApplyTranslationAttributes();
        const nGZSceneGraph::cRigidTransform world = attach->GetWorldTransform();
        float quaternion[4];
        for (int i = 0; i != 4; ++i) quaternion[i] = world.Rotation()[i];
        float angles[3];
        const uint16_t notch = static_cast<uint16_t>(worldmath::AngleToNotch(QuaternionAngles(angles, quaternion)[2]));
        self->Face()->SetRotation(worldmath::FacingQuaternion(rotation, int32_t(facing) - int32_t(notch)));
        self->Primary()->ApplyRotationAttribute();
    }
    attach->Release();
}

void __fastcall cObjectPlacementBodies::ResetRootTransform(void *face, void *)
{
    cITransformNode *const translation = nGZSceneGraph::FindNodeByName("root_trans", FaceOrNull(face), kSkipFlags);
    if (!translation) return;
    const float zero[3] = {0.0f, 0.0f, 0.0f};
    translation->SetTranslation(zero);
    cITransformNode *const rotation = nGZSceneGraph::FindNodeByName("root_rot", translation, kSkipFlags);
    if (!rotation) return;
    const float identity[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    rotation->SetRotation(identity);
}

void __fastcall cObjectPlacementBodies::Update(void *face, void *)
{
    cObjectMembers *const self = cObjectMembers::FromFace(face);
    if (self->mShown) nTSSG::cObjectBonesBodies::UpdateShownBones(self, nullptr);
    if (!self->mNeedsRefresh) {
        UpdateTransform(self, nullptr);
    } else {
        self->Face()->Refresh();
        self->mNeedsRefresh = 0;
    }
    if (self->mShown && self->mShadow) {
        UpdateShadowMode(self, nullptr);
        self->mShadow->Update();
    }
}

// The node is counted while it is found, then released: the answer is uncounted.
cITransformNode *__fastcall cObjectPlacementBodies::FindNamedNode(void *face, void *, const char *name)
{
    if (!name) return FaceOrNull(face);
    cITransformNode *const node = nGZSceneGraph::FindNodeByName(name, FaceOrNull(face), kSkipFlags);
    if (node) node->AddRef();
    if (node) node->Release();
    return node;
}

void __fastcall cObjectPlacementBodies::ForEachSkinExtension(void *face, void *, const char *material, const char *subset,
                                                              uint32_t force)
{
    using nGZSceneGraph::cISkinExtension;
    for (cISkinExtension *extension = nGZSceneGraph::NextSkinExtension(FaceOrNull(face), nullptr); extension;
         extension = nGZSceneGraph::NextSkinExtension(FaceOrNull(face), extension)) {
        cObjectMembers::FromFace(face)->Face()->ApplySkinMaterial(
            extension, material, subset, static_cast<uint8_t>(force));
    }
}

// The room is the partitions' level at the bounding box's centre (the object's primary slot 12 may answer its own);
// with the world's outside support there it is kept, and when either changed the held objects update theirs.
void __fastcall cObjectPlacementBodies::UpdateRoom(void *face, void *)
{
    cObjectMembers *const self = cObjectMembers::FromFace(face);
    const nGZSceneGraph::cBoundBox box = self->Face()->GetBoundBox();
    float centre[3];
    for (int i = 0; i != 3; ++i) centre[i] = (box.mMax[i] - box.mMin[i]) * 0.5f + box.mMin[i];
    nTSWorld::WorldPoint tile{};
    worldheights::WithLevelOfGround(&tile, centre);
    auto *const partitions = As<cIPartitionManager>(worldsvc::CachedWorldDB()->GetPartitions());
    int16_t room = static_cast<int16_t>(partitions->GetLevelAt(&tile, 0, 0));
    int32_t ownRoom = 0;
    if (self->Primary()->GetSkySampleKey(&ownRoom)) room = static_cast<int16_t>(ownRoom);
    auto *const outsideSupport =
        static_cast<nTSWorld::cIWorldOutsideSupport *>(worldsvc::CachedWorldDB()->GetOutsideSupport());
    const uint8_t support = outsideSupport->IsOutsideAt(&tile);
    // (the stored bytes are compared as they are: a stored 2 differs from either answer)
    const uint8_t outside = room == 0 ? 1 : 0;
    if (outside == self->mOutside && support == self->mOutsideSupport) return;
    self->mOutsideSupport = support;
    self->mOutside = outside;
    self->mDirty = 1;
    ifaces::cTSObject *const owner = self->Face()->GetOwner();
    if (!owner) return;
    const int32_t count = static_cast<int32_t>(owner->GetSlotCount());
    for (int32_t i = 0; i < count; ++i) {
        void *const holder = reinterpret_cast<void *>(owner->GetSlotObject(i));
        if (!holder) continue;
        cIObject *held = nullptr;
        if (HolderObject(holder, &held)) held->UpdateRoom();
        if (held) static_cast<cIEdithObjectAggregate *>(held)->Release();
    }
}

void __fastcall cObjectPlacementBodies::Show(void *face, void *)
{
    cObjectMembers *const self = cObjectMembers::FromFace(face);
    if (self->mShadow) self->mShadow->Show();
    if (cITSEffectsExtension *const effects = EffectsExtension(FaceOrNull(face))) {
        effects->SetHidden(self->mFullyShown == 0);
        effects->SetSuspended(0);
    }
    self->mShown = 1;
    PassToHeld<&cIObject::Show>(self);
}

void __fastcall cObjectPlacementBodies::Hide(void *face, void *)
{
    cObjectMembers *const self = cObjectMembers::FromFace(face);
    PassToHeld<&cIObject::Hide>(self);
    if (cITSEffectsExtension *const effects = EffectsExtension(FaceOrNull(face))) {
        effects->SetHidden(1);
        effects->SetSuspended(1);
    }
    if (self->mShadow) self->mShadow->Hide();
    self->mShown = 0;
}

// Back onto the owner's position: x and y kept, the height the owner's own (its slot 44) above where the object stands
// there (ObjectHeightAt at the owner's position and facing), or that height alone for an owner whose attribute 0x2a has
// bit 7 (as MoveTo); then the "post_trans" node follows. The owner is not null-checked (as the original).
void __fastcall cObjectPlacementBodies::SettleOnGround(void *face, void *)
{
    cObjectMembers *const self = cObjectMembers::FromFace(face);
    ifaces::cTSObject *const owner = self->Face()->GetOwner();
    nTSWorld::WorldPoint position;
    As<ifaces::cTSObject>(owner)->GetDefinitionKey(&position); // the owner's position (into the buffer)
    int32_t facing = owner->GetFacingNotch();
    const float ground = worldheights::ObjectHeightAt(owner, &position.x, &facing);
    const float height = owner->GetStandingHeight();
    const bool absolute = static_cast<int8_t>(owner->GetAttribute(kFlagsAttribute)) < 0;
    const nGZSceneGraph::cRigidTransform local = self->Face()->GetLocalTransform();
    float translation[3] = {local.Translation()[0], local.Translation()[1], height};
    if (!absolute) translation[2] = height + ground;
    self->Face()->SetTranslation(translation);
    MovePostTransform(self, nullptr, reinterpret_cast<const float *>(&position), translation[2]);
}

// An owner whose attribute 0x2a has bit 14, standing on level 0 where the terrain is above the ground height, is raised
// to the terrain: x and y kept. False only when it was considered and the ground is at or above the terrain; true
// otherwise (moved or not). The owner and the terrain are not null-checked (as the original).
uint8_t __fastcall cObjectPlacementBodies::RaiseToTerrain(void *face, void *)
{
    cObjectMembers *const self = cObjectMembers::FromFace(face);
    ifaces::cTSObject *const owner = self->Face()->GetOwner();
    if ((owner->GetAttribute(kFlagsAttribute) & kFollowsTerrainFlag) == 0) return 1;
    nTSWorld::WorldPoint position;
    As<ifaces::cTSObject>(owner)->GetDefinitionKey(&position);
    if (position.level != 0) return 1;
    // The terrain's cIWorldTerrain face (nTSWorld::cWorldTerrain at +8): slot 11 is 0x804b60 (ret 8: the two floats).
    const float terrain = worldsvc::GetWorldDB()->GetTerrain()->GetHeightAt(position.x, position.y);
    const float ground = static_cast<float>(worldheights::GroundHeightAt(&position));
    if (ground >= terrain) return 0; // a NaN on either side compares false: it goes on to move
    const nGZSceneGraph::cRigidTransform local = self->Face()->GetLocalTransform();
    const float translation[3] = {local.Translation()[0], local.Translation()[1], terrain};
    self->Face()->SetTranslation(translation);
    return 1;
}

// ---- cIPlaceable slots ----

// The rotation is the facing's notch made relative to the parent's world rotation; the footprint is taken out first and
// put back at the owner's position and the new facing when the owner's placement allows it there.
void __fastcall cObjectPlacementBodies::SetFacing(void *placeable, void *, const int32_t *facing, uint32_t)
{
    cObjectMembers *const self = FromPlaceable(placeable);
    const bool footprint = OwnerHasFootprint(self->Face());
    if (footprint) self->Primary()->UnplaceFootprint(self->mPlacedPosition, &self->mPlacedFacing, 0);
    nGZSceneGraph::cRigidTransform frame = {{0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f}};
    if (self->Face()->GetParent()) frame = self->Face()->GetParent()->GetWorldTransform();
    float notched[4];
    simgeom::NotchQuaternion(notched, static_cast<uint16_t>(FacingPointerToNotch(facing)));
    float rotation[4];
    for (int i = 0; i != 4; ++i) rotation[i] = notched[i];
    const float *const relative = RelativeRotation(rotation, frame.Rotation());
    float applied[4];
    for (int i = 0; i != 4; ++i) applied[i] = relative[i];
    self->Face()->SetRotation(applied);
    self->Primary()->ApplyRotationAttribute();
    self->mNeedsRefresh = 1;
    if (!self->Face()->GetOwner() || !footprint) return;
    const float size = self->Face()->GetOwner()->GetStandingHeight();
    if (!PlacementAllowsFacing(self->Face()->GetOwner(), facing, size)) return;
    float position[3];
    self->Face()->GetOwner()->GetDefinitionKey(position); // the owner's position (into the buffer)
    self->Primary()->PlaceFootprint(position, facing, 1, 0);
}

// To the world point (its x and y; the height where the object stands there, ObjectPositionAt, plus `height`, or
// `height` alone for an owner whose attribute 0x2a says so), relative to the parent's world position. An object with
// no parent goes under the scene at the point's level (level 0 for an owner with flag 0x40 in attribute 0x62).
void __fastcall cObjectPlacementBodies::MoveTo(void *placeable, void *, const float *point, float height, uint32_t)
{
    cObjectMembers *const self = FromPlaceable(placeable);
    const bool footprint = OwnerHasFootprint(self->Face());
    if (footprint) self->Primary()->UnplaceFootprint(self->mPlacedPosition, &self->mPlacedFacing, 0);
    float base[3] = {0.0f, 0.0f, 0.0f};
    if (self->Face()->GetParent()) {
        const nGZSceneGraph::cRigidTransform frame = self->Face()->GetParent()->GetWorldTransform();
        for (int i = 0; i != 3; ++i) base[i] = frame.Translation()[i];
    }
    int32_t ownerFacing = self->Face()->GetOwner()->GetFacingNotch();
    float at[3];
    worldheights::ObjectPositionAt(at, self->Face()->GetOwner(), point, &ownerFacing);
    float translation[3];
    for (int i = 0; i != 3; ++i) translation[i] = at[i] - base[i];
    if (!self->Face()->GetOwner()) return;
    if (static_cast<int8_t>(self->Face()->GetOwner()->GetAttribute(kFlagsAttribute)) < 0)
        translation[2] = height;
    else
        translation[2] = translation[2] + height;
    self->Face()->SetTranslation(translation);
    self->Primary()->ApplyTranslationAttributes();
    MovePostTransform(self, nullptr, point, translation[2]);
    if (!self->Face()->GetParent()) {
        const bool levelZero = (self->Face()->GetOwner()->GetAttribute(kSceneFlagsAttribute) & kLevelZeroFlag) != 0;
        cIObject *const node = PlaceableFaceOrNull(placeable);
        Scene()->AddNodeToFrame(node, levelZero ? 0 : PointLevel(point));
        if (self->mLoaded) self->Face()->Show();
    }
    if (self->mLoaded) self->mNeedsRefresh = 1;
    if (footprint) {
        const float size = self->Face()->GetOwner()->GetStandingHeight();
        if (PlacementAllowsPoint(self->Face()->GetOwner(), point, size))
            self->Primary()->PlaceFootprint(point, &ownerFacing, 1, 0);
    }
    // The owner is not null-checked here (as the original): it answered above.
    if (self->mOwner->GetAttribute(kMoveTypeAttribute) != kAnnouncedMoveType) return;
    cRZMessage2Standard *const message = new cRZMessage2Standard;
    if (message) message->AddRef();
    HeldMessage held(message);
    // ORIGINAL-BUG: a failed allocation is not checked here: the null message is called.
    message->SetType(kMovedMessage);
    message->SetData1(static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(self->mOwner->GetObjectId()))));
    // receiver: the message server (cIGZMessageServer2), post (not null-checked, as the original)
    As<ifaces::cIGZMessageServer2>(GetCachedMessageServer())->MessagePost(message, false);
}

// Off any parent first (Unplace), then at the slot's position, unturned, under the container's node named for the slot
// (or the container itself when it has none), its word 108 the container person's id or the container's own word 108.
void __fastcall cObjectPlacementBodies::PutInContainerSlot(void *placeable, void *, ifaces::cTSObject *container,
                                                           int32_t slot, uint32_t)
{
    if (slot < 0 || slot >= static_cast<int32_t>(container->GetSlotCount())) return;
    cObjectMembers *const self = FromPlaceable(placeable);
    (void)container->GetName(); // called and discarded by original 0x25fc20 (verified in difftest trace)
    if (self->Face()->GetParent()) static_cast<cIPlaceable *>(placeable)->Unplace();
    float at[3];
    container->GetSlotPosition(at, slot);
    nGZSceneGraph::cRigidTransform transform = {{at[0], at[1], at[2], 0.0f, 0.0f, 0.0f, 1.0f}}; // 0xda8660
    self->Face()->SetTransform(&transform);
    self->Primary()->ApplyTranslationAttributes();
    self->Primary()->ApplyRotationAttribute();
    cIObject *containerObject = nullptr;
    container->QueryModelInterface(kObjectKind, cIObject::kIid, reinterpret_cast<void **>(&containerObject));
    {
        cRZString name;
        const char *nodeName = nullptr;
        void *const id = As<ifaces::cITSRoutingSlot>(container->GetSlot(slot))->GetSlotData();
        if (container->GetSlotName(id, 0, &name, 0)) nodeName = name.ToChar();
        // The container's object is not null-checked (as the original): a container answers it.
        cITransformNode *const node = containerObject->FindNamedNode(nodeName);
        if (node) node->AddRef();
        if (node) {
            HangUnderSlotNode(self, nullptr, node, containerObject);
            AttachCutout(self, nullptr, node);
        } else {
            cIObject *const child = PlaceableFaceOrNull(placeable);
            Scene()->AddChildNode(containerObject, child);
        }
        if (container->ObjectKind() == kPersonKind)
            self->Face()->SetHolderId(container->GetObjectId());
        else if (containerObject->HasHolderId())
            self->Face()->SetHolderId(containerObject->GetHolderId());
        else
            self->Face()->ClearHolderId();
        self->Face()->Show();
        self->mNeedsRefresh = 1;
        if (node) node->Release();
    }
    if (containerObject) static_cast<cIEdithObjectAggregate *>(containerObject)->Release();
}

// The footprint taken out; off the parent (keeping the world transform), hidden, the container's cutout taken back
// when the parent is in another object; the placed position and facing reset.
void __fastcall cObjectPlacementBodies::Unplace(void *placeable, void *)
{
    cObjectMembers *const self = FromPlaceable(placeable);
    self->Primary()->UnplaceFootprint(self->mPlacedPosition, &self->mPlacedFacing, 0);
    self->Face()->ClearHolderId();
    nGZSceneGraph::cICompositionTreeNode *const parent = self->Face()->GetParent();
    if (parent) parent->AddRef();
    if (parent) {
        cIObject *found = nullptr;
        NearestOfKind(&found, parent, cIObject::kIid);
        cIObject *const holder = found;
        if (holder) static_cast<cIEdithObjectAggregate *>(holder)->AddRef();
        if (found) static_cast<cIEdithObjectAggregate *>(found)->Release();
        if (holder) DetachCutout(self, nullptr, parent);
        const nGZSceneGraph::cRigidTransform world = self->Face()->GetWorldTransform();
        parent->RemoveChild(PlaceableFaceOrNull(placeable));
        self->Face()->SetTransform(&world);
        self->Face()->Hide();
        if (self->mOwner && self->mOwner->NotifiesWorldOnUnplace()) nTSSG::SendWorldChangedMessage();
        if (holder) static_cast<cIEdithObjectAggregate *>(holder)->Release();
    }
    self->mPlacedPosition[0] = self->mPlacedPosition[1] = kUnplacedCoordinate;
    self->mPlacedPosition[2] = 0.0f;
    self->mPlacedFacing = kUnplacedFacing;
    if (parent) parent->Release();
}

// ---- aggregate slots ----

void __fastcall cObjectPlacementBodies::SetEdithObject(void *aggregate, void *, cIGZUnknown *object)
{
    cObjectMembers *const self = FromAggregate(aggregate);
    if (ifaces::cTSObject *const old = self->mOwner) {
        self->mOwner = nullptr;
        old->Release();
    }
    if (object) object->QueryInterface(kEdithObjectIid, reinterpret_cast<void **>(&self->mOwner));
}

uint8_t __fastcall cObjectPlacementBodies::QueryEdithObject(void *aggregate, void *, uint32_t iid, void **out)
{
    ifaces::cTSObject *const owner = FromAggregate(aggregate)->mOwner;
    return owner ? owner->QueryInterface(iid, out) : 0;
}

uint8_t __fastcall cObjectPlacementBodies::PlaceAndApply(void *aggregate, void *, uint32_t)
{
    FromAggregate(aggregate)->Face()->SyncPlacement(1);
    return 0;
}

void __fastcall cObjectPlacementBodies::EnsureLoaded(void *aggregate, void *)
{
    cObjectMembers *const self = FromAggregate(aggregate);
    if (!self->mLoaded) LoadOnce(self, nullptr);
}

void __fastcall cObjectPlacementBodies::Activate(void *aggregate, void *, uint32_t)
{
    cObjectMembers *const self = FromAggregate(aggregate);
    if (self->mLoaded) return;
    self->Face()->SyncPlacement(0);
    LoadOnce(self, nullptr);
    ifaces::cTSObject *const owner = self->Face()->GetOwner();
    if (owner && owner->IsAvailable())
        self->Face()->Show();
    else
        self->Face()->Hide();
}

// ---- aggregate slots, lane 261125s: the owner's flags, the object's state to and from a file ref ----

namespace {

// The two object GUIDs (the owner's object info's GetDataId) SetOwnerFlags marks with bit 1.
constexpr uint32_t kFlaggedGuidA = 0xf37e5ae0, kFlaggedGuidB = 0x0cbbe10e;
constexpr uint32_t kGuidFlag = 2, kKind8Or9Flag = 4, kPersonFlag = 8;
constexpr uint32_t kRecordIid = 0x3b2271c0; // cITSPersistDBRecord, as the persist system hands it out

ifaces::cITSPersistSystem *PersistSystem()
{
    return static_cast<ifaces::cITSPersistSystem *>(CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>());
}

// A record the bodies hold, released when they are done (or unwound).
struct HeldRecord {
    ifaces::cITSPersistDBRecord *record = nullptr;
    HeldRecord() = default;
    HeldRecord(const HeldRecord &) = delete;
    HeldRecord &operator=(const HeldRecord &) = delete;
    ~HeldRecord()
    {
        if (record) reinterpret_cast<cIGZUnknown *>(record)->Release();
    }
    void **Out() { return reinterpret_cast<void **>(&record); }
};

// The node whose tag the file-ref bodies ask for first (the answer is unused): the cIObject face, null for a null object.
void AskNodeTag(void *aggregate)
{
    cIObject *const face = aggregate == reinterpret_cast<void *>(kAggregateFace) ? nullptr : FromAggregate(aggregate)->Face();
    nGZSceneGraph::GetNodeTag(face);
}

} // namespace

void __fastcall cObjectPlacementBodies::SetOwnerFlags(void *aggregate, void *)
{
    cObjectMembers *const self = FromAggregate(aggregate);
    if (!self->Face()->GetOwner()) return;
    const uint32_t guid = self->Face()->GetOwner()->GetObjectInfo()->GetDataId();
    if (guid == kFlaggedGuidA || guid == kFlaggedGuidB) self->mFlags |= kGuidFlag;
    if (self->Face()->GetOwner()->IsKind8Or9()) self->mFlags |= kKind8Or9Flag;
    if (self->Face()->GetOwner()->ObjectKind() == kPersonKind) self->mFlags |= kPersonFlag;
}

uint8_t __fastcall cObjectPlacementBodies::LoadFromFileRef(void *aggregate, void *, cITSObjectFileRef *fileRef)
{
    cObjectMembers *const self = FromAggregate(aggregate);
    AskNodeTag(aggregate);
    const uint16_t id = self->Face()->GetOwner()->GetObjectId();
    HeldRecord held;
    if (PersistSystem()->OpenRecordFromFileRef(fileRef, kObjectKind, id, kRecordIid, held.Out(), nullptr))
        self->Primary()->ReadFromStream(held.record->GetIStream());
    return 1;
}

uint8_t __fastcall cObjectPlacementBodies::SaveToFileRef(void *aggregate, void *, cITSObjectFileRef *fileRef)
{
    cObjectMembers *const self = FromAggregate(aggregate);
    AskNodeTag(aggregate);
    HeldRecord held;
    ifaces::cITSPersistSystem *const persist = PersistSystem();
    persist->CreateRecord(kRecordIid, held.Out()); // its answer unchecked, as in the original
    void *const stream = held.record->GetOStream();
    // The shadow's own materials while the object writes itself, its shadow materials again after.
    if (self->mShadow) self->mShadow->RestoreMaterials();
    self->Primary()->WriteToStream(static_cast<ifaces::cIGZOStream *>(stream));
    if (self->mShadow) self->mShadow->ApplyMaterialsAgain();
    const uint16_t id = self->Face()->GetOwner()->GetObjectId();
    persist->CommitRecordToFileRef(fileRef, held.record, kObjectKind, id, nullptr);
    return 1;
}

// ---- aggregate slots, lane 261126a: the model loaded or queued, the object taken apart ----

namespace {

constexpr uint16_t kModelNameTable = 0x85;   // the string table (instance) of the object model names
constexpr uint32_t kModelNameAttribute = 0;  // the owner's attribute naming its entry in that table (0: none)
constexpr uint32_t kTrackerIid = 0x5a6216f6; // cIEdithMTObject: the multi-tile tracker a forwarding owner answers
// The owner kinds whose model always waits for the object module (with a forwarding owner).
constexpr int32_t kQueuedKinds[] = {10, 9, 8, 12};

// The cached scene graph system (nTSSG::cTSSGSystem), filled on first use.
cITSSGSystem *System() { return static_cast<cITSSGSystem *>(GetCachedStateService()); }
bool HasModel(cITSSGSystem *system, const char *name, const uint32_t *group)
{
    return system->HasModel(name, group);
}
cIObjectModule *ObjectModule(cITSSGSystem *system)
{
    return static_cast<cIObjectModule *>(system->GetUnidentifiedC0());
}

// A string-table text, destroyed at the end of its scope (as a cRZString).
struct TableText {
    union {
        cTSString value;
    };
    TableText(uint16_t entry, uint32_t group)
    {
        value.Construct(kModelNameTable, entry, group, 1, cTSString::kStringTableType);
    }
    ~TableText() { value.Destruct(); }
    TableText(const TableText &) = delete;
    TableText &operator=(const TableText &) = delete;
};
// The tracker the owner answers (counted), released at the end of its scope.
struct HeldTracker {
    ifaces::ObjectTracker *tracker = nullptr;
    HeldTracker() = default;
    HeldTracker(const HeldTracker &) = delete;
    HeldTracker &operator=(const HeldTracker &) = delete;
    ~HeldTracker()
    {
        if (tracker) tracker->Release();
    }
};

// The object's face as the aggregate bodies pass it on: null for a null object (`this` = 0x13c).
cIObject *AggregateFaceOrNull(void *aggregate)
{
    return aggregate == reinterpret_cast<void *>(kAggregateFace) ? nullptr : FromAggregate(aggregate)->Face();
}

} // namespace

bool __cdecl ModelName(cRZString *out, ifaces::cTSObject *object)
{
    out->mString.clear();
    uint16_t entry = object->GetAttribute(kModelNameAttribute);
    if (entry == 0) {
        entry = static_cast<uint16_t>(As<ifaces::cITSObjectSelector>(object->GetObjectInfo())->GetDefinitionFieldCC());
        if (entry == 0) return false;
    }
    // receiver: none (no RTTI class; nothing pushed, as Construct's `ret 0x14` takes exactly the five pushes after it)
    const uint32_t group = As<ifaces::cTSBehavior>(object->GetTreeOwner())->GetPrivateGroup();
    {
        TableText text(uint16_t(entry + 1), group);
        out->AsInterface()->Copy(*text.value.mString.AsInterface());
    }
    reinterpret_cast<cRZIniStringHelpers *>(out)->TrimBoth();
    return true;
}

void __fastcall cObjectPlacementBodies::LoadOrQueueModel(void *aggregate, void *)
{
    cObjectMembers *const self = FromAggregate(aggregate);
    bool queue = false;
    ifaces::cTSObject *const owner = self->Face()->GetOwner();
    if (owner && owner->ForwardsPrimitives()) {
        HeldTracker held;
        // Unchecked, as in the original: an owner that forwards its primitives is a multi-tile part, which has one.
        owner->QueryInterface(kTrackerIid, reinterpret_cast<void **>(&held.tracker));
        if (static_cast<void *>(held.tracker) != static_cast<void *>(held.tracker->GetHost())) {
            const int32_t kind = owner->ObjectKind();
            for (const int32_t queued : kQueuedKinds)
                if (kind == queued) queue = true;
            if (!queue) {
                cRZString name;
                ifaces::cTSObject *const main = held.tracker->GetHost()->GetMainObject();
                if (ModelName(&name, main)) {
                    const uint32_t group = As<ifaces::cITSObjectSelector>(main->GetObjectInfo())->GetModelGroup();
                    if (HasModel(System(), name.mString.c_str(), &group)) queue = true;
                }
            }
            if (queue) ObjectModule(System())->AddPending(reinterpret_cast<cIPortalNode *>(AggregateFaceOrNull(aggregate)));
        }
    }
    if (!queue) self->Face()->LoadModel(nullptr, 0);
}

void __fastcall cObjectPlacementBodies::Detach(void *aggregate, void *)
{
    cObjectMembers *const self = FromAggregate(aggregate);
    nGZSceneGraph::UndoAllSkins(AggregateFaceOrNull(aggregate));
    if (cITSSGSystem *const system = System()) {
        if (system->GetLightingManager()) {
            cIObject *const face = AggregateFaceOrNull(aggregate);
            As<ifaces::cILightingManager>(System()->GetLightingManager())->ResetObjectLighting(face);
        }
    }
    if (self->Face()->GetParent()) {
        cIObject *const face = AggregateFaceOrNull(aggregate);
        self->Face()->GetParent()->RemoveChild(face);
    }
    self->mSegments.clear();
    self->mSegmentNames.Clear(); // each name destroyed through cRZString slot 33, not freed
    // Stopped after its release, as in the original: the extension stays alive while its node holds it.
    if (cITSEffectsExtension *const effects = EffectsExtension(AggregateFaceOrNull(aggregate))) {
        effects->StopByKind(0, 0);
        effects->RemoveByKind(0);
    }
    if (self->mShadow) {
        self->mShadow->Shutdown();
        if (cIShadow *const shadow = self->mShadow) {
            self->mShadow = nullptr;
            shadow->Release();
        }
    }
    if (ifaces::cTSObject *const owner = self->mOwner) {
        self->mOwner = nullptr;
        owner->Release();
    }
    if (cIObject *const held = self->mHeld90) {
        self->mHeld90 = nullptr;
        static_cast<cIEdithObjectAggregate *>(held)->Release();
    }
}

} // namespace nTSSG
