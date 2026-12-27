// Differential tests for row LT2c3d (lane 261112m, src/ts/nTSSGNHoodOccupantManagerTerrain.cpp), cNHoodTerrain's
// terrain mesh (tests/ts_nhood_terrain.cpp holds cTSNHoodTerrain's own tests): the range copies
// 0x2987e0 (cVector<3>) and 0x298730 (cVector<2>); each original at its RVA against ours on recording fakes
// (tests/ts_services_fixture.h).
//
// NHoodTerrain_AppendVector3Range / _AppendVector2Range: a range {cursor, begin, end} of vector iterator fakes (tCursor,
// tBegin, tEnd, and two clone fakes) and a vector the test fills first (0-4 elements, capacity the size or up to 4 more,
// so the copy grows it past its capacity or not). The iterators keep a place and a list tag: IsEqual (slot 4) compares
// both and answers with junk upper bytes; Get (slot 5) writes the element's N words (random bits, NaN and infinity
// patterns among them) through the hidden out; Next (slot 6) moves and logs the vector's size so far; Clone (slot 3,
// uncounted) hands a chosen fake at begin's place: a clone, begin itself, or the cursor itself. The cursor starts at
// begin (no clone), past it, or on another list; the end is 0-9 places from begin (every world ends: the reset leaves the
// cursor at begin's place on begin's list). The image's new / delete over 0x824632 / 0x824624 (the vector grows with the
// same allocator on both sides). Compared: the event log (every iterator call in order, AddRef / Release included), the
// range's three words, the vector's size, capacity and every word, every fake's count and words.
//
// NHoodTerrain_BuildMesh (0x29de40, __stdcall (name, entry, out)): the name a cIGZString fake (slot 5 its text); the entry
// a 0x40-byte block (refs[0] the lot, slot 13 writes the 16-byte rectangle; refs[1] the imposter node, slot 53 writes the
// 28-byte transform: random words, NaN, infinities, -0 and -1.5 among the third; refs[3] the subtree or null; the rest a
// pattern); the director framework (slot 3 creates the geometry node, mesh builder, bounding volume builder, shape and
// shape-reference node by class; the first three may fail). The builders are the image's shape (face at +0, vbptr at +4
// leading to a cIGZUnknown fake for AddPart and every Release), as in tests/sg_lot_imposter_display_geometry.cpp. Stood
// in on both sides: ContainerOfSubtree 0x3bbb30 (writes the container, counted, or not; junk upper bytes),
// FindLinkedElementPosition 0xaedfa0, LinkedVectors3 0xaee9f0 / LinkedVectors2 0xaee820 (write {cursor, begin, end} of
// counted fakes, a cursor per range), BindNamedBuilderItems 0xaed340, and the two range copies verified above (log the
// range's words, append 0-7 drawn elements with special float words, and may move the range's cursor to its begin,
// counted, so the teardown must reread it). The image's new / delete over 0x824632 / 0x824624. Run for real: the group
// selection (1-3 groups, one the terrain triangles), the range release 0x146670, the maps. The index and alias lists answer
// At(n) from tables of 16-bit values (0xffff, 0x8000 among them) with junk upper bytes; index counts 0-7 (not multiples
// of 3 too). The shape-reference node: slots 94, 63 (the transform's 7 words logged), 29, and QueryInterface (answer with
// junk upper bytes; writes itself, counted, into the out or not). The out starts as an uncounted fake or null. Compared: the
// result byte, the out word, the event log (every builder call with its float words, every iterator call, every release
// in order), the entry's words, every fake's count and words.
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "sg_geometry_range_fakes.h"
#include "sg_lot_imposter_display_fakes.h"
#include "ts_services_fixture.h"

#include "game/game.h"
#include "sg/GeometryRangeCopy.h"
#include "sg/SGUtilities.h"
#include "sg/cIndexedIterator.h"
#include "ts/nTSSGNHoodOccupantManagerTerrain.h"

#include <cstdint>
#include <cstring>
#include <random>
#include <vector>

static_assert(sizeof(std::vector<nGZSceneGraph::cGeometryVector<3>>) == 12, "the vector's three words");

