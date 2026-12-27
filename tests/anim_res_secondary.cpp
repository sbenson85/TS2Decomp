// Differential tests for cAnimResourceConst's virtual-base (secondary, object + 0x58) thunks that are not the
// cSGResource bodies' (those are rows of tests/vtordisp_thunks.cpp): slot 0 QueryInterface 0xa1659d, slot 1 AddRef
// 0xa10d50, slot 2 Release 0xa170ba, and the record texts of slots 18 / 19 (0xa164c6 / 0xa164aa). Lane 261120b (row
// AN-5b). Fixture: tests/anim_res_fixture.h.
//   The object is built on the heap by the image's constructor (a block with room after it), given a reference count, a
//   held object and a segment; the thunk is entered at object + 0x58 + d, where the vtordisp word d (at this - 4) is 0
//   (the object's own word) or puts this past the object's end. Release to zero deletes the object (the image's deleting
//   destructor through the primary vtable on both sides).
#include "anim_res_fixture.h"

namespace {

using namespace arfx;
using Obj = cAnimResourceConst;
using Sec = RA;
using CtorFn = void *(__fastcall *)(void *, void *, uint32_t);

constexpr uint32_t kRoom = 0x400;

// The virtual base's AddRef seen through a vtable copy: what *out holds when it runs, then the image's AddRef.
using AddRefFn = uint32_t(__fastcall *)(void *, void *);
AddRefFn gImageAddRef = nullptr;
uint32_t __fastcall LoggedAddRef(void *self, void *)
{
    Ev(0x7a1), Ev(Rec(P(self))), Ev(Rec(Word(gArea + 0x100)));
    return gImageAddRef(self, nullptr);
}

// The primary vtable (gVt[1], a copy) with logging slots 1 (AddRef) and 2 (Release) that then run the image's: the
// thunks call cGZPersistResource's bodies directly, so a virtual call through the primary shows.
AddRefFn gImagePrimary[3] = {};
template <unsigned N> uint32_t __fastcall LoggedPrimary(void *self, void *)
{
    Ev(0x7a10u + N), Ev(Rec(P(self)));
    return gImagePrimary[N](self, nullptr);
}

struct Laid {
    uint8_t *obj = nullptr;
    uint8_t *self = nullptr; // the thunk's this
};

Laid Lay(difftest::Context &ctx, std::mt19937 &fill, uint32_t refs, uint32_t disp, unsigned held, bool segment)
{
    Laid l;
    Building([&] { l.obj = static_cast<uint8_t *>(::operator new(kRoom)); });
    for (uint32_t off = 0; off < kRoom; off += 4) Put(l.obj + off, Drawn(fill()));
    ctx.Original<CtorFn>(kCtor)(l.obj, nullptr, 1);
    Put(l.obj + 4, refs);
    if (held) PutP(l.obj + 0x38, gCounted[held == 1 ? 4 : 3]);
    gObjAt = l.obj;
    if (segment) PutP(l.obj + 0x24, &gFakes[2]);
    void *const *const vt = static_cast<void *const *>(Ptr(Word(l.obj + 0x58)));
    for (unsigned i = 0; i < 24; ++i) gVt[0][i] = vt[i];
    gImageAddRef = reinterpret_cast<AddRefFn>(vt[1]);
    gVt[0][1] = reinterpret_cast<void *>(&LoggedAddRef);
    PutP(l.obj + 0x58, gVt[0]);
    void *const *const primary = static_cast<void *const *>(Ptr(Word(l.obj)));
    for (unsigned i = 0; i < 16; ++i) gVt[1][i] = primary[i];
    gImagePrimary[1] = reinterpret_cast<AddRefFn>(primary[1]), gImagePrimary[2] = reinterpret_cast<AddRefFn>(primary[2]);
    gVt[1][1] = reinterpret_cast<void *>(&LoggedPrimary<1>);
    gVt[1][2] = reinterpret_cast<void *>(&LoggedPrimary<2>);
    PutP(l.obj, gVt[1]);
    l.self = l.obj + 0x58 + disp;
    if (disp) Put(l.self - 4, disp);
    return l;
}

void DumpLaid(Blob &b, const Laid &l)
{
    const bool deleted = gDeletes->Deleted(l.obj);
    b.push_back(deleted);
    if (!deleted) DumpObject(b, l.obj);
    DumpCounts(b);
}

uint32_t DrawDisp(std::mt19937 &rng) { return rng() % 2 ? 0 : 0x60 + 4 * (rng() % 0x80); }
uint32_t DrawRefs(std::mt19937 &rng)
{
    switch (rng() % 7) {
    case 0: return 1;
    case 6: return 0xffffffffu;
    case 1: return 0;
    case 2: return 0x80000000u + rng() % 2;
    case 3: return rng();
    default: return 2 + rng() % 6;
    }
}

DIFF_TEST(AnimResourceConst_SecondaryQueryInterface, 0xa1659d)
{
    using Fn = uint32_t(__fastcall *)(void *, void *, uint32_t, void **);
    const Fn fns[2] = {ctx.Original<Fn>(0xa1659d), reinterpret_cast<Fn>(anfx::Addr(&Sec::QueryInterfaceThunk))};
    arfx::Scope scope;
    static const uint32_t kIids[] = {0x5b0aaa74, 0x7b007916, 0x7b007917, 0x9b4bbca3, 0xbb11a53e, 0x9b11bf70,
                                     1,          0x456b8f1d, 0,          0x7b007918, 0x5b0aaa75, 0x7b017916};
    static const char *const names[] = {"no out", "known iid", "unknown iid", "vtordisp moved", "upper result bytes"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1200; ++seed) {
        std::mt19937 rng(seed * 17 + 0x9d);
        const uint32_t refs = DrawRefs(rng), disp = DrawDisp(rng);
        const unsigned held = rng() % 3;
        const bool segment = rng() % 3 == 0;
        const uint32_t iid = rng() % 8 ? kIids[rng() % std::size(kIids)] : rng();
        const bool noOut = rng() % 8 == 0;
        const uint32_t sentinel = Drawn(rng());
        const unsigned layout = rng();
        Blob out[2];
        uint32_t result = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            Start(), SetServices();
            std::mt19937 fill(layout);
            const Laid l = Lay(ctx, fill, refs, disp, held, segment);
            Put(gArea + 0x100, sentinel);
            void **const at = noOut ? nullptr : reinterpret_cast<void **>(gArea + 0x100);
            Blob &b = out[side];
            uint32_t r = 0;
            Ended(b, [&] { r = fns[side](l.self, nullptr, iid, at); });
            b.push_back(r & 0xff), b.push_back(Rec(Word(gArea + 0x100)));
            DumpLaid(b, l);
            Events(b);
            EndSide(b);
            if (!side) result = r;
        }
        if (noOut) paths.Hit(0);
        else paths.Hit(result & 0xff ? 1 : 2);
        if (disp) paths.Hit(3);
        if (result >> 8) paths.Hit(4);
        if (!svcfx::Same(ctx, out[0], out[1], "secondary query interface", seed)) return;
    }
    paths.Check(ctx, "secondary query interface");
}

