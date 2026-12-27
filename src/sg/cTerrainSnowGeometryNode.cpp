// nTSSG::cTerrainSnowGeometryNode (lane 261211v, WL-4Sa): the constructor, destructor, slots, and element/buffer
// builders. Layout and faces: src/sg/cTerrainSnowGeometryNode.h. Slot 7 (Generate, 0x321f3c) and its snow-mesh builder
// helpers live in src/sg/cTerrainSnowGeometryBuild.cpp (lane 261212b, WL-4Sb).
#include "sg/cTerrainSnowGeometryNode.h"

#include "game/game.h"
#include "gz/GraphicServices.h" // GetCurrentDeviceCached, the formats and declarations managers
#include "gz/cDeviceDX.h"
#include "gz/cDeviceStateDX.h"
#include "gz/cEventFaces.h" // nGZEvent::NullEventVTable
#include "gz/cIGZCOM.h"
#include "gz/cVertexArrayDX.h"
#include "ifaces/cIGZPersistReader.h"
#include "ifaces/cIGZPersistWriter.h"
#include "misc/SmallVirtuals.h"      // cNullEvent
#include "rz/StaticGetters.h"        // GZCOM
#include "rz/cRZString.h"
#include "sg/cIGeometryRender.h"
#include "sg/cObjectGraphNodeImpl.h" // NewTypeName
#include "sg/cShape.h"               // MakeNameCell
#include "world/WorldService.h"      // CachedWorldDB
#include "world/cWorldDB.h"

#include <cstddef>
#include <cstring>
#include <new>

namespace nTSSG {

using nGZGraphic4::cIDynamicVertexArray;
using nGZGraphic4::cIStaticVertexArray;
using nGZSceneGraph::cGeometryNode;
using nGZSceneGraph::cGeometryNodeCell;
using nGZSceneGraph::cGeometryNodeElement;
using nGZSceneGraph::cGeometryRenderContext;

static_assert(sizeof(cTerrainSnowGeometryNode) == cTerrainSnowGeometryNode::kSize, "cTerrainSnowGeometryNode size");
static_assert(offsetof(cTerrainSnowGeometryNode, mFormat) == 0x12c, "format");
static_assert(offsetof(cTerrainSnowGeometryNode, mDeclaration) == 0x130, "declaration");
static_assert(offsetof(cTerrainSnowGeometryNode, mSoftware) == 0x134, "software");
static_assert(offsetof(cTerrainSnowGeometryNode, mSubsetMap) == 0x138, "subset map");
static_assert(offsetof(cTerrainSnowGeometryNode, mGround) == 0x140, "ground");
static_assert(offsetof(cTerrainSnowGeometryNode, mPinnedVertices) == 0x15c, "pinned vertices");
static_assert(offsetof(cTerrainSnowGeometryNode, mPendingIndices) == 0x164, "pending indices");
static_assert(offsetof(cTerrainSnowGeometryNode, mIndexBase) == 0x170, "index base");
static_assert(offsetof(TerrainSnowGroup, mVertices) == 0x00, "group vertices");
static_assert(offsetof(TerrainSnowGroup, mIndices) == 0x0c, "group indices");
static_assert(offsetof(TerrainSnowGroup, mUnidentified18) == 0x18, "group unidentified18");

namespace {
constexpr uint32_t kPositionUsage = 0x5b830781; // position (type 2, three floats)
constexpr uint32_t kNormalUsage = 0x3b83078b;   // normal (type 2, three floats)
constexpr uint32_t kTexCoordUsage = 0xbb8307ab; // two texture coordinates (type 1, two floats each)
constexpr uint32_t kIndexStride = sizeof(uint16_t);
constexpr uint32_t kLockForWrite = 1;
constexpr uint32_t kTriangleList = 3;

constexpr uint32_t kComponentArrayClass = 0x3bffec52; // static vertex component array
constexpr uint32_t kIndexArrayClass = 0x9bfff0ea;     // static vertex index array
constexpr uint32_t kComponentArrayIid = 0xfbffec42;
constexpr uint32_t kIndexArrayIid = 0xdbfff0de;
constexpr uint32_t kArrayKind = 3;
constexpr int32_t kVerticesPerTileColumn = 2; // GetVertices: 2 vertices per tile along x (corner + centre)
constexpr int32_t kRowStrideBias = 1;         // GetVertices: row stride = int(GetMaxXF()) * 2 + 1

cIStaticVertexArray *StaticArray(const nGZSceneGraph::cGeometryNodeRef<cIGZUnknown> &array)
{
    return static_cast<cIStaticVertexArray *>(array.mPtr);
}
} // namespace

// ---- construction ----
TerrainSnowGroup::~TerrainSnowGroup() = default;

// User-provided (not defaulted): MSVC gives the virtual bases their vtordisps only then.
cTerrainSnowGeometryNode::cTerrainSnowGeometryNode() {}
cTerrainSnowGeometryNode::~cTerrainSnowGeometryNode() {}

cITerrainSnowGeometryNode *__cdecl cTerrainSnowGeometryNode::Create()
{
    return static_cast<cITerrainSnowGeometryNode *>(new cTerrainSnowGeometryNode);
}

// ---- cIGZUnknown ----
bool cTerrainSnowGeometryNode::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid == cITerrainSnowGeometryNode::kIid) {
        cITerrainSnowGeometryNode *const face = this;
        *out = face;
        face->AddRef();
        return true;
    }
    return cGeometryNode::QueryInterface(iid, out);
}

