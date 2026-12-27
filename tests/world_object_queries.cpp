// Differential tests for the object lookups of nTSWorld's helper module (lane 261126e, src/world/WorldObjectQueries.cpp):
// 0x7e3730 ObjectAtVertex and 0x7e3690 TileObject. Both sides run against recording fakes (tests/ts_services_fixture.h):
// the framework service (game cell 0x10c9378; its slot 5 hands out the world DB fake, null or nothing), the world DB cache
// (0x10cc45c: null, or the world fake already), the app singleton (0x10cc288: a cITSGlobals fake whose slot 26 answers the
// object table fake) and the table, whose slot 29 (id) answers an object fake or null. Every fake call is logged in order
// with its arguments (the vertex and the tile are registered blocks), and the result, the cache cell, a fault's code and
// every fake's reference count are compared.
//
// NARROWED (lane 261209k): TileObject's footprint flag is asked as 0 or 1 only (it asked 0x100 and 2 too). Ours passes a bool
// to the world DB's slot 67 (declared bool); the original pushes the caller's whole dword, and every caller passes 0 or 1
// (db/status/WorldHeights.jsonl 0x7e3690).
#include "difftest.h"
#include "ts_services_fixture.h"

#include "game/game.h"
#include "world/WorldObjectQueries.h"

#include <windows.h>

#include <cstdint>

namespace worldobj_test {

using namespace svcfx;

enum : unsigned { fFw = 0, fWorld, fGlobals, fTable, fObject, fOld };
constexpr uint32_t kFrameworkCell = 0x10c9378, kWorldCell = 0x10cc45c;

unsigned gWrite = 0; // slot 5: 0 the world fake, 1 null, 2 nothing
uint32_t ServiceQuery(Obj *, uint32_t *a) // slot 5 (service id, iid, &out)
{
    if (gWrite == 0) {
        *reinterpret_cast<void **>(uintptr_t(a[2])) = &F(fWorld);
        ++F(fWorld).refs;
    } else if (gWrite == 1) {
        *reinterpret_cast<uint32_t *>(uintptr_t(a[2])) = 0;
    }
    return 0xa5a5a500u | gWrite;
}

struct World {
    bool service = true, cached = false;
    unsigned write = 0;
    uint32_t inside = 1;     // slot 71's eax (only al counts)
    uint32_t id = 3;         // slot 67 / 68's answer
    bool found = true;       // slot 29 answers the object fake, else null
};

void Begin(Globals &globals, const World &w)
{
    ResetAll();
    gWrite = w.write;
    F(fFw).Set(5, "ddp", 0u, &ServiceQuery);
    globals.Set(kFrameworkCell, w.service ? &F(fFw) : nullptr);
    globals.Set(kWorldCell, w.cached ? &F(fWorld) : nullptr);
    globals.Set(kAppCell, &F(fGlobals));
    F(fGlobals).Set(26, "", &F(fTable));
    F(fTable).Set(29, "d", w.found ? &F(fObject) : nullptr);
    F(fWorld).Set(67, "dpd", w.id);
    F(fWorld).Set(68, "p", w.id);
    F(fWorld).Set(71, "p", w.inside);
}

template <class Fn> unsigned long Guarded(Fn fn, void **out)
{
    __try {
        *out = fn();
        return 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return GetExceptionCode();
    }
}

void End(Blob &b, unsigned long fault, void *r)
{
    Ev(0xeeee), Ev(fault), Ev(fault ? 0u : Norm(P(r))), Ev(Norm(*GameAddress<uint32_t>(kWorldCell)));
    b = gEv;
    gEv.clear();
    CaptureFakes(b);
}

// The world's id answers: -1 (none), other negatives, 0, small and large ids.
constexpr uint32_t kIds[] = {0xffffffffu, 0xfffffffeu, 0x80000000u, 0u, 3u, 0x12345u};

// ---- IsPlaced (0x7e3520) ----
// The object and the hosts' main objects are cTSObject fakes of their own (the svcfx fakes stop at slot 95): slot 0
// QueryInterface (iid, &out; logs the iid, writes the tracker, null or nothing, answers a scripted eax), slot 104
// ForwardsPrimitives (no arguments, a scripted eax of which only al counts) and slot 161 (no arguments, the next word of
// a count script shared by every object fake; after 12 calls it answers 1, so a walk in a loop of hosts ends the same
// way on both sides). The tracker (slot 6 GetHost) and the hosts (slots 1 / 2, 7 the next host, 11 the main object) are
// svcfx fakes, whose calls and counts are logged.
enum : unsigned { fTracker = 0, fHost0 = 1 }; // hosts fHost0..fHost0 + 3
constexpr unsigned kHosts = 4, kMains = 3;

struct TsObj {
    void **vt;
    uint32_t id;
    uint32_t forwards;   // slot 104's eax
    uint32_t queryRet;   // slot 0's eax
    unsigned queryWrite; // slot 0: 0 the tracker, 1 null, 2 nothing
};
uint32_t gCounts[16];
unsigned gCountAt = 0;

uint32_t __fastcall TsQuery(TsObj *self, void *, uint32_t iid, void **out)
{
    Ev(0x7000), Ev(self->id), Ev(iid);
    if (self->queryWrite == 0) *out = &F(fTracker);
    else if (self->queryWrite == 1) *out = nullptr;
    return self->queryRet;
}
uint32_t __fastcall TsForwards(TsObj *self, void *)
{
    Ev(0x7104), Ev(self->id);
    return self->forwards;
}
uint32_t __fastcall TsCount(TsObj *self, void *)
{
    Ev(0x7161), Ev(self->id);
    const unsigned at = gCountAt++;
    return at < 12 ? gCounts[at % 16] : 1u;
}
void *gTsVt[162];
TsObj gTs[1 + kMains]; // [0] the object, then the main objects

struct Placed {
    bool null = false;
    uint32_t forwards = 1, queryRet = 1;
    unsigned queryWrite = 0;
    int first = 0;          // GetHost: a host index, or -1 for null
    int next[kHosts] = {};  // host slot 7: a host index (itself too), or -1 for null
    int main[kHosts] = {};  // host slot 11: a main object index, or -1 for null
};

void BeginPlaced(const Placed &p, const uint32_t (&counts)[16])
{
    ResetAll();
    gTsVt[0] = reinterpret_cast<void *>(&TsQuery);
    gTsVt[104] = reinterpret_cast<void *>(&TsForwards);
    gTsVt[161] = reinterpret_cast<void *>(&TsCount);
    for (unsigned i = 0; i < 1 + kMains; ++i) gTs[i] = TsObj{gTsVt, 0x300 + i, p.forwards, p.queryRet, p.queryWrite};
    for (unsigned i = 0; i < 16; ++i) gCounts[i] = counts[i];
    gCountAt = 0;
    F(fTracker).Set(6, "", p.first < 0 ? nullptr : &F(fHost0 + p.first));
    for (unsigned h = 0; h < kHosts; ++h) {
        F(fHost0 + h).Set(7, "", p.next[h] < 0 ? nullptr : &F(fHost0 + p.next[h]));
        F(fHost0 + h).Set(11, "", p.main[h] < 0 ? nullptr : &gTs[1 + p.main[h]]);
    }
}

} // namespace worldobj_test