namespace nhoodmesh_test {

using namespace svcfx;
using lotimpdisp_test::GameDelete;
using lotimpdisp_test::GameNew;
using lotimpdisp_test::HandOutFake;
using lotimpdisp_test::Hash;
using lotimpdisp_test::Text;
using lotimpdisp_test::Take;

using namespace geomrange_test;

template <int N>
void RunCopy(difftest::Context &ctx, uint32_t rva, void(__cdecl *ours)(nGZSceneGraph::cGeometryRange<nGZSceneGraph::cGeometryVector<N>> *,
                                                                      std::vector<nGZSceneGraph::cGeometryVector<N>> *))
{
    using Vec = std::vector<nGZSceneGraph::cGeometryVector<N>>;
    using Range = nGZSceneGraph::cGeometryRange<nGZSceneGraph::cGeometryVector<N>>;
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    using Fn = void(__cdecl *)(Range *, Vec *);
    const auto original = ctx.Original<Fn>(rva);
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + rva);
        const CopyWorld w = DrawCopy(gen, N);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            BeginCopy(w);
            Vec v;
            v.reserve(w.initialCapacity);
            for (uint32_t i = 0; i < w.initialSize; ++i) {
                nGZSceneGraph::cGeometryVector<N> e;
                std::memcpy(e.v, w.initial[i], N * 4);
                v.push_back(e);
            }
            Range range{reinterpret_cast<nGZSceneGraph::cIGeometryIterator<nGZSceneGraph::cGeometryVector<N>> *>(&F(tCursor)),
                        reinterpret_cast<nGZSceneGraph::cIGeometryIterator<nGZSceneGraph::cGeometryVector<N>> *>(&F(tBegin)),
                        reinterpret_cast<nGZSceneGraph::cIGeometryIterator<nGZSceneGraph::cGeometryVector<N>> *>(&F(tEnd))};
            gCopyVector = reinterpret_cast<const uint32_t *>(&v);
            ctx.Mark(side ? "ours" : "original");
            if (side == 0) original(&range, &v);
            else ours(&range, &v);
            gCopyVector = nullptr;
            outcome[side] = EndCopy<N>(reinterpret_cast<const uint32_t *>(&range), v);
        }
        if (!Same(ctx, outcome[0], outcome[1], N == 3 ? "vector3 copy" : "vector2 copy", seed)) return;
    }
}

// ---- BuildNHoodTerrainMesh ----
enum : unsigned {
    mFramework = 0, mLot, mImposter, mNamer, mSubtree, mNode, mMesh, mMeshUnknown, mBounds, mBoundsUnknown, mShape, mGroup,
    mContainer, mIndices, mAlias0, mAlias1, mAlias2, mListBegin, mListEnd, mPosCursor, mNormalCursor, mUvCursor, mVecBegin,
    mVecEnd,
};
static_assert(mVecEnd < kFakes && mFramework == 0);
enum : uint32_t { evContainer = 0x5900, evFind, evLinked, evBind, evVector, evName, evCopy, evTransform, evQuery };

constexpr unsigned kGroups = 3;
struct MeshWorld {
    bool noSubtree = false, noNode = false, noMesh = false, noBounds = false;
    uint32_t containerAnswer = 0;
    bool containerWrites = false;
    unsigned groups = 1;
    uint32_t info[kGroups][7] = {};   // slot 45's words (+0x14 the name)
    uint32_t findAt[3] = {};          // FindLinkedElementPosition's answers (positions, normals, texture coordinates)
    uint32_t indexTable[16] = {};     // the index list's At (mod 16)
    uint32_t aliasTable[3][8] = {};   // the alias lists' At (mod 8)
    uint32_t atHigh = 0;              // At's upper bytes
    uint32_t count[3] = {};           // what each copy appends (positions, normals, texture coordinates)
    uint32_t words[3][8][3] = {};     // their words
    bool moveCursor[3] = {};          // the copy moves the range's cursor to its begin
    uint32_t rect[4] = {};
    uint32_t transform[7] = {};
    uint32_t nameText = 0;
    uint32_t queryAnswer = 0;
    bool queryWrites = false;
    uint32_t outStart = 0;
};
MeshWorld gMw;
unsigned gLinkedCalls, gCopyCalls;
uint32_t gOut;
const char *const kGroupNames[] = {"terrain", "TERRAIN", "Terrain", "terrains", "water", ""};
const char *const kNames[] = {"nhoodTerrainLightingMaterial", "", "terrain_mat_2"};
int32_t gMeshVbtable[2], gBoundsVbtable[2];

