#include "sg/cObjectBones.h"

#include "compgeom/CompGeom.h"    // NearlyEqual, Vec3, RigidTransform3
#include "compgeom/Rigid.h"       // Dot87
#include "game/vtable.h"          // As
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/AttributeTable.h"
#include "ifaces/ObjectTracker.h"
#include "ifaces/ObjectTrackerHost.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/cIPartitionManager.h"
#include "ifaces/cITSWeatherInfo.h"
#include "ifaces/cTSObject.h"
#include "misc/SmallVirtuals.h"   // cBranchNodesMaskBitAndIIDFilter
#include "rz/RZMemory.h"
#include "rz/RZMessageServer.h"   // GetCachedMessageServer
#include "rz/Singleton_20ddfb.h"  // TSGlobals (the globals)
#include "rz/StaticGetters.h"     // GetWallPartitions
#include "rz/StaticGetters2.h"    // GetCachedSingletonB
#include "rz/cRZMessage2Standard.h"
#include "sg/DetailObject.h"      // GetDetailObject
#include "sg/RoofFaces.h"         // GetCachedSgSystem, GetCachedLevelService
#include "sg/SGLightingReceivers.h" // cIPartitionManager
#include "sg/SGLocalString.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"       // GetNodeTag, GrowByShapeBounds, SetBoundFlagInTree
#include "sg/cIDisplayList.h"     // cIDisplayList (GetDetailObject)
#include "sg/cIViewerRefNode.h"   // cIViewerRefNode (GetView)
#include "sg/cSceneGraphSystem.h" // cISceneNodeIterator
#include "sg/cSceneManager.h"     // cISceneManager
#include "sg/cShadow.h"           // cIShadow
#include "ts/cITSEffectsExtension.h"
#include "ts/cTSGlobals.h"        // cITSGlobals
#include "ui/cTSMainToolbar.h"    // cITSMainToolbar (GetCachedSingletonB)
#include "world/WorldService.h"   // CachedWorldDB
#include "world/WorldTileMath.h"  // PositionToTile
#include "world/WorldTileRects.h" // RotateRect, OffsetRect, SegmentToQuadrants
#include "world/cWorldDB.h"
#include "world/cWorldOutsideSupport.h" // cIWorldOutsideSupport

#include <cfloat>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace nTSSG {

namespace {

static_assert(sizeof(worldmath::TileQuadrant) == sizeof(nTSWorld::WorldTile), "TileQuadrant matches WorldTile");
static_assert(sizeof(nGZSceneGraph::cRigidTransform) == sizeof(nGZCompGeom::RigidTransform3),
              "cRigidTransform matches RigidTransform3");

constexpr int32_t kTrackedKind = 0x13;       // ifaces::cTSObject::ObjectKind: SyncKind13Hidden's and the route message's
constexpr int32_t kFootprintKindA = 8;       // the kinds whose footprint SyncKind8Footprint follows
constexpr int32_t kFootprintKindB = 9;
constexpr int32_t kInUseAttribute47 = 0xb;   // mAttribute47's value that shows a kind-0x13 object while in use
constexpr uint32_t kModelClass = 0xfa1c39f7; // QueryModelInterface's class and iid of an object's scene cObject
constexpr uint32_t kMultiTileIid = 0x5a6216f6; // cIEdithMTObject (ifaces::ObjectTracker)
constexpr int8_t kAllSegments = 0xf;         // nTSWorld::WorldTile::segments: the whole tile

constexpr uint32_t kWorldChangedMessage = 0xeb425393; // data word 4 (cLightingManagerMessages: a world change)
constexpr uint32_t kWorldChangedKind = 4;
constexpr uint32_t kRouteDoneMessage = 0xaf6129b0;    // simantics PrimRRoute's kIdRouteDone
constexpr uint32_t kRouteStartMessage = 0xaf6129c0;   // kIdRouteStart

// A new standard message, counted once (null when the allocation fails), as 0x269ce0 and 0x266620 build it inline.
cIGZMessage2Standard *NewMessage()
{
    auto *const message = reinterpret_cast<cIGZMessage2Standard *>(new cRZMessage2Standard);
    if (message) message->AddRef();
    return message;
}

// The message's release at the end of its scope (the original's unwind entry does the same).
struct HeldMessage {
    cIGZMessage2Standard *mMessage;
    explicit HeldMessage(cIGZMessage2Standard *message) : mMessage(message) {}
    HeldMessage(const HeldMessage &) = delete;
    HeldMessage &operator=(const HeldMessage &) = delete;
    ~HeldMessage()
    {
        if (mMessage) mMessage->Release();
    }
};

cIGZMessageServer2 *MessageServer() { return static_cast<cIGZMessageServer2 *>(GetCachedMessageServer()); }
cITSMainToolbar *Toolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }
nGZSceneGraph::cIDisplayList *DetailList()
{
    return static_cast<nGZSceneGraph::cIDisplayList *>(nGZSceneGraph::GetDetailObject());
}

