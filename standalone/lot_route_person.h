#pragma once
// The walker of lot_route: the sim (or pet) the routing asks about while it plans a path and while it puts down a
// footprint. The game's is a cTSPerson with its simulation behind it, which a lot's package alone does not bring; this
// one has a place, a facing, a body and a footprint, all set by the query. It shows the three faces routing uses: the
// object (cTSObject, 0x9b25d761), the person (cITSPerson, 0x5a69d3d5) and the owner the routing aggregate counts.
// Any other call stops the program and names itself.
#include "gz/cIGZUnknown.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "lot_geometry_surroundings.h"
#include "ts/cTSObjectFootprint.h"

#include <cstdint>
#include <cstring>
#include <iterator>

namespace lotroute {

using lotcatalog::Unasked;

// What a walker is. The body kinds are cITSPerson::BodyKind's: 2 a large pet, 4 a small one, 8 a person or medium pet.
struct Body {
    bool human = true;
    uint32_t kind = 8;
    float halfWidth = 0.25f, halfLength = 0.25f; // of its footprint's rectangle, across and along its facing's axis
    float portalPointOffset = 0.0f;              // how far off a doorway's point it aims
};

// The interfaces a walker answers, and the routing attribute it is asked for.
constexpr uint32_t kObjectIid = 0x9b25d761, kPersonIid = 0x5a69d3d5;
constexpr uint32_t kFacingAttribute = 1;

struct WalkerState {
    Body body;
    uint16_t objectId = 0;
    float position[3] = {}; // x, y, level height
    int32_t level = 0;
    int32_t facingNotch = 0; // sixteenths of a turn
};

// UNKNOWN: the slots still listed by number have no name in the generated cTSObject interface (named ones are stubbed
// by name below). No question of the suite reaches them; one that does stops the program with the slot's name or
// number.
#define LOT_UNASKED(slot)                                                                                              \
    void vf##slot##_cTSObject() override { Unasked("sim object", "slot " #slot); }

class WalkerObject : public ifaces::cTSObject {
public:
    WalkerObject(const WalkerState &state, cIGZUnknown &owner) : mState(state), mOwner(owner) {}
    WalkerObject(const WalkerObject &) = delete; // its footprint refers to its own outline
    WalkerObject &operator=(const WalkerObject &) = delete;

    uint8_t QueryInterface(uint32_t iid, void **out) override { return mOwner.QueryInterface(iid, out); }
    uint32_t AddRef() override { return 1; } // the query keeps its walker: nothing is counted
    uint32_t Release() override { return 1; }
    uint16_t GetAttribute(uint32_t index) override
    {
        if (index != kFacingAttribute) Unasked("sim object", "GetAttribute of another attribute");
        return uint16_t(mState.facingNotch);
    }
    int16_t GetCategory() override { return int16_t(mState.level + 1); }
    void *GetDefinitionKey(void *out) override { return std::memcpy(out, mState.position, sizeof mState.position); }
    int32_t GetFacingNotch() override { return mState.facingNotch; }
    float GetPortalPointOffset() override { return mState.body.portalPointOffset; }
    uint16_t GetObjectId() override { return mState.objectId; }
    void *GetFootprintRects(void *position, void *facingNotch) override
    {
        const float *const at = static_cast<const float *>(position);
        const bool alongX = (*static_cast<const int32_t *>(facingNotch) & 4) != 0; // an east or west quarter
        const float halfX = alongX ? mState.body.halfLength : mState.body.halfWidth;
        const float halfY = alongX ? mState.body.halfWidth : mState.body.halfLength;
        mOutline[0] = at[0] - halfX;
        mOutline[1] = at[1] - halfY;
        mOutline[2] = at[0] + halfX;
        mOutline[3] = at[1] + halfY;
        mFootprint = {std::begin(mOutline), std::end(mOutline), std::end(mOutline),
                      mOutline[0], mOutline[1], mOutline[2], mOutline[3]};
        return &mFootprint;
    }

