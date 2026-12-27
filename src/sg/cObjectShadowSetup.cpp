// nTSSG::cObject's shadow and render-layer setup and its room-level questions (sg/cObjectShadowSetup.h), lane 261126s.
#include "sg/cObjectShadowSetup.h"

#include "gz/cIGZUnknown.h"
#include "ifaces/ObjectTracker.h"
#include "ifaces/ObjectTrackerHost.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/cILightingManager.h"
#include "ifaces/cITSSGSystem.h"
#include "ifaces/cTSObject.h"
#include "misc/SmallVirtuals.h"   // cBranchNodesMaskBitAndIIDFilter
#include "rz/RZAutoRef.h"         // the model reference (released through its virtual base)
#include "rz/StaticGetters.h"     // GetWallPartitions
#include "sg/DesignMode.h"        // ApplyDesignModeMaterials
#include "sg/SGLightingReceivers.h" // cIPartitionManager (GetLevelAt)
#include "sg/SGLocalString.h"
#include "sg/SGUtilities.h"       // GetNodeTag, SetLayersByFlag, GrowByShapeBounds
#include "sg/SgSystemService.h"   // GetCachedStateService
#include "sg/cLightingManager.h"  // SkySampleKey
#include "sg/cObjectBones.h"      // HasFlag4bKind93
#include "sg/cSceneGraphSystem.h" // cISceneNodeIterator
#include "sg/cShapeRefNode.h"     // cIShapeRefNode
#include "sg/cSkinExtension.h"    // NextSkinExtension
#include "simantics/SimGeometry.h" // PositionToFloats
#include "world/WorldService.h"   // GetWorldDB
#include "world/WorldTileMath.h"  // PositionToTile
#include "world/cWorldDB.h"

#include <cfloat>
#include <cstdint>
#include <cstring>