using namespace worldobj_test;

// ObjectAtVertex: 2 (service) x 3 (slot 5's write) x 2 (cached) x 6 ids x 2 (found) = 144 cases. Without a world DB both
// sides fault after asking the table (the world DB is not checked; the game always has one).
DIFF_TEST(WorldObjectQueries_ObjectAtVertex, 0x7e3730)
{
    using Fn = void *(__cdecl *)(const nTSWorld::LayerVertex *);
    const Fn original = ctx.Original<Fn>(0x7e3730);
    Globals globals;
    for (uint32_t seed = 0; seed < 2 * 3 * 2 * 6 * 2; ++seed) {
        World w;
        w.service = seed % 2 != 0;
        w.write = seed / 2 % 3;
        w.cached = seed / 6 % 2 != 0;
        w.id = kIds[seed / 12 % 6];
        w.found = seed / 72 == 0;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            Begin(globals, w);
            nTSWorld::LayerVertex vertex{};
            AddRange(&vertex, sizeof(vertex), 0x7e000000u);
            ctx.Mark(side ? "ours" : "original");
            void *r = nullptr;
            const unsigned long fault = Guarded(
                [&] { return side == 0 ? original(&vertex) : worldobjects::ObjectAtVertex(&vertex); }, &r);
            End(outcome[side], fault, r);
        }
        if (!Same(ctx, outcome[0], outcome[1], "object at vertex", seed)) return;
    }
}

