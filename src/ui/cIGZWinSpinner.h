#pragma once

#include <cstdint>

#include "gz/cIGZUnknown.h"

class cIGZFont;
class cIGZLegacyImage;

// The spinner window class's face (GZWinSpinner, iid 0x612ce0c3; 35 slots, 0xe58324).
class cIGZWinSpinner : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x612ce0c3;
    static constexpr uint32_t kFlagOutline = 0x1;              // slot 6's masks: outline (0xf019), fill (0xf00d),
    static constexpr uint32_t kFlagFill = 0x2;                 // the three autonumber flags, and custom image rect
    static constexpr uint32_t kFlagAutoNumber = 0x1000;
    static constexpr uint32_t kFlagAutoNumberComma = 0x2000;
    static constexpr uint32_t kFlagAutoNumberCurrency = 0x4000;
    static constexpr uint32_t kFlagUseImageRect = 0x8000;
    virtual void *GetWindow() = 0;                                                               // 3
    virtual bool SetDigits(uint32_t side) = 0;                                                   // 4 (0 none, 1 left, 2 right)
    virtual bool GetDigits(uint32_t *side) = 0;                                                  // 5
    virtual bool SetFlag(uint32_t mask, bool on) = 0;                                            // 6
    virtual bool IsFlagSet(uint32_t mask) = 0;                                                   // 7
    virtual int32_t GetValue() = 0;                                                              // 8
    virtual bool SetValue(int32_t value) = 0;                                                    // 9
    virtual bool SetRange(int32_t low, int32_t high) = 0;                                        // 10 (minmax)
    virtual bool GetRange(int32_t *low, int32_t *high) = 0;                                      // 11
    virtual bool SetStepSize(int32_t step) = 0;                                                  // 12
    virtual bool GetStepSize(int32_t *step) = 0;                                                 // 13
    virtual bool SetImage(cIGZLegacyImage *image, const int32_t *rect) = 0;                      // 14 (rect may be null)
    virtual bool SetImageOnly(cIGZLegacyImage *image) = 0;                                       // 15 (keeps kFlagUseImageRect / rect)
    virtual bool GetImage(cIGZLegacyImage **image) = 0;                                          // 16
    virtual bool SetImageRect(const int32_t *rect) = 0;                                          // 17
    virtual bool GetImageRect(int32_t *rect) = 0;                                                // 18
    virtual bool SetFont(cIGZFont *font) = 0;                                                    // 19
    virtual bool SetFontId(uint32_t fontId) = 0;                                                 // 20
    virtual bool GetFontId(uint32_t *fontId) = 0;                                                // 21
    virtual bool SetColorRGB(uint32_t index, uint32_t rgb) = 0;                                  // 22 (0 normal, 1 hover, 2 disabled)
    virtual bool SetColor(uint32_t index, uint32_t color) = 0;                                   // 23 (native color -> RGB)
    virtual bool GetColorRGB(uint32_t index, uint32_t *rgb) = 0;                                 // 24
    virtual bool GetColor(uint32_t index, uint32_t *color) = 0;                                  // 25 (RGB -> native color)
    virtual bool ClearColor(uint32_t index) = 0;                                                 // 26 (calls SetColor(index, 0xdeadbeef))
    virtual bool SetAlign(uint32_t align) = 0;                                                   // 27 (0 left, 1 centre, 2 right)
    virtual bool GetAlign(uint32_t *align) = 0;                                                  // 28
    virtual bool SetGutters(int32_t x, int32_t y) = 0;                                           // 29
    virtual bool GetGutters(uint8_t *x, uint8_t *y) = 0;                                         // 30
    // 31: the four outline colours (left, top, right, bottom, in the order of the outline attributes' ids 0x1007,
    // 0x1008, 0x1009, 0x100a).
    virtual bool SetOutlineColors(uint32_t left, uint32_t top, uint32_t right, uint32_t bottom) = 0;
    // 32: the four outline colours into four words.
    virtual bool GetOutlineColors(uint32_t *left, uint32_t *top, uint32_t *right, uint32_t *bottom) = 0;
    virtual bool SetOutlineColorRGB(uint32_t side, const uint32_t *rgb) = 0;                     // 33
    virtual bool GetOutlineColorRGB(uint32_t side, uint32_t *rgb) = 0;                           // 34
};
