// nGZSceneGraph::cAlphaSortBuilder (lane 261127p, scenegraph SG-ALPHA). See sg/cAlphaSortBuilder.h.
//
// The library code the original instantiates for this class (no entries, ours is the toolchain's): the name table's
// tree erase 0xa91360, insert 0xa91430 and operator[] 0xa916b0; the pair tables' line insert 0xa91090; the triangle
// vector's reallocation 0xa913b0 and push_back growth 0xa91220. 0xa845c0 is shared with the other builders.
#include "sg/cAlphaSortBuilder.h"

#include "ifaces/cIGZPersistReader.h"
#include "ifaces/cIGZPersistWriter.h"
#include "sg/GeometrySelection.h"
#include "sg/SGLocalString.h"
#include "sg/SGUtilities.h"
#include "sg/cGeometryDataContainerClass.h"
#include "sg/cLotImposterDisplay.h" // nTSSG::SourcedRef
#include "sg/cObjectGraphNodeImpl.h" // NewTypeName

#include <climits>
#include <cstddef>
#include <set>
#include <vector>

namespace nGZSceneGraph {

static_assert(sizeof(cAlphaSortBuilder) == 0x30, "cAlphaSortBuilder size (the factory allocates 0x30)");
static_assert(offsetof(cAlphaSortBuilder, mValues) == 0x14, "cAlphaSortBuilder name table");
static_assert(sizeof(cAlphaSortBuilder::Triangle) == 36, "triangle record");
static_assert(sizeof(cAlphaSortBuilder::PairMatrix) == 0x20, "pair table");

namespace {

using Container = cIGeometryDataContainer;
using PairMatrix = cAlphaSortBuilder::PairMatrix;
using IndexRange = cGeometryRange<uint16_t>;
using VectorRange = cGeometryRange<cGeometryVector<3>>;

constexpr uint32_t kPosition = 0x5b830781; // the position element's identity
constexpr uint32_t kTriangleList = 2;      // the groups Build sorts

// A range a container slot filled, released (end, begin, cursor) when it goes, as the original does inline.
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

// The range's cursor put back on its begin (0x2b1fb0, which SortGroup calls; Dependencies has it inline).
template <class T> void Rewind(cGeometryRange<T> *range) { reinterpret_cast<nTSSG::SourcedRef *>(range)->Sync(); }

// GridMatrix<int32_t>::Set as the original has it inline: nothing when either index is outside the table's accepted
// ranges; a new value counts, an old one is overwritten.
void SetPair(PairMatrix *matrix, int32_t line, int32_t entry, int32_t value)
{
    if (line < matrix->mLineMin || entry < matrix->mEntryMin || line > matrix->mLineMax || entry > matrix->mEntryMax)
        return;
    auto lineIt = matrix->mLines.find(line);
    if (lineIt == matrix->mLines.end())
        lineIt = matrix->mLines.emplace(line, legacygrid::MatrixLine<int32_t>(line)).first;
    auto &entries = lineIt->second.mEntries;
    const auto entryIt = entries.find(entry);
    if (entryIt != entries.end()) {
        entryIt->second.mValue = value;
        return;
    }
    entries.emplace(entry, legacygrid::MatrixEntry<int32_t>(entry, value));
    ++matrix->mCount;
}

// The lines first .. first+count-1 removed (the count lowered by each one's entries); SortGroup has it inline with a
// count of 1. The end wraps as a 32-bit word and the compare is signed, as the original's.
void EraseRows(PairMatrix *matrix, int32_t first, int32_t count)
{
    const int32_t end = static_cast<int32_t>(static_cast<uint32_t>(first) + static_cast<uint32_t>(count));
    for (int32_t row = first; row < end; ++row) {
        const auto it = matrix->mLines.find(row);
        if (it == matrix->mLines.end()) continue;
        matrix->mCount -= static_cast<uint32_t>(it->second.mEntries.size());
        matrix->mLines.erase(it);
    }
}

// A triangle taken out of the sort: its column, then its line, from each table.
void RemoveTriangle(PairMatrix *first, PairMatrix *relation, int32_t triangle)
{
    cAlphaSortBuilder::EraseColumns(first, nullptr, triangle, 1);
    EraseRows(first, triangle, 1);
    cAlphaSortBuilder::EraseColumns(relation, nullptr, triangle, 1);
    EraseRows(relation, triangle, 1);
}

uint32_t LineSize(const PairMatrix *matrix, int32_t line)
{
    const auto it = matrix->mLines.find(line);
    return it == matrix->mLines.end() ? 0 : static_cast<uint32_t>(it->second.mEntries.size());
}

bool HasPair(const PairMatrix *matrix, int32_t line, int32_t entry)
{
    const auto it = matrix->mLines.find(line);
    return it != matrix->mLines.end() && it->second.mEntries.count(entry) != 0;
}

// The vertex numbers of triangle `t` (its three indices through the alias list), as Dependencies reads them for the
// outer triangle: index 3t, then 3t+2, then 3t+1, each through the alias list as soon as it is read.
void OuterIds(IndexRange *indices, IndexRange *aliases, uint32_t t, uint32_t *ids)
{
    ids[0] = aliases->mCurrent->At(indices->mCurrent->At(static_cast<int32_t>(3 * t)));
    ids[2] = aliases->mCurrent->At(indices->mCurrent->At(static_cast<int32_t>(3 * t + 2)));
    ids[1] = aliases->mCurrent->At(indices->mCurrent->At(static_cast<int32_t>(3 * t + 1)));
}

// The same for the inner triangle, in the original's other order: index 3t, index 3t+2 and its alias, index 3t+1 and
// its alias, then the first index's alias.
void InnerIds(IndexRange *indices, IndexRange *aliases, uint32_t t, uint32_t *ids)
{
    const uint16_t i0 = indices->mCurrent->At(static_cast<int32_t>(3 * t));
    const uint16_t i2 = indices->mCurrent->At(static_cast<int32_t>(3 * t + 2));
    ids[2] = aliases->mCurrent->At(i2);
    const uint16_t i1 = indices->mCurrent->At(static_cast<int32_t>(3 * t + 1));
    ids[1] = aliases->mCurrent->At(i1);
    ids[0] = aliases->mCurrent->At(i0);
}

} // namespace

// 0xa92550: new 0x30, the constructor, the cIGeometryBuilder face.
cIGZUnknown *__cdecl cAlphaSortBuilder::Create()
{
    cAlphaSortBuilder *const builder = new cAlphaSortBuilder;
    cIGeometryBuilder *const face = static_cast<cIAlphaSortBuilder *>(builder);
    return face;
}

// 0xa914f0: cGeometryBuilder's part, then an empty name table.
cAlphaSortBuilder::cAlphaSortBuilder() = default;

// 0xa91640: the name table freed, then cGeometryBuilder's part (0xa44bd0).
cAlphaSortBuilder::~cAlphaSortBuilder() = default;

// 0xa92630 (the persist face; the cIGeometryBuilder face's vtordisp thunk 0xa92618): a null out answers false;
// kIid gives the cIAlphaSortBuilder face, counted; the rest is cGeometryBuilder's (0xa45310).
bool cAlphaSortBuilder::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid != cIAlphaSortBuilder::kIid) return cGeometryBuilder::QueryInterface(iid, out);
    *out = static_cast<cIAlphaSortBuilder *>(this);
    static_cast<cIGeometryBuilder *>(this)->AddRef();
    return true;
}

