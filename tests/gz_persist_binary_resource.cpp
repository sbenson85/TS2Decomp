// Differential tests for cGZPersistBinaryResource in the standalone shape (src/gz/cGZPersistBinaryResource.cpp, lane
// 261217h): 0x9bec60 the creator, 0x9becd0 QueryInterface (thunk 0x9bed0b), 0x9beb50 the deleting destructor, 0x9bedf0
// SetData, and the folded getters (0x147a30, 0x145770) and key slots behind our vtables.
// Original side: an object the game's creator built, through the game's vtables; ours: one our creator built, through ours.
#include "sided_object.h"

#include "gz/cGZPersistBinaryResource.h"

#include <random>

namespace {

using namespace sided;
using Resource = cGZPersistBinaryResource;

constexpr Face kPrimary{0, Resource::kVTable}, kBinaryFace{0x1c, Resource::kBinaryFaceVTable};

void *Create(int side)
{
    auto *const face = side == 0 ? Game<void *(__cdecl *)()>(0x9bec60)() : static_cast<void *>(Resource::Create());
    return static_cast<uint8_t *>(face) - kBinaryFace.offset;
}

void *CreateFilled(int side)
{
    void *const object = Create(side);
    CallSlot<uint8_t>(At(object, 0x1c), 3, static_cast<const void *>("seventeen bytes.."), 17u);
    return object;
}

// Every word but the vtables' and the data pointer, and the data (all of the capacity: bytes past the size stay).
void State(Blob &b, void *object)
{
    auto *const resource = static_cast<Resource *>(object);
    for (uint32_t at = 4; at < 0x1c; at += 4) b.push_back(vtpair::WordAt(object, at));
    b.push_back(resource->mData != nullptr);
    b.push_back(resource->mCapacity);
    b.push_back(resource->mSize);
    for (uint32_t i = 0; i < resource->mSize; ++i) b.push_back(resource->mData[i]);
}

} // namespace

DIFF_TEST(PersistBinaryResource_Create, 0x9bec60)
{
    Blob runs[2];
    for (int side = 0; side < 2; ++side) {
        Blob &b = runs[side];
        difftest::AllocationCounter heap;
        void *const object = Create(side);
        b.push_back(uint32_t(heap.Blocks()));
        b.push_back(uint32_t(heap.Bytes()));
        TableWord(b, side, object, kPrimary);
        TableWord(b, side, object, kBinaryFace);
        State(b, object);
        CallSlot<uint32_t>(object, 2);
        b.push_back(uint32_t(heap.Blocks()));
    }
    ++ctx.cases;
    if (runs[0] != runs[1]) ctx.Fail("a new object differs");
}

DIFF_TEST(PersistBinaryResource_UnknownSlots, 0x9becd0)
{
    UnknownSlots(ctx, {sizeof(Resource), 4, {kPrimary, kBinaryFace}, {0, cGZPersistResource::kOriginalVTable}, 12,
                       {0, 1, cIGZPersistBinaryResource::kIid, 0x456b8f1d, 0xca63d8e8, 0x4bb0d269}, &CreateFilled});
}

// Random runs of SetData (nothing, no bytes, smaller, larger, the same size) with the getters after each; the blocks
// allocated and freed by every call are compared, so when the buffer is kept shows.
DIFF_TEST(PersistBinaryResource_Data, 0x9bedf0)
{
    for (uint32_t seed = 1; seed <= 200; ++seed) {
        Blob runs[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 rng(seed);
            Blob &b = runs[side];
            void *const object = Create(side);
            void *const face = At(object, 0x1c);
            uint8_t source[64];
            for (int step = 0; step < 12; ++step) {
                for (auto &byte : source) byte = uint8_t(rng());
                const uint32_t pick = rng() % 8;
                const uint32_t size = pick == 0 ? 0 : 1 + rng() % 64;
                const void *const data = pick == 1 ? nullptr : source;
                difftest::FreeRecorder rec;
                difftest::AllocationCounter heap;
                const uint8_t answer = CallSlot<uint8_t>(face, 3, data, size);
                heap.Stop();
                rec.Stop();
                b.push_back(answer);
                b.push_back(uint32_t(heap.Allocations()));
                FreedSizes(b, rec);
                b.push_back(CallSlot<void *>(face, 4) == static_cast<Resource *>(object)->mData);
                b.push_back(CallSlot<uint32_t>(face, 5));
                State(b, object);
            }
            CallSlot<uint32_t>(object, 2);
        }
        ++ctx.cases;
        if (runs[0] != runs[1]) ctx.Fail("seed %u differs", seed);
    }
}

// The key slots the class inherits, through both sides' primary vtables.
DIFF_TEST(PersistBinaryResource_Key, 0x9becd0)
{
    for (int slot = 3; slot < 12; ++slot)
        for (uint32_t seed = 1; seed <= 4; ++seed) {
            Blob runs[2];
            for (int side = 0; side < 2; ++side) {
                std::mt19937 rng(seed);
                Blob &b = runs[side];
                void *const object = Create(side);
                uint32_t key[4], got[4] = {};
                for (auto &word : key) word = rng();
                CallSlot<uint8_t>(object, 4, static_cast<const uint32_t *>(key));
                State(b, object);
                if (slot == 3) {
                    b.push_back(CallSlot<uint32_t *>(object, 3, static_cast<uint32_t *>(got)) == got);
                    b.insert(b.end(), got, got + 4);
                } else if (slot >= 8 && slot <= 10) {
                    b.push_back(CallSlot<uint8_t>(object, slot, uint32_t(rng())));
                } else if (slot != 4) {
                    b.push_back(CallSlot<uint32_t>(object, slot));
                }
                State(b, object);
                CallSlot<uint32_t>(object, 2);
            }
            ++ctx.cases;
            if (runs[0] != runs[1]) ctx.Fail("slot %d seed %u differs", slot, seed);
        }
}
