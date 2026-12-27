// Differential tests for nGZSceneDBAnim::cActiveAnim's channel bodies (lane 261121a, row AN-6a): AddChannel,
// InsertChannelFront, RemoveChannelAt and ClearChannels (face slots 7, 8, 9, 11). Fixture: tests/anim_active_fixture.h.
// The channels are shells in gArea with cChannelUber's fields (owner +8, flag +0xc, mode +0x10, reference +0x14, link
// +0x18 / +0x1c); their AddRef and Release are logged and never throw.
#include "anim_active_fixture.h"

namespace {

using namespace aafx;

// ---- AddChannel and InsertChannelFront ----
void TestAdd(difftest::Context &ctx, bool front)
{
    LoadBodies(ctx);
    Scope scope;
    svcfx::Globals globals;
    static const char *const names[] = {"empty", "room left", "grown", "allocation fails", "linked", "not linked",
                                        "link throws", "shell face", "shifted face", "the channel already there"};
    Paths<std::size(names)> paths{names};
    const char *const what = front ? "insert channel front" : "add channel";
    for (uint32_t seed = 0; seed < 1200; ++seed) {
        std::mt19937 rng(seed * 2 + front);
        ObjectDraw d;
        d.shellFace = rng() % 4 == 0;
        d.faceShift = !d.shellFace && rng() % 3 == 0 ? 8 * (1 + rng() % 6) : 0;
        const unsigned count = rng() % 5 == 0 ? 0 : 1 + rng() % 6;
        const unsigned room = rng() % 3 == 0 ? 0 : rng() % 3;
        uint8_t order[8];
        for (unsigned i = 0; i < count; ++i) order[i] = uint8_t(rng() % kChannels);
        const unsigned which = rng() % kChannels;
        const int failAt = room == 0 && rng() % 3 == 0 ? 1 : 0;
        const bool link = rng() % 2 == 0;
        const uint32_t throwAt = rng() % 7 == 0 ? 1 : 0;
        const ChannelDraw cd = DrawChannel(rng);
        Blob out[2];
        int how = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartActive(side);
            std::mt19937 fill(seed * 7 + 11);
            LayObject(fill, d);
            for (unsigned i = 0; i < kChannels; ++i) LayChannel(i, fill, i == which ? cd : DrawChannel(fill));
            LayChannels(fill, count, room, order);
            Fake &u = gF[fUnknown];
            u.word[0] = link, u.word[1] = P(Shell(sLink)), u.word[2] = link;
            Blob &b = out[side];
            gProbe[0] = gSelf + 0x18; // the vector's end as the channel's calls find it
            const int ended = Ended(b, [&] {
                gFailAt = failAt;
                gThrowAt = throwAt;
                reinterpret_cast<void(__fastcall *)(void *, void *, void *)>(front ? Side().insert : Side().add)(
                    Face(), nullptr, Channel(which));
            });
            gProbe[0] = nullptr;
            if (!side) how = ended;
            DumpAll(b);
            Events(b);
            EndSide(b);
        }
        if (how == 2) paths.Hit(3);
        else {
            paths.Hit(count + room == 0 ? 0 : room ? 1 : 2);
            paths.Hit(how == 1 ? 6 : link ? 4 : 5);
        }
        if (d.shellFace) paths.Hit(7);
        if (d.faceShift) paths.Hit(8);
        for (unsigned i = 0; i < count; ++i)
            if (order[i] == which) {
                paths.Hit(9);
                break;
            }
        if (!svcfx::Same(ctx, out[0], out[1], what, seed)) return;
    }
    paths.Check(ctx, what);
}
DIFF_TEST(ActiveAnim_AddChannel, 0xa28b10) { TestAdd(ctx, false); }
DIFF_TEST(ActiveAnim_InsertChannelFront, 0xa28bc0) { TestAdd(ctx, true); }