// 0xa92680: its record (slot 26), cGeometryBuilder's Read, the entry count (slot 10), then each entry's name (a cIGZString
// through slot 22) and word (slot 9, signed), added to the table or replacing the word there. The table is not emptied
// first. The original passes the name through a std::string made from the string's text (0x2574c0); ours keys the
// table the same way.
void cAlphaSortBuilder::Read(ifaces::cIGZPersistReader *reader)
{
    cPersistTypeInfo info;
    reader->ReadTypeInfo(&info);
    cGeometryBuilder::Read(reader);
    const int32_t count = static_cast<int32_t>(reader->GetUint32());
    for (int32_t i = 0; i < count; ++i) {
        nTSSG::SGLocalString name;
        reader->GetGZStr(&name.value);
        const int32_t value = reader->GetSint32();
        mValues[std::string(name.Text())] = static_cast<uint32_t>(value);
    }
    if (info.mName) info.mName->Release();
}

// 0xa93bb0 (hidden out): {"cAlphaSortBuilder" (a new counted cRZString), the class id, version 1}.
cPersistTypeInfo cAlphaSortBuilder::GetTypeInfo()
{
    cPersistTypeInfo info;
    info.mName = NewTypeName("cAlphaSortBuilder");
    info.mTypeId = kClassId;
    info.mVersion = kVersion;
    return info;
}

