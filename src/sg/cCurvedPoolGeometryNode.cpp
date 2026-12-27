// nTSSG::cCurvedPoolGeometryNode (lane 261207b). Layout and faces: src/sg/cCurvedPoolGeometryNode.h.
#include "sg/cCurvedPoolGeometryNode.h"

#include "compgeom/Matrix4.h" // Matrix4FromRotationScaleTranslation
#include "compgeom/Rigid.h"   // QuaternionToMatrix
#include "game/game.h"
#include "game/vtable.h" // As
#include "gz/GraphicServices.h" // GetVertexFormatsManagerCached
#include "ifaces/cIGZPersistReader.h"
#include "ifaces/cIGZPersistWriter.h"
#include "ifaces/cITSSGSystem.h"
#include "misc/Quaternion.h"
#include "misc/UtilitiesE.h"  // GetCachedQueriedObject
#include "rz/StaticGetters.h" // GetWallPartitions
#include "rz/cRZString.h"
#include "sg/LotPartGeometry.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h" // FillGeometryContainer
#include "sg/SgSystemService.h"
#include "sg/TerrainMeshParts.h" // HeldRange
#include "sg/cLightMapManager.h"
#include "sg/cMaterialManager.h"
#include "sg/cObjectGraphNodeImpl.h" // NewTypeName
#include "sg/cShape.h"
#include "sg/cSubsetBindingIterator.h"
#include "sg/cITSSGSystem.h"
#include "sg/cWallManager.h"
#include "sg/cWorldCurvedPoolQueries.h"
#include "world/WorldHeights.h"
#include "world/WorldService.h"
#include "world/WorldTileMath.h"
#include "world/cPartitionManager.h"
#include "world/cWorldDB.h"

#include <algorithm>
#include <bit>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <new>

