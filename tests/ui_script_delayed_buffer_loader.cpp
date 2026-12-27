// Differential test for cTSUIScriptDelayedBufferLoader::Commit (0x7248c8, src/ui/cTSUIScriptDelayedBufferLoader.*).
//
// The loader is a 0x2c-byte block of random bytes holding a fake image at +0x1c; the transient buffer and its buffer view
// are fakes whose slots record every call (slot, receiver, arguments) in order. Each case gives the view a random native
// colour type and size and the image's Unlock a random answer; both sides must make the same calls in the same order and
// leave the same block. Slots the function has no business calling are distinct recorders, so a wrong slot shows up as
// its own entry. The image pointer is never null: the game's transient buffer commits only memory Realize lent it.
#include "difftest.h"
#include "ui/cTSUIScriptDelayedBufferLoader.h"

#include <cstring>
#include <random>
#include <utility>
#include <vector>

namespace {

struct Call {
    int slot;
    const void *self;
    uint32_t args[6];
    bool operator==(const Call &other) const
    {
        return slot == other.slot && self == other.self && std::memcmp(args, other.args, sizeof(args)) == 0;
    }
};
std::vector<Call> gCalls;

uint32_t gUnlockResult, gWidth, gHeight, gFormat, gBits;
void *gView;

uint32_t Word(const void *p) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p)); }

template <int Slot> uint32_t __fastcall Unexpected(void *self, void *)
{
    gCalls.push_back({1000 + Slot, self, {}});
    return 0;
}

uint32_t __fastcall ImageRelease(void *self, void *)
{
    gCalls.push_back({2, self, {}});
    return 0;
}

bool __fastcall ImageUnlock(void *self, void *, uint32_t flags)
{
    gCalls.push_back({7, self, {flags}});
    return gUnlockResult != 0;
}

uint32_t __fastcall ViewWidth(void *self, void *)
{
    gCalls.push_back({9, self, {}});
    return gWidth;
}

uint32_t __fastcall ViewHeight(void *self, void *)
{
    gCalls.push_back({10, self, {}});
    return gHeight;
}

cGZColorType *__fastcall ViewNativeColorType(void *self, void *, cGZColorType *out)
{
    gCalls.push_back({15, self, {}});
    out->format = gFormat;
    out->bits = gBits;
    return out;
}

void *__fastcall TransientGetBuffer(void *self, void *)
{
    gCalls.push_back({3, self, {}});
    return gView;
}

void __fastcall TransientSetMemory(void *self, void *, void *pixels, uint32_t stride, uint32_t width, uint32_t height,
                                   uint32_t format, void *owner)
{
    gCalls.push_back({104, self, {Word(pixels), stride, width, height, format, Word(owner)}});
}

template <size_t... Slots> void FillUnexpected(void **table, std::index_sequence<Slots...>)
{
    ((table[Slots] = reinterpret_cast<void *>(&Unexpected<int(Slots)>)), ...);
}

struct FakeFace {
    void **vtable;
};

} // namespace

DIFF_TEST(UIScriptDelayedBufferLoader_Commit, 0x7248c8)
{
    auto original = ctx.Original<void(__thiscall *)(void *, void *)>(0x7248c8);

    void *bufferSlots[40], *transientSlots[10];
    FillUnexpected(bufferSlots, std::make_index_sequence<40>());
    FillUnexpected(transientSlots, std::make_index_sequence<10>());
    // The image and the view share the cIGZBuffer table; transient slots record as 1000+slot unless set here.
    bufferSlots[2] = reinterpret_cast<void *>(&ImageRelease);
    bufferSlots[7] = reinterpret_cast<void *>(&ImageUnlock);
    bufferSlots[9] = reinterpret_cast<void *>(&ViewWidth);
    bufferSlots[10] = reinterpret_cast<void *>(&ViewHeight);
    bufferSlots[15] = reinterpret_cast<void *>(&ViewNativeColorType);
    transientSlots[3] = reinterpret_cast<void *>(&TransientGetBuffer);
    transientSlots[4] = reinterpret_cast<void *>(&TransientSetMemory);

    FakeFace image{bufferSlots}, view{bufferSlots}, transient{transientSlots};
    gView = &view;

    std::mt19937 rng(0x7248c8);
    for (int i = 0; i < 2000; ++i) {
        gUnlockResult = rng() & 1;
        gWidth = i < 8 ? uint32_t(i) : rng() % 4096;
        gHeight = i < 8 ? uint32_t(7 - i) : rng() % 4096;
        gFormat = i % 3 ? rng() % 16 : rng();
        gBits = rng();

        alignas(4) unsigned char blocks[2][0x2c];
        for (auto &byte : blocks[0]) byte = static_cast<unsigned char>(rng());
        void *const imagePointer = &image;
        std::memcpy(blocks[0] + 0x1c, &imagePointer, 4);
        std::memcpy(blocks[1], blocks[0], sizeof(blocks[0]));

        std::vector<Call> calls[2];
        for (int side = 0; side < 2; ++side) {
            gCalls.clear();
            if (side == 0) original(blocks[0], &transient);
            else
                reinterpret_cast<cTSUIScriptDelayedBufferLoader *>(blocks[1])->cTSUIScriptDelayedBufferLoader::Commit(
                    reinterpret_cast<cIGZTransientBuffer *>(&transient));
            calls[side] = gCalls;
        }
        ++ctx.cases;
        if (calls[0] != calls[1]) {
            ctx.Fail("case %d: %zu/%zu calls differ", i, calls[0].size(), calls[1].size());
            continue;
        }
        if (std::memcmp(blocks[0], blocks[1], sizeof(blocks[0])) != 0) ctx.Fail("case %d: the loader blocks differ", i);
        if (calls[0].size() != 7) ctx.Fail("case %d: %zu calls, not 7", i, calls[0].size()); // GetBuffer..Release
    }
}
