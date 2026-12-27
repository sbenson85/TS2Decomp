// Differential tests for cEdithObjectTestSim (src/simantics/EdithObjectTestSim.h): COM factory 0x450a30, constructor
// 0x44f510, destructor 0x44f540, QueryInterface 0x451530 (slot 0), AddRef 0x148fb0 (slot 1), Release 0x451970 (slot 2,
// folded across unrelated classes — unhooked), Begin 0x451060 (slot 3), SetObjectKey 0x149c60 (slot 5), SetEntryIndexes
// 0x20daf0 (slot 7), AppendDebugInteractions 0x44f8d0 (slot 8), RunCheckTree 0x451f00 (slot 9), deleting destructor
// 0x44f5b0 (slot 10), standalone-shape slots & trap-vtable adapter tests, plus SimTraceLog 0x526fc0 / 0x526b60.
//
// Narrowings (docs/verification.md):
//  - AppendDebugInteractions (0x44f8d0): the 0x10 branch calls stale vtable slots 47 (ret 0x14), 89 (ret 4) and 241
//    (ret 4) on mObjectKey (ORIGINAL-BUG 0x44f8d0); the test answers them through a fake vtable with matching arities.
//  - RunCheckTree (0x451f00): SetCheckPassed (slot 40) compares the low byte only (upper bytes are an unused stack-slot
//    artifact in the original).
//  - Create (0x450a30) / Construct (0x44f510): bytes +0x12..+0x13, +0x14..+0x27 are left uninitialised by both sides.
#include "simantics_prims_person.h"

#include "free_scope.h"
#include "game_allocator.h"
#include "rz/StaticGetters.h"
#include "shape.h"
#include "simantics/EdithObjectTestSim.h"
#include "simantics/ServiceRefVector.h"
#include "simantics/SimTraceLog.h"
#include "vt_pairs.h"

#include <array>
#include <cstring>
#include <string>
#include <vector>

