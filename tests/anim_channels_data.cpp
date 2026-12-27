// Differential tests for cChannelData and the factory 0x9f0ca0 (src/sg/cChannelData.{h,cpp}, lane 261117o, row AN-2b).
// Fixture: tests/anim_channels_fixture.h (operator new / delete / delete[] on both sides, the pool globals and type cells
// saved and restored).
//
// The object is the static buffer gBuf (the same address on both sides, so its words compare raw). For the face bodies
// its vbptr (+4) is the test vbtable gVbt, whose word 1 leads to the unknown fake kObjU and word 2 to the data-face fake
// kData, both outside the buffer; the constructor and destructors get a vbtable with both faces at random slots of the
// buffer (TestLayout). Channel types are face fakes (kTA, kTB, kTC, kOld) whose cIGZUnknown is their unknown fake: Count
// (slot 1) and ByteSize (slot 2) answer value[1] and value[2]. The pool's blocks come from gArena (RZMemory::Malloc 0x1be3b0
// stood in on both sides). The reader and writer fakes log every call; Step throws at the chosen call (gThrowAt).
#include "anim_channels_fixture.h"
#include "anim_channels_tables.h"
#include "rz/RZMemory.h"
#include "sg/AnimChannels.h"
#include "sg/cChannelData.h"

