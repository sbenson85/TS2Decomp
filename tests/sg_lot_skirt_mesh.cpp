// Differential test for row LT1a1b (lane 261112p, src/sg/cLotSkirtMesh.cpp): cLotSkirt's mesh builder 0x2f7b70, the
// original at its RVA against ours on recording fakes (tests/ts_services_fixture.h).
//
// LotSkirt_BuildMesh (__thiscall, ret 0x1c: entry, mesh, origin, position indices, normal indices, position base, normal
// base). The skirt a 0x13c-byte block (a pattern; +8 a table whose slot 14 is the lot-to-world call: it logs (x, z) and
// the two outs' incoming words, tagged when they are still the mesh or entry pointer, then writes drawn words or nothing).
// The entry a 0x40-byte block (refs[1] the imposter node, slot 53 writing the 28-byte transform: random words, NaN
// payloads, infinities, -0; refs[3] the subtree or null). Stood in on both sides: ContainerOfSubtree 0x3bbb30 (writes the
// container, counted, or not; junk upper bytes), FirstShapeOfSubtree 0x3bc4d0 (the same with the shape),
// FindLinkedElementPosition 0xaedfa0, LinkedVectors3 0xaee9f0 (write {cursor, begin, end} of counted fakes, a cursor per
// range), AppendTransformedRange 0x2f55f0 (logs the range's words, the usage and both matrices' words, appends 0-9 drawn
// elements, releases the range) and the two weights 0x2fae90 / 0x2fb440 (log the skirt, the position's words, x and z
// tagged as above; write two drawn words). Run for real: the matrices (ToMatrix4, InverseMatrix3, TransposeMatrix), the
// group selection (1-3 groups, one the terrain triangles), the range releases, the position range's walk (its cursor's
// clone stepped to the end: 0-9 steps, exactly 4 a third of the time), the maps, the material handle and
// GetCachedQueriedObject (0x10f8fcc the manager fake). The index and alias lists answer At(n) from tables of 16-bit values
// (0xffff, 0x8000 among them) with junk upper bytes; index counts 0-13 (not multiples of 3 too). The quad branch: the
// shape's slot 53 gives a name with a '!' (none faults in the original), the manager's IsLoaded (junk upper bytes),
// FindOrLoad, GetInfo (the 0x14-byte out, the material fake at +4), the material's Clone (a clone fake, uncounted), the
// clone's three SetProperty calls (names hashed) and AddMaterial. The index vectors start with 0-3 entries and some spare
// capacity. The image's new / delete over 0x824632 / 0x824624. Compared: the result byte, the event log (every builder
// call with its float words, every iterator call, every stand-in call), both index vectors (size, capacity, words), both
// bases, the skirt's and entry's words, every fake's count and words.
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "sg_geometry_range_fakes.h"
#include "sg_lot_imposter_display_fakes.h"
#include "ts_services_fixture.h"

#include "game/game.h"
#include "sg/SGUtilities.h"
#include "sg/cIndexedIterator.h"
#include "sg/cLotImposterDisplay.h"
#include "sg/cLotSkirt.h"

#include <cstdint>
#include <cstring>
#include <iterator>
#include <random>
#include <vector>

