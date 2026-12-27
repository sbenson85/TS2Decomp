// nTSSG::cPoolGeometryNode (lane 261207h). Layout and faces: src/sg/cPoolGeometryNode.h.
#include "sg/cPoolGeometryNode.h"

#include "game/original.h"
#include "game/vtable.h"
#include "gz/GraphicServices.h"
#include "gz/PadSlots.h"
#include "gz/cDeviceDX.h"
#include "gz/cEventFaces.h"
#include "gz/cIGZCOM.h"
#include "gz/cVertexArrayDX.h"
#include "ifaces/cIGZPersistReader.h"
#include "ifaces/cIGZPersistWriter.h"
#include "misc/SmallVirtuals.h"
#include "rz/StaticGetters.h"
#include "rz/cRZString.h"
#include "sg/cObjectGraphNodeImpl.h" // NewTypeName
#include "sg/cShader.h"              // the hash
#include "world/WorldHeights.h"
#include "world/WorldService.h"
#include "world/WorldStructureQueries.h" // WallSegment
#include "world/WorldTileMath.h"
#include "world/WorldTileRects.h"

#include <cfloat>
#include <cstddef>
#include <cstring>
#include <new>
#include <set>

namespace nTSSG {

using nGZGraphic4::cIStaticVertexArray;
using nGZGraphic4::cIVertexFormat;
using nGZGraphic4::cIVertexFormatsManager;
using nGZSceneGraph::cGeometryNode;
using nTSWorld::WorldTile;
using worlditer::PointCoord;
using worldmath::TileQuadrant;
using worldstructure::WallSegment;

static_assert(sizeof(cPoolGeometryNode) == cPoolGeometryNode::kSize, "cPoolGeometryNode size");
static_assert(sizeof(cPoolGeomPart) == cPoolGeomPart::kSize, "pool part size");
static_assert(offsetof(cPoolGeomPart, mIndices) == 0x6c && offsetof(cPoolGeomPart, mBox) == 0x78 &&
                  offsetof(cPoolGeomPart, mVertexByHash) == 0x90 && offsetof(cPoolGeomPart, mFormat) == 0xb0,
              "pool part members");

namespace {

constexpr uint32_t kPosition = 0x5b830781;
constexpr uint32_t kNormal = 0x3b83078b;
constexpr uint32_t kTexCoord = 0xbb8307ab;
constexpr uint32_t kFloat3 = 2;
constexpr uint32_t kFloat2 = 1;
constexpr uint32_t kBuiltEvent = 0x9bb24282;
constexpr uint32_t kChangedQuery = 0x2a7e3a48;

constexpr float kStepSeconds = 1.0f / 30.0f;
constexpr float kCellsPerUnit = 4.0f;
constexpr float kLayerSpacing = 0.75f;
constexpr float kFloorDepth = -2.75f;
constexpr uint32_t kRoomKind = 2;

// A float's bits after adding 1.5 * 2^23: the nearest integer, offset by that constant's bits.
constexpr float kRoundingBias = 12582912.0f;
constexpr int32_t kRoundingBits = 0x4b400000;
int32_t Rounded(float value)
{
    const float biased = value + kRoundingBias;
    int32_t bits;
    std::memcpy(&bits, &biased, sizeof bits);
    return bits - kRoundingBits;
}

// What the node asks of the lot's partitions (receivers; the slots between are not used here). Temporary: these
// stand until the partition manager's own interface is typed (lane WL-2b).
class cIPoolPartitions : public vtable_detail::Pad<55> {
public:
    virtual uint32_t SegmentCount() = 0;                          // 55
    virtual void *GetSegment(WallSegment *out, uint32_t index) = 0; // 56
};
using ServiceTiles = std::vector<WorldTile, GZServiceAllocator<WorldTile>>;
using RoomIds = std::set<uint16_t, std::less<uint16_t>, GZServiceAllocator<uint16_t>>;
struct cIPoolRoomTileSlots : vtable_detail::Pad<76> {
    virtual void GetRoomTiles(uint32_t room, ServiceTiles *out, uint32_t kind) = 0;           // 76
    virtual TileQuadrant *FirstQuadrant(TileQuadrant *out, uint32_t room, uint32_t kind) = 0; // 77
};
class cIPoolRoomTiles : public padslots::PurePadAfter<cIPoolRoomTileSlots, 4> {
public:
    virtual void ListRooms(int32_t level, uint32_t kind, RoomIds *out) = 0; // 82
};
bool IsPoolFoundation(const TileQuadrant &tile)
{
    return worldheights::IsDeckFoundationTile(&tile);
}

int32_t HashPosition(float x, float y)
{
    uint32_t xBits, yBits;
    std::memcpy(&xBits, &x, sizeof x);
    std::memcpy(&yBits, &y, sizeof y);
    const uint32_t high = nGZSceneGraph::ShaderHashMix(xBits);
    return static_cast<int32_t>(nGZSceneGraph::ShaderHashCombine(nGZSceneGraph::ShaderHashMix(yBits), high));
}

LotGeometryVectors::Vector3 Vector(float x, float y, float z)
{
    LotGeometryVectors::Vector3 v;
    v.v[0] = x;
    v.v[1] = y;
    v.v[2] = z;
    return v;
}

LotGeometryVectors::Vector2 Vector(float u, float v)
{
    LotGeometryVectors::Vector2 out;
    out.v[0] = u;
    out.v[1] = v;
    return out;
}

void Extend(BoundBox &box, float x, float y, float z) { box.Extend({x, y, z}); }

// The edges of each quadrant triangle of `tile`'s segments, in quadrant order.
template <class Visit> void ForEachTriangle(const WorldTile &tile, Visit visit)
{
    for (int q = 0; q < 4; ++q) {
        if (!(static_cast<uint8_t>(tile.segments) & (1 << q))) continue;
        const worlditer::TileCoordQuadrant quadrant{tile.x, tile.y, tile.level, static_cast<uint8_t>(1 << q)};
        worlditer::TileTriangle triangle;
        triangle.Construct(&quadrant);
        PointCoord edges[3][2];
        for (int e = 0; !triangle.Done(); ++e, ++triangle.index) triangle.Edge(edges[e]);
        visit(edges);
        triangle.Destroy();
    }
}

LotGeometryVectors::Vector3 OnGround(const PointCoord &point)
{
    LotGeometryVectors::Vector3 out;
    worldmath::WithGroundHeight(out.v, &point.x);
    return out;
}

// The quadrant a wall segment below ground borders on the pool's side.
TileQuadrant PoolSide(const WallSegment &segment)
{
    TileQuadrant tile;
    worldrect::SegmentToQuadrants(&tile, &segment.from.x);
    if (!IsPoolFoundation(tile)) worldrect::ReversedSegmentToQuadrants(&tile, &segment.from.x);
    return tile;
}

} // namespace

cPoolGeomPart::cPoolGeomPart()
{
    mBox.min = {FLT_MAX, FLT_MAX, FLT_MAX};
    mBox.max = {-FLT_MAX, -FLT_MAX, -FLT_MAX};
}

cPoolGeometryNode::cPoolGeometryNode() {}

cPoolGeometryNode::~cPoolGeometryNode() {}

cIPoolGeometryNode *__cdecl cPoolGeometryNode::Create() { return new cPoolGeometryNode; }

bool cPoolGeometryNode::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid == cIPoolGeometryNode::kIid) {
        cIPoolGeometryNode *const face = this;
        *out = face;
        face->AddRef();
        return true;
    }
    return cGeometryNode::QueryInterface(iid, out);
}

