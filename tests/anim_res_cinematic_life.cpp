// Differential tests for cCinematicScene's life cycle (lane 261120d, row AN-5d): the constructor (0xa1cf90), the
// destructor (0xa1d260), the deleting destructor (0xa1d330), the factory (0xa1d4a0), QueryInterface (0xa1d5e0) and the
// type record (0xa1de00). Fixture: tests/anim_res_cinematic_fx.h. Objects other than the constructor's own are built by
// the image's constructor on both sides, then given actors (texts short and long, the list empty, filled or at
// capacity), a name and the two words.
#include "anim_res_cinematic_fx.h"

namespace {

using namespace cnfx;

void Mark(difftest::Context &ctx, int side) { ctx.Mark(side ? "ours" : "original"); }

} // namespace

// ---- 0xa1cf90: the constructor ----
DIFF_TEST(CinematicScene_Construct, 0xa1cf90)
{
    using Fn = void *(__fastcall *)(void *, void *, uint32_t);
    const Fn fns[2] = {ctx.Original<Fn>(kCineCtor), OurCtor()};
    cnfx::Scope scope;
    static const char *const names[] = {"most derived", "most derived, low byte 0", "base part", "virtual bases moved"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed);
        const unsigned how = rng() % 4;
        const uint32_t mostDerived = how == 0 ? 1 : how == 1 ? (rng() | 1) << (rng() % 2 ? 8 : 0) : 0;
        const int32_t shift = how == 3 ? 4 * int32_t(1 + rng() % 2) : 0;
        const unsigned layout = rng();
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            Mark(ctx, side);
            StartCinematic();
            std::mt19937 fill(layout);
            for (uint32_t off = 0; off < sizeof(gObj); off += 4) Put(gObj + off, Drawn(fill() | 1)); // odd: cnfx::Lay
            if (!mostDerived) { // a derived class's constructor set the vbptrs
                gVbt[0][0] = -0x1c, gVbt[0][1] = 0x48 + shift, gVbt[0][2] = 0x50 + shift;
                gVbt[1][0] = 0, gVbt[1][1] = -0xc;
                PutP(gObj + 0x1c, gVbt[0]), PutP(gObj + 0x70, gVbt[1]);
            }
            Blob &b = out[side];
            void *r = nullptr;
            Ended(b, [&] { r = fns[side](gObj, nullptr, mostDerived); });
            b.push_back(Rec(P(r)));
            cnfx::DumpObject(b, gObj, false, sizeof(gObj));
            b.push_back(Word(gObj + 0x50)), b.push_back(Word(gObj + 0x54)), b.push_back(Word(gObj + 0x58));
            Events(b);
            EndSide(b);
        }
        paths.Hit(how == 0 ? 0 : how == 1 ? (mostDerived & 0xff ? 0 : 1) : how == 2 ? 2 : 3);
        if (!svcfx::Same(ctx, out[0], out[1], "construct", seed)) return;
    }
    paths.Check(ctx, "construct");
}