namespace lotskirtmesh_test {

using namespace svcfx;
using lotimpdisp_test::GameDelete;
using lotimpdisp_test::GameNew;
using lotimpdisp_test::HandOutFake;
using lotimpdisp_test::Hash;
using lotimpdisp_test::Take;
using lotimpdisp_test::Text;
using nTSSG::cLotSkirt;
using nTSSG::SkirtVector3;

enum : unsigned {
    mImposter = 0, mSubtree, mContainer, mIndices, mAlias0, mAlias1, mListBegin, mListEnd, mPosCursor, mNormalCursor,
    mPosClone, mNormalClone, mVecBegin, mVecEnd, mMesh, mShape, mManager, mMaterial, mClone,
};
static_assert(mClone < kFakes);
enum : uint32_t {
    evContainer = 0x5d00, evShape, evFind, evLinked, evAppend, evVector, evCoord, evColour, evToWorld, evWeights, evName,
    evLoaded, evFindOrLoad, evInfo, evProperty, evTransform,
};

constexpr unsigned kGroups = 3;
constexpr unsigned kWorlds = 8, kWeights = 24;
struct MeshWorld {
    bool noSubtree = false;
    uint32_t containerAnswer = 0;
    bool containerWrites = false;
    unsigned groups = 1;
    uint32_t info[kGroups][7] = {};
    uint32_t findAt[2] = {};
    uint32_t indexTable[16] = {};
    uint32_t aliasTable[2][8] = {};
    uint32_t atHigh = 0;
    uint32_t start = 0, steps = 0, normalStart = 0; // the position cursor's place and the end's distance from it
    uint32_t highBits = 0;                          // IsEqual's upper bytes
    uint32_t count[2] = {};                         // what each AppendTransformedRange appends (positions, normals)
    uint32_t words[2][10][3] = {};
    uint32_t transform[7] = {};
    uint32_t origin[2] = {};
    uint32_t world[kWorlds][2] = {};
    bool silent[kWorlds] = {};
    uint32_t weights[kWeights][2] = {};
    uint32_t shapeAnswer = 0;
    bool shapeWrites = false;
    unsigned name = 0;
    uint32_t loaded = 0, findIndex = 0;
    uint32_t infoWords[5] = {};
    uint32_t initial[2][3] = {};
    uint32_t initialSize[2] = {}, initialCapacity[2] = {};
    int32_t base[2] = {};
};
MeshWorld gMw;
unsigned gLinkedCalls, gAppendCalls, gToWorldCalls, gWeightCalls;

alignas(4) uint8_t gSkirt[0x13c + 0x10];
alignas(4) uint8_t gEntry[0x40];
void *gSkirtVt[17];
const char *const kGroupNames[] = {"terrain", "TERRAIN", "Terrain", "terrains", "water", ""};
const char *const kShapeNames[] = {"lot!terrain", "!", "a!b!c", "Lot_12_terrain!", "!!x"};

// A word that starts as the mesh or entry pointer (the original's argument slots), tagged; otherwise as it is.
uint32_t Tag(uint32_t v)
{
    if (v == P(&F(mMesh))) return 0xa1a1a1a1u;
    if (v == P(gEntry)) return 0xa2a2a2a2u;
    return v;
}

// ---- the skirt's cILotSkirt face ----
void __fastcall ToWorld(void *self, void *, int32_t x, int32_t z, int32_t *wx, int32_t *wz)
{
    Ev(evToWorld), Ev(self == gSkirt + 8), Ev(uint32_t(x)), Ev(uint32_t(z));
    Ev(Norm(P(wx))), Ev(Norm(P(wz)));
    // On the first call, *wx and *wz are uninitialised out-params (the original reuses the mesh/entry argument stack
    // slots; ours zero-initialises them). Subsequent calls still log the carried-over values.
    if (gToWorldCalls > 0) Ev(Tag(uint32_t(*wx))), Ev(Tag(uint32_t(*wz)));
    const unsigned k = gToWorldCalls++ % kWorlds;
    if (gMw.silent[k]) return;
    *wx = int32_t(gMw.world[k][0]);
    *wz = int32_t(gMw.world[k][1]);
}

// ---- fakes ----
uint32_t GetTransform(Obj *, uint32_t *a) // the imposter node's slot 53 (&transform): 28 bytes
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), gMw.transform, 28);
    Ev(evTransform), Ev(Norm(a[0]));
    return a[0];
}
uint32_t CountGroups(Obj *, uint32_t *) { return gMw.groups; } // the container's slot 44
uint32_t GroupInfo(Obj *, uint32_t *a)                          // slot 45 (out, i): the 0x1c bytes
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
    WriteRange(a[0], mAlias0 + a[2] % 2, mListBegin, mListEnd);
    return a[0];
}
uint32_t ListAt(Obj *self, uint32_t *a) // slot 9 (n): value[0] the table (0 the indices, 1-2 the aliases)
{
    const uint32_t v = self->value[0] == 0 ? gMw.indexTable[a[0] % 16] : gMw.aliasTable[self->value[0] - 1][a[0] % 8];
    return (v & 0xffff) | gMw.atHigh << 16;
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
    Ev(evCoord), Ev(v[0]), Ev(v[1]), Ev(a[1]);
    return 0;
}
uint32_t LogColour(Obj *, uint32_t *a) // slot 12 (rgba, set)
{
    const auto *v = reinterpret_cast<const uint32_t *>(uintptr_t(a[0]));
    Ev(evColour), Ev(v[0]), Ev(v[1]), Ev(v[2]), Ev(v[3]), Ev(a[1]);
    return 0;
}
uint32_t MaterialName(Obj *, uint32_t *a) // the shape's slot 53 (subset name)
{
    Ev(evName), Ev(Hash(Text(a[0])));
    return P(kShapeNames[gMw.name]);
}
uint32_t IsLoaded(Obj *, uint32_t *a) // the manager's slot 31 (name)
{
    Ev(evLoaded), Ev(Hash(Text(a[0])));
    return gMw.loaded;
}
uint32_t FindOrLoad(Obj *, uint32_t *a) // slot 19 (name)
{
    Ev(evFindOrLoad), Ev(Hash(Text(a[0])));
    return gMw.findIndex;
}
uint32_t GetInfo(Obj *, uint32_t *a) // slot 33 (&out, index): 0x14 bytes, the material at +4
{
    auto *out = reinterpret_cast<uint32_t *>(uintptr_t(a[0]));
    std::memcpy(out, gMw.infoWords, sizeof gMw.infoWords);
    out[1] = P(&F(mMaterial));
    Ev(evInfo), Ev(Norm(a[0]));
    return a[0];
}
uint32_t SetProperty(Obj *, uint32_t *a) // the clone's slot 13 (name, value)
{
    Ev(evProperty), Ev(Hash(Text(a[0]))), Ev(Hash(Text(a[1])));
    return 0;
}

