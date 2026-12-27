// nTSSG::cFenceGeometryNode (lane 261211e). Layout and faces: src/sg/cFenceGeometryNode.h.
#include "sg/cFenceGeometryNode.h"

#include "gz/GraphicServices.h" // GetCurrentDeviceCached
#include "gz/cDeviceDX.h"
#include "gz/cIGZCOM.h"
#include "gz/cVertexArrayDX.h"
#include "gz/cVertexFormat.h"
#include "gz/cEventFaces.h"
#include "ifaces/cIGZPersistReader.h"
#include "ifaces/cIGZPersistWriter.h"
#include "misc/SmallVirtuals.h"
#include "rz/StaticGetters.h"        // GZCOM
#include "rz/StaticGetters2.h"       // ServiceCell
#include "sg/cObjectGraphNodeImpl.h" // NewTypeName
#include "sg/cShape.h"               // MakeNameCell
#include "sg/SgSystemService.h"      // GetCachedStateService
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"          // FillGeometryContainer
#include "sg/TerrainMeshParts.h"     // HeldRange
#include "sg/cGeometryDataContainerClass.h"
#include "sg/LotPartGeometry.h"     // kSubsetSeparator
#include "compgeom/Matrix4.h"        // Matrix4FromRotationScaleTranslation
#include "compgeom/Rigid.h"          // QuaternionToMatrix
#include "ifaces/cITSSGSystem.h"
#include "misc/Quaternion.h"
#include "world/WorldCatalog.h"
#include "world/WorldHeights.h" // VertexTouchesDeckFoundation
#include "world/WorldService.h"
#include "world/WorldStructureQueries.h" // WallSegment
#include "world/WorldTileMath.h"
#include "world/WorldTileRects.h" // CellOfRect
#include "world/cPartitionManager.h"
#include "world/cWorldDB.h"

#include <bit>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <new>
#include <type_traits>

namespace nTSSG {

using nGZSceneGraph::cGeometryNode;

namespace {

constexpr uint32_t kBuiltEvent = 0x9bb24282;
constexpr uint32_t kBuiltQuery = 0x2a7e3a48;

// The element's changed byte: the high byte of its prepared word (the render slots skip a changed element's cached
// device state).
constexpr uint16_t kChangedBit = 0x100;
constexpr uint16_t kPreparedMask = 0xff;

// The device arrays the buffers are made from (the director's static vertex component and index arrays).
constexpr uint32_t kComponentArrayClass = 0x3bffec52;
constexpr uint32_t kComponentArrayIid = 0xfbffec42;
constexpr uint32_t kIndexArrayClass = 0x9bfff0ea;
constexpr uint32_t kIndexArrayIid = 0xdbfff0de;
constexpr uint32_t kArrayKind = 3;

// A post's piece sits this much higher on a deck foundation tile (BuildPost).
constexpr float kDeckPostLift = 0.75f;
// The subset-name flags the lists carry (ListSubsetNames): a first-kind segment's pieces, a second-kind segment's, the
// posts at its first end and at its second.
constexpr int32_t kSegmentSubset = 0x100;
constexpr int32_t kPairSegmentSubset = 1;
constexpr int32_t kFirstPostSubset = 0x1000;
constexpr int32_t kSecondPostSubset = 0x10000;
// A wall cell's diagonal sides (CellOfRect's fourth word).
constexpr int32_t kDiagonalSides = 0x30;
// The arch parts the pair posts are built from (FindArchShape's parts: east, west).
constexpr uint32_t kArchEastPart = 1;
constexpr uint32_t kArchWestPart = 2;

void MakeEmpty(nGZCompGeom::BoundBox &box)
{
    box.min = {FLT_MAX, FLT_MAX, FLT_MAX};
    box.max = {-FLT_MAX, -FLT_MAX, -FLT_MAX};
}

} // namespace

// ---- the pieces ----
cFenceGeometryNode::cFencePiece::cFencePiece() { MakeEmpty(mBox); }
cFenceGeometryNode::cFencePiece::~cFencePiece() {}

template <class Key, class Less> void cFenceGeometryNode::Group<Key, Less>::Refresh()
{
    if (!mChanged) return;
    mVertexCount = 0;
    mIndexCount = 0;
    MakeEmpty(mBox);
    // Precondition: a changed group has a piece (every builder files one before marking the group changed); the
    // original reads the first piece's flags unchecked, and so does this.
    const cFencePiece *const first = mPieces.begin()->second.mPtr;
    mFormat.Reset();
    const uint32_t flags = first->mBuffers.mFlags.to_ulong();
    LotGeometryVertexFormat(&flags, &mFormat.mPtr);
    for (const auto &entry : mPieces) {
        mVertexCount += static_cast<uint32_t>(entry.second.mPtr->mBuffers.mPositions.size());
        mIndexCount += static_cast<uint32_t>(entry.second.mPtr->mIndices.size());
    }
    for (const auto &entry : mPieces) mBox.Grow(entry.second.mPtr->mBox);
    mChanged = false;
}
// The two kinds' groups, each its own function in the original (0x346e30, 0x346f20).
template struct cFenceGeometryNode::Group<FloorEdge, FloorEdgeLess>;
template struct cFenceGeometryNode::Group<LayerVertex, LayerVertexLess>;

// ---- the node ----
cFenceGeometryNode::cFenceGeometryNode() {}

cFenceGeometryNode::~cFenceGeometryNode() {}

cIFenceGeometryNode *__cdecl cFenceGeometryNode::Create() { return new cFenceGeometryNode; }

bool cFenceGeometryNode::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid == cIFenceGeometryNode::kIid) {
        cIFenceGeometryNode *const face = this;
        *out = face;
        face->AddRef();
        return true;
    }
    return cGeometryNode::QueryInterface(iid, out);
}

// ---- persistence ----
cPersistTypeInfo cFenceGeometryNode::GetTypeInfo()
{
    cPersistTypeInfo info;
    info.mName = nGZSceneGraph::NewTypeName("cFenceGeometryNode");
    info.mTypeId = kTypeId;
    info.mVersion = kVersion;
    return info;
}

void cFenceGeometryNode::Read(ifaces::cIGZPersistReader *reader)
{
    cPersistTypeInfo info;
    reader->ReadTypeInfo(&info);
    cGeometryNode::Read(reader);
    if (info.mName) info.mName->Release();
}

void cFenceGeometryNode::Write(ifaces::cIGZPersistWriter *writer)
{
    {
        cPersistTypeInfo info = cFenceGeometryNode::GetTypeInfo();
        writer->WriteTypeInfo(&info);
        if (info.mName) info.mName->Release();
    }
    cGeometryNode::Write(writer);
}

// ---- the queues ----
bool cFenceGeometryNode::AddSegment(const FloorEdge *segment, const int32_t *style, bool now)
{
    if (now) return BuildSegment(segment, style);
    FloorEdge key;
    cFloorThicknessGeometryNode::OrderEdge(&key, segment);
    const auto removal = mPendingRemoves.find(key);
    if (removal != mPendingRemoves.end()) {
        mPendingRemoves.erase(removal);
        mPendingChanges[key] = *style;
        return false;
    }
    mPendingAdds[key] = *style;
    return true;
}

