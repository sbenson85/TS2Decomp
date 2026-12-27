// nTSSG::cMergedGeometryNode (lane 261113d). Layout and faces: src/sg/cMergedGeometryNode.h.
#include "sg/cMergedGeometryNode.h"

#include "gz/GraphicServices.h" // GetCurrentDeviceCached
#include "gz/cIGZCOM.h"
#include "gz/cDeviceDX.h"
#include "gz/cEventFaces.h"     // nGZEvent::NullEventVTable
#include "gz/cVertexArrayDX.h"
#include "ifaces/cIGZPersistReader.h"
#include "ifaces/cIGZPersistWriter.h"
#include "misc/SmallVirtuals.h" // cNullEvent
#include "compgeom/Matrix4.h"   // Matrix4FromRotationScaleTranslation
#include "compgeom/Rigid.h"     // QuaternionToMatrix
#include "rz/StaticGetters.h"   // GZCOM
#include "sg/SGNodeInterfaces.h" // cICompositionTreeNode
#include "sg/SGUtilities.h"     // FillGeometryContainer
#include "sg/TerrainMeshParts.h" // HeldRange
#include "sg/cGeometryDataContainerClass.h"
#include "sg/cLotImposterDisplay.h" // FirstShapeOfNode
#include "sg/cObjectGraphNodeImpl.h" // NewTypeName
#include "sg/cShape.h"          // cIShape

#include <cfloat>
#include <cstring>
#include <new>

namespace nTSSG {

using nGZGraphic4::cIStaticVertexArray;
using nGZGraphic4::cIVertexFormat;
using nGZGraphic4::cVertexElement;
using nGZSceneGraph::cGeometryNode;

static_assert(sizeof(cMergedGeometryNode) == cMergedGeometryNode::kSize, "cMergedGeometryNode size");
static_assert(offsetof(cBaseGeometryNode, mBoundsByName) == 0x12c, "cBaseGeometryNode bounds by name");
static_assert(offsetof(cMergedGeometryNode, mGroups) == 0x134, "cMergedGeometryNode groups");
static_assert(offsetof(cMergedGeometryNode, mNames) == 0x13c, "cMergedGeometryNode names");
static_assert(offsetof(cMergedGeometryPiece, mBuffers) == 0x08, "source buffers");
static_assert(offsetof(cMergedGeometryPiece, mIndices) == 0x6c, "source indices");
static_assert(offsetof(cMergedGeometryPiece, mBox) == 0x78, "source bounds");
static_assert(offsetof(cMergedGeometryPiece, mSource) == 0x90, "source node");
static_assert(offsetof(cMergedGeometryGroup, mFormat) == 0x20, "group format");
static_assert(offsetof(cMergedGeometryGroup, mSources) == 0x24, "group sources");

namespace {

constexpr uint32_t kComponentArrayClass = 0x3bffec52; // the director's static vertex component array
constexpr uint32_t kIndexArrayClass = 0x9bfff0ea;     // and static vertex index array
constexpr uint32_t kComponentArrayIid = 0xfbffec42;
constexpr uint32_t kIndexArrayIid = 0xdbfff0de;
constexpr uint32_t kArrayKind = 3;

constexpr const char *kBoundsNameFormat = "%s_%x_%d"; // the group, the source, the link (BuildPieces' bounds name; image 0x1004884)

// A cRZString on the stack as BuildPieces builds it inline (the empty text, the vtable, count 0), destroyed with
// cRZString's destructor.
void ConstructLocal(cRZString &s)
{
    ::new (&s) cRZString();
}
// The three names, destroyed last first (the piece's name, the shape's, the group's).
struct LocalNames {
    union {
        cMergedPieceNames n;
    };
    LocalNames()
    {
        ConstructLocal(n.mGroup);
        ConstructLocal(n.mShape);
        ConstructLocal(n.mName);
    }
    LocalNames(const LocalNames &) = delete;
    LocalNames &operator=(const LocalNames &) = delete;
    ~LocalNames()
    {
        n.mName.Destruct();
        n.mShape.Destruct();
        n.mGroup.Destruct();
    }
};

} // namespace

// ---- cMergedGeometryNode::cPiece ----
cMergedGeometryNode::cPiece::cPiece()
{
    mBox.min = {FLT_MAX, FLT_MAX, FLT_MAX};
    mBox.max = {-FLT_MAX, -FLT_MAX, -FLT_MAX};
}

cMergedGeometryNode::cPiece::~cPiece() {}

// ---- cMergedGeometryNode ----
// User-provided (not defaulted): MSVC gives the virtual bases their vtordisps only then.
cMergedGeometryNode::cMergedGeometryNode() {}
cMergedGeometryNode::~cMergedGeometryNode() {}

cIMergedGeometryNode *__cdecl cMergedGeometryNode::Create()
{
    return static_cast<cIMergedGeometryNode *>(new cMergedGeometryNode);
}

bool cMergedGeometryNode::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid == cIMergedGeometryNode::kIid) {
        cIMergedGeometryNode *const face = this;
        *out = face;
        face->AddRef();
        return true;
    }
    return cGeometryNode::QueryInterface(iid, out);
}

