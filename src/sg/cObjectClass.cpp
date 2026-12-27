// nTSSG::cObject (lane 261126ab): construction, destruction, the director's creator, QueryInterface and the overrides
// that hand each body the `this` it takes. See sg/cObjectClass.h.
#include "sg/cObjectClass.h"

#include "rz/cRZString.h"
#include "sg/cObjectFaces.h"
#include "sg/cObjectFootprint.h"
#include "sg/cObjectMessages.h"
#include "sg/cObjectModel.h"
#include "sg/cObjectPlacement.h"
#include "sg/cObjectPrimitives.h"
#include "sg/cObjectShadowSetup.h"
#include "sg/cObjectSkins.h"
#include "sg/cObjectSlots.h"
#include "sg/cObjectStream.h"
#include "sg/cShadow.h"
#include "sg/cTransformNode.h" // node_family::BuildIterator43 / 44 / 51

#include <new>

namespace nTSSG {

static_assert(sizeof(cObject) == cObject::kSize, "cObject size");
static_assert(offsetof(cObject, mHasName) == 0x7c && offsetof(cObject, mOwner) == 0x88, "cObject links");
static_assert(offsetof(cObject, mName) == 0x9c && offsetof(cObject, mSegments) == 0xbc, "cObject data");
static_assert(offsetof(cObject, mCutouts) == 0x100 && offsetof(cObject, mTransform) == 0x118, "cObject data");
static_assert(offsetof(cObject, mWeatherLit) == 0x134, "cObject data");

// ---- data ----

// The rest of the members have their initialisers in sg/cObject.h. The model name default-constructs as an empty
// cRZString; the transform +0x118 is the identity (no translation, the unit quaternion).
cObjectData::cObjectData() : mTransform{{0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f}}
{
}

cObjectLinks::~cObjectLinks()
{
    // As the game's destructor (0x257b30) after the members: the held object through its aggregate (its vbptr's
    // second entry, as a cIObject's Release resolves), then the shadow and the owner (slot 2). Nothing is cleared.
    if (mHeld90) static_cast<cIEdithObjectAggregate *>(mHeld90)->Release();
    if (mShadow) mShadow->Release();
    if (mOwner) reinterpret_cast<cIGZUnknown *>(mOwner)->Release(); // receiver: nTSSG::cTSObject (slot 2)
}

// ---- construction ----

// 0x2571d0. The game's constructor calls the bounded node template's (0x256e10, flags on the way) and then sets the
// flags the same way: bit 0xf on, bit 0xb off (slot 29's body, called on the Impl).
cObject::cObject()
{
    mImpl.SetFlag(0xf, true);
    mImpl.SetFlag(0xb, false);
}

// 0x257b30: everything is in the members' and bases' destructors (cObjectData's members in reverse order, then
// cObjectLinks', then the bounded node's).
cObject::~cObject() = default;

// 0x25c6b0: the director's factory (class 0xfa1c39f7). The game's operator new throws on failure, so its null test is
// dead; the object is handed out uncounted, as its cIObject face.
cIObject *__cdecl cObject::Create()
{
    cObject *const object = new cObject;
    return static_cast<cIObject *>(object);
}

// ---- primary table ----

void cObject::ApplyTranslationAttributes() { cObjectSlotBodies::ApplyTranslationAttributes(this, nullptr); }
void cObject::ApplyRotationAttribute() { cObjectSlotBodies::ApplyRotationAttribute(this, nullptr); }
uint8_t cObject::ReadFromStream(ifaces::cIGZIStream *stream)
{
    return nTSSG::cObjectStreamAdapters::ReadFromStream(reinterpret_cast<cObjectMembers *>(this), nullptr, stream);
}
uint8_t cObject::WriteToStream(ifaces::cIGZOStream *stream)
{
    return nTSSG::cObjectStreamAdapters::WriteToStream(reinterpret_cast<cObjectMembers *>(this), nullptr, stream);
}
void cObject::SetupShadowAndLayers(uint8_t wasUnloaded)
{
    cObjectShadowSetupBodies::SetupShadowAndLayers(this, nullptr, wasUnloaded);
}
int32_t cObject::ChangeOutfit(void *elem, const uint8_t *operand)
{
    return cObjectPrimitivesBodies::ChangeOutfit(this, nullptr, elem, operand);
}
int32_t cObject::ChangeLight(void *elem, const uint8_t *operand)
{
    return cObjectPrimitivesBodies::ChangeLight(this, nullptr, elem, operand);
}
int32_t cObject::RayTrace(void *elem, const uint8_t *operand)
{
    return cObjectPrimitivesBodies::RayTrace(this, nullptr, elem, operand);
}
void cObject::PlaceFootprint(const float *position, const int32_t *facing, uint32_t fenceArg, uint32_t cutoutFlags)
{
    cObjectFootprintBodies::PlaceFootprint(this, nullptr, position, facing, fenceArg, cutoutFlags);
}
void cObject::UnplaceFootprint(const float *position, const int32_t *facing, uint32_t cutoutFlags)
{
    cObjectFootprintBodies::UnplaceFootprint(this, nullptr, position, facing, cutoutFlags);
}
uint8_t cObject::HasCeilingAbove(uint8_t enable, int32_t levelLimit)
{
    return cObjectShadowSetupBodies::HasCeilingAbove(this, nullptr, enable, levelLimit);
}
uint8_t cObject::GetSkySampleKey(int32_t *out) { return cObjectShadowSetupBodies::GetSkySampleKey(this, nullptr, out); }

// ---- cIGZUnknown ----

namespace {
constexpr uint32_t kPlaceableIid = 0x1d517d52;
constexpr uint32_t kIlluminationIid = 0x0df8ec21;
constexpr uint32_t kSpatialIid = 0xaae90adb;
constexpr uint32_t kAggregateIid = 0x7a365015;
constexpr uint32_t kObjectIid = 0xfa1c39ed;
} // namespace

bool cObject::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    void *face;
    switch (iid) {
    case kPlaceableIid: face = static_cast<cIPlaceable *>(this); break;
    case kIlluminationIid: face = static_cast<cIIlluminationDataSource *>(this); break;
    case kSpatialIid: face = static_cast<cISpatialDataSource *>(this); break;
    case kAggregateIid: face = static_cast<cIEdithObjectAggregate *>(this); break;
    case kObjectIid: face = static_cast<cIObject *>(this); break;
    case kClassId: face = this; break;
    default: return object_templates::BoundedNode::QueryInterface(iid, out);
    }
    *out = face;
    static_cast<cIEdithObjectAggregate *>(this)->AddRef(); // the game counts through the aggregate (its slot 1)
    return true;
}