void RunCount(difftest::Context &ctx, const char *what, uint32_t rva, const void *ours, bool release)
{
    using Fn = uint32_t(__fastcall *)(void *, void *);
    const Fn fns[2] = {ctx.Original<Fn>(rva), reinterpret_cast<Fn>(ours)};
    arfx::Scope scope;
    static const char *const names[] = {"to zero", "from zero", "sign bit", "other count", "vtordisp moved", "held",
                                        "segment"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 900; ++seed) {
        std::mt19937 rng(seed * 13 + rva);
        const uint32_t refs = DrawRefs(rng), disp = DrawDisp(rng);
        const unsigned held = rng() % 3;
        const bool segment = rng() % 3 == 0;
        const unsigned layout = rng();
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            Start(), SetServices();
            std::mt19937 fill(layout);
            const Laid l = Lay(ctx, fill, refs, disp, held, segment);
            Blob &b = out[side];
            uint32_t r = 0x5e5e5e5e;
            Ended(b, [&] { r = fns[side](l.self, nullptr); });
            b.push_back(r);
            DumpLaid(b, l);
            Events(b);
            EndSide(b);
        }
        if (release ? refs == 1 : refs == 0xffffffffu) paths.Hit(0);
        else if (refs == 0) paths.Hit(1);
        else if (refs >> 31) paths.Hit(2);
        else paths.Hit(3);
        if (disp) paths.Hit(4);
        if (held) paths.Hit(5);
        if (segment) paths.Hit(6);
        if (!svcfx::Same(ctx, out[0], out[1], what, seed)) return;
    }
    paths.Check(ctx, what);
}

DIFF_TEST(AnimResourceConst_SecondaryAddRef, 0xa10d50)
{
    RunCount(ctx, "secondary add ref", 0xa10d50, anfx::Addr(&Sec::AddRefThunk), false);
}
DIFF_TEST(AnimResourceConst_SecondaryRelease, 0xa170ba)
{
    RunCount(ctx, "secondary release", 0xa170ba, anfx::Addr(&Sec::ReleaseThunk), true);
}

// Slots 18 / 19: the texts (compared as text: the image's are in its data, ours in our image), whatever the receiver.
DIFF_TEST(AnimResourceConst_SecondaryRecords, 0xa164c6)
{
    using Fn = const char *(__fastcall *)(void *, void *);
    struct Row {
        uint32_t rva;
        const void *ours;
    };
    const Row rows[] = {{0xa164c6, anfx::Addr(&Sec::Record18)}, {0xa164aa, anfx::Addr(&Sec::Record19)}};
    for (const Row &row : rows) {
        const Fn fns[2] = {ctx.Original<Fn>(row.rva), reinterpret_cast<Fn>(row.ours)};
        for (uint32_t seed = 0; seed < 64; ++seed) {
            std::mt19937 rng(seed);
            alignas(4) uint8_t frame[0x80];
            for (uint32_t off = 0; off < sizeof(frame); off += 4) Put(frame + off, rng());
            Put(frame + 0x3c, rng() % 2 ? 0 : 4 * (rng() % 8)); // the vtordisp word
            const char *texts[2];
            for (int side = 0; side < 2; ++side) texts[side] = fns[side](frame + 0x40, nullptr);
            ++ctx.cases;
            if (std::strcmp(texts[0], texts[1]) != 0)
                ctx.Fail("records %#x seed %u: \"%s\" vs \"%s\"", row.rva, seed, texts[0], texts[1]);
        }
    }
}

} // namespace
