// Differential tests for cAnimResource's life cycle (lane 261120b, row AN-5b): the constructor (0xa0ee00), the
// destructor (0xa0efd0), the deleting destructor (0xa0f170, primary slot 12), the factory (0xa0f440), QueryInterface
// (0xa0f810, primary slot 0) and RemoveTarget (0xa0fb40, face slot 19). Fixture: tests/anim_res_edit_fx.h.
#include "anim_res_edit_fx.h"

namespace {

using namespace erfx;

void HitState(auto &paths, const State &s, size_t first)
{
    if (s.held == 1 && s.putBack) paths.Hit(first);
    if (s.held && !s.putBack) paths.Hit(first + 1);
    if (s.object38) paths.Hit(first + 2);
    if (s.targets > 1) paths.Hit(first + 3);
    if (s.vector && s.targets == 0) paths.Hit(first + 4);
    if (!s.vector) paths.Hit(first + 5);
    if (s.targets && s.room == 0) paths.Hit(first + 6);
    if (s.name.size() > 15 || s.events.size() > 15) paths.Hit(first + 7);
    if (s.targets >= kTargets) paths.Hit(first + 8);
}
// The +0x38 object's release in the destructor: what it sees of the object then (the vtable words, the held object, the
// vector's words, each string's vtable, size, capacity and first buffer word), so the release's place among the other
// steps shows.
uint32_t SeeAtRelease(Fake *self, unsigned, const uint32_t *)
{
    Ev(0x7e1e0000u);
    for (uint32_t off : {0x0u, 0xc0u, 0xc4u, 0xc8u, 0xccu, 0x30u, 0x34u, 0xb0u, 0xb4u, 0xb8u}) Ev(RecVt(Word(gRes + off)));
    for (uint32_t at : {0x3cu, 0x5cu}) {
        const uint32_t capacity = Word(gRes + at + 0x18);
        Ev(RecVt(Word(gRes + at))), Ev(Word(gRes + at + 0x14)), Ev(capacity);
        // in place: only the first byte (a destroyed long string leaves its old pointer's other bytes there)
        Ev(capacity > 15 ? Rec(Word(gRes + at + 4)) : gRes[at + 4]);
    }
    return uint32_t(--self->refs);
}

constexpr const char *kStateNames[] = {"held put back", "held",          "+0x38 object", "several targets",
                                       "no targets",    "no vector",     "at capacity",  "long string",
                                       "many targets"};

} // namespace

// ---- 0xa0ee00: the constructor ----
DIFF_TEST(AnimResource_Construct, 0xa0ee00)
{
    const CtorFn fns[2] = {ctx.Original<CtorFn>(kEdCtor), reinterpret_cast<CtorFn>(OurEdCtor())};
    arfx::Scope scope;
    static const char *const names[] = {"most derived", "most derived, low byte 0", "base part", "virtual bases moved"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed);
        const unsigned how = rng() % 4;
        const uint32_t mostDerived = how == 0 ? 1 : how == 1 ? (rng() | 1) << (rng() % 2 ? 8 : 0) : 0;
        const int32_t shift = how == 3 ? 4 * int32_t(1 + rng() % 8) : 0;
        const unsigned layout = rng();
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartRes();
            std::mt19937 fill(layout);
            for (uint32_t off = 0; off < sizeof(gRes); off += 4) Put(gRes + off, Drawn(fill()));
            if (!mostDerived) { // a derived class's constructor set the vbptrs
                gVbt[0][0] = -0x1c, gVbt[0][1] = 0xa8 + shift, gVbt[0][2] = 0xb0 + shift;
                gVbt[1][0] = 0, gVbt[1][1] = -0xc;
                PutP(gRes + 0x1c, gVbt[0]), PutP(gRes + 0xd0 + shift, gVbt[1]);
            }
            Blob &b = out[side];
            void *r = nullptr;
            Ended(b, [&] { r = fns[side](gRes, nullptr, mostDerived); });
            b.push_back(Rec(P(r)));
            Dump(b);
            for (uint32_t off = kSize; off < sizeof(gRes); off += 4) b.push_back(RecVt(Word(gRes + off)));
            Events(b);
            EndSide(b);
        }
        paths.Hit(how == 0 ? 0 : how == 1 ? (mostDerived & 0xff ? 0 : 1) : how == 2 ? 2 : 3);
        if (!svcfx::Same(ctx, out[0], out[1], "construct", seed)) return;
    }
    paths.Check(ctx, "construct");
}

