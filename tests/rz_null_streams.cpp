// Differential tests for the null streams (src/rz/cRZNullStreams.h): both constructors, both destructors and deleting
// destructors, and cRZNullIStream's Skip and raw read.
//
// Original and replacement run on identical junk-filled storage (canaries around the object); the object bytes, the
// return value and the owner's Release calls (with the vtable the stream carries at that moment) must match.
#include "difftest.h"
#include "rz/cRZNullStreams.h"
#include "vt_pairs.h"

#include <cstdio>
#include <cstring>
#include <random>
#include <vector>

namespace {

std::vector<uint32_t> gEv;
const void *gStream = nullptr;
const void *gOwnerSelf = nullptr;
uint32_t gRes = 0;

// The owner's Release: which object, and which of the two vtables the stream carries (2 the base, 4 the null stream's,
// 0 other). The base table is the side's own: the game's on the original side, our cRZIStream's / cRZOStream's on ours
// (tests/vt_pairs.h).
vtpair::Side gSide = vtpair::Side::Original;
uint32_t gBaseRva = 0;
const void *gOwnVt = nullptr;
uint32_t __fastcall OwnerRelease(void *self, void *)
{
    const void *vt;
    std::memcpy(&vt, gStream, sizeof(vt));
    gEv.push_back(uint32_t(self == gOwnerSelf) | (vtpair::IsTableOf(vt, gSide, gBaseRva) ? 2u : vt == gOwnVt ? 4u : 0u));
    return gRes;
}

struct Slot {
    uint8_t bytes[64];
    void Fill(std::mt19937 &rng)
    {
        for (uint8_t &b : bytes) b = static_cast<uint8_t>(rng());
    }
    void *Object() { return bytes + 16; }
    void Put(uint32_t offset, const void *word) { std::memcpy(bytes + 16 + offset, &word, sizeof(word)); }
};

struct Outcome {
    uint32_t ret = 0;
    std::vector<uint32_t> events;
};

template <typename Call> Outcome Observe(const void *stream, vtpair::Side side, Call call)
{
    gSide = side;
    gEv.clear();
    gStream = stream;
    Outcome o;
    o.ret = call();
    o.events = gEv;
    return o;
}

void Compare(difftest::Context &ctx, const char *what, const uint8_t *a, const uint8_t *b, size_t n, const Outcome &want,
             const Outcome &got)
{
    ++ctx.cases;
    if (want.ret != got.ret) ctx.Fail("%s: return original %u, ours %u", what, want.ret, got.ret);
    if (want.events != got.events)
        ctx.Fail("%s: owner releases differ (original %zu, ours %zu)", what, want.events.size(), got.events.size());
    if (!vtpair::SameBytes(a, b, n)) ctx.Fail("%s: memory differs", what);
}

// Ours runs the constructor under its C name (src/rz/cRZNullStreams.size.cpp), on the same junk.
void RunConstruct(difftest::Context &ctx, uint32_t rva, const uint8_t &ours, uint32_t seed, const char *what)
{
    auto orig = ctx.Original<void *(__thiscall *)(void *)>(rva);
    std::mt19937 rng(seed);
    for (int i = 0; i < 2000; ++i) {
        Slot a;
        a.Fill(rng);
        if (i % 2) std::memset(a.bytes, i % 4 == 1 ? 0 : 0xff, sizeof(a.bytes));
        Slot b = a;
        Outcome want = Observe(a.Object(), vtpair::Side::Original, [&] { return uint32_t(orig(a.Object()) == a.Object()); });
        Outcome got = Observe(b.Object(), vtpair::Side::Ours, [&] {
            using Constructor = void *(__thiscall *)(void *);
            return uint32_t(reinterpret_cast<Constructor>(const_cast<uint8_t *>(&ours))(b.Object()) == b.Object());
        });
        Compare(ctx, what, a.bytes, b.bytes, sizeof(a.bytes), want, got);
        if (want.ret != 1) ctx.Fail("%s: original did not return this", what);
    }
}

struct Owner {
    void *vtable;
};

// The destructor body: with and without an owner, the stream's own table or none stored first. Ours runs under its C
// name. The owner must be released once under the base table (the null stream's destructor stores it first).
void RunDestruct(difftest::Context &ctx, uint32_t rva, uint32_t ownRva, uint32_t baseRva, const uint8_t &ours,
                 uint32_t seed, const char *what)
{
    auto orig = ctx.Original<void(__thiscall *)(void *)>(rva);
    gOwnVt = ctx.image.At(ownRva);
    gBaseRva = baseRva;
    void *ownerVt[3] = {nullptr, nullptr, reinterpret_cast<void *>(&OwnerRelease)};
    Owner owner{ownerVt};
    gOwnerSelf = &owner;
    std::mt19937 rng(seed);
    for (int i = 0; i < 2000; ++i) {
        Slot a;
        a.Fill(rng);
        a.Put(0, i % 4 ? gOwnVt : nullptr);
        a.Put(0xc, i % 3 ? &owner : nullptr);
        Slot b = a;
        gRes = rng();
        Outcome want = Observe(a.Object(), vtpair::Side::Original, [&] { orig(a.Object()); return 0u; });
        Outcome got = Observe(b.Object(), vtpair::Side::Ours, [&] {
            using Destructor = void(__thiscall *)(void *);
            reinterpret_cast<Destructor>(const_cast<uint8_t *>(&ours))(b.Object());
            return 0u;
        });
        Compare(ctx, what, a.bytes, b.bytes, sizeof(a.bytes), want, got);
        if (i % 3 && want.events != std::vector<uint32_t>{3u})
            ctx.Fail("%s: the original did not release the owner once under the base vtable", what);
    }
}

// The deleting destructor: flag sets with and without bit 0, on heap blocks (so a real delete is safe); memory is
// compared only when nothing was freed. `ours` runs the adapter of the hook row.
template <typename Ours>
void RunDeletingDestructor(difftest::Context &ctx, uint32_t rva, uint32_t ownRva, uint32_t baseRva, size_t size,
                           uint32_t seed, const char *name, Ours ours)
{
    auto orig = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(rva);
    gOwnVt = ctx.image.At(ownRva);
    gBaseRva = baseRva;
    void *ownerVt[3] = {nullptr, nullptr, reinterpret_cast<void *>(&OwnerRelease)};
    Owner owner{ownerVt};
    gOwnerSelf = &owner;
    std::mt19937 rng(seed);
    const uint32_t flagSet[] = {0, 1, 2, 3, 0xfffffffeu, 0xffffffffu, 0x100, 0x101};
    for (int i = 0; i < 3000; ++i) {
        uint32_t flags = i < 8 ? flagSet[i] : flagSet[rng() % 8];
        auto *ha = static_cast<uint8_t *>(::operator new(size));
        auto *hb = static_cast<uint8_t *>(::operator new(size));
        Slot s;
        s.Fill(rng);
        s.Put(0, gOwnVt);
        s.Put(0xc, i % 3 ? &owner : nullptr);
        std::memcpy(ha, s.Object(), size);
        std::memcpy(hb, s.Object(), size);
        gRes = rng();
        Outcome want = Observe(ha, vtpair::Side::Original, [&] { return uint32_t(orig(ha, flags) == ha); });
        Outcome got = Observe(hb, vtpair::Side::Ours, [&] { return uint32_t(ours(hb, flags) == hb); });
        uint8_t a[0x20] = {}, b[0x20] = {};
        if (!(flags & 1)) {
            std::memcpy(a, ha, size);
            std::memcpy(b, hb, size);
            ::operator delete(ha);
            ::operator delete(hb);
        }
        char what[64];
        std::snprintf(what, sizeof(what), "%s(0x%x)", name, flags);
        Compare(ctx, what, a, b, size, want, got);
        if (want.ret != 1) ctx.Fail("%s: original did not return this", what);
    }
}

// Skip (count) and the raw read (data, size): the low byte of eax, the failed flag at +0x10 and every other byte
// compared. The read must not touch the data.
void RunFailingRead(difftest::Context &ctx, uint32_t rva, bool isRead, uint32_t seed, const char *what)
{
    using SkipFn = uint32_t(__thiscall *)(void *, uint32_t);
    using ReadFn = uint32_t(__thiscall *)(void *, void *, uint32_t);
    std::mt19937 rng(seed);
    for (int i = 0; i < 2000; ++i) {
        Slot a;
        a.Fill(rng);
        Slot b = a;
        uint8_t dataA[8], dataB[8];
        for (uint8_t &d : dataA) d = static_cast<uint8_t>(rng());
        std::memcpy(dataB, dataA, sizeof(dataB));
        const uint32_t count = i % 4 == 0 ? 0 : i % 4 == 1 ? 0xffffffffu : rng() % 64;
        Outcome want = Observe(a.Object(), vtpair::Side::Original, [&] {
            return (isRead ? ctx.Original<ReadFn>(rva)(a.Object(), dataA, count) : ctx.Original<SkipFn>(rva)(a.Object(), count)) & 0xff;
        });
        Outcome got = Observe(b.Object(), vtpair::Side::Ours, [&] {
            auto *stream = static_cast<cRZNullIStream *>(b.Object());
            return (isRead ? cRZNullStreamAdapters::GetVoid(stream, nullptr, dataB, count)
                           : cRZNullStreamAdapters::Skip(stream, nullptr, count)) & 0xff;
        });
        Compare(ctx, what, a.bytes, b.bytes, sizeof(a.bytes), want, got);
        if (std::memcmp(dataA, dataB, sizeof(dataA)) != 0) ctx.Fail("%s: data differs", what);
        if (want.ret != 0 || a.bytes[16 + 0x10] != 1) ctx.Fail("%s: the original did not fail and mark the stream", what);
    }
}

} // namespace