namespace nTSSG {

using nGZGraphic4::cIVertexFormat;
using nGZGraphic4::cIVertexFormatsManager;
using nGZSceneGraph::cGeometryNode;

static_assert(sizeof(cCurvedPoolGeometryNode) == cCurvedPoolGeometryNode::kSize, "cCurvedPoolGeometryNode size");
static_assert(offsetof(cCurvedPoolGeometryNode, mParts) == 0x138, "curved pool parts");
static_assert(offsetof(cCurvedPoolGeometryNode, mNames) == 0x140, "curved pool names");
static_assert(offsetof(cCurvedPoolGeometryNode, mSegmentNames) == 0x148, "curved pool segment names");
static_assert(offsetof(cCurvedPoolGeometryNode, mNameSegments) == 0x150, "curved pool name segments");
static_assert(offsetof(cCurvedPoolGeometryNode, mFormat) == 0x158, "curved pool format");
static_assert(sizeof(cCurvedPoolGeomPart) == cCurvedPoolGeomPart::kSize, "curved pool part size");
static_assert(offsetof(cCurvedPoolGeomPart, mBuffers) == 0x08, "part buffers");
static_assert(offsetof(cCurvedPoolGeomPart, mIndices) == 0x6c, "part indices");
static_assert(offsetof(cCurvedPoolGeomPart, mBox) == 0x78, "part bounds");
static_assert(offsetof(cCurvedPoolGeomPart, mFormat) == 0x90, "part format");
static_assert(offsetof(CurvedPoolRecord, mDirection) == 0x10, "curved pool record");

namespace {

// The vertex element usages EnsureVertexFormat builds the format from.
constexpr uint32_t kPosition = 0x5b830781;
constexpr uint32_t kNormal = 0x3b83078b;
constexpr uint32_t kTexCoord = 0xbb8307ab;
// Element types.
constexpr uint32_t kFloat3 = 2;
constexpr uint32_t kFloat2 = 1;

constexpr float kHalfPi = 1.5707964f;
constexpr int32_t kWallLevel = -1;   // the curved wall's segments sit on level -1
constexpr int32_t kNoAtlas = -1;     // the top's material takes no light-map page
constexpr const char *kWallTopPattern = "wall_top";
constexpr const char *kWallMask = "wallSolid_mask";

// The light-map shape's v along the curve: above the first threshold the first straight, then the second, then the
// first curve segment; the rest is the last.
constexpr float kFirstStraight = 0.8f;
constexpr float kSecondStraight = 0.5f;
constexpr double kFirstCurve = 0.3; // compared as a double

// The four wall segments around a pool corner, in order along the wall: from the start corner two steps along the
// pool's side, then two steps turned. Per pool direction (0, 2, 4, 6): the start corner's offset from the pool's tile,
// the step along and the step turned.
struct CornerPath {
    float startX, startY;
    float alongX, alongY;
    float turnX, turnY;
};
constexpr CornerPath kCornerPaths[4] = {
    {-1.0f, +1.0f, +1.0f, 0.0f, 0.0f, -1.0f},
    {-1.0f, -1.0f, 0.0f, +1.0f, +1.0f, 0.0f},
    {+1.0f, -1.0f, -1.0f, 0.0f, 0.0f, +1.0f},
    {+1.0f, +1.0f, 0.0f, -1.0f, -1.0f, 0.0f},
};
constexpr size_t kPathSegments = 4;

// An unknown direction leaves every segment at -1, -1 on level 0.
void CornerSegments(const float *tile, uint32_t direction, WallSegment (&out)[kPathSegments])
{
    for (WallSegment &segment : out) segment = {{-1.0f, -1.0f, 0}, {-1.0f, -1.0f, 0}};
    if (direction > 6 || direction % 2 != 0) return;
    const CornerPath &path = kCornerPaths[direction / 2];
    nTSWorld::LayerVertex at{tile[0] + path.startX, tile[1] + path.startY, kWallLevel};
    for (size_t i = 0; i < kPathSegments; ++i) {
        const bool along = i < 2;
        const nTSWorld::LayerVertex next{at.x + (along ? path.alongX : path.turnX),
                                         at.y + (along ? path.alongY : path.turnY), kWallLevel};
        out[i] = {at, next};
        at = next;
    }
}

WallKey KeyOf(const WallSegment &segment)
{
    return {segment.from.x, segment.from.y, uint32_t(segment.from.level),
            segment.to.x,   segment.to.y,   uint32_t(segment.to.level)};
}

// A wall segment's light-map rectangle: its corner and size.
struct WallLightRect {
    float origin[2];
    float size[2];
};
WallLightRect LightRectOf(cILightMapManager *lights, const WallSegment &segment, uint32_t *atlas)
{
    const WallKey key = KeyOf(segment);
    float uv0[2];
    float uv1[2];
    lights->GetWallUV(&key, uv0, uv1, atlas);
    return {{uv0[0], uv0[1]}, {uv1[0] - uv0[0], uv1[1] - uv0[1]}};
}

const CurvedPoolRecord *FindPool(int32_t id)
{
    return As<cIWorldCurvedPoolQueries>(worldsvc::CachedWorldDB()->GetCurvedPools())->GetPool(id);
}

nGZSceneGraph::cIMaterialManager *Materials()
{
    return static_cast<nGZSceneGraph::cIMaterialManager *>(GetCachedQueriedObject());
}

nGZCompGeom::Vec3 VecOf(const LotGeometryVectors::Vector3 &p) { return {p.v[0], p.v[1], p.v[2]}; }

const char *SubsetName(const nGZSceneGraph::cSubsetBinding &binding)
{
    return binding.mName;
}

void ReleaseBindings(nGZSceneGraph::SubsetBindingRange &bindings)
{
    if (bindings.mEnd) bindings.mEnd->Release();
    if (bindings.mBegin) bindings.mBegin->Release();
    if (bindings.mCursor) bindings.mCursor->Release();
}

// PlacePoolPart and PlaceWallPart: `shape`'s geometry turned to the pool's direction and set on the ground at its tile
// (the wall's a level up, then each vertex snapped to the half-tile grid and dropped onto the ground there).
void PlaceOnPool(const CurvedPoolRecord *pool, nGZSceneGraph::cIShape *shape, cCurvedPoolGeomPart *part, bool wall)
{
    nGZSceneGraph::cIGeometryDataContainer *container = nullptr;
    nGZSceneGraph::FillGeometryContainer(As<nGZSceneGraph::cICompositionTreeNode>(shape), &container);
    if (!container) return;
    {
        nTSWorld::WorldPoint at;
        worldmath::TileToFloats(&at.x, pool->mTile);
        if (wall) ++at.level;
        float position[3];
        worldmath::WithGroundHeight(position, &at.x);

        const int32_t turns = (static_cast<int32_t>(pool->mDirection) + 6) % 8;
        const float angle = static_cast<float>(turns) * kHalfPi * 0.5f;
        const float axis[3] = {0.0f, 0.0f, 1.0f};
        const math::Quaternion rotation = math::Quaternion::FromAxisHalfAngle(axis, static_cast<double>(angle * 0.5f));
        float turn[9];
        nGZCompGeom::QuaternionToMatrix(turn, &rotation.x);
        const float scale[3] = {1.0f, 1.0f, 1.0f};
        float matrix[16];
        nGZCompGeom::Matrix4FromRotationScaleTranslation(turn, scale, position, matrix);

        std::vector<LotGeometryVectors> buffers;
        FillLotGeometryBuffers(container, matrix, &buffers);
        // ORIGINAL-BUG: the first buffer set is read unchecked; a container without linkages reads past an empty vector
        // (the pool shapes always have one). Ours reads an empty set then.
        if (buffers.empty()) buffers.emplace_back();
        LotGeometryVectors &into = part->mBuffers;
        into.mPositions = buffers[0].mPositions;
        into.mNormals = buffers[0].mNormals;
        for (int set = 0; set < 3; ++set) into.mTexCoords[set] = buffers[0].mTexCoords[0];
        terrainmesh::HeldRange<uint16_t> range;
        container->GetGroupVertexIndices(&range.r, 0);
        AppendIndexRange(&range.r, &part->mIndices);

        if (wall) {
            for (LotGeometryVectors::Vector3 &p : into.mPositions) {
                const float x = SnapToHalf(p.v[0]);
                const float y = SnapToHalf(p.v[1]);
                const nTSWorld::WorldPoint ground{x, y, 0};
                p.v[0] = x;
                p.v[1] = y;
                // The original adds 0.0 to the height before narrowing it: no change to any value, so not repeated.
                p.v[2] = static_cast<float>(worldheights::GroundHeightAt(&ground));
            }
        }
        part->mBox.min = {FLT_MAX, FLT_MAX, FLT_MAX};
        part->mBox.max = {-FLT_MAX, -FLT_MAX, -FLT_MAX};
        for (const LotGeometryVectors::Vector3 &p : into.mPositions) part->mBox.Extend(VecOf(p));
    }
    static_cast<cIGZUnknown *>(container)->Release();
}

} // namespace

float __cdecl SnapToHalf(float v)
{
    const float whole = std::floor(v);
    const float fraction = v - whole;
    float step = 0.0f;
    float distance = fraction;
    if (1.0f - fraction < distance) {
        step = 1.0f;
        distance = 1.0f - fraction;
    }
    if (std::fabs(0.5f - fraction) < distance) step = 0.5f;
    return step + whole;
}

// ---- cCurvedPoolGeomPart ----
cCurvedPoolGeometryNode::cCurvedPoolGeomPart::cCurvedPoolGeomPart()
{
    mBox.min = {FLT_MAX, FLT_MAX, FLT_MAX};
    mBox.max = {-FLT_MAX, -FLT_MAX, -FLT_MAX};
}

cCurvedPoolGeometryNode::cCurvedPoolGeomPart::cCurvedPoolGeomPart(const cCurvedPoolGeomPart &other)
    : mBuffers(other.mBuffers), mIndices(other.mIndices), mBox(other.mBox), mFormat(other.mFormat)
{
    mRefCount = other.mRefCount; // the image's implicit cRZUnknown copy takes the count too (always 0 here)
}

cCurvedPoolGeometryNode::cCurvedPoolGeomPart::~cCurvedPoolGeomPart() {}

// ---- the node ----
cCurvedPoolGeometryNode::cCurvedPoolGeometryNode() {}

cCurvedPoolGeometryNode::~cCurvedPoolGeometryNode() {}

cICurvedPoolGeometryNode *__cdecl cCurvedPoolGeometryNode::Create() { return new cCurvedPoolGeometryNode; }

bool cCurvedPoolGeometryNode::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid == cICurvedPoolGeometryNode::kIid) {
        cICurvedPoolGeometryNode *const face = this;
        *out = face;
        face->AddRef();
        return true;
    }
    return cGeometryNode::QueryInterface(iid, out);
}

