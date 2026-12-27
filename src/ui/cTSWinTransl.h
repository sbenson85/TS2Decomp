#pragma once
// The windows that let what is behind them show: a cGZWinGen with a translucent image, and a rectangle that is only as
// solid as its children. RVAs are 1.18.0.187.
#include "ui/cGZWinFlatRect.h"
#include "ui/cGZWinGen.h"

#include <cstdint>

class cIGZBuffer;

namespace ui_image {

// How an image covers what is under it.
enum class Coverage : uint32_t {
    kOpaque = 0,     // every pixel does, or the format has no alpha
    kCutOut = 1,     // some pixels do and the others are not there
    kTranslucent = 2 // anything else, and an image that can't be read
};

// 0x742f8d (__cdecl)
Coverage __cdecl CoverageOf(cIGZBuffer *image);

} // namespace ui_image

// cTSWinGenTransl (vtables 0xde3a44 +0, 174 slots, and 0xde3d00 +0xf8, 32 slots; 0x144 bytes): always drawn straight onto
// what is behind it, never into a buffer of its own.
class cTSWinGenTransl : public cGZWinGen {
public:
    static constexpr uint32_t kVTable = 0xde3a44;
    static constexpr uint32_t kGenVTable = 0xde3d00;

    cTSWinGenTransl();                    // 0x62a276
    ~cTSWinGenTransl() noexcept override; // 0x62a2ba (deleting: slot 170, 0x62a2e4)

    static cIGZUnknown *__cdecl Create(); // 0x62a328: the COM director's factory: the +0xf8 face, uncounted

    // Slot 83, 0x62a405: kFlagOwnBuffer can't be set.
    uint32_t SetFlag(uint32_t mask, uint32_t value) override;
    // +0xf8 slot 13, 0x62a3c5: an opaque image first gets a transparent colour, all but green.
    bool SetBackImage(int32_t type, cIGZLegacyImage *image) override;
};
static_assert(sizeof(cTSWinGenTransl) == 0x144, "cTSWinGenTransl size");

// cTSWinFlatRectTransp (vtables 0xde3d88 +0, 173 slots, and 0xde4040 +0xf8, 20 slots; 0x110 bytes).
class cTSWinFlatRectTransp : public cGZWinFlatRect {
public:
    static constexpr uint32_t kVTable = 0xde3d88;
    static constexpr uint32_t kFlatRectVTable = 0xde4040;

    cTSWinFlatRectTransp();                    // 0x62a4e5
    ~cTSWinFlatRectTransp() noexcept override; // 0x62a507 (deleting: slot 170, 0x62a51c)

    static cIGZUnknown *__cdecl Create(); // 0x62a53e: the COM director's factory: the +0xf8 face, uncounted

    // Slot 171, 0x62a5be: where none of the visible children is.
    bool IsBufferPixelTransparent(int32_t x, int32_t y) override;
};
static_assert(sizeof(cTSWinFlatRectTransp) == 0x110, "cTSWinFlatRectTransp size");
