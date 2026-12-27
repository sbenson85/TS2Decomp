// nTSSG::cTerrainGeometryNode (lane 261207i). Layout: src/sg/cTerrainGeometryNode.h.
#include "sg/cTerrainGeometryNode.h"

#include "compgeom/TriangleSet.h"
#include "gz/GraphicServices.h" // GetCurrentDeviceCached, GetVertexFormatsManagerCached
#include "gz/cDeviceDX.h"
#include "gz/cEventFaces.h"     // nGZEvent::NullEventVTable
#include "gz/cIGZCOM.h"
#include "gz/cVertexArrayDX.h"
#include "gz/cVertexFormat.h"
#include "misc/SmallVirtuals.h" // cNullEvent
#include "rz/StaticGetters.h"   // GZCOM
#include "sg/cGeometryDataContainerClass.h" // cITriangleSetShape
#include "sg/cShape.h"          // MakeNameCell

#include <cfloat>
#include <cstddef>
#include <cstring>

namespace nTSSG {

using nGZCompGeom::BoundBox;
using nGZGraphic4::cIStaticVertexArray;

static_assert(sizeof(cTerrainGeometryNode) == cTerrainGeometryNode::kSize, "cTerrainGeometryNode size");
static_assert(offsetof(cTerrainGeometryNode, mKind) == 0x12c, "kind");
static_assert(offsetof(cTerrainGeometryNode, mVertexMap) == 0x130, "vertex map");
static_assert(offsetof(cTerrainGeometryNode, mVertexCount) == 0x150, "vertex count");
static_assert(offsetof(cTerrainGeometryNode, mIndexCount) == 0x154, "index count");
static_assert(offsetof(cTerrainGeometryNode, mData) == 0x158, "data");
static_assert(offsetof(cTerrainGeometryNode, mFormat) == 0x15c, "format");
static_assert(offsetof(cTerrainGeometryNode, mShape) == 0x160, "shape");

namespace {

constexpr uint32_t kTriangleSetClass = 0xfcfe5320; // its interface id is the same
constexpr uint32_t kComponentArrayClass = 0x3bffec52;
constexpr uint32_t kComponentArrayIid = 0xfbffec42;
constexpr uint32_t kIndexArrayClass = 0x9bfff0ea;
constexpr uint32_t kIndexArrayIid = 0xdbfff0de;
constexpr uint32_t kArrayKind = 3;
constexpr uint32_t kTriangleList = 3;

constexpr uint32_t kUsagePosition = 0x5b830781;
constexpr uint32_t kUsageNormal = 0x3b83078b;
constexpr uint32_t kUsageTexCoord = 0xbb8307ab;
constexpr uint32_t kTypeFloat2 = 1;
constexpr uint32_t kTypeFloat3 = 2;

const BoundBox kEmptyBox = {{FLT_MAX, FLT_MAX, FLT_MAX}, {-FLT_MAX, -FLT_MAX, -FLT_MAX}};

} // namespace

cTerrainGeometryNode::cTerrainGeometryNode(int32_t kind, cTerrainGeometryData *data) : mKind(kind), mData(data)
{
    if (mData) mData->AddRef();
}

cTerrainGeometryNode *cTerrainGeometryNode::Create(int32_t kind, cTerrainGeometryData *data)
{
    return new cTerrainGeometryNode(kind, data);
}

cTerrainGeometryNode::~cTerrainGeometryNode()
{
    if (mShape) mShape->Release();
    if (mFormat) mFormat->Release();
    if (mData) mData->Release();
}

void cTerrainGeometryNode::EnsureVertexFormat()
{
    if (mFormat) return;
    auto *const formats =
        static_cast<nGZGraphic4::cIVertexFormatsManager *>(nGZGraphic4::GetVertexFormatsManagerCached());
    formats->BeginFormat();
    formats->AddElement(0, kTypeFloat3, kUsagePosition, 0);
    formats->AddElement(0, kTypeFloat3, kUsageNormal, 0);
    formats->AddElement(0, kTypeFloat2, kUsageTexCoord, 0);
    formats->EndFormat(&mFormat);
}

void cTerrainGeometryNode::BuildVertices(cTerrainGeometryData::cSubset *subset)
{
    subset->mVertices.clear();
    subset->mIndices.clear();
    if (subset->mTriangles.empty()) return;
    mVertexMap.clear();
    int32_t count = 0;
    for (const uint32_t triangle : subset->mTriangles) {
        const int32_t tile = static_cast<int32_t>(triangle) >> 2;
        const int32_t k = static_cast<int32_t>(triangle) & 3;
        const int32_t height = static_cast<int32_t>(mData->mHeight);
        const int32_t base = mData->mStride * (tile / height) + 2 * (tile % height);
        for (int32_t c = 0; c < 3; ++c) {
            const int32_t vertex = mData->mCornerTable[k * 3 + c] + base;
            const auto found = mVertexMap.find(vertex);
            int32_t index;
            if (found == mVertexMap.end()) {
                subset->mVertices.push_back(static_cast<uint32_t>(vertex));
                index = count++;
                mVertexMap[vertex] = index;
            } else {
                index = found->second;
            }
            subset->mIndices.push_back(static_cast<uint16_t>(index));
        }
    }
}

void cTerrainGeometryNode::BuildElements()
{
    mVertexCount = 0;
    mIndexCount = 0;
    const auto &subsets = mData->mSubsets[mKind];
    // ORIGINAL-BUG: with no subsets left, the element count keeps its old value.
    if (subsets.empty()) return;
    mElements.reserve(subsets.size());
    uint32_t count = 0;
    for (cTerrainGeometryData::cSubset *const subset : subsets) {
        if (subset->mTriangles.empty()) {
            subset->mVertices.clear();
            subset->mIndices.clear();
            continue;
        }
        BuildVertices(subset);
        const uint32_t vertexCount = static_cast<uint32_t>(subset->mVertices.size());
        const uint32_t indexCount = static_cast<uint32_t>(subset->mIndices.size());
        // The name's handle, held until the subset is done; the map's key is copied from it as the base node's is.
        nGZSceneGraph::cGeometryNodeCell nameCell;
        nGZSceneGraph::MakeNameCell(&nameCell.mCell, subset->mName.Text());
        {
            nGZSceneGraph::cGeometryNodeCell pair;
            pair.mCell.ConstructCopy(&nameCell.mCell);
            mSubsets.emplace(nGZSceneGraph::CellCopy{&pair.mCell}, count);
        }

        nGZSceneGraph::cGeometryNodeElement element;
        element.SetCounts(vertexCount, indexCount / 3);
        element.SetDrawOrder(0xffffffff);
        element.SetVertexFormat(mFormat);
        element.SetBounds(kEmptyBox);
        {
            nGZSceneGraph::cGeometryNodeCell name;
            nGZSceneGraph::MakeNameCell(&name.mCell, subset->mName.Text());
            element.mName.mCell.Assign(&name.mCell.mValue);
        }
        element.SetGroup(count, kTriangleList, mIndexCount);
        element.SetVertexRange(mVertexCount, sizeof(cTerrainGeometryData::Vertex));
        mElements.push_back(element);

        const nGZSceneGraph::cGeometryNodeRefRecord record{
            nGZSceneGraph::cGeometryNodeCopiedRef<cIGZUnknown>(mFormat), vertexCount, mVertexCount, mVertexCount};
        mRecords.push_back(record);

        ++count;
        mVertexCount += vertexCount;
        mIndexCount += indexCount;
    }
    SetElementCount(count);
}

void cTerrainGeometryNode::BuildShape()
{
    if (mVertexCount != 0 && !mData->mSubsets[mKind].empty()) {
        cIGZCOM *const com = GZCOM();
        if (auto *const old = mShape) {
            mShape = nullptr;
            old->Release();
        }
        com->GetClassObject(kTriangleSetClass, kTriangleSetClass, reinterpret_cast<void **>(&mShape));
        auto set = [this] { return cTerrainGeometryData::TriangleSetOf(mShape); };
        set()->Resize(mVertexCount, mIndexCount / 3);
        int32_t base = 0;
        int32_t triangle = 0;
        for (cTerrainGeometryData::cSubset *const subset : mData->mSubsets[mKind]) {
            if (subset->mTriangles.empty()) continue;
            const uint16_t vertices = static_cast<uint16_t>(subset->mVertices.size());
            for (uint16_t i = 0; i < vertices; ++i) {
                cTerrainGeometryData::Vec3 p;
                mData->GetPosition(subset->mVertices[i], &p);
                const cTerrainGeometryData::Vec3 vertex{p.x + 0.0f, p.y + 0.0f, p.z + 0.0f};
                set()->SetVertex(static_cast<uint16_t>(base + i), &vertex);
            }
            const int32_t indices = static_cast<int32_t>(subset->mIndices.size());
            for (int32_t j = 0; j < indices; j += 3) {
                set()->SetTriangle(triangle++, static_cast<uint16_t>(subset->mIndices[j] + base),
                                   static_cast<uint16_t>(subset->mIndices[j + 1] + base),
                                   static_cast<uint16_t>(subset->mIndices[j + 2] + base));
            }
            base += static_cast<int32_t>(subset->mVertices.size());
        }
        set()->Build();
        return;
    }
    if (auto *const old = mShape) {
        mShape = nullptr;
        old->Release();
    }
    mBounds.clear();
    mBoundsCount = 0;
    mBoundsData = nullptr;
}

void cTerrainGeometryNode::MakeDeviceBuffers()
{
    if (mBounds.empty()) {
        mBounds.resize(1);
        mBoundsCount = 1;
    }
    mBounds[0] = nGZSceneGraph::cGeometryNodeCopiedRef<cIGZUnknown>(mShape);
    PointBoundsDataAtList();

    BoundBox box = RenderBounds<BoundBox>(); // the node's own box, grown below
    auto record = [this, &box] {
        SetRenderBounds(box);
        if (mBoundingBoxes.empty()) {
            mBoundingBoxes.resize(1);
            mBoundsRecords = mBoundingBoxes.data();
            mBoundsInfo = 1;
        }
        std::memcpy(mBoundingBoxes.data(), &box, sizeof(BoundBox));
    };
    if (mVertexCount == 0) {
        box = BoundBox{};
        record();
        return;
    }

    try {
        const auto &subsets = mData->mSubsets[mKind];
        nGZGraphic4::cIDeviceDX *const device = nGZGraphic4::GetCurrentDeviceCached();
        if (!device || !device->IsDeviceReady()) return;
        if (!ResetDeviceState(false, false)) throw static_cast<const char *>("Failed initialization of sw vertex declaration!");
        const uint32_t indexBytes = mIndexCount * 2;
        const uint32_t vertexBytes = mVertexCount * sizeof(cTerrainGeometryData::Vertex);

        cIGZCOM *com = GZCOM();
        mVertexArray.Reset();
        com->GetClassObject(kComponentArrayClass, kComponentArrayIid, reinterpret_cast<void **>(&mVertexArray.mPtr));
        if (!reinterpret_cast<cIStaticVertexArray *>(mVertexArray.mPtr)->Create(device, vertexBytes, kArrayKind))
            throw static_cast<const char *>("Failed initialization of vertex component array!");
        auto *out = static_cast<cTerrainGeometryData::Vertex *>(
            reinterpret_cast<cIStaticVertexArray *>(mVertexArray.mPtr)->Lock(1, 0, 0));
        uint32_t element = 0;
        for (cTerrainGeometryData::cSubset *const subset : subsets) {
            if (subset->mTriangles.empty()) continue;
            BoundBox bounds = kEmptyBox;
            const int32_t vertices = static_cast<int32_t>(subset->mVertices.size());
            for (int32_t i = 0; i < vertices; ++i) {
                cTerrainGeometryData::Vertex vertex;
                mData->GetVertex(subset->mVertices[i], &vertex);
                *out++ = vertex;
                const nGZCompGeom::Vec3 p{vertex.position.x + 0.0f, vertex.position.y + 0.0f, vertex.position.z + 0.0f};
                bounds.Extend(p);
            }
            // One element per subset with triangles, in order: BuildElements made them, and Rebuild remakes them
            // whenever the data says its subsets changed.
            mElements[element].SetBounds(bounds);
            box.Grow(bounds);
            ++element;
        }
        reinterpret_cast<cIStaticVertexArray *>(mVertexArray.mPtr)->Unlock();
        record();

        com = GZCOM();
        mIndexArray.Reset();
        com->GetClassObject(kIndexArrayClass, kIndexArrayIid, reinterpret_cast<void **>(&mIndexArray.mPtr));
        if (!reinterpret_cast<cIStaticVertexArray *>(mIndexArray.mPtr)->Create(device, indexBytes, kArrayKind))
            throw static_cast<const char *>("Failed initialization of vertex index array!");
        auto *indices = static_cast<uint16_t *>(
            reinterpret_cast<cIStaticVertexArray *>(mIndexArray.mPtr)->Lock(1, 0, 0));
        for (cTerrainGeometryData::cSubset *const subset : subsets) {
            if (subset->mTriangles.empty()) continue;
            const size_t size = subset->mIndices.size();
            std::memcpy(indices, subset->mIndices.data(), size * sizeof(uint16_t));
            indices += size;
        }
        reinterpret_cast<cIStaticVertexArray *>(mIndexArray.mPtr)->Unlock();
    } catch (const char *) { // as the merged node: only a thrown char * is caught
        cGeometryNode::Reset();
    }
}

void cTerrainGeometryNode::Rebuild()
{
    if (!mFormat) EnsureVertexFormat();
    if (mData->mSubsetsChanged[mKind]) {
        mSubsets.clear();
        mElements.clear();
        mRecords.clear();
        BuildElements();
    }
    if (mKind == cTerrainGeometryData::kBaseKind) {
        if (!mData->mCollisionEnabled) {
            BuildShape();
        } else {
            // The data's own collision mesh serves as the shape.
            mData->UpdateCollision();
            nGZCompGeom::cITriangleSetShape *const shape = mData->mShape;
            if (shape != mShape) {
                if (shape) shape->AddRef();
                auto *const old = mShape;
                mShape = shape;
                if (old) old->Release();
            }
        }
    }
    mIndexArray.Reset();
    mVertexArray.Reset();
    mSecondStreamArray.Reset();
    ReleaseElementResources();
    MakeDeviceBuffers();
    nGZEvent::cNullEvent event;
    NotifyListeners(kBuiltEvent, 0, &event);
    AskListeners(kBuiltQuery, 0, &event);
}

} // namespace nTSSG
