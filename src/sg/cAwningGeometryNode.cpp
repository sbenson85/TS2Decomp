// nTSSG::cAwningGeometryNode (lane 261207c). Layout and faces: src/sg/cAwningGeometryNode.h.
#include "sg/cAwningGeometryNode.h"

#include "ifaces/cIGZPersistReader.h"

#include "ifaces/cIGZPersistWriter.h"
#include "ifaces/cIPartitionManager.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSSGSystem.h"
#include "rz/StaticGetters.h"
#include "compgeom/Matrix4.h" // Matrix4FromRotationScaleTranslation
#include "compgeom/Rigid.h"   // QuaternionToMatrix
#include "sg/AwningTileQueries.h"
#include "sg/SGUtilities.h" // FillGeometryContainer
#include "sg/TerrainMeshParts.h" // HeldRange
#include "sg/cGeometryDataContainerClass.h"
#include "sg/cShape.h"
#include "simantics/SimGeometry.h" // TileCentre
#include "sg/SGNodeInterfaces.h"
#include "sg/SgSystemService.h"
#include "ts/cTSCatalog.h"
#include "world/WorldService.h"
#include "world/WorldTileMath.h"
#include "world/cWorldDB.h"
#include "sg/LotPartGeometry.h"
#include "sg/cObjectGraphNodeImpl.h" // NewTypeName

#include <cfloat>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <new>

namespace nTSSG {

using nGZGraphic4::cIVertexFormat;
using nGZSceneGraph::cGeometryNode;
using nGZSceneGraph::cIGeometryDataContainer;
using nGZSceneGraph::cIShape;

static_assert(sizeof(cAwningGeometryNode) == cAwningGeometryNode::kSize, "cAwningGeometryNode size");
static_assert(offsetof(cAwningGeometryNode, mParts) == 0x13c, "awning parts");
static_assert(offsetof(cAwningGeometryNode, mNames) == 0x144, "awning names");
static_assert(offsetof(cAwningGeometryNode, mTileSources) == 0x14c, "awning tile sources");
static_assert(offsetof(cAwningGeometryNode, mUnidentified154) == 0x154, "awning reference");
static_assert(sizeof(cAwningPiece) == cAwningPiece::kSize, "awning piece size");
static_assert(offsetof(cAwningPiece, mIndices) == 0x6c, "awning piece indices");
static_assert(offsetof(cAwningPiece, mBox) == 0x78, "awning piece bounds");
static_assert(offsetof(cAwningPiece, mTile) == 0x90, "awning piece tile");
static_assert(sizeof(cAwningGeomPart) == cAwningGeomPart::kSize, "awning part size");
static_assert(offsetof(cAwningGeomPart, mFormat) == 0x20, "awning part format");
static_assert(offsetof(cAwningGeomPart, mPieces) == 0x24, "awning part pieces");
static_assert(offsetof(cAwningGeomPart, mDirty) == 0x34, "awning part dirty");

namespace {

void MakeEmpty(nGZCompGeom::BoundBox &box)
{
    box.min = {FLT_MAX, FLT_MAX, FLT_MAX};
    box.max = {-FLT_MAX, -FLT_MAX, -FLT_MAX};
}

} // namespace

// A shape and its geometry container, as the lookups fill them (the container released first).
struct cAwningGeometryNode::HeldModel {
    cIGZUnknown *mModel = nullptr;
    cIGeometryDataContainer *mContainer = nullptr;
    HeldModel() = default;
    HeldModel(const HeldModel &) = delete;
    HeldModel &operator=(const HeldModel &) = delete;
    ~HeldModel()
    {
        if (mContainer) static_cast<cIGZUnknown *>(mContainer)->Release();
        if (mModel) mModel->Release();
    }
};

// ---- the piece and the part ----
cAwningGeometryNode::cAwningPiece::cAwningPiece() { MakeEmpty(mBox); }
cAwningGeometryNode::cAwningPiece::~cAwningPiece() {}

cAwningGeometryNode::cAwningGeomPart::cAwningGeomPart() { MakeEmpty(mBox); }

cAwningGeometryNode::cAwningGeomPart::~cAwningGeomPart() {}

void cAwningGeometryNode::cAwningGeomPart::Update()
{
    if (!mDirty) return;
    mVertexCount = 0;
    mIndexCount = 0;
    MakeEmpty(mBox);
    // Precondition: a dirty part has a piece (RemoveTile drops a part with its last).
    const cAwningPiece *const first = mPieces.begin()->second.mPtr;
    mFormat.Reset();
    const uint32_t flags = first->mBuffers.mFlags.to_ulong();
    LotGeometryVertexFormat(&flags, &mFormat.mPtr);
    for (const auto &entry : mPieces) {
        mVertexCount += static_cast<uint32_t>(entry.second.mPtr->mBuffers.mPositions.size());
        mIndexCount += static_cast<uint32_t>(entry.second.mPtr->mIndices.size());
    }
    for (const auto &entry : mPieces) mBox.Grow(entry.second.mPtr->mBox);
    mDirty = false;
}

// ---- the node ----
cAwningGeometryNode::cAwningGeometryNode() {}
cAwningGeometryNode::~cAwningGeometryNode() {}

cIAwningGeometryNode *__cdecl cAwningGeometryNode::Create() { return new cAwningGeometryNode; }

bool cAwningGeometryNode::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid == cIAwningGeometryNode::kIid) {
        cIAwningGeometryNode *const face = this;
        *out = face;
        face->AddRef();
        return true;
    }
    return cGeometryNode::QueryInterface(iid, out);
}

