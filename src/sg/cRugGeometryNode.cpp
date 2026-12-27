// nTSSG::cRugGeometryNode (lane 261207a). Layout and faces: src/sg/cRugGeometryNode.h.
#include "sg/cRugGeometryNode.h"

#include "game/vtable.h"        // As
#include "gz/GraphicServices.h" // GetVertexFormatsManagerCached
#include "ifaces/TreeOwner.h"
#include "ifaces/cIGZPersistReader.h"
#include "ifaces/cIGZPersistWriter.h"
#include "ifaces/cTSObject.h"
#include "misc/UtilitiesE.h" // GetCachedQueriedObject
#include "rz/cRZIniFile.h"   // rzini::TrimBoth
#include "rz/cRZString.h"
#include "sg/LotPartGeometry.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h" // ShapeRefOfNodeOrSubtree
#include "sg/SgSystemService.h"
#include "sg/TerrainMeshParts.h" // HeldRange
#include "sg/cLightMapManager.h"
#include "sg/cLotImposterDisplay.h" // FirstShapeOfNode, FirstShapeOfSubtree
#include "sg/cMaterialManager.h"
#include "sg/cObject.h"            // cIObject
#include "sg/cObjectGraphNodeImpl.h" // NewTypeName
#include "sg/cShape.h"
#include "sg/cSubsetBindingIterator.h"
#include "sg/cITSSGSystem.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSString.h"
#include "world/WorldHeights.h"
#include "world/WorldIterators.h"
#include "world/WorldTileMath.h"
#include "world/cWorldDB.h" // WorldPoint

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
using nTSWorld::WorldPoint;

static_assert(sizeof(cRugGeometryNode) == cRugGeometryNode::kSize, "cRugGeometryNode size");
static_assert(offsetof(cRugGeometryNode, mParts) == 0x138, "rug parts");
static_assert(offsetof(cRugGeometryNode, mNames) == 0x140, "rug names");
static_assert(offsetof(cRugGeometryNode, mFormat) == 0x148, "rug format");
static_assert(sizeof(cRugGeomPart) == cRugGeomPart::kSize, "rug part size");
static_assert(offsetof(cRugGeomPart, mBuffers) == 0x08, "rug part buffers");
static_assert(offsetof(cRugGeomPart, mIndices) == 0x6c, "rug part indices");
static_assert(offsetof(cRugGeomPart, mBox) == 0x78, "rug part bounds");
static_assert(offsetof(cRugGeomPart, mFormat) == 0x90, "rug part format");

namespace {

// The vertex element usages EnsureVertexFormat builds the format from.
constexpr uint32_t kPosition = 0x5b830781;
constexpr uint32_t kNormal = 0x3b83078b;
constexpr uint32_t kTexCoord = 0xbb8307ab;
constexpr uint32_t kFloat3 = 2, kFloat2 = 1; // element types

constexpr uint16_t kModelNameTable = 0x85;
constexpr uint32_t kModelClassId = 0xfa1c39f7, kModelNodeIid = 0xfa1c39ed; // an object's model node
constexpr uint32_t kCompositionNodeIid = 0xe519c92c;                       // what FindModel is asked for
constexpr const char *kTextureModelSuffix = "TexInfo";

// A cTSString loaded from a string table, destroyed at the end of its scope.
struct TableText {
    union {
        cTSString value;
    };
    TableText(uint16_t table, uint16_t entry, uint32_t group)
    {
        value.Construct(table, entry, group, uint8_t(1), cTSString::kStringTableType);
    }
    ~TableText() { value.Destruct(); }
    TableText(const TableText &) = delete;
    TableText &operator=(const TableText &) = delete;
};

} // namespace

// ---- cRugGeomPart ----
cRugGeometryNode::cRugGeomPart::cRugGeomPart()
{
    mBox.min = {FLT_MAX, FLT_MAX, FLT_MAX};
    mBox.max = {-FLT_MAX, -FLT_MAX, -FLT_MAX};
}

