// Differential tests for cGZPersistDBSerialRecord's base constructor (0x99b7c0) and deleting destructor (0x1da060).
// They are not byte matches (the stream bases' constructors and destructors are our bodies, so the call targets
// differ); the match is shown by test instead. Ours run through the constructor's C name and the hook row's adapter.
//
// Original and ours run on identical junk-filled storage with canaries around the object. A fake child (the +4
// record's segment) logs AddRef and Release; a fake owner of the +0x20 output stream logs its Release together with
// whether that stream carries the base cRZOStream table of its side at that moment (tests/vt_pairs.h). The object
// bytes, the return value and the event logs must match. The deleting destructor runs in place (flags without bit 0)
// or on a heap block with any flags, where the free is recorded (difftest::FreeRecorder) and the bytes not compared.
#include "difftest.h"
#include "free_recorder.h"
#include "gz/cGZPersistDBSerialRecord.h"
#include "rz/cRZOStream.h"
#include "vt_pairs.h"

#include <cstring>
#include <random>
#include <vector>

namespace {

constexpr size_t kSize = sizeof(cGZPersistDBSerialRecord);
constexpr size_t kPad = 16;
constexpr uint32_t kChildAt = 0x1c;       // the +4 record's child
constexpr uint32_t kOStreamOwnerAt = 0x2c; // the +0x20 output stream's owner

enum Event : uint32_t { kChildAddRef = 1, kChildRelease = 2, kOwnerRelease = 3 };

std::vector<uint32_t> gEv;
const uint8_t *gObject = nullptr;
vtpair::Side gSide = vtpair::Side::Original;
uint32_t gRes = 0;

uint32_t __fastcall ChildAddRef(void *, void *)
{
    gEv.push_back(kChildAddRef);
    return gRes;
}
uint32_t __fastcall ChildRelease(void *, void *)
{
    gEv.push_back(kChildRelease);
    return gRes;
}
uint32_t __fastcall OwnerRelease(void *, void *)
{
    const void *vt;
    std::memcpy(&vt, gObject + 0x20, sizeof(vt));
    gEv.push_back(kOwnerRelease | (vtpair::IsTableOf(vt, gSide, cRZOStream::kVTable) ? 0x10u : 0u));
    return gRes;
}

void *gChildVt[3] = {nullptr, reinterpret_cast<void *>(&ChildAddRef), reinterpret_cast<void *>(&ChildRelease)};
void *gOwnerVt[3] = {nullptr, nullptr, reinterpret_cast<void *>(&OwnerRelease)};
struct Fake { void *vtable; };
Fake gChild{gChildVt};
Fake gOwner{gOwnerVt};

struct Slot {
    uint8_t bytes[kSize + 2 * kPad];
    void Fill(std::mt19937 &rng)
    {
        for (uint8_t &b : bytes) b = static_cast<uint8_t>(rng());
    }
    uint8_t *Object() { return bytes + kPad; }
    void Put(uint32_t offset, const void *word) { std::memcpy(Object() + offset, &word, sizeof(word)); }
};

struct Outcome {
    uint32_t ret = 0;
    std::vector<uint32_t> events;
};

template <typename Call> Outcome Observe(const uint8_t *object, vtpair::Side side, Call call)
{
    gSide = side;
    gObject = object;
    gEv.clear();
    Outcome o;
    o.ret = call();
    o.events = gEv;
    return o;
}

void Compare(difftest::Context &ctx, const char *what, int i, const Outcome &want, const Outcome &got)
{
    ++ctx.cases;
    if (want.ret != got.ret) ctx.Fail("%s case %d: return original %u, ours %u", what, i, want.ret, got.ret);
    if (want.events != got.events)
        ctx.Fail("%s case %d: events differ (original %zu, ours %zu)", what, i, want.events.size(), got.events.size());
}

using ConstructFn = void *(__thiscall *)(void *, const void *, void *, uint32_t);
using DeletingFn = void *(__thiscall *)(void *, uint32_t);

uint32_t RandomFlag(std::mt19937 &rng)
{
    switch (rng() % 4) {
    case 0: return 0;
    case 1: return 1;
    case 2: return 0x100u | (rng() & 1);
    default: return rng();
    }
}

} // namespace

