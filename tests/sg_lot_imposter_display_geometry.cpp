// Differential tests for row LT2c3c of nTSSG::cLotImposterDisplay (lane 261112i, src/sg/cLotImposterDisplayGeometry.cpp):
// the shared subtree helpers FirstShapeOfSubtree 0x3bc4d0 and ContainerOfSubtree 0x3bbb30, and the lot's terrain shape
// builder BuildTerrainShape 0x2aff70; each original at its RVA against ours on recording fakes (tests/ts_services_fixture.h,
// helpers shared with tests/sg_lot_imposter_display.cpp in tests/sg_lot_imposter_display_fakes.h).
//
// LotImposterDisplay_FirstShape / _ContainerOfSubtree: ShapeRefOfNodeOrSubtree 0xaeba70 stood in on both sides (a walk node
// or null, uncounted). Four walk nodes, each with its own vtable copy (slot 98, the shape count, is past the fixture's
// table): slot 52 (has children) answers from a per-node bit list, one bit per call, then false; slot 98 answers from a
// per-node list of counts around zero and the top bit (the last repeats); slot 40 gives the node's first child (a kid fake)
// whose QueryInterface (0xa516cd10) answers with junk upper bytes and hands out a walk node (counted: another, the same, or
// none when the answer is false); slot 93 writes the 12-byte shape list through its hidden out ({first, first, end} into a
// test block: 0-2 entries of the two shapes or null; the middle word another place). Each shape's QueryInterface (0x3c6eb1f0) answers with junk upper
// bytes and writes its face fake (counted) or nothing. ContainerOfSubtree runs each side's own FirstShapeOfSubtree and
// FillGeometryContainer 0xaebc70 (the face's slot 50 gives an object or null; the object's slot 39 writes the container,
// counted, into the out). The two answer-true-without-a-node cases (ORIGINAL-BUG in the source: they fault) and a
// child list that never ends are left out. Compared: the result byte, the out word (sentinel, null or a fake before), the
// event log (every call in order with its arguments, releases included), every fake's count.
//
// LotImposterDisplay_BuildTerrainShape: the entry (refs[0] the lot, slot 13 its tile rectangle; refs[2] the shadow node,
// slot 94; refs[3] the subtree, or null) and the director framework (slot 3 creates the geometry node, the indexed mesh
// builder, the bounding volume builder and the shape by class; the first three may fail). The builders are the image's
// shape: their own face at +0 (the fake's table), a vbptr at +4 (the fake's id word points at a two-entry vbtable whose
// entry 1 leads to the builder's cIGZUnknown fake: AddPart's argument and every Release go there). Stood in on both
// sides: ContainerOfSubtree 0x3bbb30 (writes the container, counted, or not; answers with junk upper bytes),
// FindLinkedElementPosition 0xaedfa0 (logs its arguments, answers the world's positions), LinkedVectors3 0xaee9f0
// (writes {cursor, begin, end} of counted vector iterator fakes: the positions, then the normals), BindNamedBuilderItems
// 0xaed340 (logs the name's text and both pointers), cRZString::Sprintf 0x1ad6f7 (the image's formatting reaches CRT state
// the harness has not set up); the image's new / delete over 0x824632 / 0x824624; the static material name 0x10d90c8
// built and torn down around the test. Run for real on each side: the group selection 0xaed570 / 0xaedb10 (the
// container's slots 44 / 45: 1-3 groups, one of them the terrain triangles, names in other cases and other primitive
// types beside it), SourcedRef::Sync 0x2b1fb0, the range release 0x146670, the maps. The iterators: the index lists'
// cursors answer At(n) from tables of 16-bit values (0xffff and 0x8000 among them) with junk upper bytes; the vector
// iterators keep a place and a list tag: IsEqual compares both (junk upper bytes), Get writes the 3 words (random bits)
// through the hidden out, Next moves, Clone hands a chosen fake (a clone, the cursor itself) at the same place. The
// cursors may start past the beginning (Sync's clone), the counts are 0-7, the lot rectangle's corner count equals the
// count, 4 or neither (wrapping values), index counts 0-7 (not multiples of 3 too), the last subset 0-2. Compared: the
// result byte, the event log (every builder call with the 3 float words or the name's text, every iterator call,
// releases in order), every fake's count and words.
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "sg_lot_imposter_display_fakes.h"
#include "ts_services_fixture.h"

