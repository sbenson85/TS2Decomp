// nGZSceneGraph::cOptimizedGeometryBuilder (lane 261127k). Layout and the hook decision: src/sg/cOptimizedGeometryBuilder.h.
//
// Build follows the original's call order (the tests compare the container's, the formats manager's and the formats'
// call streams): every re-fetch of the formats manager, every repeated container count and the iterator traffic are
// kept where the original has them. The element header and range helpers are ours (src/sg/cIndexedIterator.cpp), as is
// the known-identity test (src/sg/cGeometryNodeFormats.cpp), and so are the vertex-cache optimisers 0xc62a60 / 0xc62a80
// (src/sg/VertexCacheOptimize.cpp, over the graphic system's D3DX wrappers).
#include "sg/cOptimizedGeometryBuilder.h"

#include "gz/GraphicServices.h"
#include "gz/cVertexFormat.h"
#include "ifaces/cIGZPersistReader.h"
#include "ifaces/cIGZPersistWriter.h"
#include "sg/cGeometryDataContainerClass.h"
#include "sg/cGeometryNodeFormats.h"
#include "sg/cIndexedIterator.h"
#include "sg/cObjectGraphNodeImpl.h" // NewTypeName
#include "sg/VertexCacheOptimize.h"

#include <cstddef>
#include <cstring>
#include <vector>

namespace nGZSceneGraph {

static_assert(sizeof(cOptimizedGeometryBuilder) == 0x2c, "cOptimizedGeometryBuilder size (the factory allocates 0x2c)");
static_assert(offsetof(cOptimizedGeometryBuilder, mMode) == 0x14, "cOptimizedGeometryBuilder mode");

namespace {

using nGZGraphic4::cIVertexFormat;
using nGZGraphic4::cIVertexFormatsManager;
using nGZGraphic4::cVertexElement;
using Container = cIGeometryDataContainer;

constexpr uint32_t kPosition = 0x5b830781;
constexpr uint32_t kDeclarationNone = 6; // the "no such element" type FindElementAny answers


// A container range's three iterators, released end, begin, cursor (each when not null).
template <class T> struct RangeHolder {
    cGeometryRange<T> r{};

    RangeHolder() = default;
    RangeHolder(const RangeHolder &) = delete;
    RangeHolder &operator=(const RangeHolder &) = delete;
    ~RangeHolder()
    {
        if (r.mEnd) r.mEnd->Release();
        if (r.mBegin) r.mBegin->Release();
        if (r.mCurrent) r.mCurrent->Release();
    }
};

cIVertexFormatsManager *Formats() { return static_cast<cIVertexFormatsManager *>(nGZGraphic4::GetVertexFormatsManagerCached()); }

cIVertexFormat *FormatOf(const cGeometryNodeRefRecord &record) { return static_cast<cIVertexFormat *>(record.mRef.mPtr); }

// The size of a format's stream (0 when the format has no such stream).
uint32_t StreamSizeOrZero(cIVertexFormat *format, uint32_t stream)
{
    return static_cast<int32_t>(format->GetStreamCount()) > static_cast<int32_t>(stream) ? format->GetStreamSize(stream) : 0;
}

// Stores each value of a range at `dest`, `size` bytes apart.
template <class T> void StoreRange(RangeHolder<T> &range, uint8_t *dest, uint32_t size)
{
    while (!range.r.mCurrent->IsEqual(range.r.mEnd)) {
        const T value = range.r.mCurrent->Get();
        std::memcpy(dest, &value, sizeof(T));
        range.r.mCurrent->Next();
        dest += size;
    }
}

// The identities whose vertex data goes in the second stream (blend weights and indices, and the morph deltas).
bool SecondStream(uint32_t identity)
{
    switch (identity) {
    case 0xcb7206a1:
    case 0x3bd70105:
    case 0x5cf2cfe1:
    case 0xcb6f3a6a:
    case 0xdcf2cfdc:
    case 0xeb720693:
    case 0xfbd70111: return true;
    default: return false;
    }
}

// `count` items of `item` bytes gathered from `source`, `stride` bytes apart, then handed to the new element.
void SetGathered(Container *c, uint32_t element, const uint8_t *source, uint32_t stride, uint32_t count, uint32_t item)
{
    std::vector<char> gathered(count * item);
    char *out = gathered.data();
    for (uint32_t i = 0; i < count; ++i) {
        std::memcpy(out, source, item);
        source += stride;
        out += item;
    }
    c->SetElementData(element, count, gathered.data(), count * item, nullptr, 0);
}

} // namespace

// 0xa93ee0: new and the constructor (most-derived), answered as the cIGeometryBuilder.
cIGZUnknown *__cdecl cOptimizedGeometryBuilder::Create()
{
    cOptimizedGeometryBuilder *const builder = new cOptimizedGeometryBuilder;
    cIGeometryBuilder *const face = static_cast<cIOptimizedGeometryBuilder *>(builder);
    return face;
}

// 0xa93db0: cGeometryBuilder's part (0xa44b50), then the mode 2.
cOptimizedGeometryBuilder::cOptimizedGeometryBuilder() = default;

// 0xa93e50: nothing of its own; cGeometryBuilder's part.
cOptimizedGeometryBuilder::~cOptimizedGeometryBuilder() = default;

// 0xa959e0 (ret 8): a null out answers false; kIid gives the cIOptimizedGeometryBuilder face, counted through the
// virtual base; everything else is cGeometryBuilder's (0xa45310).
bool cOptimizedGeometryBuilder::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid != cIOptimizedGeometryBuilder::kIid) return cGeometryBuilder::QueryInterface(iid, out);
    *out = static_cast<cIOptimizedGeometryBuilder *>(this);
    static_cast<cIGeometryBuilder *>(this)->AddRef();
    return true;
}

