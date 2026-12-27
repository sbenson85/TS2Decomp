// Differential tests for cTSPersistGroupIDTranslation in the standalone shape (src/ts/cTSPersistGroupIDTranslation.cpp,
// lane 261217h): 0x1f9920 the creator, 0x1f9a30 QueryInterface (thunks 0x1f9a8b, 0x1f9a93), 0x1f98a0 the deleting
// destructor, 0x1f98e0 SetGroupTranslation, 0x1f9ad0 TranslateKey, and the folded slots 0x1f9910 and 0x1f9ac0.
// Original side: an object the game's creator built, through the game's vtables; ours: one our creator built, through ours.
#include "sided_object.h"

#include "ts/cTSPersistGroupIDTranslation.h"

#include <random>

namespace {

using namespace sided;
using Translation = cTSPersistGroupIDTranslation;

constexpr Face kPrimary{0, Translation::kVTable}, kGroupFace{8, Translation::kGroupTranslationVTable},
    kKeyFace{0xc, Translation::kKeyTranslationVTable};

void *Create(int side)
{
    auto *const face = side == 0 ? Game<void *(__cdecl *)()>(0x1f9920)() : static_cast<void *>(Translation::Create());
    return static_cast<uint8_t *>(face) - kGroupFace.offset;
}

void *CreateFilled(int side)
{
    void *const object = Create(side);
    for (uint32_t i = 0; i < 20; ++i) CallSlot<void>(At(object, 8), 4, i * 77, i); // past the first rehash
    return object;
}

// The renames in the table's list order, its bucket count and the default group (the same STL on both sides).
void State(Blob &b, void *object)
{
    auto *const translation = static_cast<Translation *>(object);
    b.push_back(translation->mRefCount);
    b.push_back(translation->mDefaultGroup);
    b.push_back(uint32_t(translation->mGroups.bucket_count()));
    b.push_back(uint32_t(translation->mGroups.size()));
    for (const auto &[from, to] : translation->mGroups) {
        b.push_back(from);
        b.push_back(to);
    }
}

} // namespace

DIFF_TEST(PersistGroupIDTranslation_Create, 0x1f9920)
{
    Blob runs[2];
    for (int side = 0; side < 2; ++side) {
        Blob &b = runs[side];
        difftest::AllocationCounter heap;
        void *const object = Create(side);
        b.push_back(uint32_t(heap.Blocks()));
        b.push_back(uint32_t(heap.Bytes()));
        for (const Face &face : {kPrimary, kGroupFace, kKeyFace}) TableWord(b, side, object, face);
        State(b, object);
        CallSlot<uint32_t>(object, 2);
        b.push_back(uint32_t(heap.Blocks()));
    }
    ++ctx.cases;
    if (runs[0] != runs[1]) ctx.Fail("a new object differs");
}

DIFF_TEST(PersistGroupIDTranslation_UnknownSlots, 0x1f9a30)
{
    UnknownSlots(ctx, {sizeof(Translation), 4, {kPrimary, kGroupFace, kKeyFace}, {0, cRZUnknown::kVTable}, 3,
                       {0, 1, cITSPersistGroupIDTranslation::kIid, Translation::kKeyTranslationIid, 0x0dbf32cb, 0xcdbf327d},
                       &CreateFilled});
}

// Random runs of the two faces' slots: renames added and replaced, the default group set and cleared, keys translated
// (into another key and in place), the state after every call.
DIFF_TEST(PersistGroupIDTranslation_Translate, 0x1f9ad0)
{
    for (uint32_t seed = 1; seed <= 200; ++seed) {
        Blob runs[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 rng(seed);
            const uint32_t groups[] = {0, 0xffffffff, rng(), rng(), rng(), 0x7f00ff00, 1, rng()};
            Blob &b = runs[side];
            void *const object = Create(side);
            b.push_back(Where(CallSlot<void *>(At(object, 8), 3), object, sizeof(Translation)));
            for (int step = 0; step < 40; ++step) {
                const uint32_t group = groups[rng() % 8];
                switch (rng() % 6) {
                case 0:
                case 1: CallSlot<void>(At(object, 8), 4, group, rng() % 4 == 0 ? 0u : uint32_t(rng())); break;
                case 2: CallSlot<void>(At(object, 8), 5, rng() % 2 == 0 ? 0u : uint32_t(rng())); break;
                default: {
                    uint32_t from[4], to[4] = {0x11, 0x22, 0x33, 0x44};
                    for (auto &word : from) word = rng();
                    from[1] = group;
                    uint32_t *const target = rng() % 4 == 0 ? from : to;
                    b.push_back(CallSlot<uint8_t>(At(object, 0xc), 3, static_cast<const uint32_t *>(from), target));
                    b.insert(b.end(), from, from + 4);
                    b.insert(b.end(), to, to + 4);
                }
                }
                State(b, object);
            }
            difftest::FreeRecorder rec;
            CallSlot<uint32_t>(object, 2);
            rec.Stop();
            FreedSizes(b, rec);
        }
        ++ctx.cases;
        if (runs[0] != runs[1]) ctx.Fail("seed %u differs", seed);
    }
}