// TileObject: 2 (service) x 3 (write) x 2 (cached) x 3 (slot 71: true, false, false in al with a high byte) x 6 ids x
// 2 (found) x 4 (index / footprints words) = 1728 cases.
DIFF_TEST(WorldObjectQueries_TileObject, 0x7e3690)
{
    using Fn = void *(__cdecl *)(int32_t, const nTSWorld::WorldTile *, int32_t);
    const Fn original = ctx.Original<Fn>(0x7e3690);
    constexpr uint32_t kInside[] = {1u, 0u, 0x5a5a5a00u};
    constexpr int32_t kIndex[] = {0, 2, -1, 7};
    // NARROWED (lane 261209k): the flag is a bool (GetObjectAt's slot 67 is declared bool) and every caller passes 0 or 1
    // (33 push 1, 3 push 0, one pushes a register holding 1), so only 0 and 1 are asked; the original passes the caller's whole dword on (0x100 and 2 reached the fake as such).
    constexpr int32_t kFootprints[] = {0, 1, 1, 0};
    Globals globals;
    for (uint32_t seed = 0; seed < 2 * 3 * 2 * 3 * 6 * 2 * 4; ++seed) {
        World w;
        w.service = seed % 2 != 0;
        w.write = seed / 2 % 3;
        w.cached = seed / 6 % 2 != 0;
        w.inside = kInside[seed / 12 % 3];
        w.id = kIds[seed / 36 % 6];
        w.found = seed / 216 % 2 == 0;
        const unsigned args = seed / 432 % 4;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            Begin(globals, w);
            nTSWorld::WorldTile tile{};
            AddRange(&tile, sizeof(tile), 0x7d000000u);
            ctx.Mark(side ? "ours" : "original");
            void *r = nullptr;
            const unsigned long fault = Guarded(
                [&] {
                    return side == 0 ? original(kIndex[args], &tile, kFootprints[args])
                                     : worldobjects::TileObject(kIndex[args], &tile, kFootprints[args]);
                },
                &r);
            End(outcome[side], fault, r);
        }
        if (!Same(ctx, outcome[0], outcome[1], "tile object", seed)) return;
    }
}

// IsPlaced: 4096 random cases. A null object (1 in 16); slot 104 true, false, or false in al with high bits; slot 0
// answering true or false (with high bits) and writing the tracker, null or nothing; GetHost null or one of 4 hosts,
// each host's next null, itself or another host and its main object null (1 in 16) or one of 3; counts of 0 (half),
// 1, 2, -1 and 0x80000000. Both sides fault on a null tracker or main object (not checked: the game's forwarding objects
// have both). The result's al, the call log, a fault's code and every count are compared.
DIFF_TEST(WorldObjectQueries_IsPlaced, 0x7e3520)
{
    using Fn = bool(__cdecl *)(ifaces::cTSObject *);
    const Fn original = ctx.Original<Fn>(0x7e3520);
    constexpr uint32_t kForwards[] = {1u, 0u, 0x5a5a5a00u, 0xffffff01u};
    constexpr uint32_t kQueryRet[] = {1u, 0u, 0xa5a5a500u, 0x101u};
    constexpr uint32_t kCountValues[] = {0u, 0u, 0u, 0u, 1u, 2u, 0xffffffffu, 0x80000000u};
    uint32_t state = 0x2545f491u;
    auto next = [&] {
        state ^= state << 13, state ^= state >> 17, state ^= state << 5;
        return state;
    };
    for (uint32_t seed = 0; seed < 4096; ++seed) {
        Placed p;
        p.null = next() % 16 == 0;
        p.forwards = kForwards[next() % 4];
        p.queryRet = kQueryRet[next() % 4];
        p.queryWrite = next() % 8 == 0 ? 1 + next() % 2 : 0;
        p.first = int(next() % (kHosts + 1)) - 1;
        for (unsigned h = 0; h < kHosts; ++h) {
            p.next[h] = int(next() % (kHosts + 1)) - 1;
            p.main[h] = next() % 16 == 0 ? -1 : int(next() % kMains);
        }
        uint32_t counts[16];
        for (auto &c : counts) c = kCountValues[next() % 8];
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            BeginPlaced(p, counts);
            ifaces::cTSObject *const object = p.null ? nullptr : reinterpret_cast<ifaces::cTSObject *>(&gTs[0]);
            ctx.Mark(side ? "ours" : "original");
            void *r = nullptr;
            const unsigned long fault = Guarded(
                [&] { return reinterpret_cast<void *>(uintptr_t(side == 0 ? original(object) : worldobjects::IsPlaced(object))); },
                &r);
            Ev(0xeeee), Ev(fault), Ev(fault ? 0u : P(r)), Ev(gCountAt);
            outcome[side] = gEv;
            gEv.clear();
            CaptureFakes(outcome[side]);
        }
        if (!Same(ctx, outcome[0], outcome[1], "is placed", seed)) return;
    }
}