// ---- cIGeometryNode ----
void cTerrainSnowGeometryNode::Rebuild()
{
    mSubsets.clear();
    mElements.clear();
    mRecords.clear();
    if (!mSoftware) {
        mIndexArray.Reset();
        mVertexArray.Reset();
        mSecondStreamArray.Reset();
        ReleaseElementResources();
    }
    BuildElements();
    if (!mSoftware && !mSubsetMap.empty()) MakeDeviceBuffers();
    nGZEvent::cNullEvent notifyEvent;
    NotifyListeners(kBuiltEvent, 0, &notifyEvent);
    nGZEvent::cNullEvent askEvent;
    AskListeners(kBuiltQuery, 0, &askEvent);
}

// ---- the persist face ----
void cTerrainSnowGeometryNode::Read(ifaces::cIGZPersistReader *reader)
{
    cPersistTypeInfo info{};
    reader->ReadTypeInfo(&info);
    cGeometryNode::Read(reader);
    if (info.mName) info.mName->Release();
}

cPersistTypeInfo cTerrainSnowGeometryNode::GetTypeInfo()
{
    cPersistTypeInfo info;
    info.mName = nGZSceneGraph::NewTypeName("cTerrainSnowGeometryNode");
    info.mTypeId = kTypeId;
    info.mVersion = kVersion;
    return info;
}

void cTerrainSnowGeometryNode::Write(ifaces::cIGZPersistWriter *writer)
{
    {
        cPersistTypeInfo info = cTerrainSnowGeometryNode::GetTypeInfo();
        writer->WriteTypeInfo(&info);
        if (info.mName) info.mName->Release();
    }
    cGeometryNode::Write(writer);
}

// ---- cIGeometryRender ----
bool cTerrainSnowGeometryNode::IsSupported(uint32_t what)
{
    if (!mSoftware) return cGeometryNode::IsSupported(what);
    if (!mDeclaration.mPtr || !mDeclaration.mPtr->IsCreated()) {
        auto *const manager = static_cast<nGZGraphic4::cIVertexDeclarationsManagerDX *>(
            nGZGraphic4::GetVertexDeclarationsManagerCached());
        mDeclaration.Reset();
        manager->GetDeclaration(nGZGraphic4::GetCurrentDeviceCached(), mFormat.mPtr, &mDeclaration.mPtr);
    }
    return mDeclaration.mPtr && mDeclaration.mPtr->IsCreated();
}

void cTerrainSnowGeometryNode::Begin(uint32_t index, cGeometryRenderContext *context, uint32_t first)
{
    if (!mSoftware) {
        cGeometryNode::Begin(index, context, first);
        return;
    }
    const cGeometryNodeElement &element = mElements[index];
    context->mDevice->DrawIndexedPrimitive(element.mPrimitiveType, element.mPrimitiveCount, int32_t(first), 0,
                                           element.mVertexCount, mIndexBase);
}