constexpr uint32_t kSnowFlagIndex = 0x4b;          // AttributeTable::GetFlags index HasFlag4bKind93 asks
constexpr uint32_t kSnowFlagValue = 0x93;
constexpr uint32_t kExemptAttribute = 0x3b;        // the owner attribute whose values below are exempt
constexpr uint32_t kExemptDataId = 0xc92cdb1;      // the linked object info's data id that is exempt
constexpr int32_t kNoSnowKindC = 0xc;              // the kind the wall-side branch leaves out

// ---- UpdateShownBones and ObjectFade ----

// The SSE maxss / minss the original uses: the second operand when the comparison fails (so when either is a NaN).
float MaxSS(float d, float s) { return d > s ? d : s; }
float MinSS(float d, float s) { return d < s ? d : s; }

constexpr uint32_t kOptionDrawn = 7;        // cIObject::SetOption indices UpdateShownBones sets
constexpr uint32_t kOptionShown = 0;
constexpr uint32_t kOptionLevelShown = 2;
constexpr uint32_t kAllOptions = 0x1ff;     // the nine option bits
constexpr uint32_t kOptBitShown = 1u << 0;        // 0x001: option 0 (shown)
constexpr uint32_t kOptBitBoundA = 1u << 1;       // 0x002: option 1 (gates SetBoundFlagInTree with option 4)
constexpr uint32_t kOptBitLevelShown = 1u << 2;   // 0x004: option 2 (level shown)
constexpr uint32_t kOptBitBoundB = 1u << 4;       // 0x010: option 4 (gates SetBoundFlagInTree with option 1)
constexpr uint32_t kOptBitSameLevel = 1u << 5;    // 0x020: option 5 (forced on when shownLevel == ownerLevel)
constexpr uint32_t kOptBitCeilingClear = 1u << 8; // 0x100: option 8 (cleared when ceiling is above)
constexpr uint32_t kOptMaskLevelClear = kOptBitLevelShown | kOptBitCeilingClear; // 0x104
constexpr uint32_t kOptMaskSameLevelForce = kOptBitShown | kOptBitSameLevel;     // 0x021

// cObjectMembers::mFlags bitmasks.
constexpr uint32_t kFlagNoObjectFade = 1u << 1;     // 0x02: skips ObjectFade and hides during cinematic fade
constexpr uint32_t kFlagNoCineFadeMask = 0x5u;      // 0x05 (bits 0 | 2): exempt from cinematic camera fade
constexpr uint32_t kFlagFadeHysteresis = 1u << 3;   // 0x08: uses 0.75/1.0 hysteresis in cinematic fade
constexpr uint32_t kFlagHysteresisHidden = 1u << 4; // 0x10: currently hidden by fade hysteresis

constexpr int32_t kFadedMode = 4;           // attribute 47 while faded
constexpr int32_t kSnowNoneMode = 0xc;      // the snow modes (attribute 0x6a 0, bit 1, bit 0)
constexpr int32_t kSnowBit1Mode = 0xb;
constexpr int32_t kSnowBit0Mode = 0xa;
constexpr uint32_t kModeRefresh = 0xd;      // mDrawMode value that forces the draw mode out again
constexpr uint32_t kShownMask = 0x25;       // the owner attribute 0x22's bits the shown word follows
constexpr uint32_t kHiddenBits = 0x21;      // bits 0 | 5 of mShownFlags: any set hides the object
constexpr uint32_t kEffectsHiddenBits = 0x24; // bits 2 | 5 of mShownFlags: must be clear for mFullyShown
constexpr uint32_t kShapeRefIid = 0xa516cd10; // the node filter's iid (shape-ref nodes) and mask bit
constexpr uint32_t kShapeRefMaskBit = 0xf;
constexpr uint32_t kNodeFlagLit = 0xa;        // the node flags mAllOptionsShown is pushed to
constexpr uint32_t kNodeFlagFaded = 0x15;
constexpr uint32_t kBoundFlagMask = 0x8000;   // mask passed to SetBoundFlagInTree
constexpr float kRoundMagic = 12582912.0f;    // 1.5 * 2^23: adding it rounds to an integer in the low mantissa bits

