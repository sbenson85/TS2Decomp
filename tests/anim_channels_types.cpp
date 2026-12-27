// Differential tests for the channel types (src/sg/cChannelType.{h,cpp}, lane 261117m, row AN-2a; real classes since
// lane 261211d): cChannelTypeF1..F4, XYZ and Q, every body of each, and the two type-face bodies they share.
//
// The bodies run at their entries (each face body after the image's vtordisp thunk, as the thunk leaves `this`); our
// side calls the hook rows' entries (the constructors our compiler made, the adapters). AnimChannels_Type*_Slots run
// the face tests again through our compiler's own tables (its vtordisp thunks, the vtordisp words zeroed), and the
// folded slots (AddRef, Release, Read, the type face's five) against the image's own table slots.
// The object is either a static buffer (the same address on both sides, so its words compare raw except our tables,
// mapped to the image's: tests/anim_channels_tables.h) or a block from operator new (patched on both sides: logged,
// failing the chosen allocation with bad_alloc, registered as a range so pointers into it compare by offset).
//   - the framework (0x1ae18d and our GZCOM, stood in) is svcfx fake kFw; its slot 3,
//     GetClassObject(class, iid, &out), is logged (the out pointer as block offset or stack) with the word *out held, and
//     per create does what gMode says: nothing, hand out strategy S1 or S2 (counted on their virtual bases), throw, hand
//     out S1 and throw, or (singleton tests) set the type's cell to a fake part or to the object's own part first;
//   - strategies and the fake part are svcfx fakes whose id word is the vbptr (fwfx::VirtualBaseFace), so the code's
//     AddRef / Release through the virtual base land, logged and counted, on their unknown fakes;
//   - layouts: the image's vbtables (most-derived constructions) or a test vbtable with the faces at random distinct
//     slots of the buffer (constructions with flag 0, the destructors, the face bodies); a face the body calls into
//     holds gFaceVt, whose slots log their `this` (as a buffer offset) and answer a seeded word;
//   - the stream of Write is fake kWriter: slot 28 logs the record (the string's words, its block, the id and count)
//     and may throw; operator delete (both sides) is recorded (shape::DeleteRecorder).
// Per side the record holds how the call ended, the result, the event log, the buffer's or block's words, the fakes'
// counts and the deletes (block index and size).
#include "anim_channels_tables.h"
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "sg_framework_factory_fakes.h"
#include "vt_pairs.h"
#include "game/game.h"
#include "rz/StaticGetters.h"
#include "sg/cChannelType.h"

#include <windows.h>

#include <cstring>
#include <new>
#include <random>

// Our tables as the image's for every test that captures these objects (docs/lane/test/shape-classes.md, "Vtable
// pairs"): the vtables and vbtables of the six types and of cChannelData.
#define AN_CHANNEL_PAIR_(n, sym, rva) {#n, rva, [] { return static_cast<const void *>(&VTF_##n); }},
static const vtpair::Entry kChannelPairs[] = {AN_CHANNEL_TABLES(AN_CHANNEL_PAIR_)};
REGISTER_VT_PAIRS(kChannelPairs);