// ===========================================================================================================================
// Lane 261214zj: the tile scans (0x7dee60, 0x7deff0, 0x7e2790, 0x7dfad0, 0x7dfc60, 0x7dfdf0, 0x7dff80, 0x7e33d0, 0x7e3e50)
// and the footprint segments (0x7de9f0). The world DB (svcfx fake) answers CountObjects (slot 65: -1..8), FindObject
// (slot 66: -1, an index in the list, or past it), GetObjectAt (slot 67: the case's list of ids, by index) and IsInside
// (slot 71); the table's slot 29 turns ids 0..5 into the tile objects below and other ids (6, 0x40, -1) into null. The tile
// objects are cTSObject fakes of their own (svcfx fakes stop at slot 95): each logs {0x71, id, slot, arguments} and counts
// AddRef / Release, and answers the case's attributes 0x3b / 0x2a (GetAttribute, junk above ax), flag test (slot 25),
// object id (slot 47, junk above ax), info (slot 61: one of four svcfx infos or null), kind (slot 98) and the predicates
// 126 / 141 / 150 / 151 (junk above al). The infos answer a linked info (slot 27: one of three, or null) whose data id
// (slot 28) is one of the two the sky test names or another; the definition table (the globals' slot 24) answers slots
// 43 / 49 / 51 by info. The scans that do not check the world DB (ORIGINAL-BUG in the source) always have one (the game
// always does); the others are asked without one too. NARROWED as TileObject above: the footprint flag is 0 or 1.
// ===========================================================================================================================
namespace tilescan_test {

using namespace svcfx;
using worldobj_test::Guarded;

enum : unsigned { fFw = 0, fWorld, fGlobals, fTable, fDefs, fInfo0 = 5, fLinked0 = 9, fTracker = 12, fHost0 = 13 };
constexpr unsigned kInfos = 4, kLinked = 3, kTobs = 6, kHosts = 3, kListIds = 8;

struct Tob {
    void **vt;
    uint32_t id;
    int32_t refs;
    uint16_t attr3b, attr2a;
    uint32_t flags, objectId, kind, post, bit141, bit150, bit151;
    int info;          // an info index, or -1 for null
    int32_t footprints; // slot 161
    unsigned queryWrite; // slot 0: 0 the tracker, 1 null
};
Tob gTob[kTobs];
void *gTobVt[170];

void Log(const Tob *self, unsigned slot)
{
    Ev(0x71), Ev(self->id), Ev(slot);
}
uint32_t __fastcall TobQuery(Tob *self, void *, uint32_t iid, void **out)
{
    Log(self, 0), Ev(iid);
    *out = self->queryWrite == 0 ? &F(fTracker) : nullptr;
    return self->queryWrite == 0 ? 0x5a5a5a01u : 0x5a5a5a00u;
}
uint32_t __fastcall TobAddRef(Tob *self, void *) { return Log(self, 1), uint32_t(++self->refs); }
uint32_t __fastcall TobRelease(Tob *self, void *) { return Log(self, 2), uint32_t(--self->refs); }
uint32_t __fastcall TobAttribute(Tob *self, void *, uint32_t index)
{
    Log(self, 13), Ev(index);
    return 0xbeef0000u | (index == 0x3b ? self->attr3b : index == 0x2a ? self->attr2a : 0x5555u);
}
uint32_t __fastcall TobFlags(Tob *self, void *, uint32_t mask) { return Log(self, 25), Ev(mask), self->flags; }
uint32_t __fastcall TobObjectId(Tob *self, void *) { return Log(self, 47), 0x77770000u | self->objectId; }
uint32_t __fastcall TobInfo(Tob *self, void *) { return Log(self, 61), self->info < 0 ? 0u : P(&F(fInfo0 + self->info)); }
uint32_t __fastcall TobKind(Tob *self, void *) { return Log(self, 98), self->kind; }
uint32_t __fastcall TobPost(Tob *self, void *) { return Log(self, 126), self->post; }
uint32_t __fastcall Tob141(Tob *self, void *) { return Log(self, 141), self->bit141; }
uint32_t __fastcall Tob150(Tob *self, void *) { return Log(self, 150), self->bit150; }
uint32_t __fastcall Tob151(Tob *self, void *) { return Log(self, 151), self->bit151; }
uint32_t __fastcall TobFootprints(Tob *self, void *) { return Log(self, 161), uint32_t(self->footprints); }
// Slot 169 (out, index): a tile rect {x0, y0, level0, x1, y1, level1} (levels as int bits) from the object and index, a
// few values only so that hosts give equal rects now and then (the set keeps one).
void __fastcall TobRect(Tob *self, void *, float *out, int32_t index)
{
    Log(self, 169), Ev(uint32_t(index));
    const float x = float((self->id + uint32_t(index)) % 3), y = float(index % 2);
    out[0] = x, out[1] = y, out[3] = x + 1.0f, out[4] = y + (index % 3 == 2 ? 0.0f : 1.0f);
    reinterpret_cast<int32_t *>(out)[2] = int32_t(self->id % 2);
    reinterpret_cast<int32_t *>(out)[5] = int32_t(self->id % 2) + (index == 3);
}

// The world's list and the definition table's answers of a case.
uint32_t gListIds[kListIds];
uint32_t gAt;                    // slot 66's answer
uint32_t gDefAnswer[3][kInfos]; // slots 43 / 49 / 51 by info

// NARROWED (lane 261214zj): the footprint flag of slots 66 / 67 is logged by its low byte. Both slots declare it bool
// (nTSWorld::cIWorldDB, read as a byte); ours passes a bool register with junk above al, the original the caller's dword.
void FlagByte() { gEv.back() &= 0xff; }
uint32_t ListId(Obj *, uint32_t *a) { return FlagByte(), gListIds[a[0] & 7]; }
uint32_t FindAnswer(Obj *, uint32_t *) { return FlagByte(), gAt; }
uint32_t TableFind(Obj *, uint32_t *a) { return a[0] < kTobs ? P(&gTob[a[0]]) : 0u; }
template <unsigned Which> uint32_t DefAnswer(Obj *, uint32_t *a)
{
    for (unsigned i = 0; i < kInfos; ++i)
        if (a[0] == P(&F(fInfo0 + i))) return gDefAnswer[Which][i];
    return 0x33u;
}

struct Case {
    bool service = true, cached = true;
    unsigned write = 0;
    uint32_t count = 0, inside = 1;
    uint32_t linkedData[kLinked] = {};
    int linkedOf[kInfos] = {};
    Tob tob[kTobs] = {};
};

Case RandomCase(std::mt19937 &r, bool worldMayBeMissing)
{
    Case c;
    if (worldMayBeMissing) {
        c.service = r() % 6 != 0;
        c.write = r() % 6 == 0 ? 1 + r() % 2 : 0;
    }
    c.cached = r() % 2 != 0;
    static const uint32_t kCounts[] = {0xffffffffu, 0, 1, 1, 2, 3, 3, 5, 8};
    c.count = kCounts[r() % 9];
    static const uint32_t kInside[] = {1u, 1u, 0u, 0x5a5a5a00u};
    c.inside = kInside[r() % 4];
    for (auto &id : gListIds) {
        static const uint32_t kOther[] = {6u, 0x40u, 0xffffffffu};
        id = r() % 6 == 0 ? kOther[r() % 3] : r() % kTobs;
    }
    static const uint32_t kAts[] = {0xffffffffu, 0, 1, 2, 4, 7, 9};
    gAt = kAts[r() % 7];
    for (auto &row : gDefAnswer)
        for (auto &v : row) v = r() % 3 == 0 ? (0x6600u | (r() % 2)) : 0x6600u;
    static const uint32_t kData[] = {0x4c8da668u, 0x2dba063du, 0x4c8da669u, 0u};
    for (auto &d : c.linkedData) d = kData[r() % 4];
    for (auto &l : c.linkedOf) l = r() % 4 == 0 ? -1 : int(r() % kLinked);
    static const uint16_t kKinds3b[] = {0xa0, 0xae, 0x68, 0x76, 0x3d, 0x3d, 0, 0x69, 0xa068, 0x17};
    static const uint16_t kAttr2a[] = {0x100, 0, 0x1ff, 0xfeff, 0xffff, 0x200};
    static const uint32_t kBools[] = {1u, 0u, 0u, 0x5a5a5a00u, 0xffffff01u};
    static const uint32_t kObjKinds[] = {2u, 0u, 3u, 0x102u, 8u};
    static const uint32_t kObjectIds[] = {3u, 0u, 0x8005u, 0x7fffu, 0xffffu};
    for (unsigned i = 0; i < kTobs; ++i) {
        Tob &t = c.tob[i];
        t.id = 0x300 + i;
        t.attr3b = kKinds3b[r() % 10];
        t.attr2a = kAttr2a[r() % 6];
        t.flags = r() % 3 == 0 ? 0x5a5a5a01u : (r() % 2 ? 0u : 0xffffff00u);
        t.objectId = kObjectIds[r() % 5];
        t.kind = kObjKinds[r() % 5];
        t.post = kBools[r() % 5], t.bit141 = kBools[r() % 5], t.bit150 = kBools[r() % 5], t.bit151 = kBools[r() % 5];
        t.info = r() % 6 == 0 ? -1 : int(r() % kInfos);
    }
    return c;
}

void Begin(Globals &globals, const Case &c)
{
    ResetAll();
    worldobj_test::gWrite = c.write;
    F(fFw).Set(5, "ddp", 0u, &worldobj_test::ServiceQuery);
    globals.Set(0x10c9378, c.service ? &F(fFw) : nullptr);
    globals.Set(0x10cc45c, c.cached ? &F(fWorld) : nullptr);
    globals.Set(kAppCell, &F(fGlobals));
    F(fGlobals).Set(24, "", &F(fDefs));
    F(fGlobals).Set(26, "", &F(fTable));
    F(fTable).Set(29, "d", 0u, &TableFind);
    F(fWorld).Set(65, "p", c.count);
    F(fWorld).Set(66, "dpd", 0u, &FindAnswer);
    F(fWorld).Set(67, "dpd", 0u, &ListId);
    F(fWorld).Set(71, "p", c.inside);
    F(fDefs).Set(43, "p", 0u, &DefAnswer<0>);
    F(fDefs).Set(49, "p", 0u, &DefAnswer<1>);
    F(fDefs).Set(51, "p", 0u, &DefAnswer<2>);
    for (unsigned i = 0; i < kInfos; ++i) F(fInfo0 + i).Set(27, "", c.linkedOf[i] < 0 ? nullptr : &F(fLinked0 + c.linkedOf[i]));
    for (unsigned i = 0; i < kLinked; ++i) F(fLinked0 + i).Set(28, "", c.linkedData[i]);
    gTobVt[0] = reinterpret_cast<void *>(&TobQuery);
    gTobVt[1] = reinterpret_cast<void *>(&TobAddRef);
    gTobVt[2] = reinterpret_cast<void *>(&TobRelease);
    gTobVt[13] = reinterpret_cast<void *>(&TobAttribute);
    gTobVt[25] = reinterpret_cast<void *>(&TobFlags);
    gTobVt[47] = reinterpret_cast<void *>(&TobObjectId);
    gTobVt[61] = reinterpret_cast<void *>(&TobInfo);
    gTobVt[98] = reinterpret_cast<void *>(&TobKind);
    gTobVt[126] = reinterpret_cast<void *>(&TobPost);
    gTobVt[141] = reinterpret_cast<void *>(&Tob141);
    gTobVt[150] = reinterpret_cast<void *>(&Tob150);
    gTobVt[151] = reinterpret_cast<void *>(&Tob151);
    gTobVt[161] = reinterpret_cast<void *>(&TobFootprints);
    gTobVt[169] = reinterpret_cast<void *>(&TobRect);
    for (unsigned i = 0; i < kTobs; ++i) {
        gTob[i] = c.tob[i];
        gTob[i].vt = gTobVt;
        gTob[i].refs = 1000;
    }
    AddRange(gTob, sizeof gTob, 0x7b000000u);
}

void End(Blob &b, unsigned long fault, uint32_t r, bool pointer)
{
    Ev(0xeeee), Ev(fault), Ev(fault ? 0u : pointer ? Norm(r) : (r & 0xff));
    for (const Tob &t : gTob) Ev(uint32_t(t.refs));
    b = gEv;
    gEv.clear();
    CaptureFakes(b);
}

// Runs `cases` random cases of `call(side, tile, case's random words)`, comparing the result (a pointer, or al), the call
// log, a fault's code and every count. `hits` counts the cases whose original result was nonzero.
template <class Call>
void Run(difftest::Context &ctx, const char *what, uint32_t seed0, unsigned cases, bool worldMayBeMissing, bool pointer,
         Call call)
{
    Globals globals;
    std::mt19937 r(seed0);
    unsigned hits = 0;
    for (unsigned seed = 0; seed < cases; ++seed) {
        const Case c = RandomCase(r, worldMayBeMissing);
        const uint32_t extra = r();
        const uint32_t list[kListIds] = {gListIds[0], gListIds[1], gListIds[2], gListIds[3],
                                         gListIds[4], gListIds[5], gListIds[6], gListIds[7]};
        Blob outcome[2];
        uint32_t results[2] = {};
        for (int side = 0; side < 2; ++side) {
            std::memcpy(gListIds, list, sizeof list);
            Begin(globals, c);
            nTSWorld::WorldTile tile{int32_t(extra % 9) - 2, 4, 1, int8_t(extra >> 8), {}};
            AddRange(&tile, sizeof(tile), 0x7d000000u);
            ctx.Mark(side ? "ours" : "original");
            void *ret = nullptr;
            const unsigned long fault = Guarded([&] { return reinterpret_cast<void *>(uintptr_t(call(side, &tile, extra))); }, &ret);
            results[side] = P(ret);
            End(outcome[side], fault, P(ret), pointer);
        }
        if (!Same(ctx, outcome[0], outcome[1], what, seed)) return;
        hits += (pointer ? results[0] : results[0] & 0xff) != 0;
    }
    if (hits < cases / 20 || hits > cases - cases / 20) ctx.Fail("%s: coverage: %u of %u nonzero", what, hits, cases);
}

ifaces::cTSObject *Object(uint32_t extra) { return reinterpret_cast<ifaces::cTSObject *>(&gTob[(extra >> 16) % kTobs]); }
int32_t Footprints(uint32_t extra) { return int32_t(extra >> 20 & 1); }

} // namespace tilescan_test