uint32_t cObject::AddRef() { return object_templates::BoundedNode::AddRef(); }
uint32_t cObject::Release() { return object_templates::BoundedNode::Release(); }

// ---- persist face ----

void cObject::Read(ifaces::cIGZPersistReader *) {}
cPersistTypeInfo cObject::GetTypeInfo() { return object_templates::BoundedNode::GetTypeInfo(); }
void cObject::Write(ifaces::cIGZPersistWriter *writer) { object_templates::BoundedNode::Write(writer); }

// ---- cIPlaceable ----

void cObject::SetFacing(const int32_t *facing, uint32_t unused)
{
    cObjectPlacementBodies::SetFacing(PlaceablePtr(), nullptr, facing, unused);
}
void cObject::MoveTo(const float *point, float height, uint32_t unused)
{
    cObjectPlacementBodies::MoveTo(PlaceablePtr(), nullptr, point, height, unused);
}
void cObject::PutInContainerSlot(ifaces::cTSObject *container, int32_t slot, uint32_t unused)
{
    cObjectPlacementBodies::PutInContainerSlot(PlaceablePtr(), nullptr, container, slot, unused);
}
void cObject::Unplace() { cObjectPlacementBodies::Unplace(PlaceablePtr(), nullptr); }
void cObject::UnidentifiedPlaceableSlot7() {}