// 0xa93c40 (ret 4): its record (0xa93bb0 directly) through slot 28, its name released, cGeometryBuilder's Write
// (0xa45790), the entry count (slot 10), then each entry in the table's order: its name's text (slot 23) and its word
// (slot 9).
void cAlphaSortBuilder::Write(ifaces::cIGZPersistWriter *writer)
{
    cPersistTypeInfo info = cAlphaSortBuilder::GetTypeInfo();
    writer->WriteTypeInfo(&info);
    if (info.mName) info.mName->Release();
    cGeometryBuilder::Write(writer);
    writer->SetUint32(static_cast<uint32_t>(mValues.size()));
    for (const auto &entry : mValues) {
        writer->WriteRZCharStr(entry.first.c_str());
        writer->SetSint32(static_cast<int32_t>(entry.second));
    }
}

// 0xa918e8.
const char *cAlphaSortBuilder::GetName() { return "AlphaSortBuilder"; }

// 0xa91860 (behind the vtordisp thunk 0xa91850).
void cAlphaSortBuilder::SetValue(const char *name, uint32_t value) { mValues[std::string(name)] = value; }

// 0xa925e0.
bool __cdecl cAlphaSortBuilder::IsSharedVertex(uint16_t id, const uint32_t *three)
{
    return id == three[0] || id == three[1] || id == three[2];
}

// 0xa93980: the plane through `plane`'s corners v0, v1, v2 (normal (v0 - v2) x (v1 - v2), single precision in the
// original's order), then each corner of `points` not shared with `plane` measured against it. A distance of exactly
// 0 (or NaN) counts for neither side.
cAlphaSortBuilder::Side __stdcall cAlphaSortBuilder::Classify(const Triangle *points, const Triangle *plane,
                                                              const uint32_t *pointIds, const uint32_t *planeIds)
{
    const float *const v0 = plane->v[0].v;
    const float *const v1 = plane->v[1].v;
    const float *const v2 = plane->v[2].v;
    const float ax = v0[0] - v2[0], ay = v0[1] - v2[1], az = v0[2] - v2[2];
    const float bx = v1[0] - v2[0], by = v1[1] - v2[1], bz = v1[2] - v2[2];
    const float nx = bz * ay - az * by;
    const float ny = az * bx - ax * bz;
    const float nz = ax * by - bx * ay;
    const float d = -((ny * v2[1] + nx * v2[0]) + nz * v2[2]);
    int32_t behind = 0;
    int32_t inFront = 0;
    for (int32_t k = 0; k < 3; ++k) {
        if (IsSharedVertex(static_cast<uint16_t>(pointIds[k]), planeIds)) continue;
        const float *const p = points->v[k].v;
        const float distance = ((p[1] * ny + p[0] * nx) + p[2] * nz) + d;
        if (0.0f > distance)
            ++behind;
        else if (distance > 0.0f)
            ++inFront;
    }
    if (behind != 0) return inFront != 0 ? kStraddles : kBehind;
    return inFront != 0 ? kInFront : kOnPlane;
}

// 0xa93b40: nothing when both answers are the same kind of "one side" (both behind, both in front, `a` on the plane)
// or `b` is on the plane; otherwise by `a`: behind gives 1 against in front or straddling; straddling gives 1 against
// in front, 2 against behind, 3 against straddling; in front gives 2 against behind or straddling. Anything else 0.
int32_t __stdcall cAlphaSortBuilder::Combine(int32_t a, int32_t b)
{
    const bool same = a == kBehind ? b == kBehind : a == kInFront ? b == kInFront : a == kOnPlane;
    if (same || b == kOnPlane) return 0;
    switch (a) {
    case kBehind: return b == kInFront || b == kStraddles ? 1 : 0;
    case kStraddles:
        if (b == kInFront) return 1;
        if (b == kBehind) return 2;
        return b == kStraddles ? 3 : 0;
    case kInFront: return b == kBehind || b == kStraddles ? 2 : 0;
    default: return 0;
    }
}