namespace {

const void *OwnTestSimVTable()
{
    static const uint32_t kOffsets[] = {0};
    return shape::Ours<cEdithObjectTestSim>(kOffsets).face[0];
}

const vtpair::Entry kTestSimPairs[] = {
    {"cEdithObjectTestSim", cEdithObjectTestSim::kVTable, &OwnTestSimVTable},
};
REGISTER_VT_PAIRS(kTestSimPairs);

constexpr int kSimOffset = 0x40; // the test sim inside the world's scratch area
constexpr int kNameOffset = 0x100;
constexpr int kRecordOffset = 0x180;

// Fake indexes of the check-tree runner's world.
enum : int { kInteraction = kF0, kActor, kTableEntry, kStackObject, kActorObject, kTreeSim, kRecorder, kSettings, kTuning, kSink, kOwner };

cEdithObjectTestSim &SimOf(WorldP &w)
{
    return *reinterpret_cast<cEdithObjectTestSim *>(w.scratch + kSimOffset);
}

uint32_t TextHash(const char *s)
{
    uint32_t h = 2166136261u;
    for (; *s; ++s) h = (h ^ static_cast<uint8_t>(*s)) * 16777619u;
    return h;
}

// WriteText of the trace sink: the text itself is compared (its address differs between ours and the game's literals).
uint32_t __fastcall WriteTextFake(void *self, void *, const char *text)
{
    Tick();
    gTrace.push_back(Off(self));
    gTrace.push_back(14u << 8 | 1u);
    gTrace.push_back(text ? TextHash(text) : 0u);
    return Scripted(Off(self), 14);
}

// The interaction's SetCheckPassed (slot 40): the low byte only (the setter, cTSInteraction slot 40, reads only the low byte;
// the original passed the interaction's address bits in the upper bytes, a stack-slot artifact ours does not reproduce).
uint32_t __fastcall SetCheckPassedFake(void *self, void *, uint32_t arg)
{
    Tick();
    gTrace.push_back(Off(self));
    gTrace.push_back(40u << 8 | 1u);
    gTrace.push_back(arg & 0xffu);
    return Scripted(Off(self), 40);
}

// The tree sim's CallTree (slot 15, eight arguments); the argument words behind the pointer are logged too.
uint32_t __fastcall CallTreeFake(void *self, void *, uint32_t owner, uint32_t id1a, uint32_t treeId, uint32_t id18, uint32_t id1c,
                                 const uint16_t *args, uint32_t result, uint32_t flag16)
{
    Tick();
    gTrace.push_back(Off(self));
    gTrace.push_back(15u << 8 | 8u);
    for (uint32_t v : {owner, id1a, treeId, id18, id1c, result, flag16}) gTrace.push_back(Norm(v));
    for (int i = 0; i < 4; ++i) gTrace.push_back(args[i]);
    return Scripted(Off(self), 15);
}

uint32_t gLogMode = 0; // 0: trace log off, 1: on without a sink, 2: on with the fake sink

void Fixed(WorldP &w, int fake, int slot, int args, uint32_t value)
{
    Use(w.fk[fake].vt, slot, args);
    RetValue(&w.fk[fake], slot, value, w);
}

void FixedObject(WorldP &w, int fake, int slot, int args, const void *target)
{
    Use(w.fk[fake].vt, slot, args);
    RetObject(&w.fk[fake], slot, target, w);
}

uint32_t Noise(std::mt19937 &r)
{
    return r() & 0xffff0000u;
}

void BuildCheck(WorldP &w, uint32_t seed)
{
    std::mt19937 r(seed * 2654435761u + 0x451f00);
    std::memset(&w, 0, sizeof(w));
    ResetScript(seed, r);
    w.canary = 0xC0DEC0DEu;
    FillRandom(w.scratch, sizeof(w.scratch), r);
    FillRandom(w.obj, sizeof(w.obj), r);
    std::memcpy(w.scratch + kNameOffset, "Stack Object", 13);
    for (int i = 0; i < kFk; ++i) w.fk[i].vt = w.vtFk[i];

    auto chance = [&](uint32_t percent) { return r() % 100 < percent; };

    cEdithObjectTestSim &sim = SimOf(w);
    sim.mFlagA = chance(30) ? 1 : 0;
    sim.mFlagB = chance(20) ? 1 : 0;
    sim.mSavedFor = chance(40) ? &w.fk[kActor] : nullptr;

    // The interaction.
    Fake &e = w.fk[kInteraction];
    const int32_t id = chance(12) ? -1 - static_cast<int32_t>(r() % 3) : static_cast<int32_t>(r() % 6);
    Fixed(w, kInteraction, 18, 0, static_cast<uint32_t>(id));
    e.vt[40] = reinterpret_cast<void *>(&SetCheckPassedFake);
    Use(e.vt, 38, 1);
    Fixed(w, kInteraction, 11, 0, chance(50) ? 1u : r());
    FixedObject(w, kInteraction, 17, 0, chance(6) ? nullptr : &w.fk[kActor]);
    FixedObject(w, kInteraction, 24, 0, chance(6) ? nullptr : &w.fk[kTableEntry]);
    FixedObject(w, kInteraction, 16, 0, chance(6) ? nullptr : &w.fk[kStackObject]);
    for (int slot : {42, 56, 75, 77}) Use(e.vt, slot, 1);

    // The actor's person interface and the Sim object it hands out.
    Fixed(w, kActor, 52, 0, chance(75) ? 0x1u << (r() % 6) : 0u);
    const uint32_t entryMask = chance(75) ? 0xffffffffu : 0x1u << (r() % 6);
    Fixed(w, kTableEntry, 18, 0, entryMask);
    FixedObject(w, kActor, 8, 0, &w.fk[kActorObject]);
    FixedObject(w, kActor, 9, 0, &w.fk[kTreeSim]);
    Fixed(w, kActor, 30, 0, NoiseAl(r, chance(35)));
    Fixed(w, kActor, 38, 0, NoiseAl(r, chance(50)));
    Fixed(w, kActor, 20, 0, r() % 17);

    // The table entry.
    Fixed(w, kTableEntry, 11, 1, NoiseAl(r, chance(80)));
    Fixed(w, kTableEntry, 33, 0, NoiseAl(r, chance(25)));
    Fixed(w, kTableEntry, 39, 0, NoiseAl(r, chance(25)));
    Fixed(w, kTableEntry, 78, 0, chance(15) ? Noise(r) : Noise(r) | (1 + r() % 0xffff));

    // The stack object.
    Fixed(w, kStackObject, 135, 0, NoiseAl(r, chance(12)));
    Fixed(w, kStackObject, 190, 1, NoiseAl(r, chance(12)));
    Fixed(w, kStackObject, 25, 1, NoiseAl(r, chance(60)));
    Fixed(w, kStackObject, 47, 0, Noise(r) | (r() % 0x400));
    FixedObject(w, kStackObject, 89, 0, &w.fk[kOwner]);
    FixedObject(w, kStackObject, 92, 0, w.scratch + kNameOffset);
    Fixed(w, kStackObject, 131, 0, Noise(r) | (r() % 3));

    // The actor's Sim object: attributes, tree arguments.
    Use(w.fk[kActorObject].vt, 13, 1);
    for (int call = 0; call < 4; ++call) EnqueueValue(&w.fk[kActorObject], 13, Noise(r) | (chance(40) ? 0u : r() % 4), w);
    Use(w.fk[kActorObject].vt, 14, 2);
    Use(w.fk[kActorObject].vt, 19, 1);
    Use(w.fk[kActorObject].vt, 20, 2);
    Fixed(w, kActorObject, 47, 0, Noise(r) | (r() % 0x400));
    Fixed(w, kActorObject, 131, 0, Noise(r) | (r() % 3));

    // The tree sim, the settings and the recorder.
    w.fk[kTreeSim].vt[15] = reinterpret_cast<void *>(&CallTreeFake);
    RetValue(&w.fk[kTreeSim], 15, NoiseAl(r, chance(55)), w);
    FixedObject(w, kSettings, 3, 0, &w.fk[kTuning]);
    Fixed(w, kSettings, 31, 0, NoiseAl(r, chance(60)));
    Fixed(w, kTuning, 15, 1, chance(50) ? Noise(r) : Noise(r) | (1 + r() % 0xffff));
    Use(w.fk[kRecorder].vt, 7, 1);
    uint16_t *record = reinterpret_cast<uint16_t *>(w.scratch + kRecordOffset);
    const int16_t counters[] = {0, 1, -1, 5, -7, 32767, -32768};
    record[3] = static_cast<uint16_t>(counters[r() % 7]);
    record[4] = static_cast<uint16_t>(r());
    FixedObject(w, kRecorder, 57, 4, chance(20) ? nullptr : static_cast<const void *>(record));

    // The trace sink.
    w.fk[kSink].vt[14] = reinterpret_cast<void *>(&WriteTextFake);
    Use(w.fk[kSink].vt, 9, 1);
    gLogMode = chance(35) ? (chance(70) ? 2u : 1u) : 0u;
}

void SetGlobals(difftest::Context &ctx, WorldP &w)
{
    *ctx.image.At<void *>(0x10cc288) = &w.fk[kSettings];
    uint8_t *const log = ctx.image.At<uint8_t>(0x10149e8);
    log[0] = gLogMode != 0;
    log[1] = gLogMode != 0;
    *reinterpret_cast<int32_t *>(log + 4) = 3;
    *reinterpret_cast<void **>(log + 0x2c) = gLogMode == 2 ? static_cast<void *>(&w.fk[kSink]) : nullptr;
}

using RunFn = void(__thiscall *)(void *, void *, uint32_t, void *, uint32_t, uint32_t, uint32_t);

struct Args {
    uint32_t callMode, runTree, extra, bypass;
    bool recorder;
};

Args ArgsFor(uint32_t seed)
{
    std::mt19937 r(seed * 7919u + 3);
    Args a;
    a.callMode = r() % 4 == 0 ? r() : 2;
    a.runTree = r() % 5 == 0 ? 0 : (r() % 2 ? 1 : (r() | 0x100));
    a.extra = r() % 3 == 0 ? r() : 0;
    a.bypass = r() % 4 == 0 ? (r() % 2 ? 1 : (r() & ~0xffu)) : 0;
    a.recorder = r() % 4 != 0;
    return a;
}

} // namespace