#include "game/game.h"
#include "rz/cRZString.h"
#include "sg/SGUtilities.h"
#include "sg/cIndexedIterator.h"
#include "sg/cLotImposterDisplay.h"

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <random>
#include <string>

namespace lotimpgeo_test {

using namespace svcfx;
using namespace lotimpdisp_test;
using nTSSG::cLotImposterDisplay;
using Disp = cLotImposterDisplay;

// ---- FirstShapeOfSubtree / ContainerOfSubtree ----
constexpr unsigned kWalkNodes = 4;
enum : unsigned {
    sNode0 = 0, sKid0 = sNode0 + kWalkNodes, sShape0 = sKid0 + kWalkNodes, sFace = sShape0 + 2, sObject, sContainer, sOther,
    sStart, // the node handed in
};
static_assert(sStart < kFakes);
enum : uint32_t { evShapeRef = 0x5700, evHas, evCount, evShapes };

struct ShapeWorld {
    unsigned start = 0;                   // what 0xaeba70 gives: a walk node, or kWalkNodes for null
    uint32_t has[kWalkNodes] = {};        // slot 52: bit i the answer to the i-th call (4 calls at most, then false)
    uint32_t counts[kWalkNodes][3] = {};  // slot 98: per call (the last repeats)
    uint32_t kidAnswer[kWalkNodes] = {};  // kid k's QueryInterface answer
    unsigned kidHands[kWalkNodes] = {};   // the walk node kid k writes (kWalkNodes: none)
    unsigned listSize[kWalkNodes] = {};   // slot 93's entries
    unsigned listShape[kWalkNodes][2] = {}; // each entry: shape 0 / 1, or 2 for null
    uint32_t shapeAnswer[2] = {};
    bool shapeHands[2] = {};
    bool hasObject = false;               // the face's slot 50
    bool objectWrites = false;            // the object's slot 39
    uint32_t highBits = 0;                // slot 52's upper bytes
};
ShapeWorld gSw;
unsigned gHasCalls[kWalkNodes], gCountCalls[kWalkNodes];
void *gWalkVT[kWalkNodes][160];
uint32_t gShapeList[kWalkNodes][3]; // the lists slot 93 points into (the first entry always there)

unsigned NodeIndex(const Obj *self) { return unsigned(self - &F(sNode0)); }

uint32_t WalkHas(Obj *self, uint32_t *) // slot 52
{
    const unsigned k = NodeIndex(self);
    const unsigned call = gHasCalls[k]++;
    const uint32_t bit = call < 4 ? gSw.has[k] >> call & 1 : 0;
    return bit | gSw.highBits;
}
uint32_t __fastcall WalkCount(Obj *self, void *) // slot 98
{
    const unsigned k = NodeIndex(self);
    const unsigned call = gCountCalls[k]++;
    Ev(evCount), Ev(self->id);
    return gSw.counts[k][call < 3 ? call : 2];
}
uint32_t WalkShapes(Obj *self, uint32_t *a) // slot 93 (hidden out)
{
    const unsigned k = NodeIndex(self);
    auto *range = reinterpret_cast<uint32_t *>(uintptr_t(a[0]));
    Ev(evShapes);
    range[0] = P(&gShapeList[k][0]);
    range[1] = P(&gShapeList[k][2]); // a place other than the first (the walk reads the first)
    range[2] = P(&gShapeList[k][gSw.listSize[k]]);
    return a[0];
}
uint32_t KidQuery(Obj *self, uint32_t *a) // a kid's QueryInterface (iid, &out)
{
    const unsigned k = unsigned(self - &F(sKid0));
    if (gSw.kidHands[k] < kWalkNodes) HandOutFake(a[1], sNode0 + gSw.kidHands[k]);
    return gSw.kidAnswer[k];
}
uint32_t ShapeQuery(Obj *self, uint32_t *a) // a shape's QueryInterface (iid, out)
{
    const unsigned k = unsigned(self - &F(sShape0));
    if (gSw.shapeHands[k]) HandOutFake(a[1], sFace);
    return gSw.shapeAnswer[k];
}
uint32_t ObjectTakes(Obj *, uint32_t *a) // the object's slot 39 (out)
{
    if (gSw.objectWrites) HandOutFake(a[0], sContainer);
    return 0;
}
uint32_t __cdecl StandShapeRef(void *node) // 0xaeba70
{
    Ev(evShapeRef), Ev(Norm(P(node)));
    return gSw.start < kWalkNodes ? P(&F(sNode0 + gSw.start)) : 0;
}

ShapeWorld DrawShapes(std::mt19937 &gen, bool container)
{
    auto draw = [&](uint32_t n) { return uint32_t(gen() % n); };
    static const uint32_t kCounts[] = {0, 1, 2, 0xffffffffu, 0x80000000u, 0x100u, 0x7fffffffu};
    static const uint32_t kAnswers[] = {0, 1, 0x100, 0x101, 0xffffff00u};
    static const uint32_t kHigh[] = {0, 0x100, 0xffffff00u, 0x5a5a5a00u};
    ShapeWorld w;
    w.start = draw(6) == 0 ? kWalkNodes : draw(kWalkNodes);
    for (unsigned k = 0; k < kWalkNodes; ++k) {
        w.has[k] = draw(3) == 0 ? 0 : draw(16);
        for (uint32_t &c : w.counts[k]) c = draw(3) == 0 ? 0 : kCounts[draw(7)];
        w.kidAnswer[k] = kAnswers[draw(5)];
        // A true answer always hands a node (the null case faults: ORIGINAL-BUG); a false one may hand one too.
        const bool answerTrue = (w.kidAnswer[k] & 0xff) != 0;
        w.kidHands[k] = answerTrue || draw(3) == 0 ? (draw(3) == 0 ? k : draw(kWalkNodes)) : kWalkNodes;
        w.listSize[k] = draw(3);
        for (unsigned &s : w.listShape[k]) s = draw(4) == 0 ? 2 : draw(2);
    }
    for (unsigned k = 0; k < 2; ++k) {
        w.shapeAnswer[k] = kAnswers[draw(5)];
        // ContainerOfSubtree: a true answer writes the face (else FillGeometryContainer is given null and faults).
        w.shapeHands[k] = container && (w.shapeAnswer[k] & 0xff) ? true : draw(3) != 0;
    }
    w.hasObject = draw(4) != 0;
    w.objectWrites = draw(4) != 0;
    w.highBits = kHigh[draw(4)];
    return w;
}

void BeginShapes(const ShapeWorld &w)
{
    ResetAll();
    gEv.reserve(1 << 12);
    gSw = w;
    for (unsigned k = 0; k < kWalkNodes; ++k) {
        gHasCalls[k] = gCountCalls[k] = 0;
        Obj &n = F(sNode0 + k);
        n.Set(52, 0, 0u, &WalkHas);
        n.Set(40, 0, P(&F(sKid0 + k)));
        n.Set(93, "x", 0u, &WalkShapes);
        for (unsigned i = 0; i < 160; ++i) gWalkVT[k][i] = i < kSlots ? n.table[i] : nullptr;
        gWalkVT[k][98] = reinterpret_cast<void *>(&WalkCount);
        n.vt = gWalkVT[k];
        F(sKid0 + k).Set(0, "dp", 0u, &KidQuery);
        for (unsigned i = 0; i < 2; ++i) {
            const unsigned s = w.listShape[k][i];
            gShapeList[k][i] = s < 2 ? P(&F(sShape0 + s)) : 0;
        }
        gShapeList[k][2] = 0;
        AddRange(gShapeList[k], sizeof(gShapeList[k]), 0xd7000000u + (k << 16));
    }
    for (unsigned k = 0; k < 2; ++k) F(sShape0 + k).Set(0, "dp", 0u, &ShapeQuery);
    F(sFace).Set(50, 0, w.hasObject ? P(&F(sObject)) : 0u);
    F(sObject).Set(39, "p", 0u, &ObjectTakes);
}

Blob EndShapes(uint32_t result, uint32_t out)
{
    Ev(NormOut(out));
    for (unsigned k = 0; k < kWalkNodes; ++k) Ev(gHasCalls[k]), Ev(gCountCalls[k]);
    Blob b = Take(result);
    CaptureFakes(b);
    return b;
}

using ShapeFn = bool(__cdecl *)(void *, void *);

// direct: FirstShapeOfNode 0x3bc690, handed the walk node itself (or null) rather than a node to look one up from.
void RunShapes(difftest::Context &ctx, bool container, uint32_t rva, ShapeFn ours, uint32_t salt, const char *what,
               bool direct = false)
{
    shape::StandIn shapeRef(0xaeba70, &nGZSceneGraph::ShapeRefOfNodeOrSubtree, &StandShapeRef);
    const auto original = ctx.Original<ShapeFn>(rva);
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + salt);
        const ShapeWorld w = DrawShapes(gen, container);
        const unsigned outStart = gen() % 3; // the out word: the sentinel, null, or a fake (overwritten uncounted)
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            BeginShapes(w);
            uint32_t out = outStart == 0 ? 0x5e5e5e5eu : outStart == 1 ? 0u : P(&F(sOther));
            ctx.Mark(side ? "ours" : "original");
            void *const node = !direct ? static_cast<void *>(&F(sStart))
                               : w.start < kWalkNodes ? static_cast<void *>(&F(sNode0 + w.start)) : nullptr;
            const uint32_t result = uint32_t(side == 0 ? original(node, &out) : ours(node, &out)) & 0xff;
            outcome[side] = EndShapes(result, out);
        }
        if (!Same(ctx, outcome[0], outcome[1], what, seed)) return;
    }
}