cPersistTypeInfo cPoolGeometryNode::GetTypeInfo()
{
    cPersistTypeInfo info;
    info.mName = nGZSceneGraph::NewTypeName("cPoolGeometryNode");
    info.mTypeId = kTypeId;
    info.mVersion = kVersion;
    return info;
}

void cPoolGeometryNode::Read(ifaces::cIGZPersistReader *reader)
{
    cPersistTypeInfo info;
    reader->ReadTypeInfo(&info);
    cGeometryNode::Read(reader);
    if (info.mName) info.mName->Release();
}

void cPoolGeometryNode::Write(ifaces::cIGZPersistWriter *writer)
{
    {
        cPersistTypeInfo info = cPoolGeometryNode::GetTypeInfo();
        writer->WriteTypeInfo(&info);
        if (info.mName) info.mName->Release();
    }
    cGeometryNode::Write(writer);
}

// ---- the ripples ----
void cPoolGeometryNode::Update(float seconds)
{
    if (!mRippling) return;
    Step(seconds);
    if (mRippling) WriteSurface();
}

void cPoolGeometryNode::Step(float seconds)
{
    mTime = seconds + mTime;
    while (mTime >= kStepSeconds) {
        mTime -= kStepSeconds;
        Simulate(kStepSeconds);
    }
}

