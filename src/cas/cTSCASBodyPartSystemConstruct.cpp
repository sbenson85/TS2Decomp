// nTSCASCore::cTSCASBodyPartSystem: the constructor 0xcddf40 and the creator 0xcebc20 (lane KB), the destructor 0xcdfb50 and
// the class in the standalone shape (lane KC): our vtables, the forwarding overrides of the cITSCASBodyPartSystem face and the
// hooks' adapters. See cTSCASBodyPartSystem.h.
#include "cas/cTSCASBodyPartSystem.h"
#include "cas/cTSSkinFilters.h"

#include "game/game.h"

#include <cstring>
#include <new>

namespace nTSCASCore {

namespace {

// A counted pointer member assigned: the new object AddRef'd, stored, the old one released.
template <typename T> void Assign(T *&member, T *object)
{
    T *const old = member;
    if (object == old) return;
    if (object) object->AddRef();
    member = object;
    if (old) old->Release();
}

} // namespace

cTSCASBodyPartSystem::cTSCASBodyPartSystem() : rz::cRZSystemService(kServiceId, kPriority)
{
    // The embedded containers are the members' constructors (+0x4c .. +0xb4, in that order).
    std::memset(mGuids, 0, sizeof(mGuids));
    mUsesPlainCoat = 0;
    mLastKind = 6;
    mLastKey = 2;
    mAge = 0;
    mCategoryMask = 0x3f;
    mAllLevelsOfDetail = 1;
    mLastPartId = 0;
    mUnused144 = 0;
    mCheckOffsetLimits = 1;
    mKind6Dirty = 0;
    mDirectorCookie = 0;
    mSkinBaseFilter = nullptr;
    mSkinFilter = nullptr;
    mOverlayFilter = nullptr;

    mOffsetLimits = new OffsetLimitTable;
    mRecords = new std::vector<SurfaceRecord, CasAlloc<SurfaceRecord>>;
    mShapes = new PartShapeMap;
    mMeshes = new PartMeshTable;
    mRegionMasks = new RegionMaskTable;
    mRedoStack = new BodyPartEntryVector;
    mStack = new BodyPartEntryVector;
    mActiveRegions = new ActiveRegionTable;
    mFloatNameMap = new cFloatNameMap;
    mSnapshots = new SnapshotMap;
    mMaterials = new PartMaterialTable;

    Assign(mSkinBaseFilter, new cTSSkinBaseFilter);
    Assign(mSkinFilter, new cTSSkinFilter(0));
    Assign(mOverlayFilter, new cTSOverlayFilter);

    InitCategoryLists();
    InitTargetSurfaceNames();
    Iface()->ClearRegionMasks();
    Iface()->ResetState();
    ResetKeys();
}

cTSCASBodyPartSystem::~cTSCASBodyPartSystem()
{
    Iface()->ClearRegionMasks();
    Iface()->ResetState();
    delete mOffsetLimits;
    delete mRecords;
    delete mShapes;
    delete mFloatNameMap;
    delete mMeshes;
    delete mRegionMasks;
    delete mRedoStack;
    delete mStack;
    delete mActiveRegions;
    delete mSnapshots;
    delete mMaterials;
    if (mOverlayFilter) mOverlayFilter->Release();
    if (mSkinFilter) mSkinFilter->Release();
    if (mSkinBaseFilter) mSkinBaseFilter->Release();
}

cTSCASBodyPartSystem *__cdecl cTSCASBodyPartSystem::Create() { return new cTSCASBodyPartSystem; }

// ---- adapters --------------------------------------------------------------------------------------------------------

cTSCASBodyPartSystem *__fastcall cTSCASBodyPartSystemAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cTSCASBodyPartSystem;
}
bool __fastcall cTSCASBodyPartSystemAdapters::QueryInterface(cTSCASBodyPartSystem *self, void *, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return self->cTSCASBodyPartSystem::QueryInterface(riid, out);
}
bool __fastcall cTSCASBodyPartSystemAdapters::Init(cTSCASBodyPartSystem *self, void *)
{
    [[msvc::forceinline_calls]] return self->cTSCASBodyPartSystem::Init();
}
bool __fastcall cTSCASBodyPartSystemAdapters::Shutdown(cTSCASBodyPartSystem *self, void *)
{
    [[msvc::forceinline_calls]] return self->cTSCASBodyPartSystem::Shutdown();
}
void __fastcall cTSCASBodyPartSystemAdapters::RemoveMorphRecords(cTSCASBodyPartSystem *self, void *)
{
    [[msvc::forceinline_calls]] self->cTSCASBodyPartSystem::RemoveMorphRecords();
}
void *__fastcall cTSCASBodyPartSystemAdapters::GetPartResource(cTSCASBodyPartSystem *self, void *, uint32_t kind, uint32_t key,
                                                               uint32_t flag)
{
    [[msvc::forceinline_calls]] return self->cTSCASBodyPartSystem::GetPartResource(kind, key, flag);
}