bool cCurvedPoolGeometryNode::AddSource(void *source)
{
    // The base interface passes an integer pool id through the void * source parameter.
    const int32_t id = std::bit_cast<int32_t>(source);
    if (mNames.count(id) == 0) {
        if (!mFormat.mPtr) EnsureVertexFormat();
        BuildPoolParts(id);
        BuildWallParts(id);
    }
    return true;
}

void cCurvedPoolGeometryNode::RemoveSource(int32_t id)
{
    const auto range = mNames.equal_range(id);
    for (auto it = range.first; it != range.second; ++it) {
        mParts.erase(it->second);
        const auto segment = mNameSegments.find(it->second);
        if (segment != mNameSegments.end()) {
            const WallSegment wall = segment->second; // held by value: outlives the entry it is read from
            mNameSegments.erase(segment);
            mSegmentNames.erase(wall);
        }
    }
    mNames.erase(id);
}

bool cCurvedPoolGeometryNode::ListSubsetNames(int32_t id, GeometrySubsetNames *out)
{
    return lotparts::ListSubsetNames(*this, id, out);
}

bool cCurvedPoolGeometryNode::FindSegmentName(const WallSegment &segment, GZServiceString *out)
{
    const auto found = mSegmentNames.find(segment);
    if (found == mSegmentNames.end()) return false;
    *out = GZServiceString(found->second.c_str());
    return true;
}

