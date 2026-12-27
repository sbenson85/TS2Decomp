// Differential tests for row LT2c3b of nTSSG::cLotImposterDisplay (lane 261112j): the cached cTSSGSystem getter
// GetCachedStateService 0x211da3 and its acquire SgSystemRef::Acquire 0x20dcdb (src/sg/SgSystemService.size.cpp),
// each original at its RVA against ours on recording fakes (tests/ts_services_fixture.h, helpers shared in
// tests/sg_lot_imposter_display_fakes.h).
//
// LotImposterDisplay_SgSystemAcquire / _GetCachedStateService: the framework service (RZFramework's cell 0x10c9378) is
// a fake or null; its slot 5 (first id, second id, &out) logs the ids and writes the system fake (counted), null, or nothing,
// and answers with junk. The getter's cell 0x10cc458 starts null or holding another fake; the getter runs once or twice.
// Compared: the result (as a fake or the local's place), the word / the cell, the event log (every call with its
// arguments, releases included), every fake's count.
//
// LotImposterDisplay_BuildLot (0x2af4d0, row LT2c3b): the display (its m3d set or clear) rebuilds an entry whose refs
// start holding fakes (refs[0] the lot itself or another) for a lot fake (or none). The director framework's slot 3
// hands out by class: the creator (0x4d892b0b, or nothing), the two groups (0xe519c933), the imposter node (0x65246462,
// with a yes or a no) and the shadow (0x65245517); every out-pointer is logged as its entry word or a local. The app
// (cell 0x10cc288) gives the weather source (slot 33: none, off, on with a high bit, or a slot 31 that is 1 only in its
// low byte). The creator takes the lot or not and gives the tree or null. The tree (slot 42 a cChildRange of its first
// child, 12 bytes written; 52 whether it has any; 46 removes the first) holds three children of seed-chosen kinds: a
// shape (0xa516cd10, shape A or B; one always, as the original faults without), a group face (0xe519c92c), a first child
// whose group face is asked for (present or not), or neither; the group's slot 26 name is null, holds "SWX" (any case,
// anywhere), names a tree or neither. The tree's slot 62 resource writes a 16-byte key (slot 22, returned), which the
// persist system's (cell 0x10faf6c) slot 3 manager's slot 10 is logged reading. Without a tree, the cTSSGSystem (cell
// 0x10cc458, or none) gives a builder or null (slot 40); its slot 13 is logged with the lot's 16-byte rectangle (as the
// lot's slot 13 wrote it), which static name (by the part's slot 8) and the out word, and builds or not; the built node
// answers the imposter face or not. Stand-ins on both sides: MergeShapes (logs the node, merges or not by seed),
// GroupChildren, SetLayerTagInTree, SetLayerBitsInTree (log their arguments; each fails the test for a null node, which the
// real ones fault on) and RenderGroupRegistry (a fake whose slot 3 logs the name's hash and answers a bit past 31).
// HasTree and cRZString::Find run for real. Compared: the result's byte, the entry's 16 words, the event log (every call
// with its arguments, releases and framework fetches included), every fake's count.
#include "code_patch.h"
#include "difftest.h"
#include "sg_lot_imposter_display_fakes.h"
#include "ts_services_fixture.h"

#include "game/game.h"
#include "sg/SGUtilities.h"
#include "sg/cLotImposterDisplay.h"
#include "sg/cRenderGroupNameIterator.h"

#include <cstdint>
#include <cstring>