void cPoolGeometryNode::Simulate(float seconds)
{
    float k = seconds * mWaveSpeed;
    k = k * k * 0.0625f;
    const float keep = 2.0f - k * 4.0f;
    if (!mGrid.mPtr || !mPrevious.mPtr) return;
    cHeightField &grid = *mGrid.mPtr;
    cHeightField &previous = *mPrevious.mPtr;
    grid.mHeights.swap(previous.mHeights);

    float energy = 0.0f;
    for (int32_t x = 1; x < grid.mWidth - 1; ++x) {
        for (int32_t y = 1; y < grid.mHeight - 1; ++y) {
            const int32_t cell = grid.mWidth * y + x;
            if (!grid.mWet[cell]) continue;
            const float *const old = previous.mHeights.data();
            const int32_t row = previous.mWidth;
            const int32_t at = row * y + x;
            const float around = old[at - 1] + old[at + 1] + old[row * (y - 1) + x] + old[row * (y + 1) + x];
            const float next = around * k + keep * old[at] - grid.mHeights[cell];
            float moved = next - grid.mHeights[cell];
            moved *= moved; // squared: the step's energy
            energy += moved;
            grid.mHeights[cell] = (1.0f - mDamping / (moved * mDampingScale + 1.0f)) * next;
        }
    }
    if (mRestEnergy > energy) {
        mRippling = false;
        mGrid.Reset();
        mPrevious.Reset();
    }
}

void cPoolGeometryNode::WriteSurface()
{
    nGZGraphic4::cIDeviceDX *const device = nGZGraphic4::GetCurrentDeviceCached();
    if (!device || !device->IsDeviceReady() || !mVertexArray.mPtr || !mGrid.mPtr || mElements.empty()) return;
    cPoolGeomPart &part = *mParts[0].mPtr;
    const LotGeometryVectors &local = part.mBuffers;
    cIVertexFormat *const format = part.mFormat.mPtr;
    auto *const vertices = static_cast<cIStaticVertexArray *>(mVertexArray.mPtr);
    uint8_t *const lock = static_cast<uint8_t *>(vertices->Lock(1, 0, 0));
    if (!lock) return;
    const uint32_t positionAt = format->GetOffsetAny(kPosition, 0);
    const uint32_t normalAt = format->GetOffsetAny(kNormal, 0);
    const uint32_t stride = static_cast<int32_t>(format->GetStreamCount()) > 0 ? format->GetStreamSize(0) : 0;

    const cHeightField &grid = *mGrid.mPtr;
    const float *const heights = grid.mHeights.data();
    uint8_t *out = lock;
    for (size_t n = 0; n < grid.mVertexCells.size(); ++n, out += stride) {
        const int32_t cell = grid.mVertexCells[n];
        const float position[3] = {local.mPositions[n].v[0], local.mPositions[n].v[1],
                                   local.mPositions[n].v[2] + heights[cell]};
        std::memcpy(out + positionAt, position, sizeof position);

        const uint32_t width = static_cast<uint32_t>(grid.mWidth);
        const int32_t row = static_cast<int32_t>(static_cast<uint32_t>(cell) / width);
        const int32_t column = cell - static_cast<int32_t>(width) * row;
        const float lastColumn = static_cast<float>(static_cast<int32_t>(width - 1));
        const float lastRow = static_cast<float>(grid.mHeight - 1);
        const auto clamp = [](int32_t value, float last) {
            const float f = static_cast<float>(value);
            return static_cast<int32_t>(f < 0.0f ? 0.0f : (f <= last ? f : last));
        };
        const auto at = [&](int32_t r, int32_t c) {
            return heights[static_cast<int32_t>(width) * clamp(r, lastRow) + clamp(c, lastColumn)];
        };
        const float dx = at(row, column - 1) - at(row, column + 1);
        const float dy = at(row - 1, column) - at(row + 1, column);
        const float normal[3] = {dx + dx, dy + dy, 1.0f};
        std::memcpy(out + normalAt, normal, sizeof normal);
    }
    static_cast<cIStaticVertexArray *>(mVertexArray.mPtr)->Unlock();
    nGZEvent::cNullEvent event;
    AskListeners(kChangedQuery, 0, &event);
}