uint32_t Quiet(Obj *, uint32_t *) { return 0; }
uint32_t MeshCreate(Obj *, uint32_t *a) // the framework's slot 3 (class, iid, &out)
{
    auto *out = reinterpret_cast<void **>(uintptr_t(a[2]));
    switch (a[0]) {
    case 0x7ba3838c: if (!gMw.noNode) HandOutFake(a[2], mNode); break;
    case 0x9bffc10d:
        if (!gMw.noMesh) *out = &F(mMesh), ++F(mMeshUnknown).refs;
        break;
    case 0x1cfeceb8:
        if (!gMw.noBounds) *out = &F(mBounds), ++F(mBoundsUnknown).refs;
        break;
    case 0xfc6eb1f7: HandOutFake(a[2], mShape); break;
    case 0x65245517: HandOutFake(a[2], mGroup); break;
    default: break;
    }
    return 1;
}
uint32_t LotRect(Obj *, uint32_t *a) // the lot's slot 13 (&rect): 16 bytes
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), gMw.rect, 16);
    return a[0];
}
uint32_t GetTransform(Obj *, uint32_t *a) // the imposter node's slot 53 (&transform): 28 bytes
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), gMw.transform, 28);
    return a[0];
}
uint32_t SetTransform(Obj *, uint32_t *a) // the shape-reference node's slot 63 (transform): 28 bytes read
{
    const auto *t = reinterpret_cast<const uint32_t *>(uintptr_t(a[0]));
    Ev(evTransform);
    for (int k = 0; k < 7; ++k) Ev(t[k]);
    return 0;
}
uint32_t GroupQuery(Obj *, uint32_t *a) // its QueryInterface (iid, out)
{
    Ev(evQuery), Ev(a[0]), Ev(a[1] == P(&gOut));
    if (gMw.queryWrites) HandOutFake(a[1], mGroup);
    return gMw.queryAnswer;
}
uint32_t LogVector(Obj *, uint32_t *a) // the mesh builder's slots 9 / 10 (point)
{
    const auto *v = reinterpret_cast<const uint32_t *>(uintptr_t(a[0]));
    Ev(evVector), Ev(v[0]), Ev(v[1]), Ev(v[2]);
    return 0;
}
uint32_t LogCoord(Obj *, uint32_t *a) // slot 11 (coordinate, set)
{
    const auto *v = reinterpret_cast<const uint32_t *>(uintptr_t(a[0]));
    Ev(evVector), Ev(v[0]), Ev(v[1]), Ev(a[1]);
    return 0;
}
uint32_t LogName(Obj *, uint32_t *a) // slot 27 (name)
{
    Ev(evName), Ev(Hash(Text(a[0])));
    return 0;
}
uint32_t CountGroups(Obj *, uint32_t *) { return gMw.groups; } // the container's slot 44
uint32_t GroupInfo(Obj *, uint32_t *a) // slot 45 (out, i): the 0x1c bytes
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), gMw.info[a[1] % kGroups], 0x1c);
    return a[0];
}
void WriteRange(uint32_t at, unsigned cursor, unsigned begin, unsigned end)
{
    auto *range = reinterpret_cast<uint32_t *>(uintptr_t(at));
    range[0] = P(&F(cursor)), ++F(cursor).refs;
    range[1] = P(&F(begin)), ++F(begin).refs;
    range[2] = P(&F(end)), ++F(end).refs;
}
uint32_t VertexIndices(Obj *, uint32_t *a) // slot 46 (out, group index)
{
    WriteRange(a[0], mIndices, mListBegin, mListEnd);
    return a[0];
}
uint32_t LinkageAliases(Obj *, uint32_t *a) // slot 42 (out, link index, which)
{
    WriteRange(a[0], mAlias0 + a[2] % 3, mListBegin, mListEnd);
    return a[0];
}
uint32_t ListAt(Obj *self, uint32_t *a) // slot 9 (n): value[0] the table (0 the indices, 1-3 the aliases)
{
    const uint32_t v = self->value[0] == 0 ? gMw.indexTable[a[0] % 16] : gMw.aliasTable[self->value[0] - 1][a[0] % 8];
    return (v & 0xffff) | gMw.atHigh << 16;
}
// Stand-ins.
uint32_t __cdecl StandContainer(void *node, void **out) // 0x3bbb30
{
    Ev(evContainer), Ev(Norm(P(node)));
    if (gMw.containerWrites) HandOutFake(P(out), mContainer);
    return gMw.containerAnswer;
}
uint32_t __cdecl StandFind(void *container, uint32_t linkage, uint32_t identity, uint32_t repetition, uint32_t format)
{
    Ev(evFind), Ev(Norm(P(container))), Ev(linkage), Ev(identity), Ev(repetition), Ev(format);
    return identity == 0x5b830781 ? gMw.findAt[0] : identity == 0x3b83078b ? gMw.findAt[1] : gMw.findAt[2];
}
void *__cdecl StandLinked3(uint32_t *out, void *container, uint32_t linkage, uint32_t position) // 0xaee9f0
{
    Ev(evLinked), Ev(3), Ev(Norm(P(container))), Ev(linkage), Ev(position);
    WriteRange(P(out), gLinkedCalls++ & 1 ? mNormalCursor : mPosCursor, mVecBegin, mVecEnd);
    return out;
}
void *__cdecl StandLinked2(uint32_t *out, void *container, uint32_t linkage, uint32_t position) // 0xaee820
{
    Ev(evLinked), Ev(2), Ev(Norm(P(container))), Ev(linkage), Ev(position);
    WriteRange(P(out), mUvCursor, mVecBegin, mVecEnd);
    return out;
}
void __cdecl StandBind(const char *name, void *builder, void *part) // 0xaed340
{
    Ev(evBind), Ev(Hash(name)), Ev(Norm(P(builder))), Ev(Norm(P(part)));
}
// The range copies: the call's range words logged, the drawn elements appended (k: 0 positions, 1 normals, 2 texture
// coordinates, by call order), the cursor maybe moved to begin (begin counted, the old cursor released).
template <int N> void StandCopy(nGZSceneGraph::cGeometryRange<nGZSceneGraph::cGeometryVector<N>> *range,
                                std::vector<nGZSceneGraph::cGeometryVector<N>> *out)
{
    const unsigned k = gCopyCalls++ % 3;
    auto *words = reinterpret_cast<uint32_t *>(range);
    Ev(evCopy), Ev(N), Ev(Norm(words[0])), Ev(Norm(words[1])), Ev(Norm(words[2])), Ev(uint32_t(out->size()));
    for (uint32_t i = 0; i < gMw.count[k]; ++i) {
        nGZSceneGraph::cGeometryVector<N> e;
        std::memcpy(e.v, gMw.words[k][i], N * 4);
        out->push_back(e);
    }
    if (gMw.moveCursor[k]) {
        Obj *old = reinterpret_cast<Obj *>(uintptr_t(words[0]));
        words[0] = words[1], ++F(mVecBegin).refs;
        --old->refs;
    }
}
void __cdecl StandCopy3(nGZSceneGraph::cGeometryRange<nGZSceneGraph::cGeometryVector<3>> *range,
                        std::vector<nGZSceneGraph::cGeometryVector<3>> *out)
{
    StandCopy<3>(range, out);
}
void __cdecl StandCopy2(nGZSceneGraph::cGeometryRange<nGZSceneGraph::cGeometryVector<2>> *range,
                        std::vector<nGZSceneGraph::cGeometryVector<2>> *out)
{
    StandCopy<2>(range, out);
}