namespace lotimpnode_test {

using namespace svcfx;
using namespace lotimpdisp_test;

enum : unsigned { bFw = 0, bSys, bOld };
constexpr uint32_t kFrameworkCell = 0x10c9378, kSgCell = 0x10cc458;

unsigned gWrite = 0; // 0: the system fake, 1: null, 2: nothing
uint32_t ServiceQuery(Obj *, uint32_t *a) // slot 5 (first, second, &out)
{
    if (gWrite == 0) HandOutFake(a[2], bSys);
    else if (gWrite == 1) *reinterpret_cast<uint32_t *>(uintptr_t(a[2])) = 0;
    return 0xa5a5a500u | gWrite;
}

void BeginService(Globals &globals, bool service, unsigned write)
{
    ResetAll();
    gWrite = write;
    F(bFw).Set(5, "ddp", 0u, &ServiceQuery);
    globals.Set(kFrameworkCell, service ? &F(bFw) : nullptr);
}

// ---- BuildLot ----
enum : unsigned {
    dFw = 0, sLot, sPart, sApp, sW, sCreator, sTree, sKidA, sKidB, sKidC, sShapeA, sShapeB, sGrp, sFc, sGroup1, sGroup2,
    sRes, sPersist, sMgr, sSg, sBuilder, sOut, sNode1, sShadow
};
static_assert(sShadow < kFakes);
constexpr uint32_t kAppCellRva = 0x10cc288, kPersistCellRva = 0x10faf6c;
constexpr uint32_t kModelA = 0x10d8f88, kModelB = 0x10d8f68;

enum : unsigned { kidShape, kidGroup, kidFirstChild, kidFirstNull, kidNothing, kidKinds };

struct BuildWorld {
    bool lotNull = false, sameLot = false, m3d = false;
    unsigned creator = 0;   // 0 none, 1 takes the lot, 2 declines
    bool tree = false;
    unsigned weather = 0;   // 0 no source, 1 off, 2 on (high bit), 3 slot 31 is 1 but nothing, 4 slot 31 0x101
    unsigned kid[3] = {}, shape[3] = {};
    unsigned name = 0;
    bool fcAnswers = false, merge1 = false, merge2 = false, imposterOk = false;
    unsigned sg = 0;        // 0 none, 1 no builder, 2 builder
    bool buildOk = false, outFace = false;
    uint32_t kind = 1, bit = 37;
    bool old[6] = {};
};

const char *const kNames[] = {nullptr, "lotSWX01abc", "swxbig", "oaktree", "rock", "xSWXy", "TREEtop"};
constexpr unsigned kNameCount = sizeof(kNames) / sizeof(kNames[0]);

BuildWorld gWorld;
uint32_t *gEntry = nullptr;
unsigned gGroups = 0;
Obj *gKids[3] = {};
unsigned gKidCount = 0;
bool gBad = false;

uint32_t Where(uint32_t at) // an out-pointer: its entry word (by offset) or a local
{
    const uint32_t base = P(gEntry);
    return at >= base && at < base + 0x40 ? 0x10000u + (at - base) : 0xffffu;
}

unsigned KidIndex(const Obj *self) { return self == &F(sKidA) ? 0 : self == &F(sKidB) ? 1 : 2; }

void WriteRange(uint32_t at, const Obj *first) // a cChildRange (cursor, begin, end) at `at`
{
    auto *const range = reinterpret_cast<uint32_t *>(uintptr_t(at));
    range[0] = P(first), range[1] = P(first), range[2] = 0x0e0e0e0e;
}

uint32_t FwCreate(Obj *, uint32_t *a) // slot 3 (class, iid, &out)
{
    Ev(Where(a[2]));
    switch (a[0]) {
    case 0x4d892b0b:
        if (gWorld.creator) HandOutFake(a[2], sCreator);
        return 0xa5a5a501;
    case 0xe519c933: HandOutFake(a[2], gGroups++ == 0 ? sGroup1 : sGroup2); return 0xa5a5a501;
    case 0x65246462:
        if (!gWorld.imposterOk) return 0xa5a5a500;
        HandOutFake(a[2], sNode1);
        return 0xa5a5a501;
    case 0x65245517: HandOutFake(a[2], sShadow); return 0xa5a5a501;
    default: Ev(0xbad1); return 0;
    }
}

uint32_t LotPlace(Obj *, uint32_t *a) // lot slot 10 (&x, &y)
{
    Ev(Where(a[0])), Ev(Where(a[1]));
    *reinterpret_cast<int32_t *>(uintptr_t(a[0])) = 0x1818;
    *reinterpret_cast<int32_t *>(uintptr_t(a[1])) = -0x1c1c;
    return 0x77;
}

uint32_t LotRect(Obj *, uint32_t *a) // lot slot 13 (&rect): 16 bytes
{
    Ev(Where(a[0]));
    auto *const rect = reinterpret_cast<int32_t *>(uintptr_t(a[0]));
    rect[0] = 3, rect[1] = -4, rect[2] = 0x55, rect[3] = int32_t(gWorld.kind);
    return 0;
}

uint32_t RegistryBit(Obj *, uint32_t *a) // registry slot 3 (name)
{
    Ev(Hash(Text(a[0])));
    return gWorld.bit;
}

uint32_t TreeRange(Obj *, uint32_t *a) // tree slot 42 (hidden &range)
{
    WriteRange(a[0], gKidCount ? gKids[0] : nullptr);
    return a[0];
}
uint32_t TreeHasKids(Obj *, uint32_t *) { return gKidCount ? 0xa5a5a501 : 0xa5a5a500; }
uint32_t TreeRemove(Obj *, uint32_t *a) // tree slot 46 (child)
{
    if (!gKidCount || a[0] != P(gKids[0])) return Ev(0xbad2), 0;
    gKids[0] = gKids[1], gKids[1] = gKids[2], --gKidCount;
    return 0;
}

uint32_t KidQuery(Obj *self, uint32_t *a) // a child's slot 0 (iid, &out)
{
    Ev(Where(a[1]));
    const unsigned k = KidIndex(self);
    if (a[0] == 0xa516cd10 && gWorld.kid[k] == kidShape) {
        HandOutFake(a[1], gWorld.shape[k] ? sShapeB : sShapeA);
        return 0xa5a5a501;
    }
    if (a[0] == 0xe519c92c && gWorld.kid[k] == kidGroup) {
        HandOutFake(a[1], sGrp);
        return 0xa5a5a501;
    }
    return 0xa5a5a500;
}
uint32_t KidHasKids(Obj *self, uint32_t *)
{
    const unsigned kind = gWorld.kid[KidIndex(self)];
    return kind == kidFirstChild || kind == kidFirstNull ? 0xa5a5a501 : 0xa5a5a500;
}
uint32_t KidRange(Obj *self, uint32_t *a) // a child's slot 42 (hidden &range)
{
    WriteRange(a[0], gWorld.kid[KidIndex(self)] == kidFirstChild ? &F(sFc) : nullptr);
    return a[0];
}
uint32_t FcQuery(Obj *, uint32_t *a) // the grandchild's slot 0 (iid, &out)
{
    Ev(Where(a[1]));
    if (a[0] != 0xe519c92c || !gWorld.fcAnswers) return 0xa5a5a500;
    HandOutFake(a[1], sGrp);
    return 0xa5a5a501;
}
uint32_t GroupName(Obj *, uint32_t *) { return P(kNames[gWorld.name]); }

uint32_t ResourceKey(Obj *, uint32_t *a) // the resource's slot 22 (hidden &key): 16 bytes
{
    auto *const key = reinterpret_cast<uint32_t *>(uintptr_t(a[0]));
    key[0] = 0x6b657931, key[1] = 0x6b657932, key[2] = 0x6b657933, key[3] = 0x6b657934;
    return a[0];
}
uint32_t ManagerTake(Obj *, uint32_t *a) // the manager's slot 10 (key*)
{
    const auto *const key = reinterpret_cast<const uint32_t *>(uintptr_t(a[0]));
    for (int i = 0; i < 4; ++i) Ev(key[i]);
    return 0;
}

uint32_t BuilderBuild(Obj *, uint32_t *a) // slot 13 (&rect, 0.0f, 0, name, &out)
{
    const auto *const rect = reinterpret_cast<const uint32_t *>(uintptr_t(a[0]));
    for (int i = 0; i < 4; ++i) Ev(rect[i]);
    Ev(a[3] == P(GameAddress<void>(kModelA)) ? 1u : a[3] == P(GameAddress<void>(kModelB)) ? 2u : 0xbad3u);
    Ev(Where(a[4]));
    if (!gWorld.buildOk) return 0xa5a5a500;
    HandOutFake(a[4], sOut);
    return 0xa5a5a501;
}
uint32_t LayerName(Obj *, uint32_t *a) { return Ev(Hash(Text(a[0]))), 0; } // the merged node's slot 77 (name)
uint32_t OutQuery(Obj *, uint32_t *a) // the built node's slot 0 (iid, &out)
{
    Ev(Where(a[1]));
    if (a[0] != 0xe51c10f5 || !gWorld.outFace) return 0xa5a5a500;
    HandOutFake(a[1], sNode1);
    return 0xa5a5a501;
}

// ---- stand-ins (both sides) ----
bool __cdecl StandMerge(cIGZUnknown *node, cIGZUnknown **out)
{
    Ev(0x3e01), Ev(Norm(P(node)));
    if (!node) return gBad = true, false;
    const bool first = node == reinterpret_cast<cIGZUnknown *>(&F(sGroup1));
    if (!(first ? gWorld.merge1 : gWorld.merge2)) return false;
    HandOutFake(P(out), first ? sBuilder : sOut);
    return true;
}
void __cdecl StandGroupChildren(cIGZUnknown *node)
{
    Ev(0x3e02), Ev(Norm(P(node)));
    if (!node) gBad = true;
}
void __cdecl StandTag(nGZSceneGraph::cICompositionTreeNode *node, uint32_t tag)
{
    Ev(0x3e03), Ev(Norm(P(node))), Ev(tag);
    if (!node) gBad = true;
}
void __cdecl StandBits(nGZSceneGraph::cICompositionTreeNode *node, uint32_t add, uint32_t remove)
{
    Ev(0x3e04), Ev(Norm(P(node))), Ev(add), Ev(remove);
    if (!node) gBad = true;
}
nGZSceneGraph::cIRenderGroupRegistry *__cdecl StandRegistry()
{
    Ev(0x3e05);
    return reinterpret_cast<nGZSceneGraph::cIRenderGroupRegistry *>(&F(sPart));
}
void OnFramework() { Ev(0x3e06); }

BuildWorld PickWorld(uint32_t seed)
{
    uint32_t r = seed * 2654435761u + 0x9e3779b9u;
    auto pick = [&](uint32_t n) {
        r = r * 1103515245u + 12345u;
        return (r >> 16) % n;
    };
    BuildWorld w;
    w.lotNull = seed == 0;
    w.sameLot = pick(4) == 0;
    w.m3d = pick(2) != 0;
    w.creator = seed % 8 == 1 ? 0 : seed % 8 == 2 ? 2 : 1;
    w.tree = seed % 5 != 3;
    w.weather = pick(5);
    for (unsigned k = 0; k < 3; ++k) w.kid[k] = pick(kidKinds), w.shape[k] = pick(2);
    w.kid[pick(3)] = kidShape; // a shape child always (the original's GroupChildren faults on none)
    w.name = pick(kNameCount);
    w.fcAnswers = pick(3) != 0;
    w.merge1 = pick(2) != 0, w.merge2 = pick(2) != 0;
    w.imposterOk = pick(3) != 0;
    w.sg = pick(3);
    w.buildOk = pick(3) != 0, w.outFace = pick(3) != 0;
    const uint32_t kinds[] = {1, 2, 0x101};
    w.kind = kinds[pick(3)];
    w.bit = pick(2) ? 37 : 3;
    for (bool &o : w.old) o = pick(3) != 0;
    return w;
}

void BeginBuild(Globals &globals, const BuildWorld &w, uint32_t *entry)
{
    ResetAll();
    gWorld = w, gEntry = entry, gGroups = 0, gBad = false;
    gKids[0] = &F(sKidA), gKids[1] = &F(sKidB), gKids[2] = &F(sKidC), gKidCount = 3;
    F(dFw).Set(3, "ddx", 0u, &FwCreate);
    F(sLot).Set(4, "", &F(sPart));
    F(sLot).Set(10, "xx", 0u, &LotPlace);
    F(sLot).Set(13, "x", 0u, &LotRect);
    F(sLot).Set(18, "", 0x1800beefu);
    F(sPart).Set(10, "", 0x24242424u);
    F(sPart).Set(8, "", w.kind);
    F(sPart).Set(3, "x", 0u, &RegistryBit);
    F(sApp).Set(33, "", w.weather ? &F(sW) : nullptr);
    F(sW).Set(31, "", w.weather >= 2 && w.weather <= 3 ? 1u : w.weather == 4 ? 0x101u : 0u);
    F(sW).Set(29, "", w.weather == 2 ? 0x80000001u : w.weather == 1 ? 0x44u : 0u);
    F(sCreator).Set(3, "d", w.creator == 1 ? 0xa5a5a501u : 0xa5a5a500u);
    F(sCreator).Set(5, "", w.tree ? &F(sTree) : nullptr);
    F(sCreator).Set(8, "", 0x12345601u);
    F(sTree).Set(42, "x", 0u, &TreeRange);
    F(sTree).Set(52, "", 0u, &TreeHasKids);
    F(sTree).Set(46, "p", 0u, &TreeRemove);
    F(sTree).Set(45, "p");
    F(sTree).Set(62, "", &F(sRes));
    for (unsigned k = sKidA; k <= sKidC; ++k) {
        F(k).Set(0, "dx", 0u, &KidQuery);
        F(k).Set(52, "", 0u, &KidHasKids);
        F(k).Set(42, "x", 0u, &KidRange);
    }
    F(sFc).Set(0, "dx", 0u, &FcQuery);
    F(sGrp).Set(26, "", 0u, &GroupName);
    F(sGroup1).Set(45, "p");
    F(sGroup2).Set(45, "p");
    F(sRes).Set(22, "x", 0u, &ResourceKey);
    F(sPersist).Set(3, "", &F(sMgr));
    F(sMgr).Set(10, "x", 0u, &ManagerTake);
    F(sSg).Set(40, "", w.sg == 2 ? &F(sBuilder) : nullptr);
    F(sBuilder).Set(13, "xddxx", 0u, &BuilderBuild);
    F(sBuilder).Set(77, "x", 0u, &LayerName);
    F(sOut).Set(29, "dd");
    F(sOut).Set(0, "dx", 0u, &OutQuery);
    F(sNode1).Set(45, "p");
    F(sShadow).Set(29, "dd");
    gFrameworkIndex = dFw;
    gOnDirectorFramework = &OnFramework;
    globals.Set(kAppCellRva, &F(sApp));
    globals.Set(kPersistCellRva, &F(sPersist));
    globals.Set(kSgCell, w.sg ? &F(sSg) : nullptr);
    globals.Set(kFrameworkCell, nullptr);
    // The entry: refs held (counted) or null, every other word a sentinel.
    const unsigned held[6] = {sMgr, sNode1, sShadow, sTree, sFc, sGrp};
    for (unsigned i = 0; i < 6; ++i) {
        const unsigned which = i == 0 && w.sameLot ? sLot : held[i];
        entry[i] = w.old[i] || (i == 0 && w.sameLot) ? P(&F(which)) : 0u;
        if (entry[i]) ++F(which).refs;
    }
    for (unsigned i = 6; i < 16; ++i) entry[i] = 0x5e5e5e5e;
}

} // namespace lotimpnode_test

