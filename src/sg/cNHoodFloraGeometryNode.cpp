// nTSSG::cNHoodFloraGeometryNode (lane 261216h). Layout and faces: src/sg/cNHoodFloraGeometryNode.h.
#include "sg/cNHoodFloraGeometryNode.h"

#include "compgeom/Matrix4.h"   // Matrix4FromRotationScaleTranslation
#include "compgeom/Rigid.h"     // QuaternionToMatrix
#include "gz/GraphicServices.h" // GetCurrentDeviceCached
#include "gz/cDeviceDX.h"
#include "gz/cEventFaces.h"
#include "gz/cIGZCOM.h"
#include "gz/cVertexArrayDX.h"
#include "ifaces/cIGZPersistReader.h"
#include "ifaces/cIGZPersistWriter.h"
#include "misc/SmallVirtuals.h" // cNullEvent
#include "rz/ServiceGetters.h"  // CachedServiceGetter
#include "rz/StaticGetters.h"   // GZCOM
#include "sg/LotPartGeometry.h" // lotparts::ListSubsetNames
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"     // FillGeometryContainer
#include "sg/SgSystemService.h" // ts2_rva_10cc458
#include "sg/TerrainMeshParts.h"
#include "sg/cGeometryDataContainerClass.h"
#include "sg/cLotImposterDisplay.h" // FirstShapeOfSubtree
#include "sg/cObjectGraphNodeImpl.h" // NewTypeName
#include "sg/cSeasonManager.h"
#include "sg/cShape.h"
#include "sg/cTSSGSystem.h"
#include "ts/cTSNHoodOccupant.h"

#include <cfloat>
#include <cmath>
#include <cstdlib>
#include <new>

namespace nTSSG {

using nGZGraphic4::cIStaticVertexArray;
using nGZGraphic4::cIVertexFormat;
using nGZGraphic4::cVertexElement;
using nGZSceneGraph::cGeometryNode;

static_assert(sizeof(cNHoodFloraGeometryNode) == cNHoodFloraGeometryNode::kSize, "cNHoodFloraGeometryNode size");
static_assert(offsetof(cNHoodFloraGeometryNode, mGroups) == 0x134, "cNHoodFloraGeometryNode groups");
static_assert(offsetof(cNHoodFloraGeometryNode, mNames) == 0x13c, "cNHoodFloraGeometryNode names");
static_assert(offsetof(cNHoodFloraGeometryNode, mUnidentified144) == 0x144, "cNHoodFloraGeometryNode +0x144");
static_assert(offsetof(cNHoodFloraOccPiece, mBuffers) == 0x08, "flora piece buffers");
static_assert(offsetof(cNHoodFloraOccPiece, mIndices) == 0x6c, "flora piece indices");
static_assert(offsetof(cNHoodFloraOccPiece, mBox) == 0x78, "flora piece bounds");
static_assert(offsetof(cNHoodFloraOccPiece, mSource) == 0x90, "flora piece source");
static_assert(offsetof(cNHoodFloraGroup, mDirty) == 0x18, "flora group dirty");
static_assert(offsetof(cNHoodFloraGroup, mVertexCount) == 0x1c, "flora group vertex count");
static_assert(offsetof(cNHoodFloraGroup, mIndexCount) == 0x20, "flora group index count");
static_assert(offsetof(cNHoodFloraGroup, mFormat) == 0x24, "flora group format");
static_assert(offsetof(cNHoodFloraGroup, mSources) == 0x28, "flora group sources");

namespace {

constexpr uint32_t kComponentArrayClass = 0x3bffec52;
constexpr uint32_t kIndexArrayClass = 0x9bfff0ea;
constexpr uint32_t kComponentArrayIid = 0xfbffec42;
constexpr uint32_t kIndexArrayIid = 0xdbfff0de;
constexpr uint32_t kArrayKind = 3; // static vertex/index buffer usage flag passed to Create()
constexpr uint32_t kLockDiscard = 1; // write-discard lock flag passed to Lock(flags, offset, size)

constexpr uint32_t kSgSystemServiceId = 0x9a353ce8;
constexpr uint32_t kSgSystemIid = 0xfa353cdb;

constexpr float kDegToRad = 0.01745329238474369f; // image 0xdb0998
constexpr const char *kBoundsNameFormat = "%s";   // image 0x1004444

} // namespace

// ---- cFloraPieceNames ----
void cFloraPieceNames::SetShape(const char *text) { mShape.AsInterface()->FromChar(text); }

void cFloraPieceNames::SetGroup(const char *text) { mGroup.AsInterface()->FromChar(text); }

void cFloraPieceNames::SetSector(int32_t sectorX, int32_t sectorY)
{
    mSectorX = sectorX;
    mSectorY = sectorY;
    Compose();
}

void cFloraPieceNames::Compose()
{
    const char *const shape = mShape.mString.c_str();
    mName.AsInterface()->Sprintf(kSubFormat, shape, mGroup.AsInterface()->ToChar(), mSectorX, mSectorY, mId);
}

void __stdcall cFloraPieceNames::Set(cITSNHoodFloraOccupant *source, const char *shape, const char *group,
                                     uint32_t indexCount, cFloraPieceNames *names)
{
    float pos[3] = {0.0f, 0.0f, 0.0f};
    source->AsOccupant()->GetPosition(pos);
    const int32_t sectorX = static_cast<int32_t>(std::floor(pos[0])) / 256;
    const int32_t sectorY = static_cast<int32_t>(std::floor(pos[1])) / 256;
    names->SetShape(shape);
    names->SetGroup(group);
    if (indexCount > kSplitIndexThreshold) names->mId = static_cast<uint32_t>(std::rand());
    names->SetSector(sectorX, sectorY);
}

// ---- cNHoodFloraGeometryNode::cFloraOccPiece ----
cNHoodFloraGeometryNode::cFloraOccPiece::cFloraOccPiece()
{
    mBox.min = {FLT_MAX, FLT_MAX, FLT_MAX};
    mBox.max = {-FLT_MAX, -FLT_MAX, -FLT_MAX};
}

cNHoodFloraGeometryNode::cFloraOccPiece::~cFloraOccPiece() {}

// ---- cNHoodFloraGeometryNode ----
cNHoodFloraGeometryNode::cNHoodFloraGeometryNode() {}
cNHoodFloraGeometryNode::~cNHoodFloraGeometryNode() {}

cINHoodFloraGeometryNode *__cdecl cNHoodFloraGeometryNode::Create()
{
    return static_cast<cINHoodFloraGeometryNode *>(new cNHoodFloraGeometryNode);
}

bool cNHoodFloraGeometryNode::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid == cINHoodFloraGeometryNode::kIid) {
        cINHoodFloraGeometryNode *const face = this;
        *out = face;
        face->AddRef();
        return true;
    }
    return cGeometryNode::QueryInterface(iid, out);
}

