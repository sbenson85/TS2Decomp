// Differential tests for cTSAnimTable (lane 261120c, row AN-5c): the constructor 0x1ef6e0, the factory 0x1ef880 and the
// bodies of its two vtables (0xda6990, 17 slots; the persist face 0xda69d8 at +4, 12 slots). Built on
// tests/anim_res_fixture.h (read only):
//   - each body is called through this file's copy of its vtable (the image's bodies on the original side, ours on
//     ours); slots 1, 5, 7 and 16 and the face's 6 and 7 are shims that log the call (and the probes), may throw, then
//     run this side's body or answer as decoys from the case's words (slot 16's a bool with garbage upper bits);
//   - the string sets (evfx fakes 0 and 5, the copy's 3), the set's persist resource (1), the file reference (2) and a
//     set held before the constructor (4) log every call, may throw at any of them (gThrowAt), log the probes and run
//     gMutate; the set's slot 7 writes the case's text into the cRZString it is handed (the image's string code: its
//     blocks come from the fixture's operator new, which may fail);
//   - the director framework (svcfx fake 0, slot 3 GetClassObject) logs the class, iid and *out, may throw (before or
//     after writing *out) and hands out the case's fake; asking for the framework is logged and may fill +0x10 first.
#include "anim_res_fixture.h"
#include "ts/cTSAnimTable.h"
#include "vt_pairs.h"