    bool Write(ifaces::cIGZOStream *) override { return Unasked("sim object", "Write"); }
    bool Read(ifaces::cIGZIStream *) override { return Unasked("sim object", "Read"); }
    uint32_t GetGZCLSID() override { return Unasked("sim object", "GetGZCLSID"); }
    ifaces::cTSTreeSim *GetTreeSim() override { return Unasked("sim object", "GetTreeSim"); }
    void *GetEdithObject() override { return Unasked("sim object", "GetEdithObject"); }
    void AddAggregate(uint32_t, void *) override { Unasked("sim object", "AddAggregate"); }
    uint8_t FindModelInterface(uint32_t, uint32_t, void **) override
    {
        return Unasked("sim object", "FindModelInterface");
    }
    void RemoveAggregate(void *) override { Unasked("sim object", "RemoveAggregate"); }
    uint8_t RemoveAggregateById(uint32_t) override { return Unasked("sim object", "RemoveAggregateById"); }
    uint8_t QueryModelInterface(uint32_t, uint32_t, void *) override
    {
        return Unasked("sim object", "QueryModelInterface");
    }
    void SetAttribute(uint32_t, uint32_t) override { Unasked("sim object", "SetAttribute"); }
    int16_t GetOwnerWord(uint32_t) override { return Unasked("sim object", "GetOwnerWord"); }
    void SetOwnerWord(uint32_t, uint32_t) override { Unasked("sim object", "SetOwnerWord"); }
    int16_t GetOwner2Word(uint32_t) override { return Unasked("sim object", "GetOwner2Word"); }
    void SetOwner2Word(uint32_t, uint32_t) override { Unasked("sim object", "SetOwner2Word"); }
    int16_t GetArgument(uint32_t) override { return Unasked("sim object", "GetArgument"); }
    void SetArgument(uint32_t, uint32_t) override { Unasked("sim object", "SetArgument"); }
    int16_t GetOwnerWordCount() override { return Unasked("sim object", "GetOwnerWordCount"); }
    int16_t GetOwner2WordCount() override { return Unasked("sim object", "GetOwner2WordCount"); }
    void SetOwnerWordCount(uint32_t) override { Unasked("sim object", "SetOwnerWordCount"); }
    void SetOwner2WordCount(uint32_t) override { Unasked("sim object", "SetOwner2WordCount"); }
    uint8_t TestFlags(uint32_t) override { return Unasked("sim object", "TestFlags"); }
    void SetFlags(uint32_t, uint8_t) override { Unasked("sim object", "SetFlags"); }
    void SetStateFlags(uint32_t) override { Unasked("sim object", "SetStateFlags"); }
    uint32_t GetStateFlags() override { return Unasked("sim object", "GetStateFlags"); }
    LOT_UNASKED(31)
    uint8_t TestSecondaryFlags(uint32_t) override { return Unasked("sim object", "TestSecondaryFlags"); }
    void SetSecondaryFlags(uint32_t, uint8_t) override { Unasked("sim object", "SetSecondaryFlags"); }
    uint32_t GetLowStateFlags() override { return Unasked("sim object", "GetLowStateFlags"); }
    void *GetFixedPosition() override { return Unasked("sim object", "GetFixedPosition"); }
    void CopyFixedPosition(void *) override { Unasked("sim object", "CopyFixedPosition"); }
    void *GetFixedPositionCopy(void *) override { return Unasked("sim object", "GetFixedPositionCopy"); }
    uint32_t SetLevel(uint32_t) override { return Unasked("sim object", "SetLevel"); }
    void SetOwner(uint32_t, uint32_t, uint8_t) override { Unasked("sim object", "SetOwner"); }
    void SetCastsShadow(uint8_t) override { Unasked("sim object", "SetCastsShadow"); }
    float *GetPlacedPosition(float *) override { return Unasked("sim object", "GetPlacedPosition"); }
    float *GetWorldPosition(float *) override { return Unasked("sim object", "GetWorldPosition"); }
    float GetStandingHeight() override { return Unasked("sim object", "GetStandingHeight"); }
    float GetHeightOffset() override { return Unasked("sim object", "GetHeightOffset"); }
    void SetObjectId(uint32_t) override { Unasked("sim object", "SetObjectId"); }
    void SetLightingOverride(uint8_t, uint32_t) override { Unasked("sim object", "SetLightingOverride"); }
    uint8_t GetLightingOverride(uint32_t *) override { return Unasked("sim object", "GetLightingOverride"); }
    int32_t GetTableEntry1OrField12() override { return Unasked("sim object", "GetTableEntry1OrField12"); }
    int32_t GetTableEntry2OrField12() override { return Unasked("sim object", "GetTableEntry2OrField12"); }
    int32_t GetDefinitionField12() override { return Unasked("sim object", "GetDefinitionField12"); }
    uint16_t SnapshotDataWord7() override { return Unasked("sim object", "SnapshotDataWord7"); }
    uint16_t SnapshotDataWord56() override { return Unasked("sim object", "SnapshotDataWord56"); }
    void NotifyStateChanged() override { Unasked("sim object", "NotifyStateChanged"); }
    int32_t GetGroupIndex() override { return Unasked("sim object", "GetGroupIndex"); }
    void SetUnidentified284(uint32_t) override { Unasked("sim object", "SetUnidentified284"); }
    void *GetUnidentified23C() override { return Unasked("sim object", "GetUnidentified23C"); }
    void SetUnidentified23C(void *) override { Unasked("sim object", "SetUnidentified23C"); }
    ifaces::TokenObjectInfo *GetObjectInfo() override { return Unasked("sim object", "GetObjectInfo"); }
    void SetObjectInfo(ifaces::cITSObjectSelector *) override { Unasked("sim object", "SetObjectInfo"); }
    ifaces::ObjectModule *GetObjectModule() override { return Unasked("sim object", "GetObjectModule"); }
    ifaces::AttributeTable *GetAttributeTable() override { return Unasked("sim object", "GetAttributeTable"); }
    uint32_t GetSlotCount() override { return Unasked("sim object", "GetSlotCount"); }
    uint32_t GetContainerSlotCount() override { return Unasked("sim object", "GetContainerSlotCount"); }
    void *GetSlot(int32_t) override { return Unasked("sim object", "GetSlot"); }
    ifaces::cTSObject *GetSlotObject(int32_t) override { return Unasked("sim object", "GetSlotObject"); }
    float GetSlotStackHeight(int32_t) override { return Unasked("sim object", "GetSlotStackHeight"); }
    ifaces::cTSObject *GetLinkedObject() override { return Unasked("sim object", "GetLinkedObject"); }
    uint8_t HasLinkedObject() override { return Unasked("sim object", "HasLinkedObject"); }
    int16_t GetContainerId() override { return Unasked("sim object", "GetContainerId"); }
    int16_t GetContainerSlot() override { return Unasked("sim object", "GetContainerSlot"); }
    float *GetSlotOffset(float *, uint32_t) override { return Unasked("sim object", "GetSlotOffset"); }
    float *GetRoutingSlotOffset(float *, uint32_t, float) override
    {
        return Unasked("sim object", "GetRoutingSlotOffset");
    }
    float *GetTargetSlotOffset(float *, uint32_t) override { return Unasked("sim object", "GetTargetSlotOffset"); }
    float *GetSlotPosition(float *, int32_t) override { return Unasked("sim object", "GetSlotPosition"); }
    float *GetBonePosition(float *, uint32_t, float) override { return Unasked("sim object", "GetBonePosition"); }
    float *GetModelSlotPosition(float *, uint32_t) override { return Unasked("sim object", "GetModelSlotPosition"); }
    uint32_t GetRoutingSlotSubCount(void *, uint8_t) override
    {
        return Unasked("sim object", "GetRoutingSlotSubCount");
    }
    uint8_t GetSlotName(void *, uint32_t, void *, uint8_t) override { return Unasked("sim object", "GetSlotName"); }
    float *GetSlotWorldOffset(float *, void *, int32_t, float) override
    {
        return Unasked("sim object", "GetSlotWorldOffset");
    }
    int32_t GetSlotFacing(void *, uint32_t) override { return Unasked("sim object", "GetSlotFacing"); }
    float *GetLeadTileOffset(float *) override { return Unasked("sim object", "GetLeadTileOffset"); }
    float *GetGroundPosition(float *) override { return Unasked("sim object", "GetGroundPosition"); }
    ifaces::InteractionTable *GetInteractionTable(uint32_t) override
    {
        return Unasked("sim object", "GetInteractionTable");
    }
    bool LoadInteractionTable(uint8_t, uint8_t, uint32_t) override { return Unasked("sim object", "LoadInteractionTable"); }
    ifaces::TreeOwner *GetTreeOwner() override { return Unasked("sim object", "GetTreeOwner"); }
    void *GetSourceFileRef() override { return Unasked("sim object", "GetSourceFileRef"); }
    ifaces::cIEdithObjectFunctionTable *GetFunctionTable() override
    {
        return Unasked("sim object", "GetFunctionTable");
    }
    const char *GetName() override { return Unasked("sim object", "GetName"); }
    uint32_t GetEntryTreeId(uint32_t) override { return Unasked("sim object", "GetEntryTreeId"); }
    uint32_t GetEntryFalseTreeId(uint32_t) override { return Unasked("sim object", "GetEntryFalseTreeId"); }
    uint32_t GetObjectKey() override { return Unasked("sim object", "GetObjectKey"); }
    ifaces::cTSObject *GetSlotPart() override { return Unasked("sim object", "GetSlotPart"); }
    int32_t GetMasterDefinitionField3D() override { return Unasked("sim object", "GetMasterDefinitionField3D"); }
    int32_t ObjectKind() override { return Unasked("sim object", "ObjectKind"); }
    bool IsKind8Or9() override { return Unasked("sim object", "IsKind8Or9"); }
    bool HasFlag0OrAttribute28Bit12() override { return Unasked("sim object", "HasFlag0OrAttribute28Bit12"); }
    uint8_t *GetTileBytes(uint8_t *) override { return Unasked("sim object", "GetTileBytes"); }
    void SaveAnimationTempState() override { Unasked("sim object", "SaveAnimationTempState"); }
    void RestoreAnimationTempState() override { Unasked("sim object", "RestoreAnimationTempState"); }
    uint8_t ForwardsPrimitives() override { return Unasked("sim object", "ForwardsPrimitives"); }
    LOT_UNASKED(105)
    uint8_t GetCastsShadow() override { return Unasked("sim object", "GetCastsShadow"); }
    // UNKNOWN: one implementation, 0x531160: true for an object that keeps its primitives (slot 104 false) and either
    // is of kind 8 with placement flags 0x50 (slot 309) or has a nonzero definition field 0x4e. The world database
    // (cWorldDB.cpp), the placement neighbours and the object footprints ask it; routing does not.
    bool UnidentifiedSlot107() override { return Unasked("sim object", "UnidentifiedSlot107"); }
    LOT_UNASKED(108)
    ifaces::SimRowTable *GetUseCounters() override { return Unasked("sim object", "GetUseCounters"); }
    int32_t GetScaledAttribute29Or69() override { return Unasked("sim object", "GetScaledAttribute29Or69"); }
    int32_t GetAttribute29Or69() override { return Unasked("sim object", "GetAttribute29Or69"); }
    bool GetClaimLabel(::SString *) override { return Unasked("sim object", "GetClaimLabel"); }
    uint16_t GetRugMaterialKind() override { return Unasked("sim object", "GetRugMaterialKind"); }
    bool HasAutonomousInteractions() override { return Unasked("sim object", "HasAutonomousInteractions"); }
    int32_t GetDefinitionField45() override { return Unasked("sim object", "GetDefinitionField45"); }
    bool IsKind5Object() override { return Unasked("sim object", "IsKind5Object"); }
    bool ShouldDeleteOnLotReset() override { return Unasked("sim object", "ShouldDeleteOnLotReset"); }
    bool HasDefinitionFields27Or28Or45() override { return Unasked("sim object", "HasDefinitionFields27Or28Or45"); }
    uint8_t HasStateFlags14() override { return Unasked("sim object", "HasStateFlags14"); }
    bool IsKind9OrAttributeFlag400() override { return Unasked("sim object", "IsKind9OrAttributeFlag400"); }
    LOT_UNASKED(121)
    bool IsKind2Object() override { return Unasked("sim object", "IsKind2Object"); }
    bool HasSlotFlag1A() override { return Unasked("sim object", "HasSlotFlag1A"); }
    bool IsSlotBlocked1B() override { return Unasked("sim object", "IsSlotBlocked1B"); }
    bool IsMultiSlotSeat() override { return Unasked("sim object", "IsMultiSlotSeat"); }
    bool HasPostTransform() override { return Unasked("sim object", "HasPostTransform"); }
    uint32_t HasPlacementQuadFlags() override { return Unasked("sim object", "HasPlacementQuadFlags"); }
    float GetDistanceScale(ifaces::cTSObject *, float) override { return Unasked("sim object", "GetDistanceScale"); }
    bool IsAttribute8Bit5Set() override { return Unasked("sim object", "IsAttribute8Bit5Set"); }
    bool HasAttribute3C() override { return Unasked("sim object", "HasAttribute3C"); }
    uint16_t GetOwnerId() override { return Unasked("sim object", "GetOwnerId"); }
    bool HasAttributeF() override { return Unasked("sim object", "HasAttributeF"); }
    bool HasPositiveAttribute27() override { return Unasked("sim object", "HasPositiveAttribute27"); }
    uint32_t GetOwnerData() override { return Unasked("sim object", "GetOwnerData"); }
    bool IsAttribute8Bit9Set() override { return Unasked("sim object", "IsAttribute8Bit9Set"); }
    bool IsAttribute28Bit5Set() override { return Unasked("sim object", "IsAttribute28Bit5Set"); }
    bool IsAttribute8Bit11Set() override { return Unasked("sim object", "IsAttribute8Bit11Set"); }
    bool NotifiesWorldOnUnplace() override { return Unasked("sim object", "NotifiesWorldOnUnplace"); }
    bool IsAttribute8Bit12Set() override { return Unasked("sim object", "IsAttribute8Bit12Set"); }
    bool IsAttribute8Bit13Set() override { return Unasked("sim object", "IsAttribute8Bit13Set"); }
    bool IsAttribute28Bit11Set() override { return Unasked("sim object", "IsAttribute28Bit11Set"); }
    bool IsAttribute28Bit10Set() override { return Unasked("sim object", "IsAttribute28Bit10Set"); }
    bool IsAttribute28Bit9Set() override { return Unasked("sim object", "IsAttribute28Bit9Set"); }
    // UNKNOWN: one implementation, 0x541680: bit 1 or 2 of the flags word (attribute 8) is set. Object shadows ask it
    // with slot 189, and the placement neighbours (ObjectPlacementNeighbours.cpp) by itself; routing does not.
    bool UnidentifiedSlot144() override { return Unasked("sim object", "UnidentifiedSlot144"); }
    bool HasSiteFlag12() override { return Unasked("sim object", "HasSiteFlag12"); }
    bool LacksSiteFlag12() override { return Unasked("sim object", "LacksSiteFlag12"); }
    bool IsAttribute28Bit6Set() override { return Unasked("sim object", "IsAttribute28Bit6Set"); }
    bool IsAttribute28Bit8Set() override { return Unasked("sim object", "IsAttribute28Bit8Set"); }
    bool IsAttribute62Bit2Set() override { return Unasked("sim object", "IsAttribute62Bit2Set"); }
    bool IsAttribute62Bit4Set() override { return Unasked("sim object", "IsAttribute62Bit4Set"); }
    bool IsAttribute62Bit5Set() override { return Unasked("sim object", "IsAttribute62Bit5Set"); }
    uint32_t GetFlagsWord() override { return Unasked("sim object", "GetFlagsWord"); }
    uint16_t GetPlacementFlags() override { return Unasked("sim object", "GetPlacementFlags"); }
    uint16_t GetAttribute67() override { return Unasked("sim object", "GetAttribute67"); }
    bool IsSnowExemptFlag() override { return Unasked("sim object", "IsSnowExemptFlag"); }
    bool HasPlacementFlag12() override { return Unasked("sim object", "HasPlacementFlag12"); }
    bool OwnsWallSegment(void *) override { return Unasked("sim object", "OwnsWallSegment"); }
    bool MatchesPlacementSegmentB(void *) override { return Unasked("sim object", "MatchesPlacementSegmentB"); }
    int32_t CountPlacementCorners() override { return Unasked("sim object", "CountPlacementCorners"); }
    int32_t CountPlacementSegmentsB() override { return Unasked("sim object", "CountPlacementSegmentsB"); }
    int32_t GetFootprintTileCount() override { return Unasked("sim object", "GetFootprintTileCount"); }
    int32_t CountAttribute67LowBits() override { return Unasked("sim object", "CountAttribute67LowBits"); }
    void GetPlacementSegmentA(uint32_t *, int32_t) override { Unasked("sim object", "GetPlacementSegmentA"); }
    float *GetPlacementCornerRect(float *, int32_t) override { return Unasked("sim object", "GetPlacementCornerRect"); }
    void GetPlacementSegmentB(uint32_t *, int32_t) override { Unasked("sim object", "GetPlacementSegmentB"); }
    void GetAttribute67SegmentA(uint32_t *, int32_t) override { Unasked("sim object", "GetAttribute67SegmentA"); }
    float *GetAttribute67CornerRect(float *, int32_t) override { return Unasked("sim object", "GetAttribute67CornerRect"); }
    float *GetPlacementCornerRectB(float *, int32_t) override { return Unasked("sim object", "GetPlacementCornerRectB"); }
    void GetFootprintTileRect(float *, int32_t) override { Unasked("sim object", "GetFootprintTileRect"); }
    void SetFacing(int32_t *, uint32_t) override { Unasked("sim object", "SetFacing"); }
    void SetPosition(float *, uint32_t, uint32_t) override { Unasked("sim object", "SetPosition"); }
    void SetHeightOffset(float) override { Unasked("sim object", "SetHeightOffset"); }
    void SetVerticalExtent(float, float) override { Unasked("sim object", "SetVerticalExtent"); }
    void PutInContainerSlot(ifaces::cTSObject *, int32_t, uint32_t) override
    {
        Unasked("sim object", "PutInContainerSlot");
    }
    void RemoveFromContainerSlot(uint32_t, uint32_t) override { Unasked("sim object", "RemoveFromContainerSlot"); }
    bool SharesGroupWith(ifaces::cTSObject *) override { return Unasked("sim object", "SharesGroupWith"); }
    void SetFacingAndNotify(int32_t *) override { Unasked("sim object", "SetFacingAndNotify"); }
    void NoteWorldPosition(const float *, float) override { Unasked("sim object", "NoteWorldPosition"); }
    void PlaceInContainerSlot(ifaces::cTSObject *, int32_t) override { Unasked("sim object", "PlaceInContainerSlot"); }
    void NotifyEvent12() override { Unasked("sim object", "NotifyEvent12"); }
    void NotifyEvent50() override { Unasked("sim object", "NotifyEvent50"); }
    uint32_t GetSpatialFootprint(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t) override
    {
        return Unasked("sim object", "GetSpatialFootprint");
    }
    uint8_t GetTileFootprintRects(int32_t, int32_t, void *, uint32_t, uint32_t) override
    {
        return Unasked("sim object", "GetTileFootprintRects");
    }
    float GetModelLuminance(uint32_t) override { return Unasked("sim object", "GetModelLuminance"); }
    float GetModelSampleLuminance(int16_t) override { return Unasked("sim object", "GetModelSampleLuminance"); }
    bool PlanRoute(void *, float *, uint32_t *) override { return Unasked("sim object", "PlanRoute"); }
    void GetCellPosition(void *, int32_t *, void *, void *, uint8_t *) override
    {
        Unasked("sim object", "GetCellPosition");
    }
    uint8_t IsAvailable() override { return Unasked("sim object", "IsAvailable"); }
    // UNKNOWN: one implementation, 0x5432b0, a bool with no arguments. Object shadows ask it with slot 144: an object
    // that answers yes to both casts the shadow of a subset of its model (cObjectPlacement.cpp, cShadow.cpp).
    bool UnidentifiedSlot189() override { return Unasked("sim object", "UnidentifiedSlot189"); }
    uint8_t IsBusy(uint32_t) override { return Unasked("sim object", "IsBusy"); }
    bool IsKind8Or9B() override { return Unasked("sim object", "IsKind8Or9B"); }
    bool HasTree6() override { return Unasked("sim object", "HasTree6"); }
    void SetAvailablePlacement(uint32_t) override { Unasked("sim object", "SetAvailablePlacement"); }
    uint8_t LookupSnapMessageByCode(uint32_t, void *) override
    {
        return Unasked("sim object", "LookupSnapMessageByCode");
    }
    uint8_t LookupSnapMessage(void *) override { return Unasked("sim object", "LookupSnapMessage"); }
    bool IsIdle() override { return Unasked("sim object", "IsIdle"); }
    void SetFixedPosition(void *, uint32_t, uint32_t) override { Unasked("sim object", "SetFixedPosition"); }
    LOT_UNASKED(198)
    void LoadOrQueueModel() override { Unasked("sim object", "LoadOrQueueModel"); }
    void Detach() override { Unasked("sim object", "Detach"); }
    void ResetObjectData(uint32_t, uint32_t, uint32_t, uint32_t) override { Unasked("sim object", "ResetObjectData"); }
    LOT_UNASKED(202)
    void UnidentifiedSlot203() override { Unasked("sim object", "UnidentifiedSlot203"); }
    void TryStartQueuedAction(void *, uint32_t) override { Unasked("sim object", "TryStartQueuedAction"); }
    LOT_UNASKED(205)
    void NotifyEvent49AndRemoveCompanion() override { Unasked("sim object", "NotifyEvent49AndRemoveCompanion"); }
    void NotifyEvent9AndRoutingOwner() override { Unasked("sim object", "NotifyEvent9AndRoutingOwner"); }
    void NotifyTransformChanged() override { Unasked("sim object", "NotifyTransformChanged"); }
    void ApplyOwnerIdChange() override { Unasked("sim object", "ApplyOwnerIdChange"); }
    void ApplyOwnerDataChange() override { Unasked("sim object", "ApplyOwnerDataChange"); }
    LOT_UNASKED(211) LOT_UNASKED(212)
    void SetBeingPlaced(bool) override { Unasked("sim object", "SetBeingPlaced"); }
    bool IsBeingPlaced() override { return Unasked("sim object", "IsBeingPlaced"); }
    void BeginPlacementChange() override { Unasked("sim object", "BeginPlacementChange"); }
    void EndPlacementChange() override { Unasked("sim object", "EndPlacementChange"); }
    void UnplaceFootprintIfPlaced() override { Unasked("sim object", "UnplaceFootprintIfPlaced"); }
    void ApplyPlacementChange() override { Unasked("sim object", "ApplyPlacementChange"); }
    bool HasPendingRouteWait() override { return Unasked("sim object", "HasPendingRouteWait"); }
    bool NeedsRouteUpdate() override { return Unasked("sim object", "NeedsRouteUpdate"); }
    void MarkPlacementDirty() override { Unasked("sim object", "MarkPlacementDirty"); }
    LOT_UNASKED(222)
    void UpdateRoutingObstacles() override { Unasked("sim object", "UpdateRoutingObstacles"); }
    LOT_UNASKED(224)
    bool IsRoutingContainer() override { return Unasked("sim object", "IsRoutingContainer"); }
    bool IsClosestTileForRoutingSlot(int32_t) override
    {
        return Unasked("sim object", "IsClosestTileForRoutingSlot");
    }
    int32_t GetKindRank() override { return Unasked("sim object", "GetKindRank"); }
    uint32_t GetPortalIndex(uint32_t, uint32_t) override { return Unasked("sim object", "GetPortalIndex"); }
    bool RefreshRoutingOwnerPair(uint16_t *, uint16_t *) override { return Unasked("sim object", "RefreshRoutingOwnerPair"); }
    bool FindNamedPairForRooms(uint16_t, uint16_t, uint16_t *, uint16_t *, uint16_t *, uint16_t *) override
    {
        return Unasked("sim object", "FindNamedPairForRooms");
    }
    int16_t FindRoutingSlotIndex(void *) override { return Unasked("sim object", "FindRoutingSlotIndex"); }
    uint32_t UnidentifiedSlot232(uint32_t) override { return Unasked("sim object", "UnidentifiedSlot232"); }
    void FinishReset() override { Unasked("sim object", "FinishReset"); }
    void SetWalkPending(uint8_t) override { Unasked("sim object", "SetWalkPending"); }
    uint8_t IsWalkPending() override { return Unasked("sim object", "IsWalkPending"); }
    uint8_t RunToCompletion(uint32_t, uint32_t, uint32_t) override { return Unasked("sim object", "RunToCompletion"); }
    uint8_t CancelAction(uint32_t) override { return Unasked("sim object", "CancelAction"); }
    uint8_t NotifyObjectEvent(uint32_t, uint32_t, void *, uint32_t, uint32_t) override
    {
        return Unasked("sim object", "NotifyObjectEvent");
    }
    void ReportAnimError(const char *, uint32_t) override { Unasked("sim object", "ReportAnimError"); }
    uint8_t RunTree(ifaces::TreeOwner *, uint32_t, uint32_t, uint16_t *, uint32_t, uint32_t, uint8_t) override
    {
        return Unasked("sim object", "RunTree");
    }
    uint8_t RunTreeByName(ifaces::TreeOwner *, uint32_t, void *, uint16_t *, uint32_t, uint32_t, uint8_t) override
    {
        return Unasked("sim object", "RunTreeByName");
    }
    bool HasFalseTree(uint32_t) override { return Unasked("sim object", "HasFalseTree"); }
    uint8_t NotifyObjectFalseEvent(uint32_t, uint32_t, void *, uint32_t, uint32_t) override
    {
        return Unasked("sim object", "NotifyObjectFalseEvent");
    }
    void SendObjectEvent(uint32_t, bool, bool, uint32_t) override { Unasked("sim object", "SendObjectEvent"); }
    LOT_UNASKED(245) LOT_UNASKED(246)
    bool QueueTreeCallWithOwner(ifaces::cTSObject *, void *, ifaces::TreeOwner *, uint32_t, uint32_t, uint32_t) override
    {
        return Unasked("sim object", "QueueTreeCallWithOwner");
    }
    bool QueueTreeCall(ifaces::cTSObject *, void *, uint32_t, uint32_t, uint32_t) override
    {
        return Unasked("sim object", "QueueTreeCall");
    }
    LOT_UNASKED(249)
    uint32_t GetRoutingSlotCount() override { return Unasked("sim object", "GetRoutingSlotCount"); }
    void *GetRoutingSlot(uint32_t) override { return Unasked("sim object", "GetRoutingSlot"); }
    void AddRoutingSlot(int32_t, void *) override { Unasked("sim object", "AddRoutingSlot"); }
    uint32_t GetModelSlotCount() override { return Unasked("sim object", "GetModelSlotCount"); }
    void *GetModelSlot(uint32_t) override { return Unasked("sim object", "GetModelSlot"); }
    void SetModelSlot(int32_t, void *) override { Unasked("sim object", "SetModelSlot"); }
    void AppendRoutingSlot(void *) override { Unasked("sim object", "AppendRoutingSlot"); }
    void StampCreationDate() override { Unasked("sim object", "StampCreationDate"); }
    void PrepareNeedStep() override { Unasked("sim object", "PrepareNeedStep"); }
    LOT_UNASKED(259)
    void DumpTreeStack(void *) override { Unasked("sim object", "DumpTreeStack"); }
    void GetTreeErrorText(void *) override { Unasked("sim object", "GetTreeErrorText"); }
    void ExpandStringTokens(void *, int32_t, void *, void *, void *) override
    {
        Unasked("sim object", "ExpandStringTokens");
    }
    bool ReadFromFileRef(void *, int32_t) override { return Unasked("sim object", "ReadFromFileRef"); }
    bool SaveToFileRef(void *) override { return Unasked("sim object", "SaveToFileRef"); }
    void *GetCinematicTarget(int32_t) override { return Unasked("sim object", "GetCinematicTarget"); }
    int32_t GetCinematicTargetCount() override { return Unasked("sim object", "GetCinematicTargetCount"); }
    int16_t *GetObjectArrayElementPtr(int16_t, int16_t) override
    {
        return Unasked("sim object", "GetObjectArrayElementPtr");
    }
    int16_t GetObjectArrayElement(int16_t, int16_t) override { return Unasked("sim object", "GetObjectArrayElement"); }
    int16_t *GetObjectArrayCursorPtr(int16_t) override { return Unasked("sim object", "GetObjectArrayCursorPtr"); }
    void SetObjectArrayCursor(int16_t, int16_t) override { Unasked("sim object", "SetObjectArrayCursor"); }
    int16_t *GetObjectArrayCursorElementPtr(int16_t) override
    {
        return Unasked("sim object", "GetObjectArrayCursorElementPtr");
    }
    void SetObjectArrayCursorElement(int16_t, int16_t) override
    {
        Unasked("sim object", "SetObjectArrayCursorElement");
    }
    int16_t GetObjectArraySize(int16_t) override { return Unasked("sim object", "GetObjectArraySize"); }
    int16_t GetObjectArrayCursor(int16_t) override { return Unasked("sim object", "GetObjectArrayCursor"); }
    void SetObjectArrayElement(int16_t, int16_t, int16_t) override
    {
        Unasked("sim object", "SetObjectArrayElement");
    }
    LOT_UNASKED(276) LOT_UNASKED(277)
    LOT_UNASKED(278) LOT_UNASKED(279)
    ifaces::cTSObject *GetResolvedObject() override { return Unasked("sim object", "GetResolvedObject"); }
    void QueueTimedEffect(uint32_t, void *, int32_t, int32_t, void *) override
    {
        Unasked("sim object", "QueueTimedEffect");
    }
    void ClearEffectQueue() override { Unasked("sim object", "ClearEffectQueue"); }
    void UpdateEffectQueue() override { Unasked("sim object", "UpdateEffectQueue"); }
    uint8_t CollectSubtreeObjectIds(void *, uint32_t, char *, uint32_t, uint32_t, uint32_t) override
    {
        return Unasked("sim object", "CollectSubtreeObjectIds");
    }
    void AddModelSkinTextureKeys(void *) override { Unasked("sim object", "AddModelSkinTextureKeys"); }
    bool WriteWithModel(ifaces::cIGZOStream *, bool) override { return Unasked("sim object", "WriteWithModel"); }
    bool ReadWithModel(ifaces::cIGZIStream *, void *, bool, int32_t) override
    {
        return Unasked("sim object", "ReadWithModel");
    }
    bool RemapObjectIds(void *, int16_t, bool) override { return Unasked("sim object", "RemapObjectIds"); }
    uint8_t *GetInventoryEntry() override { return Unasked("sim object", "GetInventoryEntry"); }
    bool ApplyMaterialOverride(void *) override { return Unasked("sim object", "ApplyMaterialOverride"); }
    uint32_t GetMaterialOverrideCount() override { return Unasked("sim object", "GetMaterialOverrideCount"); }
    void *GetMaterialOverride(void *) override { return Unasked("sim object", "GetMaterialOverride"); }
    void *GetMaterialOverrideAt(uint32_t) override { return Unasked("sim object", "GetMaterialOverrideAt"); }
    bool CopyMaterialOverridesFrom(ifaces::cTSObject *) override
    {
        return Unasked("sim object", "CopyMaterialOverridesFrom");
    }
    bool HasMaterialOverrideFor(void *) override { return Unasked("sim object", "HasMaterialOverrideFor"); }
    void SetPhaseState(uint32_t) override { Unasked("sim object", "SetPhaseState"); }
    bool IsPersonOrHasField2B() override { return Unasked("sim object", "IsPersonOrHasField2B"); }
    void WriteNameInto(void *) override { Unasked("sim object", "WriteNameInto"); }
    void GetNameInto(void *, uint32_t) override { Unasked("sim object", "GetNameInto"); }
    void GetDescriptionInto(void *, bool) override { Unasked("sim object", "GetDescriptionInto"); }
    uint32_t AddAlarm(int32_t, uint32_t, uint32_t, uint32_t, int32_t, int16_t *) override
    {
        return Unasked("sim object", "AddAlarm");
    }
    bool UpdateAlarm(int32_t, uint32_t, uint32_t, uint32_t) override { return Unasked("sim object", "UpdateAlarm"); }
    bool RemoveAlarm(uint32_t) override { return Unasked("sim object", "RemoveAlarm"); }
    void TickAlarms() override { Unasked("sim object", "TickAlarms"); }
    bool WriteAlarms(ifaces::cIGZOStream *) override { return Unasked("sim object", "WriteAlarms"); }
    bool ReadAlarms(ifaces::cIGZIStream *) override { return Unasked("sim object", "ReadAlarms"); }
    void *GetDataTables() override { return Unasked("sim object", "GetDataTables"); }
    void SetDataTables(void *) override { Unasked("sim object", "SetDataTables"); }
    bool IsKind8WithPlacementFlags50() override { return Unasked("sim object", "IsKind8WithPlacementFlags50"); }
    bool AllowsQuarterTilePlacement() override { return Unasked("sim object", "AllowsQuarterTilePlacement"); }
    uint8_t QueryEdithInterface(uint32_t, void **) override { return Unasked("sim object", "QueryEdithInterface"); }
    uint32_t GetInventoryGuid() override { return Unasked("sim object", "GetInventoryGuid"); }
    void SetInventoryGuid(uint32_t) override { Unasked("sim object", "SetInventoryGuid"); }
    void SetPortalPointOffset(float) override { Unasked("sim object", "SetPortalPointOffset"); }
    float *QueryNodePositionInto(float *, char *, float) override
    {
        return Unasked("sim object", "QueryNodePositionInto");
    }
    int32_t QueryNodeFacingNotch(char *) override { return Unasked("sim object", "QueryNodeFacingNotch"); }
    void RunEntryTreeOf(ifaces::cTSObject *, uint16_t *) override { Unasked("sim object", "RunEntryTreeOf"); }
    void SetModelFacing(int32_t *, uint32_t) override { Unasked("sim object", "SetModelFacing"); }
    void MoveModelTo(float *, float, uint32_t) override { Unasked("sim object", "MoveModelTo"); }
    void PutModelInContainerSlot(ifaces::cTSObject *, int32_t, uint32_t) override
    {
        Unasked("sim object", "PutModelInContainerSlot");
    }
    void UnplaceModel() override { Unasked("sim object", "UnplaceModel"); }
    void NotifyPlaceablesOwnerChanged() override { Unasked("sim object", "NotifyPlaceablesOwnerChanged"); }
    bool GetModelFacing(int32_t *) override { return Unasked("sim object", "GetModelFacing"); }
    uint32_t QueryNodePosition(uint32_t, uint32_t, float) override
    {
        return Unasked("sim object", "QueryNodePosition");
    }
    uint32_t QuerySpatialFacingNotch(uint32_t) override { return Unasked("sim object", "QuerySpatialFacingNotch"); }
    bool ModelHasPostTransform() override { return Unasked("sim object", "ModelHasPostTransform"); }
    bool QuerySpatialPosition(float *) override { return Unasked("sim object", "QuerySpatialPosition"); }
    bool HasPlacementWallFlags() override { return Unasked("sim object", "HasPlacementWallFlags"); }
    void NegateSecondRoutingSlotRadius() override { Unasked("sim object", "NegateSecondRoutingSlotRadius"); }
    void PlaceFootprintRects() override { Unasked("sim object", "PlaceFootprintRects"); }
    uint8_t UnplaceFootprintRects() override { return Unasked("sim object", "UnplaceFootprintRects"); }
    uint8_t RunPrimitive(void *, void *, int32_t *) override { return Unasked("sim object", "RunPrimitive"); }
    void AfterPrimitive() override { Unasked("sim object", "AfterPrimitive"); }
    bool HandleObjectReset(ifaces::cTSObject *) override { return Unasked("sim object", "HandleObjectReset"); }
    void UnidentifiedSlot335() override { Unasked("sim object", "UnidentifiedSlot335"); }
    void OnDetach() override { Unasked("sim object", "OnDetach"); }
    bool ShouldSkipReset(uint32_t) override { return Unasked("sim object", "ShouldSkipReset"); }
    LOT_UNASKED(338) LOT_UNASKED(339)
    void OnPhaseAdvance(uint32_t) override { Unasked("sim object", "OnPhaseAdvance"); }
    void UnidentifiedSlot341() override { Unasked("sim object", "UnidentifiedSlot341"); }
    uint8_t ShowErrorReport(uint32_t) override { return Unasked("sim object", "ShowErrorReport"); }
    void OnRunFinished(uint32_t, uint32_t) override { Unasked("sim object", "OnRunFinished"); }
    void NotifyDataWord7Changed() override { Unasked("sim object", "NotifyDataWord7Changed"); }
    void UnidentifiedSlot345(ifaces::cTSObject *, uint32_t) override { Unasked("sim object", "UnidentifiedSlot345"); }
    bool HasCleanupTree() override { return Unasked("sim object", "HasCleanupTree"); }
    void CollectNamedLinks(void *) override { Unasked("sim object", "CollectNamedLinks"); }
    void CollectRoutingSlotLinks(ifaces::cTSObject *) override
    {
        Unasked("sim object", "CollectRoutingSlotLinks");
    }
    uint32_t UnidentifiedSlot349(uint32_t, uint32_t) override { return Unasked("sim object", "UnidentifiedSlot349"); }
    void SetDefaultDataWords() override { Unasked("sim object", "SetDefaultDataWords"); }
    int32_t FindMaterialAnimIndex(void *, void *, void *) override { return Unasked("sim object", "FindMaterialAnimIndex"); }
    uint32_t GetDefaultRoomWeight() override { return Unasked("sim object", "GetDefaultRoomWeight"); }
    void CreateCompanionObject() override { Unasked("sim object", "CreateCompanionObject"); }
    void RemoveCompanionObject() override { Unasked("sim object", "RemoveCompanionObject"); }
    void UpdateCompanionObject() override { Unasked("sim object", "UpdateCompanionObject"); }
    void AddRouteObstacles() override { Unasked("sim object", "AddRouteObstacles"); }
    LOT_UNASKED(357)
    ifaces::cTSObject *FindGroupSibling() override { return Unasked("sim object", "FindGroupSibling"); }

protected:
    const WalkerState &mState;
    cIGZUnknown &mOwner;
    float mOutline[4] = {};         // the one rectangle of its footprint
    FootprintCache mFootprint = {}; // ... as the game keeps it
};
#undef LOT_UNASKED

// UNKNOWN: the slots listed by number have no name in the generated cITSPerson interface. No question of the suite
// reaches them; one that does stops the program with the slot's number.
#define LOT_UNASKED(slot)                                                                                              \
    void vf##slot##_cITSPerson() override { Unasked("person", "slot " #slot); }

class WalkerPerson : public ifaces::cITSPerson {
public:
    WalkerPerson(const WalkerState &state, ifaces::cTSObject &object) : mState(state), mObject(object) {}

    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    ifaces::cTSObject *GetSimObject() override { return &mObject; }
    uint32_t BodyKind() override { return mState.body.kind; }
    uint8_t IsHuman() override { return mState.body.human; }