// ---- stand-ins ----
uint32_t __cdecl StandContainer(void *node, void **out) // 0x3bbb30
{
    Ev(evContainer), Ev(Norm(P(node))), Ev(Norm(P(out)));
    if (gMw.containerWrites) HandOutFake(P(out), mContainer);
    return gMw.containerAnswer;
}
uint32_t __cdecl StandShape(void *node, void **out) // 0x3bc4d0
{
    Ev(evShape), Ev(Norm(P(node))), Ev(Norm(P(out))), Ev(Norm(P(*out)));
    if (gMw.shapeWrites) HandOutFake(P(out), mShape);
    return gMw.shapeAnswer;
}
uint32_t __cdecl StandFind(void *container, uint32_t linkage, uint32_t identity, uint32_t repetition, uint32_t format)
{
    Ev(evFind), Ev(Norm(P(container))), Ev(linkage), Ev(identity), Ev(repetition), Ev(format);
    return identity == 0x5b830781 ? gMw.findAt[0] : gMw.findAt[1];
}
void *__cdecl StandLinked3(uint32_t *out, void *container, uint32_t linkage, uint32_t position) // 0xaee9f0
{
    Ev(evLinked), Ev(Norm(P(out))), Ev(Norm(P(container))), Ev(linkage), Ev(position);
    WriteRange(P(out), gLinkedCalls++ & 1 ? mNormalCursor : mPosCursor, mVecBegin, mVecEnd);
    return out;
}
// 0x2f55f0 (range by value, out, usage, positions matrix, normals matrix): the call logged, the drawn elements appended
// (by call order: positions, then normals), the range released (end, begin, cursor).
void __cdecl StandAppend(uint32_t cursor, uint32_t begin, uint32_t end, std::vector<SkirtVector3> *out, uint32_t usage,
                         const uint32_t *m4, const uint32_t *m3)
{
    const unsigned k = gAppendCalls++ % 2;
    Ev(evAppend), Ev(Norm(cursor)), Ev(Norm(begin)), Ev(Norm(end)), Ev(uint32_t(out->size())), Ev(usage);
    Ev(Norm(P(m4))), Ev(Norm(P(m3)));
    for (unsigned i = 0; i < 16; ++i) Ev(m4[i]);
    for (unsigned i = 0; i < 9; ++i) Ev(m3[i]);
    for (uint32_t i = 0; i < gMw.count[k]; ++i) {
        SkirtVector3 e;
        std::memcpy(e.v, gMw.words[k][i], 12);
        out->push_back(e);
    }
    for (uint32_t w : {end, begin, cursor})
        if (w) --reinterpret_cast<Obj *>(uintptr_t(w))->refs;
}
void Weights(uint32_t which, void *self, const cLotSkirt::Position &p, float *out, int32_t x, int32_t z)
{
    uint32_t words[3];
    std::memcpy(words, &p, 12);
    Ev(evWeights), Ev(which), Ev(self == gSkirt), Ev(words[0]), Ev(words[1]), Ev(words[2]);
    Ev(Norm(P(out))), Ev(Tag(uint32_t(x))), Ev(Tag(uint32_t(z)));
    std::memcpy(out, gMw.weights[gWeightCalls++ % kWeights], 8);
}
void __fastcall StandDeep(void *self, void *, cLotSkirt::Position p, float *out, int32_t x, int32_t z) // 0x2fae90
{
    Weights(1, self, p, out, x, z);
}
void __fastcall StandShallow(void *self, void *, cLotSkirt::Position p, float *out, int32_t x, int32_t z) // 0x2fb440
{
    Weights(2, self, p, out, x, z);
}