namespace {

using namespace arfx;
using anfx::Addr;
using anfx::Paths;

constexpr uint32_t kTableCtor = 0x1ef6e0, kTableCreate = 0x1ef880, kVtRva = 0xda6990, kFaceVtRva = 0xda69d8;
constexpr unsigned kSlots = 17, kFaceSlots = 12;
enum : uint32_t { evShim = 0x7a00, evDirectorCall = 0x7ad0, evFramework = 0x7ad1, evMutated = 0x7a99 };

void Mark(difftest::Context &ctx, int side) { ctx.Mark(side ? "ours" : "original"); }

// ---- this side's bodies ----
void *OurSlot(unsigned slot)
{
    switch (slot) {
    case 0: return reinterpret_cast<void *>(&cTSAnimTableAdapters::QueryInterface);
    case 3: return reinterpret_cast<void *>(&cTSAnimTableAdapters::Clone);
    case 4: return reinterpret_cast<void *>(&cTSAnimTableAdapters::Load);
    case 5: return reinterpret_cast<void *>(&cTSAnimTableAdapters::LoadFromFile);
    case 6: return reinterpret_cast<void *>(&cTSAnimTableAdapters::GetGroup);
    case 7: return reinterpret_cast<void *>(&cTSAnimTableAdapters::GetInstance);
    case 8: return reinterpret_cast<void *>(&cTSAnimTableAdapters::GetString);
    case 9: return reinterpret_cast<void *>(&cTSAnimTableAdapters::GetStringInto);
    case 10: return reinterpret_cast<void *>(&cTSAnimTableAdapters::GetComment);
    case 11: return reinterpret_cast<void *>(&cTSAnimTableAdapters::GetCount);
    case 12: return reinterpret_cast<void *>(&cTSAnimTableAdapters::LowerCaseAll);
    case 15: return reinterpret_cast<void *>(&cTSAnimTableAdapters::DeletingDestructor);
    case 16: return reinterpret_cast<void *>(&cTSAnimTableAdapters::UsesAnyLanguage);
    default: return GameAddress<void *>(kVtRva)[slot]; // 1, 2, 13, 14: shared bodies, the image's
    }
}
void *OurFaceSlot(unsigned slot)
{
    switch (slot) {
    case 3: return reinterpret_cast<void *>(&cTSAnimTableFaceAdapters::GetKey);
    case 5: return reinterpret_cast<void *>(&cTSAnimTableFaceAdapters::GetType);
    case 6: return reinterpret_cast<void *>(&cTSAnimTableFaceAdapters::GetGroup);
    case 7: return reinterpret_cast<void *>(&cTSAnimTableFaceAdapters::GetInstance);
    default: return GameAddress<void *>(kFaceVtRva)[slot];
    }
}
int gSide = 0;
void *Body(unsigned slot) { return gSide ? OurSlot(slot) : GameAddress<void *>(kVtRva)[slot]; }
void *FaceBody(unsigned slot) { return gSide ? OurFaceSlot(slot) : GameAddress<void *>(kFaceVtRva)[slot]; }

// ---- the shims ----
enum : unsigned { kDecoyLoad = 1, kDecoyInstance = 2, kDecoyLanguage = 4, kDecoyFaceGroup = 8, kDecoyFaceInstance = 16 };
unsigned gDecoys = 0;
uint32_t gDecoyWords[8];
unsigned gDecoyCalls = 0;
uint32_t NextDecoy() { return gDecoyWords[gDecoyCalls++ % 8]; }

void ShimEntry(unsigned id, const void *self)
{
    Ev(evShim + id), Ev(Rec(P(self)));
    MayThrow();
}
using Fn0 = uint32_t(__fastcall *)(void *, void *);
using Fn1 = uint32_t(__fastcall *)(void *, void *, uint32_t);
using Fn2 = uint32_t(__fastcall *)(void *, void *, uint32_t, uint32_t);

uint32_t __fastcall ShimAddRef(void *self, void *)
{
    ShimEntry(1, self);
    return reinterpret_cast<Fn0>(Body(1))(self, nullptr);
}
uint32_t __fastcall ShimLoadFromFile(void *self, void *, uint32_t file, uint32_t instance)
{
    ShimEntry(5, self);
    Ev(Rec(file)), Ev(instance);
    if (gDecoys & kDecoyLoad) return NextDecoy();
    return reinterpret_cast<Fn2>(Body(5))(self, nullptr, file, instance);
}
uint32_t __fastcall ShimInstance(void *self, void *)
{
    ShimEntry(7, self);
    if (gDecoys & kDecoyInstance) return NextDecoy();
    return reinterpret_cast<Fn0>(Body(7))(self, nullptr);
}
uint32_t __fastcall ShimLanguage(void *self, void *)
{
    ShimEntry(16, self);
    if (gDecoys & kDecoyLanguage) return NextDecoy();
    return reinterpret_cast<Fn0>(Body(16))(self, nullptr);
}
uint32_t __fastcall ShimFaceGroup(void *self, void *)
{
    ShimEntry(0x26, self);
    if (gDecoys & kDecoyFaceGroup) return NextDecoy();
    return reinterpret_cast<Fn0>(FaceBody(6))(self, nullptr);
}
uint32_t __fastcall ShimFaceInstance(void *self, void *)
{
    ShimEntry(0x27, self);
    if (gDecoys & kDecoyFaceInstance) return NextDecoy();
    return reinterpret_cast<Fn0>(FaceBody(7))(self, nullptr);
}

void Tables(int side)
{
    gSide = side;
    for (unsigned i = 0; i < kSlots; ++i) gVt[0][i] = Body(i);
    for (unsigned i = 0; i < kFaceSlots; ++i) gVt[1][i] = FaceBody(i);
    gVt[0][1] = reinterpret_cast<void *>(&ShimAddRef);
    gVt[0][5] = reinterpret_cast<void *>(&ShimLoadFromFile);
    gVt[0][7] = reinterpret_cast<void *>(&ShimInstance);
    gVt[0][16] = reinterpret_cast<void *>(&ShimLanguage);
    gVt[1][6] = reinterpret_cast<void *>(&ShimFaceGroup);
    gVt[1][7] = reinterpret_cast<void *>(&ShimFaceInstance);
}

// ---- the fakes ----
// Texts the set's slot 7 hands out: empty, one byte, upper case, the small buffer's edges, long, non-ASCII.
const char *const kTableTexts[] = {"",
                                   "a",
                                   "A",
                                   "Sim_Walk",
                                   "ABCDEFGHIJKLMNO",
                                   "ABCDEFGHIJKLMNOP",
                                   "a-Long-Animation-Name-Of-Forty-Characters",
                                   "\xc9T\xc9",
                                   "x Y",
                                   "lower"};
unsigned gTextOrder[8], gTextCalls = 0;
bool gFillStrings = false; // slot 7 writes a text into its out string (LowerCaseAll's temporary)

uint32_t SetStringInto(Fake *self, unsigned, const uint32_t *a)
{
    if (gFillStrings) {
        const char *const text = kTableTexts[gTextOrder[gTextCalls++ % 8]];
        Slot(Ptr(a[0]), 3, P(text), uint32_t(std::strlen(text)));
    }
    return self->ret[7];
}
uint32_t SetSetString(Fake *self, unsigned, const uint32_t *a)
{
    LogString(Ptr(a[0]));
    return self->ret[10];
}

struct SetAnswers {
    uint32_t group = 0, count = 0, string = 0, into = 0, comment = 0, load = 0, instance = 0, open = 0;
};
void SetUp(Fake &set, const SetAnswers &s)
{
    set.Set(3, "", P(&gFakes[1]));
    set.Set(4, "p");
    set.Set(5, "d", s.count);
    set.Set(6, "dd", s.string);
    set.Set(7, "pdd", s.into, &SetStringInto);
    set.Set(10, "pdd", 0x5e7c0de, &SetSetString);
    set.Set(15, "pdd", s.comment);
    set.Set(20, "pd", s.load);
    set.Set(26, "", s.instance);
}
void Fakes(const SetAnswers &s)
{
    SetUp(gFakes[0], s);
    SetUp(gFakes[5], s);
    gFakes[5].ret[5] = s.count ^ 1, gFakes[5].ret[26] = s.instance ^ 0x8001; // a swapped-in set answers otherwise
    gFakes[1].Set(6, "", s.group);
    gFakes[2].Set(5, "dd", s.open);
    gFakes[3].Set(4, "p");
}

// The director (GetClassObject): logs the class, iid and *out; answers the case's fakes in turn (0: declines); may throw
// at its call (before writing *out, or after it with gWriteFirst).
uint32_t gDirectorFakes[4];
unsigned gDirCalls = 0;
bool gWriteFirst = false;
uint32_t TableDirector(svcfx::Obj *, uint32_t *a)
{
    Ev(evDirectorCall), Ev(a[0]), Ev(a[1]), Ev(Rec(a[2])), Ev(Rec(Word(Ptr(a[2]))));
    const uint32_t answer = gDirectorFakes[gDirCalls++ % 4];
    if (gWriteFirst && answer) PutP(Ptr(a[2]), Ptr(answer));
    MayThrow();
    if (answer) PutP(Ptr(a[2]), Ptr(answer));
    return answer ? 0 : 0x80004002u;
}
// Asking for the framework: logged; may lay a held set at +0x10 of gHeldAt first (the constructor releases it), and may
// throw after that.
uint8_t *gHeldAt = nullptr;
bool gFrameworkThrows = false;
void OnFramework()
{
    Ev(evFramework);
    if (gHeldAt) PutP(gHeldAt + 0x10, &gFakes[4]);
    if (gFrameworkThrows) {
        Ev(evThrow);
        throw 7;
    }
}

// After each fake call: with gLogLowered, the lowered word as data (what the callee left it as: the order of the
// body's store against its calls); then the case's change at the chosen call: +0x10 to the other set and the lowered
// byte flipped.
unsigned gMutateAt = 0, gMutateCalls = 0;
bool gLogLowered = false;
void SwapSet()
{
    if (gLogLowered) Ev(0x7a1c), Ev(Word(gObj + 0xc));
    if (++gMutateCalls != gMutateAt) return;
    Ev(evMutated);
    PutP(gObj + 0x10, &gFakes[5]);
    gObj[0xc] ^= 1;
}

void StartTable(int side)
{
    Start();
    SetServices();
    svcfx::gObjs[0].Set(3, "xxx", 0, &TableDirector);
    svcfx::gOnDirectorFramework = &OnFramework;
    gDecoys = 0, gDecoyCalls = 0, gTextCalls = 0, gFillStrings = false, gDirCalls = 0, gWriteFirst = false;
    gHeldAt = nullptr, gFrameworkThrows = false, gMutateAt = 0, gMutateCalls = 0, gLogLowered = false;
    Tables(side);
}

// The table at `obj`: filler, then this file's vtables, the count, the lowered byte (the rest of its word filler) and
// the string set.
void LayTable(uint8_t *obj, std::mt19937 &fill, uint32_t strings, uint8_t lowered)
{
    for (uint32_t off = 0; off < 0x80; off += 4) Put(obj + off, Drawn(fill()));
    PutP(obj, gVt[0]);
    PutP(obj + 4, gVt[1]);
    Put(obj + 8, fill() % 6 + 2);
    obj[0xc] = lowered;
    Put(obj + 0x10, strings);
}

// Normalize compiler-emitted vtables of cTSAnimTable (real multiple inheritance) via vt_pairs
// for both DumpTable and gProbe event snapshots.
uint32_t RecVtRaw(uint32_t w)
{
    const uint32_t game = vtpair::ToGame(w);
    if (game != w) return 0xa0000000u | game;
    return Rec(w);
}
void TableEvents(Blob &b)
{
    const uint32_t vt0Enc = Rec(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(cTSAnimTable::OwnVTable())));
    const uint32_t vt1Enc = Rec(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(cTSAnimTable::OwnFaceVTable())));
    const size_t start = b.size();
    arfx::Events(b);
    for (size_t i = start; i < b.size(); ++i) {
        if (b[i] == vt0Enc) b[i] = 0xa0000000u | kVtRva;
        else if (b[i] == vt1Enc) b[i] = 0xa0000000u | kFaceVtRva;
    }
}
void DumpTable(Blob &b, const uint8_t *obj, uint32_t extra = 0)
{
    b.push_back(0x7ab1e000u);
    b.push_back(RecVtRaw(Word(obj))), b.push_back(RecVtRaw(Word(obj + 4))), b.push_back(Word(obj + 8));
    b.push_back(Word(obj + 0xc)), b.push_back(Rec(Word(obj + 0x10)));
    for (uint32_t off = 0x14; off < 0x14 + extra; off += 4) b.push_back(Word(obj + off));
}

