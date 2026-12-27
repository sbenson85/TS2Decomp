// cTSWinGenTransp's hit test (slot 171, 0x62a427) on the window fixture: the window, its up to five children and their
// answers are fakes (tests/gz_win_fixture.h), so every question asked of a child is logged with its arguments. The
// function reads only the child list of the window's own words, so the fixture's window body serves.
#include "fuzz_helpers.h"
#include "gz_win_fixture.h"
#include "ui/cTSWinGenTransp.h"

namespace {

bool __fastcall OursIsTransparent(cTSWinGenTransp *window, void *, int32_t x, int32_t y)
{
    return window->cTSWinGenTransp::IsBufferPixelTransparent(x, y);
}

} // namespace

DIFF_TEST(cTSWinGenTransp_IsBufferPixelTransparent, 0x62a427)
{
    constexpr unsigned kIsFlagSet = 82, kContainsScreenPoint = 77, kFindActiveWindowAt = 48;
    InitFakes();
    uint32_t empty = 0, opaque = 0, transparent = 0, laterChild = 0, hidden = 0, ignoring = 0, beside = 0, noHit = 0;
    for (uint32_t seed : fuzz::Seeds(3000)) {
        std::mt19937 rng(seed);
        World world = RandomWorld(rng);
        for (Fake &child : gPool) {
            child.ret[kIsFlagSet] = (rng() & ~(cGZWin::kFlagVisible | cGZWin::kFlagIgnoresMouse)) |
                                    (rng() % 4 ? cGZWin::kFlagVisible : 0u) | (rng() % 4 ? 0u : cGZWin::kFlagIgnoresMouse);
            child.ret[kContainsScreenPoint] = rng() % 3 != 0;
            child.ret[kFindActiveWindowAt] = rng() % 3 ? Word(&gPool[rng() % 8]) : 0u;
        }
        int hitAt = -1, position = 0;
        for (ifaces::cIGZWin *child : world.children) {
            const Fake &fake = *reinterpret_cast<const Fake *>(child);
            const uint32_t flags = fake.ret[kIsFlagSet];
            if (hitAt < 0) {
                if (!(flags & cGZWin::kFlagVisible)) ++hidden;
                else if (flags & cGZWin::kFlagIgnoresMouse) ++ignoring;
                else if (!fake.ret[kContainsScreenPoint]) ++beside;
                else if (!fake.ret[kFindActiveWindowAt]) ++noHit;
                else hitAt = position;
            }
            ++position;
        }
        const int32_t x = Coord(rng), y = Coord(rng);
        Run(ctx, "IsBufferPixelTransparent", 0x62a427, reinterpret_cast<void *>(&OursIsTransparent), world, kBool,
            [&](void *fn, Side &side) {
                const uint32_t answer = Call(fn, side, x, y);
                if (((answer & 0xffu) != 0) != (hitAt < 0)) ctx.Fail("seed %u: the answer is not the children's", seed);
                return answer;
            });
        empty += world.children.empty();
        opaque += hitAt >= 0;
        laterChild += hitAt > 0;
        transparent += hitAt < 0 && !world.children.empty();
    }
    fuzz::RequireOccurred(ctx, "a window without children", empty);
    fuzz::RequireOccurred(ctx, "a child hit", opaque);
    fuzz::RequireOccurred(ctx, "a child after the first hit", laterChild);
    fuzz::RequireOccurred(ctx, "no child hit", transparent);
    fuzz::RequireOccurred(ctx, "a hidden child", hidden);
    fuzz::RequireOccurred(ctx, "a child that ignores the mouse", ignoring);
    fuzz::RequireOccurred(ctx, "a child beside the point", beside);
    fuzz::RequireOccurred(ctx, "a child with nothing under the point", noHit);
}