void cFenceGeometryNode::RemoveSegment(const FloorEdge *segment, bool now)
{
    if (now) {
        UnbuildSegment(segment);
        return;
    }
    FloorEdge key;
    cFloorThicknessGeometryNode::OrderEdge(&key, segment);
    const auto add = mPendingAdds.find(key);
    if (add != mPendingAdds.end()) {
        mPendingAdds.erase(add);
        return;
    }
    const auto change = mPendingChanges.find(key);
    if (change != mPendingChanges.end()) mPendingChanges.erase(change);
    mPendingRemoves[key] = kQueuedRemove;
}

void cFenceGeometryNode::ChangeSegment(const FloorEdge *segment, const int32_t *style)
{
    FloorEdge key;
    cFloorThicknessGeometryNode::OrderEdge(&key, segment);
    mPendingChanges[key] = *style;
}

bool cFenceGeometryNode::AddSecondSegment(const FloorEdge *segment, const int32_t *style)
{
    FloorEdge key;
    cFloorThicknessGeometryNode::OrderEdge(&key, segment);
    const auto removal = mPendingSecondRemoves.find(key);
    if (removal != mPendingSecondRemoves.end()) {
        mPendingSecondRemoves.erase(removal);
        return false;
    }
    mPendingSecondAdds[key] = *style;
    return true;
}

void cFenceGeometryNode::RemoveSecondSegment(const FloorEdge *segment)
{
    FloorEdge key;
    cFloorThicknessGeometryNode::OrderEdge(&key, segment);
    const auto add = mPendingSecondAdds.find(key);
    if (add != mPendingSecondAdds.end()) {
        mPendingSecondAdds.erase(add);
        return;
    }
    mPendingSecondRemoves[key] = kQueuedSecondRemove;
}

// ---- the draw elements ----
void cFenceGeometryNode::SetDetailLevel(uint32_t level)
{
    if (level >= 1 && level <= kMaxDetailLevel) mDetailLevel = static_cast<int32_t>(level);
}

void cFenceGeometryNode::ClearChanged()
{
    for (nGZSceneGraph::cGeometryNodeElement &element : mElements) element.mPrepared &= kPreparedMask;
}

void cFenceGeometryNode::MarkChanged(const char *name)
{
    uint32_t i = 0;
    if (FindSubset(name, &i) && i < mElements.size()) {
        uint16_t &prepared = mElements[i].mPrepared; // the high byte is the changed flag: set to 1
        prepared = static_cast<uint16_t>((prepared & kPreparedMask) | kChangedBit);
    }
}

bool cFenceGeometryNode::FindSubset(const char *name, uint32_t *index)
{
    ServiceCell cell;
    nGZSceneGraph::MakeNameCell(&cell, name);
    const auto subset = mSubsets.find(cell.mValue);
    const bool found = subset != mSubsets.end();
    if (found) *index = subset->second;
    cell.Close();
    return found;
}

// ---- the rebuild ----
void cFenceGeometryNode::ApplyQueues()
{
    // A change is an unbuild and a build with the new style.
    for (const auto &entry : mPendingChanges) {
        const int32_t style = entry.second;
        UnbuildSegment(&entry.first);
        BuildSegment(&entry.first, &style);
    }
    mPendingChanges.clear();
    for (const auto &entry : mPendingAdds) {
        const int32_t style = entry.second;
        BuildSegment(&entry.first, &style);
    }
    mPendingAdds.clear();
    for (const auto &entry : mPendingRemoves) UnbuildSegment(&entry.first);
    mPendingRemoves.clear();
    for (const auto &entry : mPendingSecondAdds) {
        const int32_t style = entry.second;
        BuildSecondSegment(&entry.first, &style);
    }
    mPendingSecondAdds.clear();
    for (const auto &entry : mPendingSecondRemoves) UnbuildSecondSegment(&entry.first);
    mPendingSecondRemoves.clear();
}

void cFenceGeometryNode::RefreshGroups()
{
    for (auto &entry : mSegmentGroups) entry.second.Refresh();
    for (auto &entry : mPostGroups) entry.second.Refresh();
}

// As lotparts::PassParts (0x316700), over the segment groups and then the post groups.
void cFenceGeometryNode::PassGroups(uint32_t *vertexTotal, uint32_t *indexTotal)
{
    uint32_t count = 0;
    for (auto &entry : mSegmentGroups) {
        SegmentGroup &group = entry.second;
        AddGroup(entry.first.c_str(), &count, vertexTotal, indexTotal, group.mVertexCount, group.mIndexCount,
                 group.mFormat.mPtr, &group.mBox);
    }
    for (auto &entry : mPostGroups) {
        PostGroup &group = entry.second;
        AddGroup(entry.first.c_str(), &count, vertexTotal, indexTotal, group.mVertexCount, group.mIndexCount,
                 group.mFormat.mPtr, &group.mBox);
    }
    mRenderInfo.mElementCount = count;
    UpdateBounds();
}

void cFenceGeometryNode::UpdateBounds()
{
    nGZCompGeom::BoundBox bounds;
    const nGZCompGeom::BoundBox *const result = ComputeBounds(&bounds);
    mRenderInfo.mBox = *result;
    if (mBoundingBoxes.empty()) {
        mBoundingBoxes.resize(1);
        mBoundsRecords = mBoundingBoxes.data();
        mBoundsInfo = 1;
    }
    static_assert(std::is_same<nGZSceneGraph::cGeometryNodeRecord24, nGZCompGeom::BoundBox>::value,
                  "the bounds records are boxes");
    mBoundingBoxes.front() = mRenderInfo.mBox;
}

// As lotparts::MakeDeviceBuffers (0x316a00), the elements numbered across the segment groups and then the post groups.
void cFenceGeometryNode::MakeDeviceBuffers(uint32_t vertexTotal, uint32_t indexTotal)
{
    using nGZGraphic4::cIStaticVertexArray;
    try {
        nGZGraphic4::cIDeviceDX *const device = nGZGraphic4::GetCurrentDeviceCached();
        if (!device || !device->IsDeviceReady()) return;
        if (!ResetDeviceState(false, false))
            throw static_cast<const char *>("Failed initialization of sw vertex declaration!");

        mVertexArray.Reset();
        GZCOM()->GetClassObject(kComponentArrayClass, kComponentArrayIid, &mVertexArray.mPtr);
        auto *const vertices = static_cast<cIStaticVertexArray *>(mVertexArray.mPtr);
        if (!vertices->Create(device, vertexTotal, kArrayKind))
            throw static_cast<const char *>("Failed initialization of vertex component array!");
        uint8_t *const vertexLock = static_cast<uint8_t *>(vertices->Lock(1, 0, 0));
        uint32_t i = 0;
        for (const auto &entry : mSegmentGroups) FillVertices(entry.second, vertexLock, entry.second.mFormat.mPtr, i++);
        for (const auto &entry : mPostGroups) FillVertices(entry.second, vertexLock, entry.second.mFormat.mPtr, i++);

        mIndexArray.Reset();
        GZCOM()->GetClassObject(kIndexArrayClass, kIndexArrayIid, &mIndexArray.mPtr);
        auto *const indices = static_cast<cIStaticVertexArray *>(mIndexArray.mPtr);
        if (!indices->Create(device, indexTotal * 2, kArrayKind))
            throw static_cast<const char *>("Failed initialization of vertex index array!");
        uint16_t *const indexLock = static_cast<uint16_t *>(indices->Lock(1, 0, 0));
        i = 0;
        for (const auto &entry : mSegmentGroups) FillIndices(entry.second, indexLock, i++);
        for (const auto &entry : mPostGroups) FillIndices(entry.second, indexLock, i++);
        // ORIGINAL-BUG: 0x346b40 tests the index total before both Unlocks, so with no indices neither array is
        // unlocked (as lotparts::MakeDeviceBuffers).
        if (indexTotal != 0) {
            indices->Unlock();
            vertices->Unlock();
        }
    } catch (const char *) { // the original catches char * only: anything else a callee throws goes on up
        cGeometryNode::Reset();
    }
}