// ---- 0xa0efd0: the destructor ----
DIFF_TEST(AnimResource_Destruct, 0xa0efd0)
{
    using Fn = void(__fastcall *)(void *, void *);
    const Fn fns[2] = {ctx.Original<Fn>(kEdDtor), reinterpret_cast<Fn>(&EA::Destruct)};
    const CtorFn imageCtor = ctx.Original<CtorFn>(kEdCtor);
    arfx::Scope scope;
    LearnBaseVTables(ctx);
    static const char *const names[] = {"held put back", "held",        "+0x38 object", "several targets",
                                        "no targets",    "no vector",   "at capacity",  "long string",
                                        "many targets",  "derived vtables left"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed);
        const State s = DrawState(rng);
        const bool derivedLeft = rng() % 3 == 0;
        const unsigned layout = rng();
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartRes();
            std::mt19937 fill(layout);
            Lay(imageCtor, s, fill);
            if (derivedLeft) // a derived class's destructor left its own vtables and vtordisps: these are put back
                for (uint32_t off : {0x0u, 0xc0u, 0xc4u, 0xc8u, 0xccu}) Put(gRes + off, Drawn(fill()));
            gProbe[0] = gRes, gProbe[1] = gRes + 0xb4; // the vtable word and the vector's end at each call
            gFakes[3].Set(2, "", 0, &SeeAtRelease);
            Blob &b = out[side];
            Ended(b, [&] { fns[side](gRes, nullptr); });
            gProbe[0] = gProbe[1] = nullptr;
            CodeBaseVTables(gRes, side);
            // the strings are destroyed: their words as they are left (records)
            b.push_back(0x0b1ec702u);
            for (uint32_t off = 0; off < kSize; off += 4) b.push_back(off >= 0x40 && off < 0x7c ? 0 : RecVt(Word(gRes + off)));
            for (const Fake &t : gT) b.push_back(uint32_t(t.refs));
            DumpCounts(b);
            EdEvents(b);
            EndSide(b);
        }
        HitState(paths, s, 0);
        if (derivedLeft) paths.Hit(9);
        if (!svcfx::Same(ctx, out[0], out[1], "destruct", seed)) return;
    }
    paths.Check(ctx, "destruct");
}

// ---- 0xa0f170: the deleting destructor (primary slot 12) ----
DIFF_TEST(AnimResource_DeletingDestructor, 0xa0f170)
{
    const void *const fns[2] = {ctx.Original<const void *>(kEdDeleting), Our(&EA::DeletingDestructor)};
    const CtorFn imageCtor = ctx.Original<CtorFn>(kEdCtor);
    arfx::Scope scope;
    LearnBaseVTables(ctx);
    static const char *const names[] = {"held put back", "held",       "+0x38 object", "several targets",
                                        "no targets",    "no vector",  "at capacity",  "long string",
                                        "many targets",  "deleted",    "kept",         "upper flag bits"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1000; ++seed) {
        std::mt19937 rng(seed);
        const State s = DrawState(rng);
        const bool heap = rng() % 2;
        const uint32_t upper = rng() % 2 ? rng() & 0xfffffffeu : 0;
        const uint32_t flags = upper | (heap ? 1 : 0);
        const unsigned layout = rng();
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartRes();
            std::mt19937 fill(layout);
            Lay(imageCtor, s, fill);
            uint8_t *obj = gRes;
            if (heap) {
                Building([&] { obj = static_cast<uint8_t *>(::operator new(kSize)); });
                std::memcpy(obj, gRes, kSize);
                gObjAt = obj - 8;
            }
            PrimaryTable();
            PutP(obj, gPrimVt);
            gPrimVt[12] = const_cast<void *>(fns[side]);
            gProbe[0] = obj;
            Blob &b = out[side];
            void *r = nullptr;
            Ended(b, [&] { r = Slot<void *>(obj, 12, flags); });
            gProbe[0] = nullptr;
            b.push_back(Rec(P(r)));
            if (!heap) {
                CodeBaseVTables(gRes, side);
                for (uint32_t off = 0; off < kSize; off += 4)
                    b.push_back(off >= 0x40 && off < 0x7c ? 0 : RecVt(Word(gRes + off)));
            }
            for (const Fake &t : gT) b.push_back(uint32_t(t.refs));
            DumpCounts(b);
            EdEvents(b);
            EndSide(b);
        }
        HitState(paths, s, 0);
        paths.Hit(heap ? 9 : 10);
        if (upper) paths.Hit(11);
        if (!svcfx::Same(ctx, out[0], out[1], "deleting destructor", seed)) return;
    }
    paths.Check(ctx, "deleting destructor");
}

