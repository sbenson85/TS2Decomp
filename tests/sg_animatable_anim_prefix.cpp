// Differential tests of nTSSG's animation name prefixes (lane 261127c; src/sg/AnimatableAnimPrefix.cpp):
//
//   SG_AnimPrefix_Solo  0x270660  AnimPrefixFor (cdecl)
//   SG_AnimPrefix_To    0x270750  AnimPrefixToFor (cdecl)
//
// Each is called with a fake sim object whose slot 10 (the attribute read, `index, 1`; producer: the sim object's
// attribute table behind playback::kIidSimObject, as StartAnimation reads it, sg/AnimatableStartAnimation.cpp) answers
// the planted species for attribute 0xba and the planted age for 0x3a, each with high garbage above the 16 bits the
// bodies read (ax). Every species 0-3, negative ones and ones past 3, crossed with every age limit's two sides (50/51,
// 18/19, 15/16, 2/3, 1/2) and the int16 extremes. Noted per call: whether the answer is null, its characters, and every
// slot-10 call's two arguments in order.
//
// Narrowing (an output beyond what the game ensures): the answer is compared by its characters, not its address. The
// original answers its own .rdata strings, ours our literals; the callers (slots 25 0x26d150 and 40 0x26e5d0) only append
// the characters to the name they build.
#include "difftest.h"

#include "code_patch.h"
#include "sg/AnimatableAnimPrefix.h"

#include <cstdint>
#include <cstdio>
#include <optional>
#include <vector>

namespace {

constexpr uint32_t kAttrSpecies = 0xba, kAttrAge = 0x3a;

struct SimFake {
    void **vtable;
};

uint32_t gSpecies, gAge;
std::vector<uint32_t> gLog;

// Slot 10: the attribute read (thiscall, two arguments).
uint32_t __fastcall ReadAttr(SimFake *, void *, uint32_t index, uint32_t one)
{
    gLog.push_back(index);
    gLog.push_back(one);
    if (index == kAttrSpecies) return gSpecies;
    if (index == kAttrAge) return gAge;
    return 0xdead0000u | (index & 0xffff);
}
// Every other slot: not called by these bodies.
uint32_t __fastcall Unexpected(SimFake *, void *)
{
    gLog.push_back(0xbad0bad0u);
    return 0;
}

void *gVtable[16];
SimFake gSim{gVtable};

void Note(const char *answer)
{
    gLog.push_back(answer ? 1u : 0u);
    if (!answer) return;
    for (const char *c = answer; *c; ++c) gLog.push_back(uint8_t(*c));
    gLog.push_back(0xeeeeeeeeu);
}

void CheckPrefix(difftest::Context &ctx, const char *name, uint32_t rva, const char *(__cdecl *ours)(void *))
{
    for (auto &slot : gVtable) slot = reinterpret_cast<void *>(&Unexpected);
    gVtable[10] = reinterpret_cast<void *>(&ReadAttr);

    // Species and ages as the game's 16-bit attributes; the high words are garbage the bodies must ignore.
    static const uint16_t kSpecies[] = {0, 1, 2, 3, 4, 5, 0xffff, 0x8000, 0x7fff, 0xfffc, 0x0100, 0x0101};
    static const uint16_t kAges[] = {0,      1,      2,      3,  15, 16, 18, 19, 50, 51, 52, 100, 0x7fff,
                                     0x8000, 0xffff, 0xfffe, 0xffce, 0x0132, 0x0113};
    static const uint32_t kHigh[] = {0, 0xffff0000u, 0x12340000u};
    using Fn = const char *(__cdecl *)(void *);
    unsigned k = 0;
    for (const uint16_t species : kSpecies)
        for (const uint16_t age : kAges) {
            std::vector<uint32_t> logs[2];
            for (int side = 0; side < 2; ++side) {
                gSpecies = kHigh[k % 3] | species;
                gAge = kHigh[(k / 3) % 3] | age;
                gLog.clear();
                char mark[96];
                std::snprintf(mark, sizeof(mark), "%s species %u age %u %s", name, species, age,
                              side == 0 ? "original" : "ours");
                ctx.Mark(mark);
                {
                    std::optional<shape::CodePatch> patch;
                    if (side == 1) patch.emplace(rva, reinterpret_cast<const void *>(ours));
                    Note(ctx.Original<Fn>(rva)(&gSim));
                }
                logs[side] = gLog;
            }
            ++k;
            ++ctx.cases;
            if (logs[0] != logs[1]) {
                size_t i = 0;
                while (i < logs[0].size() && i < logs[1].size() && logs[0][i] == logs[1][i]) ++i;
                ctx.Fail("%s species %#x age %#x: logs differ at word %zu (original %zu words, ours %zu): %08x vs %08x",
                         name, unsigned(species), unsigned(age), i, logs[0].size(), logs[1].size(),
                         i < logs[0].size() ? logs[0][i] : 0, i < logs[1].size() ? logs[1][i] : 0);
                return;
            }
        }
}

} // namespace

DIFF_TEST(SG_AnimPrefix_Solo, 0x270660)
{
    CheckPrefix(ctx, "AnimPrefixFor", 0x270660, &nTSSG::AnimPrefixFor);
}

DIFF_TEST(SG_AnimPrefix_To, 0x270750)
{
    CheckPrefix(ctx, "AnimPrefixToFor", 0x270750, &nTSSG::AnimPrefixToFor);
}