namespace {

using namespace nGZSceneDBAnim;
using namespace anfx;

enum : unsigned { kObjU = 0, kData, kTA, kTAU, kTB, kTBU, kTC, kTCU, kOld, kOldU, kName, kReader, kWriter };

alignas(16) uint8_t gBuf[0x140];
constexpr uint32_t kBufTag = 0x0c000000;
alignas(16) uint8_t gArena[0x800];
alignas(16) uint32_t gVals[16];
uint32_t gSentinel[2];

constexpr uint32_t kElementSize = 0x10632a8, kBlockSize = 0x10632ac, kBlocks = 0x10632b0, kFree = 0x10632b4;
constexpr uint32_t kCells[4] = {0x10f5b60, 0x10f5b64, 0x10f5b68, 0x10f5b6c};

uint32_t &Global(uint32_t rva) { return *GameAddress<uint32_t>(rva); }

void *__cdecl ArenaMalloc(uint32_t bytes)
{
    Ev(evMalloc), Ev(bytes);
    return gArena + 0x100;
}

void FillBuffer(std::mt19937 &rng, uint8_t *p, size_t bytes)
{
    for (size_t i = 0; i < bytes; i += 4) Put(p + i, rng());
}

// Word 0 is -4; words 1 and 2 put the faces (each after its vtordisp) at distinct 8-byte slots of gBuf from 0x30.
int32_t gVbt[3];
void TestLayout(std::mt19937 &rng)
{
    gVbt[0] = -4;
    gVbt[1] = int32_t((6 + rng() % 0x1d) * 8);
    do gVbt[2] = int32_t((6 + rng() % 0x1d) * 8); while (gVbt[2] == gVbt[1]);
}
// The face bodies' layout: word 1 to kObjU, word 2 to kData (from +4).
void FakeLayout()
{
    gVbt[0] = -4;
    gVbt[1] = int32_t(P(&F(kObjU)) - P(gBuf + 4));
    gVbt[2] = int32_t(P(&F(kData)) - P(gBuf + 4));
    PutP(gBuf + 4, gVbt);
}

// Fresh fakes: the four channel-type face fakes with counts and byte sizes from `rng`.
void Fakes(std::mt19937 &rng)
{
    StartSide();
    svcfx::AddRange(gBuf, sizeof(gBuf), kBufTag);
    for (unsigned face : {kTA, kTB, kTC, kOld}) {
        fwfx::VirtualBaseFace(face, face + 1);
        F(face).Set(1, "", 0u, &Answer<1>);
        F(face).Set(2, "", 0u, &Answer<2>);
        const uint32_t count = rng() % 9;
        F(face).value[1] = count;
        F(face).value[2] = count * 4 - (count ? rng() % 4 : 0);
    }
}
void Refs(Blob &b)
{
    for (unsigned f : {kObjU, kTAU, kTBU, kTCU, kOldU, kName}) b.push_back(uint32_t(F(f).refs));
}

// ---- the stream fakes: every call is a step; step gThrowAt throws ----
int gThrowAt = 0, gCalls = 0;
uint32_t gTen[2];
unsigned gTenN = 0;
void Step()
{
    if (++gCalls == gThrowAt) Ev(evThrow), throw 0x5eed;
}
template <unsigned S> uint32_t Stepped(svcfx::Obj *self, uint32_t *)
{
    Step();
    return self->ret[S];
}
uint32_t Ten(svcfx::Obj *, uint32_t *)
{
    Step();
    return gTen[gTenN++ & 1];
}
void *gReadName, *gReadType;
uint32_t ReadInfo(svcfx::Obj *, uint32_t *a)
{
    uint32_t *const info = reinterpret_cast<uint32_t *>(uintptr_t(a[0]));
    info[0] = P(gReadName), info[1] = 0x3b071a5b, info[2] = 3;
    Step();
    return 1;
}
uint32_t ReadObject(svcfx::Obj *, uint32_t *a)
{
    *reinterpret_cast<void **>(uintptr_t(a[1])) = gReadType;
    Step();
    return 1;
}
uint32_t WriteRecord(svcfx::Obj *, uint32_t *a)
{
    const uint32_t *const record = reinterpret_cast<const uint32_t *>(uintptr_t(a[0]));
    Ev(evRecord), Ev(Norm(record[0])), Ev(record[1]), Ev(record[2]);
    if (record[0]) Words(svcfx::gEv, reinterpret_cast<const void *>(uintptr_t(record[0])), 0x20);
    Step();
    return 7;
}
// The data face's slot 5 (the type): a sequence.
void *gTypes[3];
unsigned gTypeN = 0;
uint32_t TypeSeq(svcfx::Obj *, uint32_t *) { return P(gTypes[gTypeN++ % 3]); }

// ---- Construct ----
void TestConstruct(difftest::Context &ctx)
{
    using Fn = void *(__thiscall *)(void *, uint32_t);
    const Fn fns[2] = {ctx.Original<Fn>(0x9e0a80), reinterpret_cast<Fn>(const_cast<uint8_t *>(&AN_cChannelData_Constructor))};
    Scope scope;
    static const char *const names[] = {"most-derived", "base"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 200; ++seed) {
        std::mt19937 rng(seed);
        const uint32_t flag = rng() % 2 ? 1 + rng() % 0x7fffffff : 0;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 1);
            FillBuffer(fill, gBuf, sizeof(gBuf));
            TestLayout(fill);
            if (!flag) PutP(gBuf + 4, gVbt);
            Fakes(fill);
            void *result = nullptr;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { result = fns[side](gBuf, flag); })));
            b.push_back(P(result));
            anchan::MappedWords(b, gBuf, sizeof(gBuf));
            EndSide(b);
        }
        paths.Hit(flag ? 0 : 1);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "construct", seed)) return;
    }
    paths.Check(ctx, "construct");
}