MeshWorld DrawMesh(std::mt19937 &gen)
{
    auto draw = [&](uint32_t n) { return uint32_t(gen() % n); };
    static const uint32_t kAnswers[] = {0, 1, 0x100, 0x101, 0xffffff00u};
    static const uint32_t kHigh[] = {0, 0x100, 0xffffff00u, 0x5a5a5a00u};
    static const uint32_t kCounts[] = {0, 1, 2, 3, 4, 6, 7};
    static const uint16_t kWide[] = {0xffff, 0x8000, 0x7fff, 0x100};
    static const uint32_t kSpecial[] = {0x7fc00000u, 0xff800000u, 0x80000000u, 0x7f800000u, 0xffffffffu, 0x00000001u,
                                        0xbfc00000u /* -1.5 */, 0x7f800001u /* signalling NaN */, 0x7f7fffffu};
    MeshWorld w;
    w.noSubtree = draw(16) == 0;
    w.noNode = draw(16) == 0;
    w.noMesh = draw(16) == 0;
    w.noBounds = draw(5) == 0;
    w.containerAnswer = draw(6) == 0 ? kAnswers[draw(5)] : 1 | kHigh[draw(4)];
    // An answer of true always writes the container (the selection is given it).
    w.containerWrites = (w.containerAnswer & 0xff) != 0 || draw(2) == 0;
    w.groups = 1 + draw(kGroups);
    const unsigned terrain = draw(w.groups);
    for (unsigned g = 0; g < kGroups; ++g) {
        uint32_t *info = w.info[g];
        info[0] = draw(4) ? draw(8) : uint32_t(gen());
        info[1] = draw(3) ? 2 : draw(5);
        info[2] = kCounts[draw(7)];
        info[3] = draw(4) ? draw(4) : uint32_t(gen());
        info[4] = uint32_t(gen());
        info[5] = P(kGroupNames[draw(6)]);
        info[6] = draw(3);
    }
    w.info[terrain][1] = 2; // one group the selection takes (none faults: the list is read at 0)
    w.info[terrain][5] = P(kGroupNames[draw(3)]);
    for (uint32_t &at : w.findAt) at = draw(4) ? draw(4) : 0xffffffffu;
    for (uint32_t &v : w.indexTable) v = draw(6) ? draw(8) : kWide[draw(4)];
    for (auto &table : w.aliasTable)
        for (uint32_t &v : table) v = draw(6) ? draw(10) : kWide[draw(4)];
    w.atHigh = draw(2) ? 0 : uint32_t(gen()) & 0xffff;
    for (unsigned k = 0; k < 3; ++k) {
        w.count[k] = draw(8);
        w.moveCursor[k] = draw(3) == 0;
        for (auto &v : w.words[k])
            for (uint32_t &word : v) word = draw(5) ? uint32_t(gen()) : kSpecial[draw(9)];
    }
    for (uint32_t &r : w.rect) r = uint32_t(gen());
    for (uint32_t &t : w.transform) t = draw(4) ? uint32_t(gen()) : kSpecial[draw(9)];
    if (draw(3) == 0) w.transform[2] = kSpecial[draw(9)];
    w.nameText = P(kNames[draw(3)]);
    w.queryAnswer = kAnswers[draw(5)] | kHigh[draw(4)];
    w.queryWrites = draw(4) != 0;
    w.outStart = draw(2); // a fake (uncounted) or null
    return w;
}

