// nTSSG::cTerrainCutoutObjectGeometryNode (lane 261206z). Layout and faces: src/sg/cTerrainCutoutObjectGeometryNode.h.
#include "sg/cTerrainCutoutObjectGeometryNode.h"

#include "game/vtable.h"        // As
#include "gz/GraphicServices.h" // GetVertexFormatsManagerCached
#include "ifaces/cIGZPersistReader.h"
#include "ifaces/cIGZPersistWriter.h"
#include "ifaces/cTSObject.h"
#include "misc/UtilitiesE.h"    // GetCachedQueriedObject
#include "rz/cRZString.h"
#include "sg/LotPartGeometry.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"     // FillGeometryContainer
#include "sg/TerrainMeshParts.h" // HeldRange
#include "sg/cCurvedPoolGeometryNode.h" // SnapToHalf
#include "sg/cGeometryDataContainerClass.h"
#include "sg/cMaterialManager.h"
#include "sg/cObject.h"         // cIObject, cIEdithObjectAggregate
#include "sg/cObjectGraphNodeImpl.h" // NewTypeName
#include "sg/cShape.h"
#include "sg/cSubsetBindingIterator.h"
#include "world/WorldHeights.h"
#include "world/cWorldDB.h"     // WorldPoint

#include <cfloat>
#include <cstddef>
#include <cstring>
#include <new>

namespace nTSSG {

using nGZGraphic4::cIVertexFormat;
using nGZGraphic4::cIVertexFormatsManager;
using nGZSceneGraph::cGeometryNode;

static_assert(sizeof(cTerrainCutoutObjectGeometryNode) == cTerrainCutoutObjectGeometryNode::kSize,
              "cTerrainCutoutObjectGeometryNode size");
static_assert(offsetof(cTerrainCutoutObjectGeometryNode, mParts) == 0x138, "cutout parts");
static_assert(offsetof(cTerrainCutoutObjectGeometryNode, mNames) == 0x140, "cutout names");
static_assert(offsetof(cTerrainCutoutObjectGeometryNode, mFormat) == 0x148, "cutout format");
static_assert(sizeof(cTerrainCutoutObjectGeomPart) == cTerrainCutoutObjectGeomPart::kSize, "cutout part size");
static_assert(offsetof(cTerrainCutoutObjectGeomPart, mBuffers) == 0x08, "part buffers");
static_assert(offsetof(cTerrainCutoutObjectGeomPart, mIndices) == 0x6c, "part indices");
static_assert(offsetof(cTerrainCutoutObjectGeomPart, mBox) == 0x78, "part bounds");
static_assert(offsetof(cTerrainCutoutObjectGeomPart, mFormat) == 0x90, "part format");

namespace {

// The vertex element usages EnsureVertexFormat builds the format from.
constexpr uint32_t kPosition = 0x5b830781;
constexpr uint32_t kNormal = 0x3b83078b;
constexpr uint32_t kTexCoord = 0xbb8307ab;
constexpr uint32_t kFloat3 = 2, kFloat2 = 1; // element types
constexpr uint32_t kModelClassId = 0xfa1c39f7, kModelNodeIid = 0xfa1c39ed; // an object's model node

} // namespace

// ---- cTerrainCutoutObjectGeomPart ----
cTerrainCutoutObjectGeometryNode::cTerrainCutoutObjectGeomPart::cTerrainCutoutObjectGeomPart()
{
    mBox.min = {FLT_MAX, FLT_MAX, FLT_MAX};
    mBox.max = {-FLT_MAX, -FLT_MAX, -FLT_MAX};
}

cTerrainCutoutObjectGeometryNode::cTerrainCutoutObjectGeomPart::cTerrainCutoutObjectGeomPart(
    const cTerrainCutoutObjectGeomPart &other)
    : mBuffers(other.mBuffers), mIndices(other.mIndices), mBox(other.mBox), mFormat(other.mFormat)
{
    mRefCount = other.mRefCount; // the image's implicit cRZUnknown copy takes the count too (always 0 here)
}

cTerrainCutoutObjectGeometryNode::cTerrainCutoutObjectGeomPart::~cTerrainCutoutObjectGeomPart() {}

// ---- cTerrainCutoutObjectGeometryNode ----
// User-provided (not defaulted): MSVC gives the virtual base its vtordisp only then.
cTerrainCutoutObjectGeometryNode::cTerrainCutoutObjectGeometryNode() {}
cTerrainCutoutObjectGeometryNode::~cTerrainCutoutObjectGeometryNode() {}

cITerrainCutoutObjectGeometryNode *__cdecl cTerrainCutoutObjectGeometryNode::Create()
{
    return new cTerrainCutoutObjectGeometryNode;
}

bool cTerrainCutoutObjectGeometryNode::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid == cITerrainCutoutObjectGeometryNode::kIid) {
        cITerrainCutoutObjectGeometryNode *const face = this;
        *out = face;
        face->AddRef();
        return true;
    }
    return cGeometryNode::QueryInterface(iid, out);
}