// 0xa95a30 (ret 4): its type-info record read, cGeometryBuilder's Read (0x9dc310), the mode (a signed 16-bit value,
// sign-extended), then its record's name released.
void cOptimizedGeometryBuilder::Read(ifaces::cIGZPersistReader *reader)
{
    cPersistTypeInfo info;
    reader->ReadTypeInfo(&info);
    cGeometryBuilder::Read(reader);
    mMode = reader->GetSint16();
    if (info.mName) info.mName->Release();
}

// 0xa95aa0 (hidden out): {"cOptimizedGeometryBuilder" (a new counted cRZString), the class id, version 1}.
cPersistTypeInfo cOptimizedGeometryBuilder::GetTypeInfo()
{
    cPersistTypeInfo info;
    info.mName = NewTypeName("cOptimizedGeometryBuilder");
    info.mTypeId = kClassId;
    info.mVersion = kVersion;
    return info;
}

// 0xa95b80 (ret 4): its record (0xa95aa0 directly) through the writer's slot 28, its name released, cGeometryBuilder's
// Write (0xa45790), then the mode's low 16 bits (zero-extended).
void cOptimizedGeometryBuilder::Write(ifaces::cIGZPersistWriter *writer)
{
    cPersistTypeInfo info = cOptimizedGeometryBuilder::GetTypeInfo();
    writer->WriteTypeInfo(&info);
    if (info.mName) info.mName->Release();
    cGeometryBuilder::Write(writer);
    writer->SetSint16(static_cast<uint16_t>(mMode));
}

// 0xa93ec0.
const char *cOptimizedGeometryBuilder::GetName() { return "OptimizedGeometryBuilder"; }

// 0x9d8f10 (folded across classes; reached here through the vtordisp thunk 0x9d8ef9).
void cOptimizedGeometryBuilder::SetMode(int32_t mode) { mMode = mode; }

// 0x7d8120 (folded across classes; reached here through the vtordisp thunk 0x9d5513).
int32_t cOptimizedGeometryBuilder::GetMode() { return mMode; }

// 0xa93f70: every pair of elements with vertices (a vertex count, word 0) compared by their byte spans in the first
// stream: [first vertex * stride, first vertex * stride + count * stride - 1]. The arithmetic wraps as 32-bit words
// and the compares are signed, as the original's.
bool __stdcall cOptimizedGeometryBuilder::ElementsDisjoint(const std::vector<cGeometryNodeElement> *elements)
{
    const cGeometryNodeElement *const end = elements->data() + elements->size();
    for (const cGeometryNodeElement *a = elements->data(); a != end; ++a) {
        if (a->mVertexCount == 0) continue;
        const uint32_t startA = a->mBaseVertex * a->mStride0;
        for (const cGeometryNodeElement *b = a + 1; b != end; ++b) {
            if (b->mVertexCount == 0) continue;
            const uint32_t startB = b->mBaseVertex * b->mStride0;
            const uint32_t lastA = a->mStride0 * a->mVertexCount - 1 + startA;
            const uint32_t lastB = startB - 1 + b->mStride0 * b->mVertexCount;
            if (static_cast<int32_t>(startB) < static_cast<int32_t>(lastA) &&
                static_cast<int32_t>(startA) < static_cast<int32_t>(lastB))
                return false;
        }
    }
    return true;
}