cRugGeometryNode::cRugGeomPart::cRugGeomPart(const cRugGeomPart &other)
    : mBuffers(other.mBuffers), mIndices(other.mIndices), mBox(other.mBox), mFormat(other.mFormat)
{
    mRefCount = other.mRefCount;
}

cRugGeometryNode::cRugGeomPart::~cRugGeomPart() {}

// ---- cRugGeometryNode ----
cRugGeometryNode::cRugGeometryNode() {}
cRugGeometryNode::~cRugGeometryNode() {}

cIRugGeometryNode *__cdecl cRugGeometryNode::Create() { return new cRugGeometryNode; }

bool cRugGeometryNode::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid == cIRugGeometryNode::kIid) {
        cIRugGeometryNode *const face = this;
        *out = face;
        face->AddRef();
        return true;
    }
    return cGeometryNode::QueryInterface(iid, out);
}

cPersistTypeInfo cRugGeometryNode::GetTypeInfo()
{
    cPersistTypeInfo info;
    info.mName = nGZSceneGraph::NewTypeName("cRugGeometryNode");
    info.mTypeId = kTypeId;
    info.mVersion = kVersion;
    return info;
}

void cRugGeometryNode::Read(ifaces::cIGZPersistReader *reader)
{
    cPersistTypeInfo info;
    reader->ReadTypeInfo(&info);
    cGeometryNode::Read(reader);
    if (info.mName) info.mName->Release();
}

void cRugGeometryNode::Write(ifaces::cIGZPersistWriter *writer)
{
    {
        cPersistTypeInfo info = cRugGeometryNode::GetTypeInfo();
        writer->WriteTypeInfo(&info);
        if (info.mName) info.mName->Release();
    }
    cGeometryNode::Write(writer);
}

void cRugGeometryNode::EnsureVertexFormat()
{
    if (mFormat.mPtr) return;
    cIVertexFormatsManager *const formats =
        static_cast<cIVertexFormatsManager *>(nGZGraphic4::GetVertexFormatsManagerCached());
    formats->BeginFormat();
    formats->AddElement(0, kFloat3, kPosition, 0);
    formats->AddElement(0, kFloat3, kNormal, 0);
    formats->AddElement(0, kFloat2, kTexCoord, 0);
    formats->AddElement(0, kFloat2, kTexCoord, 1);
    mFormat.Reset();
    formats->EndFormat(&mFormat.mPtr);
}

bool __cdecl cRugGeometryNode::ModelName(cRZString *out, ifaces::cTSObject *source)
{
    out->mString.clear();
    uint16_t id = source->GetAttribute(0);
    if (!id) {
        auto *const definition = As<cITSObjectSelector>(source->GetObjectInfo());
        id = static_cast<uint16_t>(definition->GetDefinitionFieldCC());
        if (!id) return false;
    }
    const uint32_t group = source->GetTreeOwner()->GetGroupId();
    {
        const TableText text(kModelNameTable, static_cast<uint16_t>(id + 1), group);
        out->Copy(text.value.mString);
    }
    rzini::TrimBoth(*out);
    return true;
}

namespace {

// Light-map placement of a rug's triangles.
constexpr float kDeckLift = 0.75f;      // 0xdac534: a deck foundation's floor over the ground
constexpr double kSameCorner = 1e-5;    // how near a vertex must be to a quadrant corner to take its coordinates
constexpr float kHalf = 0.5f;           // 0xd9c694
constexpr float kThird = 3.0f;          // a triangle's centre: the sum of its corners divided by this

// A quadrant as the light-map manager is handed it: the tile, then the quadrant bit as its users' flags.
FloorUse FloorUseOf(const worldmath::TileQuadrant &q)
{
    FloorUse use{};
    use.key = {q.x, q.y, q.level};
    use.flags = q.quadrant;
    return use;
}

worlditer::TileCoordQuadrant CoordOf(const worldmath::TileQuadrant &q) { return {q.x, q.y, q.level, q.quadrant}; }

// The quadrant bit's number (the highest bit set; 0 for none).
uint32_t SideOf(uint8_t quadrant)
{
    uint32_t side = 0;
    while (quadrant >> (side + 1)) ++side;
    return side;
}

// The point with its level replaced by the nearest ground level under it.
WorldPoint OnNearestLevel(const nGZCompGeom::Vec3 &point)
{
    int32_t in[3], words[3];
    std::memcpy(in, &point, sizeof in);
    worldmath::WithTileValue(words, in);
    WorldPoint out;
    std::memcpy(&out, words, sizeof out);
    return out;
}

nGZCompGeom::Vec3 VecOf(const LotGeometryVectors::Vector3 &p) { return {p.v[0], p.v[1], p.v[2]}; }

} // namespace