DIFF_TEST(WorldObjectQueries_TileHasCoveringObject, 0x7dee60)
{
    using Fn = uint32_t(__cdecl *)(const nTSWorld::WorldTile *);
    const Fn original = ctx.Original<Fn>(0x7dee60);
    tilescan_test::Run(ctx, "covering", 0x7dee60, 3000, false, false, [&](int side, auto *tile, uint32_t) {
        return side == 0 ? original(tile) : uint32_t(worldobjects::TileHasCoveringObject(tile));
    });
}

DIFF_TEST(WorldObjectQueries_FirstObjectOnTile, 0x7deff0)
{
    using Fn = void *(__cdecl *)(const nTSWorld::WorldTile *, int32_t);
    const Fn original = ctx.Original<Fn>(0x7deff0);
    tilescan_test::Run(ctx, "first", 0x7deff0, 3000, true, true, [&](int side, auto *tile, uint32_t extra) {
        const int32_t fp = tilescan_test::Footprints(extra);
        return P(side == 0 ? original(tile, fp) : worldobjects::FirstObjectOnTile(tile, fp));
    });
}

DIFF_TEST(WorldObjectQueries_LastObjectOnTile, 0x7e2790)
{
    using Fn = void *(__cdecl *)(const nTSWorld::WorldTile *, int32_t);
    const Fn original = ctx.Original<Fn>(0x7e2790);
    tilescan_test::Run(ctx, "last", 0x7e2790, 3000, true, true, [&](int side, auto *tile, uint32_t extra) {
        const int32_t fp = tilescan_test::Footprints(extra);
        return P(side == 0 ? original(tile, fp) : worldobjects::LastObjectOnTile(tile, fp));
    });
}