void cPoolGeometryNode::BuildGrid()
{
    if (mParts.empty()) return;
    // Disturb only asks while there is no field; the two are made and dropped together.
    mGrid = nGZSceneGraph::cGeometryNodeRef<cHeightField>(new cHeightField);
    mPrevious = nGZSceneGraph::cGeometryNodeRef<cHeightField>(new cHeightField);
    mTime = 0.0f;
    const BoundBox &box = mParts[0].mPtr->mBox;
    // One more cell than the rounded extent.
    const int32_t width = Rounded((box.max.x - box.min.x) * kCellsPerUnit) + 1;
    const int32_t height = Rounded((box.max.y - box.min.y) * kCellsPerUnit) + 1;
    const size_t cells = static_cast<size_t>(width * height);
    for (cHeightField *const field : {mGrid.mPtr, mPrevious.mPtr}) {
        field->mWidth = width;
        field->mHeight = height;
        field->mHeights.resize(cells, 0.0f);
        field->mCellSize = 1.0f / kCellsPerUnit;
        field->mCellsPerUnit = kCellsPerUnit;
    }
    mGrid.mPtr->mWet.resize(cells, 0);
    MarkWetCells(width, height);
}

void cPoolGeometryNode::MarkWetCells(int32_t, int32_t)
{
    cPoolGeomPart &part = *mParts[0].mPtr;
    const LotGeometryVectors &local = part.mBuffers;
    const float originX = part.mBox.min.x, originY = part.mBox.min.y;
    cHeightField &grid = *mGrid.mPtr;
    for (const auto &position : local.mPositions) {
        const int32_t x = Rounded((position.v[0] - originX) * kCellsPerUnit);
        const int32_t y = Rounded((position.v[1] - originY) * kCellsPerUnit);
        const int32_t cell = grid.mWidth * y + x;
        grid.mWet[cell] = 1;
        grid.mVertexCells.push_back(cell);
    }
}

void cPoolGeometryNode::Disturb(float x, float y, float amount, int32_t level)
{
    if (mParts.empty()) return;
    if (!mGrid.mPtr) BuildGrid();
    const float scaled = amount * mDisturbScale;
    const float originX = mParts[0].mPtr->mBox.min.x, originY = mParts[0].mPtr->mBox.min.y;
    cHeightField &grid = *mGrid.mPtr;
    const int32_t lastX = grid.mWidth - 2, lastY = grid.mHeight - 2;
    int32_t lowX = Rounded((x - originX) * kCellsPerUnit), lowY = Rounded((y - originY) * kCellsPerUnit);
    int32_t highX = lowX, highY = lowY;
    const uint32_t rings = static_cast<uint32_t>(level);
    const float share = scaled / static_cast<float>(rings);
    // A square growing one cell a ring, each ring adding the share to every wet cell inside it.
    for (uint32_t ring = 0; ring < rings; ++ring) {
        if (highX < 1 || lowX > lastX || highY < 1 || lowY > lastY) break;
        if (lowX <= 1) lowX = 1;
        if (lowY <= 1) lowY = 1;
        if (highX >= lastX) highX = lastX;
        if (highY >= lastY) highY = lastY;
        for (int32_t row = lowY; row <= highY; ++row) {
            for (int32_t column = lowX; column <= highX; ++column) {
                const int32_t cell = grid.mWidth * row + column;
                if (grid.mWet[cell]) grid.mHeights[cell] = share + grid.mHeights[cell];
            }
        }
        --lowX;
        --lowY;
        ++highX;
        ++highY;
    }
    mRippling = true;
}

// ---- the build ----
void cPoolGeometryNode::Rebuild()
{
    mSubsets.clear();
    mElements.clear();
    mRecords.clear();
    mIndexArray.Reset();
    mVertexArray.Reset();
    mSecondStreamArray.Reset();
    mParts.clear();
    // ORIGINAL-BUG: 0x3523d0 keeps the height fields, whose vertex cells then index past a smaller pool's buffers.
    mGrid.Reset();
    mPrevious.Reset();
    ReleaseElementResources();
    uint32_t vertexTotal = 0;
    uint32_t indexTotal = 0;
    BuildPools(&vertexTotal, &indexTotal);
    if (!mParts.empty()) {
        MakeDeviceBuffers(vertexTotal, indexTotal);
        mParts.erase(mParts.begin() + 1, mParts.end());
    }
    nGZEvent::cNullEvent event;
    NotifyListeners(kBuiltEvent, 0, &event);
    AskListeners(kChangedQuery, 0, &event);
}