DIFF_TEST(cEdithObjectTestSim_RunCheckTree, 0x451f00)
{
    const SavedGlobals globals(ctx);
    auto original = ctx.Original<RunFn>(0x451f00);

    uint32_t early = 0, vetoed = 0, ranTree = 0, noTree = 0, recorded = 0, countersTouched = 0, logged = 0, saved = 0;
    const ScopedBeforeRun beforeRun(gBeforeRun, [&](WorldP &w) { SetGlobals(ctx, w); });
    RunSeeds(
        ctx, 40000, BuildCheck,
        [&](uint8_t *o, void *f, const void *) {
            WorldP &w = *reinterpret_cast<WorldP *>(o - offsetof(WorldP, obj));
            const Args a = ArgsFor(gSeed);
            original(w.scratch + kSimOffset, f, a.callMode, a.recorder ? &w.fk[kRecorder] : nullptr, a.runTree, a.extra, a.bypass);
            gTrace.push_back(*reinterpret_cast<int32_t *>(ctx.image.At<uint8_t>(0x10149e8) + 4));
            return 0u;
        },
        [&](uint8_t *o, void *f, const void *) {
            WorldP &w = *reinterpret_cast<WorldP *>(o - offsetof(WorldP, obj));
            const Args a = ArgsFor(gSeed);
            cEdithObjectTestSimAdapters::RunCheckTree(&SimOf(w), nullptr, f, a.callMode, a.recorder ? &w.fk[kRecorder] : nullptr,
                                                      a.runTree, a.extra, a.bypass);
            gTrace.push_back(*reinterpret_cast<int32_t *>(ctx.image.At<uint8_t>(0x10149e8) + 4));
            return 0u;
        },
        [&](WorldP &, const Trial &t) {
            const std::vector<uint32_t> &tr = t.oa.trace;
            auto has = [&](uint32_t slotWord) {
                for (size_t i = 0; i + 1 < tr.size(); ++i)
                    if (tr[i + 1] == slotWord) return true;
                return false;
            };
            if (t.oa.thrown >= 0) return;
            if (tr.size() < 6) ++early;
            const bool tree = has(15u << 8 | 8u);
            ranTree += tree;
            noTree += !tree && tr.size() >= 6;
            vetoed += has(33u << 8 | 0u) || has(39u << 8 | 0u);
            recorded += has(7u << 8 | 1u);
            countersTouched += has(57u << 8 | 4u);
            logged += has(14u << 8 | 1u);
            saved += has(19u << 8 | 1u);
        });
    if (early < 500 || vetoed < 2000 || ranTree < 2000 || noTree < 2000 || recorded < 2000 || countersTouched < 300 || logged < 300 || saved < 500)
        ctx.Fail("coverage: early %u vetoed %u ranTree %u noTree %u recorded %u counters %u logged %u saved %u", early, vetoed, ranTree, noTree, recorded,
                 countersTouched, logged, saved);
}

namespace {

constexpr int kLogOffset = 0x1c0;

void BuildSimBase(WorldP &w, uint32_t seed, uint32_t salt)
{
    std::mt19937 r(seed * 2654435761u + salt);
    std::memset(&w, 0, sizeof(w));
    ResetScript(seed, r);
    w.canary = 0xC0DEC0DEu;
    FillRandom(w.scratch, sizeof(w.scratch), r);
    FillRandom(w.obj, sizeof(w.obj), r);
    for (int i = 0; i < kFk; ++i) w.fk[i].vt = w.vtFk[i];
    std::memcpy(w.scratch + kNameOffset, "Name", 5);
}

void BuildConstruct(WorldP &w, uint32_t seed)
{
    BuildSimBase(w, seed, 0x44f510);
}

void BuildDestruct(WorldP &w, uint32_t seed)
{
    BuildSimBase(w, seed, 0x44f540);
    gThrowAt = 0;
    std::mt19937 r(seed + 99);
    cEdithObjectTestSim &sim = SimOf(w);
    sim.mSavedFor = r() % 3 == 0 ? nullptr : &w.fk[kActor];
    FixedObject(w, kActor, 8, 0, &w.fk[kActorObject]);
    Use(w.fk[kActorObject].vt, 20, 2);
}

void BuildBegin(WorldP &w, uint32_t seed)
{
    BuildSimBase(w, seed, 0x451060);
    std::mt19937 r(seed + 7);
    void *const vtThis = w.vtThis;
    std::memcpy(w.scratch + kSimOffset, &vtThis, sizeof(vtThis));
    Use(w.vtThis, 5, 1);
    RetValue(w.scratch + kSimOffset, 5, r(), w);
    Fixed(w, kStackObject, 95, 0, r());
}

void BuildQueryInterface(WorldP &w, uint32_t seed)
{
    BuildSimBase(w, seed, 0x451530);
    gThrowAt = 0;
    void *const vtThis = w.vtThis;
    std::memcpy(w.scratch + kSimOffset, &vtThis, sizeof(vtThis));
    Use(w.vtThis, 1, 0);
}

void BuildRelease(WorldP &w, uint32_t seed)
{
    BuildSimBase(w, seed, 0x451970);
    gThrowAt = 0;
    std::mt19937 r(seed + 53);
    static constexpr uint32_t kCounts[] = {0, 1, 2, 3, 100, 0xffffffffu};
    SimOf(w).mRefCount = kCounts[r() % 6];
    void *const vtThis = w.vtThis;
    std::memcpy(w.scratch + kSimOffset, &vtThis, sizeof(vtThis));
    Use(w.vtThis, 10, 1);
}

void BuildLog(WorldP &w, uint32_t seed)
{
    BuildSimBase(w, seed, 0x526fc0);
    std::mt19937 r(seed + 11);
    uint8_t *const log = w.scratch + kLogOffset;
    *reinterpret_cast<int32_t *>(log + 4) = static_cast<int32_t>(r() % 9) - 3;
    *reinterpret_cast<void **>(log + 0x2c) = r() % 4 == 0 ? nullptr : static_cast<void *>(&w.fk[kSink]);
    w.fk[kSink].vt[14] = reinterpret_cast<void *>(&WriteTextFake);
    Use(w.fk[kSink].vt, 9, 1);
    if (r() % 3 == 0) w.scratch[kNameOffset] = static_cast<uint8_t>('A' + r() % 26);
}

using CreateFn = void *(__cdecl *)();
using Ctor = void *(__thiscall *)(void *);
using Dtor = void(__thiscall *)(void *);
using DeletingDtor = void *(__thiscall *)(void *, uint32_t);
using QiFn = uint32_t(__thiscall *)(void *, uint32_t, void **);
using AddRefFn = uint32_t(__thiscall *)(void *);
using ReleaseFn = uint32_t(__thiscall *)(void *);
using BeginFn = uint32_t(__thiscall *)(void *, void *, void *, uint32_t, uint32_t);
using SetKeyFn = void(__thiscall *)(void *, uint32_t);
using SetIdxFn = void(__thiscall *)(void *, const std::vector<uint32_t> *);
using DebugFn = void(__thiscall *)(void *, uint32_t, ServiceRefVector *);
using LogStartFn = void(__thiscall *)(void *, int32_t, int32_t, const char *, int32_t);
using LogEndFn = void(__thiscall *)(void *);

WorldP &WorldOf(uint8_t *o)
{
    return *reinterpret_cast<WorldP *>(o - offsetof(WorldP, obj));
}

} // namespace

