// nTSSG::cBaseGeometryNode (lane 261113e). Layout and slots: src/sg/cBaseGeometryNode.h.
#include "sg/cBaseGeometryNode.h"

#include "game/vtable.h"
#include "compgeom/Frames.h"   // InverseMatrix3, TransposeMatrix
#include "gz/GraphicServices.h" // GetVertexFormatsManagerCached
#include "sg/GeometryRangeCopy.h" // AppendVector2Range
#include "sg/SGUtilities.h"     // FindLinkedElementPosition
#include "sg/cGeometryDataContainerClass.h"
#include "sg/cGeometryIterators.h"
#include "sg/cIndexedIterator.h" // LinkedVectors3
#include "sg/cLotImposterDisplay.h" // SourcedRef
#include "sg/cShape.h"           // MakeNameCell

#include <algorithm>
#include <cfloat>
#include <cstring>
#include <xmmintrin.h>

namespace nTSSG {

using nGZCompGeom::Vec3;
using nGZGraphic4::cIVertexFormat;
using nGZGraphic4::cIVertexFormatsManager;
using nGZGraphic4::cVertexElement;
using nGZSceneGraph::cGeometryNodeCell;
using nGZSceneGraph::cGeometryNodeCopiedRef;
using nGZSceneGraph::cGeometryNodeElement;
using nGZSceneGraph::cGeometryNodeRefRecord;
using nGZSceneGraph::cGeometryRange;
using nGZSceneGraph::cGeometryVector;
using nGZSceneGraph::cIGeometryDataContainer;

static_assert(offsetof(cBaseGeometryNode, mBoundsByName) == 0x12c, "cBaseGeometryNode bounds by name");
static_assert(sizeof(cBaseGeometryNode) == cBaseGeometryNode::kSize, "cBaseGeometryNode size");
static_assert(offsetof(LotGeometryVectors, mNormals) == 0x0c && offsetof(LotGeometryVectors, mTexCoords) == 0x18 &&
                  offsetof(LotGeometryVectors, mColours) == 0x48 && offsetof(LotGeometryVectors, mFlags) == 0x60,
              "LotGeometryVectors layout");

namespace {

// minss / maxss a, b: a when it compares below (above) b, else b, so a NaN corner coordinate becomes the running value
// (and a NaN box comes out zeroed). The intrinsics keep the operand order: MSVC may swap a plain ternary's.
inline float MinSS(float a, float b) { return _mm_cvtss_f32(_mm_min_ss(_mm_set_ss(a), _mm_set_ss(b))); }
inline float MaxSS(float a, float b) { return _mm_cvtss_f32(_mm_max_ss(_mm_set_ss(a), _mm_set_ss(b))); }

} // namespace

namespace {

constexpr uint32_t kPosition = 0x5b830781;
constexpr uint32_t kNormal = 0x3b83078b;
constexpr uint32_t kTexCoord = 0xbb8307ab;
constexpr uint32_t kColour = 0xdb830795;

cIVertexFormatsManager *Formats() { return static_cast<cIVertexFormatsManager *>(nGZGraphic4::GetVertexFormatsManagerCached()); }

// Bytes per vertex of the format's stream 0, 0 when it has no stream (the count compared signed).
uint32_t StreamStride(cIVertexFormat *format)
{
    return static_cast<int32_t>(format->GetStreamCount()) > 0 ? format->GetStreamSize(0) : 0;
}

constexpr BoundBox kEmptyBox{{FLT_MAX, FLT_MAX, FLT_MAX}, {-FLT_MAX, -FLT_MAX, -FLT_MAX}};

// A box with min > max on an axis (ordered comparisons: a NaN never counts) becomes all +0.
void ZeroIfInverted(BoundBox &box)
{
    if (box.min.x > box.max.x || box.min.y > box.max.y || box.min.z > box.max.z) box = BoundBox{};
}

// A filled range of counted iterators, released end, begin, cursor (each when not null).
template <class T> struct HeldRange {
    cGeometryRange<T> r{};
    HeldRange() = default;
    HeldRange(const HeldRange &) = delete;
    HeldRange &operator=(const HeldRange &) = delete;
    ~HeldRange()
    {
        if (r.mEnd) r.mEnd->Release();
        if (r.mBegin) r.mBegin->Release();
        if (r.mCurrent) r.mCurrent->Release();
    }
};

// The span `n` 12-byte vectors into the buffers (n may pass the eighth: the original's arithmetic, unchecked).
const SkirtVectorSpan *Span(const LotGeometryBuffers *buffers, uint32_t n)
{
    return reinterpret_cast<const SkirtVectorSpan *>(reinterpret_cast<const uint8_t *>(buffers) + n * sizeof(SkirtVectorSpan));
}

template <size_t N> void CopyStrided(uint32_t stride, const SkirtVectorSpan *span, uint8_t *dest)
{
    for (const uint8_t *p = static_cast<const uint8_t *>(span->mBegin); p != span->mEnd; p += N) {
        std::memcpy(dest, p, N);
        dest += stride;
    }
}

} // namespace

void __cdecl LotGeometryVertexFormat(const uint32_t *flags, cIVertexFormat **out)
{
    if (*out) return;
    Formats()->BeginFormat();
    Formats()->AddElement(0, 2, kPosition, 0);
    if (*flags & 1) Formats()->AddElement(0, 2, kNormal, 0);
    for (uint32_t bit = 1; bit <= 4; ++bit)
        if ((*flags >> bit) & 1) Formats()->AddElement(0, 1, kTexCoord, static_cast<uint8_t>(bit - 1));
    for (uint32_t bit = 5; bit <= 6; ++bit)
        if ((*flags >> bit) & 1) Formats()->AddElement(0, 5, kColour, static_cast<uint8_t>(bit - 5));
    Formats()->EndFormat(out);
}

__declspec(noinline) void __cdecl AppendIndexRange(nGZSceneGraph::cGeometryRange<uint16_t> *range, std::vector<uint16_t> *out)
{
    reinterpret_cast<SourcedRef *>(range)->Sync();
    while (!range->mCurrent->IsEqual(range->mEnd)) {
        const uint16_t index = range->mCurrent->Get();
        out->push_back(index);
        range->mCurrent->Next();
    }
}

__declspec(noinline) void __cdecl AppendWordRange(nGZSceneGraph::cGeometryRange<uint32_t> *range, std::vector<uint32_t> *out)
{
    reinterpret_cast<SourcedRef *>(range)->Sync();
    while (!range->mCurrent->IsEqual(range->mEnd)) {
        const uint32_t word = range->mCurrent->Get();
        out->push_back(word);
        range->mCurrent->Next();
    }
}

LotGeometryVectors::LotGeometryVectors() { Raw()->Clear(); }

__declspec(noinline) void __cdecl FillLotGeometryBuffers(cIGeometryDataContainer *container, const float *matrix,
                                                         std::vector<LotGeometryVectors> *out)
{
    const float rotation[9] = {matrix[0], matrix[1], matrix[2], matrix[4], matrix[5],
                               matrix[6], matrix[8], matrix[9], matrix[10]};
    SkirtMatrix4 positions;
    std::memcpy(positions.m, matrix, sizeof positions.m);
    float inverse[9], transposed[9];
    SkirtMatrix3 normals;
    std::memcpy(normals.m, nGZCompGeom::TransposeMatrix(transposed, nGZCompGeom::InverseMatrix3(inverse, rotation)),
                sizeof normals.m);

    out->clear();
    out->resize(container->CountLinkages());
    for (uint32_t link = 0; link < container->CountLinkages(); ++link) {
        LotGeometryVectors &record = (*out)[link];
        uint32_t position = nGZSceneGraph::FindLinkedElementPosition(container, link, kPosition, 0, 2);
        if (position != 0xffffffff) {
            HeldRange<cGeometryVector<3>> range;
            nGZSceneGraph::LinkedVectors3(&range.r, container, link, position);
            AppendTransformedRange(*reinterpret_cast<const SkirtRangeArg *>(&range.r), &record.mPositions, kPosition,
                                   &positions, &normals);
        }
        position = nGZSceneGraph::FindLinkedElementPosition(container, link, kNormal, 0, 2);
        if (position != 0xffffffff) {
            HeldRange<cGeometryVector<3>> range;
            nGZSceneGraph::LinkedVectors3(&range.r, container, link, position);
            AppendTransformedRange(*reinterpret_cast<const SkirtRangeArg *>(&range.r), &record.mNormals, kNormal,
                                   &positions, &normals);
            record.mFlags.set(0, !record.mNormals.empty());
        }
        for (uint32_t bit = 1; bit <= 4; ++bit) {
            position = nGZSceneGraph::FindLinkedElementPosition(container, link, kTexCoord, bit - 1, 1);
            if (position == 0xffffffff) continue;
            HeldRange<cGeometryVector<2>> range;
            nGZSceneGraph::LinkedVectors2(&range.r, container, link, position);
            std::vector<cGeometryVector<2>> &coords = record.mTexCoords[bit - 1];
            AppendVector2Range(&range.r, &coords);
            record.mFlags.set(bit, !coords.empty());
        }
        for (uint32_t bit = 5; bit <= 6; ++bit) {
            position = nGZSceneGraph::FindLinkedElementPosition(container, link, kColour, bit - 5, 4);
            if (position == 0xffffffff) continue;
            HeldRange<uint32_t> range;
            nGZSceneGraph::LinkedWords(&range.r, container, link, position);
            std::vector<uint32_t> &colours = record.mColours[bit - 5];
            AppendWordRange(&range.r, &colours);
            record.mFlags.set(bit, !colours.empty());
        }
    }
}

void __cdecl CopyWords4(uint32_t stride, const SkirtVectorSpan *span, uint8_t *dest) { CopyStrided<4>(stride, span, dest); }
void __cdecl CopyWords8(uint32_t stride, const SkirtVectorSpan *span, uint8_t *dest) { CopyStrided<8>(stride, span, dest); }
void __cdecl CopyWords12(uint32_t stride, const SkirtVectorSpan *span, uint8_t *dest) { CopyStrided<12>(stride, span, dest); }

void cBaseGeometryNode::AddElement(const char *name, uint32_t index, cIVertexFormat *format, uint32_t firstVertex,
                                   uint32_t firstIndex, uint32_t vertexCount, uint32_t indexCount, const BoundBox *bounds)
{
    cGeometryNodeElement element;
    element.mVertexCount = vertexCount;
    element.mPrimitiveCount = indexCount / 3;
    element.mDrawOrder = 0xffffffff;
    element.SetVertexFormat(format); // not counted
    {
        ServiceCell cell;
        nGZSceneGraph::MakeNameCell(&cell, name);
        element.mName.mCell.Assign(&cell.mValue);
        cell.Close();
    }
    element.mGroup = index;
    element.mPrimitiveType = 3;
    element.mFirstIndex = firstIndex;
    element.mBaseVertex = firstVertex;
    element.mStateBlockBaseVertex = firstVertex;
    element.mStride0 = StreamStride(format);
    std::memcpy(&element.mBox, bounds, sizeof(BoundBox));
    mElements.push_back(element);

    const cGeometryNodeRefRecord record{cGeometryNodeCopiedRef<cIGZUnknown>(format), vertexCount, firstVertex, firstVertex};
    mRecords.push_back(record);
}

BoundBox *cBaseGeometryNode::ComputeBounds(BoundBox *out)
{
    *out = kEmptyBox;
    for (const cGeometryNodeElement &e : mElements) out->Grow(e.mBox);
    ZeroIfInverted(*out);
    return out;
}

void cBaseGeometryNode::AddGroup(const char *name, uint32_t *count, uint32_t *vertexTotal, uint32_t *indexTotal,
                                 uint32_t vertexCount, uint32_t indexCount, cIVertexFormat *format, const BoundBox *bounds)
{
    cGeometryNodeCell nameCell;
    nGZSceneGraph::MakeNameCell(&nameCell.mCell, name);
    {
        cGeometryNodeCell pair; // the inserted pair's key, copied once more into the node
        pair.mCell.ConstructCopy(&nameCell.mCell);
        mSubsets.emplace(nGZSceneGraph::CellCopy{&pair.mCell}, *count);
    }

    const uint32_t stride = StreamStride(format);
    uint32_t total = *vertexTotal;
    if (stride != 0 && static_cast<int32_t>(total) % static_cast<int32_t>(stride) != 0)
        total = (static_cast<uint32_t>(static_cast<int32_t>(total) / static_cast<int32_t>(stride)) + 1) * stride;
    *vertexTotal = total;
    // ORIGINAL-BUG: a format without a stream (stride 0) divides by zero here.
    AddElement(name, *count, format, total / stride, *indexTotal, vertexCount, indexCount, bounds);
    *vertexTotal += stride * vertexCount;
    *indexTotal += indexCount;
    ++*count;
}

void cBaseGeometryNode::CopyElement(uint8_t *dest, cIVertexFormat *format, uint32_t usage, uint32_t index,
                                    LotGeometryBuffers *buffers)
{
    cVertexElement e;
    // The cast is safe: FindElementAny (0x16d440) reads only the low byte of the index (`mov bl` at 0x16d453).
    format->FindElementAny(&e, usage, static_cast<uint8_t>(index));
    const uint32_t stride = format->GetStreamSize(0);
    uint8_t *const at = dest + format->GetElementOffset(0, e.position);
    switch (e.type) {
    case 1: CopyWords8(stride, Span(buffers, 2 + (index & 0xff)), at); break;
    case 2: CopyWords12(stride, Span(buffers, e.usage == kPosition ? 0 : 1), at); break;
    case 4: CopyWords4(stride, Span(buffers, 6 + (index & 0xff)), at); break;
    default: break;
    }
}

BoundBox *cBaseGeometryNode::GroupBounds(BoundBox *out, const char *name, cIGeometryDataContainer *container,
                                         const float *matrix, uint32_t link, uint32_t group)
{
    const std::string key(name);
    BoundBox box;
    const auto cached = mBoundsByName.find(key);
    if (cached != mBoundsByName.end()) {
        box = cached->second;
    } else {
        box = kEmptyBox;
        HeldRange<uint16_t> indices;
        container->GetGroupVertexIndices(&indices.r, group);
        const uint32_t position = nGZSceneGraph::FindLinkedElementPosition(container, link, kPosition, 0, 2);
        if (position != 0xffffffff) {
            HeldRange<cGeometryVector<3>> vectors;
            nGZSceneGraph::LinkedVectors3(&vectors.r, container, link, position);
            while (!indices.r.mCurrent->IsEqual(indices.r.mEnd)) {
                const uint16_t i = indices.r.mCurrent->Get();
                const cGeometryVector<3> v = vectors.r.mCurrent->At(i);
                // A zero offset added (so a -0 coordinate counts as +0).
                const Vec3 p{v.v[0] + 0.0f, v.v[1] + 0.0f, v.v[2] + 0.0f};
                box.Extend(p);
                indices.r.mCurrent->Next();
            }
        }
        ZeroIfInverted(box);
        mBoundsByName[key] = box;
    }

    // The eight corners through the matrix (rows x, y, z, then w; each divided by w), min / max'd.
    Vec3 lo{FLT_MAX, FLT_MAX, FLT_MAX};
    Vec3 hi{-FLT_MAX, -FLT_MAX, -FLT_MAX};
    const float *const m = matrix;
    for (uint32_t i = 0; i < 8; ++i) {
        Vec3 c;
        box.Corner(&c, i);
        const float inv = 1.0f / (((c.x * m[12] + c.y * m[13]) + c.z * m[14]) + m[15]);
        const float x = (((c.x * m[0] + c.y * m[1]) + c.z * m[2]) + m[3]) * inv;
        const float y = (((c.x * m[4] + c.y * m[5]) + c.z * m[6]) + m[7]) * inv;
        const float z = (((c.x * m[8] + c.y * m[9]) + c.z * m[10]) + m[11]) * inv;
        lo.x = MinSS(lo.x, x);
        lo.y = MinSS(lo.y, y);
        lo.z = MinSS(lo.z, z);
        hi.x = MaxSS(hi.x, x);
        hi.y = MaxSS(hi.y, y);
        hi.z = MaxSS(hi.z, z);
    }
    *out = kEmptyBox;
    out->Extend(lo);
    out->Extend(hi);
    ZeroIfInverted(*out);
    return out;
}

// ---- the hooks' entry points ----
cBaseGeometryNode *__fastcall cBaseGeometryNodeAdapters::DeletingDestruct(Self *self, void *, uint32_t flags)
{
    self->cBaseGeometryNode::~cBaseGeometryNode();
    if (flags & 1) ::operator delete(self, cBaseGeometryNode::kSize);
    return self;
}
void __fastcall cBaseGeometryNodeAdapters::AddElement(Self *self, void *, const char *name, uint32_t index,
                                                      cIVertexFormat *format, uint32_t firstVertex, uint32_t firstIndex,
                                                      uint32_t vertexCount, uint32_t indexCount, const BoundBox *bounds)
{
    self->cBaseGeometryNode::AddElement(name, index, format, firstVertex, firstIndex, vertexCount, indexCount, bounds);
}
BoundBox *__fastcall cBaseGeometryNodeAdapters::ComputeBounds(Self *self, void *, BoundBox *out)
{
    return self->cBaseGeometryNode::ComputeBounds(out);
}
void __fastcall cBaseGeometryNodeAdapters::AddGroup(Self *self, void *, const char *name, uint32_t *count,
                                                    uint32_t *vertexTotal, uint32_t *indexTotal, uint32_t vertexCount,
                                                    uint32_t indexCount, cIVertexFormat *format, const BoundBox *bounds)
{
    self->cBaseGeometryNode::AddGroup(name, count, vertexTotal, indexTotal, vertexCount, indexCount, format, bounds);
}
void __fastcall cBaseGeometryNodeAdapters::CopyElement(Self *self, void *, uint8_t *dest, cIVertexFormat *format,
                                                       uint32_t usage, uint32_t index, LotGeometryBuffers *buffers)
{
    self->cBaseGeometryNode::CopyElement(dest, format, usage, index, buffers);
}
BoundBox *__fastcall cBaseGeometryNodeAdapters::GroupBounds(Self *self, void *, BoundBox *out, const char *name,
                                                            cIGeometryDataContainer *container, const float *matrix,
                                                            uint32_t link, uint32_t group)
{
    return self->cBaseGeometryNode::GroupBounds(out, name, container, matrix, link, group);
}

} // namespace nTSSG