// ---- cISpatialDataSource ----

bool cObject::GetFacing(int32_t *out) { return object_faces::cObjectFaceAdapters::GetFacing(SpatialPtr(), nullptr, out); }
cISpatialDataSource::cPosition cObject::GetNodePosition(const char *name, float offset)
{
    cPosition position;
    object_faces::cObjectFaceAdapters::GetNodePosition(SpatialPtr(), nullptr, &position, name, offset);
    return position;
}
int32_t cObject::GetNodeFacing(const char *name) { return object_faces::cObjectFaceAdapters::GetNodeFacing(SpatialPtr(), nullptr, name); }
bool cObject::GetFootprint(int32_t listId, int32_t x, int32_t y, FootprintCache *out, bool noFallback, bool allCells)
{
    return object_faces::cObjectFaceAdapters::GetFootprint(SpatialPtr(), nullptr, listId, x, y, out, noFallback, allCells);
}
bool cObject::HasPostTransform() { return object_faces::cObjectFaceAdapters::HasPostTransform(SpatialPtr(), nullptr); }
uint8_t cObject::GetHeadGrip(float *) { return 0; }

// ---- cIIlluminationDataSource ----

float cObject::GetLuminance(uint32_t key) { return object_faces::cObjectFaceAdapters::GetLuminance(IlluminationPtr(), nullptr, key); }
float cObject::GetSampleLuminance(int16_t index)
{
    return object_faces::cObjectFaceAdapters::GetSampleLuminance(IlluminationPtr(), nullptr, index);
}

// ---- cIEdithObjectAggregate ----

void cObject::SetEdithObject(cIGZUnknown *object) { cObjectPlacementBodies::SetEdithObject(AggregatePtr(), nullptr, object); }
uint8_t cObject::QueryEdithObject(uint32_t iid, void **out)
{
    return cObjectPlacementBodies::QueryEdithObject(AggregatePtr(), nullptr, iid, out);
}
void cObject::SetOwnerFlags() { cObjectPlacementBodies::SetOwnerFlags(AggregatePtr(), nullptr); }
void cObject::Detach() { cObjectPlacementBodies::Detach(AggregatePtr(), nullptr); }
uint8_t cObject::ObjectRemoved(uint32_t) { return 0; }
uint8_t cObject::PlaceAndApply(uint32_t unused) { return cObjectPlacementBodies::PlaceAndApply(AggregatePtr(), nullptr, unused); }
void cObject::EnsureLoaded() { cObjectPlacementBodies::EnsureLoaded(AggregatePtr(), nullptr); }
void cObject::UnidentifiedAggregateSlot10() {}
void cObject::LoadOrQueueModel() { cObjectPlacementBodies::LoadOrQueueModel(AggregatePtr(), nullptr); }
void cObject::Activate(uint32_t unused) { cObjectPlacementBodies::Activate(AggregatePtr(), nullptr, unused); }
void cObject::UnidentifiedAggregateSlot13() {}
void cObject::UpdateRequests(uint32_t) {}
uint8_t cObject::RunPrimitive(void *elem, void *node, int32_t *result)
{
    return cObjectPrimitivesBodies::RunPrimitive(AggregatePtr(), nullptr, elem, node, result);
}
void cObject::AfterPrimitive(void *elem, void *node) { cObjectMessagesBodies::AfterPrimitive(AggregatePtr(), nullptr, elem, node); }
void cObject::UnidentifiedAggregateSlot17() {}
uint8_t cObject::LoadFromFileRef(cITSObjectFileRef *fileRef)
{
    return cObjectPlacementBodies::LoadFromFileRef(AggregatePtr(), nullptr, fileRef);
}
uint8_t cObject::SaveToFileRef(cITSObjectFileRef *fileRef)
{
    return cObjectPlacementBodies::SaveToFileRef(AggregatePtr(), nullptr, fileRef);
}