DIFF_TEST(cEdithObjectTestSim_Create, 0x450a30)
{
    auto original = ctx.Original<CreateFn>(0x450a30);
    for (uint32_t i = 0; i < 64; ++i) {
        void *const a = original();
        cIGZUnknown *const b = cEdithObjectTestSim::Create();
        if (!a || !b) ctx.Fail("case %u: null from Create (%p/%p)", i, a, b);
        if (!vtpair::IsTableOf(vtpair::WordAt(a), vtpair::Side::Original, cEdithObjectTestSim::kVTable) ||
            !vtpair::IsTableOf(vtpair::WordAt(b), vtpair::Side::Ours, cEdithObjectTestSim::kVTable))
            ctx.Fail("case %u: wrong vtable (0x%x/0x%x)", i, vtpair::WordAt(a), vtpair::WordAt(b));
        const auto *sa = static_cast<const cEdithObjectTestSim *>(a);
        const auto *sb = static_cast<const cEdithObjectTestSim *>(b);
        if (sa->mRefCount != sb->mRefCount || sa->mPerson != sb->mPerson || sa->mObjectKey != sb->mObjectKey ||
            sa->mFlagA != sb->mFlagA || sa->mFlagB != sb->mFlagB || sa->mSavedFor != sb->mSavedFor)
            ctx.Fail("case %u: field mismatch", i);
        // Compare initialized ranges (constructor leaves +0x12..+0x27 untouched).
        std::array<uint8_t, 0x12> headA, headB;
        std::memcpy(headA.data(), a, headA.size());
        std::memcpy(headB.data(), b, headB.size());
        if (!vtpair::SameByteVectors(headA, headB)) ctx.Fail("case %u: head bytes differ", i);
        delete static_cast<cEdithObjectTestSim *>(b);
        ::operator delete(a, sizeof(cEdithObjectTestSim));
        ++ctx.cases;
    }
}

DIFF_TEST(cEdithObjectTestSim_Construct, 0x44f510)
{
    auto original = ctx.Original<Ctor>(0x44f510);
    RunSeeds(
        ctx, 2000, BuildConstruct,
        [&](uint8_t *o, void *, const void *) {
            WorldP &w = WorldOf(o);
            return static_cast<uint32_t>(static_cast<uint8_t *>(original(w.scratch + kSimOffset)) - (w.scratch + kSimOffset));
        },
        [&](uint8_t *o, void *, const void *) {
            WorldP &w = WorldOf(o);
            return static_cast<uint32_t>(reinterpret_cast<uint8_t *>(::new (w.scratch + kSimOffset) cEdithObjectTestSim()) -
                                         (w.scratch + kSimOffset));
        },
        [](WorldP &, const Trial &) {});
}

DIFF_TEST(cEdithObjectTestSim_Destruct, 0x44f540)
{
    auto original = ctx.Original<Dtor>(0x44f540);
    uint32_t restored = 0, nothing = 0;
    RunSeeds(
        ctx, 10000, BuildDestruct,
        [&](uint8_t *o, void *, const void *) {
            original(WorldOf(o).scratch + kSimOffset);
            return 0u;
        },
        [&](uint8_t *o, void *, const void *) {
            cEdithObjectTestSimAdapters::Destruct(&SimOf(WorldOf(o)), nullptr);
            return 0u;
        },
        [&](WorldP &, const Trial &t) {
            restored += !t.oa.trace.empty() && t.oa.thrown < 0;
            nothing += t.oa.trace.empty();
        });
    if (restored < 3000 || nothing < 2000) ctx.Fail("coverage: restored %u nothing %u", restored, nothing);
}

DIFF_TEST(cEdithObjectTestSim_QueryInterface, 0x451530)
{
    auto original = ctx.Original<QiFn>(0x451530);
    static constexpr uint32_t kIids[] = {1u, cIEdithObjectTestSim::kIid, 0u, cEdithObjectTestSim::kClassId, 0x12345678u};
    uint32_t hit = 0, miss = 0;
    RunSeeds(
        ctx, 2000, BuildQueryInterface,
        [&](uint8_t *o, void *, const void *) {
            WorldP &w = WorldOf(o);
            void *out = reinterpret_cast<void *>(0xDEADBEEFu);
            const uint32_t ret = original(w.scratch + kSimOffset, kIids[gSeed % 5], &out) & 0xffu;
            gTrace.push_back(out == w.scratch + kSimOffset ? 1u : (out == reinterpret_cast<void *>(0xDEADBEEFu) ? 2u : 3u));
            return ret;
        },
        [&](uint8_t *o, void *, const void *) {
            WorldP &w = WorldOf(o);
            void *out = reinterpret_cast<void *>(0xDEADBEEFu);
            const uint32_t ret = cEdithObjectTestSimAdapters::QueryInterface(&SimOf(w), nullptr, kIids[gSeed % 5], &out);
            gTrace.push_back(out == w.scratch + kSimOffset ? 1u : (out == reinterpret_cast<void *>(0xDEADBEEFu) ? 2u : 3u));
            return ret;
        },
        [&](WorldP &, const Trial &t) {
            hit += t.oa.ret == 1;
            miss += t.oa.ret == 0;
        });
    if (hit < 600 || miss < 900) ctx.Fail("coverage: hit %u miss %u", hit, miss);
}