namespace {

using namespace nGZSceneDBAnim;
using anchan::MappedWords;
using svcfx::Blob;
using svcfx::Ev;
using svcfx::F;
using svcfx::Norm;
using svcfx::P;

enum : int { kF1, kF2, kF3, kF4, kXYZ, kQ };
template <int K> struct Kind;
#define AN_CHANNEL_KIND_(K, C, vt)                                                                                       \
    template <> struct Kind<K> {                                                                                         \
        using Type = C;                                                                                                  \
        static void *Constructor() { return const_cast<uint8_t *>(&AN_##C##_Constructor); }                              \
        static constexpr uint32_t kVt = vt; /* the image's primary vtable; persist +0xc, type face +0x28 */              \
    };
AN_CHANNEL_KIND_(kF1, cChannelTypeF1, 0xe626e0)
AN_CHANNEL_KIND_(kF2, cChannelTypeF2, 0xe62788)
AN_CHANNEL_KIND_(kF3, cChannelTypeF3, 0xe62830)
AN_CHANNEL_KIND_(kF4, cChannelTypeF4, 0xe628d8)
AN_CHANNEL_KIND_(kXYZ, cChannelTypeXYZ, 0xe62990)
AN_CHANNEL_KIND_(kQ, cChannelTypeQ, 0xe62a60)

enum : unsigned { kFw = 0, kS1, kS1U, kS2, kS2U, kPart, kPartU, kWriter };
enum : uint32_t { evNew = 0xe1, evCreate = 0xe2, evFace = 0xe3, evRecord = 0xe4, evDelete = 0xe5, evRead = 0xe6 };

constexpr uint32_t kIid[6] = {0xfc16343d, 0x6d41b6f4, 0xfb071a39, 0xfb115a99, 0xbb0aff2f, 0x1b115b28};
constexpr uint32_t kCell[6] = {0x10f5b60, 0x10f5b64, 0x10f5b68, 0x10f5b6c, 0x10f5b74, 0x10f5b88};
constexpr uint32_t kSize[6] = {0x28, 0x28, 0x28, 0x28, 0x2c, 0x2c};
constexpr int kInterfaceWord[6] = {3, 3, 3, 3, 4, 4};

// ---- our compiler's own tables (the _Slots tests) ----
bool gOwnTables = false;
enum Table { kPrimary, kPersist, kFace };
template <int K> void *OwnSlot(Table table, unsigned slot)
{
    // Our table of that face: the one MapWord answers the image's for.
    const uint32_t image = Kind<K>::kVt + (table == kPrimary ? 0 : table == kPersist ? 0xc : 0x28);
    void *const *ours = nullptr;
#define AN_CHANNEL_OWN_(n, sym, rva)                                                                                     \
    if (!ours && (rva) == image) ours = static_cast<void *const *>(static_cast<const void *>(&VTF_##n));
    AN_CHANNEL_TYPE_TABLES(AN_CHANNEL_OWN_)
#undef AN_CHANNEL_OWN_
    return ours[slot];
}
template <int K> void *ImageSlot(difftest::Context &ctx, Table table, unsigned slot)
{
    return ctx.Original<void *const *>(Kind<K>::kVt + (table == kPrimary ? 0 : table == kPersist ? 0xc : 0x28))[slot];
}
template <int K> void *Ours(void *adapter, Table table, unsigned slot)
{
    return gOwnTables ? OwnSlot<K>(table, slot) : adapter;
}

// ---- operator new (the image's and ours) ----
DWORD gThread = 0;
bool gArmed = false;
shape::DeleteRecorder *gDeletes = nullptr;
int gFailAt = 0, gNews = 0;
void *gBlocks[8];
unsigned gBlockCount = 0;

void *__cdecl NewStub(size_t n)
{
    if (gArmed && GetCurrentThreadId() == gThread && !difftest::InsideNotCounted()) {
        ++gNews;
        Ev(evNew), Ev(uint32_t(n));
        if (gNews == gFailAt) throw std::bad_alloc();
        void *const p = std::malloc(n);
        if (!p || gBlockCount == 8) std::abort();
        svcfx::AddRange(p, n, 0x01000000u * (gBlockCount + 1));
        gBlocks[gBlockCount++] = p;
        return p;
    }
    void *const p = std::malloc(n ? n : 1);
    if (!p) throw std::bad_alloc();
    return p;
}
struct NewPatch {
    shape::CodePatch image{0x824632u, reinterpret_cast<const void *>(&NewStub)};
    shape::CodePatch ours{reinterpret_cast<void *>(static_cast<void *(*)(size_t)>(&::operator new)),
                          reinterpret_cast<const void *>(&NewStub)};
};
int BlockIndex(const void *p)
{
    for (unsigned i = 0; i < gBlockCount; ++i)
        if (gBlocks[i] == p) return int(i);
    return -1;
}

// ---- the framework ----
void *StandFramework() { return &F(kFw); }

int gMode[2];         // per create: what the factory does
unsigned gCreateN = 0;
int gKind = 0;        // the kind under test (mode 6)
enum Mode { mNothing, mS1, mS2, mThrow, mS1Throw, mCellFake, mCellOwn, kModes };

uint32_t Create(svcfx::Obj *, uint32_t *a)
{
    void **const out = reinterpret_cast<void **>(uintptr_t(a[2]));
    Ev(evCreate), Ev(Norm(P(*out)));
    const int mode = gCreateN < 2 ? gMode[gCreateN] : mNothing;
    ++gCreateN;
    void *&cell = *GameAddress<void *>(kCell[gKind]);
    switch (mode) {
    case mS1: *out = &F(kS1), ++F(kS1U).refs; break;
    case mS2: *out = &F(kS2), ++F(kS2U).refs; break;
    case mThrow: throw 0x5eed;
    case mS1Throw: *out = &F(kS1), ++F(kS1U).refs; throw 0x5eed;
    case mCellFake: cell = &F(kPart).id, *out = &F(kS2), ++F(kS2U).refs; break;
    case mCellOwn: {
        uint8_t *const obj = reinterpret_cast<uint8_t *>(out) - 0xc; // the first create's out is the object's +0xc
        cell = obj + 4 + (*reinterpret_cast<int32_t **>(obj + 4))[kInterfaceWord[gKind]];
        break;
    }
    default: break;
    }
    return 1;
}

// ---- a face's fake vtable: logs `this` (a buffer offset) and answers a seeded word ----
alignas(16) uint8_t gBuf[0x140];
constexpr uint32_t kBufTag = 0x0c000000;
uint32_t gFaceRet[4];
template <int S> uint32_t __fastcall FaceSlot(void *self, void *)
{
    Ev(evFace), Ev(uint32_t(S)), Ev(P(self) - P(gBuf));
    return gFaceRet[S];
}
void *gFaceVt[4] = {reinterpret_cast<void *>(&FaceSlot<0>), reinterpret_cast<void *>(&FaceSlot<1>),
                    reinterpret_cast<void *>(&FaceSlot<2>), reinterpret_cast<void *>(&FaceSlot<3>)};
// A primary table whose slot 0 (the deleting destructor) logs `this` and the flags.
void *__fastcall DeleteSlot(void *self, void *, uint32_t flags)
{
    Ev(evDelete), Ev(P(self) - P(gBuf)), Ev(flags);
    return self;
}
void *gPrimaryVt[1] = {reinterpret_cast<void *>(&DeleteSlot)};

// ---- the stream of Write ----
int gWriteThrowAt = 0, gWrites = 0;
uint32_t gWriteRet[3];
uint32_t WriterSlot28(svcfx::Obj *, uint32_t *a)
{
    const uint32_t *const record = reinterpret_cast<const uint32_t *>(uintptr_t(a[0]));
    Ev(evRecord), Ev(Norm(record[0])), Ev(record[1]), Ev(record[2]);
    if (record[0]) {
        const uint32_t *const s = reinterpret_cast<const uint32_t *>(uintptr_t(record[0]));
        for (int i = 0; i < 8; ++i) Ev(s[i]); // vtable (image), text words, size, capacity, count
    }
    const int n = gWrites++;
    if (n + 1 == gWriteThrowAt) throw 0x5eed;
    return gWriteRet[n < 3 ? n : 2];
}

// ---- per-test scope: patches, fakes, the cell ----
struct Scope {
    NewPatch news;
    shape::StandIn framework{0x1ae18d, &GZCOM, &StandFramework};
    shape::DeleteRecorder deletes;
    uint32_t cellSaved[6];
    Scope()
    {
        gThread = GetCurrentThreadId();
        gDeletes = &deletes;
        svcfx::gEv.reserve(1 << 12);
        svcfx::gRanges.reserve(64);
        for (int k = 0; k < 6; ++k) cellSaved[k] = *GameAddress<uint32_t>(kCell[k]);
    }
    ~Scope()
    {
        gArmed = false;
        for (int k = 0; k < 6; ++k) *GameAddress<uint32_t>(kCell[k]) = cellSaved[k];
    }
};

// Starts a side: fresh fakes, log, counters; the cell as `cell`.
void StartSide(int kind, void *cell)
{
    svcfx::ResetAll();
    F(kFw).Set(3, "ddp", 1u, &Create);
    fwfx::VirtualBaseFace(kS1, kS1U);
    fwfx::VirtualBaseFace(kS2, kS2U);
    fwfx::VirtualBaseFace(kPart, kPartU);
    F(kWriter).Set(28, "x", 0u, &WriterSlot28);
    gCreateN = 0;
    gKind = kind;
    gNews = 0;
    gBlockCount = 0;
    gWrites = 0;
    *GameAddress<void *>(kCell[kind]) = cell;
}
// Ends a side: the fakes' counts, the deletes (block index, size); frees what nobody deleted.
void EndSide(Blob &b, shape::DeleteRecorder &deletes)
{
    gArmed = false;
    for (unsigned f : {kS1, kS1U, kS2, kS2U, kPart, kPartU}) b.push_back(uint32_t(F(f).refs));
    b.push_back(uint32_t(deletes.Count()));
    for (int i = 0; i < deletes.Count(); ++i) {
        const int index = BlockIndex(deletes.At(i).block);
        b.push_back(uint32_t(index)), b.push_back(index >= 0 || deletes.At(i).block == gBuf ? deletes.At(i).size : 0xdead);
    }
    b.push_back(gBlockCount);
    for (unsigned i = 0; i < gBlockCount; ++i)
        if (!deletes.Deleted(gBlocks[i])) std::free(gBlocks[i]);
    deletes.End();
    deletes.Release();
}

void Words(Blob &b, const void *p, size_t bytes)
{
    const uint32_t *const w = static_cast<const uint32_t *>(p);
    for (size_t i = 0; i < bytes / 4; ++i) b.push_back(w[i]);
}

// A test vbtable at gVbt: word 0 is -4, words 1-4 put the faces (and their vtordisps) at distinct 8-byte slots of gBuf
// from 0x30.
int32_t gVbt[5];
void TestLayout(std::mt19937 &rng)
{
    constexpr unsigned kFirst = 6, kSlots = 0x1d; // slots 6..0x22: the last face ends at +0x11c, inside gBuf
    bool used[kFirst + kSlots] = {};
    gVbt[0] = -4;
    for (int i = 1; i < 5; ++i) {
        unsigned slot;
        do slot = kFirst + rng() % kSlots; while (used[slot]);
        used[slot] = true;
        gVbt[i] = int32_t(slot * 8); // the face at +4 + slot * 8, its vtordisp at slot * 8
    }
}
void FillBuffer(std::mt19937 &rng)
{
    for (size_t i = 0; i < sizeof(gBuf); i += 4) {
        const uint32_t w = rng();
        std::memcpy(gBuf + i, &w, 4);
    }
}
void PutWord(size_t at, const void *p)
{
    const uint32_t w = P(p);
    std::memcpy(gBuf + at, &w, 4);
}
void PutWord(size_t at, uint32_t w) { std::memcpy(gBuf + at, &w, 4); }
// Through our own tables the vtordisp thunks read the word before the face: the faces sit at their static places.
void StaticFaces()
{
    if (!gOwnTables) return;
    PutWord(0x10, 0u);
    PutWord(0x18, 0u);
}

// Runs the call under test with the allocator armed and deletes recorded, and closes both straight after it (the test's
// own bookkeeping must not reach the recorder); returns how it ended.
int Ended(auto &&call)
{
    int how = 0;
    gDeletes->Begin();
    gArmed = true;
    try {
        call();
    } catch (int) {
        how = 1;
    } catch (const std::bad_alloc &) {
        how = 2;
    }
    gArmed = false;
    gDeletes->End();
    return how;
}

template <size_t N> struct Paths {
    const char *const (&names)[N];
    unsigned hits[N] = {};
    void Hit(size_t i) { ++hits[i]; }
    void Check(difftest::Context &ctx, const char *test, unsigned wanted = 40)
    {
        for (size_t i = 0; i < N; ++i)
            if (hits[i] < wanted) ctx.Fail("%s: path %s hit %u times (%u wanted)", test, names[i], hits[i], wanted);
    }
};

// ---- Construct: flag 1 (the image's vbtables) or 0 (a test vbtable), the factory's two creates by mode ----
template <int K> void TestConstruct(difftest::Context &ctx, uint32_t rva)
{
    using Fn = void *(__thiscall *)(void *, uint32_t);
    const Fn fns[2] = {ctx.Original<Fn>(rva), reinterpret_cast<Fn>(Kind<K>::Constructor())};
    Scope scope;
    static const char *const names[] = {"flag1", "flag0", "nothing", "strategy", "throw", "strategy+throw", "second"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 700; ++seed) {
        std::mt19937 rng(seed);
        const uint32_t flag = rng() % 2 ? 1 + rng() % 3 : 0;
        const int m0 = int(rng() % 5), m1 = int(rng() % 5);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 1);
            FillBuffer(fill);
            TestLayout(fill);
            if (!flag) PutWord(4, gVbt);
            StartSide(K, nullptr);
            svcfx::AddRange(gBuf, sizeof(gBuf), kBufTag);
            gMode[0] = m0, gMode[1] = m1;
            void *result = nullptr;
            Blob &b = outcome[side];
            const int how = Ended([&] { result = fns[side](gBuf, flag); });
            b.push_back(uint32_t(how));
            b.push_back(P(result));
            if (side == 1 && flag && how == 0) {
                // The faces' places the hook adapters step back by (virtual-base offsets: no offsetof).
                auto *const made = static_cast<typename Kind<K>::Type *>(static_cast<void *>(gBuf));
                const uint32_t persist = P(static_cast<cIGZPersistSerializable2 *>(made)) - P(gBuf);
                const uint32_t face = P(static_cast<cIChannelType *>(made)) - P(gBuf);
                if (persist != uint32_t(Kind<K>::Type::kPersistFaceOffset) ||
                    face != uint32_t(Kind<K>::Type::kTypeFaceOffset))
                    ctx.Fail("construct: faces at +%#x, +%#x", persist, face);
            }
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            MappedWords(b, gBuf, sizeof(gBuf));
            EndSide(b, scope.deletes);
        }
        paths.Hit(flag ? 0 : 1);
        paths.Hit(m0 == mNothing ? 2 : m0 == mS1 || m0 == mS2 ? 3 : m0 == mThrow ? 4 : 5);
        if (K >= kXYZ && m0 != mThrow && m0 != mS1Throw) paths.Hit(6);
        else if (K < kXYZ) paths.Hit(6); // one create only: counted with the others
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "construct", seed)) return;
    }
    paths.Check(ctx, "construct");
}

// ---- Destruct and the deleting destructor: a test layout, the strategy S1 or none ----
template <int K> void TestDestruct(difftest::Context &ctx, uint32_t rva, bool deleting)
{
    using C = typename Kind<K>::Type;
    using Fn = void *(__thiscall *)(void *, uint32_t);
    using DestructFn = void(__thiscall *)(void *);
    void *const ours = deleting ? Ours<K>(reinterpret_cast<void *>(&cChannelTypeAdapters<C>::DeletingDestructor), kPrimary, 0)
                                : reinterpret_cast<void *>(&cChannelTypeAdapters<C>::Destruct);
    const Fn fns[2] = {ctx.Original<Fn>(rva), reinterpret_cast<Fn>(ours)};
    Scope scope;
    static const char *const names[] = {"strategy", "none", "delete", "keep"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed);
        const bool strategy = rng() % 2;
        const uint32_t flags = deleting ? rng() : 0;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 5 + 3);
            FillBuffer(fill);
            TestLayout(fill);
            PutWord(4, gVbt);
            PutWord(0xc, strategy ? &F(kS1) : nullptr);
            StartSide(K, nullptr);
            // A heap copy (the deleting form frees it): its words hold no pointers into itself, so they compare raw.
            uint8_t *const object = static_cast<uint8_t *>(std::malloc(sizeof(gBuf)));
            std::memcpy(object, gBuf, sizeof(gBuf));
            svcfx::AddRange(object, sizeof(gBuf), kBufTag);
            void *result = nullptr;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] {
                if (deleting) result = fns[side](object, flags);
                else reinterpret_cast<DestructFn>(fns[side])(object);
            })));
            if (deleting) b.push_back(Norm(P(result)));
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            MappedWords(b, object, sizeof(gBuf));
            const int deleted = scope.deletes.Count();
            b.push_back(uint32_t(deleted));
            for (int i = 0; i < deleted; ++i)
                b.push_back(scope.deletes.At(i).block == object), b.push_back(scope.deletes.At(i).size);
            for (unsigned f : {kS1, kS1U}) b.push_back(uint32_t(F(f).refs));
            if (!scope.deletes.Deleted(object)) std::free(object);
            scope.deletes.Release();
        }
        paths.Hit(strategy ? 0 : 1);
        if (deleting) paths.Hit(flags & 1 ? 2 : 3);
        else paths.Hit(2), paths.Hit(3);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], deleting ? "deleting" : "destruct", seed)) return;
    }
    paths.Check(ctx, deleting ? "deleting" : "destruct");
}