DIFF_TEST(WorldObjectQueries_TileHasKind68Object, 0x7dfad0)
{
    using Fn = uint32_t(__cdecl *)(const nTSWorld::WorldTile *);
    const Fn original = ctx.Original<Fn>(0x7dfad0);
    tilescan_test::Run(ctx, "kind 0x68", 0x7dfad0, 3000, false, false, [&](int side, auto *tile, uint32_t) {
        return side == 0 ? original(tile) : uint32_t(worldobjects::TileHasKind68Object(tile));
    });
}

DIFF_TEST(WorldObjectQueries_TileHasBlockingObject, 0x7dfc60)
{
    using Fn = uint32_t(__cdecl *)(const nTSWorld::WorldTile *, uint32_t);
    const Fn original = ctx.Original<Fn>(0x7dfc60);
    tilescan_test::Run(ctx, "blocking", 0x7dfc60, 4000, false, false, [&](int side, auto *tile, uint32_t extra) {
        // The flag is a byte argument: the original's callers push a register holding 0 or 1 (junk above it here).
        const uint32_t flag = (extra & 0xffffff00u) | (extra >> 24 & 1);
        return side == 0 ? original(tile, flag) : uint32_t(worldobjects::TileHasBlockingObject(tile, (flag & 0xff) != 0));
    });
}