// Owner attributes (ifaces::cTSObject::GetAttribute) and their flag bits.
constexpr uint32_t kAttrFadeKind = 0x28;      // bit 3: fades with the lot fade
constexpr uint32_t kAttrFadeKindLotBit = 0x8;
constexpr uint32_t kAttrDrawMode = 0x47;
constexpr uint32_t kAttrSnowKind = 0x6a;
constexpr uint32_t kAttrShown = 0x22;
constexpr uint32_t kAttrAlphaA = 0x39;
constexpr uint32_t kAttrAlphaB = 0x48;
constexpr uint32_t kAttrColourR = 0x49;
constexpr uint32_t kAttrColourG = 0x4a;
constexpr uint32_t kAttrColourB = 0x4b;
constexpr uint32_t kAttrAlwaysLevel = 0x62;   // bit 6: shown on every level
constexpr uint32_t kAttrAlwaysLevelBit = 0x40;
constexpr uint32_t kAttrLevelOpts = 0x52;     // bit 2: (with toolbar view != 3) clears options 2 and 8
constexpr uint32_t kAttrLevelOptsBit = 0x4;
constexpr uint32_t kAttrParentId = 0x1d;      // -1: none

nTSWorld::WorldTile ToWorldTile(const worldmath::TileQuadrant &quad)
{
    nTSWorld::WorldTile tile;
    tile.x = quad.x;
    tile.y = quad.y;
    tile.level = quad.level;
    tile.segments = static_cast<int8_t>(quad.quadrant);
    return tile;
}

// The owner definition's level (the third word of what GetDefinitionKey answers).
int32_t OwnerLevel(ifaces::cTSObject *owner)
{
    uint8_t key[0x10];
    return *reinterpret_cast<const int32_t *>(static_cast<const uint8_t *>(owner->GetDefinitionKey(key)) + 8);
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
    bool AtEnd() { return mCursor->IsEqual(mEnd); }
    nGZSceneGraph::cICompositionTreeNode *Get()
    {
        return reinterpret_cast<nGZSceneGraph::cICompositionTreeNode *>(mCursor->Get());
    }
    void Next() { mCursor->Next(); }
};

} // namespace

// 0x269ce0
void __cdecl SendWorldChangedMessage()
{
    cIGZMessageServer2 *const server = MessageServer();
    if (!server) return;
    cIGZMessage2Standard *const message = NewMessage();
    HeldMessage held(message);
    if (!message) return;
    message->SetType(kWorldChangedMessage);
    message->SetData1(kWorldChangedKind);
    server->MessageSend(message);
}

// 0x266700
void __fastcall cObjectBonesBodies::SyncKind13Hidden(void *object, void *, uint8_t inUse)
{
    auto *const self = static_cast<cObjectMembers *>(object);
    if (self->mTreePinned) return;
    if (self->mOwner->ObjectKind() != kTrackedKind) return;
    if (!self->mOwner->IsAvailable()) return;
    const bool shown = self->mSeasonShown || (inUse && self->mAttribute47 == kInUseAttribute47);
    const uint8_t hidden = self->mTreeHidden;
    if (hidden != uint32_t(shown)) return;
    self->Face()->SetTreeHidden(uint32_t(hidden == 0), 0);
}

// 0x265680
void __fastcall cObjectBonesBodies::SyncKind8Footprint(void *object, void *, uint8_t place)
{
    auto *const self = static_cast<cObjectMembers *>(object);
    if (!self->mOwner) return;
    if (self->mOwner->ObjectKind() != kFootprintKindA && self->mOwner->ObjectKind() != kFootprintKindB) return;
    if (place) {
        if (!self->mFootprintLifted) return;
        int32_t facing = self->mOwner->GetFacingNotch();
        float position[3];
        self->Primary()->PlaceFootprint(static_cast<const float *>(self->mOwner->GetDefinitionKey(position)), &facing,
                                        0, 1);
    } else if (!self->mFootprintLifted) {
        self->Primary()->UnplaceFootprint(self->mPlacedPosition, &self->mPlacedFacing, 1);
    }
}

// 0x262880
float __fastcall cObjectBonesBodies::OtherObjectScale(void *object, void *)
{
    ifaces::cTSObject *const other = static_cast<cObjectMembers *>(object)->Face()->GetOwner()->GetLinkedObject();
    if (!other) return 1.0f;
    cObjectMembers *model = nullptr;
    if (!other->QueryModelInterface(kModelClass, kModelClass, &model)) {
        if (model) model->Aggregate()->Release();
        return 1.0f;
    }
    UpdateShownBones(model, nullptr);
    const float scale = model->Face()->GetFade();
    if (model) model->Aggregate()->Release();
    return scale;
}