cPersistTypeInfo cMergedGeometryNode::GetTypeInfo()
{
    cPersistTypeInfo info;
    info.mName = nGZSceneGraph::NewTypeName("cMergedGeometryNode");
    info.mTypeId = kTypeId;
    info.mVersion = kVersion;
    return info;
}

void cMergedGeometryNode::Read(ifaces::cIGZPersistReader *reader)
{
    cPersistTypeInfo info;
    reader->ReadTypeInfo(&info);
    cGeometryNode::Read(reader);
    if (info.mName) info.mName->Release();
}

void cMergedGeometryNode::Write(ifaces::cIGZPersistWriter *writer)
{
    {
        cPersistTypeInfo info = cMergedGeometryNode::GetTypeInfo();
        writer->WriteTypeInfo(&info);
        if (info.mName) info.mName->Release();
    }
    cGeometryNode::Write(writer);
}

bool cMergedGeometryNode::AddSourceGeometry(nGZSceneGraph::cICompositionTreeNode *source)
{
    if (!source) return false;
    cIGZUnknown *shape = nullptr;
    // The original also releases a container cell before asking for it; the cell is always null there (it was just
    // zeroed), so that release never runs.
    cIGZUnknown *container = nullptr;
    FirstShapeOfNode(source, &shape); // the answer unused: the shape cell is tested
    if (!shape) return false;
    nGZSceneGraph::FillGeometryContainer(static_cast<nGZSceneGraph::cICompositionTreeNode *>(shape), &container);
    if (!container) {
        shape->Release();
        return false;
    }
    const nGZSceneGraph::cRigidTransform world = source->GetWorldTransform();
    float rotation[9];
    nGZCompGeom::QuaternionToMatrix(rotation, world.Rotation());
    const float scale[3] = {1.0f, 1.0f, 1.0f};
    float matrix[16];
    nGZCompGeom::Matrix4FromRotationScaleTranslation(rotation, scale, world.Translation(), matrix);
    BuildPieces(source, static_cast<nGZSceneGraph::cIShape *>(shape),
                static_cast<nGZSceneGraph::cIGeometryDataContainer *>(container), matrix);
    container->Release();
    shape->Release();
    return true;
}

void cMergedGeometryNode::BuildPieces(cIGZUnknown *source, nGZSceneGraph::cIShape *shape,
                                      nGZSceneGraph::cIGeometryDataContainer *container, const float *matrix)
{
    std::vector<LotGeometryVectors> buffers;
    FillLotGeometryBuffers(container, matrix, &buffers);
    for (uint32_t i = 0; i < container->CountGroups(); ++i) {
        auto *const piece = new cMergedGeometryPiece;
        piece->AddRef();
        cIGZUnknown *const old = piece->mSource.mPtr;
        if (source != old) {
            if (source) source->AddRef();
            piece->mSource.mPtr = source;
            if (old) old->Release();
        }
        nGZSceneGraph::cGeometryGroupInfo info;
        container->GetGroupInfo(&info, i);
        const char *const material = shape->MaterialNameOf(info.mName);
        if (material) {
            LocalNames names;
            cMergedPieceNames::Set(source, material, info.mName, &names.n);
            // ORIGINAL-BUG (0x34e880): original indexes buffers[info.mLinkIndex] without bounds-checking.
            if (info.mLinkIndex < buffers.size()) piece->mBuffers = buffers[info.mLinkIndex];
            terrainmesh::HeldRange<uint16_t> range;
            container->GetGroupVertexIndices(&range.r, i);
            AppendIndexRange(&range.r, &piece->mIndices);
            cRZString boundsName;
            boundsName.Sprintf(kBoundsNameFormat, info.mName, reinterpret_cast<uintptr_t>(source), info.mLinkIndex);
            BoundBox box;
            const BoundBox *const bounds = GroupBounds(&box, boundsName.ToChar(), container, matrix, info.mLinkIndex, i);
            piece->mBox = *bounds;
            AddPiece(source, piece, names.n.mName.AsInterface()->ToChar());
        }
        piece->Release();
    }
}
bool cMergedGeometryNode::CollectSubsetNames(GeometrySubsetNames *out)
{
    for (auto it = mNames.begin(); it != mNames.end(); ++it) {
        const std::string &name = it->second;
        {
            const GeometrySubsetName blank;
            out->push_back(blank);
        }
        {
            const SubsetString full(name.c_str());
            out->back().mName = full;
        }
        const std::string material = name.substr(0, name.find(kSubsetSeparator));
        const SubsetString text(material.c_str());
        out->back().mMaterial = text;
    }
    return !out->empty();
}