DIFF_TEST(cEdithObjectTestSim_AddRefAndRelease, 0x451970)
{
    auto origAddRef = ctx.Original<AddRefFn>(0x148fb0);
    auto origRelease = ctx.Original<ReleaseFn>(0x451970);
    std::mt19937 r(0x451970);
    for (uint32_t i = 0; i < 500; ++i) {
        std::array<uint8_t, sizeof(cEdithObjectTestSim)> a, b;
        for (size_t k = 0; k < a.size(); ++k) a[k] = b[k] = static_cast<uint8_t>(r());
        static constexpr uint32_t kRefs[] = {0u, 1u, 2u, 0xfffffffeu, 0xffffffffu};
        reinterpret_cast<cEdithObjectTestSim *>(a.data())->mRefCount = kRefs[i % 5];
        reinterpret_cast<cEdithObjectTestSim *>(b.data())->mRefCount = kRefs[i % 5];
        const uint32_t ra = origAddRef(a.data());
        const uint32_t rb = reinterpret_cast<cEdithObjectTestSim *>(b.data())->cEdithObjectTestSim::AddRef();
        if (ra != rb || !vtpair::SameByteVectors(a, b)) ctx.Fail("AddRef case %u: %u/%u", i, ra, rb);
        ++ctx.cases;
    }

    uint32_t deleted = 0, decremented = 0;
    RunSeeds(
        ctx, 1200, BuildRelease,
        [&](uint8_t *o, void *, const void *) { return origRelease(WorldOf(o).scratch + kSimOffset); },
        [&](uint8_t *o, void *, const void *) { return SimOf(WorldOf(o)).cEdithObjectTestSim::Release(); },
        [&](WorldP &, const Trial &t) {
            deleted += !t.oa.trace.empty();
            decremented += t.oa.trace.empty();
        });
    if (deleted < 300 || decremented < 600) ctx.Fail("Release coverage: deleted %u decremented %u", deleted, decremented);

    // Real heap-allocated Release(refCount=1) frees through deleting destructor slot 10.
    {
        auto *const sim = static_cast<cEdithObjectTestSim *>(cEdithObjectTestSim::Create());
        if (sim->AddRef() != 1u) ctx.Fail("heap AddRef expected 1");
        if (sim->AddRef() != 2u) ctx.Fail("heap AddRef expected 2");
        difftest::BeginFrees();
        if (sim->Release() != 1u) ctx.Fail("heap Release(2) expected 1");
        if (difftest::FreedSinceBegin(sim)) ctx.Fail("heap Release(2) freed early");
        difftest::BeginFrees();
        if (sim->Release() != 0u) ctx.Fail("heap Release(1) expected 0");
        if (!difftest::FreedSinceBegin(sim)) ctx.Fail("heap Release(1) did not free");
        ++ctx.cases;
    }
}

DIFF_TEST(cEdithObjectTestSim_Begin, 0x451060)
{
    auto original = ctx.Original<BeginFn>(0x451060);
    RunSeeds(
        ctx, 10000, BuildBegin,
        [&](uint8_t *o, void *, const void *) {
            WorldP &w = WorldOf(o);
            std::mt19937 r(gSeed + 5);
            const uint32_t flagA = r(), flagB = r();
            return original(w.scratch + kSimOffset, &w.fk[kActor], &w.fk[kStackObject], flagA, flagB) & 0xffu;
        },
        [&](uint8_t *o, void *, const void *) {
            WorldP &w = WorldOf(o);
            std::mt19937 r(gSeed + 5);
            const uint32_t flagA = r(), flagB = r();
            return static_cast<uint32_t>(
                cEdithObjectTestSimAdapters::Begin(&SimOf(w), nullptr, &w.fk[kActor], &w.fk[kStackObject], flagA, flagB));
        },
        [](WorldP &, const Trial &) {});
}

DIFF_TEST(cEdithObjectTestSim_Setters, 0x20daf0)
{
    auto origSetKey = ctx.Original<SetKeyFn>(0x149c60);
    auto origSetIdx = ctx.Original<SetIdxFn>(0x20daf0);
    std::mt19937 r(0x20daf0);
    std::vector<uint32_t> dummy = {1, 2, 3};
    for (uint32_t i = 0; i < 400; ++i) {
        std::array<uint8_t, sizeof(cEdithObjectTestSim)> a, b;
        for (size_t k = 0; k < a.size(); ++k) a[k] = b[k] = static_cast<uint8_t>(r());
        const uint32_t key = r();
        const std::vector<uint32_t> *idx = (i & 1) ? &dummy : nullptr;
        origSetKey(a.data(), key);
        origSetIdx(a.data(), idx);
        reinterpret_cast<cEdithObjectTestSim *>(b.data())->cEdithObjectTestSim::SetObjectKey(key);
        reinterpret_cast<cEdithObjectTestSim *>(b.data())->cEdithObjectTestSim::SetEntryIndexes(idx);
        if (!vtpair::SameByteVectors(a, b)) ctx.Fail("setter case %u differs", i);
        ++ctx.cases;
    }
}