// ---- BuildTerrainShape ----
enum : unsigned {
    tFramework = 0, tLot, tShadow, tSubtree, tNode, tMesh, tMeshUnknown, tBounds, tBoundsUnknown, tShape, tContainer,
    tIndices, tPositionAliases, tNormalAliases, tIndexBegin, tIndexEnd, tV0Cursor, tV0Begin, tV0End, tV1Cursor, tV1Begin,
    tV1End, tCloneA, tCloneB,
};
static_assert(tCloneB < kFakes && tFramework == 0);
enum : uint32_t { evContainer = 0x5800, evFind, evLinked, evBind, evSprintf, evVector, evName };

constexpr unsigned kGroups = 3;
struct TerrainWorld {
    bool noSubtree = false, noNode = false, noMesh = false, noBounds = false;
    uint32_t containerAnswer = 0;
    bool containerWrites = false;
    unsigned groups = 1;
    uint32_t info[kGroups][7] = {};       // slot 45's words (+0x14 the name)
    uint32_t positionAt = 0, normalAt = 0; // FindLinkedElementPosition's answers
    uint32_t indexTable[16] = {};          // the index list's At (mod 16)
    uint32_t aliasTable[2][8] = {};        // the alias lists' At (mod 8)
    uint32_t atHigh = 0;                   // At's upper bytes
    uint32_t vecLength[2] = {}, vecStart[2] = {}; // the vector ranges: end place, the cursor's first place
    uint32_t vecWords[2][8][3] = {};       // Get's words by place (mod 8)
    unsigned cursorClone = tCloneA;        // what v0's cursor's Clone hands (CountVectors)
    unsigned beginClone[2] = {tCloneB, tCloneA}; // what each begin's Clone hands (Sync)
    bool indexBeginNull = false;
    int32_t rect[4] = {};
    uint32_t lastSubset = 0;
    uint32_t highBits = 0;                 // IsEqual's upper bytes
};
TerrainWorld gTw;
unsigned gLinkedCalls;
const char *const kGroupNames[] = {"terrain", "TERRAIN", "Terrain", "terrains", "water", ""};
int32_t gMeshVbtable[2], gBoundsVbtable[2];