// ---- Destruct and the deleting destructor: values or none, a type or none; the pool's free list ----
void TestDestruct(difftest::Context &ctx, bool deleting)
{
    using Fn = void *(__thiscall *)(void *, uint32_t);
    const Fn fns[2] = {ctx.Original<Fn>(deleting ? 0x9e0c50 : 0x9e0b10),
                       reinterpret_cast<Fn>(deleting ? reinterpret_cast<void *>(&cChannelDataAdapters::DeletingDestructor)
                                                     : reinterpret_cast<void *>(&cChannelDataAdapters::Destruct))};
    Scope scope;
    static const char *const names[] = {"values", "no values", "type", "no type", "pooled", "kept", "flag 4"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 500; ++seed) {
        std::mt19937 rng(seed);
        const bool values = rng() % 2, type = rng() % 2;
        const uint32_t flags = deleting ? rng() % 3 ? rng() % 8 : rng() : 0;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 5 + 3);
            FillBuffer(fill, gBuf, sizeof(gBuf));
            TestLayout(fill);
            PutP(gBuf + 4, gVbt);
            Fakes(fill);
            PutP(gBuf + 0xc, type ? &F(kTA) : nullptr);
            void *const block = values ? std::malloc(16) : nullptr;
            if (block) svcfx::AddRange(block, 16, 0x0d000000);
            PutP(gBuf + 0x10, block);
            Global(kFree) = P(gSentinel);
            void *result = nullptr;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] {
                if (deleting) result = fns[side](gBuf, flags);
                else reinterpret_cast<void(__thiscall *)(void *)>(fns[side])(gBuf);
            })));
            b.push_back(P(result));
            anchan::MappedWords(b, gBuf, sizeof(gBuf));
            b.push_back(Global(kFree));
            Refs(b);
            const bool freed = block && gDeletes->Deleted(block);
            EndSide(b);
            if (block && !freed) anfx::FreeBlock(block);
        }
        paths.Hit(values ? 0 : 1);
        paths.Hit(type ? 2 : 3);
        if (deleting) paths.Hit(!(flags & 1) ? 5 : flags & 4 ? 6 : 4);
        else paths.Hit(4), paths.Hit(5), paths.Hit(6);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], deleting ? "deleting" : "destruct", seed)) return;
    }
    paths.Check(ctx, deleting ? "deleting" : "destruct");
}

// ---- the pool: PoolAlloc (popped or refilled; element and block sizes, a block smaller than an element), PoolFree,
// Create ----
void PoolSetup(std::mt19937 &rng, bool refill, uint32_t element)
{
    FillBuffer(rng, gArena, sizeof(gArena));
    const unsigned pick = rng() % 4;
    const uint32_t count = pick == 0 ? 0 : pick == 1 ? 1 : 2 + rng() % 19;
    Global(kElementSize) = element;
    Global(kBlockSize) = count * element + (rng() % 2 ? rng() % element : 0);
    Global(kBlocks) = rng();
    Global(kFree) = refill ? 0 : P(gArena + 0x40 + rng() % 0x20 * 4); // aligned, so the element's words compare
}
void Pool(Blob &b)
{
    for (uint32_t rva : {kElementSize, kBlockSize, kBlocks, kFree}) b.push_back(Global(rva));
    anchan::MappedWords(b, gArena, sizeof(gArena));
}

void TestPoolAlloc(difftest::Context &ctx)
{
    using Fn = void *(__cdecl *)(uint32_t);
    const Fn fns[2] = {ctx.Original<Fn>(0x9e0bb0), &cChannelData::PoolAlloc};
    Scope scope;
    shape::StandIn malloc{0x1be3b0, &RZMemory::Malloc, &ArenaMalloc};
    static const char *const names[] = {"popped", "refilled", "one element", "no element"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 600; ++seed) {
        std::mt19937 rng(seed);
        const bool refill = rng() % 2;
        const uint32_t element = rng() % 3 ? 4 + rng() % 0x3d : 0x2c;
        uint32_t count = 0;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 3 + 1);
            PoolSetup(fill, refill, element);
            count = Global(kBlockSize) / element;
            Fakes(fill);
            void *result = nullptr;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { result = fns[side](rng()); })));
            b.push_back(P(result));
            Pool(b);
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            EndSide(b);
        }
        paths.Hit(refill ? 1 : 0);
        if (refill) paths.Hit(count == 1 ? 2 : count == 0 ? 3 : 1);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "pool alloc", seed)) return;
    }
    paths.Check(ctx, "pool alloc");
}