cPersistTypeInfo cAwningGeometryNode::GetTypeInfo()
{
    cPersistTypeInfo info;
    info.mName = nGZSceneGraph::NewTypeName("cAwningGeometryNode");
    info.mTypeId = kTypeId;
    info.mVersion = kVersion;
    return info;
}

void cAwningGeometryNode::Read(ifaces::cIGZPersistReader *reader)
{
    cPersistTypeInfo info;
    reader->ReadTypeInfo(&info);
    cGeometryNode::Read(reader);
    if (info.mName) info.mName->Release();
}

void cAwningGeometryNode::Write(ifaces::cIGZPersistWriter *writer)
{
    {
        cPersistTypeInfo info = cAwningGeometryNode::GetTypeInfo();
        writer->WriteTypeInfo(&info);
        if (info.mName) info.mName->Release();
    }
    cGeometryNode::Write(writer);
}

// ---- the tile filing ----
void cAwningGeometryNode::FileTile(const AwningCell *tile, cAwningPiece *piece, const char *name)
{
    cAwningGeomPart &part = mParts.try_emplace(name).first->second;
    part.mDirty = true;
    part.mPieces.emplace(*tile, nGZSceneGraph::cGeometryNodeRef<cAwningPiece>(piece));
    mNames.emplace(*tile, name);
}

void cAwningGeometryNode::RemoveTile(const AwningCell *tile)
{
    const auto range = mNames.equal_range(*tile);
    for (auto name = range.first; name != range.second; ++name) {
        // Every filed name has its part, and the part a piece on the tile.
        const auto part = mParts.find(name->second);
        part->second.mPieces.erase(part->second.mPieces.lower_bound(*tile));
        if (part->second.mPieces.empty()) mParts.erase(part);
        else part->second.mDirty = true;
    }
    mNames.erase(*tile);
    mTileSources.erase(*tile);
}

// ---- the tiles ----
void cAwningGeometryNode::FindShapeByName(const char *name, cIGZUnknown **out)
{
    *out = nullptr;
    if (!name) return;
    auto *const system = static_cast<ifaces::cITSSGSystem *>(GetCachedStateService());
    cRZString own(name);
    own.mString += '_';
    own.mString += name;
    if (system->FindShape(const_cast<char *>(own.mString.c_str()), reinterpret_cast<void **>(out))) return;
    cRZString shared(name);
    shared.mString += "_awning";
    static_cast<ifaces::cITSSGSystem *>(GetCachedStateService())
        ->FindShape(const_cast<char *>(shared.mString.c_str()), reinterpret_cast<void **>(out));
}

void cAwningGeometryNode::FindModel(const AwningTileSource *source, const int32_t *kind, cIGZUnknown **model)
{
    auto *const catalog = reinterpret_cast<cITSCatalog *>(TSGlobals()->GetCatalog());
    void *const awning = catalog->FindAwningByKey(static_cast<uint32_t>(source->mId));
    if (!awning) return;
    const char *const name = static_cast<cITSProductAwning *>(awning)->GetModelName(*kind);
    if (name) FindShapeByName(name, model);
}

void cAwningGeometryNode::FindGeometry(const AwningTileSource *source, const int32_t *kind, cIGZUnknown **model,
                                       cIGeometryDataContainer **container)
{
    FindModel(source, kind, model);
    if (*model)
        nGZSceneGraph::FillGeometryContainer(static_cast<nGZSceneGraph::cICompositionTreeNode *>(*model), container);
}

