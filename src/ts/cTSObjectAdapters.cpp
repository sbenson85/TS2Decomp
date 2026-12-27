// Qualified non-virtual hook adapters and cross-face virtual overrides for cTSObject (lane 261221n).
// Every adapter calls cTSObject::<Method> with qualified dispatch so RVA hooks never jump through a vcall thunk.
#include "ts/cTSObject.h"

#include "simantics/OperandReader.h"
#include "simantics/PrimDispatch.h"
#include "simantics/TokenExpander.h"
#include "simantics/TreeSimObject.h"
#include "simantics/TreeSimRunNode.h"

#include <cstdint>
#include <new>

// ---- Face-forwarding and folded shared_vf_* virtual overrides ----

uint32_t cTSObject::AddRef() { return cEdithObject::AddRef(); }
uint32_t cTSObject::Release() { return cEdithObject::Release(); }
cITSTreeSim *cTSObject::GetTreeSim() { return static_cast<cITSTreeSim *>(this); }
bool cTSObject::AddComponent(uint32_t id, cIEdithObjectAggregate *object) { return cEdithObject::AddComponent(id, object); }
bool cTSObject::QueryComponent(uint32_t id, uint32_t iid, void **out) { return cEdithObject::QueryComponent(id, iid, out); }
bool cTSObject::RemoveComponent(cIEdithObjectAggregate *object) { return cEdithObject::RemoveComponent(object); }
bool cTSObject::RemoveComponentById(uint32_t id) { return cEdithObject::RemoveComponentById(id); }
int16_t cTSObject::GetOwner2WordCount() { return mOwnerTable2Count; }
uint32_t cTSObject::GetUnidentified284() { return mObjectGroupId; }
ObjectRegistry *cTSObject::GetObjectModule() { return mObjectRegistry; }
uint32_t cTSObject::GetContainerSlotCount() { return mModelSlots.Size(); }
float *cTSObject::GetLeadTileOffset(float *out) { out[0] = 0.0f; out[1] = 0.0f; out[2] = 0.0f; return out; }
const cITSObject *cTSObject::GetObjectKeyConst() const { return this; }
cITSObject *cTSObject::GetObjectKey() { return this; }
uint32_t cTSObject::UnidentifiedSlot105() { return 0; }
const cITSRelationshipTable *cTSObject::GetRelationshipTable() const { return mAttachment; }
cITSRelationshipTable *cTSObject::GetUseCounters() { return mAttachment; }
bool cTSObject::SharesGroupWith(cITSObject *other) { return other == static_cast<cITSObject *>(this); }
bool cTSObject::IsClosestTileForRoutingSlot(int32_t /*slotIndex*/) { return true; }
uint32_t cTSObject::GetUnidentified194() { return mUnidentified194; }
cITSStringSet *cTSObject::GetStringSet() { return mStringSet; }
const cITSObject *cTSObject::GetResolvedObjectConst() const { return this; }
cITSObject *cTSObject::GetResolvedObject() { return this; }
bool cTSObject::HandleObjectReset(ifaces::cTSObject * /*removedObject*/) { return false; }
void cTSObject::UnidentifiedSlot335() {}
void cTSObject::OnDetach() {}
bool cTSObject::ShouldSkipReset(uint32_t /*flag*/) { return false; }
void cTSObject::UnidentifiedSlot338() {}
void cTSObject::UnidentifiedSlot339() {}
void cTSObject::UnidentifiedSlot341() {}
void cTSObject::UnidentifiedSlot345(cTSObject * /*stackObject*/, uint32_t /*arg*/) {}
bool cTSObject::UnidentifiedSlot357() { return true; }

// ---- Cross-face virtual overrides delegating to existing verified simulation bodies ----

int32_t cTSObject::RunNode(cTSTreeStackElem *frame, ifaces::cTSBehaviorNode *node)
{
    return reinterpret_cast<TreeRunNodeObject *>(this)->RunNode(frame, node);
}

uint16_t cTSObject::ReadOperand(uint32_t kind, uint32_t id, void *dest, void *floatDest, void *zeroed,
                                uint32_t clearFlag, uint32_t unused)
{
    return static_cast<uint16_t>(reinterpret_cast<SimOperandSource *>(static_cast<cEdithObject *>(this))
                                     ->Read(static_cast<int32_t>(kind), id, static_cast<SimDataRef *>(dest),
                                            static_cast<uint32_t *>(floatDest), static_cast<uint32_t *>(zeroed),
                                            clearFlag, unused));
}

uint8_t cTSObject::CallTree(ifaces::TreeOwner *owner, uint32_t stackObjectId, uint32_t treeId,
                            uint32_t runObjectId, uint32_t unidentified1c, uint16_t *args, uint32_t result,
                            uint32_t unidentifiedFlag)
{
    return reinterpret_cast<TreeSimObject *>(static_cast<cEdithObject *>(this))
        ->CallTree(owner, stackObjectId, treeId, runObjectId, unidentified1c, args, result, unidentifiedFlag);
}

uint8_t cTSObject::RunToCompletion(uint32_t actor, uint32_t reportSuccess, uint32_t announceStart)
{
    return reinterpret_cast<TreeSimObject *>(static_cast<cEdithObject *>(this))
        ->RunToCompletion(actor, reportSuccess, announceStart);
}

void cTSObject::ExpandStringTokens(cIGZString *text, int16_t stackObjectId, ifaces::cTSTreeStackElem *frame,
                                   int16_t *outPair, void **outPerson)
{
    reinterpret_cast<TokenObject *>(this)->ExpandStringTokens(text, stackObjectId, frame, outPair, outPerson);
}

uint8_t cTSObject::RunPrimitive(void *frame, void *node, int32_t *result)
{
    return DispatchPrimitive(this, frame, node, result, DefaultPrimHandlers());
}

// ---- Hook-table adapters ----

void __fastcall cTSObjectAdapters::Destruct(Self *self, void *)
{
    [[msvc::forceinline_calls]] self->cTSObject::~cTSObject();
}

cTSObject *__fastcall cTSObjectAdapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cTSObject::~cTSObject();
    if (flags & 1) ::operator delete(self, sizeof(cTSObject));
    return self;
}

uint8_t __fastcall cTSObjectAdapters::CallTree(SimFace *face, void *, ifaces::TreeOwner *owner,
                                               uint32_t stackObjectId, uint32_t treeId, uint32_t runObjectId,
                                               uint32_t unidentified1c, uint16_t *args, uint32_t result,
                                               uint32_t unidentifiedFlag)
{
    [[msvc::forceinline_calls]] return static_cast<cTSObject *>(face)->cTSObject::CallTree(
        owner, stackObjectId, treeId, runObjectId, unidentified1c, args, result, unidentifiedFlag);
}

