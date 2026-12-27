#pragma once

#include <cstdint>

#include "gz/cIGZUnknown.h"

class cIGZFont;
class cIGZLegacyImage;
class cRZString;
namespace ifaces {
class cIGZWin;
} // namespace ifaces

// One option of an option group (what the group's slot 27 hands out, counted): slot 3 gives its window.
class cIGZWinOptionItem : public cIGZUnknown {
public:
    virtual ifaces::cIGZWin *GetWindow() = 0; // 3
};

// The option group window class's face (GZWinOptGrp, iid 0xa1336cc0; the attribute names are RegisterOptGrp's).
class cIGZWinOptGrp : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0xa1336cc0;
    static constexpr uint32_t kFlagMainCaption = 0x1; // slot 5's masks: maincaption, itemcaption, drawfill, outline
    static constexpr uint32_t kFlagItemCaption = 0x2;
    static constexpr uint32_t kFlagDrawFill = 0x4;
    static constexpr uint32_t kFlagOutline = 0x8;
    virtual ifaces::cIGZWin *GetWindow() = 0;                                 // 3 (folded 0x5b8509)
    virtual bool IsFlagSet(uint32_t mask) = 0;                                // 4 (thunk 0x95b544 -> 0x936a5c)
    virtual bool SetFlag(uint32_t mask, bool on) = 0;                         // 5 (thunk 0x95bbc8 -> 0x95c4d1)
    virtual bool SetGutters(int32_t x, int32_t y) = 0;                        // 6 (0x95bb00)
    virtual bool GetGutters(int32_t *x, int32_t *y) = 0;                      // 7 (0x95b4e5)
    virtual bool SetLabelFont(cIGZFont *font) = 0;                            // 8 (0x95bb1b, labelfont)
    virtual bool SetButtonFont(cIGZFont *font) = 0;                           // 9 (0x95b963, buttonfont)
    virtual bool GetLabelFontId(uint32_t *fontId) = 0;                        // 10 (0x95b4fe)
    virtual bool SetLabelFontId(uint32_t fontId) = 0;                         // 11 (0x95bb95)
    virtual bool GetButtonFontId(uint32_t *fontId) = 0;                       // 12 (0x95b453)
    virtual bool SetButtonFontId(uint32_t fontId) = 0;                        // 13 (0x95b9a6)
    // 14: colour `index` (0 label normal, 1 label disabled, 2 button normal, 3 button hilited, 4 button disabled, 5..8 outline).
    virtual bool SetColor(uint32_t index, uint32_t color) = 0;                // 14 (0x95bad9)
    virtual bool GetColor(uint32_t index, uint32_t *native) = 0;              // 15 (0x95b4b2)
    virtual bool GetColorRGB(uint32_t index, uint32_t *rgb) = 0;              // 16 (0x95b48e)
    virtual bool GetColorRGBValue(uint32_t index, uint32_t *rgb) = 0;         // 17 (0x95b461)
    virtual bool SetColorRGB(uint32_t index, uint32_t rgb) = 0;               // 18 (0x95ba37)
    virtual bool SetColorRGBValue(uint32_t index, uint32_t rgb) = 0;          // 19 (0x95ba22)
    virtual bool ResetColor(uint32_t index) = 0;                              // 20 (0x95b269)
    virtual int32_t GetInitialSelection() = 0;                                // 21 (folded 0x148ba0)
    virtual bool SetInitialSelection(uint32_t index) = 0;                     // 22 (0x95bc1c)
    // 23: one `option` attribute's option: its id, label, unused arg, image (or null) and image rectangle.
    virtual bool AddOption(int32_t first, const cRZString *label, int32_t second, cIGZLegacyImage *image,
                           const int32_t *rect) = 0;                          // 23 (0x95b61e)
    virtual bool RemoveOption(int32_t optionId) = 0;                          // 24 (0x95b759)
    virtual bool MoveOption(int32_t first, int32_t x, int32_t y) = 0;         // 25 (0x95b7a7, optionmoveto)
    virtual bool SetOptionSize(int32_t first, int32_t x, int32_t y) = 0;      // 26 (0x95b7e8, optionsetsize)
    virtual bool GetOption(int32_t first, cIGZWinOptionItem **option) = 0;    // 27 (0x95b526, counted)
    virtual bool SetBackImage(cIGZLegacyImage *image) = 0;                    // 28 (0x95b93a, backimage)
    // 29: the four outline colours, in the order the outline attribute (0x40c) gives them.
    virtual bool SetOutlineColors(uint32_t first, uint32_t second, uint32_t third, uint32_t fourth) = 0; // 29 (0x95bbd3)
    virtual bool GetOutlineColors(uint32_t *first, uint32_t *second, uint32_t *third, uint32_t *fourth) = 0; // 30 (0x95b54f)
    // Stores +0x100, which nothing in the group reads, and returns true.
    virtual bool SetUnidentified100(uint32_t value) = 0;                      // 31 (folded 0x1eefc0)
    virtual bool SizeToFit() = 0;                                             // 32 (0x95b235)
    // Slots 33 and 34 do nothing and return false (folded 0x18a7a0, ret 4).
    virtual bool UnidentifiedSlot33(uint32_t arg) = 0;                        // 33 (folded 0x18a7a0)
    virtual bool UnidentifiedSlot34(uint32_t arg) = 0;                        // 34 (folded 0x18a7a0)
    virtual bool GetSizeLimits(int32_t *limits) = 0;                          // 35 (0x95b50c)
    virtual void SetAutofill(uint32_t type, uint32_t size) = 0;               // 36 (0x95b920, autofilltype: 0 auto, 1 manual)
    virtual bool GetAutofill(uint32_t *type, uint32_t *size) = 0;             // 37 (0x95b43c)
};