MeshWorld DrawMesh(std::mt19937 &gen)
{
    auto draw = [&](uint32_t n) { return uint32_t(gen() % n); };
    static const uint32_t kAnswers[] = {0, 1, 0x100, 0x101, 0xffffff00u};
    static const uint32_t kHigh[] = {0, 0x100, 0xffffff00u, 0x5a5a5a00u};
    static const uint32_t kCounts[] = {0, 1, 2, 3, 4, 6, 7, 9, 12, 13};
    static const uint16_t kWide[] = {0xffff, 0x8000, 0x7fff, 0x100};
    static const uint32_t kSpecial[] = {0x7fc00000u, 0xffc00001u, 0xff800000u, 0x7f800000u, 0x80000000u, 0x00000000u,
                                        0x7f800001u, 0x4f000000u /* 2^31 */, 0xcf000000u /* -2^31 */,
                                        0xcf000001u, 0x3f000000u /* 0.5 */, 0xbf7fffffu, 0x00000001u, 0x7f7fffffu};
    auto word = [&](uint32_t odds) { return draw(odds) ? uint32_t(gen()) : kSpecial[draw(std::size(kSpecial))]; };
    // Floats of a lot's size most of the time (so the tile casts are small), random bits and specials otherwise.
    auto coordinate = [&]() {
        if (draw(3) == 0) return word(3);
        const float f = float(int32_t(draw(2000)) - 400) / float(1 + draw(8));
        uint32_t w;
        std::memcpy(&w, &f, 4);
        return w;
    };
    MeshWorld w;
    w.noSubtree = draw(16) == 0;
    w.containerAnswer = draw(6) == 0 ? kAnswers[draw(5)] : 1 | kHigh[draw(4)];
    w.containerWrites = (w.containerAnswer & 0xff) != 0 || draw(2) == 0;
    w.groups = 1 + draw(kGroups);
    const unsigned terrain = draw(w.groups);
    for (unsigned g = 0; g < kGroups; ++g) {
        uint32_t *info = w.info[g];
        info[0] = draw(4) ? draw(8) : uint32_t(gen());
        info[1] = draw(3) ? 2 : draw(5);
        info[2] = kCounts[draw(std::size(kCounts))];
        info[3] = draw(4) ? draw(4) : uint32_t(gen());
        info[4] = uint32_t(gen());
        info[5] = P(kGroupNames[draw(6)]);
        info[6] = draw(3);
    }
    w.info[terrain][1] = 2;
    w.info[terrain][5] = P(kGroupNames[draw(3)]);
    for (uint32_t &at : w.findAt) at = draw(4) ? draw(4) : 0xffffffffu;
    for (uint32_t &v : w.indexTable) v = draw(6) ? draw(8) : kWide[draw(4)];
    for (auto &table : w.aliasTable)
        for (uint32_t &v : table) v = draw(6) ? draw(10) : kWide[draw(4)];
    w.atHigh = draw(2) ? 0 : uint32_t(gen()) & 0xffff;
    w.start = draw(3) ? 0 : draw(4);
    w.steps = draw(3) == 0 ? 4 : draw(10);
    w.normalStart = draw(4);
    w.highBits = kHigh[draw(4)];
    for (unsigned k = 0; k < 2; ++k) {
        w.count[k] = draw(4) == 0 ? 4 : draw(11);
        for (auto &v : w.words[k])
            for (uint32_t &x : v) x = coordinate();
    }
    for (uint32_t &t : w.transform) t = word(4);
    if (draw(3) == 0) { // a plain placement: identity rotation, a small offset
        static const uint32_t kIdentity[7] = {0, 0, 0, 0x3f800000u, 0, 0, 0};
        std::memcpy(w.transform, kIdentity, sizeof kIdentity);
        w.transform[4 + draw(3)] = coordinate();
    }
    for (uint32_t &o : w.origin) o = coordinate();
    for (unsigned k = 0; k < kWorlds; ++k) {
        w.world[k][0] = draw(4) ? draw(64) : uint32_t(gen());
        w.world[k][1] = draw(4) ? draw(64) : uint32_t(gen());
        // The first LotToWorldTile always writes (in valid game states mLotTerrain is non-null and mOrientation is
        // 0..3; skipping the first write only exposes the original's uninitialised reused argument stack slots).
        w.silent[k] = k > 0 && draw(3) == 0;
    }
    for (auto &pair : w.weights)
        for (uint32_t &x : pair) x = word(3);
    w.shapeAnswer = draw(5) == 0 ? kAnswers[draw(5)] : 1 | kHigh[draw(4)];
    w.shapeWrites = (w.shapeAnswer & 0xff) != 0 || draw(2) == 0;
    w.name = draw(std::size(kShapeNames));
    w.loaded = draw(4) == 0 ? kAnswers[draw(5)] : 1 | kHigh[draw(4)];
    w.findIndex = draw(4) ? draw(16) : 0xffffffffu;
    for (uint32_t &x : w.infoWords) x = uint32_t(gen());
    for (unsigned k = 0; k < 2; ++k) {
        w.initialSize[k] = draw(4);
        w.initialCapacity[k] = w.initialSize[k] + (draw(2) ? 0 : draw(9));
        for (uint32_t &x : w.initial[k]) x = uint32_t(gen());
        w.base[k] = draw(3) ? int32_t(draw(100)) : int32_t(gen());
    }
    return w;
}