uint32_t Quiet(Obj *, uint32_t *) { return 0; }
uint32_t TerrainCreate(Obj *, uint32_t *a) // the framework's slot 3 (class, iid, &out)
{
    auto *out = reinterpret_cast<void **>(uintptr_t(a[2]));
    switch (a[0]) {
    case 0x7ba3838c: if (!gTw.noNode) HandOutFake(a[2], tNode); break;
    case 0x9bffc10d:
        if (!gTw.noMesh) *out = &F(tMesh), ++F(tMeshUnknown).refs;
        break;
    case 0x1cfeceb8:
        if (!gTw.noBounds) *out = &F(tBounds), ++F(tBoundsUnknown).refs;
        break;
    case 0xfc6eb1f7: HandOutFake(a[2], tShape); break;
    default: break;
    }
    return 1;
}
uint32_t LotRect(Obj *self, uint32_t *a) // the lot's slot 13 (&rect)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), self->value, 16);
    return a[0];
}
uint32_t LogVector(Obj *, uint32_t *a) // the mesh builder's slots 9 / 10 (point)
{
    const auto *v = reinterpret_cast<const uint32_t *>(uintptr_t(a[0]));
    Ev(evVector), Ev(v[0]), Ev(v[1]), Ev(v[2]);
    return 0;
}
uint32_t LogName(Obj *, uint32_t *a) // the mesh builder's slot 27 (name)
{
    Ev(evName), Ev(Hash(Text(a[0])));
    return 0;
}
uint32_t CountGroups(Obj *, uint32_t *) { return gTw.groups; } // the container's slot 44
uint32_t GroupInfo(Obj *, uint32_t *a) // slot 45 (out, i): the 0x1c bytes
{
    const uint32_t i = a[1] % kGroups;
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), gTw.info[i], 0x1c);
    return a[0];
}
void WriteRange(uint32_t at, unsigned cursor, unsigned begin, unsigned end)
{
    auto *range = reinterpret_cast<uint32_t *>(uintptr_t(at));
    range[0] = P(&F(cursor)), ++F(cursor).refs;
    range[1] = begin < kFakes ? P(&F(begin)) : 0;
    if (begin < kFakes) ++F(begin).refs;
    range[2] = P(&F(end)), ++F(end).refs;
}
uint32_t VertexIndices(Obj *, uint32_t *a) // slot 46 (out, group index)
{
    WriteRange(a[0], tIndices, gTw.indexBeginNull ? kFakes : tIndexBegin, tIndexEnd);
    return a[0];
}
uint32_t LinkageAliases(Obj *, uint32_t *a) // slot 42 (out, link index, which)
{
    WriteRange(a[0], a[2] ? tNormalAliases : tPositionAliases, gTw.indexBeginNull ? kFakes : tIndexBegin, tIndexEnd);
    return a[0];
}
// The index lists' cursors: value[0] the table (0 the indices, 1 / 2 the aliases).
uint32_t ListAt(Obj *self, uint32_t *a) // slot 9 (n)
{
    const uint32_t v = self->value[0] == 0 ? gTw.indexTable[a[0] % 16] : gTw.aliasTable[self->value[0] - 1][a[0] % 8];
    return (v & 0xffff) | gTw.atHigh << 16;
}
// The vector iterators: value[0] the place, value[1] the list (0 positions, 1 normals), value[2] what Clone hands.
uint32_t VecEqual(Obj *self, uint32_t *a) // slot 4 (other)
{
    const auto *other = reinterpret_cast<const Obj *>(uintptr_t(a[0]));
    return (self->value[0] == other->value[0] && self->value[1] == other->value[1] ? 1u : 0u) | gTw.highBits;
}
uint32_t VecGet(Obj *self, uint32_t *a) // slot 5 (hidden out)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), gTw.vecWords[self->value[1] & 1][self->value[0] % 8], 12);
    return a[0];
}
uint32_t VecNext(Obj *self, uint32_t *) { return ++self->value[0], 0; } // slot 6
uint32_t VecClone(Obj *self, uint32_t *) // slot 3: uncounted
{
    Obj &c = F(self->value[2]);
    if (&c != self) c.value[0] = self->value[0], c.value[1] = self->value[1];
    return P(&c);
}
// Stand-ins.
uint32_t __cdecl StandContainer(void *node, void **out) // 0x3bbb30
{
    Ev(evContainer), Ev(Norm(P(node)));
    if (gTw.containerWrites) HandOutFake(P(out), tContainer);
    return gTw.containerAnswer;
}
uint32_t __cdecl StandFind(void *container, uint32_t linkage, uint32_t identity, uint32_t repetition, uint32_t format)
{
    Ev(evFind), Ev(Norm(P(container))), Ev(linkage), Ev(identity), Ev(repetition), Ev(format);
    return identity == 0x5b830781 ? gTw.positionAt : gTw.normalAt;
}
void *__cdecl StandLinked(uint32_t *out, void *container, uint32_t linkage, uint32_t position) // 0xaee9f0
{
    const unsigned k = gLinkedCalls++ & 1;
    Ev(evLinked), Ev(Norm(P(container))), Ev(linkage), Ev(position);
    WriteRange(P(out), k ? tV1Cursor : tV0Cursor, k ? tV1Begin : tV0Begin, k ? tV1End : tV0End);
    return out;
}
void __cdecl StandBind(const char *name, void *builder, void *part) // 0xaed340
{
    Ev(evBind), Ev(Hash(name)), Ev(Norm(P(builder))), Ev(Norm(P(part)));
}
cRZString *__cdecl StandSprintf(cRZString *self, const char *fmt, ...)
{
    char text[64];
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(text, sizeof(text), fmt, args);
    va_end(args);
    Ev(evSprintf), Ev(Hash(fmt)), Ev(Hash(text));
    self->mString = text;
    return self;
}