void cCurvedPoolGeometryNode::GetWallSegment(int32_t id, WallSegment *segment, nGZSceneGraph::cIShape **shape)
{
    lotparts::FindSceneNode(kWallShape, shape);
    const CurvedPoolRecord *const pool = FindPool(id);
    float tile[3];
    worldmath::TileToFloats(tile, pool->mTile);
    const float x = tile[0], y = tile[1];
    constexpr float h = 1.0f;
    switch (pool->mDirection) {
    case 0: *segment = {{x - h, y + h, -1}, {x, y + h, -1}}; break;
    case 2: *segment = {{x - h, y - h, -1}, {x - h, y, -1}}; break;
    case 4: *segment = {{x + h, y - h, -1}, {x, y - h, -1}}; break;
    case 6: *segment = {{x + h, y + h, -1}, {x + h, y, -1}}; break;
    default: *segment = {{-1.0f, -1.0f, 0}, {-1.0f, -1.0f, 0}}; break;
    }
}

cPersistTypeInfo cCurvedPoolGeometryNode::GetTypeInfo()
{
    cPersistTypeInfo info;
    info.mName = nGZSceneGraph::NewTypeName("cCurvedPoolGeometryNode");
    info.mTypeId = kTypeId;
    info.mVersion = kVersion;
    return info;
}

void cCurvedPoolGeometryNode::Read(ifaces::cIGZPersistReader *reader)
{
    cPersistTypeInfo info;
    reader->ReadTypeInfo(&info);
    cGeometryNode::Read(reader);
    if (info.mName) info.mName->Release();
}

void cCurvedPoolGeometryNode::Write(ifaces::cIGZPersistWriter *writer)
{
    {
        cPersistTypeInfo info = cCurvedPoolGeometryNode::GetTypeInfo();
        writer->WriteTypeInfo(&info);
        if (info.mName) info.mName->Release();
    }
    cGeometryNode::Write(writer);
}