cPersistTypeInfo cTerrainCutoutObjectGeometryNode::GetTypeInfo()
{
    cPersistTypeInfo info;
    info.mName = nGZSceneGraph::NewTypeName("cTerrainCutoutObjectGeometryNode");
    info.mTypeId = kTypeId;
    info.mVersion = kVersion;
    return info;
}

void cTerrainCutoutObjectGeometryNode::Read(ifaces::cIGZPersistReader *reader)
{
    cPersistTypeInfo info;
    reader->ReadTypeInfo(&info);
    cGeometryNode::Read(reader);
    if (info.mName) info.mName->Release();
}

void cTerrainCutoutObjectGeometryNode::Write(ifaces::cIGZPersistWriter *writer)
{
    {
        cPersistTypeInfo info = cTerrainCutoutObjectGeometryNode::GetTypeInfo();
        writer->WriteTypeInfo(&info);
        if (info.mName) info.mName->Release();
    }
    cGeometryNode::Write(writer);
}

void cTerrainCutoutObjectGeometryNode::EnsureVertexFormat()
{
    if (mFormat.mPtr) return;
    cIVertexFormatsManager *const formats =
        static_cast<cIVertexFormatsManager *>(nGZGraphic4::GetVertexFormatsManagerCached());
    formats->BeginFormat();
    formats->AddElement(0, kFloat3, kPosition, 0);
    formats->AddElement(0, kFloat3, kNormal, 0);
    formats->AddElement(0, kFloat2, kTexCoord, 0);
    mFormat.Reset();
    formats->EndFormat(&mFormat.mPtr);
}

void cTerrainCutoutObjectGeometryNode::BuildPart(ifaces::cTSObject *source, nGZSceneGraph::cIShape *shape,
                                                 cTerrainCutoutObjectGeomPart *part)
{
    nGZSceneGraph::cIGeometryDataContainer *container = nullptr;
    nGZSceneGraph::FillGeometryContainer(As<nGZSceneGraph::cICompositionTreeNode>(shape), &container);
    if (!container) return;

    void *found = nullptr;
    source->FindModelInterface(kModelClassId, kModelNodeIid, &found);
    auto *const model = static_cast<cIObject *>(found);
    // ORIGINAL-BUG (0x32da50): original dereferences model before null-checking it at release; a cutout object always
    // has a model node.
    if (model != nullptr) {
        {
            const nGZSceneGraph::cRigidTransform world = model->GetWorldTransform();
            nGZCompGeom::RigidTransform3 rigid;
            static_assert(sizeof(nGZSceneGraph::cRigidTransform) == sizeof(nGZCompGeom::RigidTransform3),
                          "cRigidTransform and RigidTransform3 size mismatch");
            std::memcpy(&rigid, &world, sizeof rigid);
            float matrix[16];
            rigid.ToMatrix4(matrix);

            std::vector<LotGeometryVectors> buffers;
            FillLotGeometryBuffers(container, matrix, &buffers);
            // ORIGINAL-BUG (0x32da50): original reads buffers[0] unchecked; a container that fills none reads past an
            // empty vector (the cutout mask shape always fills one). Ours guards with an empty record.
            if (buffers.empty()) buffers.emplace_back();

            LotGeometryVectors &into = part->mBuffers;
            into.mPositions = buffers[0].mPositions;
            into.mNormals = buffers[0].mNormals;
            into.mTexCoords[0] = buffers[0].mTexCoords[0];

            terrainmesh::HeldRange<uint16_t> range;
            container->GetGroupVertexIndices(&range.r, 0);
            AppendIndexRange(&range.r, &part->mIndices);

            // Snap each vertex's x/y to the half-tile grid and place z at the ground height there.
            for (LotGeometryVectors::Vector3 &p : into.mPositions) {
                const float x = SnapToHalf(p.v[0]);
                const float y = SnapToHalf(p.v[1]);
                const nTSWorld::WorldPoint below{x, y, 0};
                const float z = static_cast<float>(worldheights::GroundHeightAt(&below));
                p.v[0] = x;
                p.v[1] = y;
                p.v[2] = z;
            }

            // Recompute the part's bounding box from the snapped ground positions (adding 0.0f as the original's origin + p).
            part->mBox.min = {FLT_MAX, FLT_MAX, FLT_MAX};
            part->mBox.max = {-FLT_MAX, -FLT_MAX, -FLT_MAX};
            for (const LotGeometryVectors::Vector3 &p : into.mPositions) {
                const nGZCompGeom::Vec3 point{p.v[0] + 0.0f, p.v[1] + 0.0f, p.v[2] + 0.0f};
                part->mBox.Extend(point);
            }
        }
        static_cast<cIEdithObjectAggregate *>(model)->Release();
    }
    static_cast<cIGZUnknown *>(container)->Release();
}