const uint32_t kIndices[] = {0, 1, 2, 5, 0x7ffe, 0x7fff, 0x8000, 0xfffe, 0xffff, 0x10000, 0x12345, 0x7fffffff,
                             0x80000000, 0xffffffff, 0xabcd8001};
const uint32_t kBoolWords[] = {0, 1, 0xffffff00, 0x12345601, 0x100, 0xfe, 0x80000000, 0xffffffff};
const uint32_t kCounts[] = {0, 1, 2, 3, 5, 0x7fffffff, 0x80000000, 0x80000001, 0xffffffff, 0xfffffffe};

uint32_t DrawWord(std::mt19937 &rng)
{
    switch (rng() % 4) {
    case 0: return kIndices[rng() % std::size(kIndices)];
    case 1: return kBoolWords[rng() % std::size(kBoolWords)];
    default: return rng();
    }
}
SetAnswers DrawAnswers(std::mt19937 &rng)
{
    SetAnswers s;
    s.group = DrawWord(rng), s.count = kCounts[rng() % std::size(kCounts)], s.string = DrawWord(rng);
    s.into = kBoolWords[rng() % std::size(kBoolWords)], s.comment = kBoolWords[rng() % std::size(kBoolWords)];
    s.load = rng() % 3 ? 0 : DrawWord(rng), s.instance = DrawWord(rng), s.open = rng() % 2 ? 0 : DrawWord(rng);
    return s;
}
void DrawDecoys(std::mt19937 &rng)
{
    for (uint32_t &w : gDecoyWords) w = rng() % 2 ? kBoolWords[rng() % std::size(kBoolWords)] : DrawWord(rng);
}

using CtorFn = void *(__fastcall *)(void *, void *);

} // namespace