// ---- Instance and InstanceUnknown: the cell empty or a fake part, the creates by mode, the allocation failing ----
template <int K> void TestInstance(difftest::Context &ctx, uint32_t rva, bool unknown)
{
    using C = typename Kind<K>::Type;
    using Fn = void *(__cdecl *)();
    const Fn fns[2] = {ctx.Original<Fn>(rva), unknown ? reinterpret_cast<Fn>(&C::InstanceUnknown)
                                                      : reinterpret_cast<Fn>(&C::Instance)};
    Scope scope;
    static const char *const names[] = {"set", "built", "bad_alloc", "throw", "strategy+throw", "cell fake", "cell own"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 900; ++seed) {
        std::mt19937 rng(seed);
        const bool set = rng() % 6 == 0;
        const bool fail = !set && rng() % 7 == 0;
        const int m0 = int(rng() % kModes), m1 = int(rng() % 3);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide(K, set ? &F(kPart).id : nullptr);
            gMode[0] = m0, gMode[1] = m1;
            gFailAt = fail ? 1 : 0;
            void *result = nullptr;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { result = fns[side](); })));
            b.push_back(Norm(P(result)));
            b.push_back(Norm(*GameAddress<uint32_t>(kCell[K])));
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            for (unsigned i = 0; i < gBlockCount; ++i) MappedWords(b, gBlocks[i], kSize[K]); // kept even when deleted
            EndSide(b, scope.deletes);
        }
        if (set) paths.Hit(0);
        else if (fail) paths.Hit(2);
        else if (m0 == mThrow) paths.Hit(3);
        else if (m0 == mS1Throw) paths.Hit(4);
        else {
            paths.Hit(1);
            if (m0 == mCellFake) paths.Hit(5);
            if (m0 == mCellOwn) paths.Hit(6);
        }
        if (!svcfx::Same(ctx, outcome[0], outcome[1], unknown ? "instance unknown" : "instance", seed)) return;
    }
    paths.Check(ctx, unknown ? "instance unknown" : "instance");
}