DIFF_TEST(cGZPersistDBSerialRecord_Construct, 0x99b7c0)
{
    auto orig = ctx.Original<ConstructFn>(0x99b7c0);
    std::mt19937 rng(0x99b7c0);
    for (int i = 0; i < 3000; ++i) {
        Slot a;
        a.Fill(rng);
        Slot b = a;
        uint8_t key[16];
        for (uint8_t &k : key) k = static_cast<uint8_t>(rng());
        void *child = rng() % 3 ? &gChild : nullptr;
        const uint32_t flag = RandomFlag(rng);
        gRes = rng();
        const Outcome want = Observe(a.Object(), vtpair::Side::Original,
                                     [&] { return uint32_t(orig(a.Object(), key, child, flag) == a.Object()); });
        const Outcome got = Observe(b.Object(), vtpair::Side::Ours, [&] {
            auto ours = reinterpret_cast<ConstructFn>(const_cast<uint8_t *>(&cGZPersistDBSerialRecord_Constructor));
            return uint32_t(ours(b.Object(), key, child, flag) == b.Object());
        });
        Compare(ctx, "Construct", i, want, got);
        if (!vtpair::SameBytes(a.bytes, b.bytes, sizeof(a.bytes))) ctx.Fail("Construct case %d: memory differs", i);
        if (want.ret != 1) ctx.Fail("Construct case %d: the original did not return this", i);
        if (child && want.events != std::vector<uint32_t>{kChildAddRef})
            ctx.Fail("Construct case %d: the original did not AddRef the child once", i);
    }
}

DIFF_TEST(cGZPersistDBSerialRecord_DeletingDestructor, 0x1da060)
{
    auto construct = ctx.Original<ConstructFn>(0x99b7c0);
    auto orig = ctx.Original<DeletingFn>(0x1da060);
    std::mt19937 rng(0x1da060);
    for (int i = 0; i < 3000; ++i) {
        // A record the original constructor built over junk, then a child and an output-stream owner or not.
        Slot s;
        s.Fill(rng);
        uint8_t key[16];
        for (uint8_t &k : key) k = static_cast<uint8_t>(rng());
        construct(s.Object(), key, nullptr, RandomFlag(rng));
        s.Put(kChildAt, rng() % 3 ? &gChild : nullptr);
        s.Put(kOStreamOwnerAt, rng() % 3 ? &gOwner : nullptr);
        gRes = rng();
        const bool heap = rng() % 2;
        const uint32_t flags = heap ? rng() : rng() & ~1u;
        if (!heap) {
            Slot a = s, b = s;
            const Outcome want = Observe(a.Object(), vtpair::Side::Original,
                                         [&] { return uint32_t(orig(a.Object(), flags) == a.Object()); });
            const Outcome got = Observe(b.Object(), vtpair::Side::Ours, [&] {
                auto *r = reinterpret_cast<cGZPersistDBSerialRecord *>(b.Object());
                return uint32_t(cGZPersistDBSerialRecordAdapters::DeletingDestructor(r, nullptr, flags) == r);
            });
            Compare(ctx, "DeletingDestructor (in place)", i, want, got);
            if (!vtpair::SameBytes(a.bytes, b.bytes, sizeof(a.bytes)))
                ctx.Fail("DeletingDestructor case %d: memory differs", i);
            continue;
        }
        // On the heap: the call may free the block, so only the result, the events and the free are compared.
        bool freed[2];
        Outcome o[2];
        for (int side = 0; side < 2; ++side) {
            auto *block = static_cast<uint8_t *>(::operator new(kSize));
            std::memcpy(block, s.Object(), kSize);
            difftest::FreeRecorder frees;
            o[side] = Observe(block, side ? vtpair::Side::Ours : vtpair::Side::Original, [&] {
                if (!side) return uint32_t(orig(block, flags) == block);
                auto *r = reinterpret_cast<cGZPersistDBSerialRecord *>(block);
                return uint32_t(cGZPersistDBSerialRecordAdapters::DeletingDestructor(r, nullptr, flags) == r);
            });
            frees.Stop();
            freed[side] = frees.Freed(block);
            if (!freed[side]) ::operator delete(block);
        }
        Compare(ctx, "DeletingDestructor (heap)", i, o[0], o[1]);
        if (freed[0] != freed[1]) ctx.Fail("DeletingDestructor case %d (flags 0x%x): freed original %d, ours %d", i, flags, freed[0], freed[1]);
        if (freed[0] != bool(flags & 1)) ctx.Fail("DeletingDestructor case %d: the original's free does not follow bit 0", i);
    }
}