void cCurvedPoolGeometryNode::EnsureVertexFormat()
{
    if (mFormat.mPtr) return;
    cIVertexFormatsManager *const formats =
        static_cast<cIVertexFormatsManager *>(nGZGraphic4::GetVertexFormatsManagerCached());
    formats->BeginFormat();
    formats->AddElement(0, kFloat3, kPosition, 0);
    formats->AddElement(0, kFloat3, kNormal, 0);
    formats->AddElement(0, kFloat2, kTexCoord, 0);
    formats->AddElement(0, kFloat2, kTexCoord, 1);
    formats->AddElement(0, kFloat2, kTexCoord, 2);
    mFormat.Reset();
    formats->EndFormat(&mFormat.mPtr);
}

void cCurvedPoolGeometryNode::PlacePoolPart(const CurvedPoolRecord *pool, nGZSceneGraph::cIShape *shape,
                                            cCurvedPoolGeomPart *part)
{
    PlaceOnPool(pool, shape, part, false);
}

void cCurvedPoolGeometryNode::PlaceWallPart(const CurvedPoolRecord *pool, nGZSceneGraph::cIShape *shape,
                                            cCurvedPoolGeomPart *part)
{
    PlaceOnPool(pool, shape, part, true);
}

void cCurvedPoolGeometryNode::BuildPoolParts(int32_t id)
{
    cRZString wallName;
    cRZString topName;
    nGZSceneGraph::cIShape *wallShape = nullptr;
    lotparts::FindSceneNode(kWallShape, &wallShape);
    nGZSceneGraph::cIShape *topShape = nullptr;
    lotparts::FindSceneNode(kTopShape, &topShape);
    nGZSceneGraph::cIShape *lightShape = nullptr;
    lotparts::FindSceneNode(kLightMapShape, &lightShape);

    // ORIGINAL-BUG: missing wall or top shapes are not checked: the original calls through the null pointer.
    nGZSceneGraph::SubsetBindingRange wallBindings;
    wallShape->GetSubsetBindings(&wallBindings, nullptr);
    nGZSceneGraph::cIMaterialManager *const materials = Materials();
    nGZSceneGraph::cSubsetBinding wallSubset, wallMaterial;
    wallBindings.mCursor->Get(&wallSubset);
    wallBindings.mCursor->Get(&wallMaterial);
    materials->GetInfo(static_cast<int32_t>(wallMaterial.mMaterial)); // looked up and unused
    nGZSceneGraph::SubsetBindingRange topBindings;
    topShape->GetSubsetBindings(&topBindings, nullptr);
    nGZSceneGraph::cSubsetBinding topSubset;
    topBindings.mCursor->Get(&topSubset);

    {
        cCurvedPoolGeomPart wallPart;
        cCurvedPoolGeomPart topPart;
        cCurvedPoolGeomPart lightPart; // the light-map shape: read for the wall's light-map coordinates, never filed
        const CurvedPoolRecord *const pool = FindPool(id);
        PlacePoolPart(pool, wallShape, &wallPart);
        PlacePoolPart(pool, topShape, &topPart);
        PlacePoolPart(pool, lightShape, &lightPart);

        float tile[3];
        worldmath::TileToFloats(tile, pool->mTile);
        WallSegment path[kPathSegments];
        CornerSegments(tile, pool->mDirection, path);

        auto *const partitions = static_cast<nTSWorld::cIPartitionManager *>(GetWallPartitions());
        const nTSWorld::WorldName pattern = partitions->GetWallRecord(&path[0]);
        auto *const system = As<nTSSG::cITSSGSystem>(GetCachedStateService());
        auto *const walls = static_cast<cIWallManager *>(system->GetWallManager());
        auto *const lights = static_cast<cILightMapManager *>(system->GetLightMapManager());

        // The wall takes the first segment's pattern on its light-map page; the top the plain wall top.
        WallLightRect rects[kPathSegments];
        rects[3] = LightRectOf(lights, path[3], nullptr);
        uint32_t atlas = 0;
        rects[0] = LightRectOf(lights, path[0], &atlas);
        const char *const wallPattern = walls->PatternMaterialName(&pattern.text);
        const uint32_t wallMaterialId =
            walls->BuildWallMaterial(wallPattern, kWallMask, false, static_cast<int32_t>(atlas), true, true);
        wallName.Sprintf(kNameFormat, materials->GetInfo(static_cast<int32_t>(wallMaterialId)).name,
                         SubsetName(wallSubset), id);
        const uint32_t topMaterialId = walls->BuildWallMaterial(kWallTopPattern, kWallMask, false, kNoAtlas, false, false);
        topName.Sprintf(kNameFormat, materials->GetInfo(static_cast<int32_t>(topMaterialId)).name,
                        SubsetName(topSubset), id);
        rects[2] = LightRectOf(lights, path[2], nullptr);
        rects[1] = LightRectOf(lights, path[1], nullptr);

        // The wall's third texture set: its v (kept within 0..1) and the light-map shape's u placed in the rectangle of
        // the segment the light-map shape's v picks. ORIGINAL-BUG: 0x328010 reads the light-map shape at the wall's
        // vertex indices unchecked (the shipped shapes match); ours stops at the light-map shape's end, the wall's
        // vertices past it keeping their first set's coordinates.
        auto &wallUVs = wallPart.mBuffers.mTexCoords[0];
        const auto &lightUVs = lightPart.mBuffers.mTexCoords[0];
        auto &placed = wallPart.mBuffers.mTexCoords[2];
        for (size_t i = 0; i < wallUVs.size() && i < lightUVs.size(); ++i) {
            const float v = std::min(1.0f, std::max(0.0f, wallUVs[i].v[1]));
            const float u = lightUVs[i].v[0];
            const float along = lightUVs[i].v[1];
            const WallLightRect &rect = along > kFirstStraight    ? rects[0]
                                        : along > kSecondStraight ? rects[1]
                                        : along > kFirstCurve     ? rects[2]
                                                                  : rects[3];
            placed[i].v[0] = rect.size[0] * u + rect.origin[0];
            placed[i].v[1] = rect.size[1] * v + rect.origin[1];
        }

        topPart.mFormat = mFormat;
        wallPart.mFormat = topPart.mFormat;
        mParts.insert(std::pair<const std::string, cCurvedPoolGeomPart>(wallName.ToChar(), wallPart));
        mNames.emplace(id, std::string(wallName.ToChar()));
        mSegmentNames.emplace(path[0], std::string(wallName.ToChar()));
        mNameSegments.emplace(std::string(wallName.ToChar()), path[0]);
        mParts.insert(std::pair<const std::string, cCurvedPoolGeomPart>(topName.ToChar(), topPart));
        mNames.emplace(id, std::string(topName.ToChar()));
    }

    ReleaseBindings(topBindings);
    ReleaseBindings(wallBindings);
    if (lightShape) lightShape->Release();
    if (topShape) topShape->Release();
    if (wallShape) wallShape->Release();
}