using namespace lotimpnode_test;

DIFF_TEST(LotImposterDisplay_SgSystemAcquire, 0x20dcdb)
{
    using Disp = nTSSG::SgSystemRef;
    auto acquireO = ctx.Original<void *(__thiscall *)(void *)>(0x20dcdb);
    Globals globals;
    for (uint32_t seed = 0; seed < 2 * 3 * 3; ++seed) {
        const bool service = seed % 2 != 0;
        const unsigned write = seed / 2 % 3, start = seed / 6 % 3; // the word: sentinel, null, a fake
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            BeginService(globals, service, write);
            uint32_t word[2] = {start == 0 ? 0x5e5e5e5eu : start == 1 ? 0u : P(&F(bOld)), 0x77777777u};
            ctx.Mark(side ? "ours" : "original");
            void *const r = side == 0 ? acquireO(word) : reinterpret_cast<Disp *>(word)->Acquire();
            Ev(r == word ? 1u : 0u), Ev(NormOut(word[0])), Ev(word[1]);
            Blob b = Take(0);
            CaptureFakes(b);
            outcome[side] = b;
        }
        if (!Same(ctx, outcome[0], outcome[1], "acquire", seed)) return;
    }
}

DIFF_TEST(LotImposterDisplay_GetCachedStateService, 0x211da3)
{
    auto getO = ctx.Original<void *(__cdecl *)()>(0x211da3);
    Globals globals;
    globals.Set(kSgCell, nullptr); // remembered, restored afterwards
    for (uint32_t seed = 0; seed < 2 * 3 * 2 * 2; ++seed) {
        const bool service = seed % 2 != 0, cached = seed / 6 % 2 != 0, twice = seed / 12 != 0;
        const unsigned write = seed / 2 % 3;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            BeginService(globals, service, write);
            *GameAddress<uint32_t>(kSgCell) = cached ? P(&F(bOld)) : 0u;
            ctx.Mark(side ? "ours" : "original");
            for (int k = 0; k < (twice ? 2 : 1); ++k) {
                void *const r = side == 0 ? getO() : nTSSG::GetCachedStateService();
                Ev(Norm(P(r))), Ev(Norm(*GameAddress<uint32_t>(kSgCell)));
            }
            Blob b = Take(0);
            CaptureFakes(b);
            outcome[side] = b;
        }
        if (!Same(ctx, outcome[0], outcome[1], "getter", seed)) return;
    }
}