// The image's material name (a cRZString static the unpacked image has zeroed).
struct MaterialName {
    static constexpr uint32_t kAt = 0x10d90c8;
    uint8_t saved[32];
    MaterialName()
    {
        std::memcpy(saved, GameAddress<void>(kAt), 32);
        GameAddress<cRZString>(kAt)->Construct("nhoodTerrainLightingMaterialImposter");
    }
    ~MaterialName()
    {
        GameAddress<cRZString>(kAt)->Destruct();
        std::memcpy(GameAddress<void>(kAt), saved, 32);
    }
};

TerrainWorld DrawTerrain(std::mt19937 &gen)
{
    auto draw = [&](uint32_t n) { return uint32_t(gen() % n); };
    static const uint32_t kAnswers[] = {0, 1, 0x100, 0x101, 0xffffff00u};
    static const uint32_t kHigh[] = {0, 0x100, 0xffffff00u, 0x5a5a5a00u};
    static const uint32_t kCounts[] = {0, 1, 2, 3, 4, 6, 7};
    static const uint16_t kWide[] = {0xffff, 0x8000, 0x7fff, 0x100};
    TerrainWorld w;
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
    w.positionAt = draw(4) ? draw(4) : 0xffffffffu;
    w.normalAt = draw(4) ? draw(4) : 0xffffffffu;
    for (uint32_t &v : w.indexTable) v = draw(6) ? draw(8) : kWide[draw(4)];
    for (auto &table : w.aliasTable)
        for (uint32_t &v : table) v = draw(6) ? draw(10) : kWide[draw(4)];
    w.atHigh = draw(2) ? 0 : uint32_t(gen()) & 0xffff;
    for (unsigned k = 0; k < 2; ++k) {
        w.vecLength[k] = draw(8);
        w.vecStart[k] = draw(3) ? 0 : draw(w.vecLength[k] + 1);
        for (auto &v : w.vecWords[k])
            for (uint32_t &word : v) word = uint32_t(gen());
    }
    static const unsigned kClones[] = {tCloneA, tCloneB};
    w.cursorClone = kClones[draw(2)];
    w.beginClone[0] = draw(4) ? tCloneB : draw(2) ? tCloneA : tV0Cursor;
    w.beginClone[1] = draw(4) ? tCloneA : draw(2) ? tCloneB : tV1Cursor;
    w.indexBeginNull = draw(8) == 0;
    // The rectangle: its corner count the position count, 4, or anything (wrapping too).
    const uint32_t count = w.vecLength[0] - w.vecStart[0];
    const int32_t x0 = int32_t(draw(5)) - 2, y0 = int32_t(draw(5)) - 2;
    switch (draw(4)) {
    case 0: { // (y1 - y0 + 1) * (x1 - x0 + 1) == count
        const uint32_t width = count == 0 ? 0 : count % 2 == 0 && draw(2) ? 2 : 1;
        const uint32_t depth = width ? count / width : draw(3);
        w.rect[0] = x0, w.rect[2] = x0 + int32_t(width) - 1;
        w.rect[1] = y0, w.rect[3] = y0 + int32_t(depth) - 1;
        break;
    }
    case 1: // four corners
        w.rect[0] = x0, w.rect[2] = x0 + (draw(2) ? 1 : 3);
        w.rect[1] = y0, w.rect[3] = y0 + (w.rect[2] - x0 == 1 ? 1 : 0);
        break;
    case 2: { // wrapping: 0x10000 * 0x10000 corners
        w.rect[0] = 0, w.rect[2] = 0xffff, w.rect[1] = draw(2) ? 0 : int32_t(0x80000000u), w.rect[3] = w.rect[1] + 0xffff;
        break;
    }
    default:
        for (int32_t &r : w.rect) r = draw(3) ? int32_t(draw(9)) - 4 : int32_t(gen());
        break;
    }
    w.lastSubset = draw(3);
    w.highBits = kHigh[draw(4)];
    return w;
}