// 0x347e80 (segments), 0x348070 (posts): group `i`'s pieces' vertices copied element by element (CopyElement) into
// `lock` from its draw element's base vertex on.
template <class G>
void cFenceGeometryNode::FillVertices(const G &group, uint8_t *lock, nGZGraphic4::cIVertexFormat *format, uint32_t i)
{
    // The stream count is tested signed (jle at 0x347ea0): a count with the top bit set means no stride.
    const uint32_t stride = static_cast<int32_t>(format->GetStreamCount()) > 0 ? format->GetStreamSize(0) : 0;
    uint32_t offset = mElements[i].mBaseVertex * stride;
    for (const auto &entry : group.mPieces) {
        cFencePiece &piece = *entry.second.mPtr;
        const uint32_t count = format->GetTotalElementCount();
        for (uint32_t j = 0; j < count; ++j) {
            nGZGraphic4::cVertexElement e;
            format->GetElement(&e, 0, j);
            CopyElement(lock + offset, format, e.usage, e.index, piece.mBuffers.Raw());
        }
        offset += static_cast<uint32_t>(piece.mBuffers.mPositions.size()) * stride;
    }
}

// 0x347d80 (segments), 0x347f70 (posts): group `i`'s pieces' indices into `indices` from its draw element's first index
// on, each piece's moved past the vertices before it. A hidden piece's triangles are written degenerate: each
// triangle's three entries all its first index.
//
// The original adds a shown piece's indices two at a time as one 32-bit word, so an index pushed past 0xffff
// carries into its neighbour; that is a compiler artifact of an index buffer already overflowed, not matched here.
template <class G> void cFenceGeometryNode::FillIndices(const G &group, uint16_t *indices, uint32_t i)
{
    uint16_t *out = indices + mElements[i].mFirstIndex;
    uint32_t base = 0;
    for (const auto &entry : group.mPieces) {
        const cFencePiece &piece = *entry.second.mPtr;
        const std::vector<uint16_t> &source = piece.mIndices;
        const size_t count = source.size();
        if (!piece.mHidden) {
            for (size_t k = 0; k < count; ++k) out[k] = static_cast<uint16_t>(source[k] + base);
        } else {
            // The original (0x347d80, 0x347f70) steps by whole triangles and writes all three entries, so a count not
            // a multiple of 3 would write past the piece's own into the next piece's (or past the buffer). Ours clamps
            // the last triangle to the piece, as MakeDeviceBuffers keeps every write inside the arrays. The piece
            // builders (0x3461f0, 0x3440b0) each append a model group's whole index range and add none of their own,
            // so a piece holds a partial triangle only if a model's group has one.
            for (size_t k = 0; k < count; k += 3) {
                const uint16_t first = static_cast<uint16_t>(source[k] + base);
                for (size_t j = 0; j < 3 && k + j < count; ++j) out[k + j] = first;
            }
        }
        out += count;
        base += static_cast<uint32_t>(piece.mBuffers.mPositions.size());
    }
}
// The two kinds' fills, each its own function in the original (0x347e80 / 0x348070, 0x347d80 / 0x347f70).
template void cFenceGeometryNode::FillVertices(const SegmentGroup &, uint8_t *, nGZGraphic4::cIVertexFormat *, uint32_t);
template void cFenceGeometryNode::FillVertices(const PostGroup &, uint8_t *, nGZGraphic4::cIVertexFormat *, uint32_t);
template void cFenceGeometryNode::FillIndices(const SegmentGroup &, uint16_t *, uint32_t);
template void cFenceGeometryNode::FillIndices(const PostGroup &, uint16_t *, uint32_t);

void cFenceGeometryNode::UnbuildSegment(const FloorEdge *segment)
{
    FloorEdge key;
    cFloorThicknessGeometryNode::OrderEdge(&key, segment);
    const auto names = mSegmentGroupNames.equal_range(key);
    if (names.first == names.second) return;
    for (auto name = names.first; name != names.second; ++name) {
        const auto group = mSegmentGroups.find(name->second);
        // A miss leaves the loop, as the original's end test does (cmp esi,[eax] at 0x3493ae, je 0x3494ca past the
        // loop); UnbuildPost's original has no such test (its skip is ours, under the strict-filing precondition).
        if (group == mSegmentGroups.end()) break;
        group->second.mPieces.erase(key); // releases the piece
        if (group->second.mPieces.empty())
            mSegmentGroups.erase(group);
        else
            group->second.mChanged = true;
    }
    mSegmentGroupNames.erase(key);
}

void cFenceGeometryNode::Rebuild()
{
    ApplyQueues();
    RefreshGroups();
    mSubsets.clear();
    mElements.clear();
    mRecords.clear();
    mIndexArray.Reset();
    mVertexArray.Reset();
    mSecondStreamArray.Reset();
    ReleaseElementResources();
    uint32_t vertexTotal = 0;
    uint32_t indexTotal = 0;
    PassGroups(&vertexTotal, &indexTotal);
    if (!mSegmentGroups.empty() || !mPostGroups.empty()) MakeDeviceBuffers(vertexTotal, indexTotal);
    nGZEvent::cNullEvent event;
    NotifyListeners(kBuiltEvent, 0, &event);
    AskListeners(kBuiltQuery, 0, &event);
}

// ---- the partial update (slots 4 and 5) ----
void cFenceGeometryNode::ApplyChangesInPlace()
{
    for (const auto &entry : mPendingChanges) {
        const int32_t style = entry.second;
        UnbuildSegment(&entry.first);
        BuildSegment(&entry.first, &style);
        const auto names = mSegmentGroupNames.equal_range(entry.first);
        for (auto name = names.first; name != names.second; ++name) mChangedSegmentGroups.insert(name->second);
    }
    mPendingChanges.clear();
    for (const auto &entry : mPostValues) {
        const uint32_t value = entry.second;
        UnbuildPost(&entry.first);
        BuildPost(&value, &entry.first, false);
        const auto names = mPostGroupNames.equal_range(entry.first);
        for (auto name = names.first; name != names.second; ++name) mChangedPostGroups.insert(name->second);
    }
    mPostValues.clear();
}

template <class G>
void cFenceGeometryNode::UpdateGroupVertices(std::map<std::string, G, cGeometryNameLess> &groups,
                                             const std::string &name, uint8_t *lock)
{
    const auto found = groups.find(name);
    if (found == groups.end()) return;
    G &group = found->second;
    group.Refresh();
    // The name's cell stays open until the subset is filled (closed after the fill, as 0x349cf0 / 0x349e00).
    ServiceCell cell;
    nGZSceneGraph::MakeNameCell(&cell, name.c_str());
    const auto subset = mSubsets.find(cell.mValue);
    if (subset != mSubsets.end()) {
        const uint32_t i = subset->second;
        mElements[i].mBox = group.mBox;
        FillVertices(group, lock, static_cast<nGZGraphic4::cIVertexFormat *>(mRecords[i].mRef.mPtr), i);
    }
    cell.Close();
}