void BeginMesh(const MeshWorld &w, uint8_t *entry)
{
    ResetAll();
    gFrameworkIndex = mFramework;
    gEv.reserve(1 << 14);
    gMw = w;
    gLinkedCalls = gCopyCalls = 0;
    gOut = w.outStart ? P(&F(mSubtree)) : 0;
    F(mFramework).Set(3, "ddp", 0u, &MeshCreate);
    F(mLot).Set(13, "x", 0u, &LotRect);
    F(mImposter).Set(53, "x", 0u, &GetTransform);
    F(mNamer).Set(5, 0, w.nameText);
    F(mNode).Set(32, "p", 0u);
    Obj &mesh = F(mMesh);
    mesh.Set(0, "d", 0u);
    mesh.Set(1, 0, 0u, &Quiet); // Finish (not AddRef: the face's slot 1)
    mesh.Set(9, "x", 0u, &LogVector);
    mesh.Set(10, "x", 0u, &LogVector);
    mesh.Set(11, "xx", 0u, &LogCoord);
    mesh.Set(27, "x", 0u, &LogName);
    mesh.Set(28, 0, 0u);
    mesh.Set(29, 0, 0u);
    mesh.Set(35, "d", 0u);
    mesh.Set(36, "d", 0u);
    mesh.Set(37, "dd", 0u);
    gMeshVbtable[0] = -4;
    gMeshVbtable[1] = int32_t(P(&F(mMeshUnknown)) - P(&mesh.id));
    mesh.id = P(gMeshVbtable);
    gBoundsVbtable[0] = -4;
    gBoundsVbtable[1] = int32_t(P(&F(mBoundsUnknown)) - P(&F(mBounds).id));
    F(mBounds).id = P(gBoundsVbtable);
    F(mShape).Set(41, "pd", 0u);
    Obj &group = F(mGroup);
    group.Set(0, "xx", 0u, &GroupQuery);
    group.Set(94, "p", 0u);
    group.Set(63, "x", 0u, &SetTransform);
    group.Set(29, "dd", 0u);
    Obj &c = F(mContainer);
    c.Set(44, 0, 0u, &CountGroups);
    c.Set(45, "pd", 0u, &GroupInfo);
    c.Set(46, "pd", 0u, &VertexIndices);
    c.Set(42, "pdd", 0u, &LinkageAliases);
    for (unsigned k = 0; k < 4; ++k) {
        Obj &list = F(mIndices + k);
        list.Set(9, "d", 0u, &ListAt);
        list.value[0] = k;
        list.Values("d");
    }
    // The entry: refs[0] the lot, refs[1] the imposter node, refs[3] the subtree; the other words a pattern.
    for (uint32_t i = 0; i < 0x40; ++i) entry[i] = uint8_t(i * 37 + 11);
    const uint32_t refs[6] = {P(&F(mLot)), P(&F(mImposter)), 0, w.noSubtree ? 0u : P(&F(mSubtree)), 0, 0};
    std::memcpy(entry, refs, sizeof(refs));
}