void cCurvedPoolGeometryNode::BuildWallParts(int32_t id)
{
    cRZString name;
    cRZString stencilName;
    nGZSceneGraph::cIShape *shape = nullptr;
    lotparts::FindSceneNode(kMaskShape, &shape);
    // ORIGINAL-BUG: a missing mask shape is not checked: the original calls through the null pointer.
    nGZSceneGraph::SubsetBindingRange bindings;
    shape->GetSubsetBindings(&bindings, nullptr);
    nGZSceneGraph::cIMaterialManager *const materials = Materials();
    // The cursor's first binding is read twice, into two copies: one gives the subset's name, the other its material.
    nGZSceneGraph::cSubsetBinding subset, material;
    bindings.mCursor->Get(&subset);
    bindings.mCursor->Get(&material);
    const nGZSceneGraph::MaterialInfo info = materials->GetInfo(static_cast<int32_t>(material.mMaterial));

    {
        cCurvedPoolGeomPart part;
        PlaceWallPart(FindPool(id), shape, &part);
        name.Sprintf(kNameFormat, info.name, SubsetName(subset), id);
        stencilName.Sprintf(kNameFormat, kMaskStencil, SubsetName(subset), id);
        part.mFormat = mFormat;
        mParts.insert(std::pair<const std::string, cCurvedPoolGeomPart>(name.ToChar(), part));
        mParts.insert(std::pair<const std::string, cCurvedPoolGeomPart>(stencilName.ToChar(), part));
    }
    mNames.emplace(id, std::string(name.ToChar()));
    mNames.emplace(id, std::string(stencilName.ToChar()));

    ReleaseBindings(bindings);
    if (shape) shape->Release();
}