void TestPoolFree(difftest::Context &ctx)
{
    using Fn = void(__cdecl *)(void *);
    const Fn fns[2] = {ctx.Original<Fn>(0x9e0c30), &cChannelData::PoolFree};
    Scope scope;
    static const char *const names[] = {"block", "null"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 200; ++seed) {
        std::mt19937 rng(seed);
        const bool null = rng() % 3 == 0;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 3 + 2);
            PoolSetup(fill, false, 0x2c);
            Global(kFree) = fill() % 3 ? fill() : 0;
            Fakes(fill);
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { fns[side](null ? nullptr : gArena + 0x20 + seed % 0x100); })));
            Pool(b);
            EndSide(b);
        }
        paths.Hit(null ? 1 : 0);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "pool free", seed)) return;
    }
    paths.Check(ctx, "pool free");
}

void TestCreate(difftest::Context &ctx)
{
    using Fn = void *(__cdecl *)();
    const Fn fns[2] = {ctx.Original<Fn>(0x9e0cb0), reinterpret_cast<Fn>(&cChannelData::Create)};
    Scope scope;
    shape::StandIn malloc{0x1be3b0, &RZMemory::Malloc, &ArenaMalloc};
    static const char *const names[] = {"popped", "refilled"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 200; ++seed) {
        std::mt19937 rng(seed);
        const bool refill = rng() % 2;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 3 + 5);
            PoolSetup(fill, refill, 0x2c);
            if (Global(kBlockSize) < 0x2c) Global(kBlockSize) = 0x2c;
            Fakes(fill);
            void *result = nullptr;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { result = fns[side](); })));
            b.push_back(P(result));
            Pool(b);
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            EndSide(b);
        }
        paths.Hit(refill ? 1 : 0);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "create", seed)) return;
    }
    paths.Check(ctx, "create");
}

void TestClassId(difftest::Context &ctx)
{
    using Fn = uint32_t(__cdecl *)();
    const Fn fns[2] = {ctx.Original<Fn>(0x9e0d20), &cChannelData::ClassId};
    for (int i = 0; i < 40; ++i) {
        ++ctx.cases;
        if (fns[0]() != fns[1]()) return ctx.Fail("class id %08x ours %08x", fns[0](), fns[1]());
    }
}

// ---- QueryInterface (persist face, this = +0x1c) ----
void TestQueryInterface(difftest::Context &ctx)
{
    using Fn = uint32_t(__thiscall *)(void *, uint32_t, void **);
    const Fn fns[2] = {ctx.Original<Fn>(0x9e0db0), reinterpret_cast<Fn>(&cChannelDataAdapters::QueryInterface)};
    Scope scope;
    static const char *const names[] = {"no out", "unknown 1", "unknown 2", "data", "persist", "other"};
    Paths<std::size(names)> paths{names};
    constexpr uint32_t kIids[] = {1, 0x5b0aaa74, 0xbb017251, 0x5b016a10};
    for (uint32_t seed = 0; seed < 500; ++seed) {
        std::mt19937 rng(seed);
        const bool noOut = rng() % 8 == 0;
        const unsigned pick = rng() % 5;
        const uint32_t riid = pick < 4 ? kIids[pick] : rng();
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 3 + 11);
            FillBuffer(fill, gBuf, sizeof(gBuf));
            Fakes(fill);
            FakeLayout();
            static void *out;
            out = reinterpret_cast<void *>(uintptr_t(0x5e5e5e5e));
            uint32_t result = 0;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { result = fns[side](gBuf + 0x1c, riid, noOut ? nullptr : &out); })));
            b.push_back(result & 0xff);
            b.push_back(svcfx::NormOut(P(out)));
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            Refs(b);
            EndSide(b);
        }
        paths.Hit(noOut ? 0 : pick < 4 ? 1 + pick : 5);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "query interface", seed)) return;
    }
    paths.Check(ctx, "query interface");
}