template <class G>
void cFenceGeometryNode::UpdateGroupIndices(std::map<std::string, G, cGeometryNameLess> &groups,
                                            const std::string &name, uint16_t *lock)
{
    const auto found = groups.find(name);
    if (found == groups.end()) return;
    G &group = found->second;
    group.Refresh();
    ServiceCell cell; // open until the subset is filled, as for the vertices
    nGZSceneGraph::MakeNameCell(&cell, name.c_str());
    const auto subset = mSubsets.find(cell.mValue);
    if (subset != mSubsets.end()) {
        const uint32_t i = subset->second;
        FillIndices(group, lock, i);
        uint16_t &prepared = mElements[i].mPrepared; // the changed byte set to 1
        prepared = static_cast<uint16_t>((prepared & kPreparedMask) | kChangedBit);
    }
    cell.Close();
}

void cFenceGeometryNode::UpdateChangedVertices()
{
    ApplyChangesInPlace();
    nGZGraphic4::cIDeviceDX *const device = nGZGraphic4::GetCurrentDeviceCached();
    if (!device || !device->IsDeviceReady() || !mVertexArray.mPtr) return;
    auto *const vertices = static_cast<nGZGraphic4::cIStaticVertexArray *>(mVertexArray.mPtr);
    uint8_t *const lock = static_cast<uint8_t *>(vertices->Lock(1, 0, 0));
    for (const std::string &name : mChangedSegmentGroups) UpdateGroupVertices(mSegmentGroups, name, lock);
    for (const std::string &name : mChangedPostGroups) UpdateGroupVertices(mPostGroups, name, lock);
    mChangedSegmentGroups.clear();
    mChangedPostGroups.clear();
    vertices->Unlock();
    UpdateBounds();
    nGZEvent::cNullEvent event;
    AskListeners(kBuiltQuery, 0, &event);
}

void cFenceGeometryNode::UpdateChangedIndices()
{
    nGZGraphic4::cIDeviceDX *const device = nGZGraphic4::GetCurrentDeviceCached();
    if (!device || !device->IsDeviceReady() || !mIndexArray.mPtr) return;
    auto *const indices = static_cast<nGZGraphic4::cIStaticVertexArray *>(mIndexArray.mPtr);
    uint16_t *const lock = static_cast<uint16_t *>(indices->Lock(1, 0, 0));
    for (const std::string &name : mChangedSegmentGroups) UpdateGroupIndices(mSegmentGroups, name, lock);
    for (const std::string &name : mChangedPostGroups) UpdateGroupIndices(mPostGroups, name, lock);
    mChangedSegmentGroups.clear();
    mChangedPostGroups.clear();
    indices->Unlock();
}

// ---- the pieces' names ----
void cFencePieceName::SetLinkIndex(uint32_t linkIndex)
{
    mLinkIndex = linkIndex;
    Compose();
}

void cFencePieceName::SetMaterial(const char *material)
{
    mMaterial.AsInterface()->FromChar(material);
    Compose();
}

void cFencePieceName::SetRoom(const uint16_t *room)
{
    mRoom = *room;
    Compose();
}

void cFencePieceName::SetBlock(int32_t x, int32_t y)
{
    mBlockX = x;
    mBlockY = y;
    Compose();
}

void cFencePieceName::SetGroup(const char *group)
{
    mGroup.AsInterface()->FromChar(group);
    Compose();
}

void cFencePieceName::SetKind(const char *kind)
{
    mKind.AsInterface()->FromChar(kind);
    Compose();
}

void cFencePieceName::SetPairSide(int32_t side)
{
    mPairSide = side;
    Compose();
}

void cFencePieceName::Compose()
{
    mName.Sprintf("%s_sub[%s]_ch%d_t%s_r%d_sX%d_sY%d_x%d", mMaterial.mString.c_str(), mGroup.ToChar(), mLinkIndex,
                  mKind.ToChar(), static_cast<int16_t>(mRoom), mBlockX, mBlockY, mPairSide);
}

// ---- the post builders ----
void cFenceGeometryNode::FindArchShape(uint32_t id, uint32_t part, cIGZUnknown **out)
{
    // Precondition: the catalog has a default arch. The original takes the arch's face from the catalog (call
    // [edx+0x88] at 0x347689) and reads its vtable unchecked (mov edx,[ecx] at 0x3476a3 and in each other case).
    cIFenceArchFace *const arch = worldcatalog::FenceArchFace(id);
    const char *name = nullptr;
    switch (part) {
    case 0: name = arch->CenterModelName(); break;
    case 1: name = arch->EastModelName(); break;
    case 2: name = arch->WestModelName(); break;
    case 3: name = arch->ArchPostModelName(); break;
    default: break;
    }
    FindShapeByName(name, out);
}

void cFenceGeometryNode::FindStyleGeometry(const FenceStyleKey *key, cIGZUnknown **shape, cIGZUnknown **container)
{
    const auto cached = mStylePieces.find(*key);
    if (cached != mStylePieces.end()) {
        // Precondition: the caches hold no nulls (filled only below, with both present); the original AddRefs both
        // unchecked (mov eax,[ecx] / call [eax+4] at 0x3474cf / 0x3474d1 and 0x3474d6 / 0x3474d8).
        *container = cached->second.mPtr;
        *shape = mSecondStylePieces[*key].mPtr;
        (*container)->AddRef();
        (*shape)->AddRef();
        return;
    }
    FindFenceShape(key->mId, key->mFirst, key->mSecond, shape);
    if (*shape && nGZSceneGraph::FillGeometryContainer(static_cast<nGZSceneGraph::cICompositionTreeNode *>(*shape),
                                                       container)) {
        mStylePieces[*key] = CachedRef(*container);
        mSecondStylePieces[*key] = CachedRef(*shape);
    }
}

void cFenceGeometryNode::FindPairGeometry(const FencePairKey *key, cIGZUnknown **shape, cIGZUnknown **container)
{
    const auto cached = mPairPieces.find(*key);
    if (cached != mPairPieces.end()) {
        // Precondition: as FindStyleGeometry's (the unchecked AddRefs at 0x347363 / 0x347365 and 0x34736a /
        // 0x34736c).
        *container = cached->second.mPtr;
        *shape = mSecondPairPieces[*key].mPtr;
        (*container)->AddRef();
        (*shape)->AddRef();
        return;
    }
    FindArchShape(key->mFirst, key->mSecond, shape);
    if (*shape && nGZSceneGraph::FillGeometryContainer(static_cast<nGZSceneGraph::cICompositionTreeNode *>(*shape),
                                                       container)) {
        mPairPieces[*key] = CachedRef(*container);
        mSecondPairPieces[*key] = CachedRef(*shape);
    }
}