cPersistTypeInfo cNHoodFloraGeometryNode::GetTypeInfo()
{
    cPersistTypeInfo info;
    info.mName = nGZSceneGraph::NewTypeName("cNHoodFloraGeometryNode");
    info.mTypeId = kTypeId;
    info.mVersion = kVersion;
    return info;
}

void cNHoodFloraGeometryNode::Read(ifaces::cIGZPersistReader *reader)
{
    cPersistTypeInfo info{};
    reader->ReadTypeInfo(&info);
    cGeometryNode::Read(reader);
    if (info.mName) info.mName->Release();
}

void cNHoodFloraGeometryNode::Write(ifaces::cIGZPersistWriter *writer)
{
    {
        cPersistTypeInfo info = cNHoodFloraGeometryNode::GetTypeInfo();
        writer->WriteTypeInfo(&info);
        if (info.mName) info.mName->Release();
    }
    cGeometryNode::Write(writer);
}

bool cNHoodFloraGeometryNode::AddSource(cITSNHoodFloraOccupant *source, bool useSeason)
{
    cRZString modelName;
    if (!source->GetModelName(modelName.AsInterface())) return false;

    auto *const sg = static_cast<cITSSGSystem *>(
        CachedServiceGetter<ts2_rva_10cc458, kSgSystemServiceId, kSgSystemIid>());
    if (useSeason) {
        auto *const seasonMgr = static_cast<cISeasonManager *>(sg->GetSeasonManager());
        cRZString baseName(modelName.mString.c_str());
        // apply = 1: apply the current neighbourhood season's variant to modelName
        seasonMgr->SelectSeasonVariant(baseName.AsInterface(), modelName.AsInterface(), nullptr, 1);
    }

    cITSProductNeighborhoodObject *const product = source->AsOccupant()->GetCatalogResource();
    if (product) static_cast<cIGZUnknown *>(product)->AddRef();
    uint32_t group = 0;
    const uint32_t *groupPtr = nullptr;
    if (product && static_cast<cIProductMaterial *>(product)->GetResource(&group)) groupPtr = &group;

    void *modelRaw = nullptr;
    sg->FindModel(modelName.ToChar(), groupPtr, nullptr, nGZSceneGraph::cIResourceNode::kIid, &modelRaw, nullptr);
    auto *const model = static_cast<cIGZUnknown *>(modelRaw);

    bool ok = false;
    if (model) {
        cIGZUnknown *shape = nullptr;
        cIGZUnknown *container = nullptr;
        FirstShapeOfSubtree(model, &shape);
        if (shape) {
            nGZSceneGraph::FillGeometryContainer(static_cast<nGZSceneGraph::cICompositionTreeNode *>(shape),
                                                 &container);
            if (container) {
                float pos[3] = {0.0f, 0.0f, 0.0f};
                source->AsOccupant()->GetPosition(pos);
                const float radians = source->GetRotation() * kDegToRad;
                const double halfAngle = static_cast<double>(radians * 0.5f);
                const float s = static_cast<float>(std::sin(halfAngle));
                const float quat[4] = {0.0f, 0.0f, s, static_cast<float>(std::cos(halfAngle))};
                float rotation[9];
                nGZCompGeom::QuaternionToMatrix(rotation, quat);
                const float scale[3] = {1.0f, 1.0f, 1.0f};
                float matrix[16];
                nGZCompGeom::Matrix4FromRotationScaleTranslation(rotation, scale, pos, matrix);
                BuildPieces(source, static_cast<nGZSceneGraph::cIShape *>(shape),
                            static_cast<nGZSceneGraph::cIGeometryDataContainer *>(container), matrix);
                ok = true;
            }
        }
        if (container) container->Release();
        if (shape) shape->Release();
        model->Release();
    }
    if (product) static_cast<cIGZUnknown *>(product)->Release();
    return ok;
}