// 0x265780
void __fastcall cObjectBonesBodies::ApplyShownToFloor(void *object, void *, uint8_t shown)
{
    auto *const self = static_cast<cObjectMembers *>(object);
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    if (!self->mOwner->NotifiesWorldOnUnplace()) return;
    void *multiTileRaw = nullptr;
    self->mOwner->QueryInterface(kMultiTileIid, &multiTileRaw);
    auto *const multiTile = static_cast<ifaces::ObjectTracker *>(multiTileRaw);
    // ORIGINAL-BUG (0x265780): the query is not checked; an owner that is not a cEdithMTObject crashes here.
    for (ifaces::ObjectTrackerHost *part = multiTile->GetHost(); part; part = part->GetNextHost()) {
        ifaces::cTSObject *const partObject = part->GetMainObject();
        if (!partObject->NotifiesWorldOnUnplace()) continue;
        float position[3];
        int32_t tile[3];
        worldmath::PositionToTile(tile, static_cast<const float *>(partObject->GetDefinitionKey(position)));
        nTSWorld::WorldTile cell;
        cell.x = tile[0];
        cell.y = tile[1];
        cell.level = tile[2];
        cell.segments = kAllSegments;
        world->SetFloorVisibility(shown ^ 1, &cell);
    }
    self->mShadow->SetEnabled(shown);
    SendWorldChangedMessage();
    if (multiTile) multiTile->Release();
}

// 0x266620
void __fastcall cObjectBonesBodies::SendRouteMessage(void *object, void *, uint8_t done)
{
    auto *const self = static_cast<cObjectMembers *>(object);
    if (!self->mOwner || self->mOwner->ObjectKind() != kTrackedKind) return;
    cIGZMessage2Standard *const message = NewMessage();
    HeldMessage held(message);
    if (!message) return;
    // Start for 0, done for 1 (the original computes the type from the byte, so other values give other types).
    static_assert(kRouteStartMessage == kRouteDoneMessage + 0x10, "route messages");
    message->SetType(kRouteDoneMessage + ((uint32_t(done) ^ 1u) << 4));
    message->SetVoid1(self->mOwner);
    MessageServer()->MessageSend(message);
}

// 0x25d8d0
bool __cdecl HasFlag4bKind93(ifaces::cTSObject *owner)
{
    if (!owner) return false;
    return owner->GetAttributeTable()->GetFlags(kSnowFlagIndex) == kSnowFlagValue;
}

// 0x266bd0
bool __cdecl IsSnowExempt(ifaces::cTSObject *owner)
{
    if (!owner) return false;
    if (owner->IsSnowExemptFlag()) return true;
    if (HasFlag4bKind93(owner->GetLinkedObject())) return true;
    switch (int16_t(owner->GetAttribute(kExemptAttribute))) {
    case 2:
    case 3:
    case 0x52:
    case 0x53:
    case 0x67:
    case 0x68:
    case 0x76: return true;
    default: break;
    }
    return owner->GetObjectInfo()->GetLinkedInfo()->GetDataId() == kExemptDataId;
}

// 0x25d920
uint8_t __fastcall cObjectBonesBodies::AnySegmentOutside(void *object, void *, void *support)
{
    auto *const self = static_cast<cObjectMembers *>(object);
    auto *const outsideSupport = static_cast<nTSWorld::cIWorldOutsideSupport *>(support);
    auto *const partitions = static_cast<ifaces::cIPartitionManager *>(GetWallPartitions());
    const int32_t count = int32_t(self->mSegments.size());
    for (int32_t i = 0; i < count; ++i) {
        const cObjectMembers::Segment segment = self->mSegments[i];
        const int32_t facing = self->mOwner->GetFacingNotch();
        float rotated[6];
        worldrect::RotateRect(rotated, segment.rect, &facing);
        float position[3];
        float placed[6];
        worldrect::OffsetRect(placed, rotated, static_cast<const float *>(self->mOwner->GetDefinitionKey(position)));
        if (!partitions->HasWallSegment(placed)) continue;
        worldmath::TileQuadrant forward;
        worldmath::TileQuadrant reversed;
        worldrect::SegmentToQuadrants(&forward, placed);
        worldrect::ReversedSegmentToQuadrants(&reversed, placed);
        const nTSWorld::WorldTile forwardTile = ToWorldTile(forward);
        const nTSWorld::WorldTile reversedTile = ToWorldTile(reversed);
        return outsideSupport->IsOutside(&forwardTile) || outsideSupport->IsOutside(&reversedTile);
    }
    return 0;
}