// ---- 0xa1d260: the destructor ----
DIFF_TEST(CinematicScene_Destruct, 0xa1d260)
{
    using Fn = void(__fastcall *)(void *, void *);
    const Fn fns[2] = {ctx.Original<Fn>(kCineDtor), reinterpret_cast<Fn>(&CA::Destruct)};
    const CtorFn imageCtor = ctx.Original<CtorFn>(kCineCtor);
    cnfx::Scope scope;
    LearnBaseVTables(ctx);
    LearnReleaseVTables(ctx);
    static const char *const names[] = {"no list block", "empty list, a block", "actors", "at capacity", "long texts",
                                        "long name", "derived vtables left", "segment", "probe at the release"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1200; ++seed) {
        std::mt19937 rng(seed);
        const Laid s = DrawLaid(rng);
        const unsigned layout = rng();
        const bool derivedLeft = rng() % 3 == 0;
        const bool probe = rng() % 3 == 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            Mark(ctx, side);
            StartCinematic();
            std::mt19937 fill(layout);
            Lay(imageCtor, gObj, s, fill);
            if (derivedLeft) // a derived class's destructor left its own vtables and vtordisps: these are put back
                for (uint32_t off : {0x0u, 0x60u, 0x64u, 0x68u, 0x6cu}) Put(gObj + off, Drawn(fill() | 1));
            if (probe) gProbe[0] = gObj, gProbe[1] = gObj + 0x6c; // the vtable words at the segment's release
            Blob &b = out[side];
            Ended(b, [&] { fns[side](gObj, nullptr); });
            gProbe[0] = gProbe[1] = nullptr;
            CodeBaseVTables(gObj, side);
            if (probe) CodeBaseVTableEvents(side);
            cnfx::DumpObject(b, gObj, false, sizeof(gObj));
            DumpCounts(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(!s.room ? 0 : !s.count ? 1 : 2);
        if (s.room && s.room == s.count) paths.Hit(3);
        if (HasLong(s)) paths.Hit(4);
        if (std::strlen(kTexts[s.name]) > 15) paths.Hit(5);
        if (derivedLeft) paths.Hit(6);
        if (s.segment) paths.Hit(7);
        if (s.segment && probe) paths.Hit(8);
        if (!svcfx::Same(ctx, out[0], out[1], "destruct", seed)) return;
    }
    paths.Check(ctx, "destruct");
}

// ---- 0xa1d330: the deleting destructor ----
DIFF_TEST(CinematicScene_DeletingDestructor, 0xa1d330)
{
    using Fn = void *(__fastcall *)(void *, void *, uint32_t);
    const Fn fns[2] = {ctx.Original<Fn>(kCineDeleting), reinterpret_cast<Fn>(&CA::DeletingDestructor)};
    const CtorFn imageCtor = ctx.Original<CtorFn>(kCineCtor);
    cnfx::Scope scope;
    LearnBaseVTables(ctx);
    static const char *const names[] = {"deleted", "kept", "upper flag bits", "actors"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 600; ++seed) {
        std::mt19937 rng(seed);
        const Laid s = DrawLaid(rng);
        const bool heap = rng() % 2;
        const uint32_t upper = rng() % 2 ? rng() & 0xfffffffeu : 0;
        const uint32_t flags = upper | (heap ? 1 : 0);
        const unsigned layout = rng();
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            Mark(ctx, side);
            StartCinematic();
            uint8_t *obj = gObj;
            if (heap) Building([&] { obj = static_cast<uint8_t *>(::operator new(0x80)); });
            std::mt19937 fill(layout);
            Lay(imageCtor, obj, s, fill);
            Blob &b = out[side];
            void *r = nullptr;
            Ended(b, [&] { r = fns[side](obj, nullptr, flags); });
            b.push_back(Rec(P(r)));
            if (!heap) {
                CodeBaseVTables(obj, side);
                cnfx::DumpObject(b, obj, false);
            }
            Events(b);
            EndSide(b);
        }
        paths.Hit(heap ? 0 : 1);
        if (upper) paths.Hit(2);
        if (s.count) paths.Hit(3);
        if (!svcfx::Same(ctx, out[0], out[1], "deleting destructor", seed)) return;
    }
    paths.Check(ctx, "deleting destructor");
}

// ---- 0xa1d4a0: the factory ----
DIFF_TEST(CinematicScene_Create, 0xa1d4a0)
{
    using Fn = void *(__cdecl *)();
    const Fn fns[2] = {ctx.Original<Fn>(kCineCreate), &Obj::Create};
    cnfx::Scope scope;
    static const char *const names[] = {"created", "allocation null", "allocation throws"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 240; ++seed) {
        std::mt19937 rng(seed);
        const unsigned how = rng() % 3;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            Mark(ctx, side);
            StartCinematic();
            Blob &b = out[side];
            void *r = nullptr;
            Ended(b, [&] {
                gNullAt = how == 1 ? 1 : 0;
                gFailAt = how == 2 ? 1 : 0;
                r = fns[side]();
            });
            b.push_back(Rec(P(r)));
            if (r) {
                uint8_t *const obj = static_cast<uint8_t *>(r) - Obj::kSecondaryOffset;
                cnfx::DumpObject(b, obj);
                Ended(b, [&] { ctx.Original<void *(__fastcall *)(void *, void *, uint32_t)>(kCineDeleting)(obj, nullptr, 1); });
            }
            Events(b);
            EndSide(b);
        }
        paths.Hit(how);
        if (!svcfx::Same(ctx, out[0], out[1], "create", seed)) return;
    }
    paths.Check(ctx, "create");
}

namespace {
// The virtual base's AddRef seen through a vtable copy: what *out holds when it runs, then the image's AddRef.
using AddRefFn = uint32_t(__fastcall *)(void *, void *);
AddRefFn gImageAddRef = nullptr;
uint32_t __fastcall LoggedAddRef(void *self, void *)
{
    Ev(0x7a1), Ev(Rec(P(self))), Ev(Rec(Word(gArea + 0x100)));
    return gImageAddRef(self, nullptr);
}
} // namespace