void cAwningPieceName::Compose()
{
    mName.Sprintf("%s_sub[%s]_ch%d_r%d_sX%d_sY%d", mMaterial.mString.c_str(), mGroup.ToChar(), mLinkIndex,
                  static_cast<int16_t>(mRoom), mBlockX, mBlockY);
}

void cAwningGeometryNode::NamePiece(const AwningCell *tile, uint32_t linkIndex, const char *material,
                                    const char *group, cAwningPieceName *name)
{
    float centre[3];
    simgeom::TileCentre(centre, reinterpret_cast<const int32_t *>(tile));
    auto *const rooms = As<ifaces::cIPartitionManager>(worldsvc::CachedWorldDB()->GetPartitions());
    const uint16_t room = static_cast<uint16_t>(rooms->GetRoomAtPosition(centre, 0, 0));
    const uint32_t x = static_cast<uint32_t>(static_cast<int32_t>(std::floor(centre[0])));
    const uint32_t y = static_cast<uint32_t>(static_cast<int32_t>(std::floor(centre[1])));
    name->mMaterial.AsInterface()->FromChar(material);
    name->mRoom = room;
    name->mBlockX = static_cast<int32_t>(x / mNameBlockSize);
    name->mBlockY = static_cast<int32_t>(y / mNameBlockSize);
    name->mLinkIndex = linkIndex;
    name->mGroup.AsInterface()->FromChar(group);
    name->Compose();
}

void cAwningGeometryNode::AddPieces(const AwningCell *tile, const AwningTileSource *source, cIShape *shape,
                                    cIGeometryDataContainer *container, const float *matrix, int32_t pole)
{
    std::vector<LotGeometryVectors> buffers;
    FillLotGeometryBuffers(container, matrix, &buffers);
    for (uint32_t i = 0; i < container->CountGroups(); ++i) {
        const nGZSceneGraph::cGeometryNodeRef<cAwningPiece> piece(new cAwningPiece);
        piece.mPtr->mTile = *tile;
        nGZSceneGraph::cGeometryGroupInfo info;
        container->GetGroupInfo(&info, i);
        const char *const material = shape->MaterialNameOf(info.mName);
        cAwningPieceName name;
        NamePiece(tile, info.mLinkIndex, material, info.mName, &name);
        // ORIGINAL-BUG: no bounds check on the link index.
        piece.mPtr->mBuffers = buffers[info.mLinkIndex];
        terrainmesh::HeldRange<uint16_t> range;
        container->GetGroupVertexIndices(&range.r, i);
        AppendIndexRange(&range.r, &piece.mPtr->mIndices);
        cRZString boundsName;
        boundsName.Sprintf("%s_ch%d_idx%d_pole%d", info.mName, info.mLinkIndex, source->mValue, pole);
        nGZCompGeom::BoundBox box;
        // receiver: this node (slot 55, through the vtable as the original calls it)
        cBaseGeometryNode *const self = this;
        piece.mPtr->mBox = *self->GroupBounds(&box, boundsName.ToChar(), container, matrix, info.mLinkIndex, i);
        FileTile(tile, piece.mPtr, name.mName.AsInterface()->ToChar());
    }
}

void cAwningGeometryNode::AddPoles(const AwningCell *tile, nTSWorld::cIWorldDB *world, const AwningTileSource *source,
                                   const math::Quaternion *rotation)
{
    EdgePoints points;
    const nTSWorld::WorldTile worldTile = {tile->x, tile->y, tile->level, 0, {}};
    worldlot::TileEdgeQuery(&worldTile, world, &points);
    int32_t pole = 0;
    for (const nTSWorld::LayerVertex &pt : points) {
        float position[3];
        worldmath::WithGroundHeight(position, &pt.x);
        const int32_t kind = kAwningPole;
        HeldModel found;
        FindGeometry(source, &kind, &found.mModel, &found.mContainer);
        if (found.mContainer) AddCarried(tile, source, found, *rotation, position, pole);
        ++pole;
    }
}

void cAwningGeometryNode::AddCarried(const AwningCell *tile, const AwningTileSource *source, const HeldModel &found,
                                     const math::Quaternion &rotation, const float *position, int32_t pole)
{
    float turn[9];
    nGZCompGeom::QuaternionToMatrix(turn, &rotation.x);
    const float scale[3] = {1.0f, 1.0f, 1.0f};
    float matrix[16];
    nGZCompGeom::Matrix4FromRotationScaleTranslation(turn, scale, position, matrix);
    AddPieces(tile, source, static_cast<cIShape *>(found.mModel), found.mContainer, matrix, pole);
}