void __cdecl cRugGeometryNode::QuadrantTriangleUVs(const worldmath::TileQuadrant *tile, uint32_t side,
                                                   cILightMapManager *lights, QuadrantUVs *out)
{
    const FloorUse use = FloorUseOf(*tile);
    float low[2], high[2];
    lights->GetFloorUV(&use, low, high);
    auto corners = [out](float u0, float v0, float u1, float v1) {
        out->point[0][0] = u0;
        out->point[0][1] = v0;
        out->point[1][0] = u1;
        out->point[1][1] = v1;
    };
    switch (side) {
    case 0: corners(low[0], high[1], low[0], low[1]); break;
    case 1: corners(high[0], high[1], low[0], high[1]); break;
    case 2: corners(high[0], low[1], high[0], high[1]); break;
    case 3: corners(low[0], low[1], high[0], low[1]); break;
    default: break;
    }
    out->point[2][0] = (low[0] + high[0]) * kHalf;
    out->point[2][1] = (low[1] + high[1]) * kHalf;
}

void cRugGeometryNode::BuildTriangles(void *source, nGZSceneGraph::cIShape *shape, cRugGeomPart *vertices,
                                      std::unordered_multimap<uint32_t, uint32_t> *triangles,
                                      std::set<uint32_t> *pages)
{
    nGZSceneGraph::cIGeometryDataContainer *container = nullptr;
    nGZSceneGraph::FillGeometryContainer(As<nGZSceneGraph::cICompositionTreeNode>(shape), &container);
    if (!container) return;

    auto *const object = static_cast<ifaces::cTSObject *>(source);
    void *found = nullptr;
    object->FindModelInterface(kModelClassId, kModelNodeIid, &found);
    auto *const model = static_cast<cIObject *>(found);
    {
        // ORIGINAL-BUG: 0x316e30 reads the model's world transform unchecked (an object without a model node calls
        // through the null pointer; a rug always has one), though it checks the model before releasing it.
        // The shape's geometry placed by the model's world transform (the buffers and index range held to the end).
        const nGZSceneGraph::cRigidTransform world = model->GetWorldTransform();
        nGZCompGeom::RigidTransform3 rigid;
        std::memcpy(&rigid, &world, sizeof rigid);
        float matrix[16];
        rigid.ToMatrix4(matrix);
        std::vector<LotGeometryVectors> buffers;
        FillLotGeometryBuffers(container, matrix, &buffers);
        // ORIGINAL-BUG: 0x316e30 reads the first buffer set unchecked; a container that fills none reads past an empty
        // vector (the rug shapes always fill one). Ours reads an empty set then.
        if (buffers.empty()) buffers.emplace_back();
        LotGeometryVectors &into = vertices->mBuffers;
        into.mPositions = buffers[0].mPositions;
        into.mNormals = buffers[0].mNormals;
        into.mTexCoords[0] = buffers[0].mTexCoords[0];
        into.mTexCoords[1] = buffers[0].mTexCoords[0]; // replaced below where a vertex sits on a light-map corner
        terrainmesh::HeldRange<uint16_t> range;
        container->GetGroupVertexIndices(&range.r, 0);
        AppendIndexRange(&range.r, &vertices->mIndices);

        // Every vertex dropped onto the floor under the object: the ground itself on level 0, else that level's floor.
        WorldPoint at;
        object->GetDefinitionKey(&at);
        float ground[3];
        worldmath::WithGroundHeight(ground, reinterpret_cast<const float *>(&at));
        worldmath::TileQuadrant under;
        worldmath::PositionToTileQuadrant(&under, reinterpret_cast<const float *>(&at));
        const float lift = worldheights::IsDeckFoundationKind4Tile(&under) ? kDeckLift : 0.0f;
        const float floorHeight = ground[2] + lift;
        for (LotGeometryVectors::Vector3 &p : vertices->mBuffers.mPositions) {
            if (at.level == 0) {
                const WorldPoint below{p.v[0], p.v[1], 0};
                p.v[2] = static_cast<float>(worldheights::GroundHeightAt(&below)) + lift;
            } else {
                p.v[2] = floorHeight;
            }
        }

        // Each triangle filed under the light-map page of the floor quadrant at its centre.
        const uint32_t indexCount = static_cast<uint32_t>(vertices->mIndices.size());
        auto *const lights = static_cast<cILightMapManager *>(
            As<nTSSG::cITSSGSystem>(GetCachedStateService())->GetLightMapManager());
        for (uint32_t i = 0; i < indexCount; i += 3) {
            const auto &positions = vertices->mBuffers.mPositions;
            const nGZCompGeom::Vec3 corner[3] = {VecOf(positions[vertices->mIndices[i]]),
                                                 VecOf(positions[vertices->mIndices[i + 1]]),
                                                 VecOf(positions[vertices->mIndices[i + 2]])};
            const nGZCompGeom::Vec3 centre{(corner[2].x + (corner[1].x + corner[0].x)) / kThird,
                                           (corner[2].y + (corner[1].y + corner[0].y)) / kThird,
                                           (corner[2].z + (corner[1].z + corner[0].z)) / kThird};
            const WorldPoint onFloor = OnNearestLevel(centre);
            worldmath::TileQuadrant quadrant;
            worldmath::PositionToTileQuadrant(&quadrant, reinterpret_cast<const float *>(&onFloor));
            QuadrantUVs uv{};
            QuadrantTriangleUVs(&quadrant, SideOf(quadrant.quadrant), lights, &uv);
            const FloorUse use = FloorUseOf(quadrant);
            const uint32_t page = static_cast<uint32_t>(lights->AcquireFloor(&use));
            pages->insert(page);
            triangles->emplace(page, i);

            // A vertex on one of the quadrant triangle's points takes that point's light-map coordinates.
            // ORIGINAL-BUG: the second texture set is written at the index position (i + c), not at the vertex the
            // index names; shared vertices put the coordinates on the wrong vertex, or past the set's end.
            const worlditer::TileCoordQuadrant coord = CoordOf(quadrant);
            worlditer::TileTriangle triangle;
            triangle.Construct(&coord);
            for (int k = 0; !triangle.Done(); ++k, ++triangle.index) {
                worlditer::PointCoord edge;
                float on[3];
                worldmath::WithGroundHeight(on, reinterpret_cast<const float *>(triangle.Edge(&edge)));
                for (uint32_t c = 0; c < 3; ++c) {
                    if (std::fabs(on[0] - corner[c].x) < kSameCorner && std::fabs(on[1] - corner[c].y) < kSameCorner) {
                        // ORIGINAL-BUG: 0x316e30 writes there even past the set's end (more indices than vertices);
                        // ours skips those.
                        if (i + c < vertices->mBuffers.mTexCoords[1].size()) {
                            auto &uv1 = vertices->mBuffers.mTexCoords[1][i + c];
                            uv1.v[0] = uv.point[k][0];
                            uv1.v[1] = uv.point[k][1];
                        }
                        break;
                    }
                }
            }
            triangle.Destroy();
        }
    }

    if (model) static_cast<cIEdithObjectAggregate *>(model)->Release();
    static_cast<cIGZUnknown *>(container)->Release();
}