void cPoolGeometryNode::BuildPools(uint32_t *vertexTotal, uint32_t *indexTotal)
{
    void *const partitions = worldsvc::CachedWorldDB()->GetPartitions();
    const PartRef surface(new cPoolGeomPart);
    EnsureSurfaceFormat(surface.mPtr);
    std::vector<PartRef> layers(kLayerCount);
    for (PartRef &layer : layers) {
        layer = PartRef(new cPoolGeomPart);
        EnsureLayerFormat(layer.mPtr);
    }

    RoomIds rooms;
    auto *const roomTiles = static_cast<cIPoolRoomTiles *>(partitions);
    roomTiles->ListRooms(-1, kRoomKind, &rooms);
    for (const uint16_t room : rooms) {
        TileQuadrant first;
        roomTiles->FirstQuadrant(&first, room, kRoomKind);
        if (!IsPoolFoundation(first)) continue;
        ServiceTiles tiles;
        roomTiles->GetRoomTiles(room, &tiles, kRoomKind);
        for (const WorldTile &tile : tiles) {
            AddSurfaceTile(&tile, surface.mPtr);
            for (int k = 0; k < kLayerCount; ++k) AddLayerTile(&tile, layers[k].mPtr, k + 1);
        }
    }
    if (surface.mPtr->mBuffers.mPositions.empty() || surface.mPtr->mIndices.empty()) return;

    uint32_t groups = 0;
    const auto addGroup = [&](const char *name, cPoolGeomPart &part) {
        AddGroup(name, &groups, vertexTotal, indexTotal, part.VertexCount(), uint32_t(part.mIndices.size()),
                 part.mFormat.mPtr, &part.mBox);
    };
    addGroup("poolwater-1", *surface.mPtr);
    for (int k = 0; k < kLayerCount; ++k) {
        SetLayerTexCoords(layers[k].mPtr);
        cRZString name;
        // Subset names ignore case (cGeometryNameLess): the manager binds "poolWaterLayer-%d".
        name.Sprintf("poolwaterlayer-%d", k + 1);
        addGroup(name.ToChar(), *layers[k].mPtr);
    }
    mParts.push_back(surface);
    SetRenderBounds(surface.mPtr->mBox);
    for (const PartRef &layer : layers) mParts.push_back(layer);
    AddCeilingLayer(&groups, vertexTotal, indexTotal);

    const uint32_t parts = static_cast<uint32_t>(mParts.size());
    SetElementCount(parts);
    for (uint32_t i = 0; i < parts; ++i) mElements[i].SetDrawOrder(parts - i); // drawn from the floor up

    BoundBox bounds;
    const BoundBox *const result = ComputeBounds(&bounds);
    std::memcpy(&mRenderInfo.mBox, result, sizeof(BoundBox));
    if (mBoundingBoxes.empty()) {
        mBoundingBoxes.resize(1);
        mBoundsRecords = mBoundingBoxes.data();
        mBoundsInfo = 1;
    }
    std::memcpy(mBoundingBoxes.data(), &mRenderInfo.mBox, sizeof(nGZSceneGraph::cGeometryNodeRecord24));
}

PointCoord __cdecl cPoolGeometryNode::Midpoint(const PointCoord *edge)
{
    return {(edge[1].x + edge[0].x) * 0.5f, (edge[1].y + edge[0].y) * 0.5f, edge[0].level};
}