void cNHoodFloraGeometryNode::RemoveSource(cITSNHoodFloraOccupant *source)
{
    const auto range = mNames.equal_range(source);
    for (auto it = range.first; it != range.second; ++it) {
        const auto groupIt = mGroups.find(it->second);
        // ORIGINAL-BUG (0x34d380): original extracts from group->mSources without checking groupIt != end.
        if (groupIt != mGroups.end()) {
            groupIt->second.mSources.erase(source);
            if (groupIt->second.mSources.empty()) mGroups.erase(groupIt);
        }
    }
    mNames.erase(source);
}

void cNHoodFloraGeometryNode::Clear()
{
    mGroups.clear();
    mNames.clear();
}

bool cNHoodFloraGeometryNode::ListSubsetNames(cITSNHoodFloraOccupant *source, GeometrySubsetNames *out)
{
    return lotparts::ListSubsetNames(*this, static_cast<const void *>(source), out);
}

void cNHoodFloraGeometryNode::BuildPieces(cITSNHoodFloraOccupant *source, nGZSceneGraph::cIShape *shape,
                                          nGZSceneGraph::cIGeometryDataContainer *container, const float *matrix)
{
    std::vector<LotGeometryVectors> buffers;
    FillLotGeometryBuffers(container, matrix, &buffers);
    for (uint32_t i = 0; i < container->CountGroups(); ++i) {
        auto *const piece = new cFloraOccPiece;
        piece->AddRef();
        piece->mSource = nGZSceneGraph::cGeometryNodeRef<cITSNHoodFloraOccupant>(source);
        nGZSceneGraph::cGeometryGroupInfo info;
        container->GetGroupInfo(&info, i);
        const char *const material = shape->MaterialNameOf(info.mName);
        {
            cFloraPieceNames names;
            cFloraPieceNames::Set(source, material, info.mName, info.mIndexCount, &names);
            piece->mBuffers = buffers[info.mLinkIndex];
            terrainmesh::HeldRange<uint16_t> range;
            container->GetGroupVertexIndices(&range.r, i);
            AppendIndexRange(&range.r, &piece->mIndices);
            cRZString boundsName;
            boundsName.Sprintf(kBoundsNameFormat, info.mName);
            BoundBox box;
            const BoundBox *const bounds = GroupBounds(&box, boundsName.ToChar(), container, matrix, info.mLinkIndex, i);
            piece->mBox = *bounds;
            AddPiece(source, piece, names.mName.AsInterface()->ToChar());
        }
        piece->Release();
    }
}