// ---- 0x1ef6e0: the constructor ----
DIFF_TEST(AnimTable_Construct, 0x1ef6e0)
{
    const CtorFn fns[2] = {ctx.Original<CtorFn>(kTableCtor), reinterpret_cast<CtorFn>(&cTSAnimTableAdapters::Construct)};
    arfx::Scope scope;
    static const char *const names[] = {"set given", "declined", "director throws", "held set released",
                                        "written then throws", "framework throws"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1200; ++seed) {
        std::mt19937 rng(seed);
        const bool declined = rng() % 4 == 0;
        const bool held = rng() % 3 == 0;
        const bool frameworkThrows = rng() % 6 == 0;
        const uint32_t throwAt = !frameworkThrows && rng() % 3 == 0 ? 1 : 0;
        const bool writeFirst = throwAt && rng() % 2;
        const bool probe = rng() % 3 == 0;
        const unsigned layout = rng();
        Blob out[2];
        int ended = 0;
        for (int side = 0; side < 2; ++side) {
            Mark(ctx, side);
            StartTable(side);
            std::mt19937 fill(layout);
            for (uint32_t off = 0; off < 0x80; off += 4) Put(gObj + off, Drawn(fill()));
            gDirectorFakes[0] = declined ? 0 : P(&gFakes[0]);
            gWriteFirst = writeFirst;
            if (held) gHeldAt = gObj;
            gFrameworkThrows = frameworkThrows;
            if (probe) gProbe[0] = gObj + 0x10, gProbe[1] = gObj;
            Blob &b = out[side];
            void *result = nullptr;
            const int e = Ended(b, [&] {
                gThrowAt = throwAt;
                result = fns[side](gObj, nullptr);
            });
            gThrowAt = 0, gProbe[0] = gProbe[1] = nullptr;
            if (!side) ended = e;
            b.push_back(Rec(P(result)));
            DumpTable(b, gObj, 0x6c);
            TableEvents(b);
            EndSide(b);
        }
        if (frameworkThrows) paths.Hit(5);
        else if (throwAt) paths.Hit(writeFirst ? 4 : 2);
        else paths.Hit(declined ? 1 : 0);
        if (held && !ended) paths.Hit(3);
        if (!svcfx::Same(ctx, out[0], out[1], "anim table construct", seed)) return;
    }
    paths.Check(ctx, "anim table construct");
}

// ---- 0x1ef880: the factory ----
DIFF_TEST(AnimTable_Create, 0x1ef880)
{
    using Fn = void *(__cdecl *)();
    const Fn fns[2] = {ctx.Original<Fn>(kTableCreate), reinterpret_cast<Fn>(&cTSAnimTable::Create)};
    arfx::Scope scope;
    static const char *const names[] = {"made", "null block", "bad_alloc", "director throws", "declined"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1000; ++seed) {
        std::mt19937 rng(seed);
        const unsigned mode = rng() % 5;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            Mark(ctx, side);
            StartTable(side);
            gDirectorFakes[0] = mode == 4 ? 0 : P(&gFakes[0]);
            Blob &b = out[side];
            void *result = nullptr;
            Ended(b, [&] {
                gNullAt = mode == 1 ? 1 : 0;
                gFailAt = mode == 2 ? 1 : 0;
                gThrowAt = mode == 3 ? 1 : 0;
                result = fns[side]();
            });
            gNullAt = 0, gFailAt = 0, gThrowAt = 0;
            b.push_back(Rec(P(result)));
            if (result) DumpTable(b, static_cast<const uint8_t *>(result));
            TableEvents(b);
            EndSide(b);
        }
        paths.Hit(mode == 0 ? 0 : mode);
        if (!svcfx::Same(ctx, out[0], out[1], "anim table create", seed)) return;
    }
    paths.Check(ctx, "anim table create");
}

// ---- slot 15, 0x1ef770: the deleting destructor ----
DIFF_TEST(AnimTable_DeletingDestructor, 0x1ef770)
{
    arfx::Scope scope;
    static const char *const names[] = {"freed", "kept", "set released", "no set", "probe sees the vtables"};
    Paths<std::size(names)> paths{names};
    static const uint32_t flagWords[] = {0, 1, 2, 3, 0xfffffffe, 0xffffffff, 0x100};
    for (uint32_t seed = 0; seed < 800; ++seed) {
        std::mt19937 rng(seed);
        const uint32_t flags = flagWords[rng() % std::size(flagWords)];
        const bool set = rng() % 4 != 0;
        const bool probe = rng() % 3 == 0;
        const unsigned layout = rng();
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            Mark(ctx, side);
            StartTable(side);
            uint8_t *block = nullptr;
            Building([&] { block = static_cast<uint8_t *>(::operator new(0x14)); });
            std::mt19937 fill(layout);
            for (uint32_t off = 0; off < 0x14; off += 4) Put(block + off, Drawn(fill()));
            PutP(block, gVt[0]);
            PutP(block + 4, gVt[1]);
            Put(block + 8, 1);
            block[0xc] = uint8_t(fill());
            Put(block + 0x10, set ? P(&gFakes[0]) : 0);
            if (probe) gProbe[0] = block, gProbe[1] = block + 4;
            Blob &b = out[side];
            void *result = nullptr;
            Ended(b, [&] { result = reinterpret_cast<void *(__fastcall *)(void *, void *, uint32_t)>(gVt[0][15])(block, nullptr, flags); });
            gProbe[0] = gProbe[1] = nullptr;
            b.push_back(Rec(P(result)));
            DumpTable(b, block);
            TableEvents(b);
            EndSide(b);
        }
        paths.Hit(flags & 1 ? 0 : 1);
        paths.Hit(set ? 2 : 3);
        if (probe && set) paths.Hit(4);
        if (!svcfx::Same(ctx, out[0], out[1], "anim table deleting", seed)) return;
    }
    paths.Check(ctx, "anim table deleting");
}

