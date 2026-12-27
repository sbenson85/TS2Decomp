#pragma once

#include <cstdint>

#include "gz/cIGZUnknown.h"

class cIGZWin;
struct cGZRect;

// The flat rectangle window class's face (GZWinFlatRect, iid 0xc2afa76f, cGZWinFlatRect's +0xf8 vtable 0xe54dd0).
class cIGZWinFlatRect : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0xc2afa76f;
    static constexpr uint32_t kClassID = 0xc2afa76e; // the window class (cGZWinFlatRect)
    static constexpr uint32_t kBorderLeft = 0x1;        // the style bits slot 12 takes: the borders drawn
    static constexpr uint32_t kBorderTop = 0x2;
    static constexpr uint32_t kBorderRight = 0x4;
    static constexpr uint32_t kBorderBottom = 0x8;
    static constexpr uint32_t kRaised = 0x10;
    static constexpr uint32_t kSunken = 0x20;
    static constexpr uint32_t kNoFill = 0x40;
    // How slot 17 lays the rectangle out in its parent's client area.
    static constexpr uint8_t kFitNone = 0;
    static constexpr uint8_t kFitRight = 3;     // the right edge follows the area's (a divider)
    static constexpr uint8_t kFitBottom = 4;    // the bottom edge follows (a side bar)
    static constexpr uint8_t kFitLeftRight = 5; // left and right edges follow (a title bar)
    virtual cIGZWin *GetWindow() = 0; // 3 (folded 0x5b8509: the object less 0xf8)
    // 4..7 (0x62a5b3, 0x62a5a8, 0x62a587, 0x62a592): cGZWin's slots 119, 120, 116 and 117.
    virtual void SetNativeBackgroundColor(uint32_t native) = 0;                       // 4
    virtual void SetBackgroundColor(uint8_t red, uint8_t green, uint8_t blue) = 0;    // 5
    virtual uint32_t GetNativeBackgroundColor() = 0;                                  // 6
    virtual void GetBackgroundRGB(uint8_t *red, uint8_t *green, uint8_t *blue) = 0;   // 7
    virtual void SetNativeBorderColor(uint32_t native) = 0; // 8 (0x93a8fd): slot 9 with the colour's bytes
    virtual void SetBorderColor(uint8_t red, uint8_t green, uint8_t blue) = 0; // 9 (0x93a829): all four borders
    // 10 (0x93a857): colour `index` (0 left, 1 top, 2 right, 3 bottom; any other ignored) = opaque (r, g, b); the
    // bytes are read from the low byte of each word.
    virtual void SetColor(uint32_t index, uint8_t red, uint8_t green, uint8_t blue) = 0;
    // 11 (0x93a6d2): colour `index` (0..3 as SetColor's) into the three bytes; any other index leaves them.
    virtual void GetColor(uint32_t index, uint8_t *red, uint8_t *green, uint8_t *blue) = 0;
    virtual bool SetStyle(uint32_t bits) = 0; // 12 (0x93aa2d)
    virtual uint8_t GetStyle() = 0;           // 13 (0x93a7e8): the style bits
    virtual bool IsStyleSet(uint32_t mask) = 0; // 14 (0x93a7db)
    virtual void SetNativeBorderColors(uint32_t left, uint32_t top, uint32_t right, uint32_t bottom) = 0;     // 15 (0x93a939)
    virtual void GetNativeBorderColors(uint32_t *left, uint32_t *top, uint32_t *right, uint32_t *bottom) = 0; // 16 (0x93a749)
    // 17 (0x93a478): the edges the fit mode names moved to `area`'s; false for a mode it does not know.
    virtual bool FitToArea(const cGZRect *area) = 0;
    virtual bool SetFitMode(uint8_t mode) = 0; // 18 (0x93ab40)
    virtual uint8_t GetFitMode() = 0;          // 19 (0x93a7ed)
};