void SetIterator(unsigned f, uint32_t place, uint32_t list, unsigned clone)
{
    Obj &it = F(f);
    it.Set(3, 0, 0u, &VecClone);
    it.Set(4, "p", 0u, &VecEqual);
    it.Set(5, "x", 0u, &VecGet);
    it.Set(6, 0, 0u, &VecNext);
    it.value[0] = place, it.value[1] = list, it.value[2] = clone;
    it.Values("ddd");
}

void BeginTerrain(const TerrainWorld &w, uint8_t *entry)
{
    ResetAll();
    gEv.reserve(1 << 14);
    gTw = w;
    gLinkedCalls = 0;
    F(tFramework).Set(3, "ddp", 0u, &TerrainCreate);
    F(tLot).Set(13, "x", 0u, &LotRect);
    std::memcpy(F(tLot).value, w.rect, 16);
    F(tLot).Values("dddd");
    F(tShadow).Set(94, "p", 0u);
    F(tNode).Set(32, "p", 0u);
    // The builders: the face's table on the fake, the id word their vbptr (entry 1: the offset to the cIGZUnknown fake).
    Obj &mesh = F(tMesh);
    mesh.Set(0, "d", 0u);
    mesh.Set(1, 0, 0u, &Quiet); // Finish (not AddRef: the face's slot 1)
    mesh.Set(9, "x", 0u, &LogVector);
    mesh.Set(10, "x", 0u, &LogVector);
    mesh.Set(27, "x", 0u, &LogName);
    mesh.Set(28, 0, 0u);
    mesh.Set(29, 0, 0u);
    mesh.Set(35, "d", 0u);
    mesh.Set(36, "d", 0u);
    gMeshVbtable[0] = -4;
    gMeshVbtable[1] = int32_t(P(&F(tMeshUnknown)) - P(&mesh.id));
    mesh.id = P(gMeshVbtable);
    gBoundsVbtable[0] = -4;
    gBoundsVbtable[1] = int32_t(P(&F(tBoundsUnknown)) - P(&F(tBounds).id));
    F(tBounds).id = P(gBoundsVbtable);
    F(tShape).Set(41, "pd", 0u);
    Obj &c = F(tContainer);
    c.Set(44, 0, 0u, &CountGroups);
    c.Set(45, "pd", 0u, &GroupInfo);
    c.Set(46, "pd", 0u, &VertexIndices);
    c.Set(42, "pdd", 0u, &LinkageAliases);
    for (unsigned k = 0; k < 3; ++k) {
        Obj &list = F(tIndices + k);
        list.Set(9, "d", 0u, &ListAt);
        list.value[0] = k;
        list.Values("d");
    }
    SetIterator(tV0Cursor, w.vecStart[0], 0, w.cursorClone);
    SetIterator(tV0Begin, 0, 0, w.beginClone[0]);
    SetIterator(tV0End, w.vecLength[0], 0, tCloneA);
    SetIterator(tV1Cursor, w.vecStart[1], 1, tCloneA);
    SetIterator(tV1Begin, 0, 1, w.beginClone[1]);
    SetIterator(tV1End, w.vecLength[1], 1, tCloneA);
    SetIterator(tCloneA, 0, 0, tCloneA);
    SetIterator(tCloneB, 0, 0, tCloneB);
    // The entry: refs[0] the lot, refs[2] the shadow node, refs[3] the subtree; the other words a pattern.
    for (uint32_t i = 0; i < 0x40; ++i) entry[i] = uint8_t(i * 37 + 11);
    const uint32_t refs[6] = {P(&F(tLot)), 0, P(&F(tShadow)), w.noSubtree ? 0u : P(&F(tSubtree)), 0, 0};
    std::memcpy(entry, refs, sizeof(refs));
}