// ---- Read: name and type present or not; a throw at each step ----
void TestRead(difftest::Context &ctx)
{
    using Fn = uint32_t(__thiscall *)(void *, void *);
    const Fn fns[2] = {ctx.Original<Fn>(0x9e0e20), reinterpret_cast<Fn>(&cChannelDataAdapters::Read)};
    Scope scope;
    static const char *const names[] = {"read", "name", "no name", "type", "no type", "throw early", "throw late",
                                        "flag 0"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 800; ++seed) {
        std::mt19937 rng(seed);
        const bool name = rng() % 3, type = rng() % 3;
        const int throwAt = rng() % 2 ? 1 + int(rng() % 6) : 0;
        const uint32_t ten[2] = {rng() % 20, rng() % 3 ? rng() : 0};
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 5 + 7);
            FillBuffer(fill, gBuf, sizeof(gBuf));
            Fakes(fill);
            FakeLayout();
            F(kData).Set(0, "p", 0u, &Stepped<0>);
            F(kData).Set(1, "", 0u, &Answer<1>);
            F(kData).value[1] = P(gVals);
            F(kReader).Set(26, "p", 0u, &ReadInfo);
            F(kReader).Set(24, "dp", 0u, &ReadObject);
            F(kReader).Set(10, "", 0u, &Ten);
            F(kReader).Set(20, "pd", 0u, &Stepped<20>);
            F(kReader).ret[20] = fill();
            gReadName = name ? &F(kName) : nullptr;
            gReadType = type ? &F(kTA) : nullptr;
            gThrowAt = throwAt, gCalls = 0, gTenN = 0;
            std::memcpy(gTen, ten, sizeof(ten));
            uint32_t result = 0;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { result = fns[side](gBuf + 0x1c, &F(kReader)); })));
            b.push_back(result);
            Words(b, gBuf, 0x30);
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            Refs(b);
            EndSide(b);
        }
        if (!throwAt || throwAt > 6) paths.Hit(0);
        paths.Hit(name ? 1 : 2);
        paths.Hit(type ? 3 : 4);
        if (throwAt) paths.Hit(throwAt <= 2 ? 5 : 6);
        if (!throwAt && !ten[1]) paths.Hit(7);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "read", seed)) return;
    }
    paths.Check(ctx, "read", 30);
}

// ---- GetTypeInfo ----
void TestGetTypeInfo(difftest::Context &ctx)
{
    using Fn = void *(__thiscall *)(void *, cPersistTypeInfo *);
    const Fn fns[2] = {ctx.Original<Fn>(0x9e0fb0), reinterpret_cast<Fn>(&cChannelDataAdapters::GetTypeInfo)};
    Scope scope;
    static const char *const names[] = {"built", "bad_alloc"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 200; ++seed) {
        std::mt19937 rng(seed);
        const bool fail = rng() % 3 == 0;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed);
            Fakes(fill);
            gFailAt = fail ? 1 : 0;
            static cPersistTypeInfo out;
            std::memset(&out, 0x5e, sizeof(out));
            void *result = nullptr;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { result = fns[side](gBuf + 0x1c, &out); })));
            b.push_back(result == &out);
            b.push_back(svcfx::NormOut(P(out.mName)));
            b.push_back(out.mTypeId), b.push_back(out.mVersion);
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            for (unsigned i = 0; i < gBlockCount; ++i) Words(b, gBlocks[i], 0x20);
            EndSide(b);
        }
        paths.Hit(fail ? 1 : 0);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "type info", seed)) return;
    }
    paths.Check(ctx, "type info");
}