// ---- slot 0, 0x1efc00: QueryInterface ----
DIFF_TEST(AnimTable_QueryInterface, 0x1efc00)
{
    arfx::Scope scope;
    static const char *const names[] = {"cIGZUnknown", "cITSAnimTable", "persist face", "unknown", "AddRef throws"};
    Paths<std::size(names)> paths{names};
    static const uint32_t iids[] = {1, cTSAnimTable::kIid, cTSAnimTable::kFaceIid, 0, 2, cTSAnimTable::kIid ^ 1,
                                    cTSAnimTable::kFaceIid + 1, 0xffffffff, 0x80000001};
    for (uint32_t seed = 0; seed < 1200; ++seed) {
        std::mt19937 rng(seed);
        const uint32_t iid = rng() % 4 ? iids[rng() % std::size(iids)] : rng();
        const uint32_t throwAt = rng() % 5 == 0 ? 1 : 0;
        const unsigned layout = rng();
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            Mark(ctx, side);
            StartTable(side);
            std::mt19937 fill(layout);
            LayTable(gObj, fill, P(&gFakes[0]), uint8_t(fill()));
            Put(gArea, Drawn(fill()));
            gProbe[0] = gArea;
            Blob &b = out[side];
            uint32_t result = 0;
            Ended(b, [&] {
                gThrowAt = throwAt;
                result = reinterpret_cast<uint32_t(__fastcall *)(void *, void *, uint32_t, void **)>(gVt[0][0])(
                    gObj, nullptr, iid, reinterpret_cast<void **>(gArea));
            });
            gThrowAt = 0, gProbe[0] = nullptr;
            b.push_back(result & 0xff), b.push_back(Rec(Word(gArea)));
            DumpTable(b, gObj, 0x6c);
            TableEvents(b);
            EndSide(b);
        }
        const bool known = iid == 1 || iid == cTSAnimTable::kIid || iid == cTSAnimTable::kFaceIid;
        paths.Hit(iid == 1 ? 0 : iid == cTSAnimTable::kIid ? 1 : iid == cTSAnimTable::kFaceIid ? 2 : 3);
        if (known && throwAt) paths.Hit(4);
        if (!svcfx::Same(ctx, out[0], out[1], "anim table query", seed)) return;
    }
    paths.Check(ctx, "anim table query");
}

// ---- slot 3, 0x1ef7e0: Clone ----
DIFF_TEST(AnimTable_Clone, 0x1ef7e0)
{
    arfx::Scope scope;
    static const char *const names[] = {"copied", "bad_alloc", "director throws", "copy throws", "probe sees out"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1000; ++seed) {
        std::mt19937 rng(seed);
        const unsigned mode = rng() % 4;
        const bool probe = rng() % 2;
        const unsigned layout = rng();
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            Mark(ctx, side);
            StartTable(side);
            std::mt19937 fill(layout);
            LayTable(gObj, fill, P(&gFakes[0]), uint8_t(fill()));
            Fakes(SetAnswers{});
            Put(gArea, Drawn(fill()));
            gDirectorFakes[0] = P(&gFakes[3]);
            if (probe) gProbe[0] = gArea;
            Blob &b = out[side];
            uint32_t result = 0;
            Ended(b, [&] {
                gFailAt = mode == 1 ? 1 : 0;
                gThrowAt = mode >= 2 ? mode - 1 : 0;
                result = reinterpret_cast<uint32_t(__fastcall *)(void *, void *, void *)>(gVt[0][3])(gObj, nullptr, gArea);
            });
            gFailAt = 0, gThrowAt = 0, gProbe[0] = nullptr;
            b.push_back(result & 0xff), b.push_back(Rec(Word(gArea)));
            DumpTable(b, gObj, 0x6c);
            if (gBlockCount) DumpTable(b, static_cast<const uint8_t *>(gBlocks[0]));
            TableEvents(b);
            EndSide(b);
        }
        paths.Hit(mode);
        if (probe && mode != 1) paths.Hit(4);
        if (!svcfx::Same(ctx, out[0], out[1], "anim table clone", seed)) return;
    }
    paths.Check(ctx, "anim table clone");
}

// ---- slot 4, 0x1efa00: Load ----
DIFF_TEST(AnimTable_Load, 0x1efa00)
{
    arfx::Scope scope;
    static const char *const names[] = {"open fails", "loaded by the body", "loaded by a decoy", "throws",
                                        "a load answers nonzero", "set swapped"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed);
        SetAnswers s = DrawAnswers(rng);
        const unsigned decoys = rng() % 3 == 0 ? rng() % 32 : 0;
        std::mt19937 decoyRng(rng());
        const uint32_t group = DrawWord(rng), instance = DrawWord(rng);
        const uint32_t throwAt = rng() % 3 == 0 ? 1 + rng() % 6 : 0;
        const unsigned mutateAt = rng() % 4 == 0 ? 1 + rng() % 4 : 0;
        const bool probe = rng() % 3 == 0;
        const unsigned layout = rng();
        Blob out[2];
        int ended = 0;
        for (int side = 0; side < 2; ++side) {
            Mark(ctx, side);
            StartTable(side);
            std::mt19937 fill(layout);
            LayTable(gObj, fill, P(&gFakes[0]), uint8_t(fill() % 3));
            Fakes(s);
            gDecoys = decoys;
            std::mt19937 dr = decoyRng;
            DrawDecoys(dr);
            gDirectorFakes[0] = P(&gFakes[2]);
            gMutateAt = mutateAt;
            gMutate = &SwapSet;
            if (probe) gProbe[0] = gObj + 0x10, gLogLowered = true;
            Blob &b = out[side];
            uint32_t result = 0;
            const int e = Ended(b, [&] {
                gThrowAt = throwAt;
                result = reinterpret_cast<Fn2>(gVt[0][4])(gObj, nullptr, group, instance);
            });
            gThrowAt = 0, gMutate = nullptr, gProbe[0] = gProbe[1] = nullptr;
            if (!side) ended = e;
            b.push_back(result);
            DumpTable(b, gObj, 0x6c);
            TableEvents(b);
            EndSide(b);
        }
        if (ended) paths.Hit(3);
        else if (s.open) paths.Hit(0);
        else paths.Hit(decoys & kDecoyLoad ? 2 : 1);
        if (!ended && !s.open && (decoys & kDecoyLoad ? gDecoyWords[0] : s.load)) paths.Hit(4);
        if (mutateAt && !ended) paths.Hit(5);
        if (!svcfx::Same(ctx, out[0], out[1], "anim table load", seed)) return;
    }
    paths.Check(ctx, "anim table load");
}