template <int K> void TestClassId(difftest::Context &ctx, uint32_t rva)
{
    using Fn = uint32_t(__cdecl *)();
    const Fn fns[2] = {ctx.Original<Fn>(rva), &Kind<K>::Type::ClassId};
    for (int i = 0; i < 40; ++i) {
        ++ctx.cases;
        if (fns[0]() != fns[1]()) return ctx.Fail("class id %08x ours %08x", fns[0](), fns[1]());
    }
}

// ---- QueryInterface: a test layout whose persist face holds gFaceVt (slot 1, AddRef, logs) ----
template <int K> void TestQueryInterface(difftest::Context &ctx, uint32_t rva)
{
    using C = typename Kind<K>::Type;
    using Fn = uint32_t(__thiscall *)(void *, uint32_t, void **);
    const Fn fns[2] = {ctx.Original<Fn>(rva), reinterpret_cast<Fn>(Ours<K>(
                                                  reinterpret_cast<void *>(&cChannelTypeAdapters<C>::QueryInterface), kPersist, 0))};
    Scope scope;
    static const char *const names[] = {"no out", "unknown 1", "unknown 2", "persist", "own", "derived", "other"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 700; ++seed) {
        std::mt19937 rng(seed);
        const bool noOut = rng() % 8 == 0;
        uint32_t riid;
        int path;
        switch (rng() % 7) {
        case 0: riid = 1, path = 1; break;
        case 1: riid = 0x5b0aaa74, path = 2; break;
        case 2: riid = 0x5b016a10, path = 3; break;
        case 3: riid = kIid[K >= kXYZ ? K - 2 : K], path = 4; break; // the F<n> part
        case 4: riid = kIid[K >= kXYZ ? K : 4 + rng() % 2], path = K >= kXYZ ? 5 : 6; break;
        case 5: riid = kIid[rng() % 6], path = -1; break;
        default: riid = rng(), path = 6; break;
        }
        if (path < 0) {
            const int own = K >= kXYZ ? K - 2 : K;
            path = riid == kIid[own] ? 4 : K >= kXYZ && riid == kIid[K] ? 5 : 6;
        }
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 3 + 11);
            FillBuffer(fill);
            TestLayout(fill);
            PutWord(4, gVbt);
            PutWord(4 + size_t(gVbt[1]), gFaceVt);
            StaticFaces();
            gFaceRet[1] = fill();
            StartSide(K, nullptr);
            static void *out;
            out = reinterpret_cast<void *>(uintptr_t(0x5e5e5e5e));
            uint32_t result = 0;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { result = fns[side](gBuf + 0x14, riid, noOut ? nullptr : &out); })));
            b.push_back(result & 0xff);
            b.push_back(P(out) == 0x5e5e5e5e ? 0x5e5e5e5e : P(out) - P(gBuf));
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            MappedWords(b, gBuf, sizeof(gBuf));
        }
        paths.Hit(noOut ? 0 : size_t(path));
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "query interface", seed)) return;
    }
    if (K < kXYZ) paths.hits[5] = 40; // no derived interface
    paths.Check(ctx, "query interface");
}