// ---- cIObject: the bounded node's slots cObject overrides ----

void cObject::Clone(uint32_t mode, uint32_t iid, void **out, nGZSceneGraph::cINodeCloneContext *context)
{
    cObjectSkinBodies::Clone(NodePtr(), nullptr, mode, iid, out, context);
}
bool cObject::IsKindOf(uint32_t iid) { return cObjectSkinBodies::IsKindOf(ObjectFacePtr(), nullptr, iid); }
uint32_t cObject::Accept(nGZSceneGraph::cICompositionTreeTraversal *traversal)
{
    cObjectSkinBodies::Accept(ObjectFacePtr(), nullptr, traversal);
    return 0;
}
uint32_t cObject::AcceptReadOnly(nGZSceneGraph::cICompositionTreeTraversal *traversal)
{
    cObjectSkinBodies::AcceptReadOnly(ObjectFacePtr(), nullptr, traversal);
    return 0;
}
void *cObject::MakeIterator43(void *out, uint32_t a, const void *filter)
{
    return nGZSceneGraph::node_family::BuildIterator43(&mImpl, out, this, a, filter);
}
void *cObject::MakeIterator44(void *out, uint32_t a, const void *filter)
{
    return nGZSceneGraph::node_family::BuildIterator44(&mImpl, out, this, a, filter);
}
void *cObject::MakeIterator51(void *out, uint32_t a) { return nGZSceneGraph::node_family::BuildIterator51(&mImpl, out, a); }

// ---- cIObject's own slots ----