    LOT_UNASKED(0) LOT_UNASKED(3) LOT_UNASKED(4) LOT_UNASKED(5) LOT_UNASKED(6)
    ifaces::cTSObject *GetPersonObject() override { return Unasked("person", "GetPersonObject"); }
    ifaces::cTSTreeSim *GetTreeSim() override { return Unasked("person", "GetTreeSim"); }
    uint16_t GetPersonData(uint32_t, uint32_t) override { return Unasked("person", "GetPersonData"); }
    void SetPersonData(uint32_t, uint32_t, uint32_t) override { Unasked("person", "SetPersonData"); }
    uint16_t *GetPersonDataTable() override { return Unasked("person", "GetPersonDataTable"); }
    float GetMotive(uint32_t) override { return Unasked("person", "GetMotive"); }
    void SetMotive(uint32_t, float) override { Unasked("person", "SetMotive"); }
    void *GetAutonomyScoreTable(uint32_t) override { return Unasked("person", "GetAutonomyScoreTable"); }
    float *GetOldMotivePtr(int32_t) override { return Unasked("person", "GetOldMotivePtr"); }
    LOT_UNASKED(17)
    uint32_t GetMappedAgeStage() override { return Unasked("person", "GetMappedAgeStage"); }
    uint32_t GetAgeCategory() override { return Unasked("person", "GetAgeCategory"); }
    uint32_t GetLifeStage() override { return Unasked("person", "GetLifeStage"); }
    uint32_t GetAgeFlag() override { return Unasked("person", "GetAgeFlag"); }
    uint32_t GetGenderFlag() override { return Unasked("person", "GetGenderFlag"); }
    LOT_UNASKED(24)
    uint8_t GetNextClosePerson(uint16_t *, float *, float *) override { return Unasked("person", "GetNextClosePerson"); }
    bool GetNextVisibleObject(int16_t *, int16_t) override { return Unasked("person", "GetNextVisibleObject"); }
    uint16_t FindLinkedSimRow(ifaces::cITSInventory *) override { return Unasked("person", "FindLinkedSimRow"); }
    int32_t GetScaledMotive3(uint32_t) override { return Unasked("person", "GetScaledMotive3"); }
    uint8_t HasLinkedObjectInfo() override { return Unasked("person", "HasLinkedObjectInfo"); }
    uint8_t PicksBestOnly() override { return Unasked("person", "PicksBestOnly"); }
    uint8_t IsAutonomyEnabled() override { return Unasked("person", "IsAutonomyEnabled"); }
    LOT_UNASKED(32) LOT_UNASKED(33) LOT_UNASKED(34)
    uint16_t GetPersonFlags4A() override { return Unasked("person", "GetPersonFlags4A"); }
    uint8_t IsMale() override { return Unasked("person", "IsMale"); }
    uint8_t IsFemale() override { return Unasked("person", "IsFemale"); }
    uint8_t IsBaby() override { return Unasked("person", "IsBaby"); }
    uint8_t IsToddler() override { return Unasked("person", "IsToddler"); }
    uint8_t IsChild() override { return Unasked("person", "IsChild"); }
    uint8_t IsTeen() override { return Unasked("person", "IsTeen"); }
    uint8_t IsYoungAdult() override { return Unasked("person", "IsYoungAdult"); }
    uint8_t IsAdult() override { return Unasked("person", "IsAdult"); }
    uint8_t IsElder() override { return Unasked("person", "IsElder"); }
    uint8_t IsPet() override { return Unasked("person", "IsPet"); }
    uint8_t IsYoungPet() override { return Unasked("person", "IsYoungPet"); }
    bool IsPetCode19To50() override { return Unasked("person", "IsPetCode19To50"); }
    bool IsPetCodeAbove50() override { return Unasked("person", "IsPetCodeAbove50"); }
    int16_t RequiresMinimumScore() override { return Unasked("person", "RequiresMinimumScore"); }
    bool IsMotive11Negative() override { return Unasked("person", "IsMotive11Negative"); }
    uint32_t GetAgeMask() override { return Unasked("person", "GetAgeMask"); }
    LOT_UNASKED(53)
    uint8_t IsSimObjectFlag2Set() override { return Unasked("person", "IsSimObjectFlag2Set"); }
    uint8_t GetPersonFlags9EBit3() override { return Unasked("person", "GetPersonFlags9EBit3"); }
    uint8_t IsAutonomyForced() override { return Unasked("person", "IsAutonomyForced"); }
    uint16_t GetSimRow() override { return Unasked("person", "GetSimRow"); }
    void SetNeighborId(uint32_t) override { Unasked("person", "SetNeighborId"); }
    void SetSearching(uint32_t) override { Unasked("person", "SetSearching"); }
    void *GetActionStringInteractions() override { return Unasked("person", "GetActionStringInteractions"); }
    void *GetActionStringEntries() override { return Unasked("person", "GetActionStringEntries"); }
    LOT_UNASKED(62) LOT_UNASKED(63)
    uint16_t GetAvailableInfluence() override { return Unasked("person", "GetAvailableInfluence"); }
    int16_t GetLinkedConstant100D() override { return Unasked("person", "GetLinkedConstant100D"); }
    uint16_t GetPersonLinkFlag() override { return Unasked("person", "GetPersonLinkFlag"); }
    LOT_UNASKED(67)
    ifaces::TokenObjectInfo *GetLinkedObjectInfo() override { return Unasked("person", "GetLinkedObjectInfo"); }
    LOT_UNASKED(69) LOT_UNASKED(70)
    void GetLinkedObjectName(void *) override { Unasked("person", "GetLinkedObjectName"); }
    int16_t GetLinkedConstant1002() override { return Unasked("person", "GetLinkedConstant1002"); }
    int16_t GetLinkedConstant1001() override { return Unasked("person", "GetLinkedConstant1001"); }
    uint16_t GetPersonData3F() override { return Unasked("person", "GetPersonData3F"); }
    int32_t GetScaledLinkedConstant() override { return Unasked("person", "GetScaledLinkedConstant"); }
    uint16_t GetPersonData45() override { return Unasked("person", "GetPersonData45"); }
    int16_t GetLinkedConstant101A() override { return Unasked("person", "GetLinkedConstant101A"); }
    float GetInteractionFactor(ifaces::cTSObject *, ifaces::cTSInteraction *) override
    {
        return Unasked("person", "GetInteractionFactor");
    }
    float GetObjectBonus(ifaces::cTSObject *) override { return Unasked("person", "GetObjectBonus"); }
    ifaces::TokenObjectInfo *GetObjectInfoA8() override { return Unasked("person", "GetObjectInfoA8"); }
    void *GetInfoA8Text() override { return Unasked("person", "GetInfoA8Text"); }
    int16_t GetSchoolConstant101A() override { return Unasked("person", "GetSchoolConstant101A"); }
    uint16_t GetPersonData38() override { return Unasked("person", "GetPersonData38"); }
    int16_t GetSchoolConstant1002() override { return Unasked("person", "GetSchoolConstant1002"); }
    int16_t GetSchoolConstant1001() override { return Unasked("person", "GetSchoolConstant1001"); }
    ifaces::TokenObjectInfo *GetSchoolObjectInfo() override { return Unasked("person", "GetSchoolObjectInfo"); }
    bool GetSchoolText1(void *) override { return Unasked("person", "GetSchoolText1"); }
    bool GetSchoolText2(void *) override { return Unasked("person", "GetSchoolText2"); }
    bool CopySchoolName(void *) override { return Unasked("person", "CopySchoolName"); }
    bool GetMajorSemesterText1(void *) override { return Unasked("person", "GetMajorSemesterText1"); }
    bool GetMajorSemesterText2(void *) override { return Unasked("person", "GetMajorSemesterText2"); }
    int16_t GetMajorConstant1002() override { return Unasked("person", "GetMajorConstant1002"); }
    int16_t GetMajorConstant1003Total() override { return Unasked("person", "GetMajorConstant1003Total"); }
    int32_t GetSemesterYear() override { return Unasked("person", "GetSemesterYear"); }
    int32_t GetSemester() override { return Unasked("person", "GetSemester"); }
    bool CopyMajorName(void *) override { return Unasked("person", "CopyMajorName"); }
    bool CopyMajorText(void *) override { return Unasked("person", "CopyMajorText"); }
    ifaces::TokenObjectInfo *GetMajorObjectInfo() override { return Unasked("person", "GetMajorObjectInfo"); }
    bool InterpolatePersonData53(float, float, float, int16_t *) override
    {
        return Unasked("person", "InterpolatePersonData53");
    }
    int16_t RankPersonData04() override { return Unasked("person", "RankPersonData04"); }
    uint16_t GetPersonData04() override { return Unasked("person", "GetPersonData04"); }
    int32_t FindMajorConstantAbove999() override { return Unasked("person", "FindMajorConstantAbove999"); }
    int32_t GetReversedADNibble() override { return Unasked("person", "GetReversedADNibble"); }
    int16_t GetMajorConstantForAD() override { return Unasked("person", "GetMajorConstantForAD"); }
    int16_t GetMajorConstantForKey(uint32_t) override { return Unasked("person", "GetMajorConstantForKey"); }
    uint16_t GetPersonDataAD() override { return Unasked("person", "GetPersonDataAD"); }
    uint16_t GetPersonDataAC() override { return Unasked("person", "GetPersonDataAC"); }
    int16_t GetMajorConstant2002_0() override { return Unasked("person", "GetMajorConstant2002_0"); }
    int16_t GetMajorConstant2002_4() override { return Unasked("person", "GetMajorConstant2002_4"); }
    int16_t RankPersonData53() override { return Unasked("person", "RankPersonData53"); }
    int16_t RankMajorConstant2002() override { return Unasked("person", "RankMajorConstant2002"); }
    int16_t GetMajorConstant2002_1() override { return Unasked("person", "GetMajorConstant2002_1"); }
    uint16_t GetPersonDataC8() override { return Unasked("person", "GetPersonDataC8"); }
    uint32_t GetRunningTargetObjectGuid() override { return Unasked("person", "GetRunningTargetObjectGuid"); }
    uint32_t GetRunningTargetContainerGuid() override { return Unasked("person", "GetRunningTargetContainerGuid"); }
    uint16_t GetTargetObjectId() override { return Unasked("person", "GetTargetObjectId"); }
    uint16_t GetTargetContainerId() override { return Unasked("person", "GetTargetContainerId"); }
    uint16_t GetUnidentified5B6() override { return Unasked("person", "GetUnidentified5B6"); }
    void SetTargetObjectId(uint32_t) override { Unasked("person", "SetTargetObjectId"); }
    void SetTargetContainerId(uint32_t) override { Unasked("person", "SetTargetContainerId"); }
    // UNKNOWN: 0x520a60 keeps the low 16 bits at +0x5b6 of the person. Playing an animation gives it the id of the
    // object the animation is aimed at, or 0 (AnimatablePlay.cpp, AnimatableStartAnimation.cpp); no reader known yet.
    void SetUnidentified5B6(uint32_t) override { Unasked("person", "SetUnidentified5B6"); }
    bool PushInteraction(ifaces::cTSInteraction *) override { return Unasked("person", "PushInteraction"); }
    uint8_t CancelInteraction(uint32_t) override { return Unasked("person", "CancelInteraction"); }
    uint8_t TryCancelInteraction(uint32_t) override { return Unasked("person", "TryCancelInteraction"); }
    uint8_t CanCancelInteraction(uint32_t) override { return Unasked("person", "CanCancelInteraction"); }
    int16_t GetPendingCount() override { return Unasked("person", "GetPendingCount"); }
    int16_t GetActionQueueCount() override { return Unasked("person", "GetActionQueueCount"); }
    uint8_t HasPendingBelowPriority(int32_t) override { return Unasked("person", "HasPendingBelowPriority"); }
    ifaces::cTSInteraction *GetPendingAt(uint32_t) override { return Unasked("person", "GetPendingAt"); }
    ifaces::cTSInteraction *GetActionAt(uint32_t) override { return Unasked("person", "GetActionAt"); }
    ifaces::cTSInteraction *GetPreviousInteraction() override { return Unasked("person", "GetPreviousInteraction"); }
    ifaces::cTSInteraction *GetCurrentInteraction() override { return Unasked("person", "GetCurrentInteraction"); }
    ifaces::cTSInteraction *GetSelectedInteraction() override { return Unasked("person", "GetSelectedInteraction"); }
    int32_t GetStackObjectCount() override { return Unasked("person", "GetStackObjectCount"); }
    ifaces::cTSObject *GetStackObjectAt(int32_t) override { return Unasked("person", "GetStackObjectAt"); }
    int16_t GetStackObjectWordAt(int32_t) override { return Unasked("person", "GetStackObjectWordAt"); }
    uint8_t IsInteractingWith(uint32_t) override { return Unasked("person", "IsInteractingWith"); }
    bool HasPendingInterrupt() override { return Unasked("person", "HasPendingInterrupt"); }
    // UNKNOWN: 0x519790 returns the byte at +0x2ec of the person. While it is set, an animation that resumes may fade
    // out the track it kept (AnimatablePlay.cpp); no writer known yet.
    uint8_t GetUnidentified2EC() override { return Unasked("person", "GetUnidentified2EC"); }
    void SetUnidentified2EC(uint32_t) override { Unasked("person", "SetUnidentified2EC"); }
    void UpdateUnidentified2EC(bool) override { Unasked("person", "UpdateUnidentified2EC"); }
    void *GetAnimDefSource() override { return Unasked("person", "GetAnimDefSource"); }
    LOT_UNASKED(143) LOT_UNASKED(144)
    ifaces::cITSInventory *GetInventory() override { return Unasked("person", "GetInventory"); }
    ifaces::cITSInventory *GetSimInventory() override { return Unasked("person", "GetSimInventory"); }
    void GetActionParameters(uint32_t *, uint32_t *, int32_t *) override { Unasked("person", "GetActionParameters"); }
    LOT_UNASKED(148)
    void SetTemporaryObject(uint32_t) override { Unasked("person", "SetTemporaryObject"); }
    uint8_t FillAllowedOwnerIds(void *, int32_t) override { return Unasked("person", "FillAllowedOwnerIds"); }
    void SetMirroredDataB2(uint32_t) override { Unasked("person", "SetMirroredDataB2"); }
    void SetMirroredDataB0(uint32_t) override { Unasked("person", "SetMirroredDataB0"); }
    uint8_t CanPutInPersonalInventory(int32_t) override { return Unasked("person", "CanPutInPersonalInventory"); }
    int32_t StoreObjectRecords(uint32_t) override { return Unasked("person", "StoreObjectRecords"); }
    int16_t LoadFromSimInventory(int32_t) override { return Unasked("person", "LoadFromSimInventory"); }
    int16_t LoadFromLotInventory(int32_t) override { return Unasked("person", "LoadFromLotInventory"); }
    uint8_t ReadObjectRecordIds(int32_t, void *) override { return Unasked("person", "ReadObjectRecordIds"); }
    uint8_t DeleteObjectRecords(uint32_t) override { return Unasked("person", "DeleteObjectRecords"); }
    void DecrementCooldownCounter() override { Unasked("person", "DecrementCooldownCounter"); }
    void DecayPersonDataAC() override { Unasked("person", "DecayPersonDataAC"); }
    LOT_UNASKED(161)
    void CollectLearnedBehaviors(void *, uint32_t, int32_t) override { Unasked("person", "CollectLearnedBehaviors"); }
    LOT_UNASKED(163) LOT_UNASKED(164)
    int32_t RankPersonData14() override { return Unasked("person", "RankPersonData14"); }
    void ApplyPetScale() override { Unasked("person", "ApplyPetScale"); }
    void SetExtraBit(uint32_t) override { Unasked("person", "SetExtraBit"); }
    bool TestExtraBit(uint32_t) override { return Unasked("person", "TestExtraBit"); }
    void ClearExtraWords(uint32_t) override { Unasked("person", "ClearExtraWords"); }
    uint32_t GetExtraWord(int32_t) override { return Unasked("person", "GetExtraWord"); }
    void SetExtraWord(int32_t, uint32_t) override { Unasked("person", "SetExtraWord"); }

protected:
    const WalkerState &mState;
    ifaces::cTSObject &mObject;
};
#undef LOT_UNASKED

class Walker : public cIGZUnknown {
public:
    Walker(uint16_t objectId, const Body &body) : mObject(mState, *this), mPerson(mState, mObject)
    {
        mState.objectId = objectId;
        mState.body = body;
    }
    Walker(const Walker &) = delete; // its faces refer to its own state
    Walker &operator=(const Walker &) = delete;

    void Place(float x, float y, int32_t level, int32_t facingNotch)
    {
        mState.position[0] = x;
        mState.position[1] = y;
        mState.level = level;
        mState.facingNotch = facingNotch;
    }
    void Resize(float halfWidth, float halfLength)
    {
        mState.body.halfWidth = halfWidth;
        mState.body.halfLength = halfLength;
    }
    uint16_t Id() const { return mState.objectId; }
    ifaces::cTSObject *Object() { return &mObject; }

    bool QueryInterface(uint32_t iid, void **out) override
    {
        if (iid == kObjectIid)
            *out = &mObject;
        else if (iid == kPersonIid)
            *out = &mPerson;
        else
            return false;
        return true;
    }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }

private:
    WalkerState mState;
    WalkerObject mObject;
    WalkerPerson mPerson;
};

// The simulation's objects, with one walker at a time among them.
class RoutedObjects : public lotstandins::ObjectTable {
public:
    void SetWalker(Walker *walker) { mWalker = walker; }
    void *FindObject(int32_t id) override
    {
        return mWalker && id == mWalker->Id() ? static_cast<void *>(mWalker->Object()) : nullptr;
    }

private:
    Walker *mWalker = nullptr;
};

} // namespace lotroute
