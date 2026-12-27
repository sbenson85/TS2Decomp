// nTSSG::cFloorGeometryNode (lane 261208q): the constructor, destructor and slots. Layout and faces:
// src/sg/cFloorGeometryNode.h; the builders (the collision shape, the elements, the device buffers, the tiles):
// src/sg/cFloorGeometryBuild.cpp.
#include "sg/cFloorGeometryNode.h"

#include "game/game.h"
#include "game/original.h"
#include "gz/GraphicServices.h" // GetCurrentDeviceCached, the formats and declarations managers
#include "gz/cDeviceDX.h"
#include "gz/cDeviceStateDX.h"
#include "gz/cEventFaces.h" // nGZEvent::NullEventVTable
#include "gz/cSurfaceDX.h"
#include "gz/cVertexArrayDX.h"
#include "ifaces/cIGZPersistReader.h"
#include "ifaces/cIGZPersistWriter.h"
#include "misc/SmallVirtuals.h" // cNullEvent
#include "rz/StaticGetters.h"   // GetWorldDB
#include "rz/StaticGetters2.h"  // ServiceCell
#include "sg/cIGeometryRender.h"
#include "sg/cObjectGraphNodeImpl.h" // NewTypeName
#include "sg/cShape.h"               // MakeNameCell
#include "sg/cTerrainGeometryData.h" // TriangleSetOf
#include "compgeom/TriangleSet.h"
#include "simantics/SimGeometry.h"   // TileCentre
#include "world/WorldHeights.h"      // GroundHeightAt
#include "world/WorldService.h"      // CachedWorldDB
#include "world/cWorldDB.h"

#include <cstring>
#include <new>

namespace nTSSG {

using nGZSceneGraph::cGeometryNode;
using nGZSceneGraph::cGeometryRenderContext;

static_assert(sizeof(cFloorGeometryNode) == cFloorGeometryNode::kSize, "cFloorGeometryNode size");
static_assert(offsetof(cFloorGeometryNode, mRaised) == 0x130, "raised");
static_assert(offsetof(cFloorGeometryNode, mLevel) == 0x134, "level");
static_assert(offsetof(cFloorGeometryNode, mThick) == 0x138, "thick");
static_assert(offsetof(cFloorGeometryNode, mTilesChanged) == 0x139, "tiles changed");
static_assert(offsetof(cFloorGeometryNode, mSubsetsChanged) == 0x13b, "subsets changed");
static_assert(offsetof(cFloorGeometryNode, mFormat) == 0x13c, "format");
static_assert(offsetof(cFloorGeometryNode, mSubsetMap) == 0x140, "subsets");
static_assert(offsetof(cFloorGeometryNode, mTiles) == 0x148, "tiles");
static_assert(offsetof(cFloorGeometryNode, mShape) == 0x150, "shape");
static_assert(offsetof(cFloorGeometryNode, mChangedTriangles) == 0x154, "changed triangles");
static_assert(offsetof(cFloorGeometryNode, mDeclaration) == 0x15c, "declaration");
static_assert(offsetof(cFloorGeometryNode, mDynamic) == 0x160, "dynamic");
static_assert(offsetof(cFloorGeometryNode, mIndexBase) == 0x164, "index base");
static_assert(offsetof(cFloorGeometryNode, mGrid) == 0x168, "grid");
static_assert(offsetof(cFloorGeometryNode, mTexcoords) == 0x174, "texcoords");
static_assert(offsetof(cFloorGeometryNode, mColumnStride) == 0x180, "column stride");
static_assert(offsetof(cFloorGeometryNode, mMinZ) == 0x188, "min z");
static_assert(offsetof(cFloorGeometryNode, mMaxZ) == 0x18c, "max z");
static_assert(offsetof(cFloorSubset, mFirstVertex) == 0x18, "subset first vertices");
static_assert(offsetof(cFloorSubset, mFree) == 0x20, "subset free list");
static_assert(offsetof(cFloorSubset, mLifted) == 0x2d, "subset lifted");
static_assert(offsetof(cFloorSubset, mOrientation) == 0x2e, "subset orientation");

namespace {
constexpr uint32_t kPositionUsage = 0x5b830781; // the format's elements: the position (type 2, three floats)
constexpr uint32_t kNormalUsage = 0x3b83078b;   // the normal (type 2)
constexpr uint32_t kTexCoordUsage = 0xbb8307ab; // two texture coordinates (type 1, two floats each)
constexpr float kRaisedDrop = 0.15f;            // 0xdb7094: a raised floor's heights this much lower
constexpr float kLift = 0.75f;                  // 0xdac534: a lifted subset drawn this much higher

// The quadrants of a tile mask (bits 1, 2, 4, 8) as triangle keys.
template <class Fn> void ForEachQuadrant(const FloorTileMask *tile, Fn fn)
{
    for (int32_t quadrant = 0; quadrant < 4; ++quadrant)
        if (tile->mask & (1u << quadrant)) fn(FloorTriangle{tile->x, tile->y, quadrant});
}
} // namespace

// ---- construction ----
// User-provided (not defaulted): MSVC gives the virtual bases their vtordisps only then.
cFloorGeometryNode::cFloorGeometryNode() {}
cFloorGeometryNode::~cFloorGeometryNode() {}

cIFloorGeometryNode *__cdecl cFloorGeometryNode::Create()
{
    return static_cast<cIFloorGeometryNode *>(new cFloorGeometryNode);
}

// ---- cIGZUnknown ----
bool cFloorGeometryNode::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid == cIFloorGeometryNode::kIid) {
        cIFloorGeometryNode *const face = this;
        *out = face;
        face->AddRef();
        return true;
    }
    return cGeometryNode::QueryInterface(iid, out);
}