// 0xa92a30: each line in order: its entries first .. first+count-1 erased (the end wraps as a 32-bit word, the compare
// is signed), then, once past it, the line erased if it has no entries left.
bool __fastcall cAlphaSortBuilder::EraseColumns(PairMatrix *matrix, void *, int32_t first, int32_t count)
{
    const int32_t end = static_cast<int32_t>(static_cast<uint32_t>(first) + static_cast<uint32_t>(count));
    for (auto line = matrix->mLines.begin(); line != matrix->mLines.end();) {
        auto &entries = line->second.mEntries;
        for (int32_t column = first; column < end; ++column) {
            const auto it = entries.find(column);
            if (it == entries.end()) continue;
            entries.erase(it);
            --matrix->mCount;
        }
        const auto current = line++;
        if (current->second.mEntries.empty()) matrix->mLines.erase(current);
    }
    return true;
}

// 0xa91900. The triangles first: one per three indices while the cursor has not reached the end (checked once per
// triangle), each corner's index through the alias list into the positions. The original reads each corner's
// position three times (the vector slot 9 per component) and takes the components from different reads: corners 0
// and 2 x from the third, y from the second, z from the first; corner 1 x, y, z from the first, second, third. Then
// every pair i < j (ORIGINAL-BUG: the outer bound is the triangle count minus 1, unsigned, so a group whose indices
// give no triangle reads past an empty vector) is classified both ways, with each triangle's vertex numbers (its
// indices through the alias list again) to skip shared corners.
void __fastcall cAlphaSortBuilder::Dependencies(void *, void *, const cGeometryGroupInfo *info, VectorRange *positions,
                                                IndexRange *indices, IndexRange *aliases, PairMatrix *first,
                                                PairMatrix *relation)
{
    std::vector<Triangle> triangles;
    const uint32_t expected = info->mIndexCount / 3;
    if (expected != 0) triangles.reserve(expected);

    Rewind(indices);
    while (!indices->mCurrent->IsEqual(indices->mEnd)) {
        Triangle triangle;
        for (int32_t corner = 0; corner < 3; ++corner) {
            const uint16_t index = indices->mCurrent->Get();
            indices->mCurrent->Next();
            const uint16_t alias = aliases->mCurrent->At(index);
            const cGeometryVector<3> read1 = positions->mCurrent->At(alias);
            const cGeometryVector<3> read2 = positions->mCurrent->At(alias);
            const cGeometryVector<3> read3 = positions->mCurrent->At(alias);
            float *const out = triangle.v[corner].v;
            if (corner == 1) {
                out[0] = read1.v[0];
                out[1] = read2.v[1];
                out[2] = read3.v[2];
            } else {
                out[0] = read3.v[0];
                out[1] = read2.v[1];
                out[2] = read1.v[2];
            }
        }
        triangles.push_back(triangle);
    }
    Rewind(indices);

    const uint32_t count = static_cast<uint32_t>(triangles.size());
    for (uint32_t i = 0; i < count - 1; ++i) {
        uint32_t idsI[3];
        OuterIds(indices, aliases, i, idsI);
        for (uint32_t j = i + 1; j < count; ++j) {
            uint32_t idsJ[3];
            InnerIds(indices, aliases, j, idsJ);
            const int32_t ij = Classify(&triangles[i], &triangles[j], idsI, idsJ);
            const int32_t ji = Classify(&triangles[j], &triangles[i], idsJ, idsI);
            const int32_t forward = Combine(ij, ji);
            const int32_t backward = Combine(ji, ij);
            if (forward == 0) continue;
            if (forward == 2) {
                SetPair(first, static_cast<int32_t>(i), static_cast<int32_t>(j), 2);
                SetPair(relation, static_cast<int32_t>(j), static_cast<int32_t>(i), backward);
            } else if (backward == 2) {
                SetPair(first, static_cast<int32_t>(j), static_cast<int32_t>(i), 2);
                SetPair(relation, static_cast<int32_t>(i), static_cast<int32_t>(j), forward);
            }
        }
    }
}

