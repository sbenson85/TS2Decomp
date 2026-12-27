#pragma once
#include <cstdint>

#include "gz/cIGZUnknown.h"

class cIGZFont;
class cIGZString;
class cIGZWin;

// cIGZWinText: the text label window's face (GZWinText, iid 0x212cdc1f; cGZWinText's table at +0xf8, 0xe55fac, 29
// slots). Colours are RGB words; the "colour" slots (9, 10, 12, 13) take and give the window's native colour
// (cIGZWin slots 143 / 144 convert). Index 0 is the text colour, 1 the shadow colour. Every slot answers true unless
// its comment says otherwise.
class cIGZWinText : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x212cdc1f;

    // Style bits (slots 6, 7).
    static constexpr uint32_t kStyleNotify = 0x1;         // mouse messages are passed on to the parent
    static constexpr uint32_t kStyleWrap = 0x2;           // the caption wraps to the window's width
    static constexpr uint32_t kStyleFill = 0x4;           // the background is filled (an opaque label)
    static constexpr uint32_t kStyleFrame = 0x8;          // a frame is drawn (slot 27's colour)
    static constexpr uint32_t kStyleFontColors = 0x10000000; // both colours are the font's own (slot 8 keeps it)

    // Alignments (slot 21, 0..8): the horizontal text format is alignment / 3, the vertical placement alignment % 3
    // (top, centre, bottom).
    static constexpr uint32_t kAlignCenter = 0x4;         // an align attribute of `center` (0xf008) is stored as 4
    static constexpr uint32_t kAlignMax = 8;

    virtual cIGZWin *GetWindow() = 0;                          // 3: the window (folded 0x5b8509: this less the face)
    virtual bool SetCaption(const cIGZString *caption) = 0;    // 4: cIGZWin slot 90's
    virtual bool SizeToText(bool wrapToContent, bool splitLines) = 0; // 5: the window sized to the measured caption
    virtual bool IsStyleSet(uint32_t mask) = 0;                // 6: any of `mask`'s style bits
    virtual bool SetStyle(uint32_t mask, bool on) = 0;         // 7
    virtual bool SetColorRGB(uint32_t index, uint32_t rgb) = 0; // 8: false for an index past 1
    virtual bool SetColor(uint32_t index, uint32_t color) = 0; // 9: slot 8 with the colour's RGB
    virtual bool SetTextColor(uint32_t color) = 0;             // 10: slot 9 (0, color)
    virtual bool GetColorRGB(uint32_t index, uint32_t *rgb) = 0; // 11: false for an unset colour or an index past 1
    virtual bool GetColor(uint32_t index, uint32_t *color) = 0; // 12: as slot 11, the native colour
    virtual bool GetTextColor(uint32_t *color) = 0;            // 13: slot 12 (0, color)
    virtual bool ResetColor(uint32_t index) = 0;               // 14: the font's colour; false for an index past 1
    virtual bool ResetTextColor() = 0;                         // 15: slot 14 (0)
    virtual bool SetFill(bool on) = 0;                         // 16: slot 7 (kStyleFill, on)
    virtual bool IsFilled() = 0;                               // 17: slot 6 (kStyleFill)
    virtual bool SetFont(cIGZFont *font) = 0;                  // 18: counted
    virtual bool SetFontID(uint32_t id) = 0;                   // 19: loaded now if the window is active
    virtual bool GetFontID(uint32_t *id) = 0;                  // 20: false without one
    virtual bool SetAlignment(uint32_t alignment) = 0;         // 21: false past kAlignMax
    virtual bool GetAlignment(uint32_t *alignment) = 0;        // 22
    virtual bool SetMargins(int32_t x, int32_t y) = 0;         // 23: kept as signed bytes
    virtual bool GetMargins(int8_t *x, int8_t *y) = 0;         // 24
    virtual bool SetExtra(int32_t a, int32_t b) = 0;           // 25: two signed bytes no code of the class reads
    virtual bool GetExtra(int8_t *a, int8_t *b) = 0;           // 26
    virtual uint32_t SetFrame(bool on, uint32_t color) = 0;    // 27: returns the colour
    virtual uint32_t *GetFrame(uint8_t *on, uint32_t *color) = 0; // 28: returns `color`
};