// ---- RemoveChannelAt ----
DIFF_TEST(ActiveAnim_RemoveChannelAt, 0xa28e20)
{
    LoadBodies(ctx);
    Scope scope;
    svcfx::Globals globals;
    static const char *const names[] = {"the only one", "the first", "the last", "in the middle", "room after"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 600; ++seed) {
        std::mt19937 rng(seed);
        ObjectDraw d;
        d.shellFace = rng() % 4 == 0;
        const unsigned count = 1 + rng() % 7, room = rng() % 3;
        uint8_t order[8];
        for (unsigned i = 0; i < count; ++i) order[i] = uint8_t(rng() % kChannels);
        const unsigned index = rng() % 3 == 0 ? 0 : rng() % 3 == 0 ? count - 1 : rng() % count;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartActive(side);
            std::mt19937 fill(seed * 7 + 12);
            LayObject(fill, d);
            for (unsigned i = 0; i < kChannels; ++i) LayChannel(i, fill, DrawChannel(fill));
            LayChannels(fill, count, room, order);
            // The removed channel linked (+0x18 a face, +0x1c the link); its Release logs both words, so the unlink's
            // stores show before (or after) the vector's release.
            PutP(Channel(order[index]) + 0x18, Face()), PutP(Channel(order[index]) + 0x1c, Shell(sLink));
            for (unsigned i = 0; i < kChannels; ++i) gF[fChan0 + i].handler[2] = &ChannelRelease;
            Blob &b = out[side];
            gProbe[0] = gSelf + 0x18;
            Ended(b, [&] {
                reinterpret_cast<void(__fastcall *)(void *, void *, int32_t)>(Side().removeAt)(Face(), nullptr,
                                                                                            int32_t(index));
            });
            gProbe[0] = nullptr;
            DumpAll(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(count == 1 ? 0 : index == 0 ? 1 : index == count - 1 ? 2 : 3);
        if (room) paths.Hit(4);
        if (!svcfx::Same(ctx, out[0], out[1], "remove channel at", seed)) return;
    }
    paths.Check(ctx, "remove channel at");
}

DIFF_TEST(ActiveAnim_ClearChannels, 0xa28ef0)
{
    LoadBodies(ctx);
    Scope scope;
    svcfx::Globals globals;
    static const char *const names[] = {"no channels", "one channel", "several channels", "no owner", "flag (slot 23)",
                                        "no flag (slot 25)", "found in the owner", "mode 2", "mode 2 with a sub",
                                        "released, owner idle", "released, idle with a sub", "the parent's sub",
                                        "released, owner busy", "a held animation cleared", "a held animation still held",
                                        "throws", "shell face", "shifted face", "no reference",
                                        "the parent's sub, its table flipped by the owner's slot 1"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        std::mt19937 rng(seed);
        const ClearDraw c = DrawClear(rng, false);
        // (from the seed, so the draws stay as they were): every owner slot 1 flips the sub's table, so the parent's sub
        // slot 23 shows whether its vtable was read before or after the third ask
        const bool swapSub = seed % 2 != 0;
        Blob out[2];
        int how = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartActive(side);
            std::mt19937 fill(seed * 7 + 13);
            LayClear(fill, c);
            gSubSwap = swapSub;
            Blob &b = out[side];
            gProbe[0] = gSelf + 0x18;
            gProbe[1] = gSelf + 0x28;
            const int ended = Ended(b, [&] {
                gThrowAt = c.throwAt;
                reinterpret_cast<void(__fastcall *)(void *, void *, uint32_t)>(Side().clear)(Face(), nullptr, c.release);
            });
            gProbe[0] = gProbe[1] = nullptr;
            gSubSwap = false;
            if (!side) how = ended;
            DumpAll(b);
            Events(b);
            EndSide(b);
        }
        if (how == 1) paths.Hit(15);
        else {
            const unsigned parentSub = paths.hits[11];
            ClearPaths(paths, c, (c.release & 0xff) != 0);
            if (swapSub && paths.hits[11] != parentSub) paths.Hit(19);
        }
        if (c.object.shellFace) paths.Hit(16);
        if (c.object.faceShift) paths.Hit(17);
        if (!svcfx::Same(ctx, out[0], out[1], "clear channels", seed)) return;
    }
    paths.Check(ctx, "clear channels");
}

} // namespace