// ---- Write: the type (null first or not, a different fake per fetch), the flag; a throw at each step; bad_alloc ----
void TestWrite(difftest::Context &ctx)
{
    using Fn = uint32_t(__thiscall *)(void *, void *);
    const Fn fns[2] = {ctx.Original<Fn>(0x9e1060), reinterpret_cast<Fn>(&cChannelDataAdapters::Write)};
    Scope scope;
    static const char *const names[] = {"written", "null type", "throw record", "throw later", "bad_alloc"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 700; ++seed) {
        std::mt19937 rng(seed);
        const bool nullType = rng() % 4 == 0;
        const int throwAt = rng() % 3 == 0 ? 1 + int(rng() % 4) : 0;
        const bool fail = !throwAt && rng() % 6 == 0;
        const uint32_t ten[2] = {rng(), rng()};
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 5 + 9);
            FillBuffer(fill, gBuf, sizeof(gBuf));
            Fakes(fill);
            FakeLayout();
            gTypes[0] = nullType ? nullptr : &F(kTA), gTypes[1] = &F(kTB), gTypes[2] = &F(kTC), gTypeN = 0;
            F(kData).Set(5, "", 0u, &TypeSeq);
            F(kData).Set(7, "", 0u, &Answer<7>);
            F(kData).value[7] = P(gVals);
            F(kWriter).Set(28, "x", 0u, &WriteRecord);
            F(kWriter).Set(25, "p", 0u, &Stepped<25>);
            F(kWriter).Set(10, "d", 0u, &Ten);
            F(kWriter).Set(20, "pd", 0u, &Stepped<20>);
            F(kWriter).ret[25] = fill(), F(kWriter).ret[20] = fill();
            gThrowAt = throwAt, gCalls = 0, gTenN = 0;
            std::memcpy(gTen, ten, sizeof(ten));
            gFailAt = fail ? 1 : 0;
            uint32_t result = 0;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { result = fns[side](gBuf + 0x1c, &F(kWriter)); })));
            b.push_back(result);
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            for (unsigned i = 0; i < gBlockCount; ++i) Words(b, gBlocks[i], 0x20);
            Refs(b);
            EndSide(b);
        }
        paths.Hit(fail ? 4 : throwAt == 1 ? 2 : throwAt ? 3 : 0);
        if (nullType) paths.Hit(1);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "write", seed)) return;
    }
    paths.Check(ctx, "write");
}

// ---- SetType (data face, this = +0x24): the same type or another, an old type or none; counts that overflow ----
void TestSetType(difftest::Context &ctx)
{
    using Fn = void *(__thiscall *)(void *, void *);
    const Fn fns[2] = {ctx.Original<Fn>(0x9e0d30), reinterpret_cast<Fn>(&cChannelDataAdapters::SetType)};
    Scope scope;
    static const char *const names[] = {"same", "swap", "from none", "huge", "bad_alloc"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 700; ++seed) {
        std::mt19937 rng(seed);
        const unsigned old = rng() % 3; // none, kTA, kTB
        const bool same = old && rng() % 3 == 0;
        const bool huge = rng() % 6 == 0;
        const uint32_t count = huge ? 0x3ffffff0u + rng() % 0x40 : rng() % 4 == 0 ? 0xffffffffu - rng() % 4 : 0;
        const bool fail = !huge && !count && rng() % 8 == 0;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 5 + 13);
            FillBuffer(fill, gBuf, sizeof(gBuf));
            Fakes(fill);
            void *const oldType = old == 1 ? &F(kTA) : old == 2 ? &F(kTB) : nullptr;
            void *const newType = same ? oldType : old == 1 ? &F(kTB) : &F(kTA);
            if (count) F(newType == &F(kTA) ? kTA : kTB).value[1] = count;
            PutP(gBuf + 0xc, oldType);
            gFailAt = fail ? 1 : 0;
            void *result = nullptr;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { result = fns[side](gBuf + 0x24, newType); })));
            b.push_back(Norm(P(result)));
            Words(b, gBuf, 0x10);
            uint32_t values;
            std::memcpy(&values, gBuf + 0x10, 4);
            b.push_back(gBlockCount ? Norm(values) : values);
            Words(b, gBuf + 0x14, sizeof(gBuf) - 0x14);
            if (gBlockCount && result) {
                const svcfx::Obj &t = *static_cast<const svcfx::Obj *>(newType);
                for (uint32_t i = 0; i < t.value[2]; ++i) b.push_back(static_cast<const uint8_t *>(result)[i]);
            }
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            Refs(b);
            EndSide(b);
        }
        paths.Hit(fail ? 4 : huge || count ? 3 : !old ? 2 : same ? 0 : 1);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "set type", seed)) return;
    }
    paths.Check(ctx, "set type");
}