void cMergedGeometryNode::Rebuild()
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

void cMergedGeometryNode::UpdateBounds()
{
    for (auto &entry : mGroups) UpdateGroup(&entry.second);
}

void cMergedGeometryNode::UpdateGroup(cMergedGeometryGroup *group)
{
    group->mVertexCount = 0;
    group->mIndexCount = 0;
    group->mBox.min = {FLT_MAX, FLT_MAX, FLT_MAX};
    group->mBox.max = {-FLT_MAX, -FLT_MAX, -FLT_MAX};
    const auto first = group->mSources.begin();
    group->mFormat.Reset();
    // ORIGINAL-BUG (0x34faf0): a group without sources hands the map head's (unset) value to the format maker.
    if (group->mSources.empty()) return;
    LotGeometryVertexFormat(&first->second.mPtr->mBuffers.Raw()->mCount, &group->mFormat.mPtr);
    for (auto it = first; it != group->mSources.end(); ++it) {
        const cMergedGeometryPiece *const source = it->second.mPtr;
        group->mVertexCount += source->VertexCount();
        group->mIndexCount += uint32_t(source->mIndices.size());
    }
    for (const auto &entry : group->mSources) group->mBox.Grow(entry.second.mPtr->mBox);
}

void cMergedGeometryNode::PassGroups(uint32_t *vertexTotal, uint32_t *indexTotal)
{
    uint32_t count = 0;
    for (auto &entry : mGroups) {
        cMergedGeometryGroup &group = entry.second;
        AddGroup(entry.first.c_str(), &count, vertexTotal, indexTotal, group.mVertexCount, group.mIndexCount,
                 group.mFormat.mPtr, &group.mBox);
    }
    mRenderInfo.mElementCount = count;
    BoundBox bounds;
    const BoundBox *const result = ComputeBounds(&bounds);
    std::memcpy(&mRenderInfo.mBox, result, sizeof(BoundBox)); // +0x60 .. +0x77
    if (mBoundingBoxes.empty()) {
        mBoundingBoxes.resize(1);
        mBoundsRecords = mBoundingBoxes.data();
        mBoundsInfo = 1;
    }
    std::memcpy(mBoundingBoxes.data(), &mRenderInfo.mBox, sizeof(nGZSceneGraph::cGeometryNodeRecord24));
}