void cNHoodFloraGeometryNode::AddPiece(cITSNHoodFloraOccupant *key, cFloraOccPiece *piece, const char *name)
{
    // ORIGINAL-BUG (0x34b820): a newly inserted group takes its box and counts from uninitialised stack words; ours
    // zeroes them. UpdateGroup overwrites them on Rebuild because mDirty is set to true below.
    cGroup &group = mGroups.try_emplace(std::string(name)).first->second;
    group.mDirty = true;
    nGZSceneGraph::cGeometryNodeRef<cFloraOccPiece> &held = group.mSources[key];
    if (held.mPtr != piece) held = nGZSceneGraph::cGeometryNodeRef<cFloraOccPiece>(piece);
    mNames.emplace(key, name);
}

void cNHoodFloraGeometryNode::Rebuild()
{
    UpdateBounds();
    mSubsets.clear();
    mElements.clear();
    mRecords.clear();
    mIndexArray.Reset();
    mVertexArray.Reset();
    mSecondStreamArray.Reset();
    ReleaseElementResources();
    uint32_t vertexTotal = 0;
    uint32_t indexTotal = 0;
    PassGroups(&vertexTotal, &indexTotal);
    if (!mGroups.empty()) MakeDeviceBuffers(vertexTotal, indexTotal);
    nGZEvent::cNullEvent event;
    NotifyListeners(kBuiltEvent, 0, &event);
    AskListeners(kBuiltQuery, 0, &event);
}

void cNHoodFloraGeometryNode::UpdateBounds()
{
    for (auto &entry : mGroups) UpdateGroup(&entry.second);
}

void cNHoodFloraGeometryNode::UpdateGroup(cGroup *group)
{
    if (!group->mDirty) return;
    group->mVertexCount = 0;
    group->mIndexCount = 0;
    group->mBox.min = {FLT_MAX, FLT_MAX, FLT_MAX};
    group->mBox.max = {-FLT_MAX, -FLT_MAX, -FLT_MAX};
    const auto first = group->mSources.begin();
    group->mFormat.Reset();
    LotGeometryVertexFormat(&first->second.mPtr->mBuffers.Raw()->mCount, &group->mFormat.mPtr);
    for (auto it = first; it != group->mSources.end(); ++it) {
        const cFloraOccPiece *const source = it->second.mPtr;
        group->mVertexCount += source->VertexCount();
        group->mIndexCount += uint32_t(source->mIndices.size());
    }
    for (const auto &entry : group->mSources) group->mBox.Grow(entry.second.mPtr->mBox);
    group->mDirty = false;
}

void cNHoodFloraGeometryNode::PassGroups(uint32_t *vertexTotal, uint32_t *indexTotal)
{
    uint32_t count = 0;
    for (auto &entry : mGroups) {
        cGroup &group = entry.second;
        AddGroup(entry.first.c_str(), &count, vertexTotal, indexTotal, group.mVertexCount, group.mIndexCount,
                 group.mFormat.mPtr, &group.mBox);
    }
    mRenderInfo.mElementCount = count;
    BoundBox bounds;
    const BoundBox *const result = ComputeBounds(&bounds);
    mRenderInfo.mBox = *result;
    if (mBoundingBoxes.empty()) {
        mBoundingBoxes.resize(1);
        mBoundsRecords = mBoundingBoxes.data();
        mBoundsInfo = 1;
    }
    mBoundingBoxes[0] = mRenderInfo.mBox;
}