// ---- the getters and LoadFromFile: slots 5-11 and 16, the face's 3, 5, 6 and 7 ----
namespace {

enum class Call { LoadFromFile, Group, Instance, String, StringInto, Comment, Count, Language, FaceKey, FaceType,
                  FaceGroup, FaceInstance };

void RunSlot(difftest::Context &ctx, Call call, const char *what)
{
    arfx::Scope scope;
    static const char *const names[] = {"through the bodies", "decoys", "throws", "set swapped", "language -1",
                                        "index past 16 bits"};
    Paths<std::size(names)> paths{names};
    const bool indexed = call == Call::String || call == Call::StringInto || call == Call::Comment;
    const bool language = call == Call::String || call == Call::StringInto || call == Call::LoadFromFile ||
                          call == Call::Count || call == Call::Language || call == Call::Instance;
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed);
        SetAnswers s = DrawAnswers(rng);
        const unsigned decoys = rng() % 2 ? rng() % 32 : 0;
        std::mt19937 decoyRng(rng());
        const uint32_t index = rng() % 3 ? kIndices[rng() % std::size(kIndices)] : rng();
        const uint32_t instance = DrawWord(rng);
        const uint32_t throwAt = rng() % 3 == 0 ? 1 + rng() % 4 : 0;
        const unsigned mutateAt = rng() % 4 == 0 ? 1 + rng() % 3 : 0;
        const bool probe = rng() % 3 == 0;
        const unsigned layout = rng();
        Blob out[2];
        int ended = 0;
        for (int side = 0; side < 2; ++side) {
            Mark(ctx, side);
            StartTable(side);
            std::mt19937 fill(layout);
            LayTable(gObj, fill, P(&gFakes[0]), uint8_t(fill() % 3));
            Fakes(s);
            gDecoys = decoys;
            std::mt19937 dr = decoyRng;
            DrawDecoys(dr);
            gMutateAt = mutateAt;
            gMutate = &SwapSet;
            for (uint32_t off = 0; off < 0x20; off += 4) Put(gArea + off, Drawn(fill()));
            if (probe) gProbe[0] = gObj + 0x10, gLogLowered = true;
            Blob &b = out[side];
            uint32_t result = 0;
            uint8_t *const face = gObj + 4;
            const int e = Ended(b, [&] {
                gThrowAt = throwAt;
                switch (call) {
                case Call::LoadFromFile:
                    result = reinterpret_cast<Fn2>(Body(5))(gObj, nullptr, P(&gFakes[2]), instance);
                    break;
                case Call::Group: result = reinterpret_cast<Fn0>(gVt[0][6])(gObj, nullptr); break;
                // Narrowing (docs/verification.md, lane 261214u): cITSStringSet::GetInstance (slot 26, RVA 0x1ef9a0) returns
                // uint16_t (ax); upper 16 bits of eax in the original tail-jump are uninitialized/fake residue.
                case Call::Instance: result = reinterpret_cast<Fn0>(Body(7))(gObj, nullptr) & 0xffffu; break;
                case Call::String: result = reinterpret_cast<Fn1>(gVt[0][8])(gObj, nullptr, index); break; // the set's answer, data
                case Call::StringInto:
                    result = reinterpret_cast<Fn2>(gVt[0][9])(gObj, nullptr, P(gArea), index) & 0xff;
                    break;
                case Call::Comment:
                    result = reinterpret_cast<Fn2>(gVt[0][10])(gObj, nullptr, P(gArea), index) & 0xff;
                    break;
                case Call::Count: result = reinterpret_cast<Fn0>(gVt[0][11])(gObj, nullptr); break;
                case Call::Language: result = reinterpret_cast<Fn0>(Body(16))(gObj, nullptr) & 0xff; break;
                case Call::FaceKey: result = Rec(reinterpret_cast<Fn1>(gVt[1][3])(face, nullptr, P(gArea + 4))); break;
                case Call::FaceType: result = reinterpret_cast<Fn0>(gVt[1][5])(face, nullptr); break;
                case Call::FaceGroup: result = reinterpret_cast<Fn0>(FaceBody(6))(face, nullptr); break;
                case Call::FaceInstance: result = reinterpret_cast<Fn0>(FaceBody(7))(face, nullptr); break;
                }
            });
            gThrowAt = 0, gMutate = nullptr, gProbe[0] = gProbe[1] = nullptr;
            if (!side) ended = e;
            b.push_back(result);
            for (uint32_t off = 0; off < 0x20; off += 4) b.push_back(Word(gArea + off));
            DumpTable(b, gObj, 0x6c);
            TableEvents(b);
            EndSide(b);
        }
        paths.Hit(decoys ? 1 : 0);
        if (ended || call == Call::FaceType) paths.Hit(2); // GetType calls nothing that could throw
        if (mutateAt && !ended) paths.Hit(3);
        // slot 16's answer as a language (its decoy word's low byte; its own body always answers false)
        if (!language || ((decoys & kDecoyLanguage) && (gDecoyWords[0] & 0xff))) paths.Hit(4);
        if (!indexed || index > 0xffff) paths.Hit(5);
        if (!svcfx::Same(ctx, out[0], out[1], what, seed)) return;
    }
    paths.Check(ctx, what);
}

} // namespace