void cMergedGeometryNode::MakeDeviceBuffers(uint32_t vertexTotal, uint32_t indexTotal)
{
    try {
        nGZGraphic4::cIDeviceDX *const device = nGZGraphic4::GetCurrentDeviceCached();
        if (!device || !device->IsDeviceReady()) return;
        if (!ResetDeviceState(false, false)) throw static_cast<const char *>("Failed initialization of sw vertex declaration!");
        const uint32_t indexBytes = indexTotal * 2;

        cIGZCOM *com = GZCOM();
        mVertexArray.Reset();
        com->GetClassObject(kComponentArrayClass, kComponentArrayIid, &mVertexArray.mPtr);
        auto *const vertices = static_cast<cIStaticVertexArray *>(mVertexArray.mPtr);
        if (!vertices->Create(device, vertexTotal, kArrayKind))
            throw static_cast<const char *>("Failed initialization of vertex component array!");
        uint8_t *const vertexLock = static_cast<uint8_t *>(vertices->Lock(1, 0, 0));
        uint32_t i = 0;
        for (auto &entry : mGroups) {
            FillVertices(&entry.second, vertexLock, entry.second.mFormat.mPtr, i);
            ++i;
        }

        com = GZCOM();
        mIndexArray.Reset();
        com->GetClassObject(kIndexArrayClass, kIndexArrayIid, &mIndexArray.mPtr);
        auto *const indices = static_cast<cIStaticVertexArray *>(mIndexArray.mPtr);
        if (!indices->Create(device, indexBytes, kArrayKind))
            throw static_cast<const char *>("Failed initialization of vertex index array!");
        uint16_t *const indexLock = static_cast<uint16_t *>(indices->Lock(1, 0, 0));
        i = 0;
        for (auto &entry : mGroups) {
            FillIndices(&entry.second, indexLock, i);
            ++i;
        }
        if (indexTotal != 0) {
            static_cast<cIStaticVertexArray *>(mIndexArray.mPtr)->Unlock();
            static_cast<cIStaticVertexArray *>(mVertexArray.mPtr)->Unlock();
        }
    } catch (const char *) { // the original catches char * (.PAD) only: anything else a callee throws goes on up
        cGeometryNode::Reset();
    }
}

void cMergedGeometryNode::FillVertices(cMergedGeometryGroup *group, uint8_t *lock, cIVertexFormat *format, uint32_t i)
{
    const nGZSceneGraph::cGeometryNodeElement &element = mElements[i];
    const uint32_t stride = static_cast<int32_t>(format->GetStreamCount()) > 0 ? format->GetStreamSize(0) : 0;
    uint32_t offset = element.mBaseVertex * stride;
    for (const auto &entry : group->mSources) {
        cMergedGeometryPiece *const source = entry.second.mPtr;
        const uint32_t count = format->GetTotalElementCount();
        for (uint32_t j = 0; j < count; ++j) {
            cVertexElement e;
            format->GetElement(&e, 0, j);
            CopyElement(lock + offset, format, e.usage, e.index, source->mBuffers.Raw());
        }
        offset += source->VertexCount() * stride;
    }
}