// 0xa93fe0: only for a positive mode, indices and a triangle list (kind 3). Mode 1: the triangles reordered in place
// (0xc62a60). Mode 2 and up: 0xc62a80 reorders the triangles and renumbers the vertices, answering whether it did and
// the new-to-old vertex table; when it did, the run's vertices of each stream are gathered in the new order and
// copied back over the run.
void __stdcall cOptimizedGeometryBuilder::OptimizeElement(int32_t mode, cGeometryNodeElement *element, uint16_t *indices,
                                                          int32_t count, uint8_t *stream0, uint8_t *stream1)
{
    if (mode <= 0 || !indices || element->mPrimitiveType != 3) return;
    if (mode == 1) {
        OptimizeTriangleOrder(count / 3, indices);
        return;
    }
    std::vector<int32_t> remap;
    int32_t triangles = 0;
    uint32_t vertices = 0;
    const bool done = OptimizeTriangleList(count / 3, indices, &remap, &triangles, &vertices);
    if (!done) return;
    const uint32_t first = element->mBaseVertex;
    const uint32_t stride0 = element->mStride0;
    const uint32_t stride1 = element->mStride1;
    std::vector<char> gathered0(element->mVertexCount * stride0);
    std::vector<char> gathered1(stride1 * element->mVertexCount);
    char *out0 = gathered0.data();
    char *out1 = gathered1.data();
    for (const int32_t old : remap) {
        std::memcpy(out0, stream0 + (old + first) * stride0, stride0);
        out0 += stride0;
        if (stream1) {
            std::memcpy(out1, stream1 + (old + first) * stride1, stride1);
            out1 += stride1;
        }
    }
    std::memcpy(stream0 + first * stride0, gathered0.data(), element->mVertexCount * stride0);
    if (stream1) std::memcpy(stream1 + first * stride1, gathered1.data(), element->mVertexCount * stride1);
}