// ---- SetValue, SetValues, GetValue (data face) ----
void TestValues(difftest::Context &ctx, int which)
{
    using SetFn = void(__thiscall *)(void *, float, uint32_t);
    using SetAllFn = void *(__thiscall *)(void *, const void *);
    using GetFn = float(__thiscall *)(void *, uint32_t);
    const uint32_t rva = which == 0 ? 0x9e0f50 : which == 1 ? 0x9e0f70 : 0x9e0ca0;
    void *const ours = which == 0 ? reinterpret_cast<void *>(&cChannelDataAdapters::SetValue)
                       : which == 1 ? reinterpret_cast<void *>(&cChannelDataAdapters::SetValues)
                                    : reinterpret_cast<void *>(&cChannelDataAdapters::GetValue);
    void *const fns[2] = {ctx.Original<void *>(rva), ours};
    Scope scope;
    static uint32_t source[16];
    for (uint32_t seed = 0; seed < 300; ++seed) {
        std::mt19937 rng(seed);
        const uint32_t index = rng() % 16;
        const uint32_t bits = rng() % 2 ? rng() : Bits(SomeFloat(rng));
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 5 + 17);
            FillBuffer(fill, gBuf, sizeof(gBuf));
            FillBuffer(fill, reinterpret_cast<uint8_t *>(gVals), sizeof(gVals));
            FillBuffer(fill, reinterpret_cast<uint8_t *>(source), sizeof(source));
            if (which == 2) gVals[index] = bits; // the value read: zeros of either sign, NaNs, infinities among them
            Fakes(fill);
            FakeLayout();
            PutP(gBuf + 0x10, gVals);
            F(kData).Set(5, "", 0u, &Answer<5>);
            F(kData).value[5] = P(&F(kTA));
            F(kTA).value[2] = fill() % 65;
            uint32_t result = 0;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] {
                if (which == 0) reinterpret_cast<SetFn>(fns[side])(gBuf + 0x24, Float(bits), index);
                else if (which == 1) result = P(reinterpret_cast<SetAllFn>(fns[side])(gBuf + 0x24, source));
                else result = Bits(reinterpret_cast<GetFn>(fns[side])(gBuf + 0x24, index));
            })));
            b.push_back(result);
            Words(b, gVals, sizeof(gVals));
            Words(b, gBuf, sizeof(gBuf));
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            EndSide(b);
        }
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "values", seed)) return;
    }
}

// ---- the factory 0x9f0ca0: the count (1-4 or another), the old data or none, the pool popped or refilled, the
// type's allocation failing ----
struct FakePart {
    const int32_t *vbptr;
};
FakePart gParts[4];
int32_t gPartVbt[4][3];
alignas(16) uint8_t gChannel[0xd0];