void cAwningGeometryNode::AddTile(const AwningCell *tile, const AwningTileSource *source)
{
    // ORIGINAL-BUG: 0x3303e0 leaves the turns unset for an awning index of 40 or more (and the kind -1); zero here.
    int32_t kind = -1;
    int32_t turns = 0;
    worldlot::AwningKindAndTurns(static_cast<uint32_t>(source->mValue), &kind, &turns);
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    const nTSWorld::WorldTile worldTile = {tile->x, tile->y, tile->level, 0, {}};
    if (kind == kAwningEdged) {
        EdgePoints points;
        worldlot::TileEdgeQuery(&worldTile, world, &points);
        if (!points.empty()) {
            const int32_t withPoles = kAwningEdgedWithPoles;
            HeldModel found;
            FindModel(source, &withPoles, &found.mModel);
            if (found.mModel) kind = kAwningEdgedWithPoles;
        }
    }
    float position[3];
    worldmath::TileCentreOnGround(position, reinterpret_cast<const int32_t *>(tile));
    const float angle = static_cast<float>(turns / 2) * kHalfPi;
    const float axis[3] = {0.0f, 0.0f, 1.0f};
    const math::Quaternion rotation = math::Quaternion::FromAxisHalfAngle(axis, static_cast<double>(angle * 0.5f));
    HeldModel found;
    FindGeometry(source, &kind, &found.mModel, &found.mContainer);
    if (found.mContainer) AddCarried(tile, source, found, rotation, position, -1);
    // A tile just turned into the edged-with-poles kind gets no poles of its own.
    if (kind == kAwningWithPoles8 || kind == kAwningWithPoles5 || kind == kAwningEdged)
        AddPoles(tile, world, source, &rotation);
    mTileSources.emplace(*tile, *source);
}

bool cAwningGeometryNode::UpdateTiles(const AwningCells *tiles)
{
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    for (const AwningCell &tile : *tiles) {
        const nTSWorld::WorldPair pair = world->GetAwningPair(reinterpret_cast<const nTSWorld::WorldTile *>(&tile));
        const AwningTileSource now{static_cast<int32_t>(pair.first), static_cast<int32_t>(pair.second)};
        const auto filed = mTileSources.find(tile);
        if (filed != mTileSources.end()) {
            if (filed->second.mId == now.mId && filed->second.mValue == now.mValue) {
                int32_t kind = -1;
                int32_t turns = 0;
                worldlot::AwningKindAndTurns(static_cast<uint32_t>(now.mValue), &kind, &turns);
                if (kind != kAwningWithPoles5 && kind != kAwningWithPoles8 && kind != kAwningEdged) continue;
            }
            RemoveTile(&tile);
        }
        if (now.mId != -1) AddTile(&tile, &now);
    }
    return true;
}

bool cAwningGeometryNode::ListSubsetNames(const AwningCells *tiles, AwningSubsetNames *out)
{
    for (const AwningCell &tile : *tiles) {
        const auto range = mNames.equal_range(tile);
        for (auto it = range.first; it != range.second; ++it) {
            const std::string &name = it->second;
            out->push_back(AwningSubsetName());
            AwningSubsetName &entry = out->back();
            {
                const SubsetString full(name.c_str());
                entry.mName = full; // copied, not moved: the entry's string takes its own buffer
            }
            {
                const std::string material = name.substr(0, name.find("_sub["));
                const SubsetString text(material.c_str());
                entry.mMaterial = text;
            }
            entry.mTile = tile;
        }
    }
    return !out->empty();
}

// ---- the rebuild ----
void cAwningGeometryNode::Rebuild()
{
    UpdateParts();
    lotparts::Rebuild(*this);
}

void cAwningGeometryNode::UpdateParts()
{
    for (auto &entry : mParts) entry.second.Update();
}

