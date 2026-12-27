// nTSSG::cFloorThicknessGeometryNode and its cFloorTilePiece (lane 261208u). Layout and faces:
// src/sg/cFloorThicknessGeometryNode.h.
#include "sg/cFloorThicknessGeometryNode.h"

#include "game/game.h"
#include "gz/GraphicServices.h" // GetCurrentDeviceCached, the formats manager
#include "gz/cDeviceDX.h"
#include "gz/cEventFaces.h" // nGZEvent::NullEventVTable
#include "gz/cIGZCOM.h"
#include "gz/cVertexArrayDX.h"
#include "ifaces/cIGZPersistReader.h"
#include "ifaces/cIGZPersistWriter.h"
#include "misc/SmallVirtuals.h"      // cNullEvent
#include "rz/StaticGetters.h"        // GZCOM
#include "sg/cObjectGraphNodeImpl.h" // NewTypeName
#include "sg/cShape.h"               // MakeNameCell
#include "world/WorldService.h"      // CachedWorldDB
#include "world/WorldTileMath.h"     // WithGroundHeight
#include "world/cWorldDB.h"

#include <cfloat>
#include <cmath>
#include <cstring>
#include <new>

namespace nTSSG {

using nGZCompGeom::BoundBox;
using nGZCompGeom::Vec3;
using nGZGraphic4::cIStaticVertexArray;
using nGZGraphic4::cIVertexFormatsManager;
using nGZSceneGraph::cGeometryNode;
using nGZSceneGraph::cGeometryNodeCell;
using nGZSceneGraph::cGeometryNodeRef;

static_assert(sizeof(cFloorThicknessGeometryNode) == cFloorThicknessGeometryNode::kSize, "node size");
static_assert(offsetof(cFloorThicknessGeometryNode, mLevel) == 0x12c, "level");
static_assert(offsetof(cFloorThicknessGeometryNode, mFormat) == 0x130, "format");
static_assert(offsetof(cFloorThicknessGeometryNode, mSubsetMap) == 0x134, "subsets");
static_assert(offsetof(cFloorThicknessGeometryNode, mTiles) == 0x13c, "tiles");
static_assert(offsetof(cFloorThicknessGeometryNode, mEdges) == 0x144, "edges");
static_assert(offsetof(cFloorThicknessGeometryNode, mChanged) == 0x14c, "changed");
static_assert(offsetof(cFloorTilePiece, mVertices) == 8, "piece vertices");
static_assert(offsetof(cFloorTilePiece, mIndices) == 0x188, "piece indices");
static_assert(offsetof(cFloorThicknessSubset, mIndices) == 0x0c, "subset indices");
static_assert(offsetof(cFloorThicknessSubset, mPieces) == 0x18, "subset pieces");

namespace {
constexpr uint32_t kPositionUsage = 0x5b830781; // the format's elements: the position (type 2, three floats)
constexpr uint32_t kNormalUsage = 0x3b83078b;   // the normal (type 2)
constexpr uint32_t kTexCoordUsage = 0xbb8307ab; // the texture coordinate (type 1, two floats)
constexpr float kDrop = 0.15f;                  // 0xdb7094: how far a strip hangs below the ground
constexpr uint32_t kComponentArrayClass = 0x3bffec52;
constexpr uint32_t kIndexArrayClass = 0x9bfff0ea;
constexpr uint32_t kComponentArrayIid = 0xfbffec42;
constexpr uint32_t kIndexArrayIid = 0xdbfff0de;
constexpr uint32_t kArrayKind = 3;

worlditer::TileCoordQuadrant TileOf(const FloorTriangle &triangle, int32_t level)
{
    return {triangle.x, triangle.y, level, uint8_t(1u << (triangle.quadrant & 0x1f))};
}

cIVertexFormatsManager *FormatsManager()
{
    // The same accessor (0x18dcf0) the original calls here.
    return static_cast<cIVertexFormatsManager *>(nGZGraphic4::GetVertexFormatsManagerCached());
}
} // namespace

// ---- cFloorTilePiece ----
Vec3 *__cdecl cFloorTilePiece::Perpendicular(Vec3 *out, const Vec3 *in)
{
    *out = Vec3{in->y, -in->x, 0.0f};
    return out;
}

cFloorTilePiece::cFloorTilePiece(const FloorTriangle *triangle, int32_t level)
{
    const worlditer::TileCoordQuadrant tile = TileOf(*triangle, level);
    worlditer::TileTriangle edges;
    edges.Construct(&tile);
    for (int32_t i = 0; !edges.Done(); ++edges.index, ++i) {
        worlditer::PointCoord ends[2];
        edges.Edge(ends);
        auto &quad = mVertices[i];
        worldmath::WithGroundHeight(quad[0].pos, &ends[0].x);
        worldmath::WithGroundHeight(quad[1].pos, &ends[1].x);
        for (int32_t end = 0; end < 2; ++end) {
            quad[end + 2].pos[0] = quad[end].pos[0];
            quad[end + 2].pos[1] = quad[end].pos[1];
            quad[end + 2].pos[2] = quad[end].pos[2] - kDrop;
        }
        const Vec3 along{quad[1].pos[0] - quad[0].pos[0], quad[1].pos[1] - quad[0].pos[1],
                         quad[1].pos[2] - quad[0].pos[2]};
        Vec3 normal;
        Perpendicular(&normal, &along);
        const float square = normal.x * normal.x + normal.y * normal.y + normal.z * normal.z;
        const float scale = 1.0f / float(std::sqrt(double(square))); // an edge of no length gives NaNs
        for (int32_t v = 0; v < 4; ++v) {
            quad[v].normal[0] = normal.x * scale;
            quad[v].normal[1] = normal.y * scale;
            quad[v].normal[2] = normal.z * scale;
            quad[v].uv[0] = float(v & 1);
            quad[v].uv[1] = float(v >> 1);
        }
        const uint16_t kQuad[6] = {0, 2, 1, 1, 2, 3};
        std::memcpy(mIndices[i], kQuad, sizeof kQuad);
    }
    edges.Destroy();
}

// ---- construction ----
// User-provided (not defaulted): MSVC gives the virtual bases their vtordisps only then.
cFloorThicknessGeometryNode::cFloorThicknessGeometryNode() {}
cFloorThicknessGeometryNode::~cFloorThicknessGeometryNode() {}

cIFloorThicknessGeometryNode *__cdecl cFloorThicknessGeometryNode::Create()
{
    return static_cast<cIFloorThicknessGeometryNode *>(new cFloorThicknessGeometryNode);
}

uint32_t __cdecl cFloorThicknessGeometryNode::ClassId() { return kTypeId; }

FloorEdge *__cdecl cFloorThicknessGeometryNode::OrderEdge(FloorEdge *out, const FloorEdge *ends)
{
    const worlditer::PointCoord a = ends->point[0], b = ends->point[1];
    bool swap;
    if (a.level != b.level)
        swap = a.level < b.level;
    else if (a.x != b.x)
        swap = b.x > a.x;
    else
        swap = b.y > a.y;
    // The comparisons keep the original's sense: equal points are not swapped.
    out->point[0] = swap ? b : a;
    out->point[1] = swap ? a : b;
    return out;
}

// ---- cIGZUnknown ----
bool cFloorThicknessGeometryNode::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid == cIFloorThicknessGeometryNode::kIid) {
        cIFloorThicknessGeometryNode *const face = this;
        *out = face;
        face->AddRef();
        return true;
    }
    return cGeometryNode::QueryInterface(iid, out);
}