// ---- cIGeometryNode ----
void cFloorGeometryNode::Rebuild()
{
    if (!mThick) BuildShape();
    RebuildIndices();
    mSubsets.clear();
    mElements.clear();
    mRecords.clear();
    if (!mDynamic) {
        mIndexArray.Reset();
        mVertexArray.Reset();
        mSecondStreamArray.Reset();
        ReleaseElementResources();
    }
    BuildElements();
    if (!mDynamic && !mSubsetMap.empty()) MakeDeviceBuffers();
    nGZEvent::cNullEvent event;
    NotifyListeners(kBuiltEvent, 0, &event);
    AskListeners(kBuiltQuery, 0, &event);
}

// ---- the persist face ----
void cFloorGeometryNode::Read(ifaces::cIGZPersistReader *reader)
{
    cPersistTypeInfo info{};
    reader->ReadTypeInfo(&info);
    cGeometryNode::Read(reader);
    if (info.mName) info.mName->Release();
}

cPersistTypeInfo cFloorGeometryNode::GetTypeInfo()
{
    cPersistTypeInfo info;
    info.mName = nGZSceneGraph::NewTypeName("cFloorGeometryNode");
    info.mTypeId = kTypeId;
    info.mVersion = kVersion;
    return info;
}

void cFloorGeometryNode::Write(ifaces::cIGZPersistWriter *writer)
{
    {
        cPersistTypeInfo info = cFloorGeometryNode::GetTypeInfo();
        writer->WriteTypeInfo(&info);
        if (info.mName) info.mName->Release();
    }
    cGeometryNode::Write(writer);
}

// ---- cIGeometryRender ----
bool cFloorGeometryNode::IsSupported(uint32_t what)
{
    if (!mDynamic) return cGeometryNode::IsSupported(what);
    if (!mDeclaration.mPtr || !mDeclaration.mPtr->IsCreated()) {
        auto *const manager =
            static_cast<nGZGraphic4::cIVertexDeclarationsManagerDX *>(nGZGraphic4::GetVertexDeclarationsManagerCached());
        mDeclaration.Reset();
        manager->GetDeclaration(nGZGraphic4::GetCurrentDeviceCached(), mFormat.mPtr, &mDeclaration.mPtr);
    }
    return mDeclaration.mPtr && mDeclaration.mPtr->IsCreated();
}

void cFloorGeometryNode::Begin(uint32_t index, cGeometryRenderContext *context, uint32_t first)
{
    if (!mDynamic) {
        cGeometryNode::Begin(index, context, first);
        return;
    }
    const nGZSceneGraph::cGeometryNodeElement &element = mElements[index];
    context->mDevice->DrawIndexedPrimitive(element.mPrimitiveType, element.mPrimitiveCount, int32_t(first), 0,
                                           element.mVertexCount, mIndexBase);
}