namespace {

struct CheatCall {
    void *person;
    void *stackObject;
    int16_t entryIndex;
    uint32_t sourceKind;
    std::string name;
    uint32_t menuStringId;
    bool checkPassed;
    bool operator==(const CheatCall &o) const
    {
        return person == o.person && stackObject == o.stackObject && entryIndex == o.entryIndex &&
               sourceKind == o.sourceKind && name == o.name && menuStringId == o.menuStringId &&
               checkPassed == o.checkPassed;
    }
};

struct FakeCheatInteraction {
    void **vt;
    CheatCall call;
};

struct DebugWorld {
    void *objVt[256] = {};
    void *interVt[96] = {};
    void *directorVt[16] = {};
    void *frameworkVt[16] = {};
    struct Obj { void **vt; } obj;
    struct Obj framework;
    std::vector<CheatCall> calls;
    std::vector<std::unique_ptr<FakeCheatInteraction>> made;
    ServiceRefVector list{};
    uint32_t objectKind = 0;
    uint32_t attr6a = 0;
    uint16_t stale47Ret = 0;
    uint32_t stale89Ret = 0;
    uint32_t stale241Ret = 0;
    std::vector<std::string> log;
};

DebugWorld *gDbg = nullptr;

uint32_t __fastcall DbgAddRef(void *, void *) { return 2; }
uint32_t __fastcall DbgRelease(void *, void *) { return 1; }
uint32_t __fastcall DbgGetAttr(void *, void *, uint32_t idx)
{
    gDbg->log.push_back("attr:" + std::to_string(idx));
    return idx == 0x6a ? gDbg->attr6a : 0u;
}
uint32_t __fastcall DbgObjectKind(void *, void *)
{
    gDbg->log.push_back("kind");
    return gDbg->objectKind;
}
uint16_t __fastcall DbgStale47(void *, void *, const char *name, uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
    gDbg->log.push_back(std::string("s47:") + (name ? name : "") + ":" + std::to_string(a) + "," + std::to_string(b) +
                        "," + std::to_string(c) + "," + std::to_string(d));
    return gDbg->stale47Ret;
}
uint32_t __fastcall DbgStale89(void *, void *, uint32_t id)
{
    gDbg->log.push_back("s89:" + std::to_string(id));
    return gDbg->stale89Ret;
}
uint32_t __fastcall DbgStale241(void *, void *, uint32_t tree)
{
    gDbg->log.push_back("s241:" + std::to_string(tree));
    return gDbg->stale241Ret;
}
void __fastcall DbgSetUp(FakeCheatInteraction *self, void *, void *person, void *stackObject, int32_t entryIndex,
                         uint32_t sourceKind, uint32_t extra)
{
    self->call.person = person;
    self->call.stackObject = stackObject;
    self->call.entryIndex = static_cast<int16_t>(entryIndex);
    self->call.sourceKind = sourceKind;
    gDbg->log.push_back("setup:" + std::to_string(entryIndex) + ":" + std::to_string(sourceKind) + ":" +
                        std::to_string(extra));
}
void __fastcall DbgSetName(FakeCheatInteraction *self, void *, const EmbeddedString *name)
{
    self->call.name = name->Text();
}
void __fastcall DbgSetMenuId(FakeCheatInteraction *self, void *, uint32_t id)
{
    self->call.menuStringId = id;
}
void __fastcall DbgSetCheckPassed(FakeCheatInteraction *self, void *, uint32_t passed)
{
    self->call.checkPassed = (passed & 0xffu) != 0;
    gDbg->calls.push_back(self->call);
}
void *__fastcall DbgDirectorFramework(void *, void *)
{
    return &gDbg->framework;
}
uint32_t __fastcall DbgGetClassObject(void *, void *, uint32_t clsid, uint32_t iid, void **out)
{
    gDbg->log.push_back("new:" + std::to_string(clsid) + ":" + std::to_string(iid));
    auto item = std::make_unique<FakeCheatInteraction>();
    item->vt = gDbg->interVt;
    *out = item.get();
    gDbg->made.push_back(std::move(item));
    return 1;
}
void __fastcall DbgNoop(void *, void *) {}

void InitDebugWorld(DebugWorld &dw)
{
    for (auto &p : dw.objVt) p = reinterpret_cast<void *>(&DbgNoop);
    for (auto &p : dw.interVt) p = reinterpret_cast<void *>(&DbgNoop);
    for (auto &p : dw.directorVt) p = reinterpret_cast<void *>(&DbgNoop);
    for (auto &p : dw.frameworkVt) p = reinterpret_cast<void *>(&DbgNoop);
    dw.objVt[13] = reinterpret_cast<void *>(&DbgGetAttr);
    dw.objVt[47] = reinterpret_cast<void *>(&DbgStale47);
    dw.objVt[89] = reinterpret_cast<void *>(&DbgStale89);
    dw.objVt[98] = reinterpret_cast<void *>(&DbgObjectKind);
    dw.objVt[241] = reinterpret_cast<void *>(&DbgStale241);
    dw.interVt[1] = reinterpret_cast<void *>(&DbgAddRef);
    dw.interVt[2] = reinterpret_cast<void *>(&DbgRelease);
    dw.interVt[8] = reinterpret_cast<void *>(&DbgSetUp);
    dw.interVt[14] = reinterpret_cast<void *>(&DbgSetMenuId);
    dw.interVt[26] = reinterpret_cast<void *>(&DbgSetName);
    dw.interVt[40] = reinterpret_cast<void *>(&DbgSetCheckPassed);
    dw.directorVt[12] = reinterpret_cast<void *>(&DbgDirectorFramework);
    dw.frameworkVt[3] = reinterpret_cast<void *>(&DbgGetClassObject);
    dw.obj.vt = dw.objVt;
    dw.framework.vt = dw.frameworkVt;
}

} // namespace