// ---- cIGeometryNode ----
void cFloorThicknessGeometryNode::Rebuild()
{
    Regenerate();
    mSubsets.clear();
    mElements.clear();
    mRecords.clear();
    mIndexArray.Reset();
    mVertexArray.Reset();
    mSecondStreamArray.Reset();
    ReleaseElementResources();
    int32_t vertexCount = 0, indexCount = 0;
    BuildSubsets(&vertexCount, &indexCount);
    if (!mSubsetMap.empty() && indexCount && vertexCount) BuildArrays(vertexCount, indexCount);
    nGZEvent::cNullEvent event;
    NotifyListeners(kBuiltEvent, 0, &event);
    AskListeners(kBuiltQuery, 0, &event);
}

// ---- the persist face ----
void cFloorThicknessGeometryNode::Read(ifaces::cIGZPersistReader *reader)
{
    cPersistTypeInfo info{};
    reader->ReadTypeInfo(&info);
    cGeometryNode::Read(reader);
    if (info.mName) info.mName->Release();
}

cPersistTypeInfo cFloorThicknessGeometryNode::GetTypeInfo()
{
    cPersistTypeInfo info;
    info.mName = nGZSceneGraph::NewTypeName("cFloorThicknessGeometryNode");
    info.mTypeId = kTypeId;
    info.mVersion = kVersion;
    return info;
}