void cPoolGeometryNode::AddSurfaceTile(const WorldTile *tile, cPoolGeomPart *part)
{
    ForEachTriangle(*tile, [part](const PointCoord (&edges)[3][2]) {
        // Per edge: its start, its middle, and halfway from the start to the first edge's middle.
        LotGeometryVectors::Vector3 points[9];
        for (int e = 0; e < 3; ++e) {
            points[3 * e] = OnGround(edges[e][0]);
            points[3 * e + 1] = OnGround(Midpoint(edges[e]));
            for (int axis = 0; axis < 3; ++axis)
                points[3 * e + 2].v[axis] = (points[1].v[axis] + points[3 * e].v[axis]) * 0.5f;
        }

        uint16_t index[9];
        for (int i = 0; i < 9; ++i) {
            const float *const p = points[i].v;
            const int32_t key = HashPosition(p[0], p[1]);
            const auto found = part->mVertexByHash.find(key);
            if (found != part->mVertexByHash.end()) {
                index[i] = static_cast<uint16_t>(found->second);
                continue;
            }
            const int32_t vertex = static_cast<int32_t>(part->mBuffers.mPositions.size());
            part->mBuffers.mPositions.push_back(Vector(p[0], p[1], p[2]));
            part->mBuffers.mNormals.push_back(Vector(0.0f, 0.0f, 1.0f));
            part->mVertexByHash[key] = vertex;
            Extend(part->mBox, p[0], p[1], p[2]);
            index[i] = static_cast<uint16_t>(vertex);
        }

        static constexpr int kTriangles[24] = {0, 2, 7, 2, 1, 7, 7, 1, 8, 7, 8, 6,
                                               1, 4, 8, 1, 5, 4, 4, 5, 3, 4, 6, 8};
        for (const int i : kTriangles) part->mIndices.push_back(index[i]);
    });
}

void cPoolGeometryNode::AddLayerTile(const WorldTile *tile, cPoolGeomPart *part, uint32_t layer)
{
    const float depth = static_cast<float>(layer) * kLayerSpacing;
    ForEachTriangle(*tile, [part, depth](const PointCoord (&edges)[3][2]) {
        uint16_t index[3];
        for (int e = 0; e < 3; ++e) {
            LotGeometryVectors::Vector3 point = OnGround(edges[e][0]);
            point.v[2] -= depth;
            const float *const p = point.v;
            const int32_t key = HashPosition(p[0], p[1]);
            const auto found = part->mVertexByHash.find(key);
            if (found != part->mVertexByHash.end()) {
                index[e] = static_cast<uint16_t>(found->second);
                continue;
            }
            const int32_t vertex = static_cast<int32_t>(part->mBuffers.mPositions.size());
            part->mBuffers.mPositions.push_back(Vector(p[0], p[1], p[2]));
            part->mBuffers.mTexCoords[0].push_back(Vector(0.27f, 0.27f));
            part->mVertexByHash[key] = vertex;
            Extend(part->mBox, p[0], p[1], p[2]);
            index[e] = static_cast<uint16_t>(vertex);
        }
        for (const uint16_t i : index) part->mIndices.push_back(i);
    });
}

void cPoolGeometryNode::SetLayerTexCoords(cPoolGeomPart *part)
{
    auto *const partitions = As<cIPoolPartitions>(worldsvc::CachedWorldDB()->GetPartitions());
    // Sets the coordinates of the vertex at a position, if the layer has one there.
    const auto set = [part](float x, float y, float value) {
        const auto found = part->mVertexByHash.find(HashPosition(x, y));
        if (found == part->mVertexByHash.end()) return false;
        part->mBuffers.mTexCoords[0][found->second] = Vector(value, value);
        return true;
    };

    // The vertices along the pool's walls and one tile step in from them.
    // ORIGINAL-BUG: a quadrant's centre is never a layer vertex (tile corners and centres), so none of the lookups by
    // centre hits; the corner branch's sums stay zero and only a vertex at (0, 0) can take the value.
    for (uint32_t i = 0; i < partitions->SegmentCount(); ++i) {
        WallSegment segment;
        partitions->GetSegment(&segment, i);
        if (segment.from.level >= 0) continue;
        const TileQuadrant side = PoolSide(segment);
        if (worldmath::IsSideQuadrant(static_cast<int8_t>(side.quadrant))) {
            float centre[3];
            worldmath::QuadrantCentre(centre, &side);
            set(centre[0], centre[1], 0.09f);
            continue;
        }
        float sumX = 0.0f, sumY = 0.0f;
        for (int b = 0; b < 4; ++b) {
            if (!(side.quadrant & (1 << b))) continue;
            TileQuadrant step;
            worldmath::StepQuadrantTile(&step, &side, 2); // the same step for either bit
            float centre[3];
            worldmath::QuadrantCentre(centre, &step);
            if (set(centre[0], centre[1], 0.09f)) {
                sumX += centre[0];
                sumY += centre[1];
            }
        }
        float middle[3] = {sumX * 0.5f, sumY * 0.5f, 0.0f};
        std::memcpy(&middle[2], &side.level, sizeof side.level);
        float rounded[3];
        worldmath::RoundPositionDown(rounded, middle);
        set(rounded[0], rounded[1], 0.09f);
    }

    // Then the walls themselves, which fade out.
    for (uint32_t i = 0; i < partitions->SegmentCount(); ++i) {
        WallSegment segment;
        partitions->GetSegment(&segment, i);
        if (segment.from.level >= 0) continue;
        PoolSide(segment); // the quadrant is not used
        set(segment.from.x, segment.from.y, 0.0f);
        set(segment.to.x, segment.to.y, 0.0f);
        if (worldrect::IsUnitSegment(&segment.from.x)) {
            float middle[3] = {(segment.to.x + segment.from.x) * 0.5f, (segment.to.y + segment.from.y) * 0.5f, 0.0f};
            std::memcpy(&middle[2], &segment.from.level, sizeof segment.from.level);
            float centre[3];
            worldmath::PositionToTileCentre(centre, middle);
            set(centre[0], centre[1], 0.0f);
        }
    }
}