uint32_t cTerrainSnowGeometryNode::Render(uint32_t index, cGeometryRenderContext *context, uint8_t hardware,
                                          uint32_t flag)
{
    if (!mSoftware) return cGeometryNode::Render(index, context, hardware, flag);
    cIDynamicVertexArray *const vertices = hardware ? context->mVertices : context->mVerticesB;
    cIDynamicVertexArray *const indices = hardware ? context->mIndices : context->mIndicesB;
    // Both GetCapacity calls and GetText are queried and dropped by the original (0x321cf1, 0x321cf8, 0x321d0c); kept
    // because devfx/sgfx records virtual calls on both sides in SG_TerrainSnow_Ops.
    vertices->GetCapacity();
    indices->GetCapacity();
    const cGeometryNodeElement &element = mElements[index];
    (void)element.mName.mCell.GetText();
    const uint32_t vertexCount = uint32_t(mGround.mVertices.size());
    const uint32_t totalIndices = uint32_t(mGround.mIndices.size());
    const uint32_t firstHalf = ((totalIndices / 3) / 2) * 3;
    const uint32_t splitCounts[2] = {firstHalf, totalIndices - firstHalf};
    const uint32_t indexCount = splitCounts[index];
    const uint32_t firstVertex = vertices->Reserve(kVertexStride, vertexCount);
    const uint32_t firstIndex = indices->Reserve(kIndexStride, indexCount);
    std::memcpy(vertices->Lock(kLockForWrite, 0, 0), mGround.mVertices.data(), vertexCount * sizeof(TerrainSnowVertex));
    vertices->Unlock();
    const uint32_t indexOffset = (index != 0) ? firstHalf : 0;
    std::memcpy(indices->Lock(kLockForWrite, 0, 0), mGround.mIndices.data() + indexOffset,
                indexCount * sizeof(uint16_t));
    indices->Unlock();
    context->mState->SetVertexDeclaration(mDeclaration.mPtr);
    context->mState->SetStreamSource(0, vertices, kVertexStride, 0);
    context->mState->SetIndices(indices);
    context->mDevice->DrawIndexedPrimitive(element.mPrimitiveType, element.mPrimitiveCount, int32_t(firstVertex), 0,
                                           element.mVertexCount, firstIndex);
    mIndexBase = firstIndex;
    return firstVertex;
}

// ---- cITerrainSnowGeometryNode ----
void cTerrainSnowGeometryNode::Initialize()
{
    if (!mFormat.mPtr) {
        using nGZGraphic4::cIVertexFormatsManager;
        auto *const manager = static_cast<cIVertexFormatsManager *>(nGZGraphic4::GetVertexFormatsManagerCached());
        manager->BeginFormat();
        manager->AddElement(0, 2, kPositionUsage, 0);
        manager->AddElement(0, 2, kNormalUsage, 0);
        manager->AddElement(0, 1, kTexCoordUsage, 0);
        manager->AddElement(0, 1, kTexCoordUsage, 1);
        mFormat.Reset();
        manager->EndFormat(&mFormat.mPtr);
    }
    cGeometryNode::Reset();
    StoreWorldBounds(worldsvc::CachedWorldDB());
}

void cTerrainSnowGeometryNode::Clear()
{
    mGround.mVertices.clear();
    mGround.mIndices.clear();
}

void cTerrainSnowGeometryNode::GetVertices(const TerrainSnowVertex **vertices, int32_t *columnStride,
                                           int32_t *rowStride)
{
    if (vertices) *vertices = mGround.mVertices.data();
    *columnStride = kVerticesPerTileColumn;
    *rowStride = int32_t(worldsvc::CachedWorldDB()->GetMaxXF()) * kVerticesPerTileColumn + kRowStrideBias;
}

// ---- helpers ----
void cTerrainSnowGeometryNode::SetWorldBox(const nGZCompGeom::BoundBox &box)
{
    mRenderInfo.mBox = box;
    if (mBoundingBoxes.empty()) {
        mBoundingBoxes.resize(1);
        mBoundsRecords = mBoundingBoxes.data();
        mBoundsInfo = 1;
    }
    mBoundingBoxes[0] = box;
}

void cTerrainSnowGeometryNode::StoreWorldBounds(nTSWorld::cIWorldDB *world)
{
    nGZCompGeom::BoundBox box;
    box.min.x = world->GetMinXF();
    box.min.y = world->GetMinYF();
    box.min.z = world->GetLevelBottom();
    box.max.x = world->GetMaxXF();
    box.max.y = world->GetMaxYF();
    box.max.z = world->GetLevelTop();
    SetWorldBox(box);
}

