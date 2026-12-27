// Differential tests for nGZSceneDBAnim::cActiveAnimEvent's cIActiveAnim face (lane 261121f, row AN-6c): slot 0
// Advance 0xa09440, slot 1 Shift 0xa0a6f0 and slot 10 Update 0xa0a5f0, each through the face's vtable copy (the image's
// vtordisp thunks, our adjusters). Fixture: tests/anim_active_event_fx.h. Advance's callees on the object (primary
// slots 9 and 10) are logging stubs on both sides.
#include "anim_active_event_fx.h"

namespace {

using namespace aefx;

// The owner's QueryInterface (its slot 0, or its unknown's): word 0 bit 0 stores word 1 into *ppv; the answer is ret
// (its low byte the bool, the rest garbage).
uint32_t OwnerQuery(XFake *self, unsigned slot, const uint32_t *a)
{
    if (self->word[0] & 1) Put(static_cast<uint8_t *>(Ptr(a[1])), self->word[1]);
    return self->ret[slot];
}

// The owner side for Advance and Update: the real face (layout 3: xRealFace's slot 12, else +0x10) leads to xOwner or
// to nothing; the owner's unknown itself or xOwnerUnk; the request's unknown itself or xReqUnk.
struct OwnerDraw {
    unsigned layout;
    bool owner, ownerUnk, reqUnk;
    uint32_t busy;  // slot 29 (al)
    uint32_t found; // the QueryInterface's answer (al)
    unsigned store; // 0 nothing, 1 the request, 2 null
    bool countsThrow;
    uint32_t throwAt;
    int32_t time;
    uint64_t now;     // slot 62
    uint32_t value;   // slot 47
    Poke pokes[2];
    unsigned pokeCount;
};
OwnerDraw DrawOwner(std::mt19937 &rng, bool update)
{
    OwnerDraw d{};
    d.layout = rng() % 4;
    d.owner = update || rng() % 6 != 0;
    // (always apart: the owner's primary slot 2 takes an argument, its unknown's is Release)
    (void)(rng() % 3);
    d.ownerUnk = true;
    d.reqUnk = rng() % 3 == 0;
    d.busy = (rng() % 4 == 0 ? 1 + rng() % 255 : 0) | (rng() % 2 ? rng() << 8 : 0);
    d.found = (rng() % 3 ? 1 : 0) | (rng() % 2 ? rng() << 8 : 0);
    d.store = rng() % 4 == 0 ? (rng() % 2 ? 0 : 2) : 1;
    d.countsThrow = rng() % 4 == 0;
    d.throwAt = rng() % 3 == 0 ? 1 + rng() % 10 : 0;
    d.time = rng() % 4 == 0 ? int32_t(rng()) : rng() % 4 == 0 ? kNoStart : int32_t(rng() % 4000);
    d.now = DrawDouble(rng);
    d.value = rng() % 3 == 0 ? rng() : rng() % 3;
    d.pokeCount = rng() % 4 == 0 ? 1 + rng() % 2 : 0;
    for (unsigned i = 0; i < d.pokeCount; ++i) d.pokes[i] = {1 + rng() % 8, nullptr, rng() % 2 ? uint32_t(kNoStart) : rng()};
    return d;
}

void LayOwner(std::mt19937 &fill, const OwnerDraw &d)
{
    LayEvent(fill, d.layout, true);
    XFake &owner = gX[xOwner];
    if (d.layout == 3) gX[xRealFace].Set(12, "", d.owner ? P(&owner) : 0);
    else Put(gSelf + 0x10, d.owner ? P(&owner) : 0);
    XFake &unk = d.ownerUnk ? gX[xOwnerUnk] : owner;
    if (d.ownerUnk) owner.Unknown(&unk);
    unk.Set(0, "dp", d.found, &OwnerQuery);
    unk.word[0] = d.store != 0, unk.word[1] = d.store == 1 ? P(&gX[xRequest]) : 0;
    owner.Set(2, "d"), owner.Set(29, "", d.busy), owner.Set(47, "", d.value);
    owner.SetD(62, d.now, d.now ^ 1);
    if (d.reqUnk) gX[xRequest].Unknown(&gX[xReqUnk]);
    // (AddRef may throw; a Release, in a smart pointer's destructor, terminates the image if it throws)
    for (unsigned i : {xOwner, xOwnerUnk, xRequest, xReqUnk}) gX[i].noThrow[1] = !d.countsThrow, gX[i].noThrow[2] = true;
    // pokes: the start time (+0x34), the owner's own table swapped
    for (unsigned i = 0; i < d.pokeCount; ++i) {
        Poke p = d.pokes[i];
        if (p.value & 4) p.at = &owner.vt, p.value = Swapped(owner);
        else p.at = gSelf + 0x34;
        AddPoke(p.after, p.at, p.value);
    }
}

DIFF_TEST(ActiveAnimEvent_Advance, 0xa09440)
{
    Scope scope;
    svcfx::Globals globals;
    static const char *const names[] = {"no owner", "busy", "a request (slot 10)", "none (slot 9)",
                                        "found, null request", "not found, request stored", "a moved face",
                                        "the real face a fake", "the request's unknown apart",
                                        "throws", "a count throws", "poked"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed + 13000);
        const OwnerDraw d = DrawOwner(rng, false);
        Blob out[2];
        int how = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartEvent(side, true);
            std::mt19937 fill(seed * 3 + 1);
            LayOwner(fill, d);
            Put(gSelf + 0x34, Drawn(fill()));
            gX[xSelf].noThrow[9] = gX[xSelf].noThrow[10] = false;
            Blob &b = out[side];
            gProbe[0] = gSelf + 0x34;
            uint8_t *const face = FaceOf(d.layout == 3 ? 0 : d.layout);
            const int ended = Ended(b, [&] {
                gThrowAt = d.throwAt;
                reinterpret_cast<void(__fastcall *)(void *, void *, int32_t)>(gEvFaceVt[0])(face, nullptr, d.time);
            });
            gProbe[0] = nullptr;
            if (!side) how = ended;
            DumpObject(b);
            DumpX(b);
            Events(b);
            EndSide(b);
        }
        const bool busy = (d.busy & 0xff) != 0, found = (d.found & 0xff) != 0;
        if (how) paths.Hit(d.countsThrow ? 10 : 9);
        else if (!d.owner) paths.Hit(0);
        else if (busy) paths.Hit(1);
        else {
            paths.Hit(found ? 2 : 3);
            if (found && d.store != 1) paths.Hit(4);
            if (!found && d.store == 1) paths.Hit(5);
            if (d.reqUnk && d.store == 1) paths.Hit(8);
        }
        if (d.layout == 1 || d.layout == 2) paths.Hit(6);
        if (d.layout == 3) paths.Hit(7);
        if (d.pokeCount) paths.Hit(11);
        if (!svcfx::Same(ctx, out[0], out[1], "advance", seed)) return;
    }
    paths.Check(ctx, "advance");
}