// The bodies shared with the rug and terrain cutout (sg/LotPartGeometry.h).
void cCurvedPoolGeometryNode::Rebuild() { lotparts::Rebuild(*this); }
void cCurvedPoolGeometryNode::PassParts(uint32_t *vertexTotal, uint32_t *indexTotal)
{
    lotparts::PassParts(*this, vertexTotal, indexTotal);
}
void cCurvedPoolGeometryNode::MakeDeviceBuffers(uint32_t vertexTotal, uint32_t indexTotal)
{
    lotparts::MakeDeviceBuffers(*this, vertexTotal, indexTotal);
}
void cCurvedPoolGeometryNode::FillVertices(cCurvedPoolGeomPart *part, uint8_t *lock, cIVertexFormat *format, uint32_t i)
{
    lotparts::FillVertices(*this, *part, lock, format, i);
}
void cCurvedPoolGeometryNode::FillIndices(const cCurvedPoolGeomPart *part, uint16_t *indices, uint32_t i)
{
    lotparts::FillIndices(*this, *part, indices, i);
}

// ---- the adapters ----
using A = cCurvedPoolGeometryNodeAdapters;

cCurvedPoolGeometryNode *__fastcall A::Construct(Self *self, void *, uint32_t)
{
    return ::new (self) cCurvedPoolGeometryNode;
}
void __fastcall A::Destruct(Self *self, void *) { self->cCurvedPoolGeometryNode::~cCurvedPoolGeometryNode(); }
cCurvedPoolGeometryNode *__fastcall A::DeletingDestruct(Self *self, void *, uint32_t flags)
{
    self->cCurvedPoolGeometryNode::~cCurvedPoolGeometryNode();
    if (flags & 1) ::operator delete(self, cCurvedPoolGeometryNode::kSize);
    return self;
}
cICurvedPoolGeometryNode *__cdecl A::Create() { return cCurvedPoolGeometryNode::Create(); }
bool __fastcall A::QueryInterface(Self *self, void *, uint32_t iid, void **out)
{
    return self->cCurvedPoolGeometryNode::QueryInterface(iid, out);
}
bool __fastcall A::AddSource(Self *self, void *, void *source) { return self->cCurvedPoolGeometryNode::AddSource(source); }
void __fastcall A::RemoveSource(Self *self, void *, int32_t id) { self->cCurvedPoolGeometryNode::RemoveSource(id); }
bool __fastcall A::ListSubsetNames(Self *self, void *, int32_t id, GeometrySubsetNames *out)
{
    return self->cCurvedPoolGeometryNode::ListSubsetNames(id, out);
}
bool __fastcall A::FindSegmentName(Self *self, void *, const WallSegment *segment, GZServiceString *out)
{
    return self->cCurvedPoolGeometryNode::FindSegmentName(*segment, out);
}
void __fastcall A::GetWallSegment(Self *self, void *, int32_t id, WallSegment *segment, nGZSceneGraph::cIShape **shape)
{
    self->cCurvedPoolGeometryNode::GetWallSegment(id, segment, shape);
}
cPersistTypeInfo *__fastcall A::GetTypeInfo(void *face, void *, cPersistTypeInfo *out)
{
    *out = FromPersist(face)->cCurvedPoolGeometryNode::GetTypeInfo();
    return out;
}
void __fastcall A::Write(void *face, void *, ifaces::cIGZPersistWriter *writer)
{
    FromPersist(face)->cCurvedPoolGeometryNode::Write(writer);
}
void __fastcall A::EnsureVertexFormat(Self *self, void *) { self->EnsureVertexFormat(); }
cCurvedPoolGeomPart *__fastcall A::ConstructPart(Part *self, void *) { return ::new (self) Part; }
cCurvedPoolGeomPart *__fastcall A::CopyPart(Part *self, void *, const Part *other)
{
    return ::new (self) Part(*other);
}

} // namespace nTSSG