namespace lotimpnode_test {
// Runs a getter, catching a fault (the scene getter's system is not checked): the exception code, or 0.
unsigned long GuardedGet(void *(__cdecl *get)(), void **out)
{
    __try {
        *out = get();
        return 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return GetExceptionCode();
    }
}
} // namespace lotimpnode_test

// Lane 261126e: GetCachedSceneManager 0x211ce1. The scene-manager cell 0x10cc460 starts null or holding another fake; the
// framework service is a fake or null, its slot 5 writes the system fake, null or nothing; the system's slot 33 (no
// arguments) answers a word, logged with its receiver. The getter runs once or twice. Without a system both sides fault
// (an access violation, the code compared); the game always has one.
DIFF_TEST(LotImposterDisplay_GetCachedSceneManager, 0x211ce1)
{
    constexpr uint32_t kSceneCell = 0x10cc460;
    auto getO = ctx.Original<void *(__cdecl *)()>(0x211ce1);
    Globals globals;
    globals.Set(kSceneCell, nullptr); // remembered, restored afterwards
    globals.Set(kSgCell, nullptr);    // 0x211da3's cell: not read (the system is acquired anew)
    for (uint32_t seed = 0; seed < 2 * 3 * 2 * 2 * 2; ++seed) {
        const bool service = seed % 2 != 0, cached = seed / 6 % 2 != 0, twice = seed / 12 % 2 != 0;
        const unsigned write = seed / 2 % 3;
        const uint32_t answer = seed / 24 ? 0u : 0x6e5c0068u; // slot 33's word (null too: asked again next time)
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            BeginService(globals, service, write);
            F(bSys).Set(33, "", answer);
            *GameAddress<uint32_t>(kSgCell) = P(&F(bOld)); // must stay unread and unchanged
            *GameAddress<uint32_t>(kSceneCell) = cached ? P(&F(bOld)) : 0u;
            ctx.Mark(side ? "ours" : "original");
            for (int k = 0; k < (twice ? 2 : 1); ++k) {
                void *r = reinterpret_cast<void *>(0x5e5e5e5e);
                const unsigned long fault = GuardedGet(side == 0 ? getO : &nTSSG::GetCachedSceneManager, &r);
                // The result and the cell hold the cached fake (normalised) or slot 33's word / the untouched fill (data).
                const auto word = [&](uint32_t w) { return w == P(&F(bOld)) ? Norm(w) : w; };
                Ev(fault), Ev(word(P(r))), Ev(word(*GameAddress<uint32_t>(kSceneCell))), Ev(word(*GameAddress<uint32_t>(kSgCell)));
                if (fault) break;
            }
            Blob b = Take(0);
            CaptureFakes(b);
            outcome[side] = b;
        }
        if (!Same(ctx, outcome[0], outcome[1], "scene getter", seed)) return;
    }
}