bool cTerrainCutoutObjectGeometryNode::AddSource(void *source)
{
    if (!source) return false;
    // A source already added answers true (AddSource files one name per source).
    if (mNames.count(source)) return true;
    if (!mFormat.mPtr) EnsureVertexFormat();

    // The original makes two more strings beside the name and never uses them.
    cRZString name;
    nGZSceneGraph::cIShape *shape = nullptr;
    lotparts::FindSceneNode(kMaskShape, &shape);
    // ORIGINAL-BUG (0x32d310): original dereferences shape and bindings.mCursor without null checks.
    if (!shape) return false;
    nGZSceneGraph::SubsetBindingRange bindings;
    shape->GetSubsetBindings(&bindings, nullptr);
    if (!bindings.mCursor) {
        if (bindings.mEnd) bindings.mEnd->Release();
        if (bindings.mBegin) bindings.mBegin->Release();
        shape->Release();
        return false;
    }
    auto *const materials = static_cast<nGZSceneGraph::cIMaterialManager *>(GetCachedQueriedObject());
    // The cursor's first binding is read twice, into two copies: one gives the subset's name, the other its material.
    nGZSceneGraph::cSubsetBinding subset, material;
    bindings.mCursor->Get(&subset);
    bindings.mCursor->Get(&material);
    const nGZSceneGraph::MaterialInfo info = materials->GetInfo(static_cast<int32_t>(material.mMaterial));

    {
        cTerrainCutoutObjectGeomPart part;
        BuildPart(static_cast<ifaces::cTSObject *>(source), shape, &part);
        // The original formats the source object's address bits directly into the unique part name key.
        name.Sprintf(kNameFormat, info.name, subset.mName,
                     reinterpret_cast<uintptr_t>(source));
        part.mFormat = mFormat;
        // The pair is a copy of its own (the format counted again), then the map's node another.
        mParts.insert(std::pair<const std::string, cTerrainCutoutObjectGeomPart>(name.ToChar(), part));
    }
    mNames.emplace(source, std::string(name.ToChar()));

    if (bindings.mEnd) bindings.mEnd->Release();
    if (bindings.mBegin) bindings.mBegin->Release();
    if (bindings.mCursor) bindings.mCursor->Release();
    if (shape) shape->Release();
    // The original's return register is left from the last release; every caller ignores it.
    return true;
}