// As lotparts::PassParts (0x316700), with the part's stored totals.
void cAwningGeometryNode::PassParts(uint32_t *vertexTotal, uint32_t *indexTotal)
{
    uint32_t count = 0;
    for (auto &entry : mParts) {
        cAwningGeomPart &part = entry.second;
        AddGroup(entry.first.c_str(), &count, vertexTotal, indexTotal, part.mVertexCount, part.mIndexCount,
                 part.mFormat.mPtr, &part.mBox);
    }
    mRenderInfo.mElementCount = count;
    nGZCompGeom::BoundBox bounds;
    const nGZCompGeom::BoundBox *const result = ComputeBounds(&bounds);
    std::memcpy(&mRenderInfo.mBox, result, sizeof(nGZCompGeom::BoundBox));
    if (mBoundingBoxes.empty()) {
        mBoundingBoxes.resize(1);
        mBoundsRecords = mBoundingBoxes.data();
        mBoundsInfo = 1;
    }
    std::memcpy(mBoundingBoxes.data(), &mRenderInfo.mBox, sizeof(nGZSceneGraph::cGeometryNodeRecord24));
}

void cAwningGeometryNode::MakeDeviceBuffers(uint32_t vertexTotal, uint32_t indexTotal)
{
    lotparts::MakeDeviceBuffers(*this, vertexTotal, indexTotal);
}

void cAwningGeometryNode::FillVertices(cAwningGeomPart *part, uint8_t *lock, cIVertexFormat *format, uint32_t i)
{
    const uint32_t stride = static_cast<int32_t>(format->GetStreamCount()) > 0 ? format->GetStreamSize(0) : 0;
    uint32_t offset = mElements[i].mBaseVertex * stride;
    for (const auto &entry : part->mPieces) {
        cAwningPiece &piece = *entry.second.mPtr;
        const uint32_t count = format->GetTotalElementCount();
        for (uint32_t j = 0; j < count; ++j) {
            nGZGraphic4::cVertexElement e;
            format->GetElement(&e, 0, j);
            CopyElement(lock + offset, format, e.usage, e.index, piece.mBuffers.Raw());
        }
        offset += static_cast<uint32_t>(piece.mBuffers.mPositions.size()) * stride;
    }
}

void cAwningGeometryNode::FillIndices(const cAwningGeomPart *part, uint16_t *indices, uint32_t i)
{
    uint16_t *out = indices + mElements[i].mFirstIndex;
    uint32_t base = 0;
    for (const auto &entry : part->mPieces) {
        const cAwningPiece &piece = *entry.second.mPtr;
        for (const uint16_t index : piece.mIndices) *out++ = static_cast<uint16_t>(index + base);
        base += static_cast<uint32_t>(piece.mBuffers.mPositions.size());
    }
}