// 0x25dad0
uint8_t __fastcall cObjectBonesBodies::IsOutdoorsInSnow(void *object, void *)
{
    auto *const self = static_cast<cObjectMembers *>(object);
    if (IsSnowExempt(self->mOwner)) return 0;
    auto *const weather = static_cast<ifaces::cITSWeatherInfo *>(TSGlobals()->GetWeatherInfo());
    if (!weather) return 0;
    As<cIGZUnknown>(weather)->AddRef(); // cITSWeatherInfo; released on every way out
    struct HeldWeather {
        ifaces::cITSWeatherInfo *mWeather;
        ~HeldWeather() { As<cIGZUnknown>(mWeather)->Release(); }
    } held{weather};
    if (weather->GetPrecipitationKind() != 1 || weather->GetPrecipitationIntensity() == 0) return 0;
    auto *const support = static_cast<nTSWorld::cIWorldOutsideSupport *>(worldsvc::CachedWorldDB()->GetOutsideSupport());
    ifaces::cTSObject *const owner = self->mOwner;
    if (owner->ObjectKind() == kFootprintKindA || owner->ObjectKind() == kFootprintKindB)
        return AnySegmentOutside(object, nullptr, support);
    bool wallSide = false;
    float position[3];
    if (support->IsOpenFloorAt(PointAt(static_cast<const float *>(owner->GetDefinitionKey(position))), &wallSide))
        return 1;
    if (!wallSide) return 0;
    auto *const levels = static_cast<cIPartitionManager *>(GetWallPartitions());
    owner->GetDefinitionKey(position); // (its answer unused: the buffer is passed)
    const nTSWorld::WorldPoint *const point = PointAt(position);
    if (uint16_t(levels->GetLevelAt(point, 0, 1)) != 0) return 0;
    if (uint16_t(levels->GetLevelAt(point, 1, 1)) != 0) return 0;
    return owner->ObjectKind() != kNoSnowKindC;
}