namespace nTSSG {

namespace {

using nGZSceneGraph::cICompositionTreeNode;

constexpr uint32_t kMultiTileIid = 0x5a6216f6; // an object's multi-tile face (ifaces ObjectTracker)
constexpr uint32_t kShapeRefFlag = 4;          // TestFlag: a shape reference node
constexpr uint32_t kSkippedFlag = 0xf;         // TestFlag: a node (and its subtree) left out of the setup
constexpr uint32_t kLayerFlag = 4;             // SetLayersByFlag's node flag
constexpr int32_t kAllNodes = -1;              // SetLayersByFlag / GrowByShapeBounds: no node skipped
constexpr uint32_t kShapeRefIid = 0x53d200a;   // the shape reference nodes the light-tag walk visits
constexpr uint32_t kFilterMaskBit = 0xf;       // the walk's branch-node mask bit
constexpr int8_t kAllSegments = 0xf;           // HasAnyFloor: all four of the tile's floor segments

// The model name that casts no shadow, the render layers (render group names) and the light-tag suffix.
constexpr const char kNullModelName[] = "nullModel";
constexpr const char kLayerInvisInReflections[] = "InvisInReflections";
constexpr const char kLayerShadowMap[] = "ShadowMap";
constexpr const char kLayerSims[] = "Sims";
constexpr const char kLayerPortals[] = "Portals";
constexpr const char kLayerWallImposter[] = "WallImposter";
constexpr const char kLayerProps[] = "Props";
constexpr const char kLayerNoHMShadow[] = "NoHMShadow";
constexpr const char kDesignModeLightSuffix[] = "_designmodelight";
constexpr uint32_t kDesignModeLightSuffixLength = sizeof kDesignModeLightSuffix - 1; // 0x10

// The owner kinds (cTSObject::ObjectKind) the setup tells apart.
constexpr int32_t kKindPerson = 2;
constexpr int32_t kKindPortalA = 8;
constexpr int32_t kKindPortalB = 9;
constexpr int32_t kKindPropFirst = 10; // 10-12: props without a height-map shadow
constexpr int32_t kKindPropLast = 12;

// Object data ids (TokenObjectInfo::GetDataId).
constexpr uint32_t kDataIdAsPerson = 0x50779140; // laid out as a person
constexpr uint32_t kDataIdInvisibleA = 0xf37e5ae0; // not drawn in reflections (also IsNoCeilingDataId's first)
constexpr uint32_t kDataIdInvisibleB = 0x0cbbe10e;
constexpr uint32_t kDataIdInvisibleC = 0x109d91a1;
constexpr uint32_t kNoCeilingDataIdA = 0xf37e5ae0;
constexpr uint32_t kNoCeilingDataIdB = 0xecbbdc6f;

constexpr uint32_t kAttrCeilingKind = 0x3b;   // HasCeilingAbove: 8 never has one
constexpr uint32_t kAttrCeilingFlags = 0x62;  // bits 0 and 1: never a ceiling
constexpr uint16_t kNoRoomLevel = 0;
constexpr uint16_t kUnknownLevel = 0xffff;

constexpr uint32_t kModelClass = 0xfa1c39f7; // GetSkySampleKey's model interface (FindModelInterface)
constexpr uint32_t kModelIid = 0xfa1c39ed;

ifaces::cITSSGSystem *System() { return static_cast<ifaces::cITSSGSystem *>(GetCachedStateService()); }

ifaces::cILightingManager *LightingManager()
{
    return static_cast<ifaces::cILightingManager *>(System()->GetLightingManager());
}

cIPartitionManager *Levels(void *partitions) { return static_cast<cIPartitionManager *>(partitions); }

int32_t IntBits(float value)
{
    int32_t bits;
    std::memcpy(&bits, &value, sizeof bits);
    return bits;
}
float FloatBits(int32_t bits)
{
    float value;
    std::memcpy(&value, &bits, sizeof value);
    return value;
}

// A host's position as FindHostLevel reads it: its other tile (y, x, level) as the 16.16 position PositionToFloats
// turns into (x, y, level as int bits).
void HostAltPosition(ifaces::ObjectTrackerHost *host, float *out)
{
    int32_t y = 0, x = 0, level = 0;
    host->GetAltTilePosition(&y, &x, &level);
    const int32_t tile[2] = {x << 16, y << 16};
    simgeom::PositionToFloats(out, tile, level + 1);
}

// The three counted iterators slot 44 fills (the cursor, the begin, the end), released end first.
struct NodeRange {
    nGZSceneGraph::cISceneNodeIterator *mCursor = nullptr;
    nGZSceneGraph::cISceneNodeIterator *mBegin = nullptr;
    nGZSceneGraph::cISceneNodeIterator *mEnd = nullptr;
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
    void *Get() { return mCursor->Get(); }         // slot 5
    void Next() { mCursor->Next(); }               // slot 6
};

// The layer on every flagged node of the object's tree (all but those with flag `skip` and what is under them).
void SetLayers(cICompositionTreeNode *tree, const char *layer, int32_t skip)
{
    nGZSceneGraph::SetLayersByFlag(tree, kLayerFlag, layer, nullptr, skip);
}

} // namespace

// 0x25dcf0
uint8_t __cdecl IsNoCeilingDataId(uint32_t dataId)
{
    return dataId == kNoCeilingDataIdA || dataId == kNoCeilingDataIdB;
}

// 0x1d4ab0
void **__cdecl QueryInterfaceRef(void **out, cIGZUnknown *object, uint32_t iid, uint32_t)
{
    *out = nullptr;
    object->QueryInterface(iid, out);
    return out;
}

// 0x259b00
uint8_t __cdecl SubtreeHasShapes(cICompositionTreeNode *node)
{
    if (node->TestFlag(kShapeRefFlag) &&
        int32_t(reinterpret_cast<nGZSceneGraph::cIShapeRefNode *>(node)->ShapeCount()) > 0)
        return 1;
    const nGZSceneGraph::cChildRange children = node->GetChildren();
    for (cICompositionTreeNode *child = children.mCurrent; child != children.mEnd; child = child->GetNextSibling())
        if (!child->TestFlag(kSkippedFlag) && SubtreeHasShapes(child)) return 1;
    return 0;
}

// 0x25b560
int16_t __cdecl FindHostLevel(ifaces::cTSObject *linked, int16_t base, const float *position)
{
    if (!linked->ForwardsPrimitives()) return base;
    ifaces::ObjectTracker *tracker = nullptr;
    linked->QueryInterface(kMultiTileIid, reinterpret_cast<void **>(&tracker));
    // ORIGINAL-BUG: an object without the multi-tile face (or a tracker without a host) is used anyway.
    float first[3];
    HostAltPosition(tracker->GetHost(), first);
    int16_t level = base;
    for (ifaces::ObjectTrackerHost *host = tracker->GetHost(); host; host = host->GetNextHost()) {
        float at[3];
        HostAltPosition(host, at);
        const float moved[3] = {at[0] - first[0] + position[0], at[1] - first[1] + position[1],
                                FloatBits(IntBits(at[2]) - IntBits(first[2]) + IntBits(position[2]))};
        const nTSWorld::WorldPoint *const movedPoint = PointAt(moved);
        const uint16_t found = uint16_t(Levels(GetWallPartitions())->GetLevelAt(movedPoint, 0, 1));
        if (found != uint16_t(base)) {
            level = int16_t(found);
            break;
        }
    }
    if (tracker) tracker->Release();
    return level;
}

// 0x264690
uint8_t __fastcall cObjectShadowSetupBodies::GetSkySampleKey(void *object, void *, int32_t *out)
{
    ifaces::cTSObject *const owner = static_cast<cObjectMembers *>(object)->mOwner;
    if (!owner || owner->ObjectKind() != kKindPerson || !owner->HasLinkedObject() ||
        !HasFlag4bKind93(owner->GetLinkedObject()))
        return 0;
    void *const partitions = GetWallPartitions();
    // The model reference (its cIGZUnknown a virtual base) only says the linked object has a model: it is not used.
    RZAutoRef model{nullptr};
    if (!owner->GetLinkedObject()->FindModelInterface(kModelClass, kModelIid, &model.mObject)) {
        model.ReleaseVirtualBase();
        return 0;
    }
    float position[4];
    owner->GetDefinitionKey(position);
    const nTSWorld::WorldPoint *const at = PointAt(position);
    const uint16_t level = uint16_t(Levels(partitions)->GetLevelAt(at, 0, 0));
    uint16_t sampled = level;
    if (level == kNoRoomLevel) {
        const uint16_t host = uint16_t(FindHostLevel(owner->GetLinkedObject(), 0, position));
        sampled = host == kUnknownLevel ? level : host;
    }
    *out = SkySampleKey(sampled);
    model.ReleaseVirtualBase();
    return 1;
}

// 0x266cd0
uint8_t __fastcall cObjectShadowSetupBodies::HasCeilingAbove(void *object, void *, uint8_t enable, int32_t levelLimit)
{
    ifaces::cTSObject *const owner = static_cast<cObjectMembers *>(object)->mOwner;
    if (!owner || !enable) return 0;
    if (owner->ObjectKind() == kKindPortalB || owner->ObjectKind() == kKindPortalA ||
        owner->ObjectKind() == kKindPropFirst || owner->ObjectKind() == kKindPropFirst + 1 ||
        owner->ObjectKind() == kKindPropLast || owner->ObjectKind() == kKindPerson)
        return 0;
    if (owner->GetAttribute(kAttrCeilingKind) == 8) return 0;
    if (owner->GetObjectInfo() && IsNoCeilingDataId(owner->GetObjectInfo()->GetDataId())) return 0;
    if (owner->GetAttribute(kAttrCeilingFlags) & 1) return 0;
    if (owner->GetAttribute(kAttrCeilingFlags) & 2) return 0;

    nTSWorld::cIWorldDB *const world = worldsvc::GetWorldDB();
    cIPartitionManager *const levels = Levels(world->GetPartitions());
    struct {
        float x, y;
        int32_t level;
        int32_t pad;
    } position;
    owner->GetDefinitionKey(&position);
    const nTSWorld::WorldPoint *const here = PointAt(&position);
    const uint16_t level = uint16_t(levels->GetLevelAt(here, 1, 1));
    if (position.level >= levelLimit || level == kNoRoomLevel || level == kUnknownLevel) return 0;

    const float above[3] = {position.x, position.y, FloatBits(position.level + 1)};
    nTSWorld::WorldTile tile;
    worldmath::PositionToTile(reinterpret_cast<int32_t *>(&tile), above); // the tile's fields as int32_t[4]
    if (world->HasAnyFloor(&tile, kAllSegments, true)) return 1;
    const nTSWorld::WorldPoint *const abovePoint = PointAt(above);
    const uint16_t upper = uint16_t(levels->GetLevelAt(abovePoint, 1, 1));
    return upper != kNoRoomLevel && upper != kUnknownLevel;
}

// 0x263100
void __fastcall cObjectShadowSetupBodies::SetupShadowAndLayers(void *object, void *, uint8_t wasUnloaded)
{
    cObjectMembers *const self = static_cast<cObjectMembers *>(object);
    cICompositionTreeNode *const tree = self->Face();
    const uint8_t casts = SubtreeHasShapes(tree) && _stricmp(self->mName.mString.c_str(), kNullModelName) != 0;
    self->mCastsShadow = casts;
    if (self->mOwner) self->mOwner->SetCastsShadow(casts);
    if (!self->mCastsShadow) return;

    // ORIGINAL-BUG: an object that casts a shadow is taken to have an owner, and the owner an object info.
    ifaces::cTSObject *const owner = self->mOwner;
    int32_t kind = owner->ObjectKind();
    ifaces::TokenObjectInfo *const info = owner->GetObjectInfo();
    if (info && info->GetDataId() == kDataIdAsPerson) kind = kKindPerson;
    const uint32_t dataId = info->GetDataId();
    if (dataId == kDataIdInvisibleA || dataId == kDataIdInvisibleB || dataId == kDataIdInvisibleC)
        SetLayers(tree, kLayerInvisInReflections, kAllNodes);
    else
        SetLayers(tree, kLayerShadowMap, int32_t(kSkippedFlag));

    switch (kind) {
    case kKindPerson:
        SetLayers(tree, kLayerSims, int32_t(kSkippedFlag));
        break;
    case kKindPortalA:
    case kKindPortalB:
        SetLayers(tree, kLayerPortals, int32_t(kSkippedFlag));
        SetLayers(tree, kLayerWallImposter, int32_t(kSkippedFlag));
        break;
    case kKindPropFirst:
    case kKindPropFirst + 1:
    case kKindPropLast:
        SetLayers(tree, kLayerProps, int32_t(kSkippedFlag));
        SetLayers(tree, kLayerNoHMShadow, int32_t(kSkippedFlag));
        break;
    default:
        SetLayers(tree, kLayerProps, int32_t(kSkippedFlag));
        SetLayers(tree, kLayerWallImposter, int32_t(kSkippedFlag));
        break;
    }

    if (!self->mOwner || !self->mOwner->GetLightingOverride(nullptr)) {
        self->Face()->UpdateLayerTags();
        self->Face()->UpdateRoom();
    }
    LightingManager()->PrepareObjectLighting(self->Face());

    nRZSceneGraph::cBranchNodesMaskBitAndIIDFilter filter(kFilterMaskBit, kShapeRefIid);
    {
        NodeRange range;
        self->Face()->MakeIterator44(&range, 0, &filter);
        while (!range.AtEnd()) {
            void *shapeRef = nullptr;
            QueryInterfaceRef(&shapeRef, static_cast<cIGZUnknown *>(range.Get()), kShapeRefIid, 0);
            const char *const tag = nGZSceneGraph::GetNodeTag(static_cast<cICompositionTreeNode *>(shapeRef));
            if (tag) {
                SGLocalString name(tag);
                if (name.Helpers()->EndsWith(kDesignModeLightSuffix, kDesignModeLightSuffixLength, 1))
                    LightingManager()->UpdateObjectStrength(self->Face(), &name.value, 0.0f, 0);
            }
            if (shapeRef) static_cast<cIGZUnknown *>(shapeRef)->Release();
            range.Next();
        }

        if (wasUnloaded) {
            for (nGZSceneGraph::cISkinExtension *extension = nGZSceneGraph::NextSkinExtension(self->Face(), nullptr);
                 extension; extension = nGZSceneGraph::NextSkinExtension(self->Face(), extension))
                DesignMode::ApplyDesignModeMaterials(reinterpret_cast<cIGZUnknown *>(extension),
                                                     reinterpret_cast<cIGZUnknown *>(self->Face()->GetOwner()));
        }

        float box[6] = {FLT_MAX, FLT_MAX, FLT_MAX, -FLT_MAX, -FLT_MAX, -FLT_MAX};
        nGZSceneGraph::GrowByShapeBounds(box, int32_t(kSkippedFlag), tree, tree);
        self->mOwner->SetVerticalExtent(box[2], box[5]);
    }
}

} // namespace nTSSG