DIFF_TEST(AnimTable_LoadFromFile, 0x1efab0) { RunSlot(ctx, Call::LoadFromFile, "anim table load from file"); }
DIFF_TEST(AnimTable_GetGroup, 0x1ef990) { RunSlot(ctx, Call::Group, "anim table group"); }
DIFF_TEST(AnimTable_GetInstance, 0x1ef9a0) { RunSlot(ctx, Call::Instance, "anim table instance"); }
DIFF_TEST(AnimTable_GetString, 0x1ef8f0) { RunSlot(ctx, Call::String, "anim table string"); }
DIFF_TEST(AnimTable_GetStringInto, 0x1ef920) { RunSlot(ctx, Call::StringInto, "anim table string into"); }
DIFF_TEST(AnimTable_GetComment, 0x1ef960) { RunSlot(ctx, Call::Comment, "anim table comment"); }
DIFF_TEST(AnimTable_GetCount, 0x1ef860) { RunSlot(ctx, Call::Count, "anim table count"); }
DIFF_TEST(AnimTable_UsesAnyLanguage, 0x1ef9f0) { RunSlot(ctx, Call::Language, "anim table language"); }
DIFF_TEST(AnimTable_FaceGetKey, 0x1ef9c0) { RunSlot(ctx, Call::FaceKey, "anim table key"); }
DIFF_TEST(AnimTable_FaceGetType, 0x1ef8e0) { RunSlot(ctx, Call::FaceType, "anim table type"); }
DIFF_TEST(AnimTable_FaceGetGroup, 0x1ef980) { RunSlot(ctx, Call::FaceGroup, "anim table face group"); }
DIFF_TEST(AnimTable_FaceGetInstance, 0x1ef9b0) { RunSlot(ctx, Call::FaceInstance, "anim table face instance"); }

// ---- slot 12, 0x1efad0: LowerCaseAll ----
DIFF_TEST(AnimTable_LowerCaseAll, 0x1efad0)
{
    arfx::Scope scope;
    static const char *const names[] = {"already lowered", "none", "one", "several", "count 2^31 and up",
                                        "throws", "allocation fails", "language switches", "long text", "set swapped",
                                        "huge count, throw armed"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 2000; ++seed) {
        std::mt19937 rng(seed);
        SetAnswers s = DrawAnswers(rng);
        const unsigned shape = rng() % 8;
        s.count = shape == 0 ? 0 : shape == 1 ? 1 : shape < 5 ? 2 + rng() % 4 : shape == 5 ? 0x7fffffff
                                                                     : kCounts[6 + rng() % 4];
        const uint8_t lowered = rng() % 6 == 0 ? uint8_t(1 + rng() % 0xff) : 0;
        const unsigned decoys = rng() % 2 ? kDecoyLanguage | (rng() % 2 ? kDecoyInstance : 0) : 0;
        std::mt19937 decoyRng(rng());
        unsigned order[8];
        for (unsigned &k : order) k = rng() % std::size(kTableTexts);
        uint32_t throwAt = rng() % 3 == 0 ? 1 + rng() % 12 : 0;
        if (shape == 5) throwAt = 1 + rng() % 20; // 0x7fffffff strings: ends at the throw
        const int failAt = rng() % 3 == 0 ? int(1 + rng() % 2) : 0;
        const unsigned mutateAt = rng() % 4 == 0 ? 1 + rng() % 8 : 0;
        const bool probe = rng() % 3 == 0;
        const unsigned layout = rng();
        Blob out[2];
        int ended = 0;
        for (int side = 0; side < 2; ++side) {
            Mark(ctx, side);
            StartTable(side);
            std::mt19937 fill(layout);
            LayTable(gObj, fill, P(&gFakes[0]), lowered);
            Fakes(s);
            gDecoys = decoys;
            std::mt19937 dr = decoyRng;
            DrawDecoys(dr);
            std::memcpy(gTextOrder, order, sizeof(order));
            gFillStrings = true;
            gMutateAt = mutateAt;
            gMutate = &SwapSet;
            if (probe) gProbe[0] = gObj + 0x10, gLogLowered = true;
            Blob &b = out[side];
            const int e = Ended(b, [&] {
                gThrowAt = throwAt;
                gFailAt = failAt;
                reinterpret_cast<Fn0>(gVt[0][12])(gObj, nullptr);
            });
            gThrowAt = 0, gFailAt = 0, gMutate = nullptr, gProbe[0] = gProbe[1] = nullptr;
            if (!side) ended = e;
            DumpTable(b, gObj, 0x6c);
            TableEvents(b);
            EndSide(b);
        }
        const bool runs = !lowered;
        if (!runs) paths.Hit(0);
        else if (s.count == 0) paths.Hit(1);
        else if (s.count == 1) paths.Hit(2);
        else if (s.count < 0x80000000u && shape != 5) paths.Hit(3);
        else if (shape != 5) paths.Hit(4);
        if (runs && ended == 1) paths.Hit(5);
        if (runs && ended == 2) paths.Hit(6);
        bool switches = false;
        for (unsigned i = 1; i < 8; ++i) switches |= (gDecoyWords[i] & 0xff) != 0 && (gDecoyWords[i - 1] & 0xff) == 0;
        if (runs && (decoys & kDecoyLanguage) && switches && s.count && s.count < 0x80000000u) paths.Hit(7);
        bool longText = false;
        for (unsigned k : order) longText |= std::strlen(kTableTexts[k]) > 15;
        if (runs && longText && s.count && s.count < 0x80000000u) paths.Hit(8);
        if (runs && mutateAt && s.count && s.count < 0x80000000u) paths.Hit(9);
        if (runs && shape == 5) paths.Hit(10);
        if (!svcfx::Same(ctx, out[0], out[1], "anim table lowercase", seed)) return;
    }
    paths.Check(ctx, "anim table lowercase");
}