// 0x25a4b0
float __fastcall cObjectBonesBodies::ObjectFade(void *object, void *, void *systemPtr,
                                                const cTSSGSystem::ObjectFade *fade)
{
    auto *const self = static_cast<cObjectMembers *>(object);
    auto *const system = static_cast<cITSSGSystem *>(systemPtr);
    cIObject *const face = self->Face();
    float fadeA = 1.0f;
    float fadeB = 1.0f;
    face->GetOwner(); // (its answer unused)
    const nGZSceneGraph::cRigidTransform world = face->GetWorldTransform();
    const float *const p = world.Translation();
    const float *const cam = system->GetCameraPosition();
    const float *const dir = system->GetCameraDirection();
    const float px = p[0] - cam[0];
    const float py = p[1] - cam[1];
    const float pz = p[2] - cam[2];
    const float reach = fade->cameraDistance + 4.0f;
    if (!(reach * reach > (py * py + px * px) + pz * pz)) return 1.0f;
    if (self->mFlags & kFlagNoObjectFade) return 1.0f;

    float box[6] = {FLT_MAX, FLT_MAX, FLT_MAX, -FLT_MAX, -FLT_MAX, -FLT_MAX};
    auto *const sceneManager = static_cast<cISceneManager *>(system->GetSceneManager());
    nGZSceneGraph::GrowByShapeBounds(box, kShapeRefMaskBit, sceneManager->GetScene(), face);
    const float *const lo = box;
    const float *const hi = box + 3;
    if (lo[0] > hi[0] || lo[1] > hi[1] || lo[2] > hi[2]) return 1.0f;

    float half[3];
    float centre[3];
    for (int i = 0; i < 3; ++i) {
        half[i] = (hi[i] - lo[i]) * 0.5f;
        centre[i] = half[i] + lo[i];
    }
    const float toCentre[3] = {centre[0] - cam[0], centre[1] - cam[1], centre[2] - cam[2]};
    float along = float(nGZCompGeom::Dot87(toCentre, dir));
    float scale = 1.0f;
    if (1.0f > along) {
        along = MaxSS(0.1f, along);
        scale = along / ((1.0f - along) * 5.0f + 1.0f);
    }
    const float cameraDistance = fade->cameraDistance;
    if (along > cameraDistance) {
        const float beyond = along - cameraDistance;
        scale = MinSS(4.0f, (beyond + beyond) + 1.0f);
        along = cameraDistance;
    }
    float nearest[3];
    for (int i = 0; i < 3; ++i) nearest[i] = dir[i] * along + cam[i];
    const float dx = centre[0] - nearest[0];
    const float dy = centre[1] - nearest[1];
    const float dz = centre[2] - nearest[2];
    const float dist = float(std::sqrt(double((dy * dy + dx * dx) + dz * dz)));
    const float radius = float(std::sqrt(double((half[0] * half[0] + half[1] * half[1]) + half[2] * half[2])));
    const float threshold = MaxSS(0.5f, along * fade->cameraRatio);
    if (!(radius + threshold > dist)) return 1.0f;

    // How far along from the centre to the near point the box is left (0: the near point is inside the box).
    float t = 1.0f;
    for (int pass = 0; pass < 2 && t != 0.0f; ++pass) {
        for (int i = 0; i < 3; ++i) {
            const float a = pass == 0 ? centre[i] - lo[i] : hi[i] - centre[i];
            const float b = pass == 0 ? nearest[i] - lo[i] : hi[i] - nearest[i];
            if (!(a > 0.0f)) {
                t = 0.0f;
                break;
            }
            if (0.0f > b) t = MinSS(a / (a - b), t);
        }
    }
    const float visible = (dist * scale) * (1.0f - t);
    if (threshold > visible) fadeB = MaxSS(0.0f, (visible - threshold * 0.25f) / (threshold * 0.75f));
    if (1.0f > fadeB) {
        const float *const actors = system->GetActorBounds();
        float margin = FLT_MAX;
        for (int i = 0; i < 3; ++i) {
            const float m = 0.0f > dir[i] ? hi[i] - actors[i] : actors[i + 3] - lo[i];
            margin = MinSS(m, margin);
        }
        if (margin > 0.1f) fadeA = MinSS(1.0f - ((MinSS(0.5f, margin) - 0.1f) * (1.0f - fadeB)) / 0.4f, 1.0f);
    }
    // The node's tag copied into a local string, then dropped (left from a debug trace).
    SGLocalString tag;
    if (nGZSceneGraph::GetNodeTag(face)) tag.value.mString.assign(nGZSceneGraph::GetNodeTag(face));
    return MaxSS(fadeA, fadeB);
}