uint32_t cFloorGeometryNode::Render(uint32_t index, cGeometryRenderContext *context, uint8_t hardware, uint32_t flag)
{
    if (!mDynamic) return cGeometryNode::Render(index, context, hardware, flag);
    nGZGraphic4::cIDynamicVertexArray *const vertices = hardware ? context->mVertices : context->mVerticesB;
    nGZGraphic4::cIDynamicVertexArray *const indices = hardware ? context->mIndices : context->mIndicesB;
    vertices->GetCapacity(); // both asked and the answers dropped
    indices->GetCapacity();
    const nGZSceneGraph::cGeometryNodeElement &element = mElements[index];
    std::map<std::string, cFloorSubset, cGeometryNameLess>::const_iterator found;
    {
        const std::string key(element.mName.mCell.GetText());
        found = mSubsetMap.find(key);
    }
    if (found == mSubsetMap.end()) return 0xffffffff;
    const cFloorSubset &subset = found->second;
    const uint32_t vertexCount = uint32_t(subset.mVertices.size());
    const uint32_t indexCount = uint32_t(subset.mIndices.size());
    const uint32_t firstVertex = vertices->Reserve(kVertexStride, vertexCount);
    const uint32_t firstIndex = indices->Reserve(2, indexCount);
    uint8_t *const out = static_cast<uint8_t *>(vertices->Lock(1, 0, 0));
    if (!subset.mLifted) {
        std::memcpy(out, subset.mVertices.data(), vertexCount * sizeof(FloorVertex));
    } else {
        // The vertex fields placed where the format puts them, the position lifted.
        nGZGraphic4::cIVertexFormat *const format = mFormat.mPtr;
        const uint32_t posAt = format->GetOffsetAny(kPositionUsage, 0);
        const uint32_t normalAt = format->GetOffsetAny(kNormalUsage, 0);
        const uint32_t uv0At = format->GetOffsetAny(kTexCoordUsage, 0);
        const uint32_t uv1At = format->GetOffsetAny(kTexCoordUsage, 1);
        for (uint32_t i = 0; i < vertexCount; ++i) {
            const FloorVertex &v = subset.mVertices[i];
            uint8_t *const at = out + i * kVertexStride;
            const float pos[3] = {v.pos[0], v.pos[1], v.pos[2] + kLift};
            std::memcpy(at + posAt, pos, sizeof pos);
            std::memcpy(at + normalAt, v.normal, sizeof v.normal);
            std::memcpy(at + uv0At, v.uv0, sizeof v.uv0);
            std::memcpy(at + uv1At, v.uv1, sizeof v.uv1);
        }
    }
    vertices->Unlock();
    std::memcpy(indices->Lock(1, 0, 0), subset.mIndices.data(), indexCount * sizeof(uint16_t));
    indices->Unlock();
    context->mState->SetVertexDeclaration(mDeclaration.mPtr);
    context->mState->SetStreamSource(0, vertices, kVertexStride, 0);
    context->mState->SetIndices(indices);
    context->mDevice->DrawIndexedPrimitive(element.mPrimitiveType, element.mPrimitiveCount, int32_t(firstVertex), 0,
                                           element.mVertexCount, firstIndex);
    mIndexBase = firstIndex;
    return firstVertex;
}

// ---- cITerrainData ----
void cFloorGeometryNode::GetGrid(const float **vertices, const float **normals, const float **texcoords,
                                 int32_t *columnStride, int32_t *rowStride)
{
    if (vertices && !mGrid.empty()) *vertices = &mGrid.data()->x;
    if (normals) *normals = nullptr;
    if (texcoords && !mTexcoords.empty()) *texcoords = &mTexcoords.data()->u;
    *columnStride = mColumnStride;
    *rowStride = mRowStride;
}

void cFloorGeometryNode::GetCellsBound(const int32_t *cells, nGZCompGeom::BoundBox *bound)
{
    bound->min = nGZCompGeom::Vec3{float(cells[0]), float(cells[1]), mMinZ};
    bound->max = nGZCompGeom::Vec3{float(cells[2]), float(cells[3]), mMaxZ};
}