void cFenceGeometryNode::NamePiece(const FloorEdge *edge, uint32_t linkIndex, const char *material, const char *group,
                                   cFencePieceName *name, int32_t pairSide)
{
    const worlditer::PointCoord &a = edge->point[0], &b = edge->point[1];
    const float centreX = (a.x + b.x) * 0.5f;
    const float centreY = (a.y + b.y) * 0.5f;
    // The room query takes the first end's level in the position's third word, as its bits.
    const float position[3] = {centreX, centreY, std::bit_cast<float>(a.level)};
    auto *const partitions = static_cast<nTSWorld::cIPartitionManager *>(worldsvc::CachedWorldDB()->GetPartitions());
    const uint16_t room = static_cast<uint16_t>(partitions->GetRoomAtPosition(position, 0, false));
    const uint32_t blockX = static_cast<uint32_t>(static_cast<int32_t>(std::floor(centreX)));
    const uint32_t blockY = static_cast<uint32_t>(static_cast<int32_t>(std::floor(centreY)));
    const uint32_t detail = static_cast<uint32_t>(mDetailLevel);
    name->SetMaterial(material);
    name->SetRoom(&room);
    name->SetBlock(static_cast<int32_t>(blockX / detail), static_cast<int32_t>(blockY / detail));
    name->SetLinkIndex(linkIndex);
    const bool point = a.level == b.level && nGZCompGeom::NearlyEqual(a.x, b.x) && nGZCompGeom::NearlyEqual(a.y, b.y);
    name->SetKind(point ? "Vertex" : "Segment");
    name->SetGroup(group);
    if (pairSide != -1) name->SetPairSide(pairSide);
}

void cFenceGeometryNode::BuildPostPiece(const LayerVertex *post, cIGZUnknown *shape, cIGZUnknown *container,
                                        const float *transform, bool second, bool third)
{
    auto *const geometry = static_cast<nGZSceneGraph::cIGeometryDataContainer *>(container);
    std::vector<LotGeometryVectors> buffers;
    FillLotGeometryBuffers(geometry, transform, &buffers);
    const FloorEdge edge{{{post->x, post->y, post->level}, {post->x, post->y, post->level}}};
    for (uint32_t i = 0; i < geometry->CountGroups(); ++i) {
        const nGZSceneGraph::cGeometryNodeRef<cFenceVertexPiece> piece(new cFenceVertexPiece);
        piece.mPtr->mPost = *post;
        nGZSceneGraph::cGeometryGroupInfo info;
        geometry->GetGroupInfo(&info, i);
        cRZString boundsName;
        boundsName.Sprintf("%s_ch%d_tp%d_diag%d", info.mName, info.mLinkIndex, 1, 0);
        nGZCompGeom::BoundBox box;
        // receiver: this node (cBaseGeometryNode's slot 55, through the vtable as the original calls it)
        cBaseGeometryNode *const self = this;
        piece.mPtr->mBox = *self->GroupBounds(&box, boundsName.ToChar(), geometry, transform, info.mLinkIndex, i);
        cFencePieceName name;
        const int32_t pairSide = second || third ? static_cast<int32_t>(second) : -1;
        const char *const material =
            static_cast<nGZSceneGraph::cIShape *>(shape)->MaterialNameOf(info.mName);
        NamePiece(&edge, info.mLinkIndex, material, info.mName, &name, pairSide);
        // ORIGINAL-BUG: 0x3461f0: no bounds check on the link index (imul ecx,[ebp-0x114],0x64 at 0x3464f3: the
        // 100-byte record stride, never compared with the record count).
        piece.mPtr->mBuffers = buffers[info.mLinkIndex];
        terrainmesh::HeldRange<uint16_t> range;
        geometry->GetGroupVertexIndices(&range.r, i);
        AppendIndexRange(&range.r, &piece.mPtr->mIndices);
        FilePost(post, piece.mPtr, name.mName.ToChar(), second, third);
    }
}

void cFenceGeometryNode::FilePost(const LayerVertex *post, cFencePiece *piece, const char *name, bool second,
                                  bool third)
{
    PostGroup &group = mPostGroups[name];
    group.mChanged = true;
    group.mPieces[*post] = PieceRef(piece);
    if (second) {
        mSecondPostGroupNames.emplace(*post, name);
    } else if (third) {
        mThirdPostGroupNames.emplace(*post, name);
    } else {
        if (mHiddenPosts.find(*post) != mHiddenPosts.end()) piece->mHidden = true;
        mPostGroupNames.emplace(*post, name);
    }
}

// ---- the posts (slots 8 and 9) ----
bool cFenceGeometryNode::BuildPost(const uint32_t *id, const LayerVertex *post, bool second)
{
    cIGZUnknown *shape = nullptr;
    cIGZUnknown *container = nullptr;
    bool pair = false;
    if (worldcatalog::IsKind1Or3(id)) {
        const FenceStyleKey key{*id, false, second};
        FindStyleGeometry(&key, &shape, &container);
    } else if (worldcatalog::IsKind2(id)) {
        const FencePairKey key{*id, 3};
        FindPairGeometry(&key, &shape, &container);
        pair = true;
    }
    if (container) {
        float position[3];
        worldmath::WithGroundHeight(position, &post->x);
        if (!pair) {
            int32_t tile[3];
            if (worldheights::VertexTouchesDeckFoundation(worldmath::RoundPositionToTileB(tile, &post->x)) &&
                !worldcatalog::IsKind1Or3DividingRooms(id) &&
                (!worldcatalog::IsKind3(id) || worldstructure::AnyWallAtPostIs(post, *id)))
                position[2] += kDeckPostLift;
        }
        // Upright and unscaled: the turn is the identity (half angle 0 about z).
        constexpr float kAxis[3] = {0.0f, 0.0f, 1.0f};
        const math::Quaternion turn = math::Quaternion::FromAxisHalfAngle(kAxis, 0.0);
        float rotation[9];
        nGZCompGeom::QuaternionToMatrix(rotation, &turn.x);
        const float scale[3] = {1.0f, 1.0f, 1.0f};
        float transform[16];
        nGZCompGeom::Matrix4FromRotationScaleTranslation(rotation, scale, position, transform);
        BuildPostPiece(post, shape, container, transform, false, false);
    }
    if (container) container->Release();
    if (shape) shape->Release();
    return true;
}

void cFenceGeometryNode::UnbuildPost(const LayerVertex *post)
{
    const auto names = mPostGroupNames.equal_range(*post);
    for (auto name = names.first; name != names.second; ++name) {
        // Precondition: a filed name has its group (the original, 0x348ee0, uses the find 0x348f8e unchecked: a miss
        // falls back to the header node at 0x348fc0 and is used as the group). The original has no miss test here,
        // so ours skips the name and steps on; UnbuildSegment's break instead follows its original's end test.
        const auto group = mPostGroups.find(name->second);
        if (group == mPostGroups.end()) continue;
        group->second.mPieces.erase(*post); // releases the piece
        if (group->second.mPieces.empty())
            mPostGroups.erase(group);
        else
            group->second.mChanged = true;
    }
    mPostGroupNames.erase(*post);
}

// ---- the segment builders ----
namespace {

// The turn about z by `angle` (radians) as a rotation matrix, for the transforms below.
void TurnAboutZ(float angle, float rotation[9])
{
    constexpr float kAxis[3] = {0.0f, 0.0f, 1.0f};
    const math::Quaternion turn = math::Quaternion::FromAxisHalfAngle(kAxis, static_cast<double>(angle * 0.5f));
    nGZCompGeom::QuaternionToMatrix(rotation, &turn.x);
}

// The transform of a piece turned by `rotation` at `position`, unscaled.
void PlaceAt(const float rotation[9], const float position[3], float transform[16])
{
    const float scale[3] = {1.0f, 1.0f, 1.0f};
    nGZCompGeom::Matrix4FromRotationScaleTranslation(rotation, scale, position, transform);
}

// The heading of the run from `from` to `to` in the floor plane (radians, atan2 of the rise in y over the run in x).
float Heading(float dx, float dy)
{
    return static_cast<float>(std::atan2(static_cast<double>(dy), static_cast<double>(dx)));
}

// The wall rectangle from a point `from` (x, y, level) to `from + d`, at the point's level.
worldstructure::WallSegment RunFrom(const worlditer::PointCoord &from, float dx, float dy)
{
    return {{from.x, from.y, from.level}, {from.x + dx, from.y + dy, from.level}};
}

// The names `names` files under `key` appended to `out` as subset names, each with `flags` in its value (the
// material: the name up to "_sub[").
template <class Names, class Key>
void AppendSubsetNames(const Names &names, const Key &key, int32_t flags, GeometrySubsetNames *out)
{
    const auto range = names.equal_range(key);
    for (auto it = range.first; it != range.second; ++it) {
        const std::string &name = it->second;
        out->push_back(GeometrySubsetName());
        out->back().mName = SubsetString(name.c_str());
        const std::string material = name.substr(0, name.find(lotparts::kSubsetSeparator));
        out->back().mMaterial = SubsetString(material.c_str());
        out->back().mValue = static_cast<uint32_t>(flags);
    }
}

} // namespace

