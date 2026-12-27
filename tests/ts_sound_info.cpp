// Differential test for cTSSoundInfo (src/audio/cTSSoundInfo.h, lane 261225zq). The image's object is made by the image's own
// creator (0xc0a1ec) and called through the game's vtable; ours through ours. The resource manager, the string set, the object's
// file and its records are fakes that log. Compared: every result, the calls with their arguments, every fake's count, the
// object's fields and vtable, and what is left on the heap.
//
// Not compared:
// - The id (+8) until it is set: 0xc0a199 leaves it as the memory was (no store to it up to 0xc0a1b7), ours starts at 0
//   (DEVIATION(init) in the source). The test gives the original's the same.
//
// Narrowings:
// - 0xc0a211 (Load): there is a persist resource manager (0xc0a281 calls it unasked), and the file with a record opened gives
//   its instance (0xc0a31e takes the word its stack held otherwise); both are always so in the game.
#include "fuzz_helpers.h"
#include "hit_audio_resources.h"

#include "audio/cTSSoundInfo.h"
#include "rz/ServiceGetters.h"
#include "ts/cTSStringSet.h"

#include <array>

namespace {

using namespace hitfx;

const vtpair::Entry kPairs[] = {{"cTSSoundInfo", 0xe9193c, [] { return OurTable<cTSSoundInfo, 0>(); }}};
REGISTER_VT_PAIRS(kPairs);

enum : unsigned { kFramework, kResources, kNames, kFile, kRecord };

template <class T> T *At(uint32_t word) { return reinterpret_cast<T *>(uintptr_t(word)); }

const char *const kTexts[] = {"door_open", "", "a sound with quite a long name of its own", "x"};
const char *gText;

void SetUp(std::mt19937 &rng)
{
    gText = kTexts[rng() % std::size(kTexts)];
    F(kFramework).Set(5, "ddx", 0, [](Obj *, uint32_t *a) {
        if (a[0] != kPersistResourceManagerService || a[1] != kPersistResourceManagerIid) Unexpected("another service");
        *At<void *>(a[2]) = &F(kResources);
        ++F(kResources).refs;
        return 0x5501u;
    });
    static bool hasNames, hasName, hasRecord;
    static uint16_t instance;
    hasNames = rng() % 4 != 0, hasName = rng() % 2, hasRecord = rng() % 3 != 0, instance = uint16_t(rng());
    F(kResources).Set(3, "xdxdd", 0, [](Obj *, uint32_t *a) {
        LogKey(*At<cGZPersistResourceKey>(a[0]));
        if (hasNames) *At<void *>(a[2]) = &F(kNames), ++F(kNames).refs;
        return hasNames ? 0x5501u : 0x5500u;
    });
    F(kNames).Set(7, "xdd", 0, [](Obj *, uint32_t *a) {
        if (hasName) At<cIGZString>(a[0])->FromChar(gText);
        return hasName ? 0x5501u : 0x5500u;
    });
    F(kFile).Set(11, "", uint32_t(rng()));
    F(kFile).Set(19, "ddx", 0, [](Obj *, uint32_t *a) {
        if (hasRecord) *At<void *>(a[2]) = &F(kRecord), ++F(kRecord).refs;
        return hasRecord ? 0x5501u : 0x5500u;
    });
    F(kFile).Set(24, "xx", 0, [](Obj *, uint32_t *a) {
        Ev(At<Obj>(a[0]) == &F(kRecord));
        *At<uint16_t>(a[1]) = instance;
        return 0u;
    });
    F(kRecord).Set(9, "", gText);
// The original asks for the size too and does not look at it (0xc0a30a); ours does not ask, so it is not logged.
    F(kRecord).table[10] = shape::CodeOf(+[](Obj *) { return 0x5a5au; });
}

uint32_t gLoaded, gNotLoaded;

} // namespace

// 0xc0a1ec 0xc0a199 0xc0a1b8 0xc0a1cd 0xc0a211 0xc0a36d 0xc0a383 and the folded 0x148fb0 0x1ee2f0 0x18a7a0 0x7b1c75 0x46390
// 0x14a260.
DIFF_TEST(TSSoundInfo_Run, 0xc0a1ec)
{
    CheckSlots(ctx, 0xe9193c, {{0, 0xc0a383}, {1, 0x148fb0}, {2, 0x1ee2f0}, {3, 0xc0a211}, {4, 0x18a7a0}, {5, 0xc0a36d},
                               {6, 0x7b1c75}, {7, 0x46390}, {8, 0x14a260}, {9, 0xc0a1cd}});
    Heap heap(ctx);
    svcfx::Globals globals;
    globals.Set(0x10c9378, &F(kFramework));
    gLoaded = gNotLoaded = 0;
    for (const uint32_t seed : fuzz::Seeds(3000)) {
        if (!ctx.failures.empty()) break;
        Compare(ctx, "sound info", seed, [&](int side) {
            std::mt19937 rng(seed);
            cTSSoundInfo *const info = side ? cTSSoundInfo::Create() : ctx.Original<cTSSoundInfo *(__cdecl *)()>(0xc0a1ec)();
            if (!side) info->mId = 0; // see "Not compared"
            LogVTable(info, 0, side, 0xe9193c);
            Ev(info->mRefCount);
            Ev(CallSlot<uint32_t>(info, 1));
            for (uint32_t step = 2 + rng() % 6; step > 0; --step) {
                const unsigned operation = rng() % 8;
                Ev(operation);
                switch (operation) {
                case 0: {
                    void *out = At<void>(kUntouched);
                    const bool answered = CallSlot<bool>(info, 0, std::array{1u, cITSSoundInfo::kIid, 0x1c03c383u}[rng() % 3], &out);
                    Ev(answered);
                    Ev(out == info);
                    if (answered) Ev(CallSlot<uint32_t>(info, 2));
                    break;
                }
                case 1: CallPlainSlots(info, {{4, 1, 'b'}, {7, 0, 'w'}, {8, 1, 'v'}, {7, 0, 'w'}}, rng); break;
                case 2: {
                    const cRZString name(kTexts[rng() % std::size(kTexts)]);
                    CallSlot<void>(info, 6, static_cast<const cIGZString *>(&name));
                    break;
                }
                case 3: {
                    cRZString out("before");
                    Ev(CallSlot<bool>(info, 5, static_cast<cIGZString *>(&out)));
                    propfx::LogText(out.ToChar());
                    break;
                }
                default: {
                    SetUp(rng);
                    const int32_t ids[] = {0, 1, 0x7fff, -1, int32_t(rng())};
                    const bool loaded = CallSlot<bool>(info, 3, &F(kFile), ids[rng() % std::size(ids)]);
                    ++(loaded ? gLoaded : gNotLoaded);
                    Ev(loaded);
                }
                }
                Ev(uint32_t(info->mId));
                propfx::LogText(info->mName.ToChar());
            }
            if (rng() % 2) {
                Ev(CallSlot<uint32_t>(info, 2));
            } else {
                Ev(CallSlot<void *>(info, 9, 0u) == info);
                ::operator delete(info);
            }
        });
    }
    fuzz::RequireOccurred(ctx, "a sound found", gLoaded, 500);
    fuzz::RequireOccurred(ctx, "no sound found", gNotLoaded, 200);
}
