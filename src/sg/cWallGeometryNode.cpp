// nTSSG::cWallGeometryNode (lane 261211j, WL-W1a): the constructor, destructor and slots. Layout and faces:
// src/sg/cWallGeometryNode.h. The batch builders are lane 261211m's (WL-W1b); slots 12-22, their helpers and the piece
// classes lane 261211o's (WL-W1c); the piece geometry builders lane 261212a's (WL-W1d).
#include "sg/cWallGeometryNode.h"

#include "game/game.h"
#include "gz/GraphicServices.h" // GetCurrentDeviceCached, the formats and declarations managers
#include "gz/cDeviceDX.h"
#include "gz/cDeviceStateDX.h"
#include "gz/cEventFaces.h" // nGZEvent::NullEventVTable
#include "gz/cIGZCOM.h"
#include "gz/cVertexArrayDX.h"
#include "ifaces/cIGZPersistReader.h"
#include "ifaces/cIGZPersistWriter.h"
#include "misc/SmallVirtuals.h"      // cNullEvent
#include "rz/StaticGetters.h"         // GZCOM
#include "rz/StaticGetters2.h"        // GetCachedSingletonB, ServiceCell
#include "sg/cIGeometryRender.h"
#include "sg/cObjectGraphNodeImpl.h" // NewTypeName
#include "sg/cShape.h"                // MakeNameCell
#include "sg/cTerrainGeometryData.h" // TriangleSetOf
#include "compgeom/TriangleSet.h"
#include "compgeom/Rigid.h" // Dot87
#include "sg/SGLightingReceivers.h" // cITSSGSystemLightMapSlot
#include "sg/SgSystemService.h"     // GetCachedStateService
#include "sg/cLightMapManager.h"
#include "ui/cTSMainToolbar.h"
#include "world/WorldHeights.h" // GroundHeightAt
#include "world/WorldService.h" // CachedWorldDB
#include "world/WorldTileMath.h" // WithGroundHeight
#include "world/cWorldRoof.h"
#include "world/cWallEdge.h"
#include "world/cWallSection.h"
#include "world/cWallVertex.h"

#include <algorithm>
#include <bit>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <new>
#include <set>
#include <type_traits>