bool cFenceGeometryNode::BuildSegment(const FloorEdge *segment, const int32_t *style)
{
    auto *const partitions = static_cast<nTSWorld::cIPartitionManager *>(worldsvc::CachedWorldDB()->GetPartitions());
    const worldstructure::WallSegment given{{segment->point[0].x, segment->point[0].y, segment->point[0].level},
                                            {segment->point[1].x, segment->point[1].y, segment->point[1].level}};
    const worldstructure::WallSegment wall = partitions->WallSegmentOf(&given);
    const float lift = worldheights::SegmentOnDeckFoundation(&wall.from.x) ? kDeckPostLift : 0.0f;
    float from[3];
    float to[3];
    worldmath::WithGroundHeight(from, &wall.from.x);
    worldmath::WithGroundHeight(to, &wall.to.x);
    const float dx = to[0] - from[0];
    const float dy = to[1] - from[1];
    const float rise = to[2] - from[2];
    float rotation[9];
    TurnAboutZ(Heading(dx, dy), rotation);
    int32_t cell[5];
    worldrect::CellOfRect(cell, &wall.from.x);
    const bool diagonal = (cell[3] & kDiagonalSides) != 0;
    const float length = static_cast<float>(std::sqrt(static_cast<double>(dy * dy + dx * dx)));
    const float slope = rise / length;
    cIGZUnknown *shape = nullptr;
    cIGZUnknown *container = nullptr;
    const FenceStyleKey key{static_cast<uint32_t>(*style), true, diagonal};
    FindStyleGeometry(&key, &shape, &container);
    from[2] += lift;
    if (container) {
        float transform[16];
        PlaceAt(rotation, from, transform);
        transform[8] = slope; // the run's rise per unit of length sheared into the height (x's z row)
        const FloorEdge edge{{{wall.from.x, wall.from.y, wall.from.level}, {wall.to.x, wall.to.y, wall.to.level}}};
        FloorEdge ordered;
        cFloorThicknessGeometryNode::OrderEdge(&ordered, &edge);
        BuildSegmentPiece(&ordered, shape, container, transform, diagonal, false);
    }
    if (container) container->Release();
    if (shape) shape->Release();
    return true;
}

void cFenceGeometryNode::BuildSecondSegment(const FloorEdge *segment, const int32_t *style)
{
    const worlditer::PointCoord &a = segment->point[0], &b = segment->point[1];
    float from[3];
    float to[3];
    worldmath::WithGroundHeight(from, &a.x);
    worldmath::WithGroundHeight(to, &b.x);
    const float dx = to[0] - from[0];
    const float dy = to[1] - from[1];
    const float angle = Heading(dx, dy);
    float rotation[9];
    TurnAboutZ(angle, rotation);
    cIGZUnknown *shape = nullptr;
    cIGZUnknown *container = nullptr;
    const FencePairKey key{static_cast<uint32_t>(*style), 0};
    FindPairGeometry(&key, &shape, &container);
    if (container) {
        float transform[16];
        PlaceAt(rotation, from, transform);
        FloorEdge ordered;
        cFloorThicknessGeometryNode::OrderEdge(&ordered, segment);
        BuildSegmentPiece(&ordered, shape, container, transform, false, true);
        const bool alongX = nGZCompGeom::NearlyEqual(std::fabs(dx), 1.0f);
        const uint32_t id = static_cast<uint32_t>(*style);
        auto *const partitions =
            static_cast<nTSWorld::cIPartitionManager *>(worldsvc::CachedWorldDB()->GetPartitions());
        // Each end: where a wall carries on past it (the run before the first end, after the second), the pair post
        // there is taken out; else the end gets the arch's post.
        const LayerVertex first{a.x, a.y, a.level};
        const worldstructure::WallSegment before = RunFrom(a, -dx, -dy);
        if (partitions->HasUnnamedSegment(&before))
            UnbuildPairPost(&first, alongX);
        else
            BuildPairStartPost(&first, &id, angle, alongX);
        const LayerVertex second{b.x, b.y, b.level};
        const worldstructure::WallSegment after = RunFrom(b, dx, dy);
        if (partitions->HasUnnamedSegment(&after))
            UnbuildPairPost(&second, alongX);
        else
            BuildPairEndPost(&second, &id, angle, alongX);
    }
    if (shape) shape->Release();
    if (container) container->Release();
}

void cFenceGeometryNode::UnbuildSecondSegment(const FloorEdge *segment)
{
    FloorEdge key;
    cFloorThicknessGeometryNode::OrderEdge(&key, segment);
    const auto names = mSecondSegmentGroupNames.equal_range(key);
    for (auto name = names.first; name != names.second; ++name) {
        // Precondition: a filed name has its group and the group the segment's piece (the original uses the find
        // 0x2eb8c0 at 0x348447 unchecked, and extracts the piece's node at 0x34851f without testing it against the
        // header). Ours skips such a name, as UnbuildPost's does.
        const auto group = mSegmentGroups.find(name->second);
        if (group == mSegmentGroups.end()) continue;
        group->second.mPieces.erase(key); // releases the piece
        if (group->second.mPieces.empty())
            mSegmentGroups.erase(group);
        else
            group->second.mChanged = true;
    }
    mSecondSegmentGroupNames.erase(key);

    const worlditer::PointCoord &a = segment->point[0], &b = segment->point[1];
    float from[3];
    float to[3];
    worldmath::WithGroundHeight(from, &a.x);
    worldmath::WithGroundHeight(to, &b.x);
    const float dx = to[0] - from[0];
    const float dy = to[1] - from[1];
    const float angle = Heading(dx, dy);
    const bool alongX = nGZCompGeom::NearlyEqual(std::fabs(dx), 1.0f);
    auto *const partitions = static_cast<nTSWorld::cIPartitionManager *>(worldsvc::CachedWorldDB()->GetPartitions());
    // Each end: with no wall carrying on past it the pair post there goes; where a second-kind wall does, that wall's
    // post on this end is built (its far end, so the sides swap: the first end gets an end post).
    const LayerVertex first{a.x, a.y, a.level};
    const worldstructure::WallSegment before = RunFrom(a, -dx, -dy);
    if (!partitions->HasUnnamedSegment(&before)) {
        UnbuildPairPost(&first, alongX);
    } else {
        const uint32_t id = partitions->UnnamedWallId(&before);
        if (worldcatalog::IsKind2(&id)) BuildPairEndPost(&first, &id, angle, alongX);
    }
    const LayerVertex second{b.x, b.y, b.level};
    const worldstructure::WallSegment after = RunFrom(b, dx, dy);
    if (!partitions->HasUnnamedSegment(&after)) {
        UnbuildPairPost(&second, alongX);
    } else {
        const uint32_t id = partitions->UnnamedWallId(&after);
        if (worldcatalog::IsKind2(&id)) BuildPairStartPost(&second, &id, angle, alongX);
    }
}