Blob EndTerrain(uint32_t result, const uint8_t *entry)
{
    Ev(gLinkedCalls);
    Blob b = Take(result);
    for (uint32_t off = 0; off < 0x18; off += 4) {
        uint32_t w;
        std::memcpy(&w, entry + off, 4);
        b.push_back(Norm(w));
    }
    for (uint32_t off = 0x18; off < 0x40; ++off) b.push_back(entry[off]);
    CaptureFakes(b);
    return b;
}

} // namespace lotimpgeo_test

using namespace lotimpgeo_test;

DIFF_TEST(LotImposterDisplay_FirstShape, 0x3bc4d0)
{
    RunShapes(ctx, false, 0x3bc4d0, reinterpret_cast<ShapeFn>(&nTSSG::FirstShapeOfSubtree), 0x3bc4d0u, "first shape");
}

// Lane 261113f: the uncounted walk from the node itself (the world above; the start node handed in directly).
DIFF_TEST(LotImposterDisplay_FirstShapeOfNode, 0x3bc690)
{
    RunShapes(ctx, false, 0x3bc690, reinterpret_cast<ShapeFn>(&nTSSG::FirstShapeOfNode), 0x3bc690u, "first shape of node",
              true);
}

DIFF_TEST(LotImposterDisplay_ContainerOfSubtree, 0x3bbb30)
{
    RunShapes(ctx, true, 0x3bbb30, reinterpret_cast<ShapeFn>(&nTSSG::ContainerOfSubtree), 0x3bbb30u, "container");
}