void cFloorGeometryNode::GetBound(nGZCompGeom::BoundBox *bound) { *bound = mRenderInfo.mBox; }

// ---- cIFloorGeometryNode ----
void cFloorGeometryNode::Initialize(bool raised)
{
    mRaised = raised;
    if (!mFormat.mPtr) {
        using nGZGraphic4::cIVertexFormatsManager;
        static_cast<cIVertexFormatsManager *>(nGZGraphic4::GetVertexFormatsManagerCached())->BeginFormat();
        static_cast<cIVertexFormatsManager *>(nGZGraphic4::GetVertexFormatsManagerCached())
            ->AddElement(0, 2, kPositionUsage, 0);
        static_cast<cIVertexFormatsManager *>(nGZGraphic4::GetVertexFormatsManagerCached())
            ->AddElement(0, 2, kNormalUsage, 0);
        static_cast<cIVertexFormatsManager *>(nGZGraphic4::GetVertexFormatsManagerCached())
            ->AddElement(0, 1, kTexCoordUsage, 0);
        static_cast<cIVertexFormatsManager *>(nGZGraphic4::GetVertexFormatsManagerCached())
            ->AddElement(0, 1, kTexCoordUsage, 1);
        auto *const manager = static_cast<cIVertexFormatsManager *>(nGZGraphic4::GetVertexFormatsManagerCached());
        mFormat.Reset();
        manager->EndFormat(&mFormat.mPtr);
    }
    cGeometryNode::Reset();
    StoreWorldBounds(worldsvc::CachedWorldDB());
    mMinZ = mRenderInfo.mBox.min.z;
    mMaxZ = mRenderInfo.mBox.max.z;
}