DIFF_TEST(WorldObjectQueries_TileHasPlainObject, 0x7dfdf0)
{
    using Fn = uint32_t(__cdecl *)(const nTSWorld::WorldTile *);
    const Fn original = ctx.Original<Fn>(0x7dfdf0);
    tilescan_test::Run(ctx, "plain", 0x7dfdf0, 3000, false, false, [&](int side, auto *tile, uint32_t) {
        return side == 0 ? original(tile) : uint32_t(worldobjects::TileHasPlainObject(tile));
    });
}

DIFF_TEST(WorldObjectQueries_TileHasSkyExemptObject, 0x7dff80)
{
    using Fn = uint32_t(__cdecl *)(const nTSWorld::WorldTile *);
    const Fn original = ctx.Original<Fn>(0x7dff80);
    tilescan_test::Run(ctx, "sky exempt", 0x7dff80, 3000, false, false, [&](int side, auto *tile, uint32_t) {
        return side == 0 ? original(tile) : uint32_t(worldobjects::TileHasSkyExemptObject(tile));
    });
}

DIFF_TEST(WorldObjectQueries_ObjectOnTileAfter, 0x7e33d0)
{
    using Fn = void *(__cdecl *)(const nTSWorld::WorldTile *, ifaces::cTSObject *, int32_t);
    const Fn original = ctx.Original<Fn>(0x7e33d0);
    tilescan_test::Run(ctx, "after", 0x7e33d0, 4000, true, true, [&](int side, auto *tile, uint32_t extra) {
        ifaces::cTSObject *const object = tilescan_test::Object(extra);
        const int32_t fp = tilescan_test::Footprints(extra);
        return P(side == 0 ? original(tile, object, fp) : worldobjects::ObjectOnTileAfter(tile, object, fp));
    });
}

DIFF_TEST(WorldObjectQueries_ObjectOnTileBefore, 0x7e3e50)
{
    using Fn = void *(__cdecl *)(const nTSWorld::WorldTile *, ifaces::cTSObject *, int32_t);
    const Fn original = ctx.Original<Fn>(0x7e3e50);
    tilescan_test::Run(ctx, "before", 0x7e3e50, 4000, true, true, [&](int side, auto *tile, uint32_t extra) {
        ifaces::cTSObject *const object = tilescan_test::Object(extra);
        const int32_t fp = tilescan_test::Footprints(extra);
        return P(side == 0 ? original(tile, object, fp) : worldobjects::ObjectOnTileBefore(tile, object, fp));
    });
}

