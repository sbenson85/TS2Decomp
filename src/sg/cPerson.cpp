// nTSSG::cPerson (lane 261223zzf): the class, its construction and streams, its small slots, and the hooks' entry
// points. See sg/cPerson.h.
#include "sg/cPerson.h"

#include "cas/cTSSimOutfitData.h"
#include "game/vtable.h"
#include "ifaces/cIGZPersistReader.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "ifaces/cTSBehaviorNode.h"
#include "ifaces/cTSObject.h"
#include "sg/SGLocalString.h"
#include "sg/SGUtilities.h" // AnimatedFaceOf
#include "sg/cIChoreoQueue.h"
#include "sg/cIChoreoRequestAnim.h"
#include "sg/cObjectGraphNodeImpl.h" // cGraphConnChanged
#include "sg/cPersonAdapters.h"
#include "sg/cPersonInternals.h"

#include <cstring>
#include <new>

namespace nTSSG {

using namespace person;
using nGZSceneGraph::cICompositionTreeNode;

// The game's layout (tests/sg_person_class.cpp checks the faces' offsets, which are no constant expressions).
static_assert(sizeof(cPerson) == cPerson::kSize);
static_assert(offsetof(cPerson, mOutfitIndex) == 0x350);
static_assert(offsetof(cPerson, mSpecialOutfitId) == 0x354);
static_assert(offsetof(cPerson, mOutfit) == 0x358);
static_assert(offsetof(cPerson, mNextAgeOutfit) == 0x35c);
static_assert(offsetof(cPerson, mShapeRef) == 0x360);
static_assert(offsetof(cPerson, mSkeletonModel) == 0x364);
static_assert(offsetof(cPerson, mNextAgePicturePending) == 0x368);
static_assert(offsetof(cPerson, mDynamics) == 0x36c);
static_assert(offsetof(cPerson, mShownInReflections) == 0x370);
static_assert(offsetof(cPerson, mSimShadows) == 0x371);
static_assert(offsetof(cPerson, mSelected) == 0x372);
static_assert(offsetof(cPerson, mFollowLevel) == 0x373);
static_assert(offsetof(cPerson, mInsideObjectsOnLevelOnly) == 0x374);
static_assert(offsetof(cPerson, mLastLevel) == 0x378);
static_assert(offsetof(cPerson, mWallView) == 0x37c);
static_assert(offsetof(cPerson, mUnidentified380) == 0x380);

namespace {

// UNKNOWN: what tests node flag 0x10. Every person has it (0x28a660) and so has every model while it hangs under one
// (0x28caf0), but no query strategy's mask holds bit 0x10 and no TestFlag call in src/ names it.
constexpr uint32_t kPersonModelFlag = 0x10;

cRZAutoRefCount<cICompositionTreeNode> TreeNodeOf(cIGZUnknown *subordinate)
{
    cRZAutoRefCount<cICompositionTreeNode> node;
    subordinate->QueryInterface(cICompositionTreeNode::kIid, node.AsPPVoid());
    return node;
}

} // namespace

// ---- construction ----
// 0x28a660
cPerson::cPerson() { mImpl.SetFlag(kPersonModelFlag, true); }

// 0x28a960: the members let go from the last to the first, then cLocomotable's part.
cPerson::~cPerson() noexcept {}

// 0x28c6f0
cIObject *__cdecl cPerson::Create() { return new cPerson; }

// ---- streams ----
// 0x28d010: the class id, the version and the type name, then cLocomotable's part. What a person wears is not in the
// stream: SetupShadowAndLayers reads it from the character.
uint8_t cPerson::ReadFromStream(ifaces::cIGZIStream *stream)
{
    // DEVIATION(init): 0x28d010: the two words are uninitialised in the original when the stream cannot give them
    uint32_t classId = 0;
    uint32_t version = 0;
    stream->GetUint32(&classId);
    stream->GetUint32(&version);
    SGLocalString typeName;
    stream->GetGZStr(&typeName.value);
    return classId == kClassId && version == kVersion && cLocomotable::ReadFromStream(stream);
}

// 0x28e590
uint8_t cPerson::WriteToStream(ifaces::cIGZOStream *stream)
{
    stream->SetUint32(kClassId);
    stream->SetUint32(kVersion);
    SGLocalString typeName("cPerson");
    stream->SetGZStr(&typeName.value);
    return cLocomotable::WriteToStream(stream);
}

// ---- cIGZUnknown and the persist face ----
// 0x28df70
bool cPerson::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid == cIPerson::kIid) {
        *out = static_cast<cIPerson *>(this);
    } else if (iid == kClassId) {
        *out = this;
    } else {
        return cLocomotable::QueryInterface(iid, out);
    }
    static_cast<cIEdithObjectAggregate *>(this)->AddRef(); // the game counts through the aggregate (its slot 1)
    return true;
}

