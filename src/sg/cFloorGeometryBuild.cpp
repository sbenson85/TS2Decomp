// nTSSG::cFloorGeometryNode (lane 261208q): the builders: the collision shapes (thin and thick), the elements, the
// device buffers, the index lists and the tiles' triangles.
#include "sg/cFloorGeometryNode.h"

#include "game/game.h"
#include "gz/GraphicServices.h" // GetCurrentDeviceCached
#include "gz/cDeviceDX.h"
#include "gz/cIGZCOM.h"
#include "gz/cVertexArrayDX.h"
#include "rz/StaticGetters.h" // GZCOM
#include "sg/SGLightingReceivers.h"
#include "sg/SgSystemService.h" // GetCachedStateService
#include "sg/cLightMapManager.h"
#include "sg/cShape.h"               // MakeNameCell
#include "sg/cTerrainGeometryData.h" // TriangleSetOf
#include "compgeom/TriangleSet.h"
#include "world/WorldService.h"      // CachedWorldDB
#include "world/WorldTileMath.h"     // WithGroundHeight
#include "world/cWorldDB.h"

#include <cfloat>
#include <cmath>
#include <cstring>
#include <set>
#include <utility>

namespace nTSSG {

using nGZCompGeom::Vec3;
using nGZGraphic4::cIStaticVertexArray;
using nGZSceneGraph::cGeometryNode;
using nGZSceneGraph::cGeometryNodeCell;

namespace {

constexpr uint32_t kTriangleSetClass = 0xfcfe5320;    // the collision triangle set; its interface id is the same
constexpr uint32_t kComponentArrayClass = 0x3bffec52; // the director's static vertex component array
constexpr uint32_t kIndexArrayClass = 0x9bfff0ea;     // and static vertex index array
constexpr uint32_t kComponentArrayIid = 0xfbffec42;
constexpr uint32_t kIndexArrayIid = 0xdbfff0de;
constexpr uint32_t kArrayKind = 3;

constexpr float kLift = 0.75f;       // 0xdac534: how much higher a lifted subset ('s' names) is drawn and collided
constexpr float kRaisedDrop = 0.15f; // 0xdb7094: a raised floor's heights this much lower
constexpr float kHalf = 0.5f;        // 0xd9c694

// A subset whose name starts with 's' is drawn lifted.
bool IsLiftedName(const std::string &name) { return name[0] == 's'; }

cILightMapManager *LightMaps()
{
    return static_cast<cITSSGSystemLightMapSlot *>(GetCachedStateService())->GetLightMapManager();
}

} // namespace

// ---- the collision shape ----
// One triangle set holding every subset's triangles, each subset's vertices in order (three to a triangle).
void cFloorGeometryNode::BuildShape()
{
    uint32_t total = 0;
    for (const auto &entry : mSubsetMap) total += uint32_t(entry.second.mVertices.size());
    if (total == 0) {
        mShape.Reset();
        mBounds.clear();
        mBoundsData = nullptr;
        mBoundsCount = 0;
        return;
    }
    mShape.Reset();
    GZCOM()->GetClassObject(kTriangleSetClass, kTriangleSetClass, reinterpret_cast<void **>(&mShape.mPtr));
    nGZCompGeom::TriangleSet *const set = cTerrainGeometryData::TriangleSetOf(mShape.mPtr);
    set->Resize(total, total / 3);
    uint32_t k = 0;
    for (const auto &entry : mSubsetMap) {
        const std::string &name = entry.first;
        const float lift = IsLiftedName(name) ? kLift : 0.0f;
        for (const FloorVertex &v : entry.second.mVertices) {
            const Vec3 point{v.pos[0] + 0.0f, v.pos[1] + 0.0f, v.pos[2] + 0.0f + lift};
            set->SetVertex(uint16_t(k), &point);
            if (k % 3 == 2) set->SetTriangle(int32_t(k / 3), uint16_t(k - 2), uint16_t(k - 1), uint16_t(k));
            ++k;
        }
    }
    set->Build();
    if (mBounds.empty()) {
        mBounds.resize(1);
        mBoundsCount = 1;
    }
    mBounds[0] = nGZSceneGraph::cGeometryNodeCopiedRef<cIGZUnknown>(mShape.mPtr);
    mBoundsData = mBounds.data();
}

// The thick shape: the lifted subsets' triangles (one vertex per index), then the world's whole ground grid on the
// floor's level, two triangles a cell.
void cFloorGeometryNode::BuildThickShape()
{
    mShape.Reset();
    GZCOM()->GetClassObject(kTriangleSetClass, kTriangleSetClass, reinterpret_cast<void **>(&mShape.mPtr));
    if (mBounds.empty()) {
        mBounds.resize(1);
        mBoundsCount = 1;
    }
    mBounds[0] = nGZSceneGraph::cGeometryNodeCopiedRef<cIGZUnknown>(mShape.mPtr);
    mBoundsData = mBounds.data();

    uint32_t liftedIndices = 0;
    for (const auto &entry : mSubsetMap) {
        const std::string &name = entry.first;
        if (IsLiftedName(name)) liftedIndices += uint32_t(entry.second.mIndices.size());
    }
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    const uint32_t width = uint32_t(world->GetWidth());
    const uint32_t height = uint32_t(world->GetHeight());
    const uint32_t columns = width + 1;
    const uint32_t rows = height + 1;
    nGZCompGeom::TriangleSet *const set = cTerrainGeometryData::TriangleSetOf(mShape.mPtr);
    set->Resize(liftedIndices + columns * rows, liftedIndices / 3 + width * height * 2);

    uint32_t k = 0;
    for (const auto &entry : mSubsetMap) {
        const std::string &name = entry.first;
        if (!IsLiftedName(name)) continue;
        const cFloorSubset &subset = entry.second;
        for (const uint16_t index : subset.mIndices) {
            const float *const p = subset.mVertices[index].pos;
            Vec3 point{p[0] + 0.0f, p[1] + 0.0f, p[2] + 0.0f};
            point.z += kLift;
            set->SetVertex(uint16_t(k), &point);
            if (k % 3 == 2) set->SetTriangle(int32_t(k / 3), uint16_t(k - 2), uint16_t(k - 1), uint16_t(k));
            ++k;
        }
    }

    uint32_t vertex = liftedIndices;
    for (uint32_t i = 0; i < columns; ++i) {
        for (uint32_t j = 0; j < rows; ++j) {
            const nTSWorld::WorldTile tile{int32_t(i), int32_t(j), mLevel, 0, {}};
            float z = world->GetElevation(&tile);
            if (mRaised) z -= kRaisedDrop;
            const Vec3 point{float(i), float(j), z};
            set->SetVertex(uint16_t(vertex++), &point);
        }
    }
    int32_t triangle = int32_t(liftedIndices / 3);
    for (uint32_t x = 0; x < width; ++x) {
        uint32_t a = liftedIndices + x * rows;
        for (uint32_t y = 0; y < height; ++y, ++a) {
            set->SetTriangle(triangle++, uint16_t(a + rows + 1), uint16_t(a + 1), uint16_t(a));
            set->SetTriangle(triangle++, uint16_t(a), uint16_t(a + rows), uint16_t(a + rows + 1));
        }
    }
    set->Build();
}

// ---- the elements ----
// One element per subset (in name order), its box over the subset's (lifted) vertices; the floor's z range from the
// boxes. Dynamic floors draw each subset from the start of the frame's arrays.
void cFloorGeometryNode::BuildElements()
{
    mMinZ = FLT_MAX;
    mMaxZ = -FLT_MAX;
    uint32_t vertexTotal = 0;
    uint32_t indexTotal = 0;
    uint32_t count = 0;
    for (const auto &entry : mSubsetMap) {
        const std::string &name = entry.first;
        const cFloorSubset &subset = entry.second;
        cGeometryNodeCell nameCell;
        nGZSceneGraph::MakeNameCell(&nameCell.mCell, name.c_str());
        {
            cGeometryNodeCell pair; // the inserted pair's key, copied once more into the node
            pair.mCell.ConstructCopy(&nameCell.mCell);
            mSubsets.emplace(nGZSceneGraph::CellCopy{&pair.mCell}, count);
        }

        const float lift = IsLiftedName(name) ? kLift : 0.0f;
        nGZCompGeom::BoundBox box{{FLT_MAX, FLT_MAX, FLT_MAX}, {-FLT_MAX, -FLT_MAX, -FLT_MAX}};
        for (const FloorVertex &v : subset.mVertices)
            box.Extend(Vec3{v.pos[0] + 0.0f, v.pos[1] + 0.0f, v.pos[2] + 0.0f + lift});
        if (box.min.z < mMinZ) mMinZ = box.min.z;
        if (box.max.z > mMaxZ) mMaxZ = box.max.z;

        const uint32_t vertexCount = uint32_t(subset.mVertices.size());
        const uint32_t indexCount = uint32_t(subset.mIndices.size());
        nGZSceneGraph::cGeometryNodeElement element;
        element.mVertexCount = vertexCount;
        element.mPrimitiveCount = indexCount / 3;
        element.mDrawOrder = 0xffffffff;
        element.mVertexFormat = mFormat.mPtr; // not counted
        element.mPrepared = mDynamic ? 1 : 0;
        element.mName.mCell.Assign(&nameCell.mCell.mValue);
        element.mGroup = count;
        element.mPrimitiveType = 3;
        const uint32_t first = mDynamic ? 0 : vertexTotal;
        element.mFirstIndex = mDynamic ? 0 : indexTotal;
        element.mBaseVertex = first;
        element.mStateBlockBaseVertex = first;
        element.mStride0 = kVertexStride;
        element.mStride1 = 0;
        std::memcpy(&element.mBox, &box, sizeof box);
        mElements.push_back(element);

        const nGZSceneGraph::cGeometryNodeRefRecord record{
            nGZSceneGraph::cGeometryNodeCopiedRef<cIGZUnknown>(mFormat.mPtr), vertexCount, first, first};
        mRecords.push_back(record);
        vertexTotal += vertexCount;
        indexTotal += indexCount;
        ++count;
    }
    mRenderInfo.mElementCount = count;
}

// ---- the device buffers ----
void cFloorGeometryNode::MakeDeviceBuffers()
{
    try {
        nGZGraphic4::cIDeviceDX *const device = nGZGraphic4::GetCurrentDeviceCached();
        if (!device || !device->IsDeviceReady()) return;
        if (!ResetDeviceState(false, false)) throw static_cast<const char *>("Failed initialization of sw vertex declaration!");
        uint32_t vertexTotal = 0, indexTotal = 0;
        for (const auto &entry : mSubsetMap) {
            vertexTotal += uint32_t(entry.second.mVertices.size());
            indexTotal += uint32_t(entry.second.mIndices.size());
        }

        cIGZCOM *com = GZCOM();
        mVertexArray.Reset();
        com->GetClassObject(kComponentArrayClass, kComponentArrayIid, reinterpret_cast<void **>(&mVertexArray.mPtr));
        auto *const vertices = reinterpret_cast<cIStaticVertexArray *>(mVertexArray.mPtr);
        if (!vertices->Create(device, vertexTotal * kVertexStride, kArrayKind))
            throw static_cast<const char *>("Failed initialization of vertex component array!");
        uint8_t *vertexLock = static_cast<uint8_t *>(vertices->Lock(1, 0, 0));
        for (const auto &entry : mSubsetMap) {
            const size_t bytes = entry.second.mVertices.size() * sizeof(FloorVertex);
            std::memcpy(vertexLock, entry.second.mVertices.data(), bytes);
            vertexLock += bytes;
        }
        vertices->Unlock();

        com = GZCOM();
        mIndexArray.Reset();
        com->GetClassObject(kIndexArrayClass, kIndexArrayIid, reinterpret_cast<void **>(&mIndexArray.mPtr));
        auto *const indices = reinterpret_cast<cIStaticVertexArray *>(mIndexArray.mPtr);
        if (!indices->Create(device, indexTotal * 2, kArrayKind))
            throw static_cast<const char *>("Failed initialization of vertex index array!");
        uint8_t *indexLock = static_cast<uint8_t *>(indices->Lock(1, 0, 0));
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

void cFloorGeometryNode::ValidateIndices()
{
    auto *const indices = reinterpret_cast<cIStaticVertexArray *>(mIndexArray.mPtr);
    auto *const vertices = reinterpret_cast<cIStaticVertexArray *>(mVertexArray.mPtr);
    const uint32_t count = indices->GetSize() >> 1;
    const uint32_t vertexCount = vertices->GetSize() / kVertexStride;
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
        if (int32_t(uint16_t(lock[i] + base)) >= int32_t(vertexCount)) {
            indices->Unlock();
            throw static_cast<const char *>("Index out of range in software index buffer.\n");
        }
    }
    indices->Unlock();
}

// ---- the subsets' vertex and index lists ----
// Drops each subset's freed triangles, packing the rest in their old order and renumbering their first vertices.
void cFloorGeometryNode::CompactSubsets()
{
    for (auto &entry : mSubsetMap) {
        cFloorSubset &subset = entry.second;
        if (subset.mFree.empty()) continue;
        std::map<int32_t, FloorTriangle> byFirst;
        for (const auto &first : subset.mFirstVertex) byFirst[int32_t(first.second)] = first.first;
        std::vector<FloorVertex> packed;
        packed.reserve(subset.mVertices.size() - 3 * subset.mFree.size());
        uint32_t next = 0;
        for (const auto &old : byFirst) {
            for (int32_t i = 0; i < 3; ++i) packed.push_back(subset.mVertices[old.first + i]);
            subset.mFirstVertex[old.second] = next;
            next += 3;
        }
        subset.mVertices = packed;
        subset.mFree.clear();
    }
}

// Each subset's index list: every vertex in order but those of its freed triangles.
void cFloorGeometryNode::RebuildIndices()
{
    for (auto &entry : mSubsetMap) {
        cFloorSubset &subset = entry.second;
        std::set<int32_t> freed;
        for (const uint32_t first : subset.mFree) {
            freed.insert(int32_t(first));
            freed.insert(int32_t(first + 1));
            freed.insert(int32_t(first + 2));
        }
        const uint32_t count = uint32_t(subset.mVertices.size());
        subset.mIndices.clear();
        subset.mIndices.reserve(count - freed.size());
        // ORIGINAL-BUG: 0x2ee460 counts with a 16-bit index, so a subset past 65,535 vertices would loop forever;
        // the 16-bit index buffer keeps subsets far below that.
        for (uint16_t i = 0; i < count; ++i) {
            const auto found = freed.find(i);
            if (found == freed.end())
                subset.mIndices.push_back(i);
            else
                freed.erase(found);
        }
    }
}

// ---- the tiles ----
// The detail texture's corners for a triangle: its two tile corners (by quadrant, turned by the orientation: 2, 4 and 8
// are three, two and one quarter turns) and the tile's centre. The third corner's z is left as it was.
void cFloorGeometryNode::DetailCorners(uint16_t orientation, const FloorTriangle *triangle, Vec3 *out)
{
    int32_t r = triangle->quadrant;
    if (orientation == 2)
        r = (r + 3) % 4;
    else if (orientation == 4)
        r = (r + 2) % 4;
    else if (orientation == 8)
        r = (r + 1) % 4;
    const int32_t x = triangle->x, y = triangle->y;
    Vec3 a{-1.0f, -1.0f, 0.0f}, b{-1.0f, -1.0f, 0.0f};
    switch (r) {
    case 0: a = Vec3{float(x), float(y + 1), 0.0f}; b = Vec3{float(x), float(y), 0.0f}; break;
    case 1: a = Vec3{float(x + 1), float(y + 1), 0.0f}; b = Vec3{float(x), float(y + 1), 0.0f}; break;
    case 2: a = Vec3{float(x + 1), float(y), 0.0f}; b = Vec3{float(x + 1), float(y + 1), 0.0f}; break;
    case 3: a = Vec3{float(x), float(y), 0.0f}; b = Vec3{float(x + 1), float(y), 0.0f}; break;
    default: break;
    }
    out[0] = a;
    out[1] = b;
    out[2].x = float(x) + kHalf;
    out[2].y = float(y) + kHalf;
}

void cFloorGeometryNode::RemoveTile(const FloorTriangle *triangle)
{
    const auto tile = mTiles.find(*triangle);
    if (tile == mTiles.end()) return;
    const auto found = mSubsetMap.find(tile->second);
    cFloorSubset &subset = found->second;
    const auto first = subset.mFirstVertex.find(*triangle);
    const uint32_t vertex = first->second;
    subset.mFirstVertex.erase(first);
    subset.mFree.push_back(vertex);
    subset.mChanged = true;
    if (subset.mFree.size() == subset.mVertices.size() / 3) {
        mSubsetMap.erase(found);
        mSubsetsChanged = true;
    }
    mTiles.erase(tile);
    mTilesChanged = true;
}

// Places (or moves) one triangle of a tile into the named subset. A new triangle takes its corners from the tile
// (on the ground, lowered for a raised floor), its light-map texture coordinates from the light-map manager and the
// floor's texture grid; a moved one keeps its vertices. Both take the detail texture's corners for the orientation.
void cFloorGeometryNode::AddTile(const FloorTriangle *triangle, const char *name, uint32_t orientation)
{
    FloorVertex vertices[3];
    Vec3 detail[3] = {{-1.0f, -1.0f, 0.0f}, {-1.0f, -1.0f, 0.0f}, {-1.0f, -1.0f, 0.0f}};
    const int32_t x = triangle->x, y = triangle->y;
    auto tile = mTiles.find(*triangle);
    if (tile == mTiles.end()) {
        tile = mTiles.emplace(*triangle, std::string()).first;
        tile->second.assign(name);
        const FloorUse use{{x, y, mRaised ? mLevel - 1 : mLevel}, uint8_t(1u << triangle->quadrant), {}};
        float lo[2], hi[2];
        LightMaps()->GetFloorUV(&use, lo, hi);

        // The corners as world points (x, y, the level), with their light-map coordinates.
        nTSWorld::WorldPoint points[3] = {{-1.0f, -1.0f, mLevel}, {-1.0f, -1.0f, mLevel}, {-1.0f, -1.0f, mLevel}};
        float light[3][2] = {};
        auto corner = [&](int32_t i, int32_t cx, int32_t cy, float u, float v) {
            points[i].x = float(cx);
            points[i].y = float(cy);
            light[i][0] = u;
            light[i][1] = v;
        };
        switch (triangle->quadrant) {
        case 0: corner(0, x, y + 1, lo[0], hi[1]); corner(1, x, y, lo[0], lo[1]); break;
        case 1: corner(0, x + 1, y + 1, hi[0], hi[1]); corner(1, x, y + 1, lo[0], hi[1]); break;
        case 2: corner(0, x + 1, y, hi[0], lo[1]); corner(1, x + 1, y + 1, hi[0], hi[1]); break;
        case 3: corner(0, x, y, lo[0], lo[1]); corner(1, x + 1, y, hi[0], lo[1]); break;
        default: break;
        }
        points[2].x = float(x) + kHalf;
        points[2].y = float(y) + kHalf;
        light[2][0] = (lo[0] + hi[0]) * kHalf;
        light[2][1] = (lo[1] + hi[1]) * kHalf;
        if (mRaised) { // a raised floor is seen from below: its winding turned over
            std::swap(points[0], points[1]);
            std::swap(light[0], light[1]);
        }
        DetailCorners(uint16_t(orientation), triangle, detail);
        for (int32_t i = 0; i < 3; ++i) {
            float position[3];
            float point[3]; // the world point as the three floats the height helper reads (the level's bits as z)
            static_assert(sizeof point == sizeof points[i]);
            std::memcpy(point, &points[i], sizeof point);
            worldmath::WithGroundHeight(position, point);
            if (mRaised) position[2] -= kRaisedDrop;
            std::memcpy(vertices[i].pos, position, sizeof position);
            vertices[i].uv0[0] = detail[i].y;
            vertices[i].uv0[1] = detail[i].x;
            vertices[i].uv1[0] = light[i][0];
            vertices[i].uv1[1] = light[i][1];
        }
        if (mRaised) std::swap(vertices[0].uv0, vertices[1].uv0);

        // The face normal, the same for all three.
        const float *const p0 = vertices[0].pos;
        const float *const p1 = vertices[1].pos;
        const float *const p2 = vertices[2].pos;
        const float d1[3] = {p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2]};
        const float d2[3] = {p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2]};
        const float nx = d1[1] * d2[2] - d1[2] * d2[1];
        const float ny = d1[2] * d2[0] - d2[2] * d1[0];
        const float nz = d2[1] * d1[0] - d1[1] * d2[0];
        const float length = float(std::sqrt(double(ny * ny + nx * nx + nz * nz)));
        const float inverse = 1.0f / length;
        for (FloorVertex &v : vertices) {
            v.normal[0] = inverse * nx;
            v.normal[1] = inverse * ny;
            v.normal[2] = inverse * nz;
        }

        if (!mTexcoords.empty()) {
            const int32_t at = y * mRowStride + mColumnStride * x;
            mTexcoords[at] = FloorTexcoord{lo[0], lo[1]};
            mTexcoords[at + mColumnStride] = FloorTexcoord{hi[0], lo[1]};
            mTexcoords[at + mRowStride] = FloorTexcoord{lo[0], hi[1]};
            mTexcoords[at + mColumnStride + mRowStride] = FloorTexcoord{hi[0], hi[1]};
            mTexcoords[at + 1] = FloorTexcoord{(lo[0] + hi[0]) * kHalf, (lo[1] + hi[1]) * kHalf};
        }
    } else {
        // Moving: out of the old subset (dropping the subset once all its triangles are free).
        const std::string oldName = tile->second;
        cFloorSubset &old = mSubsetMap[oldName];
        const auto first = old.mFirstVertex.find(*triangle);
        const uint32_t vertex = first->second;
        old.mFirstVertex.erase(first);
        old.mFree.push_back(vertex);
        old.mChanged = true;
        tile->second.assign(name);
        for (int32_t i = 0; i < 3; ++i) vertices[i] = old.mVertices[vertex + i];
        DetailCorners(uint16_t(orientation), triangle, detail);
        for (int32_t i = 0; i < 3; ++i) {
            vertices[i].uv0[0] = detail[i].y;
            vertices[i].uv0[1] = detail[i].x;
        }
        if (mRaised) std::swap(vertices[0].uv0, vertices[1].uv0);
        if (old.mFree.size() == old.mVertices.size() / 3) {
            mSubsetMap.erase(oldName);
            mSubsetsChanged = true;
        }
    }

    auto found = mSubsetMap.find(name);
    if (found == mSubsetMap.end()) {
        mSubsetMap[name] = cFloorSubset{};
        mSubsetsChanged = true;
        found = mSubsetMap.find(name);
        found->second.mLifted = IsLiftedName(name);
    }
    cFloorSubset &subset = found->second;
    uint32_t slot;
    if (subset.mFree.empty()) {
        slot = uint32_t(subset.mVertices.size());
        subset.mVertices.resize(slot + 3);
    } else {
        slot = subset.mFree.back();
        subset.mFree.pop_back();
    }
    subset.mFirstVertex[*triangle] = slot;
    for (int32_t i = 0; i < 3; ++i) subset.mVertices[slot + i] = vertices[i];
    subset.mChanged = true;
    subset.mOrientation = int16_t(orientation);
    mTilesChanged = true;
}

} // namespace nTSSG