namespace nTSSG {

using nGZCompGeom::BoundBox;
using nGZCompGeom::NearlyEqual;
using nGZCompGeom::Vec3;
using nGZGraphic4::cIDynamicVertexArray;
using nGZGraphic4::cIStaticVertexArray;
using nGZSceneGraph::cGeometryNode;
using nGZSceneGraph::cGeometryNodeCell;
using nGZSceneGraph::cGeometryNodeElement;
using nGZSceneGraph::cGeometryRenderContext;
using nTSWorld::cIWallEdge;
using nTSWorld::cIWallSection;
using nTSWorld::cIWallVertex;

static_assert(sizeof(cWallGeometryNode) == cWallGeometryNode::kSize, "cWallGeometryNode size");
static_assert(offsetof(cWallGeometryNode, mGraph) == 0x12c, "graph");
static_assert(offsetof(cWallGeometryNode, mSides) == 0x130, "sides");
static_assert(offsetof(cWallGeometryNode, mTops) == 0x138, "tops");
static_assert(offsetof(cWallGeometryNode, mVertexBatch) == 0x140, "vertex batch");
static_assert(offsetof(cWallGeometryNode, mSideNames) == 0x150, "side names");
static_assert(offsetof(cWallGeometryNode, mTopNames) == 0x158, "top names");
static_assert(offsetof(cWallGeometryNode, mFormat) == 0x160, "format");
static_assert(offsetof(cWallGeometryNode, mShape) == 0x164, "shape");
static_assert(offsetof(cWallGeometryNode, mPieceParamA) == 0x168, "piece parameter a");
static_assert(offsetof(cWallGeometryNode, mPieceParamB) == 0x16c, "piece parameter b");
static_assert(offsetof(cWallGeometryNode, mPieceParamC) == 0x170, "piece parameter c");
static_assert(offsetof(cWallGeometryNode, mPieceParamD) == 0x174, "piece parameter d");
static_assert(offsetof(cWallGeometryNode, mPieceFlag) == 0x178, "piece flag");
static_assert(offsetof(cWallGeometryNode, mGraphTag) == 0x17c, "graph tag");
static_assert(offsetof(cWallGeometryNode, mVertexBatchName) == 0x180, "vertex batch name");
static_assert(offsetof(cWallGeometryNode, mDirty) == 0x1a0, "dirty");
static_assert(offsetof(cWallGeometryNode, mDeclaration) == 0x1a4, "declaration");
static_assert(offsetof(cWallGeometryNode, mDynamic) == 0x1a8, "dynamic");
static_assert(offsetof(cWallGeometryNode, mIndexBase) == 0x1ac, "index base");
static_assert(sizeof(cWallGeometryNode::SegmentBatch) == 0x10, "segment batch size");
static_assert(sizeof(cWallGeometryNode::VertexBatch) == 0x10, "vertex batch size");
static_assert(offsetof(cWallGeometryNode::SegmentBatch, mPieces) == 8, "batch pieces");
static_assert(sizeof(cWallGeometryNode::cWallPiece) == cWallGeometryNode::cWallPiece::kSize, "cWallPiece size");
static_assert(offsetof(cWallGeometryNode::cWallPiece, mVertices) == 0x04, "piece vertices");
static_assert(offsetof(cWallGeometryNode::cWallPiece, mRecords) == 0x10, "piece records");
static_assert(offsetof(cWallGeometryNode::cWallPiece, mIndices) == 0x1c, "piece indices");
static_assert(offsetof(cWallGeometryNode::cWallPiece, mRefCount) == 0x28, "piece count");
static_assert(offsetof(cWallGeometryNode::cWallPiece, mGraph) == 0x2c, "piece graph");
static_assert(offsetof(cWallGeometryNode::cWallPiece, mId) == 0x30, "piece id");
static_assert(offsetof(cWallGeometryNode::cWallPiece, mFlag) == 0x34, "piece flag");
static_assert(offsetof(cWallGeometryNode::cWallPiece, mValue) == 0x38, "piece value");
static_assert(offsetof(WallPieceRecord, mFlags) == 0x0c, "record flags");
static_assert(offsetof(WallPieceRecord, mPoint) == 0x00, "record point");
static_assert(sizeof(cWallGeometryNode::cWallSide) == cWallGeometryNode::cWallSegmentPiece::kSize, "cWallSide size");
static_assert(sizeof(cWallGeometryNode::cWallTop) == cWallGeometryNode::cWallSegmentPiece::kSize, "cWallTop size");
static_assert(offsetof(cWallGeometryNode::cWallSide, mSegment) == 0x3c, "segment piece segment");
static_assert(offsetof(cWallGeometryNode::cWallSide, mLightMapV) == 0x54, "segment piece light map v");
static_assert(offsetof(cWallGeometryNode::cWallSide, mLightMapVSpan) == 0x58, "segment piece light map span");
static_assert(sizeof(cWallGeometryNode::cWallVertexPiece) == cWallGeometryNode::cWallVertexPiece::kSize,
              "cWallVertexPiece size");
static_assert(offsetof(cWallGeometryNode::cWallVertexPiece, mVertex) == 0x3c, "vertex piece vertex");
static_assert(offsetof(WallPieceRecord, mHeight) == 0x10, "record height");
static_assert(offsetof(WallPieceRecord, mShapeIndex) == 0x14, "record shape index");
static_assert(offsetof(WallPieceRecord, mUnidentified18) == 0x18, "record +0x18");
static_assert(sizeof(cWallGeometryNode::cWallPiece::Frame) == 0x84, "piece frame size");
static_assert(offsetof(cWallGeometryNode::cWallPiece::Frame, capFrom) == 0x60, "frame cap");
static_assert(offsetof(cWallGeometryNode::cWallPiece::Frame, heightKind) == 0x70, "frame height kind");
static_assert(offsetof(cWallGeometryNode::cWallPiece::Frame, lightFrom) == 0x74, "frame light map");
static_assert(sizeof(cWallGeometryNode::cWallPiece::Outline) == 0x2a0, "piece outline size");
static_assert(offsetof(cWallGeometryNode::cWallPiece::Outline, top) == 0x1b0, "outline top");
static_assert(offsetof(cWallGeometryNode::cWallPiece::Outline, anchors) == 0x240, "outline anchors");
static_assert(offsetof(cWallGeometryNode::cWallPiece::Outline, heights) == 0x288, "outline heights");

namespace {
constexpr uint32_t kPositionUsage = 0x5b830781; // the format's elements: the position (type 2, three floats)
constexpr uint32_t kNormalUsage = 0x3b83078b;   // the normal (type 2)
constexpr uint32_t kTexCoordUsage = 0xbb8307ab; // three texture coordinates (type 1, two floats each)
constexpr uint32_t kIndexStride = sizeof(uint16_t); // the dynamic index array's 16-bit indices
constexpr uint32_t kLockForWrite = 1;              // Lock's write flag (the whole array, offset and size 0)
// An element's prepared word keeps its low byte; the high byte is the changed flag ClearChanged clears.
constexpr uint32_t kPreparedMask = 0xff;
constexpr uint32_t kChangedBit = 0x100; // MarkSegmentsChanged sets the high byte to 1
constexpr uint32_t kTriangleList = 3;                 // an element's primitive type

constexpr uint32_t kTriangleSetClass = 0xfcfe5320;    // the collision triangle set; its interface id is the same
constexpr uint32_t kComponentArrayClass = 0x3bffec52; // the director's static vertex component array
constexpr uint32_t kIndexArrayClass = 0x9bfff0ea;     // and static vertex index array
constexpr uint32_t kComponentArrayIid = 0xfbffec42;
constexpr uint32_t kIndexArrayIid = 0xdbfff0de;
constexpr uint32_t kArrayKind = 3;
constexpr float kTextureHeight = 3.0f;               // a wall's height in texture units (the height updates' v)
constexpr uint32_t kNoShapeIndex = 0xffffffff;       // a record BuildShape has not numbered

constexpr BoundBox kEmptyBox{{FLT_MAX, FLT_MAX, FLT_MAX}, {-FLT_MAX, -FLT_MAX, -FLT_MAX}};

// A box nothing grew (min above max on an axis) becomes all zero.
void ZeroIfInverted(BoundBox &box)
{
    if (box.min.x > box.max.x || box.min.y > box.max.y || box.min.z > box.max.z) box = BoundBox{};
}

// The node's device arrays are held as cIGZUnknown (cGeometryNode's members); the director's static arrays.
cIStaticVertexArray *StaticArray(const nGZSceneGraph::cGeometryNodeRef<cIGZUnknown> &array)
{
    return static_cast<cIStaticVertexArray *>(array.mPtr);
}
} // namespace

// ---- the collision shape ----
// One triangle set over the side batches' pieces: every vertex in batch and piece order (collided at its record's height
// when the record asks), every triangle moved by its piece's first vertex. The heights are put back once the set is
// built, so the set's tree holds the collision heights and its vertices the drawn ones.
void cWallGeometryNode::BuildShape()
{
    uint32_t vertexTotal = 0, indexTotal = 0;
    for (const auto &entry : mSides) vertexTotal += entry.second.mVertexCount;
    for (const auto &entry : mSides) indexTotal += entry.second.mIndexCount;
    mShape.Reset();
    if (indexTotal == 0) {
        mBounds.clear();
        mBoundsCount = 0;
        mBoundsData = nullptr;
        return;
    }
    GZCOM()->GetClassObject(kTriangleSetClass, kTriangleSetClass, &mShape.mPtr);
    // The triangle count is given as the index total: the set is sized for three times the triangles it gets.
    nGZCompGeom::TriangleSet *const set = cTerrainGeometryData::TriangleSetOf(mShape.mPtr);
    set->Resize(vertexTotal, indexTotal);
    // Coordinates go in as `x + 0.0f`, as the original adds them to a zero register: -0.0f is stored as +0.0f. Vertex
    // and triangle numbers are 16 bits wide; a node stays under kMaxWallSections (0x835) sections, far below a wrap.
    uint32_t vertex = 0, triangle = 0;
    for (const auto &entry : mSides) {
        for (const auto &piece : entry.second.mPieces) {
            cWallPiece &p = *piece.second.mPtr;
            const uint16_t base = uint16_t(vertex);
            for (size_t i = 0; i < p.mVertices.size(); ++i) {
                const WallVertex &v = p.mVertices[i];
                WallPieceRecord &record = p.mRecords[i];
                const float z = (record.mFlags & WallPieceRecord::kCollisionHeight) ? mPieceParamC + record.mHeight
                                                                                     : v.pos[2];
                const Vec3 point{v.pos[0] + 0.0f, v.pos[1] + 0.0f, 0.0f + z};
                set->SetVertex(uint16_t(vertex), &point);
                record.mShapeIndex = vertex++;
            }
            const std::vector<uint16_t> &indices = p.mIndices;
            for (size_t i = 0; i < indices.size(); i += 3)
                set
                    ->SetTriangle(int32_t(uint16_t(triangle++)), uint16_t(indices[i] + base),
                                  uint16_t(indices[i + 1] + base), uint16_t(indices[i + 2] + base));
        }
    }
    set->Build();
    for (const auto &entry : mSides) {
        for (const auto &piece : entry.second.mPieces) {
            const cWallPiece &p = *piece.second.mPtr;
            for (size_t i = 0; i < p.mVertices.size(); ++i) {
                const float *const pos = p.mVertices[i].pos;
                const Vec3 point{pos[0] + 0.0f, pos[1] + 0.0f, pos[2] + 0.0f};
                set->SetVertex(uint16_t(p.mRecords[i].mShapeIndex), &point);
            }
        }
    }
    if (mBounds.empty()) {
        mBounds.resize(1);
        mBoundsCount = 1;
    }
    mBounds[0] = nGZSceneGraph::cGeometryNodeCopiedRef<cIGZUnknown>(mShape.mPtr);
    PointBoundsDataAtList();
}

// ---- the elements ----
void cWallGeometryNode::AddElement(const char *name, uint32_t vertexCount, uint32_t indexCount, uint32_t *element,
                                   uint32_t *firstVertex, uint32_t *firstIndex)
{
    cGeometryNodeCell nameCell;
    nGZSceneGraph::MakeNameCell(&nameCell.mCell, name);
    {
        cGeometryNodeCell pair; // the inserted pair's key, copied once more into the node
        pair.mCell.ConstructCopy(&nameCell.mCell);
        // The original inserts without a duplicate check; emplace keeps the first of two equal names, so the two differ
        // only for a name shared by two batches, which the wall manager never makes (the names-disjoint narrowing).
        mSubsets.emplace(nGZSceneGraph::CellCopy{&pair.mCell}, *element);
    }
    AppendElement(name, *element, *firstVertex, *firstIndex, vertexCount, indexCount);
    *firstVertex += vertexCount;
    *firstIndex += indexCount;
    ++*element;
}

// The element's box is left for BuildBounds (the original leaves it uninitialised; ours is zero until then).
void cWallGeometryNode::AppendElement(const char *name, uint32_t index, uint32_t firstVertex, uint32_t firstIndex,
                                      uint32_t vertexCount, uint32_t indexCount)
{
    cGeometryNodeElement element;
    element.mVertexCount = vertexCount;
    element.mPrimitiveCount = indexCount / 3;
    element.mDrawOrder = 0xffffffff;
    element.mVertexFormat = mFormat.mPtr; // not counted
    element.mPrepared = mDynamic ? 1 : 0;
    {
        cGeometryNodeCell nameCell;
        nGZSceneGraph::MakeNameCell(&nameCell.mCell, name);
        element.mName.mCell.Assign(&nameCell.mCell.mValue);
    }
    element.mGroup = index;
    element.mPrimitiveType = kTriangleList;
    const uint32_t first = mDynamic ? 0 : firstVertex;
    element.mFirstIndex = mDynamic ? 0 : firstIndex;
    element.mBaseVertex = first;
    element.mStateBlockBaseVertex = first;
    element.mStride0 = kVertexStride;
    element.mStride1 = 0;
    mElements.push_back(element);
    const nGZSceneGraph::cGeometryNodeRefRecord record{
        nGZSceneGraph::cGeometryNodeCopiedRef<cIGZUnknown>(mFormat.mPtr), vertexCount, first, first};
    mRecords.push_back(record);
}

// ---- the bounds ----
// ORIGINAL-BUG: 0x33a2d0: only the side batches grow the node's box (the top boxes are stored in their elements at
// 0x33a39e..0x33a3aa and the vertex-piece box at 0x33a3ed..0x33a3f9, neither grown into the total), so a node holding
// only tops or caps is culled by a zero box.
void cWallGeometryNode::BuildBounds()
{
    BoundBox total = kEmptyBox;
    uint32_t i = 0;
    for (const auto &entry : mSides) {
        const BoundBox box = BatchBounds(entry.second);
        mElements[i++].mBox = box;
        total.Grow(box);
    }
    for (const auto &entry : mTops) mElements[i++].mBox = BatchBounds(entry.second);
    if (!mVertexBatch.mPieces.empty()) mElements[i].mBox = BatchBounds(mVertexBatch);
    ZeroIfInverted(total);
    SetRenderBounds(total);
    if (mBoundingBoxes.empty()) {
        mBoundingBoxes.resize(1);
        mBoundsRecords = mBoundingBoxes.data();
        mBoundsInfo = 1;
    }
    mBoundingBoxes[0] = total;
}

BoundBox cWallGeometryNode::VertexBounds(const std::vector<WallVertex> &vertices) const
{
    BoundBox box = kEmptyBox; // `+ 0.0f` as in BuildShape: -0.0f extends the box as +0.0f
    for (const WallVertex &v : vertices) box.Extend(Vec3{v.pos[0] + 0.0f, v.pos[1] + 0.0f, v.pos[2] + 0.0f});
    ZeroIfInverted(box);
    return box;
}

template <class B> BoundBox cWallGeometryNode::BatchBounds(const B &batch) const
{
    BoundBox box = kEmptyBox;
    for (const auto &piece : batch.mPieces) box.Grow(VertexBounds(piece.second.mPtr->mVertices));
    ZeroIfInverted(box);
    return box;
}
template BoundBox cWallGeometryNode::BatchBounds(const SegmentBatch &) const;
template BoundBox cWallGeometryNode::BatchBounds(const VertexBatch &) const;

// ---- the device buffers ----
void cWallGeometryNode::MakeDeviceBuffers(bool dirty)
{
    try {
        nGZGraphic4::cIDeviceDX *const device = nGZGraphic4::GetCurrentDeviceCached();
        if (!device || !device->IsDeviceReady()) return;
        if (!ResetDeviceState(false, false)) throw static_cast<const char *>("Failed initialization of sw vertex declaration!");
        uint32_t vertexTotal = 0, indexTotal = 0;
        for (const auto &entry : mSides) vertexTotal += entry.second.mVertexCount;
        for (const auto &entry : mTops) vertexTotal += entry.second.mVertexCount;
        vertexTotal += mVertexBatch.mVertexCount;
        for (const auto &entry : mSides) indexTotal += entry.second.mIndexCount;
        for (const auto &entry : mTops) indexTotal += entry.second.mIndexCount;
        indexTotal += mVertexBatch.mIndexCount;

        // Not dirty, the arrays already made are refilled (Rebuild drops them only when dirty, so they are there).
        if (dirty) {
            mVertexArray.Reset();
            GZCOM()->GetClassObject(kComponentArrayClass, kComponentArrayIid, &mVertexArray.mPtr);
            if (!StaticArray(mVertexArray)->Create(device, vertexTotal * kVertexStride, kArrayKind))
                throw static_cast<const char *>("Failed initialization of vertex component array!");
        }
        uint8_t *const vertexLock = static_cast<uint8_t *>(StaticArray(mVertexArray)->Lock(kLockForWrite, 0, 0));
        uint32_t i = 0;
        for (const auto &entry : mSides) FillVertices(vertexLock, entry.second, i++);
        for (const auto &entry : mTops) FillVertices(vertexLock, entry.second, i++);
        if (!mVertexBatch.mPieces.empty()) FillVertices(vertexLock, mVertexBatch, i);
        StaticArray(mVertexArray)->Unlock();

        if (dirty) {
            mIndexArray.Reset();
            GZCOM()->GetClassObject(kIndexArrayClass, kIndexArrayIid, &mIndexArray.mPtr);
            if (!StaticArray(mIndexArray)->Create(device, indexTotal * kIndexStride, kArrayKind))
                throw static_cast<const char *>("Failed initialization of vertex index array!");
        }
        uint16_t *const indexLock = static_cast<uint16_t *>(StaticArray(mIndexArray)->Lock(kLockForWrite, 0, 0));
        i = 0;
        for (const auto &entry : mSides) FillIndices(entry.second, indexLock, i++);
        for (const auto &entry : mTops) FillIndices(entry.second, indexLock, i++);
        if (!mVertexBatch.mPieces.empty()) FillIndices(mVertexBatch, indexLock, i);
        StaticArray(mIndexArray)->Unlock();
        ValidateIndices();
    } catch (const char *) { // the original catches char * only
        cGeometryNode::Reset();
    }
}

template <class B> void cWallGeometryNode::FillVertices(uint8_t *vertices, const B &batch, uint32_t i) const
{
    uint8_t *out = vertices + mElements[i].mBaseVertex * kVertexStride;
    for (const auto &piece : batch.mPieces) {
        const std::vector<WallVertex> &source = piece.second.mPtr->mVertices;
        const size_t bytes = source.size() * sizeof(WallVertex);
        std::memcpy(out, source.data(), bytes);
        out += bytes;
    }
}

template <class B> void cWallGeometryNode::FillIndices(const B &batch, uint16_t *indices, uint32_t i) const
{
    uint16_t *out = indices + mElements[i].mFirstIndex;
    uint32_t base = 0;
    for (const auto &piece : batch.mPieces) {
        const cWallPiece &p = *piece.second.mPtr;
        for (const uint16_t index : p.mIndices) *out++ = uint16_t(index + base);
        base += uint32_t(p.mVertices.size());
    }
}

void cWallGeometryNode::ValidateIndices()
{
    cIStaticVertexArray *const indices = StaticArray(mIndexArray);
    const uint32_t count = indices->GetSize() >> 1;
    const uint32_t vertexCount = StaticArray(mVertexArray)->GetSize() / kVertexStride;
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
        // The index moved by its element's base wraps at 16 bits as the original's; unreachable under kMaxWallSections.
        if (int32_t(uint16_t(lock[i] + base)) >= int32_t(vertexCount)) {
            indices->Unlock();
            throw static_cast<const char *>("Index out of range in software index buffer.\n");
        }
    }
    indices->Unlock();
}

