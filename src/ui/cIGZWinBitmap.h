#pragma once

#include <cstdint>

#include "gz/cIGZUnknown.h"

class cIGZLegacyImage;

// The bitmap window class's face (GZWinBMP, cGZWinBMP's +0xf8 vtable 0xe54460, 12 slots).
class cIGZWinBitmap : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0xc12cea13;
    static constexpr uint32_t kClassID = 0x82fe68c4;     // cGZWinBMP's COM class
    static constexpr uint32_t kFlagNotify = 0x1;         // flag bit of the notify attribute
    static constexpr uint32_t kFlagTransparentBack = 0x2; // transparentbkg
    static constexpr uint32_t kFlagClickThrough = 0x4;   // hit-test passthrough
    static constexpr uint32_t kFlagEdgeImage = 0x8;      // edgeimage (9-slice)
    static constexpr uint32_t kFlagImageRect = 0x10;     // set when an image rectangle was given
    static constexpr uint32_t kFlagOffsetImageRect = 0x20; // draw image rect offset by its origin
    virtual void *GetWindow() = 0;                       // 3 (folded 0x5b8509: the object less 0xf8)
    virtual void SetImage(cIGZLegacyImage *image) = 0;   // 4 (0x937898: counts the new image, releases the old)
    virtual bool GetImage(uint32_t riid, void **ppv) = 0; // 5 (0x93779e: queries the held image, false when null)
    virtual void SetAlpha(bool enabled, float alpha) = 0; // 6 (0x937870: byte at +8, float at +0xc, then redraws)
    virtual void GetAlpha(bool *enabled, float *alpha) = 0; // 7 (0x937789; eax-ignored: scratch pointer to alpha out-param; callers ignore eax)
    virtual void SetImageRect(const int32_t *rect) = 0; // 8 (0x9378e6: four words at +0x10, clipped to the image)
    virtual void GetImageRect(int32_t *rect) = 0;        // 9 (folded 0x5c29ad: the four words at +0x10)
    virtual bool IsFlagSet(uint32_t mask) = 0;           // 10 (folded 0x9377ae)
    virtual void SetFlag(uint32_t mask, bool on) = 0;   // 11 (0x9379c0: the flag word at +0x20)
};