// 0x28dff0
void cPerson::Read(ifaces::cIGZPersistReader *reader)
{
    cPersistTypeInfo info{};
    reader->ReadTypeInfo(&info);
    cLocomotable::Read(reader);
    if (info.mName) info.mName->Release();
}

// A person is recorded as its transform node alone: neither what the bounded node adds nor what cObject and its heirs do.
// 0x290360
cPersistTypeInfo cPerson::GetTypeInfo()
{
    cPersistTypeInfo info;
    mImpl.cTransformNodeImpl::GetTypeInfo(&info);
    return info;
}
// 0x290fd0
void cPerson::Write(ifaces::cIGZPersistWriter *writer) { mImpl.cTransformNodeImpl::Write(Node(), writer); }

// ---- cISpatialDataSource ----
// 0x28fb00
uint8_t cPerson::GetHeadGrip(float *position)
{
    nGZSceneGraph::cITransformNode *const grip = Node()->FindNamedNode("head_grip");
    if (!grip) return 0;
    if (position) {
        const nGZSceneGraph::cRigidTransform place = grip->GetWorldTransform();
        std::memcpy(position, place.Translation(), 3 * sizeof(float));
    }
    return 1;
}

// ---- the aggregate ----
// 0x28d350
void cPerson::Detach()
{
    static_cast<cIPerson *>(this)->StopDynamics();
    cLocomotable::Detach();
}

// 0x28d180: when the person's own object (or every object, 0) is taken off the lot the body goes back to rest.
uint8_t cPerson::ObjectRemoved(uint32_t object)
{
    cLocomotable::ObjectRemoved(object);
    if (!Node()->GetOwner()) return 0;
    // the removed object arrives as a word (the slot's argument is untyped in cObject)
    if (object != 0 && object != reinterpret_cast<uintptr_t>(Node()->GetOwner())) return 0;

    PlayNeutralFacePose();
    cIPerson *const self = this;
    self->StartDynamics();
    if (ifaces::cITSPerson *const person = self->GetSimPerson()) {
        if (mOutfitIndex == -1) mOutfitIndex = 0;
        SetDataOf(person, kOutfitIndexData, static_cast<uint16_t>(mOutfitIndex));
    }
    return 0;
}

// 0x28d310
uint8_t cPerson::PlaceAndApply(uint32_t unused)
{
    cLocomotable::PlaceAndApply(unused);
    ReapplyOutfit();
    return 0;
}

// 0x28d290
void cPerson::Activate(uint32_t unused)
{
    cLocomotable::Activate(unused);
    static_cast<cIPerson *>(this)->ApplyMorphs();
}

// 0x28d380
uint8_t cPerson::RunPrimitive(void *elem, void *node, int32_t *result)
{
    ifaces::cTSBehaviorNode *const behavior = static_cast<ifaces::cTSBehaviorNode *>(node);
    const uint8_t *const operands = behavior->GetParam();
    if (behavior->GetOpcode() != kChangeAgePrimitive) return cLocomotable::RunPrimitive(elem, node, result);
    *result = RunChangeAge(elem, operands);
    return 1;
}