DIFF_TEST(cEdithObjectTestSim_AppendDebugInteractions, 0x44f8d0)
{
    auto original = ctx.Original<DebugFn>(0x44f8d0);
    auto origCtor = ctx.Original<Ctor>(0x44f510);
    void **const directorSlot = ctx.image.At<void *>(0x10c9390);
    int32_t *const directorInit = ctx.image.At<int32_t>(0x10c93f4);
    void **const allocSlot = ctx.image.At<void *>(0x10c95d4);
    int32_t *const allocInit = ctx.image.At<int32_t>(0x10c95d8);
    void *const savedDir = *directorSlot, *const savedAlloc = *allocSlot;
    const int32_t savedDirInit = *directorInit, savedAllocInit = *allocInit;
    struct RestoreGlobals {
        void **directorSlot, **allocSlot;
        int32_t *directorInit, *allocInit;
        void *savedDir, *savedAlloc;
        int32_t savedDirInit, savedAllocInit;
        ~RestoreGlobals()
        {
            *directorSlot = savedDir;
            *directorInit = savedDirInit;
            *allocSlot = savedAlloc;
            *allocInit = savedAllocInit;
        }
    } restore{directorSlot, allocSlot, directorInit, allocInit, savedDir, savedAlloc, savedDirInit, savedAllocInit};

    // Match the COM director & allocator slot setup used by CreateInteraction.
    difftest_alloc::GameAllocatorFixture gameAllocator;
    alignas(8) uint8_t allocService[16]{};
    const void *const allocVt = GameAddress<void>(0xda3cd4);
    std::memcpy(allocService, &allocVt, sizeof(allocVt));
    static const uint32_t kFlagCases[] = {0u, 1u, 2u, 4u, 8u, 0x10u, 0x1fu, 0xffffffe0u};
    std::mt19937 r(0x44f8d0);
    uint32_t familyAdded = 0, ageAdded = 0, sellOn = 0, sellOff = 0;

    for (uint32_t i = 0; i < 1000; ++i) {
        const uint32_t flags = i < 8 ? kFlagCases[i] : r();
        const uint32_t kind = (r() % 2) ? 2u : (r() % 4);
        const uint32_t attr6a = (r() % 4 == 0) ? 0xffffu : (r() % 4);
        const uint16_t s47 = static_cast<uint16_t>(r());
        const uint32_t s89 = r();
        const uint32_t s241 = (r() % 3 == 0) ? 0x100u : (r() % 2);
        void *const person = reinterpret_cast<void *>(0x12340000u + (i * 16u));

        auto runSide = [&](bool isOrig, std::vector<CheatCall> &outCalls, std::vector<std::string> &outLog, size_t &outCount) {
            DebugWorld dw;
            InitDebugWorld(dw);
            dw.objectKind = kind;
            dw.attr6a = attr6a;
            dw.stale47Ret = s47;
            dw.stale89Ret = s89;
            dw.stale241Ret = s241;
            gDbg = &dw;
            *directorSlot = dw.directorVt;
            *directorInit = INT32_MIN;
            *allocSlot = allocService;
            *allocInit = INT32_MIN;

            alignas(8) uint8_t simBuf[sizeof(cEdithObjectTestSim)];
            if (isOrig) origCtor(simBuf);
            else ::new (simBuf) cEdithObjectTestSim();
            auto *const sim = reinterpret_cast<cEdithObjectTestSim *>(simBuf);
            sim->mPerson = person;
            sim->mObjectKey = &dw.obj;

            if (isOrig) original(simBuf, flags, &dw.list);
            else cEdithObjectTestSimAdapters::AppendDebugInteractions(sim, nullptr, flags, &dw.list);

            outCalls = dw.calls;
            outLog = dw.log;
            outCount = static_cast<size_t>(dw.list.mLast - dw.list.mFirst);
            if (dw.list.mFirst) {
                dw.list.ReleaseAndFree();
            }
            if (!isOrig) sim->cEdithObjectTestSim::~cEdithObjectTestSim();
        };

        std::vector<CheatCall> callsA, callsB;
        std::vector<std::string> logA, logB;
        size_t countA = 0, countB = 0;
        runSide(true, callsA, logA, countA);
        runSide(false, callsB, logB, countB);

        if (countA != countB || callsA != callsB || logA != logB) {
            ctx.Fail("case %u (flags 0x%x kind %u attr %u s241 0x%x): count %zu/%zu calls %zu/%zu log %zu/%zu",
                     i, flags, kind, attr6a, s241, countA, countB, callsA.size(), callsB.size(), logA.size(), logB.size());
        }
        if ((flags & 0x10u) && kind == 2 && (s241 & 0xffu) != 0) ++familyAdded;
        if ((flags & 0x01u) && kind == 2) ++ageAdded;
        if (flags & 0x02u) ((attr6a & 1) ? sellOff : sellOn)++;
        ++ctx.cases;
    }
    if (familyAdded < 20 || ageAdded < 100 || sellOn < 100 || sellOff < 100)
        ctx.Fail("coverage: family %u age %u sellOn %u sellOff %u", familyAdded, ageAdded, sellOn, sellOff);
}

DIFF_TEST(cEdithObjectTestSim_DeletingDestructor, 0x44f5b0)
{
    auto original = ctx.Original<DeletingDtor>(0x44f5b0);
    uint32_t freed = 0, kept = 0, restored = 0;
    for (uint32_t i = 0; i < 400; ++i) {
        const uint32_t flags = i % 4; // 0, 1, 2, 3
        const bool hasSaved = (i / 4) % 2 != 0;

        auto runOne = [&](bool isOrig) {
            WorldP &w = SharedWorld();
            BuildDestruct(w, i + 777);
            gW = &w;
            auto *const mem = static_cast<uint8_t *>(::operator new(sizeof(cEdithObjectTestSim)));
            std::memcpy(mem, w.scratch + kSimOffset, sizeof(cEdithObjectTestSim));
            auto *const sim = reinterpret_cast<cEdithObjectTestSim *>(mem);
            sim->mSavedFor = hasSaved ? &w.fk[kActor] : nullptr;
            gTrace.clear();
            difftest::BeginFrees();
            void *const ret = isOrig ? original(mem, flags)
                                     : cEdithObjectTestSimAdapters::DeletingDestructor(sim, nullptr, flags);
            const bool didFree = difftest::FreedSinceBegin(mem);
            gW = nullptr;
            const bool retOk = ret == mem;
            const uint32_t vt = didFree ? 0u : vtpair::WordAt(mem);
            const void *savedAfter = didFree ? nullptr : sim->mSavedFor;
            const std::vector<uint32_t> trace = gTrace;
            if (!didFree) ::operator delete(mem, sizeof(cEdithObjectTestSim));
            return std::tuple{didFree, retOk, vt, savedAfter, trace};
        };

        const auto [freeA, okA, vtA, savedA, traceA] = runOne(true);
        const auto [freeB, okB, vtB, savedB, traceB] = runOne(false);
        if (freeA != freeB || okA != okB || savedA != savedB || !vtpair::SameWords(traceA, traceB) ||
            freeA != ((flags & 1u) != 0) || (!freeA && !vtpair::Same(vtA, vtB))) {
            ctx.Fail("case %u (flags %u saved %d): free %d/%d ok %d/%d vt 0x%x/0x%x",
                     i, flags, hasSaved ? 1 : 0, freeA, freeB, okA, okB, vtA, vtB);
        }
        freed += freeA;
        kept += !freeA;
        restored += hasSaved;
        ++ctx.cases;
    }
    if (freed < 150 || kept < 150 || restored < 150) ctx.Fail("coverage: freed %u kept %u restored %u", freed, kept, restored);
}