// ---- the dynamic path's copy ----
template <class B> void cWallGeometryNode::CopyBatch(void *vertices, void *indices, const B &batch) const
{
    uint8_t *vertexOut = static_cast<uint8_t *>(vertices);
    uint16_t *indexOut = static_cast<uint16_t *>(indices);
    uint32_t base = 0;
    for (const auto &piece : batch.mPieces) {
        const cWallPiece &p = *piece.second.mPtr;
        const size_t bytes = p.mVertices.size() * sizeof(WallVertex);
        std::memcpy(vertexOut, p.mVertices.data(), bytes);
        vertexOut += bytes;
        for (const uint16_t index : p.mIndices) *indexOut++ = uint16_t(index + base);
        base += uint32_t(p.mVertices.size());
    }
}

// ---- cWallPiece ----
// ORIGINAL-BUG: 0x33ea70: the sides, tops (0x5c bytes) and vertex pieces (0x48) are released through this body too, so
// they are freed with the base piece's size and without a destructor of their own (cWallPiece's is not virtual). Harmless:
// their own members (a segment, two floats, a vertex) need no destruction.
static_assert(std::is_trivially_destructible_v<WallSegment>, "a side's or top's segment needs no destructor");
static_assert(std::is_trivially_destructible_v<LayerVertex>, "a vertex piece's vertex needs no destructor");
uint32_t cWallGeometryNode::cWallPiece::Release()
{
    if (--mRefCount != 0) return mRefCount;
    delete this;
    return 0;
}

template <class Key, class Less> void cWallGeometryNode::Batch<Key, Less>::Count()
{
    mVertexCount = 0;
    mIndexCount = 0;
    for (const auto &entry : mPieces) {
        mVertexCount += uint32_t(entry.second.mPtr->mVertices.size());
        mIndexCount += uint32_t(entry.second.mPtr->mIndices.size());
    }
}
template struct cWallGeometryNode::Batch<WallSegment, nTSWorld::WallSegmentLess>;
template struct cWallGeometryNode::Batch<LayerVertex, nTSWorld::LayerVertexLess>;

// ---- construction ----
// User-provided (not defaulted): MSVC gives the virtual bases their vtordisps only then.
cWallGeometryNode::cWallGeometryNode() {}
cWallGeometryNode::~cWallGeometryNode() {}

cIWallGeometryNode *__cdecl cWallGeometryNode::Create()
{
    return static_cast<cIWallGeometryNode *>(new cWallGeometryNode);
}

// ---- cIGZUnknown ----
bool cWallGeometryNode::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid == cIWallGeometryNode::kIid) {
        cIWallGeometryNode *const face = this;
        *out = face;
        face->AddRef();
        return true;
    }
    return cGeometryNode::QueryInterface(iid, out);
}

// ---- cIGeometryNode ----
void cWallGeometryNode::Rebuild()
{
    if (mDirty) {
        CountBatches();
        BuildShape();
        mSubsets.clear();
        mElements.clear();
        mRecords.clear();
    }
    if (!mDynamic) {
        if (mDirty) {
            mIndexArray.Reset();
            mVertexArray.Reset();
            mSecondStreamArray.Reset();
        }
        ReleaseElementResources();
    }
    if (mDirty) BuildElements();
    BuildBounds();
    if (!mDynamic && (!mSides.empty() || !mTops.empty() || !mVertexBatch.mPieces.empty())) MakeDeviceBuffers(mDirty);
    nGZEvent::cNullEvent event;
    NotifyListeners(kBuiltEvent, 0, &event);
    AskListeners(kBuiltQuery, 0, &event);
    mDirty = false;
}

void cWallGeometryNode::CountBatches()
{
    for (auto &entry : mSides) entry.second.Count();
    for (auto &entry : mTops) entry.second.Count();
    mVertexBatch.Count();
}

void cWallGeometryNode::BuildElements()
{
    uint32_t element = 0, firstVertex = 0, firstIndex = 0;
    for (const auto &entry : mSides)
        AddElement(entry.first.c_str(), entry.second.mVertexCount, entry.second.mIndexCount, &element,
                   &firstVertex, &firstIndex);
    for (const auto &entry : mTops)
        AddElement(entry.first.c_str(), entry.second.mVertexCount, entry.second.mIndexCount, &element,
                   &firstVertex, &firstIndex);
    if (!mVertexBatch.mPieces.empty())
        AddElement(mVertexBatchName.ToChar(), mVertexBatch.mVertexCount, mVertexBatch.mIndexCount, &element,
                   &firstVertex, &firstIndex);
    SetElementCount(element);
}

// ---- the persist face ----
void cWallGeometryNode::Read(ifaces::cIGZPersistReader *reader)
{
    cPersistTypeInfo info{};
    reader->ReadTypeInfo(&info);
    cGeometryNode::Read(reader);
    if (info.mName) info.mName->Release();
}

cPersistTypeInfo cWallGeometryNode::GetTypeInfo()
{
    cPersistTypeInfo info;
    info.mName = nGZSceneGraph::NewTypeName("cWallGeometryNode");
    info.mTypeId = kTypeId;
    info.mVersion = kVersion;
    return info;
}

void cWallGeometryNode::Write(ifaces::cIGZPersistWriter *writer)
{
    {
        cPersistTypeInfo info = cWallGeometryNode::GetTypeInfo();
        writer->WriteTypeInfo(&info);
        if (info.mName) info.mName->Release();
    }
    cGeometryNode::Write(writer);
}

// ---- cIGeometryRender ----
bool cWallGeometryNode::IsSupported(uint32_t what)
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

void cWallGeometryNode::Begin(uint32_t index, cGeometryRenderContext *context, uint32_t first)
{
    if (!mDynamic) {
        cGeometryNode::Begin(index, context, first);
        return;
    }
    const cGeometryNodeElement &element = mElements[index];
    context->mDevice->DrawIndexedPrimitive(element.mPrimitiveType, element.mPrimitiveCount, int32_t(first), 0,
                                           element.mVertexCount, mIndexBase);
}

uint32_t cWallGeometryNode::Render(uint32_t index, cGeometryRenderContext *context, uint8_t hardware, uint32_t flag)
{
    if (!mDynamic) return cGeometryNode::Render(index, context, hardware, flag);
    cIDynamicVertexArray *const vertices = hardware ? context->mVertices : context->mVerticesB;
    cIDynamicVertexArray *const indices = hardware ? context->mIndices : context->mIndicesB;
    const cGeometryNodeElement &element = mElements[index];
    const char *const name = element.mName.mCell.GetText();
    uint32_t firstVertex, firstIndex;
    // The elements are the side batches, then the top batches, then the vertex pieces (BuildElements' order).
    if (index < mSides.size() + mTops.size()) {
        const BatchMap &batches = index < mSides.size() ? mSides : mTops;
        const auto found = batches.find(std::string(name));
        if (found == batches.end()) return 0xffffffff;
        FillBatch(found->second, vertices, indices, &firstVertex, &firstIndex);
    } else if (index + 1 == mElements.size()) {
        FillBatch(mVertexBatch, vertices, indices, &firstVertex, &firstIndex);
    } else {
        return 0xffffffff;
    }
    Draw(context, element, firstVertex, firstIndex, vertices, indices);
    return firstVertex;
}

template <class B>
void cWallGeometryNode::FillBatch(const B &batch, cIDynamicVertexArray *vertices, cIDynamicVertexArray *indices,
                                  uint32_t *firstVertex, uint32_t *firstIndex)
{
    *firstVertex = vertices->Reserve(kVertexStride, batch.mVertexCount);
    *firstIndex = indices->Reserve(kIndexStride, batch.mIndexCount);
    void *const vertexMemory = vertices->Lock(kLockForWrite, 0, 0);
    void *const indexMemory = indices->Lock(kLockForWrite, 0, 0);
    CopyBatch(vertexMemory, indexMemory, batch);
    vertices->Unlock();
    indices->Unlock();
}
template void cWallGeometryNode::FillBatch(const SegmentBatch &, cIDynamicVertexArray *, cIDynamicVertexArray *,
                                           uint32_t *, uint32_t *);
template void cWallGeometryNode::FillBatch(const VertexBatch &, cIDynamicVertexArray *, cIDynamicVertexArray *,
                                           uint32_t *, uint32_t *);

void cWallGeometryNode::Draw(cGeometryRenderContext *context, const cGeometryNodeElement &element, uint32_t firstVertex,
                             uint32_t firstIndex, cIDynamicVertexArray *vertices, cIDynamicVertexArray *indices)
{
    context->mState->SetVertexDeclaration(mDeclaration.mPtr);
    context->mState->SetStreamSource(0, vertices, kVertexStride, 0);
    context->mState->SetIndices(indices);
    context->mDevice->DrawIndexedPrimitive(element.mPrimitiveType, element.mPrimitiveCount, int32_t(firstVertex), 0,
                                           element.mVertexCount, firstIndex);
    mIndexBase = firstIndex;
}

// ---- cIWallGeometryNode ----
void cWallGeometryNode::Initialize()
{
    if (mFormat.mPtr) return;
    using nGZGraphic4::cIVertexFormatsManager;
    auto *const manager = static_cast<cIVertexFormatsManager *>(nGZGraphic4::GetVertexFormatsManagerCached());
    manager->BeginFormat();
    constexpr uint32_t kStream = 0, kFloat3 = 2, kFloat2 = 1; // one stream; the element types
    manager->AddElement(kStream, kFloat3, kPositionUsage, 0);
    manager->AddElement(kStream, kFloat3, kNormalUsage, 0);
    manager->AddElement(kStream, kFloat2, kTexCoordUsage, 0);
    manager->AddElement(kStream, kFloat2, kTexCoordUsage, 1);
    manager->AddElement(kStream, kFloat2, kTexCoordUsage, 2);
    mFormat.Reset();
    manager->EndFormat(&mFormat.mPtr);
}