// ---- cIObject ----
// 0x28caf0
void cPerson::OnEvent(uint32_t type, uint32_t arg1, void *data, cIGZUnknown *sender)
{
    using nGZSceneGraph::cGraphConnChanged;
    object_templates::BoundedNode::OnEvent(type, arg1, data, sender);
    if (type != cGraphConnChanged::kEventId) return;
    const auto *const change = static_cast<const cGraphConnChanged *>(data);
    // ORIGINAL-BUG: 0x28caf0: the node is used unchecked; everything put under an object is a tree node.
    if (change->mDisconnecting == 0)
        TreeNodeOf(change->mSubordinate)->SetFlag(kPersonModelFlag, true);
    else if (change->mDisconnecting == 1)
        TreeNodeOf(change->mSubordinate)->SetFlag(kPersonModelFlag, false);
}

// 0x28aea0: a reload forgets what the body wore and drops its physics first.
uint8_t cPerson::LoadModel(const char *name, uint8_t reload)
{
    if (reload) {
        mOutfitIndex = -1;
        mSpecialOutfitId = -1;
        mDynamics.Assign(nullptr);
    }
    const uint8_t loaded = cLocomotable::LoadModel(name, reload);
    if (loaded) {
        const cRZAutoRefCount<nGZSceneDBAnim::cIChoreoQueue> queue(
            static_cast<nGZSceneDBAnim::cIChoreoQueue *>(nGZSceneGraph::AnimatedFaceOf(Node())));
        EnableRootIKTarget(queue.Get());
    }
    AddCensorBoxes();
    return loaded;
}

// ---- cIPerson: what it knows ----
nTSCASCore::cITSSimOutfitData *cPerson::GetOutfit() { return mOutfit.Get(); }
int32_t cPerson::GetOutfitIndex() { return mOutfitIndex; }
int32_t cPerson::GetSpecialOutfitId() { return mSpecialOutfitId; }

// 0x28fa60
ifaces::cITSPerson *cPerson::GetSimPerson()
{
    cRZAutoRefCount<ifaces::cITSPerson> person;
    QueryEdithObject(kSimPersonIid, person.AsPPVoid());
    return person.Get(); // the simulator keeps its person
}

// ---- the hooks' entry points ----
namespace {

constexpr uint32_t kPersistFace = 0xc;
constexpr uint32_t kSpatialFace = 0x74;

// The person whose face, `offset` bytes in, is `face`; a slot of the primary table gets the person itself.
cPerson *PersonOf(void *face, uint32_t offset = 0)
{
    return reinterpret_cast<cPerson *>(static_cast<uint8_t *>(face) - offset);
}

cPerson *OfAggregate(void *face) { return PersonOf(face, cPerson::kAggregateFace); }
cPerson *OfObjectFace(void *face) { return PersonOf(face, cPerson::kObjectFace); }
cPerson *OfPersonFace(void *face) { return PersonOf(face, cPerson::kPersonFace); }

} // namespace

using Adapters = cPersonAdapters;

cIObject *__cdecl Adapters::Create() { return cPerson::Create(); }
void *__fastcall Adapters::DeletingDestructor(void *object, void *, uint32_t flags)
{
    PersonOf(object)->cPerson::~cPerson();
    if (flags & 1) ::operator delete(object, cPerson::kSize);
    return object;
}