Blob EndMesh(uint32_t result, const uint8_t *entry)
{
    Ev(gLinkedCalls), Ev(gCopyCalls);
    Blob b = Take(result);
    b.push_back(Norm(gOut));
    for (uint32_t off = 0; off < 0x18; off += 4) {
        uint32_t w;
        std::memcpy(&w, entry + off, 4);
        b.push_back(Norm(w));
    }
    for (uint32_t off = 0x18; off < 0x40; ++off) b.push_back(entry[off]);
    CaptureFakes(b);
    return b;
}

} // namespace nhoodmesh_test

using namespace nhoodmesh_test;

DIFF_TEST(NHoodTerrain_AppendVector3Range, 0x2987e0)
{
    RunCopy<3>(ctx, 0x2987e0, &nGZSceneGraph::AppendVector3Range);
}

DIFF_TEST(NHoodTerrain_AppendVector2Range, 0x298730)
{
    RunCopy<2>(ctx, 0x298730, &nGZSceneGraph::AppendVector2Range);
}

DIFF_TEST(NHoodTerrain_BuildMesh, 0x29de40)
{
    AllocatorScope allocator;
    Globals globals;
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    shape::StandIn container(0x3bbb30, &nTSSG::ContainerOfSubtree, &StandContainer);
    shape::StandIn find(0xaedfa0, &nGZSceneGraph::FindLinkedElementPosition, &StandFind);
    shape::StandIn linked3(0xaee9f0, &nGZSceneGraph::LinkedVectors3, &StandLinked3);
    shape::StandIn linked2(0xaee820, &nGZSceneGraph::LinkedVectors2, &StandLinked2);
    shape::StandIn bind(0xaed340, &nGZSceneGraph::BindNamedBuilderItems, &StandBind);
    shape::StandIn copy3(0x2987e0, &nGZSceneGraph::AppendVector3Range, &StandCopy3);
    shape::StandIn copy2(0x298730, &nGZSceneGraph::AppendVector2Range, &StandCopy2);
    using Fn = bool(__stdcall *)(void *, void *, void *);
    const auto original = ctx.Original<Fn>(0x29de40);
    alignas(4) uint8_t entry[0x40];
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        std::mt19937 gen(seed * 40503u + 0x29de40u);
        const MeshWorld w = DrawMesh(gen);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            BeginMesh(w, entry);
            ctx.Mark(side ? "ours" : "original");
            const uint32_t result =
                uint32_t(side == 0 ? original(&F(mNamer), entry, &gOut)
                                   : nTSSG::BuildNHoodTerrainMesh(reinterpret_cast<const cIGZString *>(&F(mNamer)),
                                                                  reinterpret_cast<nTSSG::LotEntry *>(entry),
                                                                  reinterpret_cast<cIGZUnknown **>(&gOut))) &
                0xff;
            outcome[side] = EndMesh(result, entry);
        }
        if (!Same(ctx, outcome[0], outcome[1], "terrain mesh", seed)) return;
    }
}