void cWallGeometryNode::SetWallGraph(nTSWorld::cWallGraph *graph, int32_t tag)
{
    if (graph != mGraph.mPtr) {
        if (graph) graph->AddRef();
        nTSWorld::cWallGraph *const old = mGraph.mPtr;
        mGraph.mPtr = graph;
        if (old) old->Release();
    }
    mGraphTag = tag;
}

void cWallGeometryNode::SetDynamic(bool dynamic)
{
    mDynamic = dynamic;
    mDirty = true;
    Rebuild();
}

void cWallGeometryNode::ClearChanged()
{
    for (cGeometryNodeElement &element : mElements) element.mPrepared &= kPreparedMask;
}

bool cWallGeometryNode::CanAddWalls(uint32_t count)
{
    if (!mGraph.mPtr) return true;
    return mGraph.mPtr->SectionCount() + count < kMaxWallSections;
}

// ---- the pieces ----
// Each new piece is counted by its maker, takes the node's graph and its segment or vertex, and is built with the
// node's piece parameters (in the builders' order: A, C, B, D).
void cWallGeometryNode::AddSide(const WallSegment *segment, int32_t flag, const char *name, const WallSegment *ignoredWall)
{
    const nGZSceneGraph::cGeometryNodeRef<cWallSide> side(new cWallSide);
    side.mPtr->mGraph = mGraph;
    side.mPtr->mSegment = *segment;
    side.mPtr->Build(ignoredWall, flag, PieceFlagged(), mPieceParamA, mPieceParamC, mPieceParamB, mPieceParamD);
    mDirty = true;
    FileSide(segment, side.mPtr, name);
}

void cWallGeometryNode::AddTop(const WallSegment *segment, int32_t flag, const char *name, const WallSegment *ignoredWall)
{
    const nGZSceneGraph::cGeometryNodeRef<cWallTop> top(new cWallTop);
    top.mPtr->mGraph = mGraph;
    top.mPtr->mSegment = *segment;
    top.mPtr->Build(ignoredWall, flag, PieceFlagged(), mPieceParamA, mPieceParamC, mPieceParamB, mPieceParamD);
    mDirty = true;
    FileTop(segment, top.mPtr, name);
}

void cWallGeometryNode::FileSide(const WallSegment *segment, cWallPiece *piece, const char *name)
{
    mSides[name].mPieces[*segment] = PieceRef(piece);
    mSideNames[*segment] = name;
}

void cWallGeometryNode::FileTop(const WallSegment *segment, cWallPiece *piece, const char *name)
{
    mTops[name].mPieces[*segment] = PieceRef(piece);
    mTopNames[*segment] = name;
}

// The original takes the piece out of a found batch without looking (`_Extract` at 0x33eb6a / 0x33ed0a): a segment the
// batch does not hold is undefined behaviour there, and the callers only remove what they filed. RemoveTop does not
// look for a missing batch either (0x33ecf4 searches the found node's pieces even at the end); RemoveSide does
// (0x33eb60), and ours checks in both.
void cWallGeometryNode::RemoveSide(const WallSegment *segment, const char *name)
{
    mDirty = true;
    const auto batch = mSides.find(name);
    if (batch != mSides.end()) {
        batch->second.mPieces.erase(*segment);
        if (batch->second.mPieces.empty()) mSides.erase(batch);
    }
    mSideNames.erase(*segment);
}

void cWallGeometryNode::RemoveTop(const WallSegment *segment, const char *name)
{
    mDirty = true;
    const auto batch = mTops.find(name);
    if (batch != mTops.end()) {
        batch->second.mPieces.erase(*segment);
        if (batch->second.mPieces.empty()) mTops.erase(batch);
    }
    mTopNames.erase(*segment);
}

// The batch and the piece are looked up unchecked (0x33e46c, 0x33e4e8): the callers move only a filed piece.
void cWallGeometryNode::MoveSide(const WallSegment *segment, const char *from, const char *to)
{
    const PieceRef piece = mSides.find(from)->second.mPieces.find(*segment)->second;
    piece.mPtr->mId = -1;
    RemoveSide(segment, from);
    FileSide(segment, piece.mPtr, to);
}

void cWallGeometryNode::MoveTop(const WallSegment *segment, const char *from, const char *to)
{
    const PieceRef piece = mTops.find(from)->second.mPieces.find(*segment)->second;
    piece.mPtr->mId = -1;
    RemoveTop(segment, from);
    FileTop(segment, piece.mPtr, to);
}

void cWallGeometryNode::AddVertexPiece(const LayerVertex *vertex, const WallSegment *ignoredWall)
{
    mDirty = true;
    mVertexBatch.mPieces.erase(*vertex);
    const nGZSceneGraph::cGeometryNodeRef<cWallVertexPiece> piece(new cWallVertexPiece);
    piece.mPtr->mGraph = mGraph;
    piece.mPtr->mVertex = *vertex;
    piece.mPtr->Build(ignoredWall, 1, PieceFlagged(), mPieceParamA, mPieceParamC, mPieceParamB, mPieceParamD);
    if (!piece.mPtr->mVertices.empty()) mVertexBatch.mPieces[*vertex] = PieceRef(piece.mPtr);
}

bool cWallGeometryNode::PieceFlagged()
{
    if (mPieceFlag) return true;
    cITSMainToolbar *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    if (mGraphTag != toolbar->Level()) return true;
    return toolbar->View() != 0;
}

// ---- the height updates ----
void cWallGeometryNode::UpdateVertexHeights(const LayerVertex *vertex, int32_t raised)
{
    nTSWorld::cIWallVertex *const graphVertex = mGraph.mPtr->FindVertex(&vertex->x);
    if (!graphVertex) return;
    nTSWorld::cIWallEdge *edge = graphVertex->FirstEdge();
    do {
        const nTSWorld::cIWallEdge *const first = edge->Owner()->EdgeAtC(0);
        LayerVertex other;
        std::memcpy(&other, edge->DestVertex()->Position(), sizeof other);
        const WallSegment leaving{*vertex, other};
        const WallSegment arriving{other, *vertex};
        UpdateSide(leaving, raised, WallPieceRecord::kLeavingVertex);
        UpdateSide(arriving, raised, WallPieceRecord::kArrivingVertex);
        // The top is filed one way round only: the way the wall's first edge runs.
        if (first == edge) UpdateTop(leaving, raised, WallPieceRecord::kLeavingVertex);
        else UpdateTop(arriving, raised, WallPieceRecord::kArrivingVertex);
        edge = edge->OnextC();
    } while (edge != graphVertex->FirstEdge());
    const auto piece = mVertexBatch.mPieces.find(*vertex);
    if (piece != mVertexBatch.mPieces.end()) UpdateVertexPiece(static_cast<cWallVertexPiece *>(piece->second.mPtr), raised);
}

void cWallGeometryNode::UpdateWallHeights(const WallSegment *segment, int32_t raised)
{
    const WallSegment reversed{segment->to, segment->from};
    UpdateSide(*segment, raised, WallPieceRecord::kWall);
    UpdateSide(reversed, raised, WallPieceRecord::kWall);
    nTSWorld::cIWallSection *const wall = mGraph.mPtr->FindWall(&segment->from.x);
    if (!wall) return;
    LayerVertex start;
    std::memcpy(&start, wall->EdgeAtC(0)->Vertex()->Position(), sizeof start);
    const bool forward = segment->from.level == start.level && nGZCompGeom::NearlyEqual(segment->from.x, start.x) &&
                         nGZCompGeom::NearlyEqual(segment->from.y, start.y);
    UpdateTop(forward ? *segment : reversed, raised, WallPieceRecord::kWall);
}

void cWallGeometryNode::UpdateAllHeights(int32_t raised)
{
    for (auto &batch : mSides)
        for (auto &piece : batch.second.mPieces)
            UpdatePiece(static_cast<cWallSegmentPiece *>(piece.second.mPtr), raised, WallPieceRecord::kAnyUpdate, false);
    for (auto &batch : mTops)
        for (auto &piece : batch.second.mPieces)
            UpdatePiece(static_cast<cWallSegmentPiece *>(piece.second.mPtr), raised, WallPieceRecord::kAnyUpdate, true);
    for (auto &piece : mVertexBatch.mPieces) UpdateVertexPiece(static_cast<cWallVertexPiece *>(piece.second.mPtr), raised);
}

void cWallGeometryNode::UpdateSide(const WallSegment &segment, int32_t raised, uint32_t mask)
{
    const std::string &name = mSideNames[segment];
    if (name.empty()) return;
    const PieceRef &piece = mSides[name].mPieces[segment];
    if (piece.mPtr) UpdatePiece(static_cast<cWallSegmentPiece *>(piece.mPtr), raised, mask, false);
}

void cWallGeometryNode::UpdateTop(const WallSegment &segment, int32_t raised, uint32_t mask)
{
    const std::string &name = mTopNames[segment];
    if (name.empty()) return;
    const PieceRef &piece = mTops[name].mPieces[segment];
    if (piece.mPtr) UpdatePiece(static_cast<cWallSegmentPiece *>(piece.mPtr), raised, mask, true);
}

void cWallGeometryNode::UpdatePiece(cWallSegmentPiece *piece, int32_t raised, uint32_t mask, bool top)
{
    for (size_t i = 0; i < piece->mVertices.size(); ++i) {
        const WallPieceRecord &record = piece->mRecords[i];
        if ((record.mFlags & WallPieceRecord::kCollisionHeight) && (mask & record.mFlags))
            UpdateVertexHeight(&piece->mVertices[i], &record, raised, piece->mFlag != 0, top, piece->mLightMapV,
                               piece->mLightMapVSpan);
    }
}

void cWallGeometryNode::UpdateVertexPiece(cWallVertexPiece *piece, int32_t raised)
{
    for (size_t i = 0; i < piece->mVertices.size(); ++i) {
        const WallPieceRecord &record = piece->mRecords[i];
        if (record.mFlags & WallPieceRecord::kCollisionHeight)
            UpdateVertexHeight(&piece->mVertices[i], &record, raised, piece->mFlag != 0, true, 0.0f, 0.0f);
    }
}

