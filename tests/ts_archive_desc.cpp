// Differential tests for cTSArchiveDesc in the standalone shape (src/ts/cTSArchiveDesc.cpp, lane 261217h):
//   0x4f0280 the creator, 0x4f0850 QueryInterface (thunk 0x4f088f), 0x4efc90 the deleting destructor, and the +8 face's
//   0x4f07f0 GetString, 0x4f08f0 SetString, 0x4f0250 Clear.
// Original side: an object the game's creator built, through the game's vtables; ours: one our creator built, through ours.
#include "sided_object.h"

#include "rz/cRZString.h"
#include "ts/cTSArchiveDesc.h"

#include <random>
#include <string>

namespace {

using namespace sided;
using Desc = cTSArchiveDesc;

constexpr Face kPrimary{0, Desc::kVTable}, kDescFace{8, Desc::kArchiveDescVTable};

void *Create(int side)
{
    auto *const face = side == 0 ? Game<void *(__cdecl *)()>(0x4f0280)() : static_cast<void *>(Desc::Create());
    return static_cast<uint8_t *>(face) - kDescFace.offset;
}

void *CreateFilled(int side)
{
    void *const object = Create(side);
    const cRZString shortText("short"), longText("a text too long for the string's own buffer");
    CallSlot<void>(At(object, 8), 4, 7u, static_cast<const cIGZString *>(&shortText));
    CallSlot<void>(At(object, 8), 4, 9u, static_cast<const cIGZString *>(&longText));
    return object;
}

void AddText(Blob &b, const char *text, size_t length)
{
    b.push_back(uint32_t(length));
    for (size_t i = 0; i < length; ++i) b.push_back(uint8_t(text[i]));
}

// The strings held, in map order, and the count (the map's layout is the same on both sides: the same STL).
void State(Blob &b, int side, void *object)
{
    auto *const desc = static_cast<Desc *>(object);
    b.push_back(desc->mRefCount);
    b.push_back(uint32_t(desc->mStrings.size()));
    for (const auto &[key, text] : desc->mStrings) {
        b.push_back(key);
        TableWord(b, side, &text, {0, cRZString::kVTable});
        AddText(b, text.mString.data(), text.mString.size());
        b.push_back(text.mRefCount);
    }
}

} // namespace

DIFF_TEST(ArchiveDesc_Create, 0x4f0280)
{
    Blob runs[2];
    for (int side = 0; side < 2; ++side) {
        Blob &b = runs[side];
        difftest::AllocationCounter heap;
        void *const object = Create(side);
        b.push_back(uint32_t(heap.Allocations()));
        b.push_back(uint32_t(heap.Bytes()));
        TableWord(b, side, object, kPrimary);
        TableWord(b, side, object, kDescFace);
        State(b, side, object);
        CallSlot<uint32_t>(object, 2);
        b.push_back(uint32_t(heap.Blocks()));
    }
    ++ctx.cases;
    if (runs[0] != runs[1]) ctx.Fail("a new object differs");
}

DIFF_TEST(ArchiveDesc_UnknownSlots, 0x4f0850)
{
    UnknownSlots(ctx, {sizeof(Desc), 4, {kPrimary, kDescFace}, {0, cRZUnknown::kVTable}, 3,
                       {0, 1, Desc::kIid, Desc::kIid + 1, 0x51a37cef, 0x089b7dc8}, &CreateFilled});
    // A null out-parameter is refused, whatever the id.
    for (uint32_t id : {1u, Desc::kIid, 0u}) {
        uint8_t answers[2];
        for (int side = 0; side < 2; ++side) {
            void *const object = Create(side);
            answers[side] = CallSlot<uint8_t>(At(object, 8), 0, id, static_cast<void **>(nullptr));
            CallSlot<uint32_t>(object, 2);
        }
        ++ctx.cases;
        if (answers[0] != answers[1]) ctx.Fail("id %08x into null: %u / %u", id, answers[0], answers[1]);
    }
}

// Random runs of the +8 face's three slots over a few keys (the top bit set in some: the order is unsigned), the state
// after every call, then the blocks freed with the object.
DIFF_TEST(ArchiveDesc_Strings, 0x4f08f0)
{
    const uint32_t keys[] = {0, 1, 2, 0x7fffffff, 0x80000000, 0xffffffff};
    for (uint32_t seed = 1; seed <= 200; ++seed) {
        Blob runs[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 rng(seed);
            Blob &b = runs[side];
            void *const object = Create(side);
            void *const face = At(object, 8);
            for (int step = 0; step < 16; ++step) {
                const uint32_t key = keys[rng() % 6], what = rng() % 12;
                if (what < 6) {
                    const uint32_t length = rng() % 40;
                    std::string text;
                    for (uint32_t i = 0; i < length; ++i) text.push_back(char(rng() % 5 == 0 ? 0xe9 : 'a' + rng() % 26));
                    const cRZString value(text);
                    CallSlot<void>(face, 4, key, static_cast<const cIGZString *>(&value));
                } else if (what < 11) {
                    cRZString out("unset");
                    b.push_back(CallSlot<uint8_t>(face, 3, key, static_cast<cIGZString *>(&out)));
                    AddText(b, out.mString.data(), out.mString.size());
                } else {
                    CallSlot<void>(face, 5);
                }
                State(b, side, object);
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