// 0x26a700
void __fastcall cObjectBonesBodies::UpdateShownBones(void *object, void *)
{
    auto *const self = static_cast<cObjectMembers *>(object);
    const int32_t frame = static_cast<int32_t>(DetailList()->GetFrame());
    if (self->mLastDetailFrame == frame) return;
    self->mLastDetailFrame = frame;
    auto *const system = static_cast<cITSSGSystem *>(GetCachedSgSystem());
    self->mFade = 1.0f;
    uint8_t cinematic = 0;
    uint8_t hidden = 0;

    cTSSGSystem::ObjectFade fade;
    if (system->GetLotBounds(&fade)) {
        const uint16_t fadeKind = self->mOwner->GetAttribute(kAttrFadeKind);
        bool fades;
        if (fade.allObjects) fades = true;
        else if (fade.cineCam) fades = (self->mFlags & kFlagNoCineFadeMask) == 0;
        else fades = (fadeKind & kAttrFadeKindLotBit) != 0;
        if (fades) {
            if (fade.cineCam) {
                self->mFade = ObjectFade(object, nullptr, system, &fade);
                cinematic = 1;
            } else {
                const nGZSceneGraph::cBoundBox bounds = self->Face()->GetBoundBox();
                nGZCompGeom::Vec3 point;
                point.x = (bounds.mMax[0] - bounds.mMin[0]) * 0.5f + bounds.mMin[0];
                point.y = (bounds.mMax[1] - bounds.mMin[1]) * 0.5f + bounds.mMin[1];
                point.z = self->Face()->GetBoundBox().mMax[2];
                nGZSceneGraph::cRigidTransform scratch;
                auto *const sceneManager = static_cast<cISceneManager *>(system->GetSceneManager());
                const nGZSceneGraph::cRigidTransform *const view = sceneManager->GetViewer()->GetView(&scratch, 0);
                reinterpret_cast<const nGZCompGeom::RigidTransform3 *>(view)->InverseTransformPoint(&point);
                if (point.y > 0.0f && fade.distance > point.y)
                    self->mFade = float(std::pow(double(point.y / fade.distance), double(fade.falloff)));
            }
            const float other = OtherObjectScale(object, nullptr);
            if (self->mFade > other) self->mFade = other;
            if (cinematic) {
                uint8_t hide = uint8_t((self->mFlags & kFlagNoObjectFade) != 0);
                if (self->mFlags & kFlagFadeHysteresis) {
                    // Hysteresis: hidden below 0.75, shown again at 1.
                    if (self->mFlags & kFlagHysteresisHidden) {
                        if (self->mFade >= 1.0f) self->mFlags &= ~kFlagHysteresisHidden;
                    } else if (0.75f >= self->mFade) {
                        self->mFlags |= kFlagHysteresisHidden;
                    }
                    hide |= uint8_t((self->mFlags & kFlagHysteresisHidden) != 0);
                    self->mFade = float(hide ^ 1);
                } else {
                    hide |= uint8_t(self->mFade == 0.0f);
                }
                hidden = hide;
            }
        }
    }
    self->Face()->SetOption(kOptionDrawn, (hidden ^ 1) != 0);

    // The draw mode: the owner's, the snow modes in the season view, 4 while faded.
    uint16_t mode = self->mOwner->GetAttribute(kAttrDrawMode);
    const int32_t viewMode = Toolbar()->PanelMode();
    const int32_t seasonView = Toolbar()->SeasonView();
    const bool outdoorView = viewMode == 3 || viewMode == 4;
    self->mSeasonShown = outdoorView && (seasonView == 2 || seasonView == 1);
    const uint16_t snowKind = self->mOwner->GetAttribute(kAttrSnowKind);
    if (self->mSeasonShown && mode != kFadedMode) {
        if (snowKind == 0) mode = kSnowNoneMode;
        else if (snowKind & 2) mode = kSnowBit1Mode;
        else if (snowKind & 1) mode = kSnowBit0Mode;
    } else if (outdoorView && mode != kFadedMode && (snowKind & 2)) {
        mode = kSnowBit1Mode;
    }
    const bool faded = 1.0f > self->mFade;
    if (faded) mode = kFadedMode;
    const bool modeChanged =
        int16_t(mode) != self->mAttribute47 && (mode == kFadedMode || self->mAttribute47 == kFadedMode);
    const uint8_t snowed = outdoorView ? 0 : IsOutdoorsInSnow(object, nullptr);
    uint8_t &snowedByte = self->mWeatherLit;
    int32_t &modeState = self->mDrawMode;
    if (snowed != snowedByte) {
        snowedByte = snowed;
        modeState = kModeRefresh;
    }
    if (mode <= 0xd && (int16_t(mode) != self->mAttribute47 || modeState == kModeRefresh)) {
        self->mAttribute47 = int16_t(mode);
        self->Face()->SetDrawMode(int16_t(mode));
    }

    // The shown word and its followers.
    const uint16_t shownBits = uint16_t(self->mOwner->GetAttribute(kAttrShown) & kShownMask);
    uint16_t &shownWord = self->mShownFlags;
    if (shownBits != shownWord) {
        shownWord = shownBits;
        const uint8_t shown = (shownBits & kHiddenBits) == 0;
        ApplyShownToFloor(object, nullptr, shown);
        SendRouteMessage(object, nullptr, shown);
        SyncKind8Footprint(object, nullptr, shown);
        self->Face()->SetOption(kOptionShown, shown != 0);
    }
    SyncKind13Hidden(object, nullptr, outdoorView);

    // The colour: alpha from the lesser of attributes 0x39 / 0x48 (times the fade), then 0x49, 0x4a, 0x4b.
    const uint16_t alphaA = self->mOwner->GetAttribute(kAttrAlphaA);
    const uint16_t alphaB = self->mOwner->GetAttribute(kAttrAlphaB);
    const uint8_t limit = uint8_t(int16_t(alphaA) < int16_t(alphaB) ? alphaA : alphaB);
    const uint8_t blue = uint8_t(self->mOwner->GetAttribute(kAttrColourB));
    const uint8_t green = uint8_t(self->mOwner->GetAttribute(kAttrColourG));
    const uint8_t red = uint8_t(self->mOwner->GetAttribute(kAttrColourR));
    uint8_t *const colour = self->mColourEC; // +0xec: blue, green, red, alpha
    bool store = true;
    uint8_t alpha = limit;
    if (1.0f > self->mFade) {
        const float rounded = float(limit) * self->mFade + kRoundMagic;
        uint32_t bits;
        std::memcpy(&bits, &rounded, 4);
        alpha = uint8_t(bits);
    } else if (nGZCompGeom::NearlyEqual(limit / 255.0f, colour[3] / 255.0f) &&
               nGZCompGeom::NearlyEqual(red / 255.0f, colour[2] / 255.0f) &&
               nGZCompGeom::NearlyEqual(green / 255.0f, colour[1] / 255.0f) &&
               nGZCompGeom::NearlyEqual(blue / 255.0f, colour[0] / 255.0f)) {
        store = false;
    }
    if (store) {
        const uint32_t packed =
            (uint32_t(alpha) << 24) | (uint32_t(red) << 16) | (uint32_t(green) << 8) | uint32_t(blue);
        std::memcpy(colour, &packed, sizeof(packed));
        self->Face()->SetColor(packed);
    }

    // Option 2: the owner's level shown (always, with attribute 0x62 bit 6).
    ifaces::cTSObject *const owner = self->mOwner;
    auto *const levelService = static_cast<cISceneManager *>(GetCachedLevelService());
    const uint8_t levelShown = levelService->FrameFlag(OwnerLevel(owner));
    const uint8_t shownOnLevel =
        (self->Face()->GetOwner()->GetAttribute(kAttrAlwaysLevel) & kAttrAlwaysLevelBit) ? uint8_t(1) : levelShown;
    self->Face()->SetOption(kOptionLevelShown, shownOnLevel);

    // The options that must all be set for mAllOptionsShown, as this frame would leave them.
    const int32_t shownLevel = Toolbar()->Level();
    const int32_t ownerLevel = OwnerLevel(self->mOwner);
    uint32_t options = static_cast<uint32_t>(self->mOptions.to_ulong()) | kOptBitLevelShown;
    if ((self->mOwner->GetAttribute(kAttrLevelOpts) & kAttrLevelOptsBit) && Toolbar()->View() != 3) {
        options &= ~kOptMaskLevelClear;
    } else {
        if (shownLevel == ownerLevel) options |= kOptBitSameLevel;
        if (system->GetRenderInsideVisibleObjects() != 0 &&
            self->Primary()->HasCeilingAbove(shownOnLevel, shownLevel)) {
            options &= ~kOptBitCeilingClear;
        }
    }
    const uint8_t allSet = (~options & kAllOptions) == 0;
    if (self->mAllOptionsShown != allSet || modeChanged) {
        self->mAllOptionsShown = allSet;
        nRZSceneGraph::cBranchNodesMaskBitAndIIDFilter filter(kShapeRefMaskBit, kShapeRefIid);
        {
            NodeRange range;
            self->Face()->MakeIterator44(&range, 0, &filter);
            while (!range.AtEnd()) {
                range.Get()->SetFlag(kNodeFlagLit, self->mAllOptionsShown != 0);
                range.Get()->SetFlag(kNodeFlagFaded, !self->mAllOptionsShown || (mode == kFadedMode && faded));
                if ((options & kOptBitBoundB) && (options & kOptBitBoundA))
                    nGZSceneGraph::SetBoundFlagInTree(range.Get(), self->mAllOptionsShown && shownOnLevel, 0,
                                                      kBoundFlagMask, 0xffffffffu, 0xffffffffu);
                range.Next();
            }
            self->Face()->SetBoundFlag(self->mAllOptionsShown != 0);
        }
    }

    // mFullyShown: every option set (options 0 and 5 forced on the owner's level, else option 0), mShownFlags clear
    // of kEffectsHiddenBits, a parent node and an owner parent id.
    self->mFullyShown =
        (~(static_cast<uint32_t>(self->mOptions.to_ulong()) |
           (shownLevel != ownerLevel ? kOptBitShown : kOptMaskSameLevelForce)) &
         kAllOptions) == 0 &&
        !(self->mShownFlags & kEffectsHiddenBits) && self->Face()->GetParent() &&
        int16_t(self->mOwner->GetAttribute(kAttrParentId)) != -1;

    void *extension = nullptr;
    self->Face()->FindExtension(nGZSceneGraph::cITSEffectsExtension::kIid, &extension, nullptr);
    auto *const effects = static_cast<nGZSceneGraph::cITSEffectsExtension *>(extension);
    // ORIGINAL-BUG (0x26a700): the original releases its temporary ref before calling SetHidden (the owner node still
    // holds a ref to the extension); SG_ObjectShownBones records exact virtual call order and requires Release first.
    if (effects) static_cast<nGZSceneGraph::cIExtension *>(effects)->Release();
    if (effects) effects->SetHidden(self->mFullyShown == 0);
}

} // namespace nTSSG