// ---- the adapters ----
cAwningGeometryNode *__fastcall cAwningGeometryNodeAdapters::Construct(Self *self, void *, uint32_t)
{
    return ::new (self) cAwningGeometryNode;
}
void __fastcall cAwningGeometryNodeAdapters::Destruct(Self *self, void *)
{
    self->cAwningGeometryNode::~cAwningGeometryNode();
}
cAwningGeometryNode *__fastcall cAwningGeometryNodeAdapters::DeletingDestruct(Self *self, void *, uint32_t flags)
{
    self->cAwningGeometryNode::~cAwningGeometryNode();
    if (flags & 1) ::operator delete(self, cAwningGeometryNode::kSize);
    return self;
}
cAwningGeomPart *__fastcall cAwningGeometryNodeAdapters::DeletingDestructPart(cAwningGeomPart *self, void *,
                                                                              uint32_t flags)
{
    self->cAwningGeomPart::~cAwningGeomPart();
    if (flags & 1) ::operator delete(self, cAwningGeomPart::kSize);
    return self;
}
cAwningPiece *__fastcall cAwningGeometryNodeAdapters::DeletingDestructPiece(cAwningPiece *self, void *, uint32_t flags)
{
    self->cAwningPiece::~cAwningPiece();
    if (flags & 1) ::operator delete(self, cAwningPiece::kSize);
    return self;
}
cIAwningGeometryNode *__cdecl cAwningGeometryNodeAdapters::Create() { return cAwningGeometryNode::Create(); }
bool __fastcall cAwningGeometryNodeAdapters::QueryInterface(Self *self, void *, uint32_t iid, void **out)
{
    return self->cAwningGeometryNode::QueryInterface(iid, out);
}
cPersistTypeInfo *__fastcall cAwningGeometryNodeAdapters::GetTypeInfo(void *face, void *, cPersistTypeInfo *out)
{
    *out = FromPersist(face)->cAwningGeometryNode::GetTypeInfo();
    return out;
}
void __fastcall cAwningGeometryNodeAdapters::Write(void *face, void *, ifaces::cIGZPersistWriter *writer)
{
    FromPersist(face)->cAwningGeometryNode::Write(writer);
}
void __fastcall cAwningGeometryNodeAdapters::Rebuild(nGZSceneGraph::cGeometryNode *face, void *)
{
    static_cast<Self *>(face)->cAwningGeometryNode::Rebuild();
}
void __fastcall cAwningGeometryNodeAdapters::UpdateParts(Self *self, void *) { self->UpdateParts(); }
void __fastcall cAwningGeometryNodeAdapters::UpdatePart(Self *, void *, cAwningGeomPart *part) { part->Update(); }
void __fastcall cAwningGeometryNodeAdapters::PassParts(Self *self, void *, uint32_t *vertexTotal, uint32_t *indexTotal)
{
    self->PassParts(vertexTotal, indexTotal);
}
void __fastcall cAwningGeometryNodeAdapters::MakeDeviceBuffers(Self *self, void *, uint32_t vertexTotal,
                                                               uint32_t indexTotal)
{
    self->MakeDeviceBuffers(vertexTotal, indexTotal);
}
void __fastcall cAwningGeometryNodeAdapters::FillVertices(Self *self, void *, cAwningGeomPart *part, uint8_t *lock,
                                                          cIVertexFormat *format, uint32_t i)
{
    self->FillVertices(part, lock, format, i);
}
bool __fastcall cAwningGeometryNodeAdapters::UpdateTiles(Self *self, void *, const AwningCells *tiles)
{
    return self->cAwningGeometryNode::UpdateTiles(tiles);
}
bool __fastcall cAwningGeometryNodeAdapters::ListSubsetNames(Self *self, void *, const AwningCells *tiles,
                                                             AwningSubsetNames *out)
{
    return self->cAwningGeometryNode::ListSubsetNames(tiles, out);
}
void __fastcall cAwningGeometryNodeAdapters::FindModel(Self *self, void *, const AwningTileSource *source,
                                                       const int32_t *kind, cIGZUnknown **model)
{
    self->cAwningGeometryNode::FindModel(source, kind, model);
}
void __fastcall cAwningGeometryNodeAdapters::AddTile(Self *self, void *, const AwningCell *tile,
                                                     const AwningTileSource *source)
{
    self->AddTile(tile, source);
}
void __fastcall cAwningGeometryNodeAdapters::AddPoles(Self *self, void *, const AwningCell *tile,
                                                      nTSWorld::cIWorldDB *world, const AwningTileSource *source,
                                                      const math::Quaternion *rotation)
{
    self->AddPoles(tile, world, source, rotation);
}
void __fastcall cAwningGeometryNodeAdapters::AddPieces(Self *self, void *, const AwningCell *tile,
                                                       const AwningTileSource *source, cIShape *shape,
                                                       cIGeometryDataContainer *container, const float *matrix,
                                                       int32_t pole)
{
    self->AddPieces(tile, source, shape, container, matrix, pole);
}
void __fastcall cAwningGeometryNodeAdapters::FindGeometry(Self *self, void *, const AwningTileSource *source,
                                                          const int32_t *kind, cIGZUnknown **model,
                                                          cIGeometryDataContainer **container)
{
    self->FindGeometry(source, kind, model, container);
}
void __fastcall cAwningGeometryNodeAdapters::FindShapeByName(Self *self, void *, const char *name, cIGZUnknown **out)
{
    self->FindShapeByName(name, out);
}
void __fastcall cAwningGeometryNodeAdapters::NamePiece(Self *self, void *, const AwningCell *tile, uint32_t linkIndex,
                                                       const char *material, const char *group, cAwningPieceName *name)
{
    self->NamePiece(tile, linkIndex, material, group, name);
}
void __fastcall cAwningGeometryNodeAdapters::Compose(cAwningPieceName *name, void *) { name->Compose(); }
void __fastcall cAwningGeometryNodeAdapters::FileTile(Self *self, void *, const AwningCell *tile, cAwningPiece *piece,
                                                      const char *name)
{
    self->FileTile(tile, piece, name);
}
void __fastcall cAwningGeometryNodeAdapters::RemoveTile(Self *self, void *, const AwningCell *tile)
{
    self->RemoveTile(tile);
}
void __fastcall cAwningGeometryNodeAdapters::FillIndices(Self *self, void *, const cAwningGeomPart *part,
                                                         uint16_t *indices, uint32_t i)
{
    self->FillIndices(part, indices, i);
}

} // namespace nTSSG