uint8_t __fastcall Adapters::ReadFromStream(void *object, void *, ifaces::cIGZIStream *stream)
{
    return PersonOf(object)->cPerson::ReadFromStream(stream);
}
uint8_t __fastcall Adapters::WriteToStream(void *object, void *, ifaces::cIGZOStream *stream)
{
    return PersonOf(object)->cPerson::WriteToStream(stream);
}
void __fastcall Adapters::SetupShadowAndLayers(void *object, void *, uint8_t wasUnloaded)
{
    PersonOf(object)->cPerson::SetupShadowAndLayers(wasUnloaded);
}
void __fastcall Adapters::PlayIdlePose(void *object, void *) { PersonOf(object)->cPerson::PlayIdlePose(); }
void __fastcall Adapters::PlayNeutralFacePose(void *object, void *) { PersonOf(object)->cPerson::PlayNeutralFacePose(); }
void __fastcall Adapters::ReapplyOutfit(void *object, void *) { PersonOf(object)->ReapplyOutfit(); }
bool __fastcall Adapters::ChangeAge(void *object, void *, uint32_t code) { return PersonOf(object)->ChangeAge(code); }
int32_t __fastcall Adapters::RunChangeAge(void *object, void *, void *elem, const uint8_t *operands)
{
    return PersonOf(object)->RunChangeAge(elem, operands);
}
bool __fastcall Adapters::RegenerateOutfit(void *object, void *) { return PersonOf(object)->RegenerateOutfit(); }
void __fastcall Adapters::SetUpSkeleton(void *object, void *, uint8_t wasUnloaded, float stretch)
{
    PersonOf(object)->SetUpSkeleton(wasUnloaded, stretch);
}
void __fastcall Adapters::EnableRootIKTarget(void *object, void *, nGZSceneDBAnim::cIChoreoQueue *queue)
{
    PersonOf(object)->EnableRootIKTarget(queue);
}
void __fastcall Adapters::AddCensorBoxes(void *object, void *) { PersonOf(object)->AddCensorBoxes(); }
void __fastcall Adapters::FollowGroundLevel(void *object, void *) { PersonOf(object)->FollowGroundLevel(); }
void __fastcall Adapters::ShowOnlyCurrentLevel(void *object, void *) { PersonOf(object)->ShowOnlyCurrentLevel(); }
void __fastcall Adapters::PostLevelViewed(void *object, void *) { PersonOf(object)->PostLevelViewed(); }
void __fastcall Adapters::ShowInsideObjects(void *object, void *, bool all) { PersonOf(object)->ShowInsideObjects(all); }

bool __fastcall Adapters::QueryInterface(void *persist, void *, uint32_t iid, void **out)
{
    return PersonOf(persist, kPersistFace)->cPerson::QueryInterface(iid, out);
}
void __fastcall Adapters::Read(void *persist, void *, ifaces::cIGZPersistReader *reader)
{
    PersonOf(persist, kPersistFace)->cPerson::Read(reader);
}
cPersistTypeInfo *__fastcall Adapters::GetTypeInfo(void *persist, void *, cPersistTypeInfo *out)
{
    *out = PersonOf(persist, kPersistFace)->cPerson::GetTypeInfo();
    return out;
}
uint8_t __fastcall Adapters::GetHeadGrip(void *spatial, void *, float *position)
{
    return PersonOf(spatial, kSpatialFace)->cPerson::GetHeadGrip(position);
}

void __fastcall Adapters::Detach(void *aggregate, void *) { OfAggregate(aggregate)->cPerson::Detach(); }
uint8_t __fastcall Adapters::ObjectRemoved(void *aggregate, void *, uint32_t object)
{
    return OfAggregate(aggregate)->cPerson::ObjectRemoved(object);
}
uint8_t __fastcall Adapters::PlaceAndApply(void *face, void *, uint32_t unused)
{
    return OfAggregate(face)->cPerson::PlaceAndApply(unused);
}
void __fastcall Adapters::Activate(void *face, void *, uint32_t unused)
{
    OfAggregate(face)->cPerson::Activate(unused);
}
uint8_t __fastcall Adapters::RunPrimitive(void *face, void *, void *elem, void *node, int32_t *result)
{
    return OfAggregate(face)->cPerson::RunPrimitive(elem, node, result);
}

void __fastcall Adapters::OnEvent(void *face, void *, uint32_t type, uint32_t arg1, void *data, cIGZUnknown *sender)
{
    OfObjectFace(face)->cPerson::OnEvent(type, arg1, data, sender);
}
uint32_t __fastcall Adapters::Accept(void *face, void *, nGZSceneGraph::cICompositionTreeTraversal *traversal)
{
    return OfObjectFace(face)->cPerson::Accept(traversal);
}
uint32_t __fastcall Adapters::AcceptReadOnly(void *face, void *, nGZSceneGraph::cICompositionTreeTraversal *traversal)
{
    return OfObjectFace(face)->cPerson::AcceptReadOnly(traversal);
}
uint8_t __fastcall Adapters::LoadModel(void *face, void *, const char *name, uint8_t reload)
{
    return OfObjectFace(face)->cPerson::LoadModel(name, reload);
}
void __fastcall Adapters::Update(void *face, void *) { OfObjectFace(face)->cPerson::Update(); }