// 0xa92b20. Every triangle 0 .. count-1 starts in the remaining set. Each round: the remaining triangle(s) with the
// fewest entries left in their `first` line (a first one with fewer starts the candidates again; another with as
// many, when that is not 0, joins them). One candidate: it is taken. Several: they are all taken, each time the one
// with the fewest `first` entries naming another candidate (the first in order on a tie). A taken triangle leaves the
// remaining set and both tables (its column, then its line). Then the triangles' indices, rewound, in the order taken,
// go back to the group through slot 22 with `value`.
void __stdcall cAlphaSortBuilder::SortGroup(Container *container, const cGeometryGroupInfo *info, IndexRange *indices,
                                           PairMatrix *first, PairMatrix *relation, uint32_t value)
{
    const int32_t count = static_cast<int32_t>(info->mIndexCount / 3);
    std::set<uint32_t> remaining;
    for (int32_t i = 0; i < count; ++i) remaining.insert(static_cast<uint32_t>(i));

    std::vector<uint32_t> order;
    while (!remaining.empty()) {
        std::set<uint32_t> candidates;
        uint32_t best = UINT_MAX;
        uint32_t bestCount = UINT_MAX;
        for (const uint32_t r : remaining) {
            const uint32_t entries = LineSize(first, static_cast<int32_t>(r));
            if (entries < bestCount) {
                bestCount = entries;
                best = r;
                candidates.clear();
                candidates.insert(r);
            } else if (entries == bestCount && entries != 0) {
                candidates.insert(r);
            }
        }
        if (candidates.size() <= 1) {
            remaining.erase(best);
            RemoveTriangle(first, relation, static_cast<int32_t>(best));
            order.push_back(best);
            continue;
        }
        while (!candidates.empty()) {
            uint32_t fewest = UINT_MAX;
            uint32_t pick = UINT_MAX;
            for (const uint32_t c : candidates) {
                uint32_t named = 0;
                for (const uint32_t d : candidates)
                    if (d != c && HasPair(first, static_cast<int32_t>(c), static_cast<int32_t>(d))) ++named;
                if (named < fewest) {
                    fewest = named;
                    pick = c;
                }
            }
            remaining.erase(pick);
            RemoveTriangle(first, relation, static_cast<int32_t>(pick));
            order.push_back(pick);
            candidates.erase(pick);
        }
    }

    std::vector<uint16_t> sorted;
    if (!order.empty()) sorted.reserve(3 * order.size());
    Rewind(indices);
    for (const uint32_t t : order) {
        sorted.push_back(indices->mCurrent->At(static_cast<int32_t>(3 * t)));
        sorted.push_back(indices->mCurrent->At(static_cast<int32_t>(3 * t + 1)));
        sorted.push_back(indices->mCurrent->At(static_cast<int32_t>(3 * t + 2)));
    }
    container->SetGroupVertexIndicesAndDrawOrder(info->mIndex, sorted.empty() ? nullptr : sorted.data(),
                                            static_cast<uint32_t>(sorted.size()), static_cast<int32_t>(value));
}

// 0xa935d0 (behind the vtordisp thunk 0xa925fd). For each table entry in order: the container's triangle-list groups
// with that name (any link index), and for each (the selection's size asked again each time): its indices (slot 46),
// its linkage's alias list (slot 42, the first) and the position element's place in the linkage (0xaedfa0, any
// repetition, block format 2). Where the linkage has positions, the two pair tables are built (Dependencies) and the
// group sorted with the entry's word (SortGroup). ORIGINAL-BUG: the positions are asked for (slot 35) with the
// element's place in the linkage's list, where slot 35 takes the container's element number; the two agree only when
// the linkage lists the container's elements from 0 in order (one linkage), otherwise another element is read.
void cAlphaSortBuilder::Build(Container *container)
{
    for (const auto &entry : mValues) {
        GeometrySelection groups(container, GeometrySelection::kAny, entry.first.c_str(), kTriangleList);
        for (uint32_t i = 0; i < groups.mIndices.size(); ++i) {
            cGeometryGroupInfo info;
            groups.GroupInfo(&info, i);
            RangeHolder<uint16_t> indices;
            container->GetGroupVertexIndices(&indices.r, info.mIndex);
            RangeHolder<uint16_t> aliases;
            container->GetLinkageAliases(&aliases.r, info.mLinkIndex, 0);
            const uint32_t position = FindLinkedElementPosition(container, info.mLinkIndex, kPosition, 0, 2);
            if (position == UINT32_MAX) continue;
            RangeHolder<cGeometryVector<3>> positions;
            container->GetElementVectors3(&positions.r, position);
            PairMatrix first;
            PairMatrix relation;
            Dependencies(this, nullptr, &info, &positions.r, &indices.r, &aliases.r, &first, &relation);
            SortGroup(container, &info, &indices.r, &first, &relation, entry.second);
        }
        if (groups.mContainer) groups.mContainer->Release();
    }
}

} // namespace nGZSceneGraph