DIFF_TEST(ActiveAnimEvent_Shift, 0xa0a6f0)
{
    Scope scope;
    svcfx::Globals globals;
    static const char *const names[] = {"start kept", "start moved", "end kept", "end moved", "a moved face",
                                        "onto a sentinel or wraps"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 500; ++seed) {
        std::mt19937 rng(seed + 15000);
        const unsigned layout = rng() % 3;
        const int32_t start = rng() % 3 == 0 ? kNoStart : rng() % 4 == 0 ? int32_t(rng()) : int32_t(rng() % 5000);
        const int32_t end = rng() % 3 == 0 ? kNoEnd : rng() % 4 == 0 ? int32_t(rng()) : int32_t(rng() % 5000);
        const int32_t delta = rng() % 4 == 0 ? int32_t(rng()) : rng() % 5 == 0 ? kNoEnd - end : int32_t(rng() % 200) - 100;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartEvent(side);
            std::mt19937 fill(seed * 3 + 2);
            LayEvent(fill, layout, true);
            Put(gSelf + 0x34, uint32_t(start)), Put(gSelf + 0x54, uint32_t(end));
            Blob &b = out[side];
            Ended(b, [&] {
                reinterpret_cast<void(__fastcall *)(void *, void *, int32_t)>(gEvFaceVt[1])(FaceOf(layout), nullptr, delta);
            });
            DumpObject(b);
            DumpX(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(start == kNoStart ? 0 : 1);
        paths.Hit(end == kNoEnd ? 2 : 3);
        if (layout) paths.Hit(4);
        // (moved onto a sentinel, or past the int range)
        const auto edge = [&](int32_t v, int32_t sentinel) {
            const int64_t moved = int64_t(v) + delta;
            return v != sentinel && (moved == kNoEnd || moved < INT32_MIN || moved > INT32_MAX);
        };
        if (edge(start, kNoStart) || edge(end, kNoEnd)) paths.Hit(5);
        if (!svcfx::Same(ctx, out[0], out[1], "shift", seed)) return;
    }
    paths.Check(ctx, "shift");
}

DIFF_TEST(ActiveAnimEvent_Update, 0xa0a5f0)
{
    Scope scope;
    svcfx::Globals globals;
    static const char *const names[] = {"53 bits", "24 bits", "a NaN", "a moved face", "the real face a fake", "throws",
                                        "a second ask"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 800; ++seed) {
        std::mt19937 rng(seed + 17000);
        OwnerDraw d = DrawOwner(rng, true);
        d.countsThrow = false, d.pokeCount = 0;
        const FpEnv fp = DrawFp(rng);
        const bool twice = rng() % 3 == 0;
        Blob out[2];
        int how = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartEvent(side);
            std::mt19937 fill(seed * 3 + 3);
            LayOwner(fill, d);
            Blob &b = out[side];
            gProbe[0] = gSelf + 0x38;
            uint8_t *const face = FaceOf(d.layout == 3 ? 0 : d.layout);
            const auto call = [&] { reinterpret_cast<void(__fastcall *)(void *, void *)>(gEvFaceVt[10])(face, nullptr); };
            const int ended = UnderFp(b, fp, [&] {
                gThrowAt = d.throwAt;
                call();
                if (twice) call();
            });
            gProbe[0] = nullptr;
            if (!side) how = ended;
            DumpObject(b);
            DumpX(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(PcPath(fp) ? 0 : 1);
        if ((d.now & 0x7ff0000000000000ull) == 0x7ff0000000000000ull && (d.now & 0xfffffffffffffull)) paths.Hit(2);
        if (d.layout == 1 || d.layout == 2) paths.Hit(3);
        if (d.layout == 3) paths.Hit(4);
        if (how) paths.Hit(5);
        else if (twice) paths.Hit(6);
        if (!svcfx::Same(ctx, out[0], out[1], "update", seed)) return;
    }
    paths.Check(ctx, "update");
}

} // namespace
