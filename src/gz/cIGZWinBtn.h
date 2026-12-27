#pragma once
#include <cstdint>

#include "gz/cIGZUnknown.h"

class cIGZFont;
class cIGZLegacyImage;
class cIGZString;
class cIGZWin;

// cIGZWinBtn: the button's face (GZWinBtn, iid 0x8810; cGZWinBtn's table at +0, 0xe53e14, with two slots of the
// class's own after these 51). Colour indices (slots 22 to 26) run 0 to 5: text and shadow colour pairs for normal,
// mouse over and disabled. Every slot answers true unless its comment says otherwise.
//
// Slots 47 to 50 are the button's id and caption; they are named SetButtonID / GetButtonID / GetButtonCaption here
// because cIGZWin's slots of those names (78, 79, 89) are other functions on a button (a different return type, or not
// overridden). Slot 49 is cIGZWin's SetCaption itself (the button overrides slot 90 with the same body).
class cIGZWinBtn : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x8810;

    // Style bits (slots 4, 5).
    static constexpr uint32_t kStyleOn = 0x1;            // checked
    static constexpr uint32_t kStyleToggleOnPress = 0x2; // toggles (or clicks) on the press, not the release
    static constexpr uint32_t kStyleCaption = 0x4;       // the caption is shown
    static constexpr uint32_t kStyleNoBevel = 0x10;
    static constexpr uint32_t kStyleSizeToFit = 0x20;
    static constexpr uint32_t kStyleWrap = 0x40;         // the caption wraps
    static constexpr uint32_t kStyleShiftPressed = 0x80; // the caption moves a pixel while pressed
    static constexpr uint32_t kStyleTooltip = 0x100;
    static constexpr uint32_t kStyleTooltipFlag1 = 0x200;
    static constexpr uint32_t kStyleTooltipFlag2 = 0x400;
    static constexpr uint32_t kStyleToggles = 0x800;     // a click toggles the on state (else it is a plain click)
    static constexpr uint32_t kStylePressed = 0x1000;
    static constexpr uint32_t kStyleMouseOver = 0x2000;
    static constexpr uint32_t kStyleKeyHeld = 0x4000;
    static constexpr uint32_t kStyleRedraw = 0x1000000;  // only redraws when changed
    static constexpr uint32_t kStyleTracking = 0x10000000; // the pressed state follows the mouse while captured

    // Tooltip flags (slots 38, 39): the tooltip request's flags. Styles 0x200 / 0x400 add the first two.
    static constexpr uint32_t kTooltipFlag1 = 0x1;
    static constexpr uint32_t kTooltipFlag2 = 0x2;
    static constexpr uint32_t kTooltipAtOffset = 0x10000; // at the tooltip offset in the window, not over its area

    virtual cIGZWin *GetWindow() = 0;                                 // 3: the window
    virtual bool IsStyleSet(uint32_t mask) = 0;                       // 4: any bit of `mask`
    virtual bool SetStyle(uint32_t mask, uint32_t on) = 0;            // 5: `on`'s low byte; posts a change message
    virtual bool SetOn() = 0;                                         // 6
    virtual bool SetOff() = 0;                                        // 7
    virtual bool IsOn() = 0;                                          // 8
    virtual bool SetOnState(uint32_t on) = 0;                         // 9
    virtual bool IsChecked() = 0;                                     // 10: as slot 8 (the same body)
    virtual uint32_t GetType() = 0;                                   // 11: 1 plain, 2 / 3 four images, 4 check box
    // 12: the type, the image and one state's source rect (null: the image's whole width over the states).
    virtual bool SetImage(uint32_t type, cIGZLegacyImage *image, const int32_t *rect) = 0;
    virtual bool SetType(uint32_t type) = 0;                          // 13: slot 12 again with the full source rect
    virtual int32_t GetImageWidth() = 0;                              // 14: one state's
    virtual int32_t GetImageHeight() = 0;                             // 15
    virtual bool GetImageRect(int32_t *rect) = 0;                     // 16: one state's source rect
    virtual bool SetImageResource(cIGZLegacyImage *image) = 0;        // 17: slot 12 with the type kept
    virtual bool GetImage(cIGZLegacyImage **image) = 0;               // 18: not counted
    virtual bool SetFont(cIGZFont *font) = 0;                         // 19: fills the unset colours from the font
    virtual bool SetFontID(uint32_t id) = 0;                          // 20
    virtual bool GetFontID(uint32_t *id) = 0;                         // 21: false (nothing written) when 0
    virtual bool SetColorRGB(uint32_t index, uint32_t rgb) = 0;       // 22
    virtual bool SetColor(uint32_t index, int32_t color) = 0;         // 23: a native colour
    virtual bool GetColorRGB(uint32_t index, uint32_t *rgb) = 0;      // 24: false when unset
    virtual bool GetColor(uint32_t index, int32_t *color) = 0;        // 25: false when unset
    virtual bool ResetColor(uint32_t index) = 0;                      // 26
    virtual bool SetAlignment(uint32_t alignment) = 0;                // 27: 0 centre, 1 left, 2 right
    virtual bool GetAlignment(uint32_t *alignment) = 0;               // 28
    virtual bool SetMargins(uint8_t left, uint8_t top, uint8_t right, uint8_t bottom) = 0; // 29
    virtual bool SetMargins2(uint32_t horizontal, uint32_t vertical) = 0; // 30: slot 29 (h, v, h, v)
    virtual bool GetMargins(uint32_t *left, uint32_t *top, uint32_t *right, uint32_t *bottom) = 0; // 31
    virtual bool GetMargins2(uint32_t *left, uint32_t *top) = 0;      // 32
    virtual bool SizeToFit() = 0;                                     // 33: slot 34's least size
    virtual bool GetSizeLimits(int32_t *limits) = 0;                  // 34: least width, height, most width, height
    virtual bool SetTooltip(const cIGZString *text) = 0;              // 35: empty clears it
    virtual bool GetTooltip(cIGZString *text) = 0;                    // 36
    virtual bool ClearTooltip() = 0;                                  // 37
    virtual bool SetTooltipFlags(uint32_t flags) = 0;                 // 38
    virtual bool GetTooltipFlags(uint32_t *flags) = 0;                // 39
    virtual bool SetTooltipOffset(int16_t x, int16_t y) = 0;          // 40
    virtual bool GetTooltipOffset(int32_t *x, int32_t *y) = 0;        // 41
    virtual bool SetTooltipColor(uint32_t index, uint8_t r, uint8_t g, uint8_t b) = 0;    // 42
    virtual bool GetTooltipColor(uint32_t index, uint8_t *r, uint8_t *g, uint8_t *b) = 0; // 43
    // 44: flashes `count` times (-1 forever) every `interval` ms; the timer's start result.
    virtual bool Flash(int32_t count, uint32_t interval) = 0;
    virtual bool SetSound(uint32_t index, uint32_t sound) = 0;        // 45: 0 pressed, 1 released, 2 clicked
    virtual uint32_t GetSound(uint32_t index) = 0;                    // 46
    virtual uint32_t SetButtonID(uint32_t id) = 0;                    // 47: the window's id; returns it
    virtual uint32_t GetButtonID() = 0;                               // 48: the window's id
    virtual bool SetCaption(const cIGZString *caption) = 0;           // 49: cIGZWin slot 90 as well
    virtual cIGZString *GetButtonCaption() = 0;                       // 50: the window's caption (not counted)
};