void cWallGeometryNode::UpdateVertexHeight(WallVertex *vertex, const WallPieceRecord *record, int32_t raised, bool scaled,
                                           bool top, float, float)
{
    const float ground = float(GroundHeightUnder(&record->mPoint, mPieceParamD));
    const float height = record->mHeight - ground;
    const float above = raised ? mPieceParamB : height;
    const float v = (scaled ? height / kTextureHeight : 1.0f) - above / kTextureHeight;
    const float z = above + ground + mPieceParamC;
    vertex->pos[2] = z;
    vertex->uv1[1] = v;
    if (top) return;
    if (mShape.mPtr && record->mShapeIndex != kNoShapeIndex) {
        // Each coordinate plus 0.0f, as the original's (a negative zero is stored as positive zero).
        const Vec3 point{vertex->pos[0] + 0.0f, vertex->pos[1] + 0.0f, z + 0.0f};
        cTerrainGeometryData::TriangleSetOf(mShape.mPtr)->SetVertex(uint16_t(record->mShapeIndex), &point);
    }
    vertex->uv0[1] = v;
}

double cWallGeometryNode::GroundHeightUnder(const nTSWorld::WorldPoint *point, int32_t)
{
    return worldheights::GroundHeightAt(point);
}

// ---- the changed batches ----
void cWallGeometryNode::MarkSegmentsChanged(const std::vector<WallSegment> *segments)
{
    std::set<std::string, cGeometryNameLess> names;
    for (const WallSegment &segment : *segments) {
        // Only a segment with a side is looked up among the tops (and a missing top name is added empty).
        const auto side = mSideNames.find(segment);
        if (side == mSideNames.end()) continue;
        if (!side->second.empty()) names.insert(side->second.c_str());
        const std::string &top = mTopNames[segment];
        if (!top.empty()) names.insert(top.c_str());
    }
    const size_t count = mElements.size();
    for (const std::string &name : names) {
        ServiceCell cell;
        nGZSceneGraph::MakeNameCell(&cell, name.c_str());
        const auto subset = mSubsets.find(cell.mValue);
        if (subset != mSubsets.end() && subset->second < count) {
            uint16_t &prepared = mElements[subset->second].mPrepared;
            prepared = static_cast<uint16_t>((prepared & kPreparedMask) | kChangedBit);
        }
        cell.Close();
    }
}

// ---- the piece builders ----
namespace {
// The world's up (0x10038b8, never written).
constexpr float kUp[3] = {0.0f, 0.0f, 1.0f};
// TopHeight's offsets: above the ground for a wall of kind 0 (1.025, a full wall's head), 5 (0.75) and below the next
// level's ground for kind 4 (0.15); the roof's ceiling is lowered by 0.25 for kind 2.
constexpr float kFullWallRise = 1.025f;
constexpr float kHalfWallRise = 0.75f;
constexpr float kBelowNextLevel = 0.15f;
constexpr float kBelowRoof = 0.25f;
constexpr uint32_t kNoValue = 0xffffffff; // a record's +0x18 word, as the builders store it

// A vector's length as the builders take it: the float sum of squares, its square root in double, back to float.
float Length(const float *v) { return float(std::sqrt(double(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]))); }

void Normalize(float *v)
{
    const float inverse = 1.0f / Length(v);
    v[0] *= inverse;
    v[1] *= inverse;
    v[2] *= inverse;
}

void Cross(float *out, const float *a, const float *b)
{
    out[0] = a[1] * b[2] - a[2] * b[1];
    out[1] = a[2] * b[0] - a[0] * b[2];
    out[2] = a[0] * b[1] - a[1] * b[0];
}

// The compiler's ceiling to an integer: round (v + 0.5) through the magic number (1.5 * 2^23), one less when that
// integer less one is exactly v. Not std::ceil: a positive v below about 2^-25 is lost in v + 0.5, whose tie
// rounds to even, so it gives 0 where std::ceil gives 1 (and the outline's per-texture scale divides by it).
int32_t CeilToInt(float v)
{
    const uint32_t bits = std::bit_cast<uint32_t>((v + 0.5f) + 12582912.0f);
    int32_t result = int32_t(bits - 0x4b400000u);
    if (float(result - 1) == v) result -= 1;
    return result;
}

// A wall-graph vertex's position as a point: x, y and the level's bits.
nTSWorld::LayerVertex AtPosition(const float *position)
{
    return {position[0], position[1], std::bit_cast<int32_t>(position[2])};
}

nTSWorld::WorldPoint ToWorld(const nTSWorld::LayerVertex &vertex) { return {vertex.x, vertex.y, vertex.level}; }

// The (unnormalised) horizontal normal of the wall running from `end` toward the neighbour's far end `neighbourEnd`,
// taken on the ground.
void NeighbourNormal(float *out, const float *end, const float *neighbourEnd)
{
    float onGround[3];
    worldmath::WithGroundHeight(onGround, neighbourEnd);
    float toward[3] = {onGround[0] - end[0], onGround[1] - end[1], onGround[2] - end[2]};
    Normalize(toward);
    Cross(out, toward, kUp);
}

// `direction` scaled so its dot product with `facing` is `half` (the offset to a mitred corner), unless it has no
// length.
void MitreOffset(float *out, const float *direction, const float *facing, float half)
{
    if (!(Length(direction) > 0.0f)) return;
    const float along = float(nGZCompGeom::Dot87(direction, facing));
    out[0] = (direction[0] / along) * half;
    out[1] = (direction[1] / along) * half;
    out[2] = (direction[2] / along) * half;
}

// The outline's twelve vertices stand over its six corners (0-2 the front face's foot at from, middle and to; 3-5 the
// back face's at to, middle and from): the front face's foot, its head in reverse, the back face's foot, its head in
// reverse.
constexpr int kColumn[12] = {0, 1, 2, 2, 1, 0, 3, 4, 5, 5, 4, 3};
bool IsHead(int vertex) { return (vertex / 3) % 2 == 1; }
// A face's two triangle strips over its six outline vertices (foot from, middle, to; head to, middle, from).
constexpr uint16_t kFaceIndices[12] = {0, 1, 4, 4, 5, 0, 1, 2, 3, 3, 4, 1};
// A face column's vertices are moved by the height updates of the wall's ends (leaving, arriving) or its middle.
constexpr uint32_t kColumnUpdate[6] = {
    WallPieceRecord::kLeavingVertex, WallPieceRecord::kWall,  WallPieceRecord::kArrivingVertex,
    WallPieceRecord::kArrivingVertex, WallPieceRecord::kWall, WallPieceRecord::kLeavingVertex};

WallVertex MakeVertex(const float *pos, const float *normal, const float *uv0, const float *uv1, const float *uv2)
{
    return {{pos[0], pos[1], pos[2]}, {normal[0], normal[1], normal[2]}, {uv0[0], uv0[1]}, {uv1[0], uv1[1]},
            {uv2[0], uv2[1]}};
}

WallPieceRecord MakeRecord(const nTSWorld::LayerVertex &anchor, uint32_t flags, float height)
{
    return {ToWorld(anchor), flags, height, kNoShapeIndex, kNoValue};
}

void SetUV(float *uv, float u, float v)
{
    uv[0] = u;
    uv[1] = v;
}
} // namespace

float cWallGeometryNode::cWallPiece::TopHeight(const nTSWorld::WorldPoint *point, int32_t kind)
{
    switch (kind) {
    case 0: return float(worldheights::GroundHeightAt(point) + kFullWallRise);
    case 1: {
        const nTSWorld::WorldPoint above{point->x, point->y, point->level + 1};
        return float(worldheights::GroundHeightAt(&above));
    }
    case 2: {
        // The roof layer is not checked for null (0x33fd58).
        nTSWorld::cIWorldLayer *const layer = worldsvc::CachedWorldDB()->GetRoofs();
        if (layer) layer->AddRef();
        const float ceiling =
            float(double(static_cast<nTSWorld::cIWorldRoof *>(layer)->CeilingHeightAt(point, true)) - kBelowRoof);
        const float ground = float(worldheights::GroundHeightAt(point));
        const float height = ceiling > ground ? ceiling : ground;
        if (layer) layer->Release();
        return height;
    }
    case 4: {
        const nTSWorld::WorldPoint above{point->x, point->y, point->level + 1};
        return float(worldheights::GroundHeightAt(&above) - kBelowNextLevel);
    }
    case 5: return float(worldheights::GroundHeightAt(point) + kHalfWallRise);
    default:
        // ORIGINAL-BUG: 0x33fe35 another kind answers its own bits as a float (the result is left in the argument's
        // slot); the node's kinds are 0-2, 4 and 5.
        return std::bit_cast<float>(kind);
    }
}