// ---- cIGZUnknown ------------------------------------------------------------------------------------------------------

uint32_t cTSCASBodyPartSystem::AddRef() { return rz::cRZSystemService::AddRef(); }
uint32_t cTSCASBodyPartSystem::Release() { return rz::cRZSystemService::Release(); }

// ---- cITSCASBodyPartSystem: the slots forward to the hook-shaped bodies (`this` the +0x1c face) -----------------------

void cTSCASBodyPartSystem::ClearData(uint32_t flags) { Iface()->ClearData(flags); }
void cTSCASBodyPartSystem::LoadFaceData() { Iface()->LoadFaceData(); }
void cTSCASBodyPartSystem::ImportPartData(void *source, const char *name) { Iface()->ImportPartData(source, name); }
void cTSCASBodyPartSystem::EraseAgeName(const char *name) { Iface()->EraseAgeName(name); }
bool cTSCASBodyPartSystem::HasAgeName(const char *name) { return Iface()->HasAgeName(name); }
bool cTSCASBodyPartSystem::HasActiveMorph(const char *name) { return Iface()->HasActiveMorph(name); }
void cTSCASBodyPartSystem::ResetState() { Iface()->ResetState(); }
void cTSCASBodyPartSystem::ClearRegionMasks() { Iface()->ClearRegionMasks(); }
const char *cTSCASBodyPartSystem::GetText() { return Iface()->GetText(); }
void cTSCASBodyPartSystem::SaveSnapshot(int32_t id) { Iface()->SaveSnapshot(id); }
bool cTSCASBodyPartSystem::RestoreSnapshot(int32_t id) { return Iface()->RestoreSnapshot(id); }
void cTSCASBodyPartSystem::PopEntry(uint32_t moveToRedo) { Iface()->PopEntry(moveToRedo); }
void cTSCASBodyPartSystem::RedoEntry() { Iface()->RedoEntry(); }
void cTSCASBodyPartSystem::ClearStacks() { Iface()->ClearStacks(); }
bool cTSCASBodyPartSystem::ClearPartWeight(int32_t value, int32_t category) { return Iface()->ClearPartWeight(value, category); }
int32_t cTSCASBodyPartSystem::StackCount() { return Iface()->StackCount(); }
int32_t cTSCASBodyPartSystem::RedoStackCount() { return Iface()->RedoStackCount(); }
void cTSCASBodyPartSystem::RefreshPart(uint32_t a, uint32_t b, uint32_t id) { Iface()->RefreshPart(a, b, id); }
void cTSCASBodyPartSystem::VisitIds(uint32_t a, uint32_t b) { Iface()->VisitIds(a, b); }
void cTSCASBodyPartSystem::ApplyAll(uint32_t p1, uint32_t p2, uint32_t p3, uint32_t p4, uint32_t p5, uint32_t p6)
{
    Iface()->ApplyAll(p1, p2, p3, p4, p5, p6);
}
void cTSCASBodyPartSystem::ApplyAllPasses(uint32_t p1, uint32_t p2, uint32_t p3, uint32_t p4) { Iface()->ApplyAllPasses(p1, p2, p3, p4); }
void cTSCASBodyPartSystem::ApplyPart(uint32_t kind, uint32_t key, uint32_t id, uint8_t allKinds, uint8_t allKeys, uint8_t allIds,
                                     uint8_t rebuild, uint8_t refresh, uint8_t firstPass, uint8_t resetIndex)
{
    Iface()->ApplyPart(kind, key, id, allKinds, allKeys, allIds, rebuild, refresh, firstPass, resetIndex);
}
bool cTSCASBodyPartSystem::RebuildPartMaterials(uint32_t kind, uint32_t key, uint32_t materialArg, uint8_t applyToParts)
{
    return Iface()->RebuildPartMaterials(kind, key, materialArg, applyToParts);
}
const char *cTSCASBodyPartSystem::CreateSkinMaterial(const char *baseMaterial, cIGZUnknown *segment, const char *name,
                                                     uint32_t keyArg, uint8_t eyeGizmo)
{
    return Iface()->CreateSkinMaterial(baseMaterial, segment, name, keyArg, eyeGizmo);
}
const char *cTSCASBodyPartSystem::CreateHairMaterial(const char *baseMaterial, cIGZUnknown *segment, const char *name,
                                                     uint32_t keyArg, uint32_t a, uint32_t b, uint32_t species, uint8_t hair)
{
    return Iface()->CreateHairMaterial(baseMaterial, segment, name, keyArg, a, b, species, hair);
}
void cTSCASBodyPartSystem::ApplyOutfitProperties(const char *baseMaterial, uint8_t reset)
{
    Iface()->ApplyOutfitProperties(baseMaterial, reset);
}
void cTSCASBodyPartSystem::CopyFrom(void *source, uint8_t resetBlocks, uint8_t copyWord, uint8_t copyKeys, uint8_t copyNamed,
                                    uint8_t copyItems, uint8_t copyNames5)
{
    Iface()->CopyFrom(source, resetBlocks, copyWord, copyKeys, copyNamed, copyItems, copyNames5);
}
uint8_t cTSCASBodyPartSystem::ApplyToAllParts(void *target) { return Iface()->ApplyToAllParts(target); }
void cTSCASBodyPartSystem::RefreshGeometry(uint32_t kind, uint32_t key, uint32_t id, uint32_t partId)
{
    Iface()->RefreshGeometry(kind, key, id, partId);
}
void cTSCASBodyPartSystem::PushMarker() { Iface()->PushMarker(); }
void cTSCASBodyPartSystem::PushKind5(const void *items) { Iface()->PushKind5(items); }
bool cTSCASBodyPartSystem::ItemsMatchNewestKind5(const BodyPartItemVector *items) { return Iface()->ItemsMatchNewestKind5(items); }
void cTSCASBodyPartSystem::PushKind6(const NamedWeight *source) { Iface()->PushKind6(source); }
bool cTSCASBodyPartSystem::MatchesNewestKind6(const NamedWeight *named) { return Iface()->MatchesNewestKind6(named); }
void cTSCASBodyPartSystem::ApplyPartGuid(const uint32_t *guid, uint8_t on, uint8_t asNew) { Iface()->ApplyPartGuid(guid, on, asNew); }
void cTSCASBodyPartSystem::ApplyGuidText(const char *text, uint32_t a, uint32_t b) { Iface()->ApplyGuidText(text, a, b); }
void cTSCASBodyPartSystem::ClearGuidPartWeights(const uint32_t *guid) { Iface()->ClearGuidPartWeights(guid); }
uint32_t cTSCASBodyPartSystem::IsGuidApplied(uint32_t a, uint32_t b, const char *guidText) { return Iface()->IsGuidApplied(a, b, guidText); }
void cTSCASBodyPartSystem::ApplyModifierTexts(const NameVector *texts) { Iface()->ApplyModifierTexts(texts); }
void cTSCASBodyPartSystem::ExportModifierTexts(NameVector *out) { Iface()->ExportModifierTexts(out); }
void cTSCASBodyPartSystem::ApplyNamesValue0B(const NameVector *names) { Iface()->ApplyNamesValue0B(names); }
void cTSCASBodyPartSystem::CollectNamesValue0B(NameVector *out) { Iface()->CollectNamesValue0B(out); }
void cTSCASBodyPartSystem::ApplyNamesValue5(const NameVector *names) { Iface()->ApplyNamesValue5(names); }
void cTSCASBodyPartSystem::CollectNamesValue5(NameVector *out) { Iface()->CollectNamesValue5(out); }
void cTSCASBodyPartSystem::PushKind0(const char *name) { Iface()->PushKind0(name); }
void cTSCASBodyPartSystem::AddMorph(const char *name, float weight, uint8_t merge) { Iface()->AddMorph(name, weight, merge); }
void cTSCASBodyPartSystem::AddNamedWeight(const char *name, float weight) { Iface()->AddNamedWeight(name, weight); }
float cTSCASBodyPartSystem::SumNamedWeights(const char *name, uint32_t unused) { return Iface()->SumNamedWeights(name, unused); }
float cTSCASBodyPartSystem::TopMorphWeight(const char *name) { return Iface()->TopMorphWeight(name); }
void *cTSCASBodyPartSystem::GetPart(uint32_t a, uint32_t b, uint32_t id) { return Iface()->GetPart(a, b, id); }
void cTSCASBodyPartSystem::CollectLinkedParts(uint32_t a, uint32_t b, uint32_t id, ::ServiceRefVector *objects, IdVector *values,
                                              GuidVector *guids)
{
    Iface()->CollectLinkedParts(a, b, id, objects, values, guids);
}
void cTSCASBodyPartSystem::StoreBlockB8(const void *src) { Iface()->StoreBlockB8(src); }
void cTSCASBodyPartSystem::StoreBlockD8(const void *src) { Iface()->StoreBlockD8(src); }
void cTSCASBodyPartSystem::StoreKey(uint32_t index, const void *key) { Iface()->StoreKey(index, key); }
const void *cTSCASBodyPartSystem::GetKey(uint32_t index) { return Iface()->GetKey(index); }
void cTSCASBodyPartSystem::StoreDword108(uint32_t value) { Iface()->StoreDword108(value); }
void cTSCASBodyPartSystem::StoreByte10C(uint8_t value) { Iface()->StoreByte10C(value); }
void cTSCASBodyPartSystem::CheckRegionPairs(void *outfitA, void *outfitB, const ServiceStringVector *flags, ServiceStringVector *out)
{
    Iface()->CheckRegionPairs(outfitA, outfitB, flags, out);
}
void cTSCASBodyPartSystem::SetOffsetLimits(uint32_t kind, uint32_t key, const char *first, const char *second, float low, float high)
{
    Iface()->SetOffsetLimits(kind, key, first, second, low, high);
}
void cTSCASBodyPartSystem::GetOffsetLimits(uint32_t kind, uint32_t key, const char *first, const char *second, float *low, float *high)
{
    Iface()->GetOffsetLimits(kind, key, first, second, low, high);
}
void cTSCASBodyPartSystem::CollectRecordTexts(ServiceStringVector *out) { Iface()->CollectRecordTexts(out); }
void cTSCASBodyPartSystem::StoreByte129(uint8_t value) { Iface()->StoreByte129(value); }
uint32_t cTSCASBodyPartSystem::ByteGate120(int32_t mode) { return Iface()->ByteGate120(mode); }
void cTSCASBodyPartSystem::SetAge(uint32_t code) { Iface()->SetAge(code); }
uint32_t cTSCASBodyPartSystem::AgeMask() { return Iface()->AgeMask(); }
void cTSCASBodyPartSystem::StoreBlockC8(const void *src) { Iface()->StoreBlockC8(src); }
void cTSCASBodyPartSystem::ExportPointDeltas(void *source, void *target) { Iface()->ExportPointDeltas(source, target); }
void cTSCASBodyPartSystem::ExportPointPositions(void *source, void *target) { Iface()->ExportPointPositions(source, target); }
void cTSCASBodyPartSystem::ExportPositionsByUv(void *source, void *target, uint32_t mode) { Iface()->ExportPositionsByUv(source, target, mode); }
bool cTSCASBodyPartSystem::AverageWeightedOffset(uint32_t kind, uint32_t key, uint32_t id, const char *region, float *out)
{
    return Iface()->AverageWeightedOffset(kind, key, id, region, out);
}
uint8_t cTSCASBodyPartSystem::ApplyToChildren(uint32_t a, uint32_t b, void *target) { return Iface()->ApplyToChildren(a, b, target); }
bool cTSCASBodyPartSystem::ApplyBoneAdjusts(uint32_t kind, uint32_t key, uint32_t id, void *target)
{
    return Iface()->ApplyBoneAdjusts(kind, key, id, target);
}
bool cTSCASBodyPartSystem::GetNodeTransform(uint32_t a, uint32_t b, const char *name, void *position, void *rotation)
{
    return Iface()->GetNodeTransform(a, b, name, position, rotation);
}
bool cTSCASBodyPartSystem::ExportFaceObj(const char *path, uint32_t kind, uint32_t key) { return Iface()->ExportFaceObj(path, kind, key); }
void cTSCASBodyPartSystem::ReportVertexIds(const char *name, void *out) { Iface()->ReportVertexIds(name, out); }
void cTSCASBodyPartSystem::ReportGroupVertexIds(const char *name, uint32_t group, void *out) { Iface()->ReportGroupVertexIds(name, group, out); }
void cTSCASBodyPartSystem::ReportRegionMasks(const char *regions, void *out) { Iface()->ReportRegionMasks(regions, out); }
void cTSCASBodyPartSystem::ReportBones(void *out) { Iface()->ReportBones(out); }

} // namespace nTSCASCore