void cFenceGeometryNode::BuildSegmentPiece(const FloorEdge *segment, cIGZUnknown *shape, cIGZUnknown *container,
                                           const float *transform, bool diagonal, bool second)
{
    auto *const geometry = static_cast<nGZSceneGraph::cIGeometryDataContainer *>(container);
    std::vector<LotGeometryVectors> buffers;
    FillLotGeometryBuffers(geometry, transform, &buffers);
    for (uint32_t i = 0; i < geometry->CountGroups(); ++i) {
        const nGZSceneGraph::cGeometryNodeRef<cFenceSegmentPiece> piece(new cFenceSegmentPiece);
        piece.mPtr->mEdge = *segment;
        nGZSceneGraph::cGeometryGroupInfo info;
        geometry->GetGroupInfo(&info, i);
        cRZString boundsName;
        boundsName.Sprintf("%s_ch%d_tp%d_diag%d", info.mName, info.mLinkIndex, 0, static_cast<int32_t>(diagonal));
        nGZCompGeom::BoundBox box;
        // receiver: this node (cBaseGeometryNode's slot 55, through the vtable as the original calls it)
        cBaseGeometryNode *const self = this;
        piece.mPtr->mBox = *self->GroupBounds(&box, boundsName.ToChar(), geometry, transform, info.mLinkIndex, i);
        cFencePieceName name;
        const char *const material =
            static_cast<nGZSceneGraph::cIShape *>(shape)->MaterialNameOf(info.mName);
        NamePiece(segment, info.mLinkIndex, material, info.mName, &name, -1);
        // ORIGINAL-BUG: 0x3440b0: no bounds check on the link index (imul at 0x344386: the 100-byte record stride,
        // never compared with the record count).
        piece.mPtr->mBuffers = buffers[info.mLinkIndex];
        terrainmesh::HeldRange<uint16_t> range;
        geometry->GetGroupVertexIndices(&range.r, i);
        AppendIndexRange(&range.r, &piece.mPtr->mIndices);
        FileSegment(segment, piece.mPtr, name.mName.ToChar(), second);
    }
}

void cFenceGeometryNode::FileSegment(const FloorEdge *segment, cFencePiece *piece, const char *name, bool second)
{
    SegmentGroup &group = mSegmentGroups[name];
    group.mChanged = true;
    group.mPieces[*segment] = PieceRef(piece);
    if (second) {
        mSecondSegmentGroupNames.emplace(*segment, name);
    } else {
        if (mHiddenSegments.find(*segment) != mHiddenSegments.end()) piece->mHidden = true;
        mSegmentGroupNames.emplace(*segment, name);
    }
}

bool cFenceGeometryNode::BuildPairEndPost(const LayerVertex *post, const uint32_t *id, float angle, bool alongX)
{
    return BuildPairPost(post, FencePairKey{*id, kArchEastPart}, angle, alongX);
}

bool cFenceGeometryNode::BuildPairStartPost(const LayerVertex *post, const uint32_t *id, float angle, bool alongX)
{
    return BuildPairPost(post, FencePairKey{*id, kArchWestPart}, angle, alongX);
}

bool cFenceGeometryNode::BuildPairPost(const LayerVertex *post, const FencePairKey &key, float angle, bool alongX)
{
    cIGZUnknown *shape = nullptr;
    cIGZUnknown *container = nullptr;
    FindPairGeometry(&key, &shape, &container);
    const bool built = container != nullptr;
    if (built) {
        float position[3];
        worldmath::WithGroundHeight(position, &post->x);
        float rotation[9];
        TurnAboutZ(angle, rotation);
        float transform[16];
        PlaceAt(rotation, position, transform);
        BuildPostPiece(post, shape, container, transform, alongX, !alongX);
    }
    if (container) container->Release();
    if (shape) shape->Release();
    return built;
}

void cFenceGeometryNode::UnbuildPairPost(const LayerVertex *post, bool second)
{
    auto &names = second ? mSecondPostGroupNames : mThirdPostGroupNames;
    const auto range = names.equal_range(*post);
    for (auto name = range.first; name != range.second; ++name) {
        // The original tests the group lookup (0x2eb8c0) against the end at 0x3489ee and skips a miss.
        const auto group = mPostGroups.find(name->second);
        if (group == mPostGroups.end()) continue;
        group->second.mPieces.erase(*post); // releases the piece
        if (group->second.mPieces.empty())
            mPostGroups.erase(group);
        else
            group->second.mChanged = true;
    }
    names.erase(*post);
}

// ---- the subset names ----
void cFenceGeometryNode::ListSegmentSubsets(const FloorEdge *segment, int32_t flags, GeometrySubsetNames *names)
{
    AppendSubsetNames(flags == kSegmentSubset ? mSegmentGroupNames : mSecondSegmentGroupNames, *segment, flags, names);
}

void cFenceGeometryNode::ListPostSubsets(const LayerVertex *post, int32_t flags, GeometrySubsetNames *names, bool pair)
{
    AppendSubsetNames(mPostGroupNames, *post, flags, names);
    if (!pair) return;
    AppendSubsetNames(mSecondPostGroupNames, *post, flags, names);
    AppendSubsetNames(mThirdPostGroupNames, *post, flags, names);
}

// ---- hiding and showing (slots 14 to 17) ----
template <class G, class Names, class Key>
void cFenceGeometryNode::SetPiecesHidden(std::map<std::string, G, cGeometryNameLess> &groups, const Names &names,
                                         const Key &key, std::set<std::string, cGeometryNameLess> &changed,
                                         bool hidden)
{
    for (auto name = names.first; name != names.second; ++name) {
        changed.insert(name->second);
        // Precondition: a filed name has its group, and the group the key's piece (the original uses both finds
        // unchecked; see the slots' notes in db/status/cFenceGeometryNode.jsonl).
        const auto group = groups.find(name->second);
        if (group == groups.end()) continue;
        const auto piece = group->second.mPieces.find(key);
        if (piece == group->second.mPieces.end()) continue;
        piece->second.mPtr->mHidden = hidden;
        group->second.mChanged = true;
    }
}

bool cFenceGeometryNode::ShowSegment(const FloorEdge *segment, int32_t)
{
    FloorEdge key;
    cFloorThicknessGeometryNode::OrderEdge(&key, segment);
    mHiddenSegments.erase(key);
    auto *const partitions = static_cast<nTSWorld::cIPartitionManager *>(worldsvc::CachedWorldDB()->GetPartitions());
    // The wall is looked up by the segment as given, not the ordered key.
    const worldstructure::WallSegment wall{{segment->point[0].x, segment->point[0].y, segment->point[0].level},
                                           {segment->point[1].x, segment->point[1].y, segment->point[1].level}};
    if (partitions && partitions->HasWallSegment(&wall)) {
        const uint32_t id = partitions->GetWallId(&wall);
        if (worldcatalog::IsKind1Or3(&id))
            SetPiecesHidden(mSegmentGroups, mSegmentGroupNames.equal_range(key), key, mChangedSegmentGroups, false);
    }
    return true;
}