// The rest are the bodies shared with the rug (sg/LotPartGeometry.h).
void cTerrainCutoutObjectGeometryNode::RemoveSource(void *source) { lotparts::RemoveSource(*this, source); }
bool cTerrainCutoutObjectGeometryNode::ListSubsetNames(void *source, GeometrySubsetNames *out)
{
    return lotparts::ListSubsetNames(*this, source, out);
}
void cTerrainCutoutObjectGeometryNode::Rebuild() { lotparts::Rebuild(*this); }
void cTerrainCutoutObjectGeometryNode::PassParts(uint32_t *vertexTotal, uint32_t *indexTotal)
{
    lotparts::PassParts(*this, vertexTotal, indexTotal);
}
void cTerrainCutoutObjectGeometryNode::MakeDeviceBuffers(uint32_t vertexTotal, uint32_t indexTotal)
{
    lotparts::MakeDeviceBuffers(*this, vertexTotal, indexTotal);
}
void cTerrainCutoutObjectGeometryNode::FillVertices(cTerrainCutoutObjectGeomPart *part, uint8_t *lock, cIVertexFormat *format, uint32_t i)
{
    lotparts::FillVertices(*this, *part, lock, format, i);
}
void cTerrainCutoutObjectGeometryNode::FillIndices(const cTerrainCutoutObjectGeomPart *part, uint16_t *indices, uint32_t i)
{
    lotparts::FillIndices(*this, *part, indices, i);
}

// ---- the adapters ----
cTerrainCutoutObjectGeometryNode *__fastcall cTerrainCutoutObjectGeometryNodeAdapters::Construct(Self *self, void *,
                                                                                                 uint32_t)
{
    return ::new (self) cTerrainCutoutObjectGeometryNode;
}
void __fastcall cTerrainCutoutObjectGeometryNodeAdapters::Destruct(Self *self, void *)
{
    self->cTerrainCutoutObjectGeometryNode::~cTerrainCutoutObjectGeometryNode();
}
cTerrainCutoutObjectGeometryNode *__fastcall cTerrainCutoutObjectGeometryNodeAdapters::DeletingDestruct(Self *self, void *,
                                                                                                        uint32_t flags)
{
    self->cTerrainCutoutObjectGeometryNode::~cTerrainCutoutObjectGeometryNode();
    if (flags & 1) ::operator delete(self, cTerrainCutoutObjectGeometryNode::kSize);
    return self;
}
cITerrainCutoutObjectGeometryNode *__cdecl cTerrainCutoutObjectGeometryNodeAdapters::Create()
{
    return cTerrainCutoutObjectGeometryNode::Create();
}
bool __fastcall cTerrainCutoutObjectGeometryNodeAdapters::QueryInterface(Self *self, void *, uint32_t iid, void **out)
{
    return self->cTerrainCutoutObjectGeometryNode::QueryInterface(iid, out);
}
bool __fastcall cTerrainCutoutObjectGeometryNodeAdapters::AddSource(Self *self, void *, void *source)
{
    return self->cTerrainCutoutObjectGeometryNode::AddSource(source);
}
bool __fastcall cTerrainCutoutObjectGeometryNodeAdapters::ListSubsetNames(Self *self, void *, void *source,
                                                                          GeometrySubsetNames *out)
{
    return self->cTerrainCutoutObjectGeometryNode::ListSubsetNames(source, out);
}
cPersistTypeInfo *__fastcall cTerrainCutoutObjectGeometryNodeAdapters::GetTypeInfo(void *face, void *, cPersistTypeInfo *out)
{
    *out = FromPersist(face)->cTerrainCutoutObjectGeometryNode::GetTypeInfo();
    return out;
}
void __fastcall cTerrainCutoutObjectGeometryNodeAdapters::Write(void *face, void *, ifaces::cIGZPersistWriter *writer)
{
    FromPersist(face)->cTerrainCutoutObjectGeometryNode::Write(writer);
}
void __fastcall cTerrainCutoutObjectGeometryNodeAdapters::EnsureVertexFormat(Self *self, void *)
{
    self->EnsureVertexFormat();
}
cTerrainCutoutObjectGeomPart *__fastcall cTerrainCutoutObjectGeometryNodeAdapters::CopyPart(Part *self, void *,
                                                                                           const Part *other)
{
    return ::new (self) Part(*other);
}

} // namespace nTSSG