DIFF_TEST(LotImposterDisplay_BuildLot, 0x2af4d0)
{
    using Disp = nTSSG::cLotImposterDisplay;
    auto buildO = ctx.Original<bool(__thiscall *)(void *, void *, void *)>(0x2af4d0);
    Globals globals;
    shape::StandIn merge(0x3bbbc0, &Disp::MergeShapes, &StandMerge);
    shape::StandIn group(0x2b1b40, &Disp::GroupChildren, &StandGroupChildren);
    shape::StandIn tag(0xaeb070, &nGZSceneGraph::SetLayerTagInTree, &StandTag);
    shape::StandIn bits(0xaeb190, &nGZSceneGraph::SetLayerBitsInTree, &StandBits);
    shape::StandIn registry(0xaeb370, &nGZSceneGraph::RenderGroupRegistry, &StandRegistry);
    struct Restore {
        ~Restore() { gOnDirectorFramework = nullptr; }
    } restore;
    for (uint32_t seed = 0; seed < 400; ++seed) {
        const BuildWorld w = PickWorld(seed);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            alignas(8) uint8_t display[Disp::kSize];
            std::memset(display, 0x5e, sizeof(display));
            display[0x3d] = w.m3d ? 1 : 0;
            alignas(8) uint32_t entry[16];
            BeginBuild(globals, w, entry);
            void *const lot = w.lotNull ? nullptr : &F(sLot);
            ctx.Mark(side ? "ours" : "original");
            const bool r = side == 0 ? buildO(display, lot, entry)
                                     : reinterpret_cast<Disp *>(display)->BuildLot(static_cast<cIGZUnknown *>(lot),
                                                                                   reinterpret_cast<nTSSG::LotEntry *>(entry));
            Blob b = Take(uint8_t(r));
            DumpWords(b, entry, sizeof(entry), "ppppppdddddddddd");
            CaptureFakes(b);
            outcome[side] = b;
            if (gBad) return ctx.Fail("seed %u: a stand-in was given a null node (the original faults there)", seed);
        }
        if (!Same(ctx, outcome[0], outcome[1], "build", seed)) return;
    }
}