void cObject::ResetOptions() { cObjectSlotBodies::ResetOptions(ObjectFacePtr(), nullptr); }
uint8_t cObject::LoadModel(const char *name, uint8_t reload)
{
    return cObjectModelBodies::LoadModel(ObjectFacePtr(), nullptr, name, reload);
}
uint8_t cObject::AttachModelResource(const char *name)
{
    return cObjectModelBodies::AttachModelResource(ObjectFacePtr(), nullptr, name);
}
void cObject::DetachModelResource(const char *name) { cObjectModelBodies::DetachModelResource(ObjectFacePtr(), nullptr, name); }
void cObject::Unload() { cObjectModelBodies::Unload(ObjectFacePtr(), nullptr); }
void cObject::Refresh() { cObjectModelBodies::Refresh(ObjectFacePtr(), nullptr); }
void cObject::UpdateLayerTags() { cObjectModelBodies::UpdateLayerTags(ObjectFacePtr(), nullptr); }
void cObject::SyncPlacement(uint8_t apply) { cObjectPlacementBodies::SyncPlacement(ObjectFacePtr(), nullptr, apply); }
void cObject::ResetRootTransform() { cObjectPlacementBodies::ResetRootTransform(ObjectFacePtr(), nullptr); }
int32_t cObject::OnEvent(uint32_t, const char *) { return 0; }
void cObject::OnPostEvent(const char *) {}
void cObject::ShiftTimes(uint32_t) {}
void cObject::Update() { cObjectPlacementBodies::Update(ObjectFacePtr(), nullptr); }
void cObject::ZeroLastDetailFrame() { cObjectSlotBodies::ZeroLastDetailFrame(ObjectFacePtr(), nullptr); }
nGZSceneGraph::cITransformNode *cObject::FindNamedNode(const char *name)
{
    return cObjectPlacementBodies::FindNamedNode(ObjectFacePtr(), nullptr, name);
}
void cObject::CallPrimary9(const float *position, const uint32_t *facingNotch) { cObjectSlotBodies::CallPrimary9(ObjectFacePtr(), nullptr, position, facingNotch); }
void cObject::SetColor(uint32_t argb) { cObjectModelBodies::SetColor(ObjectFacePtr(), nullptr, argb); }
void cObject::SetDrawMode(int32_t mode) { cObjectModelBodies::SetDrawMode(ObjectFacePtr(), nullptr, mode); }
int32_t cObject::LoadAttribute47() { return cObjectSlotBodies::LoadAttribute47(ObjectFacePtr(), nullptr); }
void cObject::SetOption(uint32_t index, uint8_t on) { cObjectSlotBodies::SetOption(ObjectFacePtr(), nullptr, index, on); }
void cObject::ResetState(bool flagBit0) { cObjectSlotBodies::ResetState(ObjectFacePtr(), nullptr, flagBit0); }
void cObject::SettleOnGround() { cObjectPlacementBodies::SettleOnGround(ObjectFacePtr(), nullptr); }
uint8_t cObject::RaiseToTerrain() { return cObjectPlacementBodies::RaiseToTerrain(ObjectFacePtr(), nullptr); }
// 100 / 101: the game's adjustor (0x263040) and 0x263020 call the primary's bodies directly, not through the table.
uint8_t cObject::WriteState(ifaces::cIGZOStream *stream) { return cObject::WriteToStream(stream); }
uint8_t cObject::ReadState(ifaces::cIGZIStream *stream, uint32_t) { return cObject::ReadFromStream(stream); }
void cObject::AddSkinTextureKeys(void *sink) { cObjectSkinBodies::AddSkinTextureKeys(ObjectFacePtr(), nullptr, sink); }
void cObject::ApplySkinMaterial(nGZSceneGraph::cISkinExtension *extension, const char *material, const char *subset,
                                uint8_t force)
{
    cObjectSkinBodies::ApplySkinMaterial(ObjectFacePtr(), nullptr, extension, material, subset, force);
}
void cObject::ForEachSkinExtension(const char *material, const char *subset, uint32_t force)
{
    cObjectPlacementBodies::ForEachSkinExtension(ObjectFacePtr(), nullptr, material, subset, force);
}
const char *cObject::SubsetMaterialName(const char *subset)
{
    return cObjectSkinBodies::SubsetMaterialName(ObjectFacePtr(), nullptr, subset);
}
void cObject::ApplySubsetCutout(const char *subset, const char *material, const char *cutout)
{
    cObjectSkinBodies::ApplySubsetCutout(ObjectFacePtr(), nullptr, subset, material, cutout);
}
void cObject::SetUnidentified117(uint8_t value) { cObjectSlotBodies::SetUnidentified117(ObjectFacePtr(), nullptr, value); }
uint16_t cObject::GetHolderId() { return cObjectSlotBodies::GetHolderId(ObjectFacePtr(), nullptr); }
void cObject::SetHolderId(uint32_t value) { cObjectSlotBodies::SetHolderId(ObjectFacePtr(), nullptr, value); }
void cObject::ClearHolderId() { cObjectSlotBodies::ClearHolderId(ObjectFacePtr(), nullptr); }
void cObject::UpdateRoom() { cObjectPlacementBodies::UpdateRoom(ObjectFacePtr(), nullptr); }
uint8_t cObject::IsOutside() { return cObjectSlotBodies::IsOutside(ObjectFacePtr(), nullptr); }
uint8_t cObject::GetOutsideSupport() { return cObjectSlotBodies::GetOutsideSupport(ObjectFacePtr(), nullptr); }
void cObject::Show() { cObjectPlacementBodies::Show(ObjectFacePtr(), nullptr); }
void cObject::Hide() { cObjectPlacementBodies::Hide(ObjectFacePtr(), nullptr); }
void cObject::SetAllOptionsShown(uint8_t value) { cObjectSlotBodies::SetAllOptionsShown(ObjectFacePtr(), nullptr, value); }
void cObject::InvalidateLastDetailFrame() { cObjectSlotBodies::InvalidateLastDetailFrame(ObjectFacePtr(), nullptr); }
void cObject::FollowWithCamera() { cObjectSkinBodies::FollowWithCamera(ObjectFacePtr(), nullptr); }
void cObject::SetTreeHidden(uint32_t hidden, uint32_t pinned)
{
    cObjectSkinBodies::SetTreeHidden(ObjectFacePtr(), nullptr, hidden, pinned);
}
ifaces::cTSObject *cObject::GetOwner() { return cObjectSlotBodies::GetOwner(ObjectFacePtr(), nullptr); }
float cObject::GetWorldHeading() { return cObjectSlotBodies::GetWorldHeading(ObjectFacePtr(), nullptr); }
ifaces::cTSObject *cObject::NearestPart(const float *point)
{
    return cObjectSkinBodies::NearestPart(ObjectFacePtr(), nullptr, point);
}
bool cObject::HasName() { return cObjectSlotBodies::HasName(ObjectFacePtr(), nullptr); }
const char *cObject::GetName() { return cObjectSlotBodies::GetName(ObjectFacePtr(), nullptr); }
uint8_t cObject::FindResourceNode(void **out) { return cObjectSkinBodies::FindResourceNode(ObjectFacePtr(), nullptr, out); }
float cObject::GetFade() { return mFade; }
bool cObject::GetFlagBit0() { return cObjectSlotBodies::GetFlagBit0(ObjectFacePtr(), nullptr); }
bool cObject::TestOption(uint32_t index) { return cObjectSlotBodies::TestOption(ObjectFacePtr(), nullptr, index); }
cIShadow *cObject::GetShadow() { return cObjectSlotBodies::GetShadow(ObjectFacePtr(), nullptr); }
bool cObject::IsShadowEnabled() { return cObjectSlotBodies::IsShadowEnabled(ObjectFacePtr(), nullptr); }
uint8_t cObject::GetAllOptionsShown() { return cObjectSlotBodies::GetAllOptionsShown(ObjectFacePtr(), nullptr); }
bool cObject::HasHolderId() { return cObjectSlotBodies::HasHolderId(ObjectFacePtr(), nullptr); }
int32_t cObject::GetDrawMode() { return mDrawMode; }
uint8_t cObject::GetUnidentified117() { return mUnidentified117; }