DIFF_TEST(LotImposterDisplay_BuildTerrainShape, 0x2aff70)
{
    AllocatorScope allocator;
    Globals globals;
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    shape::StandIn container(0x3bbb30, &nTSSG::ContainerOfSubtree, &StandContainer);
    shape::StandIn find(0xaedfa0, &nGZSceneGraph::FindLinkedElementPosition, &StandFind);
    shape::StandIn linked(0xaee9f0, &nGZSceneGraph::LinkedVectors3, &StandLinked);
    shape::StandIn bind(0xaed340, &nGZSceneGraph::BindNamedBuilderItems, &StandBind);
    shape::StandIn sprintfStand(0x1ad6f7, shape::OurVirtualBody<cRZString>(&cRZString::Sprintf), &StandSprintf);
    MaterialName material;
    using Fn = bool(__stdcall *)(void *, uint32_t);
    const auto original = ctx.Original<Fn>(0x2aff70);
    alignas(4) uint8_t entry[0x40];
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        std::mt19937 gen(seed * 40503u + 0x2aff70u);
        const TerrainWorld w = DrawTerrain(gen);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            BeginTerrain(w, entry);
            ctx.Mark(side ? "ours" : "original");
            const uint32_t result =
                uint32_t(side == 0 ? original(entry, w.lastSubset)
                                   : Disp::BuildTerrainShape(reinterpret_cast<nTSSG::LotEntry *>(entry), w.lastSubset)) &
                0xff;
            outcome[side] = EndTerrain(result, entry);
        }
        if (!Same(ctx, outcome[0], outcome[1], "terrain", seed)) return;
    }
}