void cWallGeometryNode::cWallPiece::BuildFrame(const WallSegment *segment, const WallSegment *ignoredWall, Frame *frame)
{
    nTSWorld::cWallGraph *const graph = mGraph.mPtr;
    cIWallSection *const ignored = ignoredWall ? graph->FindWall(&ignoredWall->from.x) : nullptr;
    // The wall's edge leaving the segment's first end, and its twin leaving the second.
    cIWallEdge *const first = graph->FindWall(&segment->from.x)->EdgeAtC(0);
    const float *const start = first->Vertex()->Position();
    const bool fromFirst = std::bit_cast<int32_t>(start[2]) == segment->from.level &&
                           NearlyEqual(start[0], segment->from.x) && NearlyEqual(start[1], segment->from.y);
    cIWallEdge *const atFrom = fromFirst ? first : first->SymC();
    cIWallEdge *const atTo = atFrom->SymC();

    const WallSegment ends = *segment;
    const float half = frame->thickness * 0.5f;
    float from[3];
    float to[3];
    worldmath::WithGroundHeight(from, &ends.from.x);
    worldmath::WithGroundHeight(to, &ends.to.x);
    const float along[3] = {to[0] - from[0], to[1] - from[1], to[2] - from[2]};
    float direction[3] = {along[0], along[1], along[2]};
    Normalize(direction);
    float normal[3];
    Cross(normal, direction, kUp);
    Normalize(normal);
    const float back[3] = {-normal[0], -normal[1], -normal[2]};

    // Square ends unless another wall meets the end; then each corner is mitred toward the wall beside it.
    float frontFrom[3] = {normal[0] * half, normal[1] * half, normal[2] * half};
    float backFrom[3] = {-frontFrom[0], -frontFrom[1], -frontFrom[2]};
    float frontTo[3] = {frontFrom[0], frontFrom[1], frontFrom[2]};
    float backTo[3] = {backFrom[0], backFrom[1], backFrom[2]};
    bool capFrom = false;

    cIWallEdge *left = atFrom->RotOnextRotC();
    cIWallEdge *right = atFrom->OnextC();
    if (left->Owner() == ignored) left = left->RotOnextRotC();
    if (right->Owner() == ignored) right = right->OnextC();
    if (left == atFrom) {
        capFrom = true;
    } else {
        float side[3];
        NeighbourNormal(side, from, left->DestVertex()->Position());
        float scale = 1.0f / Length(side);
        float bisector[3] = {normal[0] - scale * side[0], normal[1] - scale * side[1], normal[2] - scale * side[2]};
        Normalize(bisector);
        MitreOffset(frontFrom, bisector, normal, half);

        NeighbourNormal(side, from, right->DestVertex()->Position());
        scale = 1.0f / Length(side);
        float other[3] = {scale * side[0] - normal[0], scale * side[1] - normal[1], scale * side[2] - normal[2]};
        Normalize(other);
        MitreOffset(backFrom, other, back, half);
    }

    left = atTo->RotOnextRotC();
    right = atTo->OnextC();
    if (left->Owner() == ignored) left = left->RotOnextRotC();
    if (right->Owner() == ignored) right = right->OnextC();
    if (left != atTo) {
        float side[3];
        NeighbourNormal(side, to, left->DestVertex()->Position());
        float scale = 1.0f / Length(side);
        float bisector[3] = {back[0] - scale * side[0], back[1] - scale * side[1], back[2] - scale * side[2]};
        Normalize(bisector);
        MitreOffset(backTo, bisector, back, half);

        NeighbourNormal(side, to, right->DestVertex()->Position());
        scale = 1.0f / Length(side);
        float other[3] = {scale * side[0] + normal[0], scale * side[1] + normal[1], scale * side[2] + normal[2]};
        Normalize(other);
        MitreOffset(frontTo, other, normal, half);
    }

    // The light map's u runs along the wall's span in the map, from each front corner's projection on the segment.
    const WallKey key{segment->from.x, segment->from.y, uint32_t(segment->from.level),
                      segment->to.x,   segment->to.y,   uint32_t(segment->to.level)};
    float uvFrom[2];
    float uvTo[2];
    static_cast<cITSSGSystemLightMapSlot *>(GetCachedStateService())
        ->GetLightMapManager()
        ->GetWallUV(&key, uvFrom, uvTo, nullptr);
    const float lengthSq = float(nGZCompGeom::Dot87(along, along));
    const float span = uvTo[0] - uvFrom[0];
    const float tFrom = float(nGZCompGeom::Dot87(frontFrom, along) / lengthSq);
    const float uFrom = (tFrom < 0.0f ? 0.0f : tFrom) * span + uvFrom[0];
    const float tTo = float(nGZCompGeom::Dot87(frontTo, along) / lengthSq);
    const float uTo = (tTo > 0.0f ? 0.0f : tTo) * span + uvTo[0];

    std::copy_n(from, 3, frame->from);
    std::copy_n(to, 3, frame->to);
    std::copy_n(along, 3, frame->along);
    std::copy_n(normal, 3, frame->normal);
    std::copy_n(frontFrom, 3, frame->frontFrom);
    std::copy_n(backFrom, 3, frame->backFrom);
    std::copy_n(frontTo, 3, frame->frontTo);
    std::copy_n(backTo, 3, frame->backTo);
    frame->capFrom = capFrom;
    frame->lightFrom[0] = uFrom;
    frame->lightFrom[1] = uvFrom[1];
    frame->lightTo[0] = uTo;
    frame->lightTo[1] = uvTo[1];
}

void cWallGeometryNode::cWallPiece::BuildOutline(const WallSegment *segment, const Frame *frame, int32_t heightKind,
                                                 Outline *outline)
{
    // The six corners on the ground: the front face's from, middle and to, the back face's to, middle and from.
    float corner[6][3];
    for (int c = 0; c < 3; ++c) {
        corner[0][c] = frame->from[c] + frame->frontFrom[c];
        corner[2][c] = frame->to[c] + frame->frontTo[c];
        corner[3][c] = frame->to[c] + frame->backTo[c];
        corner[5][c] = frame->from[c] + frame->backFrom[c];
    }
    const nTSWorld::WorldPoint middle{(segment->to.x + segment->from.x) * 0.5f, (segment->to.y + segment->from.y) * 0.5f,
                                      segment->from.level};
    const float ground = float(worldheights::GroundHeightAt(&middle));
    const float centre[2] = {(frame->from[0] + frame->to[0]) * 0.5f, (frame->from[1] + frame->to[1]) * 0.5f};
    const float offset[2] = {(frame->normal[0] * frame->thickness) * 0.5f, (frame->normal[1] * frame->thickness) * 0.5f};
    corner[1][0] = centre[0] + offset[0];
    corner[1][1] = centre[1] + offset[1];
    corner[1][2] = ground;
    corner[4][0] = centre[0] - offset[0];
    corner[4][1] = centre[1] - offset[1];
    corner[4][2] = ground;

    // The heads: a full wall rises to its kind's height at each column, a low one by the low height.
    const nTSWorld::WorldPoint from = ToWorld(segment->from);
    const nTSWorld::WorldPoint to = ToWorld(segment->to);
    const float topFrom = TopHeight(&from, frame->heightKind);
    const float topTo = TopHeight(&to, frame->heightKind);
    const float topMiddle = TopHeight(&middle, frame->heightKind);
    const float riseFrom = topFrom - corner[0][2];
    const float riseMiddle = topMiddle - ground;
    const float riseTo = topTo - corner[2][2];
    const float fullRise[6] = {riseFrom, riseMiddle, riseTo, riseTo, riseMiddle, riseFrom};
    float rise[6];
    for (int k = 0; k < 6; ++k) rise[k] = frame->fullHeight ? fullRise[k] : frame->lowHeight;

    for (int i = 0; i < 12; ++i) {
        const int column = kColumn[i];
        std::copy_n(corner[column], 3, outline->pos[i]);
        if (IsHead(i)) outline->pos[i][2] = rise[column] + outline->pos[i][2];
        outline->pos[i][2] += frame->lift;
    }
    const float tops[6] = {topFrom, topMiddle, topTo, topTo, topMiddle, topFrom};
    const nTSWorld::LayerVertex centreAnchor{middle.x, middle.y, middle.level};
    const nTSWorld::LayerVertex anchors[6] = {segment->from, centreAnchor, segment->to,
                                              segment->to,   centreAnchor, segment->from};
    std::copy_n(anchors, 6, outline->anchors);
    std::copy_n(tops, 6, outline->heights);

    // The wall's horizontal direction divided by its squared length (flat / length^2), and its reverse.
    const float flat[3] = {frame->along[0], frame->along[1], 0.0f};
    const float length = Length(flat);
    const float inverse = 1.0f / length;
    float across[3];
    float back[3];
    for (int c = 0; c < 3; ++c) {
        across[c] = (inverse * flat[c]) / length;
        back[c] = -across[c];
    }

    // The faces' v: a textured piece's (mFlag) full rise in texture heights (a half texel up for kind 4), from 1 down;
    // each head less its rise.
    float v[12];
    for (int i = 0; i < 12; ++i) {
        const int column = kColumn[i];
        float value = 1.0f;
        if (mFlag) {
            value = fullRise[column] / kTextureHeight;
            if (frame->heightKind == 4) value += 0.05f;
        }
        if (IsHead(i)) value -= rise[column] / kTextureHeight;
        v[i] = value;
    }
    float headV[6];
    for (int k = 0; k < 6; ++k) headV[k] = 1.0f - rise[k] / kTextureHeight;
    float topV[3];
    for (int k = 0; k < 3; ++k) topV[k] = headV[k] + 0.01f;

    // The second set's u at the corners: how far each corner's offset reaches past the wall's ends.
    const float frontFromU = float(nGZCompGeom::Dot87(across, frame->frontFrom));
    const float frontToU = float(1.0 + nGZCompGeom::Dot87(across, frame->frontTo));
    const float backFromU = float(1.0 + nGZCompGeom::Dot87(back, frame->backFrom));
    const float backToU = float(nGZCompGeom::Dot87(back, frame->backTo));

    // The light map's set: u across the wall's span, v scaled from the face's height to the map's.
    const float lightFromU = frame->lightFrom[0];
    const float lightToU = frame->lightTo[0];
    const float lightMiddleU = (lightFromU + lightToU) * 0.5f;
    const float lightCapU = (lightToU - lightFromU) * frame->thickness + lightFromU;
    float deepest = riseTo > riseFrom ? riseTo : riseFrom;
    deepest = deepest > riseMiddle ? deepest : riseMiddle;
    const int32_t textures = CeilToInt(deepest);
    const float highest = v[2] > v[0] ? v[2] : v[0];
    const float perTexture = heightKind == 0 || heightKind == 5 ? 1.0f : kTextureHeight / float(textures);
    const float lightScale = perTexture * (frame->lightTo[1] - frame->lightFrom[1]);

    constexpr float kFaceU[6] = {0.0f, 0.5f, 1.0f, 1.0f, 0.5f, 0.0f};
    const float sideU[6] = {frontFromU, 0.5f, frontToU, frontToU, 0.5f, frontFromU};
    const float lightU[6] = {lightFromU, lightMiddleU, lightToU, lightToU, lightMiddleU, lightFromU};
    UVSet &side = outline->side;
    for (int j = 0; j < 6; ++j) {
        SetUV(side.uv0[j], kFaceU[j], v[j]);
        SetUV(side.uv1[j], sideU[j], IsHead(j) ? headV[kColumn[j]] : 1.0f);
        SetUV(side.uv2[j], lightU[j], (v[j] - highest) * lightScale + frame->lightTo[1]);
    }

    // The cap at `from`: the back foot, the front foot, the front head, the back head.
    UVSet &cap = outline->cap;
    const float capInnerU = 1.0f - frame->thickness;
    SetUV(cap.uv0[0], capInnerU, v[8]);
    SetUV(cap.uv0[1], 1.0f, v[0]);
    SetUV(cap.uv0[2], 1.0f, v[5]);
    SetUV(cap.uv0[3], capInnerU, v[9]);
    SetUV(cap.uv1[0], 0.0f, 1.0f);
    SetUV(cap.uv1[1], 0.0f, 1.0f);
    SetUV(cap.uv1[2], 0.0f, headV[0]);
    SetUV(cap.uv1[3], 0.0f, headV[5]);
    SetUV(cap.uv2[0], lightCapU, lightScale * v[8] + frame->lightFrom[1]);
    SetUV(cap.uv2[1], lightFromU, lightScale * v[0] + frame->lightFrom[1]);
    SetUV(cap.uv2[2], lightFromU, lightScale * v[5] + frame->lightFrom[1]);
    SetUV(cap.uv2[3], lightCapU, lightScale * v[9] + frame->lightFrom[1]);

    // The top: the corners' ground positions, the heads' v and a fixed patch at the light map's corner.
    UVSet &top = outline->top;
    const float topU[6] = {frontFromU, 0.5f, frontToU, backFromU, 0.5f, backToU};
    constexpr float kTopLightU[6] = {0.999f, 0.9995f, 1.0f, 1.0f, 0.9995f, 0.999f};
    for (int k = 0; k < 6; ++k) {
        SetUV(top.uv0[k], corner[k][0], corner[k][1]);
        SetUV(top.uv1[k], topU[k], k < 3 ? topV[k] : headV[k]);
        SetUV(top.uv2[k], kTopLightU[k], k < 3 ? 1.0f : 0.999f);
    }
}