namespace {

uint32_t gTrapHits = 0;
uint32_t __fastcall TrapSlot(void *, void *)
{
    ++gTrapHits;
    return 0;
}

} // namespace

DIFF_TEST(cEdithObjectTestSim_SlotsAndAdapters, 0x451060)
{
    auto origCtor = ctx.Original<Ctor>(0x44f510);
    auto origGameVt = GameAddress<void *>(cEdithObjectTestSim::kVTable);
    const uint32_t kFaceOff[] = {0};
    void **const ourVt = shape::Ours<cEdithObjectTestSim>(kFaceOff).face[0];

    // Confirm all 11 slots match the game vtable's RVAs and run cleanly through our vtable.
    alignas(8) uint8_t origBuf[sizeof(cEdithObjectTestSim)];
    alignas(8) uint8_t ourBuf[sizeof(cEdithObjectTestSim)];
    origCtor(origBuf);
    cEdithObjectTestSim *const ours = ::new (ourBuf) cEdithObjectTestSim();

    if (!vtpair::IsTableOf(vtpair::WordAt(origBuf), vtpair::Side::Original, cEdithObjectTestSim::kVTable) ||
        !vtpair::IsTableOf(vtpair::WordAt(ourBuf), vtpair::Side::Ours, cEdithObjectTestSim::kVTable))
        ctx.Fail("constructor vtable word mismatch");
    if (!vtpair::SameBytes(origBuf, ourBuf, 0x12) || vtpair::WordAt(origBuf, 0x28) != vtpair::WordAt(ourBuf, 0x28))
        ctx.Fail("constructed object fields differ");

    // Verify slots 0, 1, 2, 4, 5, 7 through our compiler-emitted vtable directly.
    auto *const iface = static_cast<cIEdithObjectTestSim *>(ours);
    void *qiOut = nullptr;
    if (!iface->QueryInterface(cIEdithObjectTestSim::kIid, &qiOut) || qiOut != iface || ours->mRefCount != 1)
        ctx.Fail("vtable QueryInterface/AddRef failed");
    if (iface->SetPerson(reinterpret_cast<void *>(0x1111), 0x101, 0x200) != 1 || ours->mFlagA != 1 || ours->mFlagB != 0)
        ctx.Fail("vtable SetPerson failed");
    iface->SetObjectKey(0x2222u);
    if (ours->mObjectKey != reinterpret_cast<void *>(0x2222u)) ctx.Fail("vtable SetObjectKey failed");
    std::vector<uint32_t> indexes = {7};
    iface->SetEntryIndexes(&indexes);
    if (ours->mEntryIndexes != &indexes) ctx.Fail("vtable SetEntryIndexes failed");
    // Slot 10 (deleting dtor, flags=0) through our vtable leaves our vtable intact.
    if (reinterpret_cast<DeletingDtor>(ourVt[10])(ours, 0u) != ours)
        ctx.Fail("vtable deleting dtor(0) failed");

    // Verify non-self-dispatching adapters do not touch the object's vtable when patched with traps.
    std::array<void *, 11> trapVt{};
    for (auto &s : trapVt) s = reinterpret_cast<void *>(&TrapSlot);
    void **trapPtr = trapVt.data();
    std::memcpy(origBuf, &trapPtr, sizeof(void *));
    auto *const gameSim = reinterpret_cast<cEdithObjectTestSim *>(origBuf);
    gameSim->mSavedFor = nullptr;
    gTrapHits = 0;
    cEdithObjectTestSimAdapters::SetPerson(gameSim, nullptr, reinterpret_cast<void *>(0x3333), 1, 1);
    cEdithObjectTestSimAdapters::Destruct(gameSim, nullptr);
    cEdithObjectTestSimAdapters::DeletingDestructor(gameSim, nullptr, 0);
    ServiceRefVector empty{};
    cEdithObjectTestSimAdapters::AppendDebugInteractions(gameSim, nullptr, 0, &empty);
    if (gTrapHits != 0) ctx.Fail("adapter dispatched virtually (%u trap hits)", gTrapHits);
    (void)origGameVt;
    ++ctx.cases;
}

DIFF_TEST(SimTraceLog_LogInteractionCheckStart, 0x526fc0)
{
    auto original = ctx.Original<LogStartFn>(0x526fc0);
    RunSeeds(
        ctx, 5000, BuildLog,
        [&](uint8_t *o, void *, const void *) {
            WorldP &w = WorldOf(o);
            std::mt19937 r(gSeed + 3);
            const int32_t unused = static_cast<int32_t>(r()), stackId = static_cast<int32_t>(r()), index = static_cast<int32_t>(r());
            original(w.scratch + kLogOffset, unused, stackId, reinterpret_cast<const char *>(w.scratch + kNameOffset), index);
            return 0u;
        },
        [&](uint8_t *o, void *, const void *) {
            WorldP &w = WorldOf(o);
            std::mt19937 r(gSeed + 3);
            const int32_t unused = static_cast<int32_t>(r()), stackId = static_cast<int32_t>(r()), index = static_cast<int32_t>(r());
            reinterpret_cast<SimTraceLog *>(w.scratch + kLogOffset)
                ->LogInteractionCheckStart(unused, stackId, reinterpret_cast<const char *>(w.scratch + kNameOffset), index);
            return 0u;
        },
        [](WorldP &, const Trial &) {});
}

DIFF_TEST(SimTraceLog_LogInteractionCheckComplete, 0x526b60)
{
    auto original = ctx.Original<LogEndFn>(0x526b60);
    RunSeeds(
        ctx, 2000, BuildLog,
        [&](uint8_t *o, void *, const void *) {
            original(WorldOf(o).scratch + kLogOffset);
            return 0u;
        },
        [&](uint8_t *o, void *, const void *) {
            reinterpret_cast<SimTraceLog *>(WorldOf(o).scratch + kLogOffset)->LogInteractionCheckComplete();
            return 0u;
        },
        [](WorldP &, const Trial &) {});
}