void cNHoodFloraGeometryNode::MakeDeviceBuffers(uint32_t vertexTotal, uint32_t indexTotal)
{
    try {
        nGZGraphic4::cIDeviceDX *const device = nGZGraphic4::GetCurrentDeviceCached();
        if (!device || !device->IsDeviceReady()) return;
        if (!ResetDeviceState(false, false)) {
            cGeometryNode::Reset();
            return;
        }
        const uint32_t indexBytes = indexTotal * 2;

        cIGZCOM *com = GZCOM();
        mVertexArray.Reset();
        com->GetClassObject(kComponentArrayClass, kComponentArrayIid, &mVertexArray.mPtr);
        auto *const vertices = static_cast<cIStaticVertexArray *>(mVertexArray.mPtr);
        if (!vertices->Create(device, vertexTotal, kArrayKind)) {
            cGeometryNode::Reset();
            return;
        }
        uint8_t *const vertexLock = static_cast<uint8_t *>(vertices->Lock(kLockDiscard, 0, 0));
        uint32_t i = 0;
        for (auto &entry : mGroups) {
            FillVertices(&entry.second, vertexLock, entry.second.mFormat.mPtr, i);
            ++i;
        }

        com = GZCOM();
        mIndexArray.Reset();
        com->GetClassObject(kIndexArrayClass, kIndexArrayIid, &mIndexArray.mPtr);
        auto *const indices = static_cast<cIStaticVertexArray *>(mIndexArray.mPtr);
        if (!indices->Create(device, indexBytes, kArrayKind)) {
            cGeometryNode::Reset();
            return;
        }
        uint16_t *const indexLock = static_cast<uint16_t *>(indices->Lock(kLockDiscard, 0, 0));
        i = 0;
        for (auto &entry : mGroups) {
            FillIndices(&entry.second, indexLock, i);
            ++i;
        }
        // ORIGINAL-BUG (0x34cb30): skips Unlock on both index and vertex arrays when indexTotal == 0.
        if (indexTotal != 0) {
            static_cast<cIStaticVertexArray *>(mIndexArray.mPtr)->Unlock();
            static_cast<cIStaticVertexArray *>(mVertexArray.mPtr)->Unlock();
        }
    } catch (const char *) { // original catches char * only (non-char* exceptions propagate)
        cGeometryNode::Reset();
    }
}

void cNHoodFloraGeometryNode::FillVertices(cGroup *group, uint8_t *lock, cIVertexFormat *format, uint32_t i)
{
    const nGZSceneGraph::cGeometryNodeElement &element = mElements[i];
    const uint32_t stride = format->GetStreamCount() > 0 ? format->GetStreamSize(0) : 0;
    uint32_t offset = element.mBaseVertex * stride;
    for (const auto &entry : group->mSources) {
        cFloraOccPiece *const source = entry.second.mPtr;
        const uint32_t count = format->GetTotalElementCount();
        for (uint32_t j = 0; j < count; ++j) {
            cVertexElement e;
            format->GetElement(&e, 0, j);
            CopyElement(lock + offset, format, e.usage, e.index, source->mBuffers.Raw());
        }
        offset += source->VertexCount() * stride;
    }
}

void cNHoodFloraGeometryNode::FillIndices(cGroup *group, uint16_t *indices, uint32_t i)
{
    uint32_t position = mElements[i].mFirstIndex;
    uint32_t base = 0;
    for (const auto &entry : group->mSources) {
        const cFloraOccPiece *const source = entry.second.mPtr;
        const uint32_t count = uint32_t(source->mIndices.size());
        const uint16_t *const from = source->mIndices.data();
        uint16_t *const to = indices + position;
        // ORIGINAL-BUG (0x34d0c0): the original adds (base | (base << 16)) to two packed uint16_t indices in a single
        // 32-bit add, so a carry out of bit 15 of the low index increments the high index by 1.
        uint32_t k = 0;
        for (; k + 1 < count; k += 2) {
            const uint32_t lo = uint32_t(from[k]) + base;
            to[k] = static_cast<uint16_t>(lo);
            to[k + 1] = static_cast<uint16_t>(from[k + 1] + base + (lo >> 16));
        }
        if (k < count) to[k] = static_cast<uint16_t>(from[k] + base);
        position += count;
        base += source->VertexCount();
    }
}