void cFloorThicknessGeometryNode::Write(ifaces::cIGZPersistWriter *writer)
{
    {
        cPersistTypeInfo info = cFloorThicknessGeometryNode::GetTypeInfo();
        writer->WriteTypeInfo(&info);
        if (info.mName) info.mName->Release();
    }
    cGeometryNode::Write(writer);
}

// ---- cIFloorThicknessGeometryNode ----
void cFloorThicknessGeometryNode::Initialize()
{
    if (!mFormat.mPtr) {
        // The manager is asked for afresh before every call.
        FormatsManager()->BeginFormat();
        FormatsManager()->AddElement(0, 2, kPositionUsage, 0);
        FormatsManager()->AddElement(0, 2, kNormalUsage, 0);
        FormatsManager()->AddElement(0, 1, kTexCoordUsage, 0);
        cIVertexFormatsManager *const manager = FormatsManager();
        mFormat.Reset();
        manager->EndFormat(&mFormat.mPtr);
    }
    cGeometryNode::Reset();
    StoreWorldBounds(worldsvc::CachedWorldDB());
}

// The world's bounds as the render info's box, the min x, min y, bottom, then max x, max y, top, each asked of the world
// in that order; the box record made once and given them.
void cFloorThicknessGeometryNode::StoreWorldBounds(nTSWorld::cIWorldDB *world)
{
    BoundBox &box = mRenderInfo.mBox;
    box.min.x = world->GetMinXF();
    box.min.y = world->GetMinYF();
    box.min.z = world->GetLevelBottom();
    box.max.x = world->GetMaxXF();
    box.max.y = world->GetMaxYF();
    box.max.z = world->GetLevelTop();
    if (mBoundingBoxes.empty()) {
        mBoundingBoxes.resize(1);
        mBoundsRecords = mBoundingBoxes.data();
        mBoundsInfo = 1;
    }
    std::memcpy(mBoundingBoxes.data(), &mRenderInfo.mBox, sizeof(nGZSceneGraph::cGeometryNodeRecord24));
}

void cFloorThicknessGeometryNode::SetLevel(int32_t level) { mLevel = level; }

void cFloorThicknessGeometryNode::AddTiles(const FloorTileMask *tiles, const char *name)
{
    for (int32_t quadrant = 0; quadrant < 4; ++quadrant) {
        if (!(tiles->mask & (1u << quadrant))) continue;
        const FloorTriangle triangle{tiles->x, tiles->y, quadrant};
        AddPiece(&triangle, name);
    }
}

void cFloorThicknessGeometryNode::RemoveTiles(const FloorTileMask *tiles)
{
    for (int32_t quadrant = 0; quadrant < 4; ++quadrant) {
        if (!(tiles->mask & (1u << quadrant))) continue;
        const FloorTriangle triangle{tiles->x, tiles->y, quadrant};
        RemovePiece(&triangle);
    }
}

void cFloorThicknessGeometryNode::Clear()
{
    mChanged = false;
    mSubsetMap.clear();
    mTiles.clear();
    cGeometryNode::Reset();
    ReleaseElementResources();
}

void cFloorThicknessGeometryNode::Update()
{
    if (!mChanged) return;
    Rebuild();
    mChanged = false;
}

