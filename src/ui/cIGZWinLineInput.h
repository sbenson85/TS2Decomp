#pragma once

#include <cstdint>

#include "gz/cIGZUnknown.h"

class cIGZFont;
class cIGZString;
namespace ifaces {
class cIGZWin;
} // namespace ifaces

// The line input window class's face (GZWinLineInput, iid 0x21335c59, 38 slots).
class cIGZWinLineInput : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x21335c59;
    virtual ifaces::cIGZWin *GetWindow() = 0;                                             // 3
    virtual bool SetFont(cIGZFont *font) = 0;                                             // 4
    virtual bool SetColor(uint32_t index, uint32_t color) = 0;                            // 5 (0..2)
    virtual bool SetNormalColor(uint32_t color) = 0;                                      // 6
    virtual bool GetColor(uint32_t index, uint32_t *color) = 0;                           // 7 (0..2)
    virtual bool ResetColor(uint32_t index) = 0;                                          // 8
    virtual bool SetFilled(bool filled) = 0;                                              // 9
    virtual bool IsFilled() = 0;                                                          // 10
    virtual bool SetOutlineStyle(uint32_t style) = 0;                                     // 11 (1 flat, 2 outline3d, 3 outline3dex)
    virtual bool GetOutlineStyle(uint32_t *style) = 0;                                    // 12
    virtual bool SetPrimaryBorderColor(uint32_t color) = 0;                               // 13
    virtual bool SetBorderColor(uint32_t index, uint32_t color) = 0;                      // 14 (0..3)
    virtual bool GetBorderColor(uint32_t index, uint32_t *color) = 0;                     // 15 (0..3)
    virtual bool SetOutlined(bool outlined) = 0;                                          // 16
    virtual bool SetHighlightFillColor(uint32_t color) = 0;                               // 17
    virtual bool GetHighlightFillColor(uint32_t *color) = 0;                              // 18
    virtual bool SetHighlightFillAlpha(float alpha) = 0;                                  // 19
    virtual bool GetHighlightFillAlpha(float *alpha) = 0;                                 // 20
    virtual uint32_t GetText(cIGZString *out) = 0;                                        // 21
    virtual bool SetTextFromChars(const char *text) = 0;                                  // 22
    virtual bool SetText(const cIGZString *text) = 0;                                     // 23
    virtual bool SetTextRef(const cIGZString &text) = 0;                                  // 24
    virtual bool SetCaretPosition(uint32_t position) = 0;                                 // 25
    virtual bool GetCaretPosition(int32_t *position) = 0;                                 // 26
    virtual bool IsEditable() = 0;                                                        // 27
    virtual bool SetEditable(uint32_t editable) = 0;                                      // 28
    virtual bool SetCharLimit(uint32_t limit) = 0;                                        // 29
    virtual bool GetCharLimit(int32_t *limit) = 0;                                        // 30
    virtual bool SetSelection(int32_t start, int32_t length) = 0;                         // 31
    virtual bool GetSelection(int32_t *start, int32_t *length) = 0;                       // 32 (the length is written as a count)
    virtual bool SetGutterRect(int32_t left, int32_t top, int32_t right, int32_t bottom) = 0; // 33
    virtual bool GetGutterRect(int8_t *left, int8_t *top, int8_t *right, int8_t *bottom) = 0; // 34
    virtual bool GetSizeLimits(int32_t *limits) = 0;                                      // 35
    virtual bool SetSound(int32_t index, uint32_t soundId) = 0;                           // 36 (0..2)
    virtual bool PlaySound(int32_t index) = 0;                                            // 37
};
