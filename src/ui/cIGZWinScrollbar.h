#pragma once

#include <cstdint>

#include "gz/cIGZUnknown.h"

class cIGZLegacyImage;
class cIGZWinSlider;

// The scroll bar window class's face (GZWinScrollbar, iid 0x61325a2d, cGZWinScrollbar's +0x144 vtable 0xe57994, 20 slots).
class cIGZWinScrollbar : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x61325a2d;
    static constexpr uint32_t kClassID = 0x61325a2e;
    static constexpr uint32_t kHorizontal = 1; // the directions the script names
    static constexpr uint32_t kVertical = 2;
    virtual void *GetWindow() = 0;                                                       // 3 (folded 0x5b8509)
    virtual cIGZWinSlider *GetSlider() = 0;                                              // 4 (0x958777): the inner slider bar
    virtual bool SetValue(int32_t value) = 0;                                            // 5 (0x958268)
    virtual int32_t GetValue() = 0;                                                      // 6 (0x957fa3)
    virtual bool SetRange(int32_t low, int32_t high) = 0;                                // 7 (0x959099)
    virtual bool GetRange(int32_t *low, int32_t *high) = 0;                              // 8 (0x958c63)
    virtual bool SetDirection(uint32_t direction) = 0;                                   // 9 (0x9590b9)
    virtual uint32_t GetDirection() = 0;                                                 // 10 (0x958d09)
    virtual bool SetPageSize(uint32_t size) = 0;                                         // 11 (0x9590e7)
    virtual uint32_t GetPageSize() = 0;                                                  // 12 (0x958d26)
    virtual bool SetLineSize(uint32_t size) = 0;                                         // 13 (0x95906d)
    virtual uint32_t GetLineSize() = 0;                                                  // 14 (0x958c4e)
    virtual void SetLinePageCount(int32_t lines, int32_t pages) = 0;                     // 15 (0x95903b)
    virtual void GetLinePageCount(int32_t *lines, int32_t *pages) = 0; // 16 (0x958c39) eax-ignored: scratch pages pointer in eax; caller WriteScrollbarAttributes ignores it
    virtual bool SetImage(const int32_t *rect, cIGZLegacyImage *image, int32_t flag) = 0; // 17 (0x958e25)
    virtual bool GetImage(int32_t *rect, cIGZLegacyImage **image, int32_t *flag) = 0;    // 18 (0x958c11)
    virtual bool GetSizeLimits(int32_t *outLimits) = 0;                                  // 19 (0x958c7a)
};
