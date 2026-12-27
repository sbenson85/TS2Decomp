#pragma once
#include "gz/cGZRegion.h"
#include "ui/cGZWinBMP.h"

#include <cstdint>

// cTSWinBMP (vtables 0xde2f68 +0, 0xde3220 +0xf8; 0x128 bytes; RVAs 1.18.0.187): a bitmap window that is only hit where its
// image is, and copies it to the target pixel by pixel instead of drawing it.
class cTSWinBMP : public cGZWinBMP {
public:
    static constexpr uint32_t kVTable = 0xde2f68;
    static constexpr uint32_t kBitmapVTable = 0xde3220;

    cTSWinBMP();                    // 0x62914c
    ~cTSWinBMP() noexcept override; // 0x629190 (deleting: slot 170, 0x6291bf)

    static cTSWinBMP *__cdecl Create(); // 0x6291e1: the COM director's factory: the window, uncounted

    bool Draw() override;                                         // 101, 0x62921c
    bool IsBufferPixelTransparent(int32_t x, int32_t y) override; // 171, 0x629466: outside the solid part of the image
    // +0xf8 slot 4, 0x62927d. An opaque image first gets a transparent colour, all but green.
    void SetImage(cIGZLegacyImage *image) override;

    cGZRegion mSolidPart; // +0x11c

private:
    void AddVisiblePixels(cIGZBuffer *image); // to the solid part (inlined in 0x62927d)
};
static_assert(sizeof(cTSWinBMP) == 0x128, "cTSWinBMP size");