bool cRugGeometryNode::AddSource(void *source)
{
    if (!source) return false;
    if (mNames.count(source)) return true;
    if (!mFormat.mPtr) EnsureVertexFormat();

    auto *const object = static_cast<ifaces::cTSObject *>(source);
    cRZString modelName;
    cRZString partName;
    if (!ModelName(&modelName, object)) return true;
    uint32_t group = As<cITSObjectSelector>(object->GetObjectInfo())->GetModelGroup();
    modelName.mString += kTextureModelSuffix;
    auto *const system = As<nTSSG::cITSSGSystem>(GetCachedStateService());
    void *model = nullptr;
    // The sixth argument is one the SG system's FindModel ignores; the original passes the object's name.
    system->FindModel(modelName.ToChar(), &group, nullptr, kCompositionNodeIid, &model,
                      static_cast<const char *>(object->GetName()));
    if (!model) return true;

    void *found = nullptr;
    object->FindModelInterface(kModelClassId, kModelNodeIid, &found);
    auto *const objectModel = static_cast<cIObject *>(found);
    cIGZUnknown *const shapeRef = nGZSceneGraph::ShapeRefOfNodeOrSubtree(objectModel);
    if (shapeRef) shapeRef->AddRef();
    cIGZUnknown *objectShape = nullptr;
    FirstShapeOfNode(shapeRef, &objectShape);
    cIGZUnknown *modelShape = nullptr;
    FirstShapeOfSubtree(static_cast<cIGZUnknown *>(model), &modelShape);

    // ORIGINAL-BUG: an object without a shape is not checked: the original calls through the null pointer.
    nGZSceneGraph::SubsetBindingRange bindings;
    As<nGZSceneGraph::cIShape>(objectShape)->GetSubsetBindings(&bindings, nullptr);
    auto *const materials = static_cast<nGZSceneGraph::cIMaterialManager *>(GetCachedQueriedObject());
    nGZSceneGraph::cSubsetBinding subset, material;
    bindings.mCursor->Get(&subset);
    bindings.mCursor->Get(&material);
    const nGZSceneGraph::MaterialInfo info = materials->GetInfo(static_cast<int32_t>(material.mMaterial));

    {
        std::unordered_multimap<uint32_t, uint32_t> triangles;
        cRugGeomPart vertices;
        std::set<uint32_t> pages;
        BuildTriangles(source, As<nGZSceneGraph::cIShape>(modelShape), &vertices, &triangles, &pages);
        // The original formats the source object's address bits directly into the unique part name key.
        const uint32_t sourceAddress = std::bit_cast<uint32_t>(source);
        for (const uint32_t page : pages) {
            partName.Sprintf(kNameFormat, info.name, subset.mName, sourceAddress,
                             static_cast<int32_t>(page));
            mParts.insert(std::pair<const std::string, cRugGeomPart>(partName.ToChar(), cRugGeomPart()));
            mNames.emplace(source, std::string(partName.ToChar()));
            cRugGeomPart &part = mParts.find(std::string(partName.ToChar()))->second;
            part.mFormat = mFormat;

            const auto range = triangles.equal_range(page);
            for (auto it = range.first; it != range.second; ++it) {
                // 16-bit indices, as the original's: a part past 65535 vertices wraps (no rug comes near).
                const uint16_t first = static_cast<uint16_t>(part.VertexCount());
                for (int k = 0; k < 3; ++k) {
                    const size_t from = static_cast<size_t>(it->second + k);
                    part.mBuffers.mPositions.push_back(vertices.mBuffers.mPositions[from]);
                    part.mBuffers.mNormals.push_back(vertices.mBuffers.mNormals[from]);
                    part.mBuffers.mTexCoords[0].push_back(vertices.mBuffers.mTexCoords[0][from]);
                    part.mBuffers.mTexCoords[1].push_back(vertices.mBuffers.mTexCoords[1][from]);
                    part.mIndices.push_back(static_cast<uint16_t>(first + k));
                    const auto &p = part.mBuffers.mPositions[size_t(part.VertexCount()) - 1];
                    nGZCompGeom::Vec3 point{p.v[0], p.v[1], p.v[2]};
                    part.mBox.Extend(point);
                }
            }
        }
    }

    if (bindings.mEnd) bindings.mEnd->Release();
    if (bindings.mBegin) bindings.mBegin->Release();
    if (bindings.mCursor) bindings.mCursor->Release();
    if (modelShape) modelShape->Release();
    if (objectShape) objectShape->Release();
    if (shapeRef) shapeRef->Release();
    if (objectModel) static_cast<cIEdithObjectAggregate *>(objectModel)->Release();
    static_cast<cIGZUnknown *>(model)->Release();
    return true;
}