// The world's bounds as the render info's box, the min x, min y, bottom, then max x, max y, top, each asked of the world
// in that order; the box record made once and given them.
void cFloorGeometryNode::StoreWorldBounds(nTSWorld::cIWorldDB *world)
{
    nGZCompGeom::BoundBox &box = mRenderInfo.mBox;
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

void cFloorGeometryNode::InitializeDefault() { Initialize(false); }

void cFloorGeometryNode::SetGrid(int32_t level, int32_t width, int32_t height)
{
    mLevel = level;
    if (level == 0) return;
    const uint32_t count = uint32_t((width + 1) * (height + 1) * 2);
    mGrid.resize(count);
    mTexcoords.resize(count);
    mRowStride = 2;
    mColumnStride = (height + 1) * 2;
    // This one asks the other world cache (0x20e0b2, cell 0x10cc298), not the floor's usual 0x10cc45c.
    nTSWorld::cIWorldDB *const world = static_cast<nTSWorld::cIWorldDB *>(GetWorldDB());
    const int32_t x0 = world->GetMinX();
    const int32_t y0 = world->GetMinY();
    for (int32_t j = 0; j <= height; ++j) {
        for (int32_t i = 0; i <= width; ++i) {
            const int32_t at = 2 * j + mColumnStride * i;
            mGrid[at] = FloorGridPoint(float(x0 + i), float(y0 + j), 0.0f);
            if (j < height && i < width)
                mGrid[at + 1] = FloorGridPoint(float(x0 + i) + 0.5f, float(y0 + j) + 0.5f, 0.0f);
        }
    }
}

void cFloorGeometryNode::SetThickness(bool thick)
{
    mThick = thick;
    if (thick) {
        BuildThickShape();
    } else {
        CompactSubsets();
        Rebuild();
    }
}

void cFloorGeometryNode::AddTiles(const FloorTileMask *tiles, const char *name, uint32_t orientation)
{
    ForEachQuadrant(tiles, [&](const FloorTriangle &t) { AddTile(&t, name, orientation); });
}

void cFloorGeometryNode::RemoveTiles(const FloorTileMask *tiles)
{
    ForEachQuadrant(tiles, [&](const FloorTriangle &t) { RemoveTile(&t); });
}

void cFloorGeometryNode::SetTileHeight(const int32_t *corner, float height)
{
    const int32_t x = corner[0], y = corner[1], level = corner[2];
    if (mRaised) height -= kRaisedDrop;
    // The eight triangles that have the corner as a tile corner (each triangle's first two vertices are its tile
    // corners). The vertex written alternates with the list position (first, second, first, ...), not the quadrant.
    const FloorTriangle around[8] = {{x - 1, y - 1, 1}, {x - 1, y - 1, 2}, {x, y - 1, 0}, {x, y - 1, 1},
                                     {x, y, 3},         {x, y, 0},         {x - 1, y, 2}, {x - 1, y, 3}};
    for (int32_t i = 0; i < 8; ++i) {
        const FloorTriangle &k = around[i];
        const auto tile = mTiles.find(k);
        if (tile == mTiles.end()) continue;
        // The subset and the triangle's entry are assumed present (they always are in valid states).
        cFloorSubset &subset = mSubsetMap.lower_bound(tile->second)->second;
        const uint32_t first = subset.mFirstVertex.find(k)->second;
        subset.mVertices[first + (i & 1)].pos[2] = height;
        mHeightsChanged = true;
    }
    if (!mGrid.empty()) mGrid[mColumnStride * x + mRowStride * y].z = height;

    // The four tiles around the corner: their centres to the ground's height.
    const int32_t tiles[4][2] = {{x - 1, y - 1}, {x, y - 1}, {x, y}, {x - 1, y}};
    for (const auto &xy : tiles) {
        const int32_t t[3] = {xy[0], xy[1], level};
        float centre[3];
        simgeom::TileCentre(centre, t);
        // The ground height reads the centre as a world point: its z float's bits as the level word.
        nTSWorld::WorldPoint at;
        static_assert(sizeof at == sizeof centre);
        std::memcpy(&at, centre, sizeof at);
        float ground = float(worldheights::GroundHeightAt(&at));
        if (mRaised) ground -= kRaisedDrop;
        if (!mGrid.empty() && t[0] >= 0 && t[1] >= 0) mGrid[mRowStride * t[1] + mColumnStride * t[0] + 1].z = height;
        for (int32_t quadrant = 0; quadrant < 4; ++quadrant) {
            const FloorTriangle k{t[0], t[1], quadrant};
            const auto tile = mTiles.find(k);
            if (tile == mTiles.end()) continue;
            cFloorSubset &subset = mSubsetMap.lower_bound(tile->second)->second;
            const uint32_t first = subset.mFirstVertex.find(k)->second;
            subset.mVertices[first + 2].pos[2] = ground;
        }
    }

    if (mThick) {
        nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
        const int32_t w = world->GetWidth();
        const int32_t h = world->GetHeight();
        const nGZCompGeom::Vec3 point{float(x), float(y), height};
        cTerrainGeometryData::TriangleSetOf(mShape.mPtr)->SetVertex(uint16_t((h + 1) * x + y), &point);
        const int32_t below = ((x - 1) * h + y) * 2;
        const int32_t here = (x * h + y) * 2;
        if (x > 0 && y > 0) {
            mChangedTriangles.insert(below - 2);
            mChangedTriangles.insert(below - 1);
        }
        if (x < w && y < h) {
            mChangedTriangles.insert(here);
            mChangedTriangles.insert(here + 1);
        }
        if (y > 0 && x < w) mChangedTriangles.insert(here - 2);
        if (x > 0 && y < h) mChangedTriangles.insert(below + 1);
    }
}

void cFloorGeometryNode::Clear()
{
    mTilesChanged = false;
    mHeightsChanged = false;
    mSubsetsChanged = false;
    mSubsetMap.clear();
    mTiles.clear();
    cGeometryNode::Reset();
    ReleaseElementResources();
}

void cFloorGeometryNode::Update()
{
    if (mThick && !mChangedTriangles.empty()) {
        cTerrainGeometryData::TriangleSetOf(mShape.mPtr)->Refit(0);
        mChangedTriangles.clear();
    }
    if (mTilesChanged || mHeightsChanged) {
        Rebuild();
        mTilesChanged = false;
        mHeightsChanged = false;
        mSubsetsChanged = false; // (only cleared by a rebuild; on its own it rebuilds nothing)
    }
}

void cFloorGeometryNode::MarkTilesChanged(const std::vector<FloorTileMask> *tiles)
{
    std::set<std::string, cGeometryNameLess> names;
    for (const FloorTileMask &tile : *tiles) {
        ForEachQuadrant(&tile, [&](const FloorTriangle &t) {
            const auto found = mTiles.find(t);
            if (found != mTiles.end() && !found->second.empty()) names.insert(found->second);
        });
    }
    for (const std::string &name : names) {
        ServiceCell cell;
        nGZSceneGraph::MakeNameCell(&cell, name.c_str());
        const auto subset = mSubsets.lower_bound(cell.mValue);
        if (subset != mSubsets.end() && subset->first.mCell.mValue == cell.mValue && subset->second < mElements.size())
            mElements[subset->second].mPrepared |= 0x100;
        cell.Close();
    }
}

void cFloorGeometryNode::ClearChanged()
{
    for (nGZSceneGraph::cGeometryNodeElement &element : mElements) element.mPrepared &= 0xff;
}

// ---- the hook adapters ----
cFloorGeometryNode *__fastcall cFloorGeometryNodeAdapters::Construct(Self *self, void *, uint32_t)
{
    return ::new (self) cFloorGeometryNode;
}
void __fastcall cFloorGeometryNodeAdapters::Destruct(Self *self, void *) { self->cFloorGeometryNode::~cFloorGeometryNode(); }
cFloorGeometryNode *__fastcall cFloorGeometryNodeAdapters::DeletingDestruct(Self *self, void *, uint32_t flags)
{
    self->cFloorGeometryNode::~cFloorGeometryNode();
    if (flags & 1) ::operator delete(self, cFloorGeometryNode::kSize);
    return self;
}
bool __fastcall cFloorGeometryNodeAdapters::QueryInterface(Self *self, void *, uint32_t iid, void **out)
{
    return self->cFloorGeometryNode::QueryInterface(iid, out);
}
void __fastcall cFloorGeometryNodeAdapters::Rebuild(Self *self, void *) { self->cFloorGeometryNode::Rebuild(); }
cPersistTypeInfo *__fastcall cFloorGeometryNodeAdapters::GetTypeInfo(void *face, void *, cPersistTypeInfo *out)
{
    *out = FromFace(face, kPersistOffset)->cFloorGeometryNode::GetTypeInfo();
    return out;
}
void __fastcall cFloorGeometryNodeAdapters::Write(void *face, void *, ifaces::cIGZPersistWriter *writer)
{
    FromFace(face, kPersistOffset)->cFloorGeometryNode::Write(writer);
}
bool __fastcall cFloorGeometryNodeAdapters::IsSupported(void *face, void *, uint32_t what)
{
    return FromFace(face, kRenderOffset)->cFloorGeometryNode::IsSupported(what);
}
void __fastcall cFloorGeometryNodeAdapters::Begin(void *face, void *, uint32_t index, cGeometryRenderContext *context,
                                                  uint32_t first)
{
    FromFace(face, kRenderOffset)->cFloorGeometryNode::Begin(index, context, first);
}
uint32_t __fastcall cFloorGeometryNodeAdapters::Render(void *face, void *, uint32_t index, cGeometryRenderContext *context,
                                                       uint32_t hardware, uint32_t flag)
{
    return FromFace(face, kRenderOffset)->cFloorGeometryNode::Render(index, context, uint8_t(hardware), flag);
}
void __fastcall cFloorGeometryNodeAdapters::GetGrid(void *face, void *, const float **vertices, const float **normals,
                                                    const float **texcoords, int32_t *columnStride, int32_t *rowStride)
{
    FromFace(face, kTerrainOffset)->cFloorGeometryNode::GetGrid(vertices, normals, texcoords, columnStride, rowStride);
}
void __fastcall cFloorGeometryNodeAdapters::GetCellsBound(void *face, void *, const int32_t *cells,
                                                          nGZCompGeom::BoundBox *bound)
{
    FromFace(face, kTerrainOffset)->cFloorGeometryNode::GetCellsBound(cells, bound);
}
void __fastcall cFloorGeometryNodeAdapters::GetBound(void *face, void *, nGZCompGeom::BoundBox *bound)
{
    FromFace(face, kTerrainOffset)->cFloorGeometryNode::GetBound(bound);
}
void __fastcall cFloorGeometryNodeAdapters::Initialize(void *face, void *, uint32_t raised)
{
    FromFace(face, kFaceOffset)->cFloorGeometryNode::Initialize(uint8_t(raised) != 0);
}
void __fastcall cFloorGeometryNodeAdapters::InitializeDefault(void *face, void *)
{
    FromFace(face, kFaceOffset)->cFloorGeometryNode::InitializeDefault();
}
void __fastcall cFloorGeometryNodeAdapters::SetGrid(void *face, void *, int32_t level, int32_t width, int32_t height)
{
    FromFace(face, kFaceOffset)->cFloorGeometryNode::SetGrid(level, width, height);
}
void __fastcall cFloorGeometryNodeAdapters::SetThickness(void *face, void *, uint32_t thick)
{
    FromFace(Adjusted(face), kFaceOffset)->cFloorGeometryNode::SetThickness(uint8_t(thick) != 0);
}
void __fastcall cFloorGeometryNodeAdapters::AddTiles(void *face, void *, const FloorTileMask *tiles, const char *name,
                                                     uint32_t orientation)
{
    FromFace(face, kFaceOffset)->cFloorGeometryNode::AddTiles(tiles, name, orientation);
}
void __fastcall cFloorGeometryNodeAdapters::RemoveTiles(void *face, void *, const FloorTileMask *tiles)
{
    FromFace(face, kFaceOffset)->cFloorGeometryNode::RemoveTiles(tiles);
}
void __fastcall cFloorGeometryNodeAdapters::SetTileHeight(void *face, void *, const int32_t *corner, float height)
{
    FromFace(Adjusted(face), kFaceOffset)->cFloorGeometryNode::SetTileHeight(corner, height);
}
void __fastcall cFloorGeometryNodeAdapters::Clear(void *face, void *) { FromFace(face, kFaceOffset)->cFloorGeometryNode::Clear(); }
void __fastcall cFloorGeometryNodeAdapters::Update(void *face, void *) { FromFace(face, kFaceOffset)->cFloorGeometryNode::Update(); }
cITerrainData *__fastcall cFloorGeometryNodeAdapters::GetTerrainData(void *face, void *)
{
    return FromFace(Adjusted(face), kFaceOffset)->cFloorGeometryNode::GetTerrainData();
}
void __fastcall cFloorGeometryNodeAdapters::MarkTilesChanged(void *face, void *, const std::vector<FloorTileMask> *tiles)
{
    FromFace(face, kFaceOffset)->cFloorGeometryNode::MarkTilesChanged(tiles);
}
void __fastcall cFloorGeometryNodeAdapters::ClearChanged(void *face, void *)
{
    FromFace(Adjusted(face), kFaceOffset)->cFloorGeometryNode::ClearChanged();
}
void __fastcall cFloorGeometryNodeAdapters::BuildShape(Self *self, void *) { self->BuildShape(); }
void __fastcall cFloorGeometryNodeAdapters::BuildElements(Self *self, void *) { self->BuildElements(); }
void __fastcall cFloorGeometryNodeAdapters::MakeDeviceBuffers(Self *self, void *) { self->MakeDeviceBuffers(); }
void __fastcall cFloorGeometryNodeAdapters::CompactSubsets(Self *self, void *) { self->CompactSubsets(); }
void __fastcall cFloorGeometryNodeAdapters::RebuildIndices(Self *self, void *) { self->RebuildIndices(); }
void __fastcall cFloorGeometryNodeAdapters::BuildThickShape(Self *self, void *) { self->BuildThickShape(); }
void __fastcall cFloorGeometryNodeAdapters::ValidateIndices(Self *self, void *) { self->ValidateIndices(); }
void __fastcall cFloorGeometryNodeAdapters::DetailCorners(Self *self, void *, uint32_t orientation,
                                                          const FloorTriangle *triangle, nGZCompGeom::Vec3 *out)
{
    self->DetailCorners(uint16_t(orientation), triangle, out);
}
void __fastcall cFloorGeometryNodeAdapters::RemoveTile(Self *self, void *, const FloorTriangle *triangle)
{
    self->RemoveTile(triangle);
}
void __fastcall cFloorGeometryNodeAdapters::AddTile(Self *self, void *, const FloorTriangle *triangle, const char *name,
                                                    uint32_t orientation)
{
    self->AddTile(triangle, name, orientation);
}

} // namespace nTSSG