DIFF_TEST(cRZNullOStream_Construct, 0x1b4dbe)
{
    RunConstruct(ctx, 0x1b4dbe, cRZNullOStream_Constructor, 200, "cRZNullOStream::Construct");
}

DIFF_TEST(cRZNullIStream_Construct, 0x1b4da6)
{
    RunConstruct(ctx, 0x1b4da6, cRZNullIStream_Constructor, 201, "cRZNullIStream::Construct");
}

DIFF_TEST(cRZNullOStream_Destruct, 0x1b52cd)
{
    RunDestruct(ctx, 0x1b52cd, cRZNullOStream::kVTable, cRZOStream::kVTable, cRZNullOStream_Destructor, 202,
                "cRZNullOStream::Destruct");
}

DIFF_TEST(cRZNullIStream_Destruct, 0x1b52c2)
{
    RunDestruct(ctx, 0x1b52c2, cRZNullIStream::kVTable, cRZIStream::kVTable, cRZNullIStream_Destructor, 205,
                "cRZNullIStream::Destruct");
}

DIFF_TEST(cRZNullOStream_DeletingDestructor, 0x1b57cc)
{
    RunDeletingDestructor(ctx, 0x1b57cc, cRZNullOStream::kVTable, cRZOStream::kVTable, sizeof(cRZNullOStream), 203,
                          "cRZNullOStream::DeletingDestructor", [](void *p, uint32_t flags) -> void * {
                              return cRZNullStreamAdapters::DeletingDestructorO(static_cast<cRZNullOStream *>(p), nullptr, flags);
                          });
}

DIFF_TEST(cRZNullIStream_DeletingDestructor, 0x1b57ad)
{
    RunDeletingDestructor(ctx, 0x1b57ad, cRZNullIStream::kVTable, cRZIStream::kVTable, sizeof(cRZNullIStream), 206,
                          "cRZNullIStream::DeletingDestructor", [](void *p, uint32_t flags) -> void * {
                              return cRZNullStreamAdapters::DeletingDestructorI(static_cast<cRZNullIStream *>(p), nullptr, flags);
                          });
}

DIFF_TEST(cRZNullIStream_Skip, 0x1b672b)
{
    RunFailingRead(ctx, 0x1b672b, false, 207, "cRZNullIStream::Skip");
}

DIFF_TEST(cRZNullIStream_GetVoid, 0x1b5f33)
{
    RunFailingRead(ctx, 0x1b5f33, true, 208, "cRZNullIStream::GetVoid");
}