void cMergedGeometryNode::FillIndices(cMergedGeometryGroup *group, uint16_t *indices, uint32_t i)
{
    uint32_t position = mElements[i].mFirstIndex;
    uint32_t base = 0;
    for (const auto &entry : group->mSources) {
        const cMergedGeometryPiece *const source = entry.second.mPtr;
        const uint32_t count = uint32_t(source->mIndices.size());
        const uint16_t *const from = source->mIndices.data();
        uint16_t *const to = indices + position;
        // The original adds `base` to two 16-bit indices at a time in one 32-bit word.
        // ORIGINAL-BUG (0x34fcb0): a low index overflowing 0xffff carries 1 into the paired high index.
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

// ---- the pieces (lane 261113f, row LT3a2) ----
void cMergedPieceNames::SetShape(const char *text) { mShape.AsInterface()->FromChar(text); }

void cMergedPieceNames::SetGroup(const char *text)
{
    mGroup.AsInterface()->FromChar(text);
    Compose();
}

void cMergedPieceNames::Compose()
{
    const char *const shape = mShape.mString.c_str();
    mName.AsInterface()->Sprintf(kSubFormat, shape, mGroup.AsInterface()->ToChar());
}

void __stdcall cMergedPieceNames::Set(void *, const char *shape, const char *group, cMergedPieceNames *names)
{
    names->SetShape(shape);
    names->SetGroup(group);
}

void cMergedGeometryNode::AddPiece(const void *key, cMergedGeometryPiece *piece, const char *name)
{
    // ORIGINAL-BUG: a group the original adds here takes its box and both counts from uninitialised stack words; ours
    // starts them at zero. UpdateGroup assigns all three before anything reads them.
    cMergedGeometryGroup &group = mGroups.try_emplace(std::string(name)).first->second;
    nGZSceneGraph::cGeometryNodeRef<cMergedGeometryPiece> &held = group.mSources[key];
    cMergedGeometryPiece *const old = held.mPtr;
    if (piece != old) {
        if (piece) piece->AddRef();
        held.mPtr = piece;
        if (old) old->Release();
    }
    mNames.emplace(key, name);
}

// ---- the adapters ----
void __fastcall cMergedGeometryNodeAdapters::AddPiece(Self *self, void *, const void *key, cMergedGeometryPiece *piece,
                                                      const char *name)
{
    self->AddPiece(key, piece, name);
}
void __fastcall cMergedGeometryNodeAdapters::SetShape(cMergedPieceNames *names, void *, const char *text)
{
    names->SetShape(text);
}
void __fastcall cMergedGeometryNodeAdapters::SetGroup(cMergedPieceNames *names, void *, const char *text)
{
    names->SetGroup(text);
}
void __fastcall cMergedGeometryNodeAdapters::Compose(cMergedPieceNames *names, void *) { names->Compose(); }
void __fastcall cMergedGeometryNodeAdapters::BuildPieces(Self *self, void *, cIGZUnknown *source,
                                                         nGZSceneGraph::cIShape *shape,
                                                         nGZSceneGraph::cIGeometryDataContainer *container,
                                                         const float *matrix)
{
    self->BuildPieces(source, shape, container, matrix);
}
bool __fastcall cMergedGeometryNodeAdapters::AddSource(void *face, void *, void *source)
{
    Self *const self = static_cast<Self *>(
        reinterpret_cast<cGeometryNode *>(static_cast<uint8_t *>(face) - kMergedFaceOffset));
    return self->AddSourceGeometry(static_cast<nGZSceneGraph::cICompositionTreeNode *>(source));
}
bool __fastcall cMergedGeometryNodeAdapters::ListSubsetNames(void *face, void *, GeometrySubsetNames *out)
{
    Self *const self = static_cast<Self *>(
        reinterpret_cast<cGeometryNode *>(static_cast<uint8_t *>(face) - kMergedFaceOffset));
    return self->CollectSubsetNames(out);
}

cMergedGeometryNode *__fastcall cMergedGeometryNodeAdapters::Construct(Self *self, void *, uint32_t)
{
    return ::new (self) cMergedGeometryNode;
}
void __fastcall cMergedGeometryNodeAdapters::Destruct(Self *self, void *) { self->cMergedGeometryNode::~cMergedGeometryNode(); }
cMergedGeometryNode *__fastcall cMergedGeometryNodeAdapters::DeletingDestruct(Self *self, void *, uint32_t flags)
{
    self->cMergedGeometryNode::~cMergedGeometryNode();
    if (flags & 1) ::operator delete(self, cMergedGeometryNode::kSize);
    return self;
}
bool __fastcall cMergedGeometryNodeAdapters::QueryInterface(Self *self, void *, uint32_t iid, void **out)
{
    return self->cMergedGeometryNode::QueryInterface(iid, out);
}
void __fastcall cMergedGeometryNodeAdapters::Rebuild(Self *self, void *) { self->cMergedGeometryNode::Rebuild(); }
cPersistTypeInfo *__fastcall cMergedGeometryNodeAdapters::GetTypeInfo(void *face, void *, cPersistTypeInfo *out)
{
    *out = FromPersist(face)->cMergedGeometryNode::GetTypeInfo();
    return out;
}
void __fastcall cMergedGeometryNodeAdapters::Write(void *face, void *, ifaces::cIGZPersistWriter *writer)
{
    FromPersist(face)->cMergedGeometryNode::Write(writer);
}
void __fastcall cMergedGeometryNodeAdapters::UpdateBounds(Self *self, void *) { self->UpdateBounds(); }
void __fastcall cMergedGeometryNodeAdapters::UpdateGroup(Self *self, void *, cMergedGeometryGroup *group)
{
    self->UpdateGroup(group);
}
void __fastcall cMergedGeometryNodeAdapters::PassGroups(Self *self, void *, uint32_t *vertexTotal, uint32_t *indexTotal)
{
    self->PassGroups(vertexTotal, indexTotal);
}
void __fastcall cMergedGeometryNodeAdapters::MakeDeviceBuffers(Self *self, void *, uint32_t vertexTotal,
                                                               uint32_t indexTotal)
{
    self->MakeDeviceBuffers(vertexTotal, indexTotal);
}
void __fastcall cMergedGeometryNodeAdapters::FillVertices(Self *self, void *, cMergedGeometryGroup *group, uint8_t *lock,
                                                          cIVertexFormat *format, uint32_t i)
{
    self->FillVertices(group, lock, format, i);
}
void __fastcall cMergedGeometryNodeAdapters::FillIndices(Self *self, void *, cMergedGeometryGroup *group,
                                                         uint16_t *indices, uint32_t i)
{
    self->FillIndices(group, indices, i);
}

} // namespace nTSSG