// ---- the hooks' adapters ----

namespace {
cObject *FromPersist(void *persist)
{
    return reinterpret_cast<cObject *>(static_cast<uint8_t *>(persist) - object_templates::kPersistFace);
}
} // namespace

cObject *__fastcall cObjectAdapters::DeletingDestructor(cObject *self, void *, uint32_t flags)
{
    self->cObject::~cObject();
    if (flags & 1) ::operator delete(self, sizeof(cObject));
    return self;
}

bool __fastcall cObjectAdapters::QueryInterface(void *persist, void *, uint32_t iid, void **out)
{
    return FromPersist(persist)->cObject::QueryInterface(iid, out);
}

cPersistTypeInfo *__fastcall cObjectAdapters::GetTypeInfo(void *persist, void *, cPersistTypeInfo *out)
{
    *out = FromPersist(persist)->cObject::GetTypeInfo();
    return out;
}

uint8_t __fastcall cObjectAdapters::ReadState(void *face, void *, ifaces::cIGZIStream *stream, uint32_t)
{
    cObject *const self = reinterpret_cast<cObject *>(static_cast<uint8_t *>(face) - cObject::kObjectFace);
    return self->cObject::ReadFromStream(stream);
}

} // namespace nTSSG

// The decorated names of the constructor (`??0<class>@QAE@XZ`) and destructor (`??1<class>@UAE@XZ`): the linker fails
// if one is wrong.
#pragma comment(linker, "/alternatename:_cObject_Constructor=??0cObject@nTSSG@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cObject_Destructor=??1cObject@nTSSG@@UAE@XZ")

extern "C" const int cObject_Anchor = 1;