// ---- adapters ----
cNHoodFloraGeometryNode *__fastcall cNHoodFloraGeometryNodeAdapters::Construct(Self *self, void *, uint32_t)
{
    return ::new (self) cNHoodFloraGeometryNode;
}
void __fastcall cNHoodFloraGeometryNodeAdapters::Destruct(Self *self, void *)
{
    self->cNHoodFloraGeometryNode::~cNHoodFloraGeometryNode();
}
cNHoodFloraGeometryNode *__fastcall cNHoodFloraGeometryNodeAdapters::DeletingDestruct(Self *self, void *, uint32_t flags)
{
    self->cNHoodFloraGeometryNode::~cNHoodFloraGeometryNode();
    if (flags & 1) ::operator delete(self, cNHoodFloraGeometryNode::kSize);
    return self;
}
bool __fastcall cNHoodFloraGeometryNodeAdapters::QueryInterface(Self *self, void *, uint32_t iid, void **out)
{
    return self->cNHoodFloraGeometryNode::QueryInterface(iid, out);
}
void __fastcall cNHoodFloraGeometryNodeAdapters::Rebuild(Self *self, void *) { self->cNHoodFloraGeometryNode::Rebuild(); }
cPersistTypeInfo *__fastcall cNHoodFloraGeometryNodeAdapters::GetTypeInfo(void *face, void *, cPersistTypeInfo *out)
{
    *out = FromPersist(face)->cNHoodFloraGeometryNode::GetTypeInfo();
    return out;
}
void __fastcall cNHoodFloraGeometryNodeAdapters::Write(void *face, void *, ifaces::cIGZPersistWriter *writer)
{
    FromPersist(face)->cNHoodFloraGeometryNode::Write(writer);
}
bool __fastcall cNHoodFloraGeometryNodeAdapters::AddSource(void *face, void *, cITSNHoodFloraOccupant *source,
                                                           uint32_t useSeason)
{
    return FromFace(face)->cNHoodFloraGeometryNode::AddSource(source, (useSeason & 0xff) != 0);
}
void __fastcall cNHoodFloraGeometryNodeAdapters::RemoveSource(void *face, void *, cITSNHoodFloraOccupant *source)
{
    FromFace(face)->cNHoodFloraGeometryNode::RemoveSource(source);
}
void __fastcall cNHoodFloraGeometryNodeAdapters::Clear(void *face, void *)
{
    FromFace(face)->cNHoodFloraGeometryNode::Clear();
}
bool __fastcall cNHoodFloraGeometryNodeAdapters::ListSubsetNames(void *face, void *, cITSNHoodFloraOccupant *source,
                                                                 GeometrySubsetNames *out)
{
    return FromFace(face)->cNHoodFloraGeometryNode::ListSubsetNames(source, out);
}
void __fastcall cNHoodFloraGeometryNodeAdapters::UpdateBounds(Self *self, void *) { self->UpdateBounds(); }
void __fastcall cNHoodFloraGeometryNodeAdapters::UpdateGroup(Self *self, void *, cNHoodFloraGroup *group)
{
    self->UpdateGroup(group);
}
void __fastcall cNHoodFloraGeometryNodeAdapters::PassGroups(Self *self, void *, uint32_t *vertexTotal,
                                                            uint32_t *indexTotal)
{
    self->PassGroups(vertexTotal, indexTotal);
}
void __fastcall cNHoodFloraGeometryNodeAdapters::MakeDeviceBuffers(Self *self, void *, uint32_t vertexTotal,
                                                                   uint32_t indexTotal)
{
    self->MakeDeviceBuffers(vertexTotal, indexTotal);
}
void __fastcall cNHoodFloraGeometryNodeAdapters::FillVertices(Self *self, void *, cNHoodFloraGroup *group, uint8_t *lock,
                                                              cIVertexFormat *format, uint32_t i)
{
    self->FillVertices(group, lock, format, i);
}
void __fastcall cNHoodFloraGeometryNodeAdapters::FillIndices(Self *self, void *, cNHoodFloraGroup *group,
                                                             uint16_t *indices, uint32_t i)
{
    self->FillIndices(group, indices, i);
}
void __fastcall cNHoodFloraGeometryNodeAdapters::AddPiece(Self *self, void *, cITSNHoodFloraOccupant *key,
                                                          cNHoodFloraOccPiece *piece, const char *name)
{
    self->AddPiece(key, piece, name);
}
void __fastcall cNHoodFloraGeometryNodeAdapters::BuildPieces(Self *self, void *, cITSNHoodFloraOccupant *source,
                                                             nGZSceneGraph::cIShape *shape,
                                                             nGZSceneGraph::cIGeometryDataContainer *container,
                                                             const float *matrix)
{
    self->BuildPieces(source, shape, container, matrix);
}
void __fastcall cNHoodFloraGeometryNodeAdapters::SetSector(cFloraPieceNames *names, void *, int32_t sectorX,
                                                           int32_t sectorY)
{
    names->SetSector(sectorX, sectorY);
}
void __fastcall cNHoodFloraGeometryNodeAdapters::Compose(cFloraPieceNames *names, void *) { names->Compose(); }

} // namespace nTSSG