void cWallGeometryNode::cWallSegmentPiece::Build(const WallSegment *ignoredWall, int32_t flag, bool fullHeight,
                                                 float thickness, float lift, float lowHeight, int32_t heightKind)
{
    mFlag = static_cast<uint8_t>(flag);
    Frame frame;
    frame.fullHeight = fullHeight;
    frame.thickness = thickness;
    frame.lift = lift;
    frame.lowHeight = lowHeight;
    frame.heightKind = heightKind;
    BuildFrame(&mSegment, ignoredWall, &frame);
    Outline outline;
    BuildOutline(&mSegment, &frame, heightKind, &outline);
    BuildGeometry(&frame, &outline);
}

void cWallGeometryNode::cWallSide::BuildGeometry(Frame *frame, Outline *outline)
{
    // The front face: its foot on the ground, its head collides at the wall's height; each vertex's record holds the
    // anchor and height of the column it stands over.
    const UVSet &side = outline->side;
    for (int j = 0; j < 6; ++j) {
        const uint32_t flags =
            (IsHead(j) ? WallPieceRecord::kCollisionHeight : WallPieceRecord::kBottom) | kColumnUpdate[j];
        mVertices.push_back(MakeVertex(outline->pos[j], frame->normal, side.uv0[j], side.uv1[j], side.uv2[j]));
        mRecords.push_back(MakeRecord(outline->anchors[kColumn[j]], flags, outline->heights[kColumn[j]]));
    }
    mIndices.insert(mIndices.end(), std::begin(kFaceIndices), std::end(kFaceIndices));

    // The cap closing the `from` end when no other wall meets it, facing back along the wall.
    if (frame->capFrom) {
        const float inverse = 1.0f / Length(frame->along);
        const float facing[3] = {-(frame->along[0] * inverse), -(frame->along[1] * inverse),
                                 -(frame->along[2] * inverse)};
        constexpr int kCapVertex[4] = {8, 0, 5, 9}; // the back foot, the front foot, the front head, the back head
        const UVSet &cap = outline->cap;
        for (int j = 0; j < 4; ++j) {
            const uint32_t flags =
                (j < 2 ? WallPieceRecord::kBottom : WallPieceRecord::kCollisionHeight) | WallPieceRecord::kLeavingVertex;
            mVertices.push_back(MakeVertex(outline->pos[kCapVertex[j]], facing, cap.uv0[j], cap.uv1[j], cap.uv2[j]));
            const int column = kColumn[kCapVertex[j]];
            mRecords.push_back(MakeRecord(outline->anchors[column], flags, outline->heights[column]));
        }
        constexpr uint16_t kCapIndices[6] = {6, 7, 8, 8, 9, 6};
        mIndices.insert(mIndices.end(), std::begin(kCapIndices), std::end(kCapIndices));
    }
    mLightMapV = frame->lightFrom[1];
    mLightMapVSpan = frame->lightTo[1] - frame->lightFrom[1];
}

void cWallGeometryNode::cWallTop::BuildGeometry(Frame *, Outline *outline)
{
    // The heads over the six corners, facing up, all colliding at the wall's height.
    constexpr int kHeadVertex[6] = {5, 4, 3, 11, 10, 9};
    const UVSet &top = outline->top;
    for (int j = 0; j < 6; ++j) {
        mVertices.push_back(MakeVertex(outline->pos[kHeadVertex[j]], kUp, top.uv0[j], top.uv1[j], top.uv2[j]));
        mRecords.push_back(MakeRecord(outline->anchors[j], WallPieceRecord::kCollisionHeight | kColumnUpdate[j],
                                      outline->heights[j]));
    }
    mIndices.insert(mIndices.end(), std::begin(kFaceIndices), std::end(kFaceIndices));
}

void cWallGeometryNode::cWallVertexPiece::Build(const WallSegment *ignoredWall, int32_t flag, bool fullHeight,
                                                float thickness, float lift, float lowHeight, int32_t heightKind)
{
    nTSWorld::cWallGraph *const graph = mGraph.mPtr;
    cIWallVertex *const vertex = graph->FindVertex(&mVertex.x);
    cIWallSection *const ignored = ignoredWall ? graph->FindWall(&ignoredWall->from.x) : nullptr;
    // The ignored wall does not count among the vertex's walls when it ends there.
    const bool ignoredHere = ignored && ignored->EdgeAtC(0) &&
                             (ignored->EdgeAtC(0)->Vertex() == vertex || ignored->EdgeAtC(0)->DestVertex() == vertex);
    mFlag = static_cast<uint8_t>(flag);
    Frame frame;
    frame.fullHeight = fullHeight;
    frame.thickness = thickness;
    frame.lift = lift;
    frame.lowHeight = lowHeight;
    frame.heightKind = heightKind;
    if (!vertex) return;
    const int32_t walls = vertex->EdgeCount() - (ignoredHere ? 1 : 0);
    if (walls <= 2) return;

    // Each wall's head corner at the vertex (the front one where the wall leaves it, else the back one), in the order
    // of the edges around it.
    cIWallEdge *edge = vertex->FirstEdge();
    do {
        cIWallSection *const wall = edge->Owner();
        if (wall != ignored) {
            cIWallEdge *const wallEdge = wall->EdgeAtC(0);
            cIWallVertex *const end = wallEdge->DestVertex();
            cIWallVertex *const start = wallEdge->Vertex();
            const float *const endPosition = end->Position();
            const float *const startPosition = start->Position();
            const WallSegment segment{AtPosition(startPosition), AtPosition(endPosition)};
            BuildFrame(&segment, ignoredWall, &frame);
            Outline outline;
            BuildOutline(&segment, &frame, heightKind, &outline);
            const bool leaves = wallEdge == edge;
            const float *const head = outline.pos[leaves ? 5 : 11];
            const int column = leaves ? 0 : 3;
            // The head point doubles as the vertex's first texture coordinate.
            mVertices.push_back(MakeVertex(head, kUp, head, outline.top.uv1[column], outline.top.uv2[column]));
            mRecords.push_back(MakeRecord(outline.anchors[column], WallPieceRecord::kCollisionHeight,
                                          outline.heights[column]));
        }
        edge = edge->OnextC();
    } while (edge != vertex->FirstEdge());
    // A fan over them.
    for (int32_t i = 0; i < walls - 2; ++i) {
        mIndices.push_back(0);
        mIndices.push_back(static_cast<uint16_t>(i + 1));
        mIndices.push_back(static_cast<uint16_t>(i + 2));
    }
}