void cRugGeometryNode::RemoveSource(void *source) { lotparts::RemoveSource(*this, source); }
bool cRugGeometryNode::ListSubsetNames(void *source, GeometrySubsetNames *out)
{
    return lotparts::ListSubsetNames(*this, source, out);
}
void cRugGeometryNode::Rebuild() { lotparts::Rebuild(*this); }
void cRugGeometryNode::PassParts(uint32_t *vertexTotal, uint32_t *indexTotal)
{
    lotparts::PassParts(*this, vertexTotal, indexTotal);
}
void cRugGeometryNode::MakeDeviceBuffers(uint32_t vertexTotal, uint32_t indexTotal)
{
    lotparts::MakeDeviceBuffers(*this, vertexTotal, indexTotal);
}
void cRugGeometryNode::FillVertices(cRugGeomPart *part, uint8_t *lock, cIVertexFormat *format, uint32_t i)
{
    lotparts::FillVertices(*this, *part, lock, format, i);
}
void cRugGeometryNode::FillIndices(const cRugGeomPart *part, uint16_t *indices, uint32_t i)
{
    lotparts::FillIndices(*this, *part, indices, i);
}

// ---- the adapters ----
cRugGeometryNode *__fastcall cRugGeometryNodeAdapters::Construct(Self *self, void *, uint32_t)
{
    return ::new (self) cRugGeometryNode;
}
void __fastcall cRugGeometryNodeAdapters::Destruct(Self *self, void *) { self->cRugGeometryNode::~cRugGeometryNode(); }
cRugGeometryNode *__fastcall cRugGeometryNodeAdapters::DeletingDestruct(Self *self, void *, uint32_t flags)
{
    self->cRugGeometryNode::~cRugGeometryNode();
    if (flags & 1) ::operator delete(self, cRugGeometryNode::kSize);
    return self;
}
cIRugGeometryNode *__cdecl cRugGeometryNodeAdapters::Create() { return cRugGeometryNode::Create(); }
bool __fastcall cRugGeometryNodeAdapters::QueryInterface(Self *self, void *, uint32_t iid, void **out)
{
    return self->cRugGeometryNode::QueryInterface(iid, out);
}
bool __fastcall cRugGeometryNodeAdapters::AddSource(Self *self, void *, void *source)
{
    return self->cRugGeometryNode::AddSource(source);
}
void __fastcall cRugGeometryNodeAdapters::RemoveSource(Self *self, void *, void *source)
{
    // The body the rug and cutout vtables share: the same member layout, so one entry serves both.
    self->cRugGeometryNode::RemoveSource(source);
}
bool __fastcall cRugGeometryNodeAdapters::ListSubsetNames(Self *self, void *, void *source, GeometrySubsetNames *out)
{
    return self->cRugGeometryNode::ListSubsetNames(source, out);
}
cPersistTypeInfo *__fastcall cRugGeometryNodeAdapters::GetTypeInfo(void *face, void *, cPersistTypeInfo *out)
{
    *out = FromPersist(face)->cRugGeometryNode::GetTypeInfo();
    return out;
}
void __fastcall cRugGeometryNodeAdapters::Write(void *face, void *, ifaces::cIGZPersistWriter *writer)
{
    FromPersist(face)->cRugGeometryNode::Write(writer);
}
void __fastcall cRugGeometryNodeAdapters::EnsureVertexFormat(Self *self, void *) { self->EnsureVertexFormat(); }

} // namespace nTSSG