void cFenceGeometryNode::HideSegment(const FloorEdge *segment)
{
    FloorEdge key;
    cFloorThicknessGeometryNode::OrderEdge(&key, segment);
    SetPiecesHidden(mSegmentGroups, mSegmentGroupNames.equal_range(key), key, mChangedSegmentGroups, true);
    mHiddenSegments.insert(key);
}

bool cFenceGeometryNode::ShowPost(const LayerVertex *post, int32_t)
{
    SetPiecesHidden(mPostGroups, mPostGroupNames.equal_range(*post), *post, mChangedPostGroups, false);
    mHiddenPosts.erase(*post);
    return true;
}

void cFenceGeometryNode::HidePost(const LayerVertex *post)
{
    SetPiecesHidden(mPostGroups, mPostGroupNames.equal_range(*post), *post, mChangedPostGroups, true);
    mHiddenPosts.insert(*post);
}

// ---- the names and shapes (slots 20 and 22) ----
bool cFenceGeometryNode::ListSubsetNames(const FloorEdge *segment, const uint32_t *id, GeometrySubsetNames *out)
{
    bool pair = false;
    if (worldcatalog::IsKind1Or3(id)) {
        FloorEdge key;
        cFloorThicknessGeometryNode::OrderEdge(&key, segment);
        ListSegmentSubsets(&key, kSegmentSubset, out);
    } else if (worldcatalog::IsKind2(id)) {
        FloorEdge key;
        cFloorThicknessGeometryNode::OrderEdge(&key, segment);
        ListSegmentSubsets(&key, kPairSegmentSubset, out);
        pair = true;
    }
    const worlditer::PointCoord &a = segment->point[0], &b = segment->point[1];
    const LayerVertex first{a.x, a.y, a.level};
    const LayerVertex second{b.x, b.y, b.level};
    ListPostSubsets(&first, kFirstPostSubset, out, pair);
    ListPostSubsets(&second, kSecondPostSubset, out, pair);
    return !out->empty();
}

void cFenceGeometryNode::FindFenceShape(uint32_t id, bool first, bool second, cIGZUnknown **out)
{
    // Precondition: the catalog has a default fence. The original falls back to the catalog's default fence
    // (call [eax+0x6c] at 0x3478d1) and reads its vtable unchecked (mov edx,[eax] at 0x3478db).
    cIFenceFace *const fence = worldcatalog::FenceFace(id);
    const char *const name =
        first ? (second ? fence->DiagRailModelName() : fence->RailModelName()) : fence->Name();
    FindShapeByName(name, out);
}

void cFenceGeometryNode::FindShapeByName(const char *name, cIGZUnknown **out)
{
    *out = nullptr;
    if (!name) return;
    // The system's FindShape is typed void ** (ifaces/cITSSGSystem.h); what it stores is the shape, counted.
    void *shape = nullptr;
    std::string own = std::string(name) + '_' + name;
    auto *const system = static_cast<ifaces::cITSSGSystem *>(GetCachedStateService());
    if (!system->FindShape(own.data(), &shape)) {
        std::string shared = std::string(name) + "_fence";
        static_cast<ifaces::cITSSGSystem *>(GetCachedStateService())->FindShape(shared.data(), &shape);
    }
    *out = static_cast<cIGZUnknown *>(shape);
}

void cFenceGeometryNode::CheckLayout()
{
    static_assert(sizeof(cFenceGeometryNode) == kSize, "cFenceGeometryNode size");
    static_assert(sizeof(cIFenceGeometryNode) == 8, "cIFenceGeometryNode: the vtable and the unread word");
    static_assert(sizeof(SegmentGroup) == 0x30 && sizeof(PostGroup) == 0x30, "group size");
    static_assert(offsetof(SegmentGroup, mVertexCount) == 0x18 && offsetof(SegmentGroup, mChanged) == 0x20 &&
                      offsetof(SegmentGroup, mFormat) == 0x24 && offsetof(SegmentGroup, mPieces) == 0x28,
                  "group members");
    static_assert(sizeof(FenceStyleKey) == 8 && sizeof(FencePairKey) == 8, "piece keys");
    static_assert(sizeof(cFencePiece) == cFencePiece::kSize, "cFencePiece size");
    static_assert(offsetof(cFencePiece, mBuffers) == 0x08 && offsetof(cFencePiece, mIndices) == 0x6c &&
                      offsetof(cFencePiece, mBox) == 0x78 && offsetof(cFencePiece, mHidden) == 0x90,
                  "cFencePiece members");
    static_assert(sizeof(cFenceSegmentPiece) == cFenceSegmentPiece::kSize, "cFenceSegmentPiece size");
    static_assert(offsetof(cFenceSegmentPiece, mEdge) == 0x94, "cFenceSegmentPiece edge");
    static_assert(sizeof(cFenceVertexPiece) == cFenceVertexPiece::kSize, "cFenceVertexPiece size");
    static_assert(offsetof(cFenceVertexPiece, mPost) == 0x94, "cFenceVertexPiece post");
    static_assert(offsetof(cFenceGeometryNode, mSegmentGroups) == 0x134, "mSegmentGroups");
    static_assert(offsetof(cFenceGeometryNode, mPostGroups) == 0x13c, "mPostGroups");
    static_assert(offsetof(cFenceGeometryNode, mSegmentGroupNames) == 0x144, "mSegmentGroupNames");
    static_assert(offsetof(cFenceGeometryNode, mThirdPostGroupNames) == 0x164, "mThirdPostGroupNames");
    static_assert(offsetof(cFenceGeometryNode, mDetailLevel) == 0x16c, "mDetailLevel");
    static_assert(offsetof(cFenceGeometryNode, mChangedSegmentGroups) == 0x170, "mChangedSegmentGroups");
    static_assert(offsetof(cFenceGeometryNode, mPendingAdds) == 0x180, "mPendingAdds");
    static_assert(offsetof(cFenceGeometryNode, mPendingRemoves) == 0x188, "mPendingRemoves");
    static_assert(offsetof(cFenceGeometryNode, mPendingSecondAdds) == 0x190, "mPendingSecondAdds");
    static_assert(offsetof(cFenceGeometryNode, mPendingSecondRemoves) == 0x198, "mPendingSecondRemoves");
    static_assert(offsetof(cFenceGeometryNode, mPendingChanges) == 0x1a0, "mPendingChanges");
    static_assert(offsetof(cFenceGeometryNode, mPostValues) == 0x1a8, "mPostValues");
    static_assert(offsetof(cFenceGeometryNode, mStylePieces) == 0x1b0, "mStylePieces");
    static_assert(offsetof(cFenceGeometryNode, mSecondPairPieces) == 0x1c8, "mSecondPairPieces");
    static_assert(offsetof(cFenceGeometryNode, mHiddenSegments) == 0x1d0, "mHiddenSegments");
    static_assert(offsetof(cFenceGeometryNode, mHiddenPosts) == 0x1d8, "mHiddenPosts");
}

// The most-derived flag is ignored: the virtual bases are always built. The factory 0x347930, the constructor's only
// caller, always passes 1.
cFenceGeometryNode *__fastcall cFenceGeometryNodeAdapters::Construct(cFenceGeometryNode *self, void *, uint32_t)
{
    return ::new (self) cFenceGeometryNode;
}

} // namespace nTSSG