uint8_t __fastcall cTSObjectAdapters::RunToCompletion(SimFace *face, void *, uint32_t actor,
                                                      uint32_t reportSuccess, uint32_t announceStart)
{
    [[msvc::forceinline_calls]] return static_cast<cTSObject *>(face)->cTSObject::RunToCompletion(
        actor, reportSuccess, announceStart);
}
bool __fastcall cTSObjectAdapters::QueryInterface(Self *self, void *, uint32_t iid, void **out) { [[msvc::forceinline_calls]] return self->cTSObject::QueryInterface(iid, out); }
bool __fastcall cTSObjectAdapters::Write(Self *self, void *, ifaces::cIGZOStream *stream) { [[msvc::forceinline_calls]] return self->cTSObject::Write(stream); }
bool __fastcall cTSObjectAdapters::Read(Self *self, void *, ifaces::cIGZIStream *stream) { [[msvc::forceinline_calls]] return self->cTSObject::Read(stream); }
uint32_t __fastcall cTSObjectAdapters::GetGZCLSID(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::GetGZCLSID(); }
cIEdithObject *__fastcall cTSObjectAdapters::GetEdithObject(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::GetEdithObject(); }
uint8_t __fastcall cTSObjectAdapters::QueryModelInterface(Self *self, void *, uint32_t classId, uint32_t iid, void **out) { [[msvc::forceinline_calls]] return self->cTSObject::QueryModelInterface(classId, iid, out); }
uint16_t __fastcall cTSObjectAdapters::GetAttribute(Self *self, void *, uint32_t index) { [[msvc::forceinline_calls]] return self->cTSObject::GetAttribute(index); }
void __fastcall cTSObjectAdapters::SetAttribute(Self *self, void *, uint32_t index, uint32_t value) { [[msvc::forceinline_calls]] self->cTSObject::SetAttribute(index, value); }
int16_t __fastcall cTSObjectAdapters::GetOwnerWord(Self *self, void *, uint32_t index) { [[msvc::forceinline_calls]] return self->cTSObject::GetOwnerWord(index); }
void __fastcall cTSObjectAdapters::SetOwnerWord(Self *self, void *, uint32_t index, uint32_t value) { [[msvc::forceinline_calls]] self->cTSObject::SetOwnerWord(index, value); }
int16_t __fastcall cTSObjectAdapters::GetOwner2Word(Self *self, void *, uint32_t index) { [[msvc::forceinline_calls]] return self->cTSObject::GetOwner2Word(index); }
void __fastcall cTSObjectAdapters::SetOwner2Word(Self *self, void *, uint32_t index, uint32_t value) { [[msvc::forceinline_calls]] self->cTSObject::SetOwner2Word(index, value); }
int16_t __fastcall cTSObjectAdapters::GetArgument(Self *self, void *, uint32_t index) { [[msvc::forceinline_calls]] return self->cTSObject::GetArgument(index); }
void __fastcall cTSObjectAdapters::SetArgument(Self *self, void *, uint32_t index, uint32_t value) { [[msvc::forceinline_calls]] self->cTSObject::SetArgument(index, value); }
int16_t __fastcall cTSObjectAdapters::GetOwnerWordCount(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::GetOwnerWordCount(); }
void __fastcall cTSObjectAdapters::SetOwnerWordCount(Self *self, void *, uint32_t count) { [[msvc::forceinline_calls]] self->cTSObject::SetOwnerWordCount(count); }
void __fastcall cTSObjectAdapters::SetOwner2WordCount(Self *self, void *, uint32_t count) { [[msvc::forceinline_calls]] self->cTSObject::SetOwner2WordCount(count); }
uint8_t __fastcall cTSObjectAdapters::TestFlags(Self *self, void *, uint32_t mask) { [[msvc::forceinline_calls]] return self->cTSObject::TestFlags(mask); }
void __fastcall cTSObjectAdapters::SetFlags(Self *self, void *, uint32_t mask, uint8_t on) { [[msvc::forceinline_calls]] self->cTSObject::SetFlags(mask, on); }
void __fastcall cTSObjectAdapters::SetStateFlags(Self *self, void *, uint32_t flags) { [[msvc::forceinline_calls]] self->cTSObject::SetStateFlags(flags); }
uint32_t __fastcall cTSObjectAdapters::GetStateFlags(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::GetStateFlags(); }
uint8_t __fastcall cTSObjectAdapters::TestSecondaryFlags(Self *self, void *, uint32_t mask) { [[msvc::forceinline_calls]] return self->cTSObject::TestSecondaryFlags(mask); }
void __fastcall cTSObjectAdapters::SetSecondaryFlags(Self *self, void *, uint32_t mask, uint8_t on) { [[msvc::forceinline_calls]] self->cTSObject::SetSecondaryFlags(mask, on); }
uint32_t __fastcall cTSObjectAdapters::SetLowStateFlags(Self *self, void *, uint32_t flags) { [[msvc::forceinline_calls]] return self->cTSObject::SetLowStateFlags(flags); }
uint32_t __fastcall cTSObjectAdapters::GetLowStateFlags(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::GetLowStateFlags(); }
int32_t *__fastcall cTSObjectAdapters::GetFixedPosition(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::GetFixedPosition(); }
void __fastcall cTSObjectAdapters::CopyFixedPosition(Self *self, void *, int32_t *out) { [[msvc::forceinline_calls]] self->cTSObject::CopyFixedPosition(out); }
int32_t *__fastcall cTSObjectAdapters::GetFixedPositionCopy(Self *self, void *, int32_t *out) { [[msvc::forceinline_calls]] return self->cTSObject::GetFixedPositionCopy(out); }
int16_t __fastcall cTSObjectAdapters::GetCategory(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::GetCategory(); }
uint32_t __fastcall cTSObjectAdapters::SetLevel(Self *self, void *, uint32_t level) { [[msvc::forceinline_calls]] return self->cTSObject::SetLevel(level); }
void __fastcall cTSObjectAdapters::SetOwner(Self *self, void *, uint32_t ownerId, uint32_t ownerData, uint8_t propagate) { [[msvc::forceinline_calls]] self->cTSObject::SetOwner(ownerId, ownerData, propagate); }
void __fastcall cTSObjectAdapters::SetCastsShadow(Self *self, void *, uint8_t casts) { [[msvc::forceinline_calls]] self->cTSObject::SetCastsShadow(casts); }
float *__fastcall cTSObjectAdapters::GetPlacedPosition(Self *self, void *, float *out) { [[msvc::forceinline_calls]] return self->cTSObject::GetPlacedPosition(out); }
float *__fastcall cTSObjectAdapters::GetWorldPosition(Self *self, void *, float *out) { [[msvc::forceinline_calls]] return self->cTSObject::GetWorldPosition(out); }
float *__fastcall cTSObjectAdapters::GetDefinitionKey(Self *self, void *, float *out) { [[msvc::forceinline_calls]] return self->cTSObject::GetDefinitionKey(out); }
int32_t __fastcall cTSObjectAdapters::GetFacingNotch(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::GetFacingNotch(); }
float __fastcall cTSObjectAdapters::GetStandingHeight(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::GetStandingHeight(); }
float __fastcall cTSObjectAdapters::GetHeightOffset(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::GetHeightOffset(); }
float __fastcall cTSObjectAdapters::GetPortalPointOffset(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::GetPortalPointOffset(); }
uint16_t __fastcall cTSObjectAdapters::GetObjectId(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::GetObjectId(); }
void __fastcall cTSObjectAdapters::SetObjectId(Self *self, void *, uint32_t id) { [[msvc::forceinline_calls]] self->cTSObject::SetObjectId(id); }
void __fastcall cTSObjectAdapters::SetLightingOverride(Self *self, void *, uint8_t enabled, uint32_t value) { [[msvc::forceinline_calls]] self->cTSObject::SetLightingOverride(enabled, value); }
uint8_t __fastcall cTSObjectAdapters::GetLightingOverride(Self *self, void *, uint32_t *out) { [[msvc::forceinline_calls]] return self->cTSObject::GetLightingOverride(out); }
int32_t __fastcall cTSObjectAdapters::GetDefinitionField12(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::GetDefinitionField12(); }
int32_t __fastcall cTSObjectAdapters::GetTableEntry1OrField12(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::GetTableEntry1OrField12(); }
int32_t __fastcall cTSObjectAdapters::GetTableEntry2OrField12(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::GetTableEntry2OrField12(); }
uint16_t __fastcall cTSObjectAdapters::SnapshotDataWord7(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::SnapshotDataWord7(); }
uint16_t __fastcall cTSObjectAdapters::SnapshotDataWord56(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::SnapshotDataWord56(); }
void __fastcall cTSObjectAdapters::NotifyStateChanged(Self *self, void *) { [[msvc::forceinline_calls]] self->cTSObject::NotifyStateChanged(); }
void __fastcall cTSObjectAdapters::SetUnidentified284(Self *self, void *, uint32_t value) { [[msvc::forceinline_calls]] self->cTSObject::SetUnidentified284(value); }
cIGZUnknown *__fastcall cTSObjectAdapters::GetUnidentified23C(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::GetUnidentified23C(); }
void __fastcall cTSObjectAdapters::SetUnidentified23C(Self *self, void *, cIGZUnknown *object) { [[msvc::forceinline_calls]] self->cTSObject::SetUnidentified23C(object); }
cITSObjectSelector *__fastcall cTSObjectAdapters::GetObjectInfo(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::GetObjectInfo(); }
void __fastcall cTSObjectAdapters::SetObjectInfo(Self *self, void *, cITSObjectSelector *selector) { [[msvc::forceinline_calls]] self->cTSObject::SetObjectInfo(selector); }
ifaces::cITSObjectDefinition *__fastcall cTSObjectAdapters::GetAttributeTable(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::GetAttributeTable(); }
uint32_t __fastcall cTSObjectAdapters::GetSlotCount(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::GetSlotCount(); }
void *__fastcall cTSObjectAdapters::GetSlot(Self *self, void *, int32_t index) { [[msvc::forceinline_calls]] return self->cTSObject::GetSlot(index); }
ifaces::cTSObject *__fastcall cTSObjectAdapters::GetSlotObject(Self *self, void *, int32_t index) { [[msvc::forceinline_calls]] return self->cTSObject::GetSlotObject(index); }
float __fastcall cTSObjectAdapters::GetSlotStackHeight(Self *self, void *, int32_t slot) { [[msvc::forceinline_calls]] return self->cTSObject::GetSlotStackHeight(slot); }
ifaces::cTSObject *__fastcall cTSObjectAdapters::GetLinkedObject(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::GetLinkedObject(); }
uint8_t __fastcall cTSObjectAdapters::HasLinkedObject(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::HasLinkedObject(); }
int16_t __fastcall cTSObjectAdapters::GetContainerId(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::GetContainerId(); }
int16_t __fastcall cTSObjectAdapters::GetContainerSlot(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::GetContainerSlot(); }
float *__fastcall cTSObjectAdapters::GetSlotOffset(Self *self, void *, float *out, uint32_t index) { [[msvc::forceinline_calls]] return self->cTSObject::GetSlotOffset(out, index); }
float *__fastcall cTSObjectAdapters::GetRoutingSlotOffset(Self *self, void *, float *out, uint32_t index, float radius) { [[msvc::forceinline_calls]] return self->cTSObject::GetRoutingSlotOffset(out, index, radius); }
float *__fastcall cTSObjectAdapters::GetTargetSlotOffset(Self *self, void *, float *out, uint32_t index) { [[msvc::forceinline_calls]] return self->cTSObject::GetTargetSlotOffset(out, index); }
float *__fastcall cTSObjectAdapters::GetSlotPosition(Self *self, void *, float *out, uint32_t index) { [[msvc::forceinline_calls]] return self->cTSObject::GetSlotPosition(out, index); }
float *__fastcall cTSObjectAdapters::GetBonePosition(Self *self, void *, float *out, uint32_t index, float radius) { [[msvc::forceinline_calls]] return self->cTSObject::GetBonePosition(out, index, radius); }
float *__fastcall cTSObjectAdapters::GetModelSlotPosition(Self *self, void *, float *out, uint32_t index) { [[msvc::forceinline_calls]] return self->cTSObject::GetModelSlotPosition(out, index); }
uint32_t __fastcall cTSObjectAdapters::GetRoutingSlotSubCount(Self *self, void *, cITSSlot *slot, uint8_t throwOnFail) { [[msvc::forceinline_calls]] return self->cTSObject::GetRoutingSlotSubCount(slot, throwOnFail); }
uint8_t __fastcall cTSObjectAdapters::GetSlotName(Self *self, void *, cITSSlot *slot, uint32_t index, cIGZString *name, uint8_t throwOnFail) { [[msvc::forceinline_calls]] return self->cTSObject::GetSlotName(slot, index, name, throwOnFail); }
float *__fastcall cTSObjectAdapters::GetSlotWorldOffset(Self *self, void *, float *out, cITSSlot *slot, int32_t index, float radius) { [[msvc::forceinline_calls]] return self->cTSObject::GetSlotWorldOffset(out, slot, index, radius); }
int32_t __fastcall cTSObjectAdapters::GetSlotFacing(Self *self, void *, cITSSlot *slot, uint32_t index) { [[msvc::forceinline_calls]] return self->cTSObject::GetSlotFacing(slot, index); }
float *__fastcall cTSObjectAdapters::GetGroundPosition(Self *self, void *, float *out) { [[msvc::forceinline_calls]] return self->cTSObject::GetGroundPosition(out); }
ifaces::cITSTreeTable *__fastcall cTSObjectAdapters::GetInteractionTable(Self *self, void *, bool notify) { [[msvc::forceinline_calls]] return self->cTSObject::GetInteractionTable(notify); }
bool __fastcall cTSObjectAdapters::LoadInteractionTable(Self *self, void *, uint8_t instance, uint8_t groupSource, uint32_t messageData) { [[msvc::forceinline_calls]] return self->cTSObject::LoadInteractionTable(instance, groupSource, messageData); }
cITSBehavior *__fastcall cTSObjectAdapters::GetTreeOwner(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::GetTreeOwner(); }
cITSObjectFileRef *__fastcall cTSObjectAdapters::GetSourceFileRef(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::GetSourceFileRef(); }
ifaces::cIEdithObjectFunctionTable *__fastcall cTSObjectAdapters::GetFunctionTable(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::GetFunctionTable(); }
const char *__fastcall cTSObjectAdapters::GetName(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::GetName(); }
uint32_t __fastcall cTSObjectAdapters::GetEntryTreeId(Self *self, void *, uint32_t entry) { [[msvc::forceinline_calls]] return self->cTSObject::GetEntryTreeId(entry); }
uint32_t __fastcall cTSObjectAdapters::GetEntryFalseTreeId(Self *self, void *, uint32_t entry) { [[msvc::forceinline_calls]] return self->cTSObject::GetEntryFalseTreeId(entry); }
int32_t __fastcall cTSObjectAdapters::GetMasterDefinitionField3D(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::GetMasterDefinitionField3D(); }
int32_t __fastcall cTSObjectAdapters::ObjectKind(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::ObjectKind(); }
bool __fastcall cTSObjectAdapters::IsKind8Or9(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::IsKind8Or9(); }
bool __fastcall cTSObjectAdapters::HasFlag0OrAttribute28Bit12(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::HasFlag0OrAttribute28Bit12(); }
uint8_t *__fastcall cTSObjectAdapters::GetTileBytes(Self *self, void *, uint8_t *out) { [[msvc::forceinline_calls]] return self->cTSObject::GetTileBytes(out); }
void __fastcall cTSObjectAdapters::SaveAnimationTempState(Self *self, void *) { [[msvc::forceinline_calls]] self->cTSObject::SaveAnimationTempState(); }
void __fastcall cTSObjectAdapters::RestoreAnimationTempState(Self *self, void *) { [[msvc::forceinline_calls]] self->cTSObject::RestoreAnimationTempState(); }
uint8_t __fastcall cTSObjectAdapters::ForwardsPrimitives(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::ForwardsPrimitives(); }
uint8_t __fastcall cTSObjectAdapters::GetCastsShadow(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::GetCastsShadow(); }
bool __fastcall cTSObjectAdapters::UnidentifiedSlot107(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::UnidentifiedSlot107(); }
int32_t __fastcall cTSObjectAdapters::GetScaledAttribute29Or69(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::GetScaledAttribute29Or69(); }
int32_t __fastcall cTSObjectAdapters::GetAttribute29Or69(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::GetAttribute29Or69(); }
bool __fastcall cTSObjectAdapters::GetClaimLabel(Self *self, void *, cRZString *label) { [[msvc::forceinline_calls]] return self->cTSObject::GetClaimLabel(label); }
uint16_t __fastcall cTSObjectAdapters::GetRugMaterialKind(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::GetRugMaterialKind(); }
bool __fastcall cTSObjectAdapters::HasAutonomousInteractions(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::HasAutonomousInteractions(); }
int32_t __fastcall cTSObjectAdapters::GetDefinitionField45(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::GetDefinitionField45(); }
bool __fastcall cTSObjectAdapters::IsKind5Object(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::IsKind5Object(); }
bool __fastcall cTSObjectAdapters::ShouldDeleteOnLotReset(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::ShouldDeleteOnLotReset(); }
bool __fastcall cTSObjectAdapters::HasDefinitionFields27Or28Or45(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::HasDefinitionFields27Or28Or45(); }
uint32_t __fastcall cTSObjectAdapters::HasStateFlags14(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::HasStateFlags14(); }
bool __fastcall cTSObjectAdapters::IsKind9OrAttributeFlag400(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::IsKind9OrAttributeFlag400(); }
uint32_t __fastcall cTSObjectAdapters::HasActiveAnimationState(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::HasActiveAnimationState(); }
bool __fastcall cTSObjectAdapters::IsKind2Object(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::IsKind2Object(); }
bool __fastcall cTSObjectAdapters::HasSlotFlag1A(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::HasSlotFlag1A(); }
uint32_t __fastcall cTSObjectAdapters::IsSlotBlocked1B(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::IsSlotBlocked1B(); }
uint32_t __fastcall cTSObjectAdapters::IsMultiSlotSeat(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::IsMultiSlotSeat(); }
bool __fastcall cTSObjectAdapters::HasPostTransform(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::HasPostTransform(); }
uint32_t __fastcall cTSObjectAdapters::HasPlacementQuadFlags(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::HasPlacementQuadFlags(); }
float __fastcall cTSObjectAdapters::GetDistanceScale(Self *self, void *, ifaces::cTSObject *other, float levelHeight) { [[msvc::forceinline_calls]] return self->cTSObject::GetDistanceScale(other, levelHeight); }
bool __fastcall cTSObjectAdapters::IsAttribute8Bit5Set(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::IsAttribute8Bit5Set(); }
bool __fastcall cTSObjectAdapters::HasAttribute3C(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::HasAttribute3C(); }
uint16_t __fastcall cTSObjectAdapters::GetOwnerId(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::GetOwnerId(); }
uint32_t __fastcall cTSObjectAdapters::GetOwnerData(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::GetOwnerData(); }
bool __fastcall cTSObjectAdapters::HasAttributeF(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::HasAttributeF(); }
bool __fastcall cTSObjectAdapters::HasPositiveAttribute27(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::HasPositiveAttribute27(); }
bool __fastcall cTSObjectAdapters::IsAttribute8Bit9Set(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::IsAttribute8Bit9Set(); }
bool __fastcall cTSObjectAdapters::IsAttribute28Bit5Set(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::IsAttribute28Bit5Set(); }
bool __fastcall cTSObjectAdapters::IsAttribute8Bit11Set(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::IsAttribute8Bit11Set(); }
bool __fastcall cTSObjectAdapters::NotifiesWorldOnUnplace(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::NotifiesWorldOnUnplace(); }
bool __fastcall cTSObjectAdapters::IsAttribute8Bit12Set(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::IsAttribute8Bit12Set(); }
bool __fastcall cTSObjectAdapters::IsAttribute8Bit13Set(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::IsAttribute8Bit13Set(); }
bool __fastcall cTSObjectAdapters::IsAttribute28Bit11Set(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::IsAttribute28Bit11Set(); }
bool __fastcall cTSObjectAdapters::IsAttribute28Bit10Set(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::IsAttribute28Bit10Set(); }
bool __fastcall cTSObjectAdapters::IsAttribute28Bit9Set(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::IsAttribute28Bit9Set(); }
bool __fastcall cTSObjectAdapters::UnidentifiedSlot144(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::UnidentifiedSlot144(); }
bool __fastcall cTSObjectAdapters::HasSiteFlag12(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::HasSiteFlag12(); }
bool __fastcall cTSObjectAdapters::LacksSiteFlag12(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::LacksSiteFlag12(); }
bool __fastcall cTSObjectAdapters::IsAttribute28Bit6Set(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::IsAttribute28Bit6Set(); }
bool __fastcall cTSObjectAdapters::IsAttribute28Bit8Set(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::IsAttribute28Bit8Set(); }
bool __fastcall cTSObjectAdapters::IsAttribute62Bit2Set(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::IsAttribute62Bit2Set(); }
bool __fastcall cTSObjectAdapters::IsAttribute62Bit4Set(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::IsAttribute62Bit4Set(); }
bool __fastcall cTSObjectAdapters::IsAttribute62Bit5Set(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::IsAttribute62Bit5Set(); }
uint16_t __fastcall cTSObjectAdapters::GetFlagsWord(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::GetFlagsWord(); }
uint16_t __fastcall cTSObjectAdapters::GetPlacementFlags(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::GetPlacementFlags(); }
uint16_t __fastcall cTSObjectAdapters::GetAttribute67(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::GetAttribute67(); }
bool __fastcall cTSObjectAdapters::IsSnowExemptFlag(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::IsSnowExemptFlag(); }
bool __fastcall cTSObjectAdapters::HasPlacementFlag12(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::HasPlacementFlag12(); }
uint8_t __fastcall cTSObjectAdapters::MatchesPlacementSegmentA(Self *self, void *, const uint32_t *segment) { [[msvc::forceinline_calls]] return self->cTSObject::MatchesPlacementSegmentA(segment); }
uint8_t __fastcall cTSObjectAdapters::MatchesPlacementSegmentB(Self *self, void *, const uint32_t *segment) { [[msvc::forceinline_calls]] return self->cTSObject::MatchesPlacementSegmentB(segment); }
int32_t __fastcall cTSObjectAdapters::CountPlacementCorners(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::CountPlacementCorners(); }
int32_t __fastcall cTSObjectAdapters::CountPlacementSegmentsB(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::CountPlacementSegmentsB(); }
int32_t __fastcall cTSObjectAdapters::GetFootprintTileCount(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::GetFootprintTileCount(); }
int32_t __fastcall cTSObjectAdapters::CountAttribute67LowBits(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::CountAttribute67LowBits(); }
float *__fastcall cTSObjectAdapters::GetPlacementSegmentA(Self *self, void *, float *out, int32_t index) { [[msvc::forceinline_calls]] return self->cTSObject::GetPlacementSegmentA(out, index); }
float *__fastcall cTSObjectAdapters::GetPlacementCornerRect(Self *self, void *, float *out, int32_t index) { [[msvc::forceinline_calls]] return self->cTSObject::GetPlacementCornerRect(out, index); }
float *__fastcall cTSObjectAdapters::GetPlacementSegmentB(Self *self, void *, float *out, int32_t index) { [[msvc::forceinline_calls]] return self->cTSObject::GetPlacementSegmentB(out, index); }
float *__fastcall cTSObjectAdapters::GetAttribute67SegmentA(Self *self, void *, float *out, int32_t index) { [[msvc::forceinline_calls]] return self->cTSObject::GetAttribute67SegmentA(out, index); }
float *__fastcall cTSObjectAdapters::GetAttribute67CornerRect(Self *self, void *, float *out, int32_t index) { [[msvc::forceinline_calls]] return self->cTSObject::GetAttribute67CornerRect(out, index); }
float *__fastcall cTSObjectAdapters::GetPlacementCornerRectB(Self *self, void *, float *out, int32_t index) { [[msvc::forceinline_calls]] return self->cTSObject::GetPlacementCornerRectB(out, index); }
float *__fastcall cTSObjectAdapters::GetFootprintTileRect(Self *self, void *, float *out, int32_t index) { [[msvc::forceinline_calls]] return self->cTSObject::GetFootprintTileRect(out, index); }
void __fastcall cTSObjectAdapters::SetFacing(Self *self, void *, int32_t *facing, uint32_t flag) { [[msvc::forceinline_calls]] self->cTSObject::SetFacing(facing, flag); }
void __fastcall cTSObjectAdapters::SetPosition(Self *self, void *, nTSWorld::WorldPoint *position, float height, uint32_t flags) { [[msvc::forceinline_calls]] self->cTSObject::SetPosition(position, height, flags); }
void __fastcall cTSObjectAdapters::SetHeightOffset(Self *self, void *, float height) { [[msvc::forceinline_calls]] self->cTSObject::SetHeightOffset(height); }
void __fastcall cTSObjectAdapters::SetVerticalExtent(Self *self, void *, float bottom, float top) { [[msvc::forceinline_calls]] self->cTSObject::SetVerticalExtent(bottom, top); }
void __fastcall cTSObjectAdapters::PutInContainerSlot(Self *self, void *, ifaces::cTSObject *container, int32_t slot, uint32_t flag) { [[msvc::forceinline_calls]] self->cTSObject::PutInContainerSlot(container, slot, flag); }
void __fastcall cTSObjectAdapters::RemoveFromContainerSlot(Self *self, void *, bool unplace, bool partOnly) { [[msvc::forceinline_calls]] self->cTSObject::RemoveFromContainerSlot(unplace, partOnly); }
void __fastcall cTSObjectAdapters::SetFacingAndNotify(Self *self, void *, uint32_t facing) { [[msvc::forceinline_calls]] self->cTSObject::SetFacingAndNotify(facing); }
void __fastcall cTSObjectAdapters::NoteWorldPosition(Self *self, void *, uint32_t position, float value) { [[msvc::forceinline_calls]] self->cTSObject::NoteWorldPosition(position, value); }
void __fastcall cTSObjectAdapters::PlaceInContainerSlot(Self *self, void *, ifaces::cTSObject *container, int32_t slot) { [[msvc::forceinline_calls]] self->cTSObject::PlaceInContainerSlot(container, slot); }
void __fastcall cTSObjectAdapters::NotifyEvent12(Self *self, void *) { [[msvc::forceinline_calls]] self->cTSObject::NotifyEvent12(); }
void __fastcall cTSObjectAdapters::NotifyEvent50(Self *self, void *) { [[msvc::forceinline_calls]] self->cTSObject::NotifyEvent50(); }
uint8_t __fastcall cTSObjectAdapters::GetSpatialFootprint(Self *self, void *, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4, uint32_t a5, uint32_t a6) { [[msvc::forceinline_calls]] return self->cTSObject::GetSpatialFootprint(a1, a2, a3, a4, a5, a6); }
uint32_t __fastcall cTSObjectAdapters::GetTileFootprintRects(Self *self, void *, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4, uint32_t a5) { [[msvc::forceinline_calls]] return self->cTSObject::GetTileFootprintRects(a1, a2, a3, a4, a5); }
float __fastcall cTSObjectAdapters::GetModelLuminance(Self *self, void *, uint32_t key) { [[msvc::forceinline_calls]] return self->cTSObject::GetModelLuminance(key); }
float __fastcall cTSObjectAdapters::GetModelSampleLuminance(Self *self, void *, int16_t index) { [[msvc::forceinline_calls]] return self->cTSObject::GetModelSampleLuminance(index); }
bool __fastcall cTSObjectAdapters::PlanRoute(Self *self, void *, const TSObjectRouteRequest *request, nTSWorld::WorldPoint *outPosition, int32_t *outFacing) { [[msvc::forceinline_calls]] return self->cTSObject::PlanRoute(request, outPosition, outFacing); }
void __fastcall cTSObjectAdapters::GetCellPosition(Self *self, void *, int32_t *cellXY, int32_t *level, ifaces::cTSObject **container, int16_t *containerSlot, uint8_t *available) { [[msvc::forceinline_calls]] self->cTSObject::GetCellPosition(cellXY, level, container, containerSlot, available); }
uint8_t __fastcall cTSObjectAdapters::IsAvailable(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::IsAvailable(); }
bool __fastcall cTSObjectAdapters::UnidentifiedSlot189(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::UnidentifiedSlot189(); }
uint8_t __fastcall cTSObjectAdapters::IsBusy(Self *self, void *, bool includeQueued) { [[msvc::forceinline_calls]] return self->cTSObject::IsBusy(includeQueued); }
bool __fastcall cTSObjectAdapters::IsKind8Or9B(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::IsKind8Or9B(); }
bool __fastcall cTSObjectAdapters::HasTree6(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::HasTree6(); }
void __fastcall cTSObjectAdapters::SetAvailablePlacement(Self *self, void *, bool force) { [[msvc::forceinline_calls]] self->cTSObject::SetAvailablePlacement(force); }
bool __fastcall cTSObjectAdapters::LookupSnapMessageByCode(Self *self, void *, uint32_t code, cRZAutoRefCount<cIGZString> *out) { [[msvc::forceinline_calls]] return self->cTSObject::LookupSnapMessageByCode(code, out); }
uint8_t __fastcall cTSObjectAdapters::CollectSelectedTargets(Self *self, void *, void **target) { [[msvc::forceinline_calls]] return self->cTSObject::CollectSelectedTargets(target); }
bool __fastcall cTSObjectAdapters::IsIdle(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::IsIdle(); }
void __fastcall cTSObjectAdapters::SetFixedPosition(Self *self, void *, int32_t *fixed, uint32_t level, uint32_t flag) { [[msvc::forceinline_calls]] self->cTSObject::SetFixedPosition(fixed, level, flag); }
void __fastcall cTSObjectAdapters::InitializeObject(Self *self, void *, uint32_t argument) { [[msvc::forceinline_calls]] self->cTSObject::InitializeObject(argument); }
void __fastcall cTSObjectAdapters::LoadOrQueueModel(Self *self, void *) { [[msvc::forceinline_calls]] self->cTSObject::LoadOrQueueModel(); }
void __fastcall cTSObjectAdapters::Detach(Self *self, void *) { [[msvc::forceinline_calls]] self->cTSObject::Detach(); }
void __fastcall cTSObjectAdapters::ResetObjectData(Self *self, void *, uint32_t a, uint32_t b, uint32_t c, uint32_t d) { [[msvc::forceinline_calls]] self->cTSObject::ResetObjectData(a, b, c, d); }
void __fastcall cTSObjectAdapters::AdvancePhase(Self *self, void *, int32_t phase, const void *eventArgs) { [[msvc::forceinline_calls]] self->cTSObject::AdvancePhase(phase, eventArgs); }
void __fastcall cTSObjectAdapters::UnidentifiedSlot203(Self *self, void *) { [[msvc::forceinline_calls]] self->cTSObject::UnidentifiedSlot203(); }
void __fastcall cTSObjectAdapters::TryStartQueuedAction(Self *self, void *, ifaces::cTSObject *removedObject, uint32_t resetFlag) { [[msvc::forceinline_calls]] self->cTSObject::TryStartQueuedAction(removedObject, resetFlag); }
void __fastcall cTSObjectAdapters::RestartMainTree(Self *self, void *) { [[msvc::forceinline_calls]] self->cTSObject::RestartMainTree(); }
void __fastcall cTSObjectAdapters::NotifyEvent49AndRemoveCompanion(Self *self, void *) { [[msvc::forceinline_calls]] self->cTSObject::NotifyEvent49AndRemoveCompanion(); }
void __fastcall cTSObjectAdapters::NotifyEvent9AndRoutingOwner(Self *self, void *) { [[msvc::forceinline_calls]] self->cTSObject::NotifyEvent9AndRoutingOwner(); }
void __fastcall cTSObjectAdapters::NotifyTransformChanged(Self *self, void *) { [[msvc::forceinline_calls]] self->cTSObject::NotifyTransformChanged(); }
void __fastcall cTSObjectAdapters::ApplyOwnerIdChange(Self *self, void *) { [[msvc::forceinline_calls]] self->cTSObject::ApplyOwnerIdChange(); }
void __fastcall cTSObjectAdapters::ApplyOwnerDataChange(Self *self, void *) { [[msvc::forceinline_calls]] self->cTSObject::ApplyOwnerDataChange(); }
uint32_t __fastcall cTSObjectAdapters::NotifyObjectEventA(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::NotifyObjectEventA(); }
uint32_t __fastcall cTSObjectAdapters::NotifyObjectEventB(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::NotifyObjectEventB(); }
void __fastcall cTSObjectAdapters::SetUnidentified2E8(Self *self, void *, uint32_t a) { [[msvc::forceinline_calls]] self->cTSObject::SetUnidentified2E8(a); }
uint32_t __fastcall cTSObjectAdapters::GetUnidentified2E8(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::GetUnidentified2E8(); }
void __fastcall cTSObjectAdapters::BeginPlacementChange(Self *self, void *) { [[msvc::forceinline_calls]] self->cTSObject::BeginPlacementChange(); }
void __fastcall cTSObjectAdapters::EndPlacementChange(Self *self, void *) { [[msvc::forceinline_calls]] self->cTSObject::EndPlacementChange(); }
void __fastcall cTSObjectAdapters::UnplaceFootprintIfPlaced(Self *self, void *) { [[msvc::forceinline_calls]] self->cTSObject::UnplaceFootprintIfPlaced(); }
void __fastcall cTSObjectAdapters::ApplyPlacementChange(Self *self, void *) { [[msvc::forceinline_calls]] self->cTSObject::ApplyPlacementChange(); }
uint32_t __fastcall cTSObjectAdapters::HasPendingRouteWait(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::HasPendingRouteWait(); }
uint8_t __fastcall cTSObjectAdapters::NeedsRouteUpdate(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::NeedsRouteUpdate(); }
void __fastcall cTSObjectAdapters::MarkPlacementDirty(Self *self, void *) { [[msvc::forceinline_calls]] self->cTSObject::MarkPlacementDirty(); }
void __fastcall cTSObjectAdapters::SetBaseFootprintBuilt(Self *self, void *, uint32_t built) { [[msvc::forceinline_calls]] self->cTSObject::SetBaseFootprintBuilt(built); }
void __fastcall cTSObjectAdapters::UpdateRoutingObstacles(Self *self, void *) { [[msvc::forceinline_calls]] self->cTSObject::UpdateRoutingObstacles(); }
void __fastcall cTSObjectAdapters::SetGraphicState(Self *self, void *, uint32_t state) { [[msvc::forceinline_calls]] self->cTSObject::SetGraphicState(state); }
bool __fastcall cTSObjectAdapters::IsRoutingContainer(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::IsRoutingContainer(); }
int32_t __fastcall cTSObjectAdapters::GetKindRank(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::GetKindRank(); }
int32_t __fastcall cTSObjectAdapters::GetPortalIndex(Self *self, void *, uint32_t objectId, uint32_t portal) { [[msvc::forceinline_calls]] return self->cTSObject::GetPortalIndex(objectId, portal); }
bool __fastcall cTSObjectAdapters::RefreshRoutingOwnerPair(Self *self, void *, uint16_t *first, uint16_t *second) { [[msvc::forceinline_calls]] return self->cTSObject::RefreshRoutingOwnerPair(first, second); }
bool __fastcall cTSObjectAdapters::FindNamedPairForRooms(Self *self, void *, uint16_t roomA, uint16_t roomB, uint16_t *outObjA, uint16_t *outSlotA, uint16_t *outObjB, uint16_t *outSlotB) { [[msvc::forceinline_calls]] return self->cTSObject::FindNamedPairForRooms(roomA, roomB, outObjA, outSlotA, outObjB, outSlotB); }
int16_t __fastcall cTSObjectAdapters::FindRoutingSlotIndex(Self *self, void *, cITSRoutingSlot *routingSlot) { [[msvc::forceinline_calls]] return self->cTSObject::FindRoutingSlotIndex(routingSlot); }
uint32_t __fastcall cTSObjectAdapters::UnidentifiedSlot232(Self *self, void *, uint32_t arg) { [[msvc::forceinline_calls]] return self->cTSObject::UnidentifiedSlot232(arg); }
void __fastcall cTSObjectAdapters::FinishReset(Self *self, void *) { [[msvc::forceinline_calls]] self->cTSObject::FinishReset(); }
void __fastcall cTSObjectAdapters::SetWalkPending(Self *self, void *, uint8_t pending) { [[msvc::forceinline_calls]] self->cTSObject::SetWalkPending(pending); }
uint8_t __fastcall cTSObjectAdapters::IsWalkPending(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::IsWalkPending(); }
uint8_t __fastcall cTSObjectAdapters::RunObjectToCompletion(Self *self, void *, uint32_t actor, uint32_t reportSuccess, uint32_t announceStart) { [[msvc::forceinline_calls]] return self->cTSObject::RunObjectToCompletion(actor, reportSuccess, announceStart); }
uint8_t __fastcall cTSObjectAdapters::CancelAction(Self *self, void *, uint32_t flag) { [[msvc::forceinline_calls]] return self->cTSObject::CancelAction(flag); }
uint8_t __fastcall cTSObjectAdapters::NotifyObjectEvent(Self *self, void *, uint32_t eventKind, uint32_t subjectId, uint16_t *args, uint32_t flag, bool keepTemps) { [[msvc::forceinline_calls]] return self->cTSObject::NotifyObjectEvent(eventKind, subjectId, args, flag, keepTemps); }
void __fastcall cTSObjectAdapters::ReportAnimError(Self *self, void *, const char *message, bool flag) { [[msvc::forceinline_calls]] self->cTSObject::ReportAnimError(message, flag); }
uint8_t __fastcall cTSObjectAdapters::RunTree(Self *self, void *, ifaces::TreeOwner *owner, uint32_t subjectId, uint32_t treeId, uint16_t *args, uint32_t result, uint32_t flag, uint8_t keepTemps) { [[msvc::forceinline_calls]] return self->cTSObject::RunTree(owner, subjectId, treeId, args, result, flag, keepTemps); }
uint8_t __fastcall cTSObjectAdapters::RunTreeByName(Self *self, void *, ifaces::TreeOwner *owner, uint32_t subjectId, const char *treeName, uint16_t *args, uint32_t result, uint32_t flag, uint8_t keepTemps) { [[msvc::forceinline_calls]] return self->cTSObject::RunTreeByName(owner, subjectId, treeName, args, result, flag, keepTemps); }
bool __fastcall cTSObjectAdapters::HasFalseTree(Self *self, void *, uint32_t index) { [[msvc::forceinline_calls]] return self->cTSObject::HasFalseTree(index); }
uint8_t __fastcall cTSObjectAdapters::NotifyObjectFalseEvent(Self *self, void *, uint32_t eventKind, uint32_t subjectId, uint16_t *args, uint32_t flag, bool keepTemps) { [[msvc::forceinline_calls]] return self->cTSObject::NotifyObjectFalseEvent(eventKind, subjectId, args, flag, keepTemps); }
void __fastcall cTSObjectAdapters::SendObjectEvent(Self *self, void *, uint32_t event, bool runOwnTree, bool propagate, uint32_t argument) { [[msvc::forceinline_calls]] self->cTSObject::SendObjectEvent(event, runOwnTree, propagate, argument); }
uint32_t __fastcall cTSObjectAdapters::HandleError(Self *self, void *, uint32_t code) { [[msvc::forceinline_calls]] return self->cTSObject::HandleError(code); }
int32_t __fastcall cTSObjectAdapters::RunNode(Self *self, void *, cTSTreeStackElem *frame, ifaces::cTSBehaviorNode *node) { [[msvc::forceinline_calls]] return self->cTSObject::RunNode(frame, node); }
bool __fastcall cTSObjectAdapters::QueueTreeCallWithOwner(Self *self, void *, cTSObject *stackObject, uint16_t *args, ifaces::TreeOwner *treeOwner, uint32_t treeId, uint32_t arg4, uint32_t flags) { [[msvc::forceinline_calls]] return self->cTSObject::QueueTreeCallWithOwner(stackObject, args, treeOwner, treeId, arg4, flags); }
bool __fastcall cTSObjectAdapters::QueueTreeCall(Self *self, void *, cTSObject *stackObject, uint16_t *args, uint32_t treeId, uint32_t arg4, uint32_t flags) { [[msvc::forceinline_calls]] return self->cTSObject::QueueTreeCall(stackObject, args, treeId, arg4, flags); }
uint32_t __fastcall cTSObjectAdapters::ResumeFrame(Self *self, void *, cTSTreeStackElem *frame, ifaces::cTSBehaviorNode *node) { [[msvc::forceinline_calls]] return self->cTSObject::ResumeFrame(frame, node); }
uint32_t __fastcall cTSObjectAdapters::GetRoutingSlotCount(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::GetRoutingSlotCount(); }
void *__fastcall cTSObjectAdapters::GetRoutingSlot(Self *self, void *, int32_t index) { [[msvc::forceinline_calls]] return self->cTSObject::GetRoutingSlot(index); }
void __fastcall cTSObjectAdapters::AddRoutingSlot(Self *self, void *, int32_t index, cIGZUnknown *slot) { [[msvc::forceinline_calls]] self->cTSObject::AddRoutingSlot(index, slot); }
uint32_t __fastcall cTSObjectAdapters::GetModelSlotCount(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::GetModelSlotCount(); }
void *__fastcall cTSObjectAdapters::GetModelSlot(Self *self, void *, int32_t index) { [[msvc::forceinline_calls]] return self->cTSObject::GetModelSlot(index); }
void __fastcall cTSObjectAdapters::SetModelSlot(Self *self, void *, int32_t index, cIGZUnknown *slot) { [[msvc::forceinline_calls]] self->cTSObject::SetModelSlot(index, slot); }
void __fastcall cTSObjectAdapters::AppendRoutingSlot(Self *self, void *, cIGZUnknown *slot) { [[msvc::forceinline_calls]] self->cTSObject::AppendRoutingSlot(slot); }
void __fastcall cTSObjectAdapters::StampCreationDate(Self *self, void *) { [[msvc::forceinline_calls]] self->cTSObject::StampCreationDate(); }
void __fastcall cTSObjectAdapters::PrepareNeedStep(Self *self, void *) { [[msvc::forceinline_calls]] self->cTSObject::PrepareNeedStep(); }
void __fastcall cTSObjectAdapters::DecayNeedStep(Self *self, void *) { [[msvc::forceinline_calls]] self->cTSObject::DecayNeedStep(); }
void __fastcall cTSObjectAdapters::DumpTreeStack(Self *self, void *, cIGZOStream *sink) { [[msvc::forceinline_calls]] self->cTSObject::DumpTreeStack(sink); }
void __fastcall cTSObjectAdapters::FormatTreeError(Self *self, void *, cIGZString *out) { [[msvc::forceinline_calls]] self->cTSObject::FormatTreeError(out); }
bool __fastcall cTSObjectAdapters::ReadFromFileRef(Self *self, void *, cITSObjectFileRef *fileRef, int32_t version) { [[msvc::forceinline_calls]] return self->cTSObject::ReadFromFileRef(fileRef, version); }
bool __fastcall cTSObjectAdapters::SaveToFileRef(Self *self, void *, cITSObjectFileRef *fileRef) { [[msvc::forceinline_calls]] return self->cTSObject::SaveToFileRef(fileRef); }
TSObjectWordArray *__fastcall cTSObjectAdapters::GetCinematicTarget(Self *self, void *, int16_t array) { [[msvc::forceinline_calls]] return self->cTSObject::GetCinematicTarget(array); }
int32_t __fastcall cTSObjectAdapters::GetCinematicTargetCount(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::GetCinematicTargetCount(); }
int16_t *__fastcall cTSObjectAdapters::GetObjectArrayElementPtr(Self *self, void *, int16_t array, int16_t element) { [[msvc::forceinline_calls]] return self->cTSObject::GetObjectArrayElementPtr(array, element); }
int16_t __fastcall cTSObjectAdapters::GetObjectArrayElement(Self *self, void *, int16_t array, int16_t element) { [[msvc::forceinline_calls]] return self->cTSObject::GetObjectArrayElement(array, element); }
int16_t *__fastcall cTSObjectAdapters::GetObjectArrayCursorPtr(Self *self, void *, int16_t array) { [[msvc::forceinline_calls]] return self->cTSObject::GetObjectArrayCursorPtr(array); }
void __fastcall cTSObjectAdapters::SetObjectArrayCursor(Self *self, void *, int16_t array, int16_t cursor) { [[msvc::forceinline_calls]] self->cTSObject::SetObjectArrayCursor(array, cursor); }
int16_t *__fastcall cTSObjectAdapters::GetObjectArrayCursorElementPtr(Self *self, void *, int16_t array) { [[msvc::forceinline_calls]] return self->cTSObject::GetObjectArrayCursorElementPtr(array); }
void __fastcall cTSObjectAdapters::SetObjectArrayCursorElement(Self *self, void *, int16_t array, int16_t value) { [[msvc::forceinline_calls]] self->cTSObject::SetObjectArrayCursorElement(array, value); }
int16_t __fastcall cTSObjectAdapters::GetObjectArraySize(Self *self, void *, int16_t array) { [[msvc::forceinline_calls]] return self->cTSObject::GetObjectArraySize(array); }
int16_t __fastcall cTSObjectAdapters::GetObjectArrayCursor(Self *self, void *, int16_t array) { [[msvc::forceinline_calls]] return self->cTSObject::GetObjectArrayCursor(array); }
void __fastcall cTSObjectAdapters::SetObjectArrayElement(Self *self, void *, int16_t array, int16_t element, int16_t value) { [[msvc::forceinline_calls]] self->cTSObject::SetObjectArrayElement(array, element, value); }
void __fastcall cTSObjectAdapters::SetUnidentified194(Self *self, void *, uint32_t a) { [[msvc::forceinline_calls]] self->cTSObject::SetUnidentified194(a); }
void __fastcall cTSObjectAdapters::QueueTimedEffect(Self *self, void *, int32_t kind, cITSVisualEffect *effect, int32_t priority, int32_t duration, nGZSceneGraph::cITSEffectsExtension *manager) { [[msvc::forceinline_calls]] self->cTSObject::QueueTimedEffect(kind, effect, priority, duration, manager); }
void __fastcall cTSObjectAdapters::ClearEffectQueue(Self *self, void *) { [[msvc::forceinline_calls]] self->cTSObject::ClearEffectQueue(); }
void __fastcall cTSObjectAdapters::UpdateEffectQueue(Self *self, void *) { [[msvc::forceinline_calls]] self->cTSObject::UpdateEffectQueue(); }
uint8_t __fastcall cTSObjectAdapters::CollectSubtreeObjectIds(Self *self, void *, std::vector<uint16_t> *ids, uint32_t skipOwnTree, const char *name, uint32_t d, uint32_t e, uint32_t skipChildren) { [[msvc::forceinline_calls]] return self->cTSObject::CollectSubtreeObjectIds(ids, skipOwnTree, name, d, e, skipChildren); }
void __fastcall cTSObjectAdapters::AddModelSkinTextureKeys(Self *self, void *, void *sink) { [[msvc::forceinline_calls]] self->cTSObject::AddModelSkinTextureKeys(sink); }
bool __fastcall cTSObjectAdapters::WriteWithModel(Self *self, void *, cIGZOStream *stream, bool includeModel) { [[msvc::forceinline_calls]] return self->cTSObject::WriteWithModel(stream, includeModel); }
bool __fastcall cTSObjectAdapters::ReadWithModel(Self *self, void *, cIGZIStream *stream, std::map<int16_t, int16_t> *idMap, bool includeModel, int32_t version) { [[msvc::forceinline_calls]] return self->cTSObject::ReadWithModel(stream, idMap, includeModel, version); }
bool __fastcall cTSObjectAdapters::RemapObjectIds(Self *self, void *, std::map<int16_t, int16_t> *idMap, int16_t offset, bool runTree) { [[msvc::forceinline_calls]] return self->cTSObject::RemapObjectIds(idMap, offset, runTree); }
uint8_t *__fastcall cTSObjectAdapters::GetInventoryEntry(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::GetInventoryEntry(); }
bool __fastcall cTSObjectAdapters::ApplyMaterialOverride(Self *self, void *, cITSModelMaterialEntry *entry) { [[msvc::forceinline_calls]] return self->cTSObject::ApplyMaterialOverride(entry); }
uint32_t __fastcall cTSObjectAdapters::GetMaterialOverrideCount(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::GetMaterialOverrideCount(); }
cITSModelMaterialEntry *__fastcall cTSObjectAdapters::GetMaterialOverride(Self *self, void *, cIGZString *name) { [[msvc::forceinline_calls]] return self->cTSObject::GetMaterialOverride(name); }
cITSModelMaterialEntry *__fastcall cTSObjectAdapters::GetMaterialOverrideAt(Self *self, void *, uint32_t index) { [[msvc::forceinline_calls]] return self->cTSObject::GetMaterialOverrideAt(index); }
bool __fastcall cTSObjectAdapters::CopyMaterialOverridesFrom(Self *self, void *, ifaces::cTSObject *other) { [[msvc::forceinline_calls]] return self->cTSObject::CopyMaterialOverridesFrom(other); }
bool __fastcall cTSObjectAdapters::HasMaterialOverrideFor(Self *self, void *, cITSModelMaterialEntry *entry) { [[msvc::forceinline_calls]] return self->cTSObject::HasMaterialOverrideFor(entry); }
void __fastcall cTSObjectAdapters::SetPhaseState(Self *self, void *, uint32_t state) { [[msvc::forceinline_calls]] self->cTSObject::SetPhaseState(state); }
bool __fastcall cTSObjectAdapters::IsPersonOrHasField2B(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::IsPersonOrHasField2B(); }
void __fastcall cTSObjectAdapters::WriteNameInto(Self *self, void *, void *text) { [[msvc::forceinline_calls]] self->cTSObject::WriteNameInto(text); }
void __fastcall cTSObjectAdapters::GetNameInto(Self *self, void *, cIGZString *text, bool skipOwner) { [[msvc::forceinline_calls]] self->cTSObject::GetNameInto(text, skipOwner); }
void __fastcall cTSObjectAdapters::GetDescriptionInto(Self *self, void *, cIGZString *text, bool withExtra) { [[msvc::forceinline_calls]] self->cTSObject::GetDescriptionInto(text, withExtra); }
uint32_t __fastcall cTSObjectAdapters::AddAlarm(Self *self, void *, int32_t interval, uint32_t treeId, uint32_t flags, uint32_t subjectId, int32_t argCount, const int16_t *args) { [[msvc::forceinline_calls]] return self->cTSObject::AddAlarm(interval, treeId, flags, subjectId, argCount, args); }
bool __fastcall cTSObjectAdapters::UpdateAlarm(Self *self, void *, int32_t interval, uint32_t treeId, uint32_t flags, uint32_t id) { [[msvc::forceinline_calls]] return self->cTSObject::UpdateAlarm(interval, treeId, flags, id); }
bool __fastcall cTSObjectAdapters::RemoveAlarm(Self *self, void *, uint32_t id) { [[msvc::forceinline_calls]] return self->cTSObject::RemoveAlarm(id); }
void __fastcall cTSObjectAdapters::TickAlarms(Self *self, void *) { [[msvc::forceinline_calls]] self->cTSObject::TickAlarms(); }
bool __fastcall cTSObjectAdapters::WriteAlarms(Self *self, void *, cIGZOStream *stream) { [[msvc::forceinline_calls]] return self->cTSObject::WriteAlarms(stream); }
bool __fastcall cTSObjectAdapters::ReadAlarms(Self *self, void *, cIGZIStream *stream) { [[msvc::forceinline_calls]] return self->cTSObject::ReadAlarms(stream); }
cITSDataTables *__fastcall cTSObjectAdapters::GetDataTables(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::GetDataTables(); }
void __fastcall cTSObjectAdapters::SetDataTables(Self *self, void *, cITSDataTables *tables) { [[msvc::forceinline_calls]] self->cTSObject::SetDataTables(tables); }
bool __fastcall cTSObjectAdapters::IsKind8WithPlacementFlags50(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::IsKind8WithPlacementFlags50(); }
bool __fastcall cTSObjectAdapters::AllowsQuarterTilePlacement(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::AllowsQuarterTilePlacement(); }
bool __fastcall cTSObjectAdapters::QueryEdithInterface(Self *self, void *, uint32_t iid, void **out) { [[msvc::forceinline_calls]] return self->cTSObject::QueryEdithInterface(iid, out); }
uint32_t __fastcall cTSObjectAdapters::GetInventoryGuid(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::GetInventoryGuid(); }
void __fastcall cTSObjectAdapters::SetInventoryGuid(Self *self, void *, uint32_t guid) { [[msvc::forceinline_calls]] self->cTSObject::SetInventoryGuid(guid); }
void __fastcall cTSObjectAdapters::SetPortalPointOffset(Self *self, void *, float offset) { [[msvc::forceinline_calls]] self->cTSObject::SetPortalPointOffset(offset); }
uint32_t __fastcall cTSObjectAdapters::QueryNodePositionInto(Self *self, void *, uint32_t out, uint32_t a2, float a3) { [[msvc::forceinline_calls]] return self->cTSObject::QueryNodePositionInto(out, a2, a3); }
uint32_t __fastcall cTSObjectAdapters::QueryNodeFacingNotch(Self *self, void *, uint32_t a) { [[msvc::forceinline_calls]] return self->cTSObject::QueryNodeFacingNotch(a); }
void __fastcall cTSObjectAdapters::RunEntryTreeOf(Self *self, void *, ifaces::cTSObject *other, uint16_t *args) { [[msvc::forceinline_calls]] self->cTSObject::RunEntryTreeOf(other, args); }
void __fastcall cTSObjectAdapters::SetModelFacing(Self *self, void *, const int32_t *facing, uint32_t unused) { [[msvc::forceinline_calls]] self->cTSObject::SetModelFacing(facing, unused); }
void __fastcall cTSObjectAdapters::MoveModelTo(Self *self, void *, const float *point, float height, uint32_t unused) { [[msvc::forceinline_calls]] self->cTSObject::MoveModelTo(point, height, unused); }
void __fastcall cTSObjectAdapters::PutModelInContainerSlot(Self *self, void *, ifaces::cTSObject *container, int32_t slot, uint32_t unused) { [[msvc::forceinline_calls]] self->cTSObject::PutModelInContainerSlot(container, slot, unused); }
void __fastcall cTSObjectAdapters::UnplaceModel(Self *self, void *) { [[msvc::forceinline_calls]] self->cTSObject::UnplaceModel(); }
void __fastcall cTSObjectAdapters::NotifyPlaceablesOwnerChanged(Self *self, void *) { [[msvc::forceinline_calls]] self->cTSObject::NotifyPlaceablesOwnerChanged(); }
bool __fastcall cTSObjectAdapters::GetModelFacing(Self *self, void *, int32_t *out) { [[msvc::forceinline_calls]] return self->cTSObject::GetModelFacing(out); }
nTSSG::cISpatialDataSource::cPosition *__fastcall cTSObjectAdapters::QueryNodePosition(
    Self *self, void *, nTSSG::cISpatialDataSource::cPosition *out, uint32_t a2, float a3)
{
    [[msvc::forceinline_calls]] ::new (out) nTSSG::cISpatialDataSource::cPosition(self->cTSObject::QueryNodePosition(a2, a3));
    return out;
}
uint32_t __fastcall cTSObjectAdapters::QuerySpatialFacingNotch(Self *self, void *, uint32_t a) { [[msvc::forceinline_calls]] return self->cTSObject::QuerySpatialFacingNotch(a); }
bool __fastcall cTSObjectAdapters::ModelHasPostTransform(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::ModelHasPostTransform(); }
bool __fastcall cTSObjectAdapters::QuerySpatialPosition(Self *self, void *, float *out) { [[msvc::forceinline_calls]] return self->cTSObject::QuerySpatialPosition(out); }
uint32_t __fastcall cTSObjectAdapters::HasPlacementWallFlags(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::HasPlacementWallFlags(); }
void __fastcall cTSObjectAdapters::NegateSecondRoutingSlotRadius(Self *self, void *) { [[msvc::forceinline_calls]] self->cTSObject::NegateSecondRoutingSlotRadius(); }
void __fastcall cTSObjectAdapters::PlaceFootprintRects(Self *self, void *) { [[msvc::forceinline_calls]] self->cTSObject::PlaceFootprintRects(); }
uint8_t __fastcall cTSObjectAdapters::UnplaceFootprintRects(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::UnplaceFootprintRects(); }
void __fastcall cTSObjectAdapters::AfterPrimitive(Self *self, void *) { [[msvc::forceinline_calls]] self->cTSObject::AfterPrimitive(); }
void __fastcall cTSObjectAdapters::OnPhaseAdvance(Self *self, void *, uint32_t phase) { [[msvc::forceinline_calls]] self->cTSObject::OnPhaseAdvance(phase); }
uint8_t __fastcall cTSObjectAdapters::ShowErrorReport(Self *self, void *, uint32_t mode) { [[msvc::forceinline_calls]] return self->cTSObject::ShowErrorReport(mode); }
void __fastcall cTSObjectAdapters::OnRunFinished(Self *self, void *, uint32_t actor, uint32_t succeeded) { [[msvc::forceinline_calls]] self->cTSObject::OnRunFinished(actor, succeeded); }
void __fastcall cTSObjectAdapters::NotifyDataWord7Changed(Self *self, void *) { [[msvc::forceinline_calls]] self->cTSObject::NotifyDataWord7Changed(); }
uint32_t __fastcall cTSObjectAdapters::HasCleanupTree(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::HasCleanupTree(); }
void __fastcall cTSObjectAdapters::CollectNamedLinks(Self *self, void *, cTSObject *target) { [[msvc::forceinline_calls]] self->cTSObject::CollectNamedLinks(target); }
void __fastcall cTSObjectAdapters::CollectRoutingSlotLinks(Self *self, void *, ifaces::cTSObject *source) { [[msvc::forceinline_calls]] self->cTSObject::CollectRoutingSlotLinks(source); }
void __fastcall cTSObjectAdapters::AppendRoomPortalLinks(Self *self, void *, std::vector<TSRoomPortalLink> *outLinks, uint32_t portalOwnerId) { [[msvc::forceinline_calls]] self->cTSObject::AppendRoomPortalLinks(outLinks, portalOwnerId); }
void __fastcall cTSObjectAdapters::SetDefaultDataWords(Self *self, void *) { [[msvc::forceinline_calls]] self->cTSObject::SetDefaultDataWords(); }
int32_t __fastcall cTSObjectAdapters::FindMaterialAnimIndex(Self *self, void *, cRZString *model, cRZString *subset, cRZString *material) { [[msvc::forceinline_calls]] return self->cTSObject::FindMaterialAnimIndex(model, subset, material); }
uint32_t __fastcall cTSObjectAdapters::GetDefaultRoomWeight(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::GetDefaultRoomWeight(); }
void __fastcall cTSObjectAdapters::CreateCompanionObject(Self *self, void *) { [[msvc::forceinline_calls]] self->cTSObject::CreateCompanionObject(); }
void __fastcall cTSObjectAdapters::RemoveCompanionObject(Self *self, void *) { [[msvc::forceinline_calls]] self->cTSObject::RemoveCompanionObject(); }
void __fastcall cTSObjectAdapters::UpdateCompanionObject(Self *self, void *) { [[msvc::forceinline_calls]] self->cTSObject::UpdateCompanionObject(); }
void __fastcall cTSObjectAdapters::AddRouteObstacles(Self *self, void *) { [[msvc::forceinline_calls]] self->cTSObject::AddRouteObstacles(); }
void *__fastcall cTSObjectAdapters::FindGroupSibling(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSObject::FindGroupSibling(); }