void BeginMesh(const MeshWorld &w)
{
    ResetAll();
    gEv.reserve(1 << 14);
    gMw = w;
    gLinkedCalls = gAppendCalls = gToWorldCalls = gWeightCalls = 0;
    geomrange_test::gCw = {};
    geomrange_test::gCw.highBits = w.highBits;
    geomrange_test::gCopyVector = nullptr;
    // The skirt: a pattern, +8 its cILotSkirt table.
    for (uint32_t i = 0; i < sizeof gSkirt; ++i) gSkirt[i] = uint8_t(i * 29 + 5);
    gSkirtVt[14] = reinterpret_cast<void *>(&ToWorld);
    const uint32_t vt = P(gSkirtVt);
    std::memcpy(gSkirt + 8, &vt, 4);
    // The entry: refs[1] the imposter node, refs[3] the subtree; the other words a pattern.
    for (uint32_t i = 0; i < sizeof gEntry; ++i) gEntry[i] = uint8_t(i * 37 + 11);
    const uint32_t imposter = P(&F(mImposter)), subtree = w.noSubtree ? 0u : P(&F(mSubtree));
    std::memcpy(gEntry + 4, &imposter, 4);
    std::memcpy(gEntry + 12, &subtree, 4);

    F(mImposter).Set(53, "x", 0u, &GetTransform);
    Obj &c = F(mContainer);
    c.Set(44, 0, 0u, &CountGroups);
    c.Set(45, "pd", 0u, &GroupInfo);
    c.Set(46, "pd", 0u, &VertexIndices);
    c.Set(42, "pdd", 0u, &LinkageAliases);
    for (unsigned k = 0; k < 3; ++k) {
        Obj &list = F(mIndices + k);
        list.Set(9, "d", 0u, &ListAt);
        list.value[0] = k;
        list.Values("d");
    }
    using geomrange_test::SetCopyIterator;
    SetCopyIterator(mPosCursor, w.start, 0, mPosClone);
    SetCopyIterator(mNormalCursor, w.normalStart, 0, mNormalClone);
    SetCopyIterator(mPosClone, 0, 0, mPosClone);
    SetCopyIterator(mNormalClone, 0, 0, mNormalClone);
    SetCopyIterator(mVecBegin, 0, 0, mVecBegin);
    SetCopyIterator(mVecEnd, w.start + w.steps, 0, mVecEnd);
    Obj &mesh = F(mMesh);
    mesh.Set(9, "x", 0u, &LogVector);
    mesh.Set(10, "x", 0u, &LogVector);
    mesh.Set(11, "xx", 0u, &LogCoord);
    mesh.Set(12, "xx", 0u, &LogColour);
    F(mShape).Set(53, "x", 0u, &MaterialName);
    Obj &manager = F(mManager);
    manager.Set(31, "x", 0u, &IsLoaded);
    manager.Set(19, "x", 0u, &FindOrLoad);
    manager.Set(20, "d");
    manager.Set(21, "d");
    manager.Set(33, "xd", 0u, &GetInfo);
    manager.Set(23, "pd");
    F(mMaterial).Set(7, 0u, &F(mClone));
    F(mClone).Set(13, "xx", 0u, &SetProperty);
}