// ---- GetTypeInfo: the record and its string; the allocation failing ----
template <int K> void TestGetTypeInfo(difftest::Context &ctx, uint32_t rva)
{
    using C = typename Kind<K>::Type;
    using Fn = void *(__thiscall *)(void *, cPersistTypeInfo *);
    const Fn fns[2] = {ctx.Original<Fn>(rva), reinterpret_cast<Fn>(Ours<K>(
                                                  reinterpret_cast<void *>(&cChannelTypeAdapters<C>::GetTypeInfo), kPersist, 4))};
    Scope scope;
    static const char *const names[] = {"built", "bad_alloc"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 200; ++seed) {
        std::mt19937 rng(seed);
        const bool fail = rng() % 3 == 0;
        // The face's static place, or (through the adapters) anywhere: the body reads nothing of the object.
        uint8_t *const self = gBuf + 0x14 + (gOwnTables ? 0 : rng() % 2 * 0x40);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide(K, nullptr);
            StaticFaces();
            gFailAt = fail ? 1 : 0;
            static cPersistTypeInfo out;
            std::memset(&out, 0x5e, sizeof(out));
            void *result = nullptr;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { result = fns[side](self, &out); })));
            b.push_back(result == &out);
            b.push_back(fail ? P(out.mName) : Norm(P(out.mName)));
            b.push_back(out.mTypeId), b.push_back(out.mVersion);
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            for (unsigned i = 0; i < gBlockCount; ++i) Words(b, gBlocks[i], 0x20);
            EndSide(b, scope.deletes);
        }
        paths.Hit(fail ? 1 : 0);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "type info", seed)) return;
    }
    paths.Check(ctx, "type info");
}