// ---- the tiles ----
void cFloorThicknessGeometryNode::AddPiece(const FloorTriangle *triangle, const char *name)
{
    const auto tile = mTiles.find(*triangle);
    if (tile != mTiles.end()) {
        const auto old = mSubsetMap.find(tile->second);
        if (old != mSubsetMap.end()) {
            old->second.mPieces.erase(*triangle);
            if (old->second.mPieces.empty()) mSubsetMap.erase(old);
        }
    }
    auto subset = mSubsetMap.find(std::string(name));
    if (subset == mSubsetMap.end()) {
        mSubsetMap.insert({std::string(name), cFloorThicknessSubset{}});
        subset = mSubsetMap.find(std::string(name));
    }
    cFloorTilePiece *const piece = new cFloorTilePiece(triangle, mLevel);
    subset->second.mPieces[*triangle] = cGeometryNodeRef<cFloorTilePiece>(piece);
    mTiles[*triangle] = name;
    mChanged = true;
}

void cFloorThicknessGeometryNode::RemovePiece(const FloorTriangle *triangle)
{
    const auto tile = mTiles.find(*triangle);
    if (tile == mTiles.end()) return;
    const std::string &name = tile->second; // used until mTiles drops the tile below
    // Neither find can miss: every tile in mTiles has its piece in the subset of its name (AddPiece keeps that).
    cFloorThicknessSubset &subset = mSubsetMap.find(name)->second;
    subset.mPieces.erase(subset.mPieces.find(*triangle));
    if (subset.mPieces.empty()) mSubsetMap.erase(name);
    mTiles.erase(*triangle);
    mChanged = true;
}

// ---- the build ----
void cFloorThicknessGeometryNode::ToggleEdges(const FloorTriangle *triangle)
{
    const worlditer::TileCoordQuadrant tile = TileOf(*triangle, mLevel);
    worlditer::TileTriangle edges;
    edges.Construct(&tile);
    for (; !edges.Done(); ++edges.index) {
        FloorEdge ends, edge;
        edges.Edge(ends.point);
        OrderEdge(&edge, &ends);
        const auto found = mEdges.find(edge);
        if (found != mEdges.end())
            mEdges.erase(found);
        else
            mEdges.insert(edge);
    }
    edges.Destroy();
}

void cFloorThicknessGeometryNode::Regenerate()
{
    mEdges.clear();
    for (const auto &tile : mTiles) ToggleEdges(&tile.first);
    for (auto &subset : mSubsetMap) BuildSubsetGeometry(&subset.second);
}

void cFloorThicknessGeometryNode::BuildSubsetGeometry(cFloorThicknessSubset *subset)
{
    subset->mVertices.clear();
    subset->mIndices.clear();
    for (const auto &piece : subset->mPieces) {
        const worlditer::TileCoordQuadrant tile = TileOf(piece.first, mLevel);
        AppendPiece(subset, &tile, piece.second.mPtr);
    }
}

void cFloorThicknessGeometryNode::AppendPiece(cFloorThicknessSubset *subset, const worlditer::TileCoordQuadrant *tile,
                                              const cFloorTilePiece *piece)
{
    // ORIGINAL-BUG: 0x2f3e50 keeps the vertex base in 16 bits, so a subset past 65536 vertices wraps.
    uint32_t base = uint16_t(subset->mVertices.size());
    worlditer::TileTriangle edges;
    edges.Construct(tile);
    for (int32_t i = 0; !edges.Done(); ++edges.index, ++i) {
        FloorEdge ends, edge;
        edges.Edge(ends.point);
        OrderEdge(&edge, &ends);
        if (mEdges.find(edge) == mEdges.end()) continue;
        for (int32_t v = 0; v < 4; ++v) subset->mVertices.push_back(piece->mVertices[i][v]);
        // ORIGINAL-BUG: 0x2f3e50 truncates each rebased index to 16 bits.
        for (int32_t k = 0; k < 6; ++k) subset->mIndices.push_back(uint16_t(piece->mIndices[i][k] + base));
        base += 4;
    }
    edges.Destroy();
}

void cFloorThicknessGeometryNode::BuildSubsets(int32_t *vertexBase, int32_t *indexBase)
{
    uint32_t elementIndex = 0;
    for (const auto &subset : mSubsetMap)
        AddSubset(subset.first.c_str(), &subset.second, &elementIndex, vertexBase, indexBase);
    mRenderInfo.mElementCount = elementIndex;
}

