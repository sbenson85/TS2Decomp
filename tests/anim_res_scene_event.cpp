// Differential tests for cAnimScene's event record's special members (lane 261204g): the copy constructor (0xa1b100),
// the destructor (0xa1b5f0) and the assignment (0xa1b860), ours through cAnimSceneAdapters' CopyEvent, DestroyEvent and
// AssignEvent (the hook rows). Each runs on the events of a scene laid by the image's constructor and the shared laying
// helper (tests/anim_res_scene_fx.h): the copy into the list's first unused slot (the list's end then moved over it,
// so the copy is dumped as an event), the destructor on one event (dumped in place: a destroyed string's state), the
// assignment from one event onto another (or itself). Operator new may fail at a chosen allocation (the copy's and the
// assignment's string buffers); the object's dump, the allocations, frees and the outcome are compared.
#include "anim_res_scene_fx.h"

namespace {

using namespace scfx;

void Mark(difftest::Context &ctx, int side) { ctx.Mark(side ? "ours" : "original"); }

using CopyFn = SceneEvent *(__fastcall *)(void *, void *, const void *);
using DestroyFn = void(__fastcall *)(void *, void *);

uint8_t *EventAt(unsigned i) { return static_cast<uint8_t *>(Ptr(Word(gObj + 0x2c))) + size_t(i) * kEventSize; }

bool LongEvent(const Laid &s, unsigned i)
{
    for (uint8_t k : s.texts[i])
        if (std::strlen(kTexts[k]) > 15) return true;
    return false;
}

// A scene with at least one event (and, with `room`, an unused slot after them).
Laid DrawScene(std::mt19937 &rng, bool room)
{
    Laid s;
    do s = DrawLaid(rng, 5, rng() % 4 == 0);
    while (!s.count || (room && s.room == s.count));
    return s;
}

} // namespace

// ---- 0xa1b100: the copy constructor ----
DIFF_TEST(SceneEvent_Copy, 0xa1b100)
{
    const CopyFn fns[2] = {ctx.Original<CopyFn>(0xa1b100), reinterpret_cast<CopyFn>(&SA::CopyEvent)};
    const CtorFn imageCtor = ctx.Original<CtorFn>(kSceneCtor);
    scfx::Scope scope;
    static const char *const names[] = {"short texts", "long texts", "allocation fails", "the first allocation fails"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed);
        const Laid s = DrawScene(rng, true);
        const unsigned from = rng() % s.count;
        const int failAt = rng() % 2 ? int(1 + rng() % 3) : 0;
        const unsigned layout = rng();
        Blob out[2];
        int ended = 0;
        for (int side = 0; side < 2; ++side) {
            Mark(ctx, side);
            StartScene();
            std::mt19937 fill(layout);
            Lay(imageCtor, gObj, s, fill);
            uint8_t *const to = EventAt(s.count);
            Blob &b = out[side];
            SceneEvent *answer = nullptr;
            const int e = Ended(b, [&] {
                gFailAt = failAt;
                answer = fns[side](to, nullptr, EventAt(from));
            });
            gFailAt = 0;
            if (!side) ended = e;
            b.push_back(uint32_t(e)), b.push_back(e ? 0 : answer == reinterpret_cast<SceneEvent *>(to) ? 1 : 2);
            if (!e) PutP(gObj + 0x30, to + kEventSize); // the copy is now an event of the list
            scfx::gConstructorThrew = e != 0; // the room's table word: see anim_res_scene_fx.h
            scfx::DumpObject(b, gObj);
            scfx::gConstructorThrew = false;
            Events(b);
            EndSide(b);
        }
        paths.Hit(ended ? 2 : LongEvent(s, from) ? 1 : 0);
        if (ended && failAt == 1) paths.Hit(3);
        if (!svcfx::Same(ctx, out[0], out[1], "copy event", seed)) return;
    }
    paths.Check(ctx, "copy event");
}

// ---- 0xa1b5f0: the destructor ----
DIFF_TEST(SceneEvent_Destruct, 0xa1b5f0)
{
    const DestroyFn fns[2] = {ctx.Original<DestroyFn>(0xa1b5f0), reinterpret_cast<DestroyFn>(&SA::DestroyEvent)};
    const CtorFn imageCtor = ctx.Original<CtorFn>(kSceneCtor);
    scfx::Scope scope;
    static const char *const names[] = {"short texts", "long texts"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed);
        const Laid s = DrawScene(rng, false);
        const unsigned which = rng() % s.count;
        const unsigned layout = rng();
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            Mark(ctx, side);
            StartScene();
            std::mt19937 fill(layout);
            Lay(imageCtor, gObj, s, fill);
            Blob &b = out[side];
            b.push_back(uint32_t(Ended(b, [&] { fns[side](EventAt(which), nullptr); })));
            scfx::DumpObject(b, gObj); // the destroyed event dumped in place: its strings' tidied state
            Events(b);
            EndSide(b);
        }
        paths.Hit(LongEvent(s, which) ? 1 : 0);
        if (!svcfx::Same(ctx, out[0], out[1], "destroy event", seed)) return;
    }
    paths.Check(ctx, "destroy event");
}

// ---- 0xa1b860: the assignment ----
DIFF_TEST(SceneEvent_Assign, 0xa1b860)
{
    const CopyFn fns[2] = {ctx.Original<CopyFn>(0xa1b860), reinterpret_cast<CopyFn>(&SA::AssignEvent)};
    const CtorFn imageCtor = ctx.Original<CtorFn>(kSceneCtor);
    scfx::Scope scope;
    static const char *const names[] = {"onto another", "onto itself", "long texts", "allocation fails"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed);
        const Laid s = DrawScene(rng, false);
        const unsigned from = rng() % s.count, to = rng() % 5 == 0 ? from : rng() % s.count;
        const int failAt = rng() % 2 ? int(1 + rng() % 3) : 0;
        const unsigned layout = rng();
        Blob out[2];
        int ended = 0;
        for (int side = 0; side < 2; ++side) {
            Mark(ctx, side);
            StartScene();
            std::mt19937 fill(layout);
            Lay(imageCtor, gObj, s, fill);
            Blob &b = out[side];
            SceneEvent *answer = nullptr;
            const int e = Ended(b, [&] {
                gFailAt = failAt;
                answer = fns[side](EventAt(to), nullptr, EventAt(from));
            });
            gFailAt = 0;
            if (!side) ended = e;
            b.push_back(uint32_t(e)), b.push_back(e ? 0 : answer == reinterpret_cast<SceneEvent *>(EventAt(to)) ? 1 : 2);
            scfx::DumpObject(b, gObj);
            Events(b);
            EndSide(b);
        }
        paths.Hit(from == to ? 1 : 0);
        if (LongEvent(s, from) || LongEvent(s, to)) paths.Hit(2);
        if (ended) paths.Hit(3);
        if (!svcfx::Same(ctx, out[0], out[1], "assign event", seed)) return;
    }
    paths.Check(ctx, "assign event");
}