// ---- Write: the stream's slot 28 answers seeded words or throws at the chosen call; the allocations failing ----
// Through our own tables the slot is the interface's (void): its eax is not compared there.
template <int K> void TestWrite(difftest::Context &ctx, uint32_t rva)
{
    using C = typename Kind<K>::Type;
    using Fn = uint32_t(__thiscall *)(void *, void *);
    const Fn fns[2] = {ctx.Original<Fn>(rva),
                       reinterpret_cast<Fn>(Ours<K>(reinterpret_cast<void *>(&cChannelTypeAdapters<C>::Write), kPersist, 5))};
    Scope scope;
    static const char *const names[] = {"written", "stream throws", "bad_alloc", "second record throws"};
    Paths<std::size(names)> paths{names};
    const int records = K >= kXYZ ? 2 : 1;
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed);
        const int throwAt = rng() % 3 == 0 ? 1 + int(rng() % records) : 0;
        const int failAt = !throwAt && rng() % 4 == 0 ? 1 + int(rng() % records) : 0;
        const uint32_t rets[3] = {rng(), rng(), rng()};
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide(K, nullptr);
            StaticFaces();
            gWriteThrowAt = throwAt;
            gFailAt = failAt;
            std::memcpy(gWriteRet, rets, sizeof(rets));
            uint32_t result = 0;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { result = fns[side](gBuf + 0x14, &F(kWriter)); })));
            b.push_back(gOwnTables ? 0 : result);
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            EndSide(b, scope.deletes);
        }
        paths.Hit(throwAt == 2 ? 3 : throwAt ? 1 : failAt ? 2 : 0);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "write", seed)) return;
    }
    if (K < kXYZ) paths.hits[3] = 40; // one record only
    paths.Check(ctx, "write");
}

// ---- the type face's Count and ByteSize: a test layout whose type face holds gFaceVt ----
void TestTypeFace(difftest::Context &ctx, void *original, void *ours)
{
    using Fn = uint32_t(__thiscall *)(void *);
    const Fn fns[2] = {reinterpret_cast<Fn>(original), reinterpret_cast<Fn>(ours)};
    Scope scope;
    for (uint32_t seed = 0; seed < 200; ++seed) {
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 13 + 5);
            FillBuffer(fill);
            TestLayout(fill);
            PutWord(4, gVbt);
            PutWord(4 + size_t(gVbt[2]), gFaceVt);
            PutWord(0x18, 0u); // the type face's vtordisp (the image's table slots and ours are thunks)
            for (uint32_t &r : gFaceRet) r = fill();
            StartSide(0, nullptr);
            Blob &b = outcome[side];
            b.push_back(fns[side](gBuf + 0x1c));
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
        }
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "type face", seed)) return;
    }
}

// ---- the folded slots, the image's table slot against ours (the faces at their static places, vtordisps 0) ----
// AddRef (persist slot 1): the count at +8.
template <int K> void TestAddRef(difftest::Context &ctx)
{
    using Fn = uint32_t(__thiscall *)(void *);
    const Fn fns[2] = {reinterpret_cast<Fn>(ImageSlot<K>(ctx, kPersist, 1)), reinterpret_cast<Fn>(OwnSlot<K>(kPersist, 1))};
    Scope scope;
    for (uint32_t seed = 0; seed < 100; ++seed) {
        std::mt19937 rng(seed);
        const uint32_t count = rng() % 4 == 0 ? 0xffffffffu : rng() % 2 ? rng() % 6 : rng();
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 5 + 3);
            FillBuffer(fill);
            PutWord(0x10, 0u);
            PutWord(8, count);
            StartSide(K, nullptr);
            uint32_t result = 0;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { result = fns[side](gBuf + 0x14); })));
            b.push_back(result);
            Words(b, gBuf, sizeof(gBuf));
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            EndSide(b, scope.deletes);
        }
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "add ref", seed)) return;
    }
}