void cTerrainSnowGeometryNode::BuildElements()
{
    if (mGround.mIndices.empty()) return;
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    mElements.reserve(2);
    const uint32_t vertexCount = uint32_t(mGround.mVertices.size());
    const uint32_t totalIndices = uint32_t(mGround.mIndices.size());
    const uint32_t firstHalf = ((totalIndices / 3) / 2) * 3;
    const uint32_t splitIndices[2] = {firstHalf, totalIndices - firstHalf};

    nGZCompGeom::BoundBox box;
    box.min.x = world->GetMinXF();
    box.min.y = world->GetMinYF();
    box.min.z = world->GetLevelBottom();
    box.max.x = world->GetMaxXF();
    box.max.y = world->GetMaxYF();
    box.max.z = world->GetLevelTop();

    uint32_t elementIndex = 0;
    for (int32_t i = 0; i < 2; ++i) {
        cRZString name;
        name.Sprintf("subsetSnowTerrain_%d", i);
        cGeometryNodeCell nameCell;
        nGZSceneGraph::MakeNameCell(&nameCell.mCell, name.ToChar());
        {
            cGeometryNodeCell pair;
            pair.mCell.ConstructCopy(&nameCell.mCell);
            mSubsets.emplace(nGZSceneGraph::CellCopy{&pair.mCell}, elementIndex);
        }
        cGeometryNodeElement element;
        element.mVertexCount = vertexCount;
        element.mPrimitiveCount = splitIndices[i] / 3;
        element.mDrawOrder = 0xffffffff;
        element.mVertexFormat = mFormat.mPtr;
        element.mBox = box;
        element.mPrepared = mSoftware ? 1 : 0;
        element.mName.mCell.Assign(&nameCell.mCell.mValue);
        element.mGroup = elementIndex;
        element.mPrimitiveType = kTriangleList;
        element.mFirstIndex = 0;
        element.mBaseVertex = 0;
        element.mStateBlockBaseVertex = 0;
        element.mStride0 = kVertexStride;
        element.mStride1 = 0;
        mElements.push_back(element);

        const nGZSceneGraph::cGeometryNodeRefRecord record{
            nGZSceneGraph::cGeometryNodeCopiedRef<cIGZUnknown>(mFormat.mPtr), element.mVertexCount,
            element.mBaseVertex, element.mStateBlockBaseVertex};
        mRecords.push_back(record);
        ++elementIndex;
    }

    mRenderInfo.mElementCount = elementIndex;
    SetWorldBox(box);
}

void cTerrainSnowGeometryNode::MakeDeviceBuffers()
{
    try {
        nGZGraphic4::cIDeviceDX *const device = nGZGraphic4::GetCurrentDeviceCached();
        if (!device || !device->IsDeviceReady()) return;
        if (!ResetDeviceState(false, false))
            throw static_cast<const char *>("Failed initialization of sw vertex declaration!");
        uint32_t vertexTotal = 0, indexTotal = 0;
        for (const auto &entry : mSubsetMap) {
            vertexTotal += uint32_t(entry.second.mVertices.size());
            indexTotal += uint32_t(entry.second.mIndices.size());
        }

        cIGZCOM *const com = GZCOM();
        mVertexArray.Reset();
        com->GetClassObject(kComponentArrayClass, kComponentArrayIid, &mVertexArray.mPtr);
        cIStaticVertexArray *const vertices = StaticArray(mVertexArray);
        if (!vertices->Create(device, vertexTotal * kVertexStride, kArrayKind))
            throw static_cast<const char *>("Failed initialization of vertex component array!");
        uint8_t *vertexLock = static_cast<uint8_t *>(vertices->Lock(kLockForWrite, 0, 0));
        for (const auto &entry : mSubsetMap) {
            const size_t bytes = entry.second.mVertices.size() * sizeof(TerrainSnowVertex);
            std::memcpy(vertexLock, entry.second.mVertices.data(), bytes);
            vertexLock += bytes;
        }
        vertices->Unlock();

        mIndexArray.Reset();
        com->GetClassObject(kIndexArrayClass, kIndexArrayIid, &mIndexArray.mPtr);
        cIStaticVertexArray *const indices = StaticArray(mIndexArray);
        if (!indices->Create(device, indexTotal * kIndexStride, kArrayKind))
            throw static_cast<const char *>("Failed initialization of vertex index array!");
        uint8_t *indexLock = static_cast<uint8_t *>(indices->Lock(kLockForWrite, 0, 0));
        for (const auto &entry : mSubsetMap) {
            const size_t bytes = entry.second.mIndices.size() * sizeof(uint16_t);
            std::memcpy(indexLock, entry.second.mIndices.data(), bytes);
            indexLock += bytes;
        }
        indices->Unlock();
        ValidateIndices();
    } catch (const char *) { // the original catches char * only
        cGeometryNode::Reset();
    }
}