// The deleting destructor reached through the three sub-object faces (+4 slot 19, +0x20 / +0x30 slot 21): the image's
// adjustor thunks (0x1da02b, 0x1da033, 0x1da03b: the face's offset taken off, then 0x1da060) against the same slot of
// our table for that face (the compiler's thunk to our destructor), on the face pointer of a record the original
// constructor built. In place (flags without bit 0) the object bytes are compared; on the heap, the free.
namespace {

void FaceDeletingDestructor(difftest::Context &ctx, uint32_t thunk, uint32_t face, uint32_t slot, const void *ourTable)
{
    auto construct = ctx.Original<ConstructFn>(0x99b7c0);
    auto orig = ctx.Original<DeletingFn>(thunk);
    auto ours = reinterpret_cast<DeletingFn>(static_cast<void *const *>(ourTable)[slot]);
    std::mt19937 rng(thunk);
    for (int i = 0; i < 1000; ++i) {
        Slot s;
        s.Fill(rng);
        uint8_t key[16];
        for (uint8_t &k : key) k = static_cast<uint8_t>(rng());
        construct(s.Object(), key, nullptr, RandomFlag(rng));
        s.Put(kChildAt, rng() % 3 ? &gChild : nullptr);
        s.Put(kOStreamOwnerAt, rng() % 3 ? &gOwner : nullptr);
        gRes = rng();
        const bool heap = rng() % 2;
        const uint32_t flags = heap ? rng() : rng() & ~1u;
        bool freed[2] = {false, false};
        Outcome o[2];
        Slot copies[2] = {s, s};
        for (int side = 0; side < 2; ++side) {
            uint8_t *object = heap ? static_cast<uint8_t *>(::operator new(kSize)) : copies[side].Object();
            if (heap) std::memcpy(object, s.Object(), kSize);
            difftest::FreeRecorder frees;
            o[side] = Observe(object, side ? vtpair::Side::Ours : vtpair::Side::Original, [&] {
                void *returned = (side ? ours : orig)(object + face, flags);
                return uint32_t(returned == object) | (uint32_t(returned == object + face) << 1);
            });
            frees.Stop();
            freed[side] = frees.Freed(object);
            if (heap && !freed[side]) ::operator delete(object);
        }
        Compare(ctx, "face deleting destructor", i, o[0], o[1]);
        if (freed[0] != freed[1]) ctx.Fail("case %d (flags 0x%x): freed original %d, ours %d", i, flags, freed[0], freed[1]);
        if (!heap && !vtpair::SameBytes(copies[0].bytes, copies[1].bytes, sizeof(copies[0].bytes)))
            ctx.Fail("case %d: memory differs", i);
    }
}

} // namespace

DIFF_TEST(cGZPersistDBSerialRecord_RecordFaceDeletingDestructor, 0x1da02b)
{
    FaceDeletingDestructor(ctx, 0x1da02b, 4, 19, cGZPersistDBSerialRecord::OwnRecordVTable());
}
DIFF_TEST(cGZPersistDBSerialRecord_OStreamFaceDeletingDestructor, 0x1da033)
{
    FaceDeletingDestructor(ctx, 0x1da033, 0x20, 21, cGZPersistDBSerialRecord::OwnOStreamVTable());
}
DIFF_TEST(cGZPersistDBSerialRecord_IStreamFaceDeletingDestructor, 0x1da03b)
{
    FaceDeletingDestructor(ctx, 0x1da03b, 0x30, 21, cGZPersistDBSerialRecord::OwnIStreamVTable());
}