// Release (persist slot 2): the count at +8; at 0 the object deletes itself through primary slot 0 (gPrimaryVt, logs).
template <int K> void TestRelease(difftest::Context &ctx)
{
    using Fn = uint32_t(__thiscall *)(void *);
    const Fn fns[2] = {reinterpret_cast<Fn>(ImageSlot<K>(ctx, kPersist, 2)), reinterpret_cast<Fn>(OwnSlot<K>(kPersist, 2))};
    Scope scope;
    static const char *const names[] = {"left", "deleted"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 200; ++seed) {
        std::mt19937 rng(seed);
        const uint32_t count = rng() % 3 == 0 ? 1 : rng() % 2 ? 2 + rng() % 5 : rng();
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 3 + 7);
            FillBuffer(fill);
            PutWord(0, gPrimaryVt);
            PutWord(0x10, 0u);
            PutWord(8, count);
            StartSide(K, nullptr);
            uint32_t result = 0;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { result = fns[side](gBuf + 0x14); })));
            b.push_back(result);
            Words(b, gBuf, sizeof(gBuf));
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            EndSide(b, scope.deletes);
        }
        paths.Hit(count == 1 ? 1 : 0);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "release", seed)) return;
    }
    paths.Check(ctx, "release", 30);
}

// Read (persist slot 3): the reader's ReadTypeInfo (slot 26, logged) fills the record (a counted name fake or none) or
// throws at the chosen read; the name is released. XYZ and Q read their own record, then the F type's.
uint32_t gReadName, gReadAnswer;
int gReads, gReadThrowAt; // the record reads so far; the one that throws (0: none)
uint32_t ReadInfo(svcfx::Obj *, uint32_t *a)
{
    uint32_t *const info = reinterpret_cast<uint32_t *>(uintptr_t(a[0]));
    Ev(evRead), Ev(Norm(a[0]));
    if (++gReads == gReadThrowAt) throw 0x5eed;
    info[0] = gReadName, info[1] = 0x48ee7a41, info[2] = 1;
    return gReadAnswer;
}
template <int K> void TestRead(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(void *, void *);
    const Fn fns[2] = {reinterpret_cast<Fn>(ImageSlot<K>(ctx, kPersist, 3)), reinterpret_cast<Fn>(OwnSlot<K>(kPersist, 3))};
    Scope scope;
    static const char *const names[] = {"name", "no name", "first read throws", "second read throws"};
    Paths<std::size(names)> paths{names};
    const int records = K >= kXYZ ? 2 : 1;
    for (uint32_t seed = 0; seed < 200; ++seed) {
        std::mt19937 rng(seed);
        const bool name = rng() % 3 != 0;
        const uint32_t answer = rng() % 2 ? rng() : 0;
        const int throwAt = rng() % 3 == 0 ? 1 + int(rng() % records) : 0;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 3 + 1);
            FillBuffer(fill);
            PutWord(0x10, 0u);
            StartSide(K, nullptr);
            F(kWriter).Set(26, "x", 0u, &ReadInfo);
            gReadName = name ? P(&F(kS1U)) : 0;
            gReadAnswer = answer;
            gReads = 0, gReadThrowAt = throwAt;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { fns[side](gBuf + 0x14, &F(kWriter)); })));
            Words(b, gBuf, sizeof(gBuf));
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            EndSide(b, scope.deletes);
        }
        paths.Hit(throwAt ? 1 + throwAt : name ? 0 : 1);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "read", seed)) return;
    }
    if (K < kXYZ) paths.hits[3] = 20; // one record only
    paths.Check(ctx, "read", 20);
}

// SetStrategy (primary slot 1; the image's 0x9dc390, folded with cAnimResourceConst's SetHeld, never hooked): the word
// +0xc holds none, S1 or S2 (counted); the argument is none, S1 or S2. The new one is counted before the old released.
template <int K> void TestSetStrategy(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(void *, void *);
    const Fn fns[2] = {reinterpret_cast<Fn>(ImageSlot<K>(ctx, kPrimary, 1)), reinterpret_cast<Fn>(OwnSlot<K>(kPrimary, 1))};
    if (P(ImageSlot<K>(ctx, kPrimary, 1)) != P(ctx.Original<void *>(0x9dc390))) ctx.Fail("set strategy: not 0x9dc390");
    Scope scope;
    static const char *const names[] = {"same", "none to one", "one to none", "one to another"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 120; ++seed) {
        std::mt19937 rng(seed);
        const unsigned held = rng() % 3, given = rng() % 3; // 0 none, 1 S1, 2 S2
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 11 + 2);
            FillBuffer(fill);
            StartSide(K, nullptr);
            void *const faces[3] = {nullptr, &F(kS1), &F(kS2)};
            PutWord(0xc, faces[held]);
            if (held) ++F(held == 1 ? kS1U : kS2U).refs;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { fns[side](gBuf, faces[given]); })));
            Words(b, gBuf, sizeof(gBuf));
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            EndSide(b, scope.deletes);
        }
        paths.Hit(held == given ? 0 : !held ? 1 : !given ? 2 : 3);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "set strategy", seed)) return;
    }
    paths.Check(ctx, "set strategy", 15);
}