void cTerrainSnowGeometryNode::ValidateIndices()
{
    cIStaticVertexArray *const indices = StaticArray(mIndexArray);
    cIStaticVertexArray *const vertices = StaticArray(mVertexArray);
    const uint32_t count = indices->GetSize() >> 1;
    const uint32_t vertexCount = vertices->GetSize() / kVertexStride;
    // Invariant: called only from MakeDeviceBuffers after BuildElements populated mElements for non-empty geometry.
    auto element = mElements.begin();
    int32_t limit = int32_t(element->mPrimitiveCount * 3);
    uint32_t base = element->mBaseVertex;
    const uint16_t *const lock = static_cast<const uint16_t *>(indices->Lock(0, 0, 0));
    for (uint32_t i = 0; i < count; ++i) {
        if (int32_t(i) >= limit) {
            ++element;
            if (element == mElements.end()) {
                indices->Unlock();
                throw static_cast<const char *>(
                    "Software index buffer contains indices that are not part of any geom part.\n");
            }
            limit += int32_t(element->mPrimitiveCount * 3);
            base = element->mBaseVertex;
        }
        // Shared 0x2f1c30 check with cFloorGeometryNode; mBaseVertex is always 0 for terrain snow elements.
        if (int32_t(uint16_t(lock[i] + base)) >= int32_t(vertexCount)) {
            indices->Unlock();
            throw static_cast<const char *>("Index out of range in software index buffer.\n");
        }
    }
    indices->Unlock();
}

// ---- hook adapters ----
cTerrainSnowGeometryNode *__fastcall cTerrainSnowGeometryNodeAdapters::Construct(Self *self, void *,
                                                                                 uint32_t /*mostDerived*/)
{
    return ::new (self) Self;
}

void __fastcall cTerrainSnowGeometryNodeAdapters::Destruct(Self *self, void *) { self->Self::~Self(); }

cTerrainSnowGeometryNode *__fastcall cTerrainSnowGeometryNodeAdapters::DeletingDestruct(Self *self, void *,
                                                                                        uint32_t flags)
{
    self->Self::~Self();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}

void __fastcall cTerrainSnowGeometryNodeAdapters::DestructGroup(TerrainSnowGroup *self, void *)
{
    self->~TerrainSnowGroup();
}

bool __fastcall cTerrainSnowGeometryNodeAdapters::QueryInterface(Self *self, void *, uint32_t iid, void **out)
{
    return self->cTerrainSnowGeometryNode::QueryInterface(iid, out);
}

void __fastcall cTerrainSnowGeometryNodeAdapters::Rebuild(Self *self, void *)
{
    self->cTerrainSnowGeometryNode::Rebuild();
}

cPersistTypeInfo *__fastcall cTerrainSnowGeometryNodeAdapters::GetTypeInfo(void *face, void *, cPersistTypeInfo *out)
{
    *out = FromFace(face, kPersistOffset)->cTerrainSnowGeometryNode::GetTypeInfo();
    return out;
}

void __fastcall cTerrainSnowGeometryNodeAdapters::Write(void *face, void *, ifaces::cIGZPersistWriter *writer)
{
    FromFace(face, kPersistOffset)->cTerrainSnowGeometryNode::Write(writer);
}

void __fastcall cTerrainSnowGeometryNodeAdapters::Begin(void *face, void *, uint32_t index,
                                                        cGeometryRenderContext *context, uint32_t first)
{
    FromFace(face, kRenderOffset)->cTerrainSnowGeometryNode::Begin(index, context, first);
}

uint32_t __fastcall cTerrainSnowGeometryNodeAdapters::Render(void *face, void *, uint32_t index,
                                                             cGeometryRenderContext *context, uint32_t hardware,
                                                             uint32_t flag)
{
    return FromFace(face, kRenderOffset)
        ->cTerrainSnowGeometryNode::Render(index, context, uint8_t(hardware & 0xff), flag);
}

void __fastcall cTerrainSnowGeometryNodeAdapters::Initialize(void *face, void *)
{
    FromFace(face, kFaceOffset)->cTerrainSnowGeometryNode::Initialize();
}

void __fastcall cTerrainSnowGeometryNodeAdapters::Clear(void *face, void *)
{
    FromFace(Adjusted(face), kFaceOffset)->cTerrainSnowGeometryNode::Clear();
}

void __fastcall cTerrainSnowGeometryNodeAdapters::GetVertices(void *face, void *, const TerrainSnowVertex **vertices,
                                                              int32_t *columnStride, int32_t *rowStride)
{
    FromFace(Adjusted(face), kFaceOffset)->cTerrainSnowGeometryNode::GetVertices(vertices, columnStride, rowStride);
}

void __fastcall cTerrainSnowGeometryNodeAdapters::BuildElements(Self *self, void *)
{
    self->cTerrainSnowGeometryNode::BuildElements();
}

void __fastcall cTerrainSnowGeometryNodeAdapters::MakeDeviceBuffers(Self *self, void *)
{
    self->cTerrainSnowGeometryNode::MakeDeviceBuffers();
}

} // namespace nTSSG