// CollectFootprintSegments: 3000 random cases. A null object or set (1 in 16 each); the object's footprint count (slot
// 161: 0, 1, 2, 3 or -1); the tracker (slot 0's write; null in 1 in 16 cases: both sides fault, ORIGINAL-BUG) whose host
// (slot 6) is the first of a chain of up to three (slot 7: the next, or null), each with a tile position (slot 8 writes
// y, x, level) and a main object (slot 11: one of the tile objects) whose rects (slots 161 / 169) go into the set, moved by
// the host's position less the first's. The set (GZServiceAllocator, a real std::set on each side) starts empty or with
// a rect the hosts may give again. Compared: the set's size and elements in order, the call log, a fault's code, every
// count.
namespace tilescan_test {
int32_t gHostPos[kHosts][3];
uint32_t HostPosition(Obj *self, uint32_t *a)
{
    const int32_t *p = gHostPos[self->id - (200 + fHost0)];
    *reinterpret_cast<int32_t *>(a[0]) = p[0];
    *reinterpret_cast<int32_t *>(a[1]) = p[1];
    *reinterpret_cast<int32_t *>(a[2]) = p[2];
    return 0;
}
} // namespace tilescan_test

DIFF_TEST(WorldObjectQueries_CollectFootprintSegments, 0x7de9f0)
{
    namespace ts = tilescan_test;
    using ts::Case; using ts::Tob; using ts::gTob; using ts::kTobs; using ts::gHostPos;
    using Fn = void(__cdecl *)(ifaces::cTSObject *, worldobjects::FootprintSegmentSet *);
    const Fn original = ctx.Original<Fn>(0x7de9f0);
    Globals globals;
    AllocatorScope allocator;
    std::mt19937 r(0x7de9f0);
    unsigned inserted = 0;
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        Case c = ts::RandomCase(r, false);
        static const int32_t kCounts[] = {0, 1, 2, 3, -1};
        for (Tob &t : c.tob) {
            t.footprints = kCounts[r() % 5];
            t.queryWrite = r() % 16 == 0 ? 1 : 0;
        }
        const bool nullObject = r() % 16 == 0, nullSet = r() % 16 == 0, seeded = r() % 3 == 0;
        const unsigned hosts = 1 + r() % ts::kHosts;
        int main[ts::kHosts];
        for (unsigned h = 0; h < ts::kHosts; ++h) {
            main[h] = int(r() % kTobs);
            gHostPos[h][0] = int32_t(r() % 5) - 1, gHostPos[h][1] = int32_t(r() % 5) - 1, gHostPos[h][2] = int32_t(r() % 3);
        }
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ts::Begin(globals, c);
            F(ts::fTracker).Set(6, "", &F(ts::fHost0));
            for (unsigned h = 0; h < ts::kHosts; ++h) {
                F(ts::fHost0 + h).Set(7, "", h + 1 < hosts ? &F(ts::fHost0 + h + 1) : nullptr);
                F(ts::fHost0 + h).Set(8, "ppp", 0u, &ts::HostPosition);
                F(ts::fHost0 + h).Set(11, "", &gTob[main[h]]);
            }
            {
                worldobjects::FootprintSegmentSet set;
                if (seeded) set.insert(worldobjects::FootprintSegment{{1.0f, 0.0f, 0, 2.0f, 1.0f, 0}});
                ctx.Mark(side ? "ours" : "original");
                ifaces::cTSObject *const object = nullObject ? nullptr : reinterpret_cast<ifaces::cTSObject *>(&gTob[0]);
                worldobjects::FootprintSegmentSet *const out = nullSet ? nullptr : &set;
                void *ret = nullptr;
                const unsigned long fault = ts::Guarded(
                    [&] {
                        side == 0 ? original(object, out) : worldobjects::CollectFootprintSegments(object, out);
                        return static_cast<void *>(nullptr);
                    },
                    &ret);
                Ev(0xeeee), Ev(fault), Ev(uint32_t(set.size()));
                for (const worldobjects::FootprintSegment &s : set)
                    for (float v : s.v) {
                        uint32_t bits;
                        std::memcpy(&bits, &v, 4);
                        Ev(bits);
                    }
                if (side == 0) inserted += uint32_t(set.size()) > (seeded ? 1u : 0u);
            }
            for (const Tob &t : gTob) Ev(uint32_t(t.refs));
            outcome[side] = gEv;
            gEv.clear();
            CaptureFakes(outcome[side]);
        }
        if (!Same(ctx, outcome[0], outcome[1], "footprint segments", seed)) return;
    }
    if (inserted < 600) ctx.Fail("coverage: %u cases inserted", inserted);
}