void TestMakeData(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(void *, int32_t);
    const Fn fns[2] = {ctx.Original<Fn>(0x9f0ca0), reinterpret_cast<Fn>(Addr(&cChannelAttributeData::MakeData))};
    Scope scope;
    shape::StandIn malloc{0x1be3b0, &RZMemory::Malloc, &ArenaMalloc};
    static const char *const names[] = {"F1", "F2", "F3", "F4", "other", "old", "no old", "refilled", "bad_alloc"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 700; ++seed) {
        std::mt19937 rng(seed);
        const int32_t count = rng() % 6 ? 1 + int32_t(rng() % 4) : rng() % 2 ? int32_t(rng()) : int32_t(rng() % 3) - 1;
        const bool old = rng() % 2, refill = rng() % 3 == 0;
        const bool fail = count >= 1 && count <= 4 && rng() % 8 == 0;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 19);
            PoolSetup(fill, refill, 0x2c);
            if (Global(kBlockSize) < 0x2c) Global(kBlockSize) = 0x2c * (1 + fill() % 4);
            FillBuffer(fill, gChannel, sizeof(gChannel));
            Fakes(fill);
            PutP(gChannel + 0xc8, old ? &F(kOld) : nullptr);
            for (int k = 0; k < 4; ++k) {
                gPartVbt[k][0] = gPartVbt[k][1] = 0;
                gPartVbt[k][2] = int32_t(P(&F(k % 2 ? kTB : kTA)) - P(&gParts[k]));
                gParts[k].vbptr = gPartVbt[k];
                Global(kCells[k]) = P(&gParts[k]);
            }
            gFailAt = fail ? 1 : 0;
            uint32_t arenaLaid[sizeof(gArena) / 4]; // the arena as laid: a word the body left alone is filler, compared raw
            normwords::SnapLaid(arenaLaid, gArena, sizeof(gArena));
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { fns[side](gChannel, count); })));
            Words(b, gChannel, sizeof(gChannel));
            for (uint32_t rva : {kElementSize, kBlockSize, kBlocks, kFree}) b.push_back(Global(rva));
            for (size_t i = 0; i < sizeof(gArena); i += 4) { // the new data (our tables as the image's); its values pointer by block
                uint32_t w;
                std::memcpy(&w, gArena + i, 4);
                b.push_back(normwords::StoredBlock(anchan::MapWord(w), arenaLaid[i / 4], 0xb10c0000u, [](uint32_t v) {
                    return BlockIndex(reinterpret_cast<void *>(uintptr_t(v)));
                }));
            }
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            Refs(b);
            EndSide(b);
        }
        paths.Hit(count >= 1 && count <= 4 ? size_t(count - 1) : 4);
        paths.Hit(old ? 5 : 6);
        if (refill) paths.Hit(7);
        if (fail) paths.Hit(8);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "make data", seed)) return;
    }
    paths.Check(ctx, "make data");
}

} // namespace

DIFF_TEST(AnimChannels_Data_Construct, 0x9e0a80) { TestConstruct(ctx); }
DIFF_TEST(AnimChannels_Data_Destruct, 0x9e0b10) { TestDestruct(ctx, false); }
DIFF_TEST(AnimChannels_Data_DeletingDestructor, 0x9e0c50) { TestDestruct(ctx, true); }
DIFF_TEST(AnimChannels_Data_PoolAlloc, 0x9e0bb0) { TestPoolAlloc(ctx); }
DIFF_TEST(AnimChannels_Data_PoolFree, 0x9e0c30) { TestPoolFree(ctx); }
DIFF_TEST(AnimChannels_Data_Create, 0x9e0cb0) { TestCreate(ctx); }
DIFF_TEST(AnimChannels_Data_ClassId, 0x9e0d20) { TestClassId(ctx); }
DIFF_TEST(AnimChannels_Data_QueryInterface, 0x9e0db0) { TestQueryInterface(ctx); }
DIFF_TEST(AnimChannels_Data_Read, 0x9e0e20) { TestRead(ctx); }
DIFF_TEST(AnimChannels_Data_GetTypeInfo, 0x9e0fb0) { TestGetTypeInfo(ctx); }
DIFF_TEST(AnimChannels_Data_Write, 0x9e1060) { TestWrite(ctx); }
DIFF_TEST(AnimChannels_Data_SetType, 0x9e0d30) { TestSetType(ctx); }
DIFF_TEST(AnimChannels_Data_SetValue, 0x9e0f50) { TestValues(ctx, 0); }
DIFF_TEST(AnimChannels_Data_SetValues, 0x9e0f70) { TestValues(ctx, 1); }
DIFF_TEST(AnimChannels_Data_GetValue, 0x9e0ca0) { TestValues(ctx, 2); }
DIFF_TEST(AnimChannels_Data_MakeData, 0x9f0ca0) { TestMakeData(ctx); }