void cPoolGeometryNode::AddCeilingLayer(uint32_t *groups, uint32_t *vertexTotal, uint32_t *indexTotal)
{
    const PartRef part(new cPoolGeomPart);
    EnsureLayerFormat(part.mPtr);
    const BoundBox node = RenderBounds<BoundBox>();
    const float corners[4][4] = {{node.min.x, node.min.y, 0.0f, 0.0f},
                                 {node.max.x, node.min.y, 1.0f, 0.0f},
                                 {node.min.x, node.max.y, 0.0f, 1.0f},
                                 {node.max.x, node.max.y, 1.0f, 1.0f}};
    for (const auto &c : corners) {
        part.mPtr->mBuffers.mPositions.push_back(Vector(c[0], c[1], kFloorDepth));
        part.mPtr->mBuffers.mTexCoords[0].push_back(Vector(c[2], c[3]));
        Extend(part.mPtr->mBox, c[0], c[1], kFloorDepth);
    }
    for (const int i : {0, 1, 3, 0, 3, 2}) part.mPtr->mIndices.push_back(static_cast<uint16_t>(i));

    AddGroup("poolWaterLayer-0", groups, vertexTotal, indexTotal, part.mPtr->VertexCount(),
             uint32_t(part.mPtr->mIndices.size()), part.mPtr->mFormat.mPtr, &part.mPtr->mBox);
    mParts.push_back(part);
}

void cPoolGeometryNode::EnsureSurfaceFormat(cPoolGeomPart *part)
{
    if (part->mFormat.mPtr) return;
    auto *const formats = static_cast<cIVertexFormatsManager *>(nGZGraphic4::GetVertexFormatsManagerCached());
    formats->BeginFormat();
    formats->AddElement(0, kFloat3, kPosition, 0);
    formats->AddElement(0, kFloat3, kNormal, 0);
    part->mFormat.Reset();
    formats->EndFormat(&part->mFormat.mPtr);
}

void cPoolGeometryNode::EnsureLayerFormat(cPoolGeomPart *part)
{
    if (part->mFormat.mPtr) return;
    auto *const formats = static_cast<cIVertexFormatsManager *>(nGZGraphic4::GetVertexFormatsManagerCached());
    formats->BeginFormat();
    formats->AddElement(0, kFloat3, kPosition, 0);
    formats->AddElement(0, kFloat2, kTexCoord, 0);
    part->mFormat.Reset();
    formats->EndFormat(&part->mFormat.mPtr);
}

void cPoolGeometryNode::FillVertices(cPoolGeomPart *part, uint8_t *lock, cIVertexFormat *format, uint32_t i)
{
    const uint32_t stride = static_cast<int32_t>(format->GetStreamCount()) > 0 ? format->GetStreamSize(0) : 0;
    uint8_t *const dest = lock + mElements[i].FirstVertex() * stride;
    const uint32_t count = format->GetTotalElementCount();
    for (uint32_t j = 0; j < count; ++j) {
        nGZGraphic4::cVertexElement e;
        format->GetElement(&e, 0, j);
        CopyElement(dest, format, e.usage, e.index, part->mBuffers.Raw());
    }
}

