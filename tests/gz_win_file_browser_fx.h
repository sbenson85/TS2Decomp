#pragma once
// What the tests of cGZWinFileBrowser slice 1 share: a buffer with real 16-bit pixels, and slot tables by name.
// fakes: cIGZBuffer
#include "code_patch.h"
#include "difftest.h"
#include "drawfx.h"
#include "game/game.h"
#include "gz/cIGZBuffer.h"

#include <array>
#include <cstring>
#include <random>
#include <string>
#include <vector>

namespace filebrowserfx {

using drawfx::Fake;
using drawfx::Iface;
using drawfx::kTestTable;
using drawfx::Note;
using drawfx::P;
using drawfx::Slot;

struct Named {
    unsigned slot;
    Slot is;
};
constexpr Slot Of(uint8_t words, const char *name, const char *kinds) { return {words, drawfx::Ret::Int, true, name, kinds}; }
template <size_t N, size_t M> constexpr std::array<Slot, N> Table(const Named (&named)[M])
{
    std::array<Slot, N> slots{};
    for (Slot &slot : slots) slot = {0, drawfx::Ret::Int, false, "", ""};
    slots[0] = Of(2, "QueryInterface", "ua");
    slots[1] = Of(0, "AddRef", "");
    slots[2] = Of(0, "Release", "");
    for (const Named &n : named) slots[n.slot] = n.is;
    return slots;
}

inline constexpr auto kBufferSlots = Table<40>({
    {3, Of(4, "Init", "uuuu")},
    {4, Of(0, "Shutdown", "")},
    {6, Of(1, "Lock", "u")},
    {7, Of(1, "Unlock", "u")},
    {9, Of(0, "GetWidth", "")},
    {10, Of(0, "GetHeight", "")},
    {12, Of(0, "GetBoundsPtr", "")},
    {18, Of(2, "Fill", "ur")},
    {19, Of(6, "FillCoords", "uuuuur")},
    {20, Of(3, "FillRect", "urr")},
    {23, Of(1, "SetTransparency", "u")},
    {24, Of(0, "GetTransparency", "")},
    {27, Of(0, "RemoveTransparency", "")},
    {28, Of(6, "DrawLine", "uuuuuu")},
    {29, Of(4, "Blt", "arrr")},
    {30, Of(3, "ConvertRGBValueToNative", "bbb")},
    {31, Of(4, "ConvertNativeValueToRGB", "uaaa")},
    {34, Of(0, "GetColorSurfaceBits", "")},
    {35, Of(0, "GetColorSurfaceStride", "")},
    {39, Of(0, "IsReady", "")},
});
inline constexpr Iface kBuffer{"cIGZBuffer", 40, kBufferSlots.data(), false, kTestTable};

// A bool as a function leaves it in eax: only al counts.
inline uint32_t Bool(bool value) { return 0x5a5a5a00u | uint32_t(value); }
template <class T> T *At(uint32_t address) { return reinterpret_cast<T *>(uintptr_t(address)); }
inline int32_t Small(std::mt19937 &rng, int32_t low, int32_t high) { return low + int32_t(rng() % uint32_t(high - low + 1)); }

// A buffer's pixels, with a margin around them that nothing may write to.
struct Pixels {
    static constexpr int32_t kMargin = 8;
    int32_t width = 0, height = 0, stride = 0; // the stride in pixels
    std::vector<uint16_t> memory;
    cGZRect bounds = {};

    void Make(int32_t w, int32_t h, int32_t padding)
    {
        width = w;
        height = h;
        stride = w + padding;
        bounds = {0, 0, w, h};
        memory.assign(size_t(stride) * (h + 2 * kMargin) + 2 * kMargin, 0x7777);
    }
    uint16_t *First() { return memory.data() + kMargin + size_t(stride) * kMargin; }
};

struct BufferFake {
    Fake fake;
    Pixels pixels;
    uint32_t failingLocks = 0; // by bit: the n-th Lock fails
    uint32_t locks = 0;

    void Reset(uint32_t id, int32_t width, int32_t height, int32_t padding = 0)
    {
        fake.Reset<kBuffer>(id);
        fake.owner = this;
        pixels.Make(width, height, padding);
        failingLocks = locks = 0;
        fake.Returns(3, Bool(true));
        fake.Returns(7, Bool(true));
        fake.Returns(9, uint32_t(width));
        fake.Returns(10, uint32_t(height));
        fake.Returns(12, &pixels.bounds);
        fake.Returns(18, Bool(true));
        fake.Returns(19, Bool(true));
        fake.Returns(28, Bool(true));
        fake.Returns(29, Bool(true));
        fake.Returns(34, pixels.First());
        fake.Returns(35, uint32_t(pixels.stride * 2));
        fake.Returns(39, Bool(true));
        fake.On(30, [](Fake &, const uint32_t *a) { return (a[0] & 0xf8) << 8 | (a[1] & 0xfc) << 3 | (a[2] & 0xf8) >> 3; }); // 5-6-5
        fake.On(31, [](Fake &, const uint32_t *a) {
            *At<uint8_t>(a[1]) = uint8_t(a[0] >> 8);
            *At<uint8_t>(a[2]) = uint8_t(a[0] >> 3);
            *At<uint8_t>(a[3]) = uint8_t(a[0] << 3);
            return Bool(true);
        });
        fake.On(6, [](Fake &f, const uint32_t *) {
            BufferFake &self = *static_cast<BufferFake *>(f.owner);
            return Bool(!(self.failingLocks >> (self.locks++ & 31) & 1));
        });
    }
    cIGZBuffer *Face() { return reinterpret_cast<cIGZBuffer *>(&fake); }
};

} // namespace filebrowserfx