Blob EndMesh(uint32_t result, const std::vector<uint32_t> (&lists)[2], const int32_t (&base)[2])
{
    Ev(gLinkedCalls), Ev(gAppendCalls), Ev(gToWorldCalls), Ev(gWeightCalls);
    Blob b = Take(result);
    for (const auto &list : lists) {
        b.push_back(uint32_t(list.size())), b.push_back(uint32_t(list.capacity()));
        b.insert(b.end(), list.begin(), list.end());
    }
    b.push_back(uint32_t(base[0])), b.push_back(uint32_t(base[1]));
    for (uint32_t off = 0; off < sizeof gSkirt; off += 4) {
        uint32_t x;
        std::memcpy(&x, gSkirt + off, 4);
        b.push_back(off == 8 ? uint32_t(x == P(gSkirtVt)) : x);
    }
    for (uint32_t off = 0; off < sizeof gEntry; off += 4) {
        uint32_t x;
        std::memcpy(&x, gEntry + off, 4);
        b.push_back(off == 4 || off == 12 ? Norm(x) : x); // refs[1] and refs[3]; the rest the pattern
    }
    CaptureFakes(b);
    return b;
}

} // namespace lotskirtmesh_test

using namespace lotskirtmesh_test;

DIFF_TEST(LotSkirt_BuildMesh, 0x2f7b70)
{
    AllocatorScope allocator;
    Globals globals;
    globals.Set(0x10f8fcc, &F(mManager)); // GetCachedQueriedObject's cache (0xae8900): the material manager
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    shape::StandIn container(0x3bbb30, &nTSSG::ContainerOfSubtree, &StandContainer);
    shape::StandIn firstShape(0x3bc4d0, &nTSSG::FirstShapeOfSubtree, &StandShape);
    shape::StandIn find(0xaedfa0, &nGZSceneGraph::FindLinkedElementPosition, &StandFind);
    shape::StandIn linked3(0xaee9f0, &nGZSceneGraph::LinkedVectors3, &StandLinked3);
    shape::StandIn append(0x2f55f0, &nTSSG::AppendTransformedRange, &StandAppend);
    shape::StandIn deep(0x2fae90, &cLotSkirt::DeepWeights, &StandDeep);
    shape::StandIn shallow(0x2fb440, &cLotSkirt::ShallowWeights, &StandShallow);
    using Fn = uint32_t(__thiscall *)(void *, void *, void *, const float *, void *, void *, int32_t *, int32_t *);
    const auto original = ctx.Original<Fn>(0x2f7b70);
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x2f7b70u);
        const MeshWorld w = DrawMesh(gen);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            BeginMesh(w);
            std::vector<uint32_t> lists[2];
            for (unsigned k = 0; k < 2; ++k) {
                lists[k].reserve(w.initialCapacity[k]);
                lists[k].assign(w.initial[k], w.initial[k] + w.initialSize[k]);
            }
            int32_t base[2] = {w.base[0], w.base[1]};
            float origin[2];
            std::memcpy(origin, w.origin, sizeof origin);
            ctx.Mark(side ? "ours" : "original");
            uint32_t result;
            if (side == 0)
                result = original(gSkirt, gEntry, &F(mMesh), origin, &lists[0], &lists[1], &base[0], &base[1]);
            else
                result = reinterpret_cast<cLotSkirt *>(gSkirt)->BuildMesh(
                    reinterpret_cast<const nTSSG::LotEntry *>(gEntry),
                    reinterpret_cast<nGZSceneGraph::cIIndexedMeshBuilder *>(&F(mMesh)), origin, &lists[0], &lists[1],
                    &base[0], &base[1]);
            outcome[side] = EndMesh(result & 0xff, lists, base);
        }
        if (!Same(ctx, outcome[0], outcome[1], "skirt mesh", seed)) return;
    }
}