// ---- 0xa0f440: the factory ----
DIFF_TEST(AnimResource_Create, 0xa0f440)
{
    using Fn = void *(__cdecl *)();
    const Fn fns[2] = {ctx.Original<Fn>(kEdCreate), &cAnimResource::Create};
    arfx::Scope scope;
    static const char *const names[] = {"created", "allocation null", "allocation throws"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 240; ++seed) {
        std::mt19937 rng(seed);
        const unsigned how = rng() % 3;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartRes();
            gSlack = 0x10;
            Blob &b = out[side];
            void *r = nullptr;
            Ended(b, [&] {
                gNullAt = how == 1 ? 1 : 0;
                gFailAt = how == 2 ? 1 : 0;
                r = fns[side]();
            });
            b.push_back(Rec(P(r)));
            if (r) {
                uint8_t *const obj = static_cast<uint8_t *>(r) - kSec;
                b.push_back(0x0b1ec703u);
                for (uint32_t off = 0; off < kSize; off += 4) {
                    if (off == 0x3c || off == 0x5c) {
                        DumpString(b, obj + off);
                        off += 0x1c;
                        continue;
                    }
                    b.push_back(RecVt(Word(obj + off)));
                }
                b.push_back(Word(obj + kSize)); // the slack after the block (zero)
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
// The secondary's AddRef seen through its vtable copy: what *out holds when it runs, then the image's AddRef.
using AddRefFn = uint32_t(__fastcall *)(void *, void *);
AddRefFn gImageAddRef = nullptr;
uint32_t __fastcall LoggedAddRef(void *self, void *)
{
    Ev(0x7a1), Ev(Rec(P(self))), Ev(Rec(Word(gArea + 0x100)));
    MayThrow();
    return gImageAddRef(self, nullptr);
}
} // namespace

// ---- 0xa0f810: QueryInterface (primary slot 0) ----
DIFF_TEST(AnimResource_QueryInterface, 0xa0f810)
{
    const void *const fns[2] = {ctx.Original<const void *>(kEdQuery), Our(&EA::QueryInterface)};
    const CtorFn imageCtor = ctx.Original<CtorFn>(kEdCtor);
    arfx::Scope scope;
    static const uint32_t kIids[] = {0x5b0aaa74, 0x7b007916, 0x7b007917, 0x9b4bbca3, 0xbb11a53e, 0x9b11bf70,
                                     1,          0x456b8f1d, 0,          0x7b007918, 0x5b0aaa75, 0x7b017916,
                                     0x5b0aaa74 | 0x100, 0xfb426c63, 0xa9de45ae};
    static const char *const names[] = {"no out", "serializable", "face", "sg resource", "persist",
                                        "unknown", "upper result bytes", "AddRef throws"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1400; ++seed) {
        std::mt19937 rng(seed);
        State s;
        s.refs = rng() % 4 ? rng() % 8 : rng();
        const uint32_t iid = rng() % 8 ? kIids[rng() % std::size(kIids)] : rng();
        const bool noOut = rng() % 8 == 0;
        const bool throws = rng() % 6 == 0;
        const uint32_t sentinel = Drawn(rng());
        const unsigned layout = rng();
        Blob out[2];
        uint32_t result = 0;
        int ended = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartRes();
            std::mt19937 fill(layout);
            Lay(imageCtor, s, fill);
            PrimaryTable();
            gPrimVt[0] = const_cast<void *>(fns[side]);
            SecondaryTable();
            gImageAddRef = reinterpret_cast<AddRefFn>(gSecVt[1]);
            gSecVt[1] = reinterpret_cast<void *>(&LoggedAddRef);
            gThrowAt = throws ? 1 : 0;
            Put(gArea + 0x100, sentinel);
            void **const at = noOut ? nullptr : reinterpret_cast<void **>(gArea + 0x100);
            Blob &b = out[side];
            uint32_t r = 0;
            ended = Ended(b, [&] { r = Slot(gRes, 0, iid, at); });
            b.push_back(r & 0xff), b.push_back(Rec(Word(gArea + 0x100)));
            Dump(b);
            Events(b);
            EndSide(b);
            if (!side) result = r;
        }
        if (noOut) paths.Hit(0);
        else if (ended == 1) paths.Hit(7);
        else if (iid == 0x5b0aaa74) paths.Hit(1);
        else if (iid == 0x7b007916) paths.Hit(2);
        else if (iid == 0x9b4bbca3 || iid == 0xbb11a53e || iid == 0x9b11bf70) paths.Hit(3);
        else if (iid == 1 || iid == 0x456b8f1d) paths.Hit(4);
        else paths.Hit(5);
        if (result >> 8) paths.Hit(6);
        if (!svcfx::Same(ctx, out[0], out[1], "query interface", seed)) return;
    }
    paths.Check(ctx, "query interface");
}

namespace {
// RemoveTarget's case change: after the target's owner call, the vector's end pulled in by one (when that leaves the
// erased slot inside it).
bool gPullEnd = false;
uint32_t gPullIndex = 0; // the erased index: the end is pulled in only past it
void PullEnd()
{
    if (!gPullEnd) return;
    gPullEnd = false;
    Ev(evMutate);
    const uint32_t first = Word(gRes + 0xb0), last = Word(gRes + 0xb4);
    if ((last - first) / 4 >= gPullIndex + 2) Put(gRes + 0xb4, last - 4);
}

// GetTarget (slot 20) and GetTargetConst (slot 21): each logs its own slot number and the index, and answers the
// vector's element as the image's do, so which one a body asks shows. Neither throws (the image's do not).
template <unsigned N> void *__fastcall GetTargetAt(void *face, void *, uint32_t i)
{
    Ev(0x7200u + N), Ev(Rec(P(face))), Ev(i);
    return Ptr(Word(static_cast<const uint8_t *>(Ptr(Word(gRes + 0xb0))) + 4 * i));
}
} // namespace

// ---- 0xa0fb40: RemoveTarget (face slot 19) ----
DIFF_TEST(AnimResource_RemoveTarget, 0xa0fb40)
{
    const void *const fns[2] = {ctx.Original<const void *>(kEdRemove), Our(&EA::RemoveTarget)};
    const CtorFn imageCtor = ctx.Original<CtorFn>(kEdCtor);
    arfx::Scope scope;
    static const char *const names[] = {"first", "last", "middle", "single", "at capacity", "owner call throws",
                                        "end pulled in", "many targets"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed);
        State s = DrawState(rng);
        s.vector = true;
        if (s.targets == 0) s.targets = 1 + rng() % 6;
        const uint32_t index = rng() % 3 == 0 ? 0 : rng() % 2 ? s.targets - 1 : rng() % s.targets;
        const bool throws = rng() % 6 == 0;
        const bool pull = !throws && rng() % 5 == 0;
        const unsigned layout = rng();
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartRes();
            std::mt19937 fill(layout);
            Lay(imageCtor, s, fill);
            FaceTable();
            gFaceVt[19] = const_cast<void *>(fns[side]);
            gFaceVt[20] = reinterpret_cast<void *>(&GetTargetAt<20>);
            gFaceVt[21] = reinterpret_cast<void *>(&GetTargetAt<21>);
            gThrowAt = throws ? 1 : 0;
            gPullEnd = pull, gPullIndex = index, gMutate = &PullEnd;
            gProbe[0] = gRes + 0xb4;
            Blob &b = out[side];
            Ended(b, [&] { Slot<uint32_t>(gRes + kFace, 19, index); });
            gProbe[0] = nullptr, gMutate = nullptr;
            Dump(b);
            Events(b);
            EndSide(b);
        }
        if (throws) paths.Hit(5);
        else {
            if (s.targets == 1) paths.Hit(3);
            else if (index == 0) paths.Hit(0);
            else if (index == s.targets - 1) paths.Hit(1);
            else paths.Hit(2);
            if (s.room == 0) paths.Hit(4);
            if (pull && s.targets >= index + 2) paths.Hit(6);
            if (s.targets >= kTargets) paths.Hit(7);
        }
        if (!svcfx::Same(ctx, out[0], out[1], "remove target", seed)) return;
    }
    paths.Check(ctx, "remove target");
}