// ---- real compiler-emitted vtables (both cITSAnimTable at +0x00 and cIGZPersistResource at +0x04) ----
// Constructs a real cTSAnimTable via placement new without overwriting its vptrs, verifying every slot including
// AddRef, Release, IsLowered, GetPersistResource, face GetKey (must sign-extend via face slot 7), and table
// GetInstance (must NOT sign-extend via table slot 7).
DIFF_TEST(AnimTable_OwnVTableSlots, 0xda6990)
{
    arfx::Scope scope;
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed);
        SetAnswers s = DrawAnswers(rng);
        s.instance = (seed & 1) ? 0x00008005u : 0x00001234u; // verify sign-extension divergence between slot 7 and face slot 7
        const uint8_t lowered = uint8_t(seed % 3);
        const uint32_t initRef = 1 + (seed % 4);
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            Mark(ctx, side);
            StartTable(side);
            Fakes(s);
            gDirectorFakes[0] = P(&gFakes[0]);
            uint8_t *block = nullptr;
            Building([&] { block = static_cast<uint8_t *>(::operator new(sizeof(cTSAnimTable))); });
            cTSAnimTable *table = nullptr;
            cITSAnimTable *primary = nullptr;
            cIGZPersistResource *face = nullptr;
            if (side == 0) {
                const CtorFn origCtor = ctx.Original<CtorFn>(kTableCtor);
                origCtor(block, nullptr);
                PutP(block, GameAddress<void *>(kVtRva));
                PutP(block + 4, GameAddress<void *>(kFaceVtRva));
                table = reinterpret_cast<cTSAnimTable *>(block);
            } else {
                table = ::new (block) cTSAnimTable();
            }
            primary = table;
            face = static_cast<cIGZPersistResource *>(table);
            Put(block + 8, initRef);
            block[0xc] = lowered;
            Blob &b = out[side];
            Ended(b, [&] {
                if (side == 0) {
                    auto origFace = GameAddress<void *>(kFaceVtRva);
                    auto origTab = GameAddress<void *>(kVtRva);
                    b.push_back(reinterpret_cast<Fn0>(origTab[1])(block, nullptr)); // AddRef
                    b.push_back((reinterpret_cast<Fn0>(origTab[13])(block, nullptr) & 0xff) != 0 ? 1u : 0u); // IsLowered
                    b.push_back(Rec(reinterpret_cast<Fn0>(origTab[14])(block, nullptr))); // GetPersistResource
                    b.push_back(reinterpret_cast<Fn0>(origTab[6])(block, nullptr)); // GetGroup
                    b.push_back(reinterpret_cast<Fn0>(origTab[7])(block, nullptr) & 0xffffu); // GetInstance (no sign-ext)
                    cGZPersistResourceKey key{};
                    reinterpret_cast<Fn1>(origFace[3])(block + 4, nullptr, P(&key)); // face GetKey
                    b.push_back(key.type), b.push_back(key.group), b.push_back(key.instance), b.push_back(key.resource);
                    b.push_back(reinterpret_cast<Fn0>(origFace[5])(block + 4, nullptr)); // face GetType
                    b.push_back(reinterpret_cast<Fn0>(origFace[6])(block + 4, nullptr)); // face GetGroup
                    b.push_back(reinterpret_cast<Fn0>(origFace[7])(block + 4, nullptr)); // face GetInstance (sign-extended)
                    b.push_back(reinterpret_cast<Fn0>(origFace[11])(block + 4, nullptr)); // face GetRefCount
                    b.push_back(reinterpret_cast<Fn1>(origFace[4])(block + 4, nullptr, P(&key)) & 0xff); // SetKey
                    b.push_back(reinterpret_cast<Fn1>(origFace[8])(block + 4, nullptr, 1) & 0xff); // SetType
                    b.push_back(reinterpret_cast<Fn1>(origFace[9])(block + 4, nullptr, 2) & 0xff); // SetGroup
                    b.push_back(reinterpret_cast<Fn1>(origFace[10])(block + 4, nullptr, 3) & 0xff); // SetInstance
                    // Release down to 0 (tests mRefCount < 2 boundary + DeletingDestructor(1))
                    uint32_t rc = initRef + 1;
                    while (rc > 0) {
                        rc = reinterpret_cast<Fn0>(origTab[2])(block, nullptr);
                        b.push_back(rc);
                    }
                } else {
                    b.push_back(primary->AddRef());
                    b.push_back(primary->IsLowered() ? 1u : 0u);
                    b.push_back(Rec(P(primary->GetPersistResource())));
                    b.push_back(primary->GetGroup());
                    const uint32_t tblInst = primary->GetInstance();
                    b.push_back(tblInst & 0xffffu);
                    if ((seed & 1) && tblInst != 0x00008005u)
                        ctx.Fail("OwnVTableSlots seed %u: table GetInstance sign-extended unexpectedly (0x%x)", seed, tblInst);
                    const cGZPersistResourceKey key = face->GetKey();
                    b.push_back(key.type), b.push_back(key.group), b.push_back(key.instance), b.push_back(key.resource);
                    b.push_back(face->GetType());
                    b.push_back(face->GetGroup());
                    b.push_back(face->GetInstance());
                    b.push_back(face->GetRefCount());
                    b.push_back(face->SetKey(key) ? 1u : 0u);
                    b.push_back(face->SetType(1) ? 1u : 0u);
                    b.push_back(face->SetGroup(2) ? 1u : 0u);
                    b.push_back(face->SetInstance(3) ? 1u : 0u);
                    uint32_t rc = initRef + 1;
                    while (rc > 0) {
                        rc = primary->Release();
                        b.push_back(rc);
                    }
                }
            });
            TableEvents(b);
            EndSide(b);
        }
        if (!svcfx::Same(ctx, out[0], out[1], "anim table own vtable slots", seed)) return;
    }
}