void cFloorThicknessGeometryNode::AddSubset(const char *name, const cFloorThicknessSubset *subset, uint32_t *elementIndex,
                                            int32_t *vertexBase, int32_t *indexBase)
{
    BoundBox box{{FLT_MAX, FLT_MAX, FLT_MAX}, {-FLT_MAX, -FLT_MAX, -FLT_MAX}};
    for (const FloorThicknessVertex &v : subset->mVertices) // + 0.0f turns -0 into +0
        box.Extend(Vec3{v.pos[0] + 0.0f, v.pos[1] + 0.0f, v.pos[2] + 0.0f});
    if (box.min.x > box.max.x || box.min.y > box.max.y || box.min.z > box.max.z) box = BoundBox{};

    const int32_t vertexCount = int32_t(subset->mVertices.size());
    const int32_t indexCount = int32_t(subset->mIndices.size());
    if (vertexCount <= 0 || indexCount <= 0) return;

    cGeometryNodeCell nameCell;
    nGZSceneGraph::MakeNameCell(&nameCell.mCell, name);
    {
        cGeometryNodeCell pair;
        pair.mCell.ConstructCopy(&nameCell.mCell);
        mSubsets.emplace(nGZSceneGraph::CellCopy{&pair.mCell}, *elementIndex);
    }
    AddElement(name, *elementIndex, *vertexBase, *indexBase, vertexCount, indexCount, &box);
    *vertexBase += vertexCount;
    *indexBase += indexCount;
    ++*elementIndex;
}

void cFloorThicknessGeometryNode::AddElement(const char *name, uint32_t elementIndex, uint32_t vertexBase,
                                             uint32_t indexBase, uint32_t vertexCount, uint32_t indexCount,
                                             const BoundBox *box)
{
    nGZSceneGraph::cGeometryNodeElement element;
    {
        cGeometryNodeCell cell;
        nGZSceneGraph::MakeNameCell(&cell.mCell, name);
        element.mName.mCell.Assign(&cell.mCell.mValue);
    }
    element.mVertexCount = vertexCount;
    element.mPrimitiveCount = indexCount / 3;
    element.mDrawOrder = 0xffffffff;
    element.mVertexFormat = mFormat.mPtr;
    element.mPrepared = 0;
    std::memcpy(&element.mBox, box, sizeof *box);
    element.mGroup = elementIndex;
    element.mPrimitiveType = 3;
    element.mFirstIndex = indexBase;
    element.mBaseVertex = vertexBase;
    element.mStateBlockBaseVertex = vertexBase;
    element.mStride0 = kVertexStride;
    element.mStride1 = 0;
    mElements.push_back(element);
    const nGZSceneGraph::cGeometryNodeRefRecord record{
        nGZSceneGraph::cGeometryNodeCopiedRef<cIGZUnknown>(mFormat.mPtr), vertexCount, vertexBase, vertexBase};
    mRecords.push_back(record);
}

void cFloorThicknessGeometryNode::BuildArrays(int32_t vertexCount, int32_t indexCount)
{
    try {
        auto *const device = nGZGraphic4::GetCurrentDeviceCached();
        if (!device || !device->IsDeviceReady()) return;
        if (!ResetDeviceState(false, false))
            throw static_cast<const char *>("Failed initialization of sw vertex declaration!");

        cIGZCOM *com = GZCOM();
        mVertexArray.Reset();
        com->GetClassObject(kComponentArrayClass, kComponentArrayIid, reinterpret_cast<void **>(&mVertexArray.mPtr));
        auto *const vertices = reinterpret_cast<cIStaticVertexArray *>(mVertexArray.mPtr);
        if (!vertices->Create(device, uint32_t(vertexCount) * kVertexStride, kArrayKind))
            throw static_cast<const char *>("Failed initialization of vertex component array!");
        uint8_t *cursor = static_cast<uint8_t *>(vertices->Lock(1, 0, 0));
        for (const auto &subset : mSubsetMap) CopyVertices(&cursor, &subset.second.mVertices);
        vertices->Unlock();

        com = GZCOM();
        mIndexArray.Reset();
        com->GetClassObject(kIndexArrayClass, kIndexArrayIid, reinterpret_cast<void **>(&mIndexArray.mPtr));
        auto *const indices = reinterpret_cast<cIStaticVertexArray *>(mIndexArray.mPtr);
        if (!indices->Create(device, uint32_t(indexCount) * 2, kArrayKind))
            throw static_cast<const char *>("Failed initialization of vertex index array!");
        uint8_t *indexCursor = static_cast<uint8_t *>(indices->Lock(1, 0, 0));
        for (const auto &subset : mSubsetMap) CopyIndices(&indexCursor, &subset.second.mIndices);
        indices->Unlock();
        ValidateIndices();
    } catch (const char *) { // the original catches char * only
        cGeometryNode::Reset();
    }
}