void cPoolGeometryNode::FillIndices(cPoolGeomPart *part, uint16_t *indices, uint32_t i)
{
    const size_t count = part->mIndices.size();
    if (count) std::memcpy(indices + mElements[i].FirstIndex(), part->mIndices.data(), count * sizeof(uint16_t));
}

void cPoolGeometryNode::MakeDeviceBuffers(uint32_t vertexTotal, uint32_t indexTotal)
{
    constexpr uint32_t kComponentArrayClass = 0x3bffec52;
    constexpr uint32_t kIndexArrayClass = 0x9bfff0ea;
    constexpr uint32_t kComponentArrayIid = 0xfbffec42;
    constexpr uint32_t kIndexArrayIid = 0xdbfff0de;
    constexpr uint32_t kArrayKind = 3;
    try {
        nGZGraphic4::cIDeviceDX *const device = nGZGraphic4::GetCurrentDeviceCached();
        if (!device || !device->IsDeviceReady()) return;
        if (!ResetDeviceState(false, false))
            throw static_cast<const char *>("Failed initialization of sw vertex declaration!");
        const uint32_t indexBytes = indexTotal * 2;

        cIGZCOM *com = GZCOM();
        mVertexArray.Reset();
        void *raw = nullptr;
        com->GetClassObject(kComponentArrayClass, kComponentArrayIid, &raw);
        mVertexArray.mPtr = static_cast<cIGZUnknown *>(raw);
        auto *const vertices = static_cast<cIStaticVertexArray *>(mVertexArray.mPtr);
        if (!vertices->Create(device, vertexTotal, kArrayKind))
            throw static_cast<const char *>("Failed initialization of vertex component array!");
        uint8_t *const vertexLock = static_cast<uint8_t *>(vertices->Lock(1, 0, 0));
        uint32_t i = 0;
        for (const PartRef &part : mParts) {
            FillVertices(part.mPtr, vertexLock, part.mPtr->mFormat.mPtr, i);
            ++i;
        }

        com = GZCOM();
        mIndexArray.Reset();
        raw = nullptr;
        com->GetClassObject(kIndexArrayClass, kIndexArrayIid, &raw);
        mIndexArray.mPtr = static_cast<cIGZUnknown *>(raw);
        auto *const indices = static_cast<cIStaticVertexArray *>(mIndexArray.mPtr);
        if (!indices->Create(device, indexBytes, kArrayKind))
            throw static_cast<const char *>("Failed initialization of vertex index array!");
        uint16_t *const indexLock = static_cast<uint16_t *>(indices->Lock(1, 0, 0));
        i = 0;
        for (const PartRef &part : mParts) {
            FillIndices(part.mPtr, indexLock, i);
            ++i;
        }
        static_cast<cIStaticVertexArray *>(mIndexArray.mPtr)->Unlock();
        static_cast<cIStaticVertexArray *>(mVertexArray.mPtr)->Unlock();
    } catch (const char *) {
        cGeometryNode::Reset();
    }
}

void cPoolGeometryNode::CheckLayout()
{
    static_assert(offsetof(cPoolGeometryNode, mParts) == 0x134, "mParts");
    static_assert(offsetof(cPoolGeometryNode, mGrid) == 0x140, "mGrid");
    static_assert(offsetof(cPoolGeometryNode, mTime) == 0x148, "mTime");
    static_assert(offsetof(cPoolGeometryNode, mDisturbScale) == 0x160, "mDisturbScale");
    static_assert(sizeof(cPoolGeometryNode) == kSize, "cPoolGeometryNode size");
    static_assert(offsetof(cPoolGeomPart, mIndices) == 0x6c, "mIndices");
    static_assert(offsetof(cPoolGeomPart, mFormat) == 0xb0, "mFormat");
    static_assert(sizeof(cPoolGeomPart) == cPoolGeomPart::kSize, "cPoolGeomPart size");
}

cPoolGeometryNode *__fastcall cPoolGeometryNodeAdapters::Construct(cPoolGeometryNode *self, void *, uint32_t)
{
    return ::new (self) cPoolGeometryNode;
}

} // namespace nTSSG
