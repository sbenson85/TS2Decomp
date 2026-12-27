// nTSSG::cLightSnowGeometryNode (lane 261127m): the builders. The groups' triangles (the ground grid, its indices, the
// snow and the floor tiles), the draw elements, the device buffers and their check. Layout: src/sg/cLightSnowGeometryNode.h.
#include "sg/cLightSnowGeometryNode.h"

#include "game/vtable.h"
#include "gz/cDeviceDX.h"
#include "gz/cIGZCOM.h"
#include "gz/cVertexArrayDX.h"
#include "gz/GraphicServices.h" // GetCurrentDeviceCached
#include "ifaces/cITSSGSystem.h"
#include "rz/StaticGetters.h" // GZCOM
#include "sg/cLightMapManager.h"
#include "sg/cShape.h" // MakeNameCell
#include "sg/SgSystemService.h" // GetCachedStateService
#include "world/cPartitionManager.h"
#include "world/cWorldDB.h"
#include "world/cWorldOutsideSupport.h"
#include "world/WorldHeights.h"
#include "world/WorldIterators.h"
#include "world/WorldService.h" // CachedWorldDB
#include "world/WorldStructureQueries.h"
#include "world/WorldTileMath.h"

#include <cfloat>
#include <cstring>
#include <new>

namespace nTSSG {

using nGZGraphic4::cIStaticVertexArray;
using nGZSceneGraph::cGeometryNode;
using nGZSceneGraph::cGeometryNodeCell;
using nTSWorld::cIWorldDB;
using nTSWorld::WorldPoint;
using worlditer::TileBoxIterator;
using worlditer::TileCoordQuadrant;

static_assert(sizeof(TileCoordQuadrant) == sizeof(worldmath::TileQuadrant), "quadrant layout");
static_assert(sizeof(TileCoordQuadrant) == sizeof(FloorUse), "floor use layout");

// The ground grid's fill vertex: x, y (0x10d978c) and z (0x10d9794), zero-initialized in .data/.bss of
// Sims2EP9.exe and standalone/owned_statics.cpp.
TS2_OWNED_STATIC(float, 10d978c)[2];
TS2_OWNED_STATIC(float, 10d9794);

namespace {

inline const float *FillVertexXY() { return ts2_rva_10d978c; }
inline const float &FillVertexZ() { return ts2_rva_10d9794; }

constexpr uint32_t kComponentArrayClass = 0x3bffec52; // the director's static vertex component array
constexpr uint32_t kIndexArrayClass = 0x9bfff0ea;     // and static vertex index array
constexpr uint32_t kComponentArrayIid = 0xfbffec42;
constexpr uint32_t kIndexArrayIid = 0xdbfff0de;
constexpr uint32_t kArrayKind = 3;

constexpr char kSubsetNameFormat[] = "subsetSnowLight_%d"; // verified 0xdb8804

constexpr float kTexelScale = 0.015625f; // 1/64: world units to the ground's texture coordinates (multiplied, 0xdb5d04)
constexpr float kHalf = 0.5f;           // 0xd9c694
constexpr float kSnowLift = 0.75f;      // 0xdac534: the snow's height over the ground

// ---- the world's helpers nobody has replaced yet (all cdecl) ----
// 0x7e06e0: whether the point is outdoors on its level (the three words as the snow and ground passes give them).
bool OutdoorsAt(const float *point, uint32_t a, uint32_t b, uint32_t c)
{
    return worldheights::HasFloorOrStructureAt(reinterpret_cast<const WorldPoint *>(point), a != 0, b != 0, c != 0);
}
// 0x7e0800: the same test's companion the ground indices use (the same arguments).
bool GroundOpenAt(const float *point, uint32_t a, uint32_t b, uint32_t c)
{
    return worldstructure::IsPositionSupported(reinterpret_cast<const WorldPoint *>(point), a != 0, b != 0, c != 0);
}
// 0x7e0920: the quadrant is a kind-4 deck foundation (a byte).
uint8_t SnowAt(const TileCoordQuadrant *q)
{
    return worldheights::IsDeckFoundationKind4Tile(reinterpret_cast<const worldmath::TileQuadrant *>(q)) ? 1 : 0;
}
// 0x7e1420: the point test the ground indices make with flags 3 (a hole in the ground when true).
// Cast reads float z bits as WorldPoint::level (0.0f -> 0), matching original.
bool PointFlagsAt(const float *point, uint32_t flags)
{
    return worldheights::IsPointInLotRoadZone(reinterpret_cast<const WorldPoint *>(point), flags);
}
// 0x7e2400: the tile test level 0's ground makes on a quadrant that fails the others.
bool TileTestAt(const TileCoordQuadrant *q)
{
    const nTSWorld::WorldTile tile{q->x, q->y, q->level, static_cast<int8_t>(q->quadrant), {}};
    return worldheights::AnyCornerAboveGround(&tile);
}

// ---- the world's objects the builders ask ----
bool OutsideAt(nTSWorld::cIWorldOutsideSupport *support, const TileCoordQuadrant *q)
{
    return support->IsOutside(reinterpret_cast<const nTSWorld::WorldTile *>(q));
}
uint16_t PartitionAt(nTSWorld::cIPartitionManager *partitions, const TileCoordQuadrant *q, uint32_t side, uint32_t flag)
{
    return static_cast<uint16_t>(
        partitions->GetRoomAtTile(reinterpret_cast<const nTSWorld::TileQuadrant *>(q), static_cast<int32_t>(side), flag != 0));
}
cILightMapManager *LightMaps()
{
    return static_cast<cILightMapManager *>(As<ifaces::cITSSGSystem>(GetCachedStateService())->GetLightMapManager());
}

const FloorUse *AsFloorUse(const TileCoordQuadrant *q) { return reinterpret_cast<const FloorUse *>(q); }

// A quadrant's triangle: its outer edge (two tile corners) and the tile's centre, each with its light-map coordinates
// (`a` the image's low corner, `b` its high one).
struct QuadrantTriangle {
    float point[3][2];
    float uv[3][2];
};
QuadrantTriangle TriangleOf(const TileCoordQuadrant &q, const float *a, const float *b)
{
    QuadrantTriangle t{}; // the original leaves another quadrant byte's corners unset (the iterator never makes one)
    const float x0 = float(q.x), y0 = float(q.y), x1 = float(q.x + 1), y1 = float(q.y + 1);
    auto set = [&t](int k, float px, float py, float u, float v) {
        t.point[k][0] = px;
        t.point[k][1] = py;
        t.uv[k][0] = u;
        t.uv[k][1] = v;
    };
    switch (q.quadrant) {
    case 1:
        set(0, x0, y1, a[0], b[1]);
        set(1, x0, y0, a[0], a[1]);
        break;
    case 2:
        set(0, x1, y1, b[0], b[1]);
        set(1, x0, y1, a[0], b[1]);
        break;
    case 4:
        set(0, x1, y0, b[0], a[1]);
        set(1, x1, y1, b[0], b[1]);
        break;
    case 8:
        set(0, x0, y0, a[0], a[1]);
        set(1, x1, y0, b[0], a[1]);
        break;
    default:
        break;
    }
    set(2, float(q.x) + kHalf, float(q.y) + kHalf, (a[0] + b[0]) * kHalf, (a[1] + b[1]) * kHalf);
    return t;
}

void WithGroundHeightAt(float *out, const WorldPoint &at)
{
    float pt[3];
    pt[0] = at.x;
    pt[1] = at.y;
    std::memcpy(&pt[2], &at.level, sizeof(float));
    worldmath::WithGroundHeight(out, pt);
}

// The triangle's three vertices on the ground (raised by `lift` when set) appended to the group, then its indices.
void AppendTriangle(LightSnowGroup &group, const QuadrantTriangle &t, int32_t level, bool lift)
{
    const uint32_t base = uint32_t(group.mVertices.size());
    for (int k = 0; k < 3; ++k) {
        const WorldPoint at{t.point[k][0], t.point[k][1], level};
        float out[3];
        WithGroundHeightAt(out, at);
        if (lift) out[2] += kSnowLift;
        group.mVertices.push_back(LightSnowVertex{out[0], out[1], out[2], t.uv[k][0], t.uv[k][1]});
    }
    group.mIndices.push_back(uint16_t(base));
    group.mIndices.push_back(uint16_t(base + 1));
    group.mIndices.push_back(uint16_t(base + 2));
}

// A subset key made in place in the map's new node: the cell copied through the pool once the node is allocated.
struct CellCopy {
    const ServiceCell *src;
    operator cGeometryNodeCell() const
    {
        cGeometryNodeCell cell;
        cell.mCell.ConstructCopy(src);
        return cell;
    }
};

} // namespace

// ---- the elements ----
void cLightSnowGeometryNode::BuildElements()
{
    if (mGroups.empty()) return;
    uint32_t indexTotal = 0;
    uint32_t vertexTotal = 0;
    cIWorldDB *const world = worldsvc::CachedWorldDB();
    uint32_t count = 0;
    mElements.reserve(mGroups.size());
    for (auto &entry : mGroups) {
        const int32_t key = entry.first;
        const LightSnowGroup &group = entry.second;
        cRZString name;
        name.Sprintf(kSubsetNameFormat, key);
        mSubsetNames.insert(std::pair<const char *, int32_t>(name.ToChar(), key));
        const uint32_t vertexCount = uint32_t(int32_t(group.mVertices.size()));
        const int32_t indexCount = int32_t(group.mIndices.size());

        cGeometryNodeCell nameCell;
        nGZSceneGraph::MakeNameCell(&nameCell.mCell, name.ToChar());
        {
            cGeometryNodeCell pair; // the inserted pair's key, copied once more into the node
            pair.mCell.ConstructCopy(&nameCell.mCell);
            mSubsets.emplace(CellCopy{&pair.mCell}, count);
        }

        nGZSceneGraph::cGeometryNodeElement element;
        element.mVertexCount = vertexCount;
        element.mPrimitiveCount = uint32_t(indexCount / 3);
        element.mDrawOrder = 0xffffffff;
        element.mVertexFormat = mFormat.mPtr; // not counted
        element.mPrepared = mSoftware ? 1 : 0;
        element.mName.mCell.Assign(&nameCell.mCell.mValue);
        element.mGroup = count;
        element.mPrimitiveType = 3;
        const uint32_t first = mSoftware ? 0 : vertexTotal;
        element.mFirstIndex = mSoftware ? 0 : indexTotal;
        element.mBaseVertex = first;
        element.mStateBlockBaseVertex = first;
        element.mStride0 = kVertexStride;
        element.mStride1 = 0;
        nGZCompGeom::BoundBox box{{FLT_MAX, FLT_MAX, FLT_MAX}, {-FLT_MAX, -FLT_MAX, -FLT_MAX}};
        for (const LightSnowVertex &v : group.mVertices) box.Extend(nGZCompGeom::Vec3{v.x + 0.0f, v.y + 0.0f, v.z + 0.0f});
        std::memcpy(&element.mBox, &box, sizeof box);
        mElements.push_back(element);

        const nGZSceneGraph::cGeometryNodeRefRecord record{
            nGZSceneGraph::cGeometryNodeCopiedRef<cIGZUnknown>(mFormat.mPtr), vertexCount, first, first};
        mRecords.push_back(record);
        vertexTotal += vertexCount;
        ++count;
        indexTotal += uint32_t(indexCount);
    }
    mRenderInfo.mElementCount = count;
    StoreWorldBounds(world);
}

// ---- the groups ----
void cLightSnowGeometryNode::BuildGround()
{
    cIWorldDB *const world = worldsvc::CachedWorldDB();
    const int32_t width = world->GetWidth();
    const int32_t height = world->GetHeight();
    const int32_t minX = world->GetMinX();
    const int32_t minY = world->GetMinY();
    mStrideY = 2;
    mStrideX = height * 2 + 2;
    mGroups.insert(std::pair<const int32_t, LightSnowGroup>(int32_t(kGroundKey), LightSnowGroup()));
    LightSnowVertexList &vertices = mGroups.find(int32_t(kGroundKey))->second.mVertices;
    // The fill: the game's fill vertex, texture coordinates zero. LightSnowVertex fill{} zero-initializes v's high
    // bytes (a deliberate deviation from the original, which built it in a destroyed temporary's stack slots).
    LightSnowVertex fill{};
    std::memcpy(&fill.x, FillVertexXY(), 8);
    std::memcpy(&fill.z, &FillVertexZ(), 4);
    vertices.resize(uint32_t((width + 1) * (height * 2 + 2)), fill);
    LightMaps(); // asked and dropped

    for (int32_t j = 0; j <= height; ++j) {
        float y = float(minY + j);
        for (int32_t i = 0; i <= width; ++i) {
            const WorldPoint at{float(minX + i), y, mLevel};
            const int32_t index = mStrideX * i + mStrideY * j;
            float ground[3];
            WithGroundHeightAt(ground, at);
            vertices[index] = LightSnowVertex{ground[0], ground[1], ground[2], at.x * kTexelScale, at.y * kTexelScale};
            if (j < height && i < width) {
                const WorldPoint centre{ground[0] + kHalf, ground[1] + kHalf, mLevel};
                float raised[3];
                WithGroundHeightAt(raised, centre);
                vertices[index + 1] =
                    LightSnowVertex{raised[0], raised[1], raised[2], centre.x * kTexelScale, centre.y * kTexelScale};
            }
            y = ground[1]; // the next column takes the ground point's y (the same value)
        }
    }
}

void cLightSnowGeometryNode::BuildSnowTiles(bool snowOnly)
{
    cIWorldDB *const world = worldsvc::CachedWorldDB();
    nTSWorld::cIWorldOutsideSupport *const support = world->GetOutsideSupport();
    cILightMapManager *const lights = LightMaps();
    TileBoxIterator it;
    for (it.ConstructLevelQuadrants(mLevel, world); !it.Done(); it.NextQuadrant()) {
        TileCoordQuadrant q;
        it.GetQuadrant(&q);
        float centre[3];
        worldmath::QuadrantCentre(centre, reinterpret_cast<const worldmath::TileQuadrant *>(&q));
        if (!OutdoorsAt(centre, 0, 0, 1)) continue;
        if (!OutsideAt(support, &q)) continue;
        const uint8_t snow = SnowAt(&q);
        if (snowOnly && !snow) continue;
        float a[2], b[2];
        lights->GetFloorUV(AsFloorUse(&q), a, b);
        const int32_t key = lights->AcquireFloor(AsFloorUse(&q));
        if (mGroups.find(key) == mGroups.end())
            mGroups.insert(std::pair<const int32_t, LightSnowGroup>(key, LightSnowGroup()));
        LightSnowGroup &group = mGroups.find(key)->second;
        AppendTriangle(group, TriangleOf(q, a, b), mLevel, snow != 0);
    }
}

void cLightSnowGeometryNode::BuildFloorTiles()
{
    cIWorldDB *const world = worldsvc::CachedWorldDB();
    world->GetOutsideSupport(); // both asked and dropped
    world->GetPartitions();
    cILightMapManager *const lights = LightMaps();
    TileBoxIterator it;
    it.ConstructLevelQuadrants(mLevel, world);
    mGroups.emplace(int32_t(kFloorKey), LightSnowGroup());
    LightSnowGroup &group = mGroups.find(int32_t(kFloorKey))->second;
    for (; !it.Done(); it.NextQuadrant()) {
        TileCoordQuadrant q;
        it.GetQuadrant(&q);
        if (!world->GetByteTile(reinterpret_cast<const nTSWorld::WorldTile *>(&q))) continue;
        float a[2], b[2];
        lights->GetFloorUV(AsFloorUse(&q), a, b);
        AppendTriangle(group, TriangleOf(q, a, b), mLevel, false);
    }
}

void cLightSnowGeometryNode::BuildGroundIndices()
{
    cIWorldDB *const world = worldsvc::CachedWorldDB();
    nTSWorld::cIWorldOutsideSupport *const support = world->GetOutsideSupport();
    nTSWorld::cIPartitionManager *const partitions = world->GetPartitions();
    // ORIGINAL-BUG: group 0 is not checked: without it the map's head (its unset value) takes the indices.
    std::vector<uint16_t> &indices = mGroups.find(int32_t(kGroundKey))->second.mIndices;
    TileBoxIterator it;
    for (it.ConstructLevelQuadrants(mLevel, world); !it.Done(); it.NextQuadrant()) {
        TileCoordQuadrant q;
        it.GetQuadrant(&q);
        if (q.level != mLevel) continue;
        const int32_t c00 = mStrideX * q.x + mStrideY * q.y;
        const int32_t c10 = (q.x + 1) * mStrideX + mStrideY * q.y;
        const int32_t c01 = mStrideX * q.x + (q.y + 1) * mStrideY;
        const int32_t c11 = (q.y + 1) * mStrideY + (q.x + 1) * mStrideX;
        float centre[3];
        worldmath::QuadrantCentre(centre, reinterpret_cast<const worldmath::TileQuadrant *>(&q));
        const bool unpartitioned = PartitionAt(partitions, &q, 0, 1) == 0 && PartitionAt(partitions, &q, 1, 1) == 0;
        const bool open = GroundOpenAt(centre, 0, 0, 1) &&
                          !world->GetByteTile(reinterpret_cast<const nTSWorld::WorldTile *>(&q)) &&
                          (unpartitioned || OutsideAt(support, &q)) && !PointFlagsAt(centre, 3);
        const bool emit = q.level == 0 ? (open || (TileTestAt(&q) && unpartitioned)) : open;
        if (!emit) continue;
        const int32_t centreIndex = c00 + 1;
        int32_t second, third;
        switch (q.quadrant) {
        case 1: second = c01, third = c00; break;
        case 2: second = c11, third = c01; break;
        case 4: second = c10, third = c11; break;
        case 8: second = c00, third = c10; break;
        default: continue;
        }
        indices.push_back(uint16_t(centreIndex));
        indices.push_back(uint16_t(second));
        indices.push_back(uint16_t(third));
    }
}

// ---- the device buffers ----
void cLightSnowGeometryNode::MakeDeviceBuffers()
{
    try {
        nGZGraphic4::cIDeviceDX *const device = nGZGraphic4::GetCurrentDeviceCached();
        if (!device || !device->IsDeviceReady()) return;
        if (!ResetDeviceState(false, false)) throw static_cast<const char *>("Failed initialization of sw vertex declaration!");
        uint32_t vertexTotal = 0, indexTotal = 0;
        for (const auto &entry : mGroups) {
            vertexTotal += uint32_t(int32_t(entry.second.mVertices.size()));
            indexTotal += uint32_t(int32_t(entry.second.mIndices.size()));
        }

        cIGZCOM *com = GZCOM();
        mVertexArray.Reset();
        // COM GetClassObject writes directly into mVertexArray.mPtr (tests verify the member out-pointer address).
        com->GetClassObject(kComponentArrayClass, kComponentArrayIid, reinterpret_cast<void **>(&mVertexArray.mPtr));
        auto *const vertices = reinterpret_cast<cIStaticVertexArray *>(mVertexArray.mPtr);
        if (!vertices->Create(device, vertexTotal * kVertexStride, kArrayKind))
            throw static_cast<const char *>("Failed initialization of vertex component array!");
        uint8_t *vertexLock = static_cast<uint8_t *>(vertices->Lock(1, 0, 0));
        for (const auto &entry : mGroups) {
            const size_t bytes = entry.second.mVertices.size() * sizeof(LightSnowVertex);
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
        for (const auto &entry : mGroups) {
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

void cLightSnowGeometryNode::ValidateIndices()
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

} // namespace nTSSG