// ---- the hook adapters ----
// The most-derived flag is always 1: the factory, the only caller, pushes it (`push 1` at 0x33d534).
cWallGeometryNode *__fastcall cWallGeometryNodeAdapters::Construct(Self *self, void *, uint32_t)
{
    return ::new (self) cWallGeometryNode;
}
void __fastcall cWallGeometryNodeAdapters::Destruct(Self *self, void *) { self->cWallGeometryNode::~cWallGeometryNode(); }
cWallGeometryNode *__fastcall cWallGeometryNodeAdapters::DeletingDestruct(Self *self, void *, uint32_t flags)
{
    self->cWallGeometryNode::~cWallGeometryNode();
    if (flags & 1) ::operator delete(self, cWallGeometryNode::kSize);
    return self;
}
bool __fastcall cWallGeometryNodeAdapters::QueryInterface(Self *self, void *, uint32_t iid, void **out)
{
    return self->cWallGeometryNode::QueryInterface(iid, out);
}
void __fastcall cWallGeometryNodeAdapters::Rebuild(Self *self, void *) { self->cWallGeometryNode::Rebuild(); }
cPersistTypeInfo *__fastcall cWallGeometryNodeAdapters::GetTypeInfo(void *face, void *, cPersistTypeInfo *out)
{
    *out = FromFace(face, kPersistOffset)->cWallGeometryNode::GetTypeInfo();
    return out;
}
void __fastcall cWallGeometryNodeAdapters::Write(void *face, void *, ifaces::cIGZPersistWriter *writer)
{
    FromFace(face, kPersistOffset)->cWallGeometryNode::Write(writer);
}
bool __fastcall cWallGeometryNodeAdapters::IsSupported(void *face, void *, uint32_t what)
{
    return FromFace(face, kRenderOffset)->cWallGeometryNode::IsSupported(what);
}
void __fastcall cWallGeometryNodeAdapters::Begin(void *face, void *, uint32_t index, cGeometryRenderContext *context,
                                                 uint32_t first)
{
    FromFace(face, kRenderOffset)->cWallGeometryNode::Begin(index, context, first);
}
uint32_t __fastcall cWallGeometryNodeAdapters::Render(void *face, void *, uint32_t index, cGeometryRenderContext *context,
                                                      uint32_t hardware, uint32_t flag)
{
    return FromFace(face, kRenderOffset)->cWallGeometryNode::Render(index, context, uint8_t(hardware), flag);
}
void __fastcall cWallGeometryNodeAdapters::Initialize(void *face, void *)
{
    FromFace(Adjusted(face), kFaceOffset)->cWallGeometryNode::Initialize();
}
void __fastcall cWallGeometryNodeAdapters::SetWallGraph(void *face, void *, nTSWorld::cWallGraph *graph, int32_t tag)
{
    FromFace(face, kFaceOffset)->cWallGeometryNode::SetWallGraph(graph, tag);
}
void __fastcall cWallGeometryNodeAdapters::SetDynamic(void *face, void *, uint32_t dynamic)
{
    FromFace(Adjusted(face), kFaceOffset)->cWallGeometryNode::SetDynamic(uint8_t(dynamic) != 0);
}
void __fastcall cWallGeometryNodeAdapters::SetPieceParamB(void *face, void *, float value)
{
    FromFace(face, kFaceOffset)->cWallGeometryNode::SetPieceParamB(value);
}
void __fastcall cWallGeometryNodeAdapters::SetPieceFlag(void *face, void *, uint32_t flag)
{
    FromFace(face, kFaceOffset)->cWallGeometryNode::SetPieceFlag(uint8_t(flag) != 0);
}
void __fastcall cWallGeometryNodeAdapters::SetName(void *face, void *, const char *name)
{
    FromFace(Adjusted(face), kFaceOffset)->cWallGeometryNode::SetName(name);
}
void __fastcall cWallGeometryNodeAdapters::ClearChanged(void *face, void *)
{
    FromFace(Adjusted(face), kFaceOffset)->cWallGeometryNode::ClearChanged();
}
bool __fastcall cWallGeometryNodeAdapters::HasVertexPieces(void *face, void *)
{
    return FromFace(Adjusted(face), kFaceOffset)->cWallGeometryNode::HasVertexPieces();
}
bool __fastcall cWallGeometryNodeAdapters::CanAddWalls(void *face, void *, uint32_t count)
{
    return FromFace(Adjusted(face), kFaceOffset)->cWallGeometryNode::CanAddWalls(count);
}
void __fastcall cWallGeometryNodeAdapters::CountBatches(Self *self, void *) { self->CountBatches(); }
void __fastcall cWallGeometryNodeAdapters::CountSegmentBatch(Self *, void *, Self::SegmentBatch *batch) { batch->Count(); }
void __fastcall cWallGeometryNodeAdapters::CountVertexBatch(Self *, void *, Self::VertexBatch *batch) { batch->Count(); }
void __fastcall cWallGeometryNodeAdapters::BuildElements(Self *self, void *) { self->BuildElements(); }
void __fastcall cWallGeometryNodeAdapters::FillSegmentBatch(Self *self, void *, const Self::SegmentBatch *batch,
                                                            cIDynamicVertexArray *vertices, cIDynamicVertexArray *indices,
                                                            uint32_t *firstVertex, uint32_t *firstIndex)
{
    self->FillBatch(*batch, vertices, indices, firstVertex, firstIndex);
}
void __fastcall cWallGeometryNodeAdapters::FillVertexBatch(Self *self, void *, const Self::VertexBatch *batch,
                                                           cIDynamicVertexArray *vertices, cIDynamicVertexArray *indices,
                                                           uint32_t *firstVertex, uint32_t *firstIndex)
{
    self->FillBatch(*batch, vertices, indices, firstVertex, firstIndex);
}
void __fastcall cWallGeometryNodeAdapters::Draw(Self *self, void *, cGeometryRenderContext *context,
                                                const cGeometryNodeElement *element, uint32_t firstVertex,
                                                uint32_t firstIndex, cIDynamicVertexArray *vertices,
                                                cIDynamicVertexArray *indices)
{
    self->Draw(context, *element, firstVertex, firstIndex, vertices, indices);
}
void __fastcall cWallGeometryNodeAdapters::BuildShape(Self *self, void *) { self->BuildShape(); }
void __fastcall cWallGeometryNodeAdapters::AddElement(Self *self, void *, const char *name, uint32_t vertexCount,
                                                      uint32_t indexCount, uint32_t *element, uint32_t *firstVertex,
                                                      uint32_t *firstIndex)
{
    self->AddElement(name, vertexCount, indexCount, element, firstVertex, firstIndex);
}
void __fastcall cWallGeometryNodeAdapters::AppendElement(Self *self, void *, const char *name, uint32_t index,
                                                         uint32_t firstVertex, uint32_t firstIndex,
                                                         uint32_t vertexCount, uint32_t indexCount)
{
    self->AppendElement(name, index, firstVertex, firstIndex, vertexCount, indexCount);
}
void __fastcall cWallGeometryNodeAdapters::BuildBounds(Self *self, void *) { self->BuildBounds(); }
BoundBox *__fastcall cWallGeometryNodeAdapters::VertexBounds(Self *self, void *, BoundBox *out,
                                                             const std::vector<WallVertex> *vertices)
{
    *out = self->VertexBounds(*vertices);
    return out;
}
BoundBox *__fastcall cWallGeometryNodeAdapters::SegmentBatchBounds(Self *self, void *, BoundBox *out,
                                                                   const Self::SegmentBatch *batch)
{
    *out = self->BatchBounds(*batch);
    return out;
}
BoundBox *__fastcall cWallGeometryNodeAdapters::VertexBatchBounds(Self *self, void *, BoundBox *out,
                                                                  const Self::VertexBatch *batch)
{
    *out = self->BatchBounds(*batch);
    return out;
}
void __fastcall cWallGeometryNodeAdapters::MakeDeviceBuffers(Self *self, void *, uint32_t dirty)
{
    self->MakeDeviceBuffers(uint8_t(dirty) != 0);
}
void __fastcall cWallGeometryNodeAdapters::FillSegmentVertices(Self *self, void *, uint8_t *vertices,
                                                               const Self::SegmentBatch *batch, uint32_t i)
{
    self->FillVertices(vertices, *batch, i);
}
void __fastcall cWallGeometryNodeAdapters::FillVertexVertices(Self *self, void *, uint8_t *vertices,
                                                              const Self::VertexBatch *batch, uint32_t i)
{
    self->FillVertices(vertices, *batch, i);
}
void __fastcall cWallGeometryNodeAdapters::FillSegmentIndices(Self *self, void *, const Self::SegmentBatch *batch,
                                                              uint16_t *indices, uint32_t i)
{
    self->FillIndices(*batch, indices, i);
}
void __fastcall cWallGeometryNodeAdapters::FillVertexIndices(Self *self, void *, const Self::VertexBatch *batch,
                                                             uint16_t *indices, uint32_t i)
{
    self->FillIndices(*batch, indices, i);
}
void __fastcall cWallGeometryNodeAdapters::ValidateIndices(Self *self, void *) { self->ValidateIndices(); }
void __fastcall cWallGeometryNodeAdapters::CopySegmentBatch(Self *self, void *, void *vertices, void *indices,
                                                            const Self::SegmentBatch *batch)
{
    self->CopyBatch(vertices, indices, *batch);
}
void __fastcall cWallGeometryNodeAdapters::CopyVertexBatch(Self *self, void *, void *vertices, void *indices,
                                                           const Self::VertexBatch *batch)
{
    self->CopyBatch(vertices, indices, *batch);
}
cWallGeometryNodeAdapters::Piece *__fastcall cWallGeometryNodeAdapters::ConstructPiece(Piece *self, void *) { return ::new (self) Piece; }
void __fastcall cWallGeometryNodeAdapters::DestructPiece(Piece *self, void *) { self->~cWallPiece(); }
uint32_t __fastcall cWallGeometryNodeAdapters::ReleasePiece(Piece *self, void *) { return self->Piece::Release(); }

void __fastcall cWallGeometryNodeAdapters::AddSide(void *face, void *, const WallSegment *segment, int32_t flag,
                                                   const char *name, const WallSegment *ignoredWall)
{
    FromFace(face, kFaceOffset)->cWallGeometryNode::AddSide(segment, flag, name, ignoredWall);
}
void __fastcall cWallGeometryNodeAdapters::RemoveSide(void *face, void *, const WallSegment *segment, const char *name)
{
    FromFace(face, kFaceOffset)->cWallGeometryNode::RemoveSide(segment, name);
}
void __fastcall cWallGeometryNodeAdapters::MoveSide(void *face, void *, const WallSegment *segment, const char *from,
                                                    const char *to)
{
    FromFace(face, kFaceOffset)->cWallGeometryNode::MoveSide(segment, from, to);
}
void __fastcall cWallGeometryNodeAdapters::AddTop(void *face, void *, const WallSegment *segment, int32_t flag,
                                                  const char *name, const WallSegment *ignoredWall)
{
    FromFace(face, kFaceOffset)->cWallGeometryNode::AddTop(segment, flag, name, ignoredWall);
}
void __fastcall cWallGeometryNodeAdapters::RemoveTop(void *face, void *, const WallSegment *segment, const char *name)
{
    FromFace(face, kFaceOffset)->cWallGeometryNode::RemoveTop(segment, name);
}
void __fastcall cWallGeometryNodeAdapters::MoveTop(void *face, void *, const WallSegment *segment, const char *from,
                                                   const char *to)
{
    FromFace(face, kFaceOffset)->cWallGeometryNode::MoveTop(segment, from, to);
}
void __fastcall cWallGeometryNodeAdapters::AddVertexPiece(void *face, void *, const LayerVertex *vertex, const WallSegment *ignoredWall)
{
    FromFace(face, kFaceOffset)->cWallGeometryNode::AddVertexPiece(vertex, ignoredWall);
}
void __fastcall cWallGeometryNodeAdapters::UpdateVertexHeights(void *face, void *, const LayerVertex *vertex,
                                                               int32_t raised)
{
    FromFace(face, kFaceOffset)->cWallGeometryNode::UpdateVertexHeights(vertex, raised);
}
void __fastcall cWallGeometryNodeAdapters::UpdateWallHeights(void *face, void *, const WallSegment *segment,
                                                             int32_t raised)
{
    FromFace(face, kFaceOffset)->cWallGeometryNode::UpdateWallHeights(segment, raised);
}
void __fastcall cWallGeometryNodeAdapters::UpdateAllHeights(void *face, void *, int32_t raised)
{
    FromFace(Adjusted(face), kFaceOffset)->cWallGeometryNode::UpdateAllHeights(raised);
}
void __fastcall cWallGeometryNodeAdapters::MarkSegmentsChanged(void *face, void *, const std::vector<WallSegment> *segments)
{
    FromFace(face, kFaceOffset)->cWallGeometryNode::MarkSegmentsChanged(segments);
}
void __fastcall cWallGeometryNodeAdapters::FileSide(Self *self, void *, const WallSegment *segment, Piece *piece,
                                                    const char *name)
{
    self->FileSide(segment, piece, name);
}
void __fastcall cWallGeometryNodeAdapters::FileTop(Self *self, void *, const WallSegment *segment, Piece *piece,
                                                   const char *name)
{
    self->FileTop(segment, piece, name);
}
bool __fastcall cWallGeometryNodeAdapters::PieceFlagged(Self *self, void *) { return self->PieceFlagged(); }
void __fastcall cWallGeometryNodeAdapters::UpdateSide(Self *self, void *, const WallSegment *segment, int32_t raised,
                                                      uint32_t mask)
{
    self->UpdateSide(*segment, raised, mask);
}
void __fastcall cWallGeometryNodeAdapters::UpdateTop(Self *self, void *, const WallSegment *segment, int32_t raised,
                                                     uint32_t mask)
{
    self->UpdateTop(*segment, raised, mask);
}
void __fastcall cWallGeometryNodeAdapters::UpdatePiece(Self *self, void *, SegmentPiece *piece, int32_t raised,
                                                       uint32_t mask, uint32_t top)
{
    self->UpdatePiece(piece, raised, mask, uint8_t(top) != 0);
}
void __fastcall cWallGeometryNodeAdapters::UpdateVertexPiece(Self *self, void *, VertexPiece *piece, int32_t raised)
{
    self->UpdateVertexPiece(piece, raised);
}
void __fastcall cWallGeometryNodeAdapters::UpdateVertexHeight(Self *self, void *, WallVertex *vertex,
                                                              const WallPieceRecord *record, int32_t raised,
                                                              uint32_t scaled, uint32_t top, float unused1, float unused2)
{
    self->UpdateVertexHeight(vertex, record, raised, uint8_t(scaled) != 0, uint8_t(top) != 0, unused1, unused2);
}
double __cdecl cWallGeometryNodeAdapters::GroundHeightUnder(const nTSWorld::WorldPoint *point, int32_t paramD)
{
    return Self::GroundHeightUnder(point, paramD);
}
} // namespace nTSSG
