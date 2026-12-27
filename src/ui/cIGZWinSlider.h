#pragma once

#include <cstdint>

#include "gz/cIGZUnknown.h"

class cIGZLegacyImage;

// The slider window class's face (GZWinSlider, iid 0x21325207, cGZWinSlider's +0xf8 vtable 0xe5761c, 14 slots).
class cIGZWinSlider : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x21325207;
    virtual void *GetWindow() = 0;                                             // 3 (folded 0x5b8509)
    virtual int32_t GetValue() = 0;                                            // 4 (0x957fa3)
    virtual bool SetValue(int32_t value) = 0;                                  // 5 (0x958268)
    virtual void SetMin(int32_t value) = 0;                                    // 6 (0x9581b4)
    virtual int32_t GetMin() = 0;                                              // 7 (folded 0x46390)
    virtual void SetMax(int32_t value) = 0;                                    // 8 (0x95818e)
    virtual int32_t GetMax() = 0;                                              // 9 (folded 0x145770)
    virtual void SetDirection(uint32_t direction) = 0;                         // 10 (folded 0x1489e0)
    virtual void GetDirection(uint32_t *direction) = 0; // 11 (0x957f20) eax-ignored: callers (e.g. legacy script writer) ignore eax
    virtual bool SetImage(cIGZLegacyImage *image, const int32_t *rect) = 0;    // 12 (0x958082): rect null for the whole image
    virtual bool GetImage(cIGZLegacyImage **image, int32_t *rect) = 0;         // 13 (0x957f2c): image pointer and tile rect
};