// The type face's five slots (ComponentCount, Count, ByteSize, KeyChannelCount, GetHandler): a test layout whose type
// face holds gFaceVt, the strategy word +0xc seeded.
template <int K> void TestTypeSlots(difftest::Context &ctx)
{
    for (unsigned slot = 0; slot < 5; ++slot) TestTypeFace(ctx, ImageSlot<K>(ctx, kFace, slot), OwnSlot<K>(kFace, slot));
}

struct OwnTables {
    OwnTables() { gOwnTables = true; }
    ~OwnTables() { gOwnTables = false; }
};

} // namespace

#define CHANNEL_TYPE_TESTS(K, N, ctor, dtor, del, unk, cls, inst, qi, info, write)                                       \
    DIFF_TEST(AnimChannels_Type##N##_Construct, ctor) { TestConstruct<K>(ctx, ctor); }                                   \
    DIFF_TEST(AnimChannels_Type##N##_Destruct, dtor) { TestDestruct<K>(ctx, dtor, false); }                              \
    DIFF_TEST(AnimChannels_Type##N##_DeletingDestructor, del) { TestDestruct<K>(ctx, del, true); }                       \
    DIFF_TEST(AnimChannels_Type##N##_InstanceUnknown, unk) { TestInstance<K>(ctx, unk, true); }                          \
    DIFF_TEST(AnimChannels_Type##N##_ClassId, cls) { TestClassId<K>(ctx, cls); }                                         \
    DIFF_TEST(AnimChannels_Type##N##_Instance, inst) { TestInstance<K>(ctx, inst, false); }                              \
    DIFF_TEST(AnimChannels_Type##N##_QueryInterface, qi) { TestQueryInterface<K>(ctx, qi); }                             \
    DIFF_TEST(AnimChannels_Type##N##_GetTypeInfo, info) { TestGetTypeInfo<K>(ctx, info); }                               \
    DIFF_TEST(AnimChannels_Type##N##_Write, write) { TestWrite<K>(ctx, write); }                                         \
    DIFF_TEST(AnimChannels_Type##N##_SetStrategy, 0x9dc390) { TestSetStrategy<K>(ctx); }                                 \
    /* Our side through our compiler's own tables; the folded slots against the image's table slots. */                 \
    DIFF_TEST(AnimChannels_Type##N##_Slots, ctor)                                                                        \
    {                                                                                                                    \
        OwnTables own;                                                                                                   \
        TestDestruct<K>(ctx, del, true);                                                                                 \
        TestQueryInterface<K>(ctx, qi);                                                                                  \
        TestGetTypeInfo<K>(ctx, info);                                                                                   \
        TestWrite<K>(ctx, write);                                                                                        \
        TestAddRef<K>(ctx);                                                                                              \
        TestRelease<K>(ctx);                                                                                             \
        TestRead<K>(ctx);                                                                                                \
        TestTypeSlots<K>(ctx);                                                                                           \
    }

CHANNEL_TYPE_TESTS(kF1, F1, 0x9dbf30, 0x9dc040, 0x9dc0f0, 0x9dc130, 0x9dc150, 0x9dc160, 0x9dc280, 0x9dc3e0, 0x9dc4a0)
CHANNEL_TYPE_TESTS(kF2, F2, 0x9dc500, 0x9dc610, 0x9dc6c0, 0x9dc6e0, 0x9dc700, 0x9dc710, 0x9dc800, 0x9dc890, 0x9dc950)
CHANNEL_TYPE_TESTS(kF3, F3, 0x9dc9b0, 0x9dcac0, 0x9dcb70, 0x9dcb90, 0x9dcbb0, 0x9dcbc0, 0x9dccb0, 0x9dcd40, 0x9dce00)
CHANNEL_TYPE_TESTS(kF4, F4, 0x9dce60, 0x9dcf70, 0x9dd020, 0x9dd040, 0x9dd060, 0x9dd070, 0x9dd160, 0x9dd1f0, 0x9dd2b0)
CHANNEL_TYPE_TESTS(kXYZ, XYZ, 0x9dd310, 0x9dd470, 0x9dd4c0, 0x9dd4e0, 0x9dd500, 0x9dd510, 0x9dd5f0, 0x9dd650, 0x9dd710)
CHANNEL_TYPE_TESTS(kQ, Q, 0x9dd780, 0x9dd8e0, 0x9dd930, 0x9dd970, 0x9dd990, 0x9dd9a0, 0x9dda80, 0x9ddae0, 0x9ddba0)

DIFF_TEST(AnimChannels_TypeFace_Count, 0x9dc260)
{
    TestTypeFace(ctx, ctx.Original<void *>(0x9dc260), reinterpret_cast<void *>(&cChannelTypeFaceAdapters::Count));
}
DIFF_TEST(AnimChannels_TypeFace_ByteSize, 0x9dc240)
{
    TestTypeFace(ctx, ctx.Original<void *>(0x9dc240), reinterpret_cast<void *>(&cChannelTypeFaceAdapters::ByteSize));
}
