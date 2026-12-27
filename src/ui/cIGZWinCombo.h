#pragma once

#include <cstdint>

#include "gz/cIGZUnknown.h"

class cIGZLegacyImage;
class cIGZString;
class cIGZWin;
class cIGZWinTextEdit;
struct cGZRect;

// The combo box window class's face (GZWinCombo, iid 0x412ce496, cGZWinCombo's +0xf8 vtable 0xe57278, 51 slots).
class cIGZWinCombo : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x412ce496;
    static constexpr uint32_t kClassID = 0x0000059b;
    virtual cIGZWin *GetWindow() = 0;                                                    // 3 (folded 0x5b8509)
    virtual cIGZWinTextEdit *GetTextEdit() = 0;                                          // 4 (folded 0x2b5b00)
    virtual cIGZWinTextEdit *GetOrCreateTextEdit() = 0;                                  // 5 (0x956b29)
    virtual void SetComboFlagBits(uint32_t mask) = 0;                                    // 6 (0x95724c)
    virtual void SetComboFlags(uint32_t flags) = 0;                                      // 7 (0x957264)
    virtual void ClearComboFlagBits(uint32_t mask) = 0;                                  // 8 (0x956721)
    virtual bool IsComboFlagSet(uint32_t mask) = 0;                                      // 9 (folded 0x938824)
    virtual uint32_t GetComboFlags() = 0;                                                // 10 (folded 0x147a30)
    virtual void SetFontObject(cIGZUnknown *font) = 0;                                   // 11 (0x95727f)
    virtual bool GetFont(uint32_t *font) = 0;                                            // 12 (0x956994)
    virtual bool SetFont(uint32_t font) = 0;                                             // 13 (0x9572d9)
    virtual bool SetColorRGB(uint32_t index, uint32_t rgb) = 0;                          // 14 (0x956fc7)
    virtual bool GetColorRGB(uint32_t index, uint32_t *rgb) = 0;                         // 15 (0x9568b5)
    virtual bool ResetColorRGB(uint32_t index) = 0;                                      // 16 (0x95670c)
    virtual bool IsEditable() = 0;                                                       // 17 (folded 0x78e3d0)
    virtual bool SetEditable(bool editable) = 0;                                         // 18 (0x957159)
    virtual bool RemoveElementAt(int32_t index) = 0;                                     // 19 (0x956e3a)
    virtual bool RemoveElement(const cIGZString *text) = 0;                              // 20 (0x956e0b)
    virtual bool RemoveElements(int32_t startIndex, uint32_t count) = 0;                 // 21 (0x956e94)
    virtual void ClearElements() = 0;                                                    // 22 (0x956ded)
    virtual bool AddElement(const cIGZString *text, int32_t position, uint32_t data) = 0; // 23 (0x956cfd)
    virtual bool SetInitialSelection(int32_t index, bool notify) = 0;                    // 24 (0x957352)
    virtual bool GetSelection(int32_t *outIndex, cIGZString *outText) = 0;               // 25 (0x956ab0)
    virtual int32_t GetInitialSelection() = 0;                                           // 26 (folded 0x149cf0)
    virtual bool GetElementWithData(int32_t index, cIGZString *outText, uint32_t *outData) = 0; // 27 (0x956af3)
    virtual bool GetElement(int32_t index, cIGZString *text) = 0;                        // 28 (0x956aca)
    virtual bool FindElement(int32_t *outIndex, const cIGZString *text) = 0;             // 29 (0x956a0c)
    virtual bool FindElementByData(int32_t *outIndex, uint32_t data) = 0;                // 30 (0x9569e0)
    virtual bool GetElementCount(int32_t *outCount) = 0;                                 // 31 (folded 0x95692a)
    virtual bool SetArrowImage(cIGZLegacyImage *image, const int32_t *rect) = 0;         // 32 (0x957058)
    virtual bool GetArrowImage(cIGZLegacyImage **image, int32_t *rect) = 0;              // 33 (0x9568d4)
    virtual bool SetArrowColor(uint32_t color) = 0;                                      // 34 (0x957137)
    virtual bool GetArrowColor(uint32_t *color) = 0;                                     // 35 (0x956919)
    virtual bool SetButtonGutter(uint32_t gutter) = 0;                                   // 36 (0x956f93)
    virtual bool GetButtonGutter(int8_t *gutter) = 0;                                    // 37 (0x9568a7)
    virtual bool SetGutters(int32_t x, int32_t y) = 0;                                   // 38 (0x95740f)
    virtual bool GetGutters(int8_t *x, int8_t *y) = 0;                                   // 39 (0x956b5b)
    virtual bool GetSizeLimits(cGZRect *outLimits) = 0;                                  // 40 (0x956a4e)
    virtual bool SetColor(uint32_t index, uint32_t color) = 0;                           // 41 (0x9572b0)
    virtual bool GetColor(uint32_t index, uint32_t *color) = 0;                          // 42 (0x956966)
    virtual uint32_t GetColorNative(uint32_t index) = 0;                                 // 43 (0x956949)
    virtual bool ResetColor(uint32_t index) = 0;                                         // 44 (=slot 16, 0x95670c)
    virtual bool SetHighlightColor(uint32_t color) = 0;                                  // 45 (0x957324)
    virtual bool GetHighlightColor(uint32_t *color) = 0;                                 // 46 (0x9569aa)
    virtual bool SetAlpha(float alpha) = 0;                                              // 47 (0x957335)
    virtual bool GetAlpha(float *alpha) = 0;                                             // 48 (0x9569bb)
    virtual bool SetOutlineColor(uint32_t color) = 0;                                    // 49 (0x957148)
    virtual bool GetOutlineColor(uint32_t *color) = 0;                                   // 50 (0x956938)
};