// 0xa941c0 (behind the vtordisp thunk 0xa941b5, which always calls it).
//   1. Each linkage used by a triangle or line group with indices gets a vertex format made from its known elements
//      (as cGeometryNode::BuildGeometry does, without the tangent setting); one with a three-float position gets its
//      vertex count and its first vertex in the packed streams (both streams aligned to the format's sizes), the
//      others drop the format again.
//   2. An element per such group: the list kind and primitive count, the group's word 0x10, its group, its run in the
//      packed index list, the format and its stream sizes, the linkage's first vertex.
//   3. The linkages' vertices copied into the two packed streams.
//   4. Each element's vertex range found from its group's indices: its vertex count, its first vertex moved up to the
//      lowest index, the indices copied (rebased to it) into the packed list, and a triangle list with word 0x10 of
//      0xffffffff optimised for the vertex cache at the builder's mode (at most 1 when the elements' vertex spans
//      overlap: the vertices are then not reordered).
//   5. Each group's indices written back (the lowest index added again), and each linkage, the first time one of its
//      groups is met: its aliases cleared and each element it holds that the format kept replaced by a new element
//      (set format 3) holding the packed vertices, the old element's data cleared.
void cOptimizedGeometryBuilder::Build(cIGeometryDataContainer *c)
{
    if (!c) return;

    std::vector<cGeometryNodeRefRecord> records(c->CountLinkages());

    // ---- the records' vertex formats ----
    uint32_t total0 = 0, total1 = 0;
    uint32_t type = 0; // ORIGINAL-BUG: carried across groups (uninitialised before the first known element)
    if (c->CountGroups() != 0) {
        uint32_t g = 0;
        do {
            cGeometryGroupInfo info;
            c->GetGroupInfo(&info, g);
            if (info.mPrimType == 0 || info.mPrimType == 2) {
                cGeometryLinkageHeader header;
                c->GetLinkageHeader(&header, info.mLinkIndex);
                cGeometryNodeRefRecord &record = records[info.mLinkIndex];
                if (info.mIndexCount != 0 && header.mReferencedSize != 0 && record.mRef.mPtr == nullptr) {
                    Formats()->BeginFormat();
                    for (int32_t e = 0; e < static_cast<int32_t>(header.mActiveCount); ++e) {
                        cGeometryElementHeader hdr;
                        LinkedElementHeader(&hdr, c, info.mLinkIndex, static_cast<uint32_t>(e));
                        if (IsKnownVertexElement(hdr.mIdentity)) {
                            switch (hdr.mBlockFormat) {
                            case 0:
                            case 1:
                            case 2:
                            case 3: type = hdr.mBlockFormat; break;
                            case 4: type = (hdr.mIdentity == 0xdb830795 ? 1u : 0u) + 4; break;
                            default: break;
                            }
                            cIVertexFormatsManager *const manager = Formats();
                            manager->AddElement(SecondStream(hdr.mIdentity) ? 1u : 0u, type, hdr.mIdentity,
                                                static_cast<uint8_t>(hdr.mRepetition));
                        }
                    }
                    cIVertexFormatsManager *const manager = Formats();
                    record.mRef.Reset();
                    manager->EndFormat(reinterpret_cast<cIVertexFormat **>(&record.mRef.mPtr));

                    cIVertexFormat *const format = FormatOf(record);
                    cVertexElement found;
                    format->FindElementAny(&found, kPosition, 0);
                    if (found.type == 2) {
                        record.mVertexCount = header.mReferencedSize;
                        const uint32_t size0 = StreamSizeOrZero(format, 0);
                        const uint32_t size1 = StreamSizeOrZero(format, 1);
                        if (size0 != 0 && static_cast<int32_t>(total0) % static_cast<int32_t>(size0) != 0)
                            total0 = (static_cast<int32_t>(total0) / static_cast<int32_t>(size0) + 1) * size0;
                        if (size1 != 0 && static_cast<int32_t>(total1) % static_cast<int32_t>(size1) != 0)
                            total1 = (static_cast<int32_t>(total1) / static_cast<int32_t>(size1) + 1) * size1;
                        // ORIGINAL-BUG: no zero check on the first stream's size (a format without a first stream).
                        const uint32_t base0 = total0 / size0;
                        const uint32_t base1 = size1 ? total1 / size1 : 0;
                        if (static_cast<int32_t>(base0) < static_cast<int32_t>(base1)) {
                            record.mBaseVertex = base1;
                            total0 = size0 * base1;
                        } else {
                            record.mBaseVertex = base0;
                            if (size1) total1 = size1 * base0;
                        }
                        total0 += size0 * record.mVertexCount;
                        total1 += size1 * record.mVertexCount;
                    } else {
                        record.mRef.Reset();
                    }
                }
            }
            ++g;
        } while (g < c->CountGroups());
    }
    c->CountTransforms();

    // ---- an element per group ----
    std::vector<cGeometryNodeElement> elements;
    elements.reserve(c->CountGroups());
    uint32_t runIndex = 0;
    if (c->CountGroups() != 0) {
        uint32_t g = 0;
        do {
            cGeometryGroupInfo info;
            c->GetGroupInfo(&info, g);
            const cGeometryNodeRefRecord &record = records[info.mLinkIndex];
            if (record.mRef.mPtr != nullptr && info.mIndexCount != 0 && (info.mPrimType == 0 || info.mPrimType == 2)) {
                {
                    const cGeometryNodeElement blank;
                    elements.push_back(blank);
                }
                cGeometryNodeElement &element = elements.back();
                if (info.mPrimType == 0) {
                    element.mPrimitiveType = 1;
                    element.mPrimitiveCount = static_cast<uint32_t>(static_cast<int32_t>(info.mIndexCount) / 2);
                } else {
                    element.mPrimitiveType = 3;
                    element.mPrimitiveCount = static_cast<uint32_t>(static_cast<int32_t>(info.mIndexCount) / 3);
                }
                element.mVertexCount = 0;
                element.mDrawOrder = static_cast<uint32_t>(info.mDrawOrder);
                element.mGroup = g;
                element.mFirstIndex = runIndex;
                cIVertexFormat *const format = FormatOf(record);
                element.mVertexFormat = format;
                element.mBaseVertex = record.mBaseVertex;
                element.mStride0 = StreamSizeOrZero(format, 0);
                element.mStride1 = StreamSizeOrZero(FormatOf(record), 1);
                runIndex += info.mIndexCount;
                element.mPrepared &= 0x00ff; // the byte at +0x35 cleared (already 0 in a new element)
            }
            ++g;
        } while (g < c->CountGroups());
    }

    // ---- the packed vertex streams ----
    std::vector<char> streams0;
    std::vector<char> streams1;
    uint8_t *p0 = nullptr;
    uint8_t *p1 = nullptr;
    if (runIndex != 0) {
        if (total0 != 0) streams0.resize(total0);
        if (total1 != 0) streams1.resize(total1);
        p0 = reinterpret_cast<uint8_t *>(streams0.data());
        p1 = streams1.empty() ? nullptr : reinterpret_cast<uint8_t *>(streams1.data());

        const uint32_t linkages = c->CountLinkages();
        for (uint32_t i = 0; i < linkages; ++i) {
            cGeometryNodeRefRecord &record = records[i];
            if (record.mRef.mPtr == nullptr) continue;
            cGeometryLinkageHeader header;
            c->GetLinkageHeader(&header, i);
            const uint32_t active = header.mActiveCount;
            for (uint32_t j = 0; j < active; ++j) {
                cGeometryElementHeader hdr;
                LinkedElementHeader(&hdr, c, i, j);
                cVertexElement slot;
                FormatOf(record)->FindElementAny(&slot, hdr.mIdentity, static_cast<uint8_t>(hdr.mRepetition));
                if (slot.type == kDeclarationNone) continue;
                cIVertexFormat *const format = FormatOf(record);
                const uint32_t size = static_cast<int32_t>(slot.stream) < static_cast<int32_t>(format->GetStreamCount())
                                          ? format->GetStreamSize(slot.stream)
                                          : 0;
                const uint32_t offset = FormatOf(record)->GetElementOffset(slot.stream, slot.position);
                uint8_t *const base = slot.stream == 0 ? p0 : p1;
                uint8_t *const dest = base + record.mBaseVertex * size + offset;
                switch (hdr.mBlockFormat) {
                case 0: {
                    RangeHolder<float> r;
                    LinkedFloats(&r.r, c, i, j);
                    StoreRange(r, dest, size);
                    break;
                }
                case 1: {
                    RangeHolder<cGeometryVector<2>> r;
                    LinkedVectors2(&r.r, c, i, j);
                    StoreRange(r, dest, size);
                    break;
                }
                case 2: {
                    RangeHolder<cGeometryVector<3>> r;
                    LinkedVectors3(&r.r, c, i, j);
                    StoreRange(r, dest, size);
                    break;
                }
                case 3: {
                    RangeHolder<cGeometryVector<4>> r;
                    LinkedVectors4(&r.r, c, i, j);
                    StoreRange(r, dest, size);
                    break;
                }
                case 4: {
                    RangeHolder<uint32_t> r;
                    LinkedWords(&r.r, c, i, j);
                    StoreRange(r, dest, size);
                    break;
                }
                default: break;
                }
            }
        }
    }

    // ---- each element's vertex range ----
    // Twice the indices the groups declare (the original sizes it so; only the first half is used when each group's
    // index range is as long as its declared count).
    std::vector<uint16_t> packed;
    if (runIndex != 0 && runIndex * 2 != 0) packed.resize(runIndex * 2);
    std::vector<int32_t> lowest(elements.size());
    for (size_t i = 0; i < elements.size(); ++i) {
        cGeometryNodeElement &element = elements[i];
        if (static_cast<int32_t>(element.mGroup) < 0) continue;
        int32_t low = 0x7fffffff;
        int32_t high = 0;
        RangeHolder<uint16_t> r;
        c->GetGroupVertexIndices(&r.r, element.mGroup);
        while (!r.r.mCurrent->IsEqual(r.r.mEnd)) {
            const int32_t v = r.r.mCurrent->Get();
            if (v < low) low = v;
            const int32_t v2 = r.r.mCurrent->Get();
            if (high < v2) high = v2;
            r.r.mCurrent->Next();
        }
        element.mVertexCount = static_cast<uint32_t>(high + (1 - low));
        element.mBaseVertex += static_cast<uint32_t>(low);
        lowest[i] = low;
    }

    // ---- the packed, rebased indices, optimised ----
    int32_t mode = (ElementsDisjoint(&elements) ? 1 : 0) + 1;
    if (mMode < mode) mode = mMode;
    uint16_t *out = packed.empty() ? nullptr : packed.data();
    for (size_t i = 0; i < elements.size(); ++i) {
        cGeometryNodeElement &element = elements[i];
        RangeHolder<uint16_t> r;
        c->GetGroupVertexIndices(&r.r, element.mGroup);
        if (runIndex != 0) {
            int32_t count = 0;
            const int32_t low = lowest[i];
            uint16_t *const start = out;
            if (!r.r.mCurrent->IsEqual(r.r.mBegin)) {
                cIGeometryIterator<uint16_t> *const clone = r.r.mBegin->Clone();
                if (clone != r.r.mCurrent) {
                    if (clone) clone->AddRef();
                    cIGeometryIterator<uint16_t> *const old = r.r.mCurrent;
                    r.r.mCurrent = clone;
                    if (old) old->Release();
                }
            }
            while (!r.r.mCurrent->IsEqual(r.r.mEnd)) {
                const uint16_t value = r.r.mCurrent->Get();
                if (out) {
                    ++count;
                    *out = static_cast<uint16_t>(value - static_cast<uint16_t>(low));
                }
                r.r.mCurrent->Next();
                ++out;
            }
            if (element.mDrawOrder == 0xffffffff) OptimizeElement(mode, &element, start, count, p0, p1);
        }
    }

    // ---- the groups' indices and the linkages' new elements ----
    std::vector<bool> seen(c->CountLinkages(), false);
    for (size_t i = 0; i < elements.size(); ++i) {
        cGeometryNodeElement &element = elements[i];
        const uint32_t group = element.mGroup;
        if (static_cast<int32_t>(group) < 0) continue;
        const uint16_t *const source = packed.data() + element.mFirstIndex;
        const uint32_t n = element.mPrimitiveType == 1 ? element.mPrimitiveCount * 2 : element.mPrimitiveCount * 3;
        std::vector<uint16_t> indices(n);
        for (int32_t k = 0; k < static_cast<int32_t>(n); ++k)
            indices[k] = static_cast<uint16_t>(static_cast<uint16_t>(lowest[i]) + source[k]);
        c->SetGroupVertexIndices(group, indices.data(), n);

        cGeometryGroupInfo info;
        c->GetGroupInfo(&info, group);
        const uint32_t link = info.mLinkIndex;
        if (seen[link]) continue;
        seen[link] = true;
        c->ClearLinkageAliases(link, 0);
        c->ClearLinkageAliases(link, 1);
        c->ClearLinkageAliases(link, 2);
        const cGeometryNodeRefRecord &record = records[link];
        uint32_t position = 0;
        RangeHolder<uint16_t> r;
        c->GetLinkageElements(&r.r, link);
        while (!r.r.mCurrent->IsEqual(r.r.mEnd)) {
            cGeometryElementHeader hdr;
            c->GetElementHeader(&hdr, r.r.mCurrent->Get());
            cVertexElement found;
            FormatOf(record)->FindElementAny(&found, hdr.mIdentity, static_cast<uint8_t>(hdr.mRepetition));
            if (found.type != kDeclarationNone) {
                const uint32_t added = c->AddElement(hdr.mIdentity, hdr.mRepetition, hdr.mBlockFormat, 3);
                c->SetElementData(r.r.mCurrent->Get(), 0, nullptr, 0, nullptr, 0);
                const bool second = SecondStream(hdr.mIdentity);
                const uint32_t stride = second ? element.mStride1 : element.mStride0;
                uint8_t *const base = second ? p1 : p0;
                const uint32_t offset = FormatOf(record)->GetElementOffset(found.stream, found.position);
                const uint8_t *const source2 = base + record.mBaseVertex * stride + offset;
                const uint32_t count = record.mVertexCount;
                switch (hdr.mBlockFormat) {
                case 0: SetGathered(c, added, source2, stride, count, 4); break;
                case 1: SetGathered(c, added, source2, stride, count, 8); break;
                case 2: SetGathered(c, added, source2, stride, count, 12); break;
                case 3: SetGathered(c, added, source2, stride, count, 16); break;
                case 4: SetGathered(c, added, source2, stride, count, 4); break;
                default: break;
                }
                c->SetLinkageElement(link, position, static_cast<uint16_t>(added));
            }
            r.r.mCurrent->Next();
            ++position;
        }
    }
}

} // namespace nGZSceneGraph