void __fastcall Adapters::WearOverrideHair(void *face, void *, const cGZPersistResourceKey *family)
{
    OfPersonFace(face)->cPerson::WearOverrideHair(family);
}
void __fastcall Adapters::ClearOverrideHair(void *face, void *) { OfPersonFace(face)->cPerson::ClearOverrideHair(); }
void __fastcall Adapters::UpdateFitness(void *face, void *) { OfPersonFace(face)->cPerson::UpdateFitness(); }
void __fastcall Adapters::ToggleFaceOverlay(void *face, void *, const cGZPersistResourceKey *guid, bool on)
{
    OfPersonFace(face)->cPerson::ToggleFaceOverlay(guid, on);
}
void __fastcall Adapters::SaveOutfit(void *face, void *) { OfPersonFace(face)->cPerson::SaveOutfit(); }
void __fastcall Adapters::DropKeptSkins(void *face, void *)
{
    OfPersonFace(face)->cPerson::DropKeptSkins();
}
void __fastcall Adapters::PrepareForAge(void *face, void *, int32_t age)
{
    OfPersonFace(face)->cPerson::PrepareForAge(age);
}
void __fastcall Adapters::PreloadOutfit(void *face, void *, uint32_t index)
{
    OfPersonFace(face)->cPerson::PreloadOutfit(index);
}
void __fastcall Adapters::ChangeOutfit(void *face, void *, uint32_t index, bool useSpecial, uint32_t specialId,
                                       int16_t parts, bool reset)
{
    OfPersonFace(face)->cPerson::ChangeOutfit(index, useSpecial, specialId, parts, reset);
}
void __fastcall Adapters::ApplyMorphs(void *face, void *) { OfPersonFace(face)->cPerson::ApplyMorphs(); }
void __fastcall Adapters::RestartQueue(void *face, void *) { OfPersonFace(face)->cPerson::RestartQueue(); }
void __fastcall Adapters::StartDynamics(void *face, void *) { OfPersonFace(face)->cPerson::StartDynamics(); }
void __fastcall Adapters::StopDynamics(void *face, void *) { OfPersonFace(face)->cPerson::StopDynamics(); }
void __fastcall Adapters::SetSelected(void *face, void *, bool selected)
{
    OfPersonFace(face)->cPerson::SetSelected(selected);
}
void __fastcall Adapters::SetLevelView(void *face, void *, bool follow, bool wallsUp, bool wallsCutaway)
{
    OfPersonFace(face)->cPerson::SetLevelView(follow, wallsUp, wallsCutaway);
}
void __fastcall Adapters::SetInsideObjectOnlyOnSelectedSimLevel(void *face, void *, bool on)
{
    OfPersonFace(face)->cPerson::SetInsideObjectOnlyOnSelectedSimLevel(on);
}
ifaces::cITSPerson *__fastcall Adapters::GetSimPerson(void *face, void *)
{
    return OfPersonFace(face)->cPerson::GetSimPerson();
}
bool __fastcall Adapters::IsRendered(void *face, void *) { return OfPersonFace(face)->cPerson::IsRendered(); }

void **__fastcall Adapters::MakeBinCatalogRef(void **holder)
{
    static_assert(sizeof(BinCatalogRef) == sizeof(void *));
    new (holder) BinCatalogRef;
    return holder;
}
bool __fastcall Adapters::FaceFilterIsKeyIncluded(cFaceFilter *filter, void *, const uint32_t *key)
{
    return filter->cFaceFilter::IsKeyIncluded(key);
}
void *__fastcall Adapters::FaceFilterDeletingDestructor(cFaceFilter *filter, void *, uint32_t flags)
{
    filter->cFaceFilter::~cFaceFilter();
    if (flags & 1) ::operator delete(filter, sizeof(cFaceFilter));
    return filter;
}

} // namespace nTSSG

// The hooks' targets for the constructor and destructor: our compiler's, by their decorated names.
#pragma comment(linker, "/alternatename:_cPerson_Constructor=??0cPerson@nTSSG@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cPerson_Destructor=??1cPerson@nTSSG@@UAE@XZ")
extern "C" const int cPerson_Anchor = 1;