void cFloorThicknessGeometryNode::CopyIndices(uint8_t **cursor, const std::vector<uint16_t> *indices)
{
    const size_t bytes = indices->size() * sizeof(uint16_t);
    if (!bytes) return;
    std::memcpy(*cursor, indices->data(), bytes);
    *cursor += bytes;
}

void cFloorThicknessGeometryNode::CopyVertices(uint8_t **cursor, const std::vector<FloorThicknessVertex> *vertices)
{
    nGZGraphic4::cIVertexFormat *const format = mFormat.mPtr;
    format->GetTotalElementCount(); // result unused; the call is kept for any side effect, as the original makes it
    nGZGraphic4::cVertexElement position, normal, texcoord;
    format->FindElementAny(&position, kPositionUsage, 0);
    format->FindElementAny(&normal, kNormalUsage, 0);
    format->FindElementAny(&texcoord, kTexCoordUsage, 0);
    const uint32_t positionAt = format->GetElementOffset(0, position.position);
    const uint32_t normalAt = format->GetElementOffset(0, normal.position);
    const uint32_t texcoordAt = format->GetElementOffset(0, texcoord.position);
    for (const FloorThicknessVertex &v : *vertices) {
        std::memcpy(*cursor + positionAt, v.pos, sizeof v.pos);
        std::memcpy(*cursor + normalAt, v.normal, sizeof v.normal);
        std::memcpy(*cursor + texcoordAt, v.uv, sizeof v.uv);
        *cursor += kVertexStride;
    }
}

void cFloorThicknessGeometryNode::ValidateIndices()
{
    auto *const indices = reinterpret_cast<cIStaticVertexArray *>(mIndexArray.mPtr);
    auto *const vertices = reinterpret_cast<cIStaticVertexArray *>(mVertexArray.mPtr);
    const uint32_t count = indices->GetSize() >> 1;
    const uint32_t vertexCount = vertices->GetSize() / kVertexStride;
    // mElements is not empty here: the only caller, BuildArrays, runs after the elements are added.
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
        // ORIGINAL-BUG: 0x2f5170 range-checks the rebased index truncated to 16 bits.
        if (int32_t(uint16_t(lock[i] + base)) >= int32_t(vertexCount)) {
            indices->Unlock();
            throw static_cast<const char *>("Index out of range in software index buffer.\n");
        }
    }
    indices->Unlock();
}

// ---- the hook adapters ----
using A = cFloorThicknessGeometryNodeAdapters;