// ---- 0xa1d5e0: QueryInterface ----
DIFF_TEST(CinematicScene_QueryInterface, 0xa1d5e0)
{
    using Fn = uint32_t(__fastcall *)(void *, void *, uint32_t, void **);
    const Fn fns[2] = {ctx.Original<Fn>(kCineQuery), reinterpret_cast<Fn>(&CA::QueryInterface)};
    const CtorFn imageCtor = ctx.Original<CtorFn>(kCineCtor);
    cnfx::Scope scope;
    static const uint32_t kIids[] = {0x5b0aaa74, 0x2d51f03a, 0x2d51f03b, 0x9b4bbca3, 0xbb11a53e, 0x9b11bf70,
                                     1,          0x456b8f1d, 0,          0x499743df, 0x5b0aaa75, 0x2d51e03a};
    static const char *const names[] = {"no out", "serializable", "face", "sg resource", "persist", "unknown",
                                        "upper result bytes"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1200; ++seed) {
        std::mt19937 rng(seed);
        Laid s;
        const uint32_t iid = rng() % 8 ? kIids[rng() % std::size(kIids)] : rng();
        const bool noOut = rng() % 8 == 0;
        const uint32_t sentinel = Drawn(rng());
        const unsigned layout = rng();
        Blob out[2];
        uint32_t result = 0;
        for (int side = 0; side < 2; ++side) {
            Mark(ctx, side);
            StartCinematic();
            std::mt19937 fill(layout);
            Lay(imageCtor, gObj, s, fill);
            { // the virtual base's (+0x64) vtable copied, its AddRef logged
                void *const *const vt = static_cast<void *const *>(Ptr(Word(gObj + 0x64)));
                for (unsigned i = 0; i < 25; ++i) gVt[0][i] = vt[i];
                gImageAddRef = reinterpret_cast<AddRefFn>(vt[1]);
                gVt[0][1] = reinterpret_cast<void *>(&LoggedAddRef);
                PutP(gObj + 0x64, gVt[0]);
            }
            Put(gArea + 0x100, sentinel);
            void **const at = noOut ? nullptr : reinterpret_cast<void **>(gArea + 0x100);
            Blob &b = out[side];
            uint32_t r = 0;
            Ended(b, [&] { r = fns[side](gObj, nullptr, iid, at); });
            b.push_back(r & 0xff), b.push_back(Rec(Word(gArea + 0x100)));
            cnfx::DumpObject(b, gObj);
            Events(b);
            EndSide(b);
            if (!side) result = r;
        }
        if (noOut) paths.Hit(0);
        else if (iid == 0x5b0aaa74) paths.Hit(1);
        else if (iid == 0x2d51f03a) paths.Hit(2);
        else if (iid == 0x9b4bbca3 || iid == 0xbb11a53e || iid == 0x9b11bf70) paths.Hit(3);
        else if (iid == 1 || iid == 0x456b8f1d) paths.Hit(4);
        else paths.Hit(5);
        if (result >> 8) paths.Hit(6);
        if (!svcfx::Same(ctx, out[0], out[1], "query interface", seed)) return;
    }
    paths.Check(ctx, "query interface");
}

// ---- 0xa1de00: the type record (this = object + 0x64) ----
DIFF_TEST(CinematicScene_GetTypeInfo, 0xa1de00)
{
    using Fn = void *(__fastcall *)(void *, void *, void *);
    const Fn fns[2] = {ctx.Original<Fn>(kCineTypeInfo),
                       reinterpret_cast<Fn>(&CA::GetTypeInfo)};
    const CtorFn imageCtor = ctx.Original<CtorFn>(kCineCtor);
    cnfx::Scope scope;
    static const char *const names[] = {"named", "name allocation null", "name allocation throws"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 300; ++seed) {
        std::mt19937 rng(seed);
        const Laid s = DrawLaid(rng, 2);
        const unsigned how = rng() % 3;
        const uint32_t sentinel = Drawn(rng());
        const unsigned layout = rng();
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            Mark(ctx, side);
            StartCinematic();
            std::mt19937 fill(layout);
            Lay(imageCtor, gObj, s, fill);
            for (uint32_t off = 0xfc; off < 0x110; off += 4) Put(gArea + off, sentinel);
            Blob &b = out[side];
            void *r = nullptr;
            Ended(b, [&] {
                gNullAt = how == 1 ? 1 : 0;
                gFailAt = how == 2 ? 1 : 0;
                r = fns[side](gObj + Obj::kSecondaryOffset, nullptr, gArea + 0x100);
            });
            b.push_back(Rec(P(r)));
            // the record: its name (a pointer) and two data words, between laid sentinels
            for (uint32_t off = 0xfc; off < 0x110; off += 4)
                b.push_back(off == 0x100 ? Rec(Word(gArea + off)) : Word(gArea + off));
            void *const name = Ptr(Word(gArea + 0x100));
            if (r && name) {
                DumpString(b, static_cast<const uint8_t *>(name));
                Ended(b, [&] {
                    Ev(Slot(name, 1));
                    Ev(Slot(name, 2));
                    Ev(Slot(name, 2));
                });
            }
            cnfx::DumpObject(b, gObj);
            Events(b);
            EndSide(b);
        }
        paths.Hit(how);
        if (!svcfx::Same(ctx, out[0], out[1], "type info", seed)) return;
    }
    paths.Check(ctx, "type info");
}