cFloorTilePiece *__fastcall A::PieceConstruct(cFloorTilePiece *self, void *, const FloorTriangle *triangle, int32_t level)
{
    return ::new (self) cFloorTilePiece(triangle, level);
}
cFloorTilePiece *__fastcall A::PieceDeletingDestruct(cFloorTilePiece *self, void *, uint32_t flags)
{
    self->cFloorTilePiece::~cFloorTilePiece();
    if (flags & 1) ::operator delete(self, cFloorTilePiece::kSize);
    return self;
}
cFloorThicknessGeometryNode *__fastcall A::Construct(Self *self, void *, uint32_t)
{
    return ::new (self) cFloorThicknessGeometryNode;
}
void __fastcall A::Destruct(Self *self, void *) { self->cFloorThicknessGeometryNode::~cFloorThicknessGeometryNode(); }
cFloorThicknessGeometryNode *__fastcall A::DeletingDestruct(Self *self, void *, uint32_t flags)
{
    self->cFloorThicknessGeometryNode::~cFloorThicknessGeometryNode();
    if (flags & 1) ::operator delete(self, cFloorThicknessGeometryNode::kSize);
    return self;
}
bool __fastcall A::QueryInterface(Self *self, void *, uint32_t iid, void **out)
{
    return self->cFloorThicknessGeometryNode::QueryInterface(iid, out);
}
void __fastcall A::Rebuild(Self *self, void *) { self->cFloorThicknessGeometryNode::Rebuild(); }
cPersistTypeInfo *__fastcall A::GetTypeInfo(void *face, void *, cPersistTypeInfo *out)
{
    *out = FromFace(face, kPersistOffset)->cFloorThicknessGeometryNode::GetTypeInfo();
    return out;
}
void __fastcall A::Write(void *face, void *, ifaces::cIGZPersistWriter *writer)
{
    FromFace(face, kPersistOffset)->cFloorThicknessGeometryNode::Write(writer);
}
void __fastcall A::Initialize(void *face, void *)
{
    FromFace(face, kFaceOffset)->cFloorThicknessGeometryNode::Initialize();
}
void __fastcall A::AddTiles(void *face, void *, const FloorTileMask *tiles, const char *name)
{
    FromFace(face, kFaceOffset)->cFloorThicknessGeometryNode::AddTiles(tiles, name);
}
void __fastcall A::RemoveTiles(void *face, void *, const FloorTileMask *tiles)
{
    FromFace(face, kFaceOffset)->cFloorThicknessGeometryNode::RemoveTiles(tiles);
}
void __fastcall A::Clear(void *face, void *)
{
    FromFace(face, kFaceOffset)->cFloorThicknessGeometryNode::Clear();
}
void __fastcall A::Update(void *face, void *)
{
    FromFace(face, kFaceOffset)->cFloorThicknessGeometryNode::Update();
}
void __fastcall A::BuildSubsets(Self *self, void *, int32_t *vertexBase, int32_t *indexBase)
{
    self->BuildSubsets(vertexBase, indexBase);
}
void __fastcall A::BuildArrays(Self *self, void *, int32_t vertexCount, int32_t indexCount)
{
    self->BuildArrays(vertexCount, indexCount);
}
void __fastcall A::Regenerate(Self *self, void *) { self->Regenerate(); }
void __fastcall A::BuildSubsetGeometry(Self *self, void *, cFloorThicknessSubset *subset)
{
    self->BuildSubsetGeometry(subset);
}
void __fastcall A::AddSubset(Self *self, void *, const char *name, const cFloorThicknessSubset *subset,
                             uint32_t *elementIndex, int32_t *vertexBase, int32_t *indexBase)
{
    self->AddSubset(name, subset, elementIndex, vertexBase, indexBase);
}
void __fastcall A::AddElement(Self *self, void *, const char *name, uint32_t elementIndex, uint32_t vertexBase,
                              uint32_t indexBase, uint32_t vertexCount, uint32_t indexCount, const BoundBox *box)
{
    self->AddElement(name, elementIndex, vertexBase, indexBase, vertexCount, indexCount, box);
}
void __fastcall A::AppendPiece(Self *self, void *, cFloorThicknessSubset *subset,
                               const worlditer::TileCoordQuadrant *tile, const cFloorTilePiece *piece)
{
    self->AppendPiece(subset, tile, piece);
}
void __fastcall A::CopyIndices(Self *self, void *, uint8_t **cursor, const std::vector<uint16_t> *indices)
{
    self->CopyIndices(cursor, indices);
}
void __fastcall A::CopyVertices(Self *self, void *, uint8_t **cursor, const std::vector<FloorThicknessVertex> *vertices)
{
    self->CopyVertices(cursor, vertices);
}
void __fastcall A::RemovePiece(Self *self, void *, const FloorTriangle *triangle) { self->RemovePiece(triangle); }
void __fastcall A::AddPiece(Self *self, void *, const FloorTriangle *triangle, const char *name)
{
    self->AddPiece(triangle, name);
}
void __fastcall A::ToggleEdges(Self *self, void *, const FloorTriangle *triangle) { self->ToggleEdges(triangle); }
void __fastcall A::ValidateIndices(Self *self, void *) { self->ValidateIndices(); }

} // namespace nTSSG
