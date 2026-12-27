#pragma once

#include <cstdint>

#include "gz/cIGZUnknown.h"

class cIGZFont;
class cIGZLegacyImage;
class cIGZString;
class cIGZWinScrollbar2;
class cRZString;
struct cGZRect;

// The text edit window class's face (GZWinTextEdit, iid 0x231a1c57, class 0x231a1c58; 100 slots, vtable 0xe56404).
class cIGZWinTextEdit : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x231a1c57;
    static constexpr uint32_t kClassID = 0x231a1c58;

    virtual bool Activate() = 0;                                                                   // 3 (0x94fec5 -> 0x94fd98)
    virtual bool Teardown() = 0;                                                                   // 4 (0x952415 -> 0x95232f)
    virtual void *GetWindow() = 0;                                                                 // 5 (folded 0x5b8509)
    virtual void SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom) = 0;            // 6 (0x95136d -> 0x951323)
    virtual void GetClientRect(cGZRect *out) = 0;                                                  // 7 (0x94fa6c) eax-ignored: out-param pointer in eax
    virtual cIGZFont *GetFontObject() = 0;                                                         // 8 (folded 0x2309ea)
    virtual void SetFontObject(cIGZUnknown *font) = 0;                                             // 9 (0x95160c)
    virtual bool SetFont(uint32_t font) = 0;                                                       // 10 (0x951693)
    virtual bool GetFont(uint32_t *font) = 0;                                                      // 11 (0x94f385)
    virtual bool SetColor(uint32_t index, uint32_t color) = 0;                                     // 12 (0x95166a)
    virtual bool SetDefaultTextColor(uint32_t color) = 0;                                          // 13 (0x951649)
    virtual bool GetColor(uint32_t index, uint32_t *native) = 0;                                   // 14 (0x94f344)
    virtual bool SetColorRGB(uint32_t index, uint32_t rgb) = 0;                                    // 15 (0x951465)
    virtual bool GetColorRGB(uint32_t index, uint32_t *rgb) = 0;                                   // 16 (0x94f1d0)
    virtual bool ResetColor(uint32_t index) = 0;                                                   // 17 (0x94d3f1)
    virtual void SetCaretColor(uint32_t color) = 0;                                                // 18 (0x9513ee)
    virtual bool GetCaretColor(uint32_t *native) = 0;                                              // 19 (0x94f12d)
    virtual bool SetBackgroundColorValue(uint32_t color) = 0;                                      // 20 (0x9514d5 -> 0x95149c)
    virtual void SetBackgroundColor(uint32_t color) = 0;                                           // 21 (0x9514ca -> 0x951479)
    virtual uint32_t GetHighlightColor() = 0;                                                      // 22 (0x94f39e)
    virtual void SetHighlightColor(uint32_t color) = 0;                                            // 23 (0x9516e0)
    virtual void GetBackgroundImage(cIGZLegacyImage **outImage, bool *outNineSlice) = 0;           // 24 (0x94f112; eax-ignored: out-param scratch pointer)
    virtual void SetBackgroundImage(cIGZLegacyImage *image, bool nineSlice) = 0;                   // 25 (0x951378)
    virtual bool ScrollUp() = 0;                                                                   // 26 (0x950ff6)
    virtual bool ScrollDown() = 0;                                                                 // 27 (0x950fb1)
    virtual bool ScrollToTop() = 0;                                                                // 28 (0x9511ec)
    virtual bool ScrollToBottom() = 0;                                                             // 29 (0x951198)
    virtual bool PageUp() = 0;                                                                     // 30 (0x951083)
    virtual bool PageDown() = 0;                                                                   // 31 (0x951028)
    virtual int32_t GetMaxText() = 0;                                                              // 32 (folded 0x94f848)
    virtual void SetMaxText(uint32_t count) = 0;                                                   // 33 (0x9517ce)
    virtual int32_t GetMaxGlyphs() = 0;                                                            // 34 (folded 0x4190b0)
    virtual void SetMaxGlyphs(uint32_t count) = 0;                                                 // 35 (0x9517c1)
    virtual int32_t GetTopLine() = 0;                                                              // 36 (folded 0x418c40)
    virtual uint32_t GetLineCount() = 0;                                                           // 37 (0x94f83e)
    virtual int32_t GetLineHeight() = 0;                                                           // 38 (folded 0x93d9b2)
    virtual void SetOutlineColor(bool outlined, uint32_t color) = 0;                               // 39 (0x9517db)
    virtual uint32_t GetOutlineColor(uint8_t *outlined, uint32_t *native) = 0;                     // 40 (0x94f84f)
    virtual int32_t GetGutterX() = 0;                                                              // 41 (folded 0x142860)
    virtual void SetGutterX(int32_t x) = 0;                                                        // 42 (0x95229c)
    virtual int32_t GetGutterY() = 0;                                                              // 43 (folded 0x4e5d90)
    virtual void SetGutterY(int32_t y) = 0;                                                        // 44 (0x9522e6)
    virtual void Autofit() = 0;                                                                    // 45 (0x950ebc; eax-ignored: void, leftover eax from tail call)
    virtual void GetTextBuffer(char *outBuf, uint32_t *ioLen) = 0;                                 // 46 (0x94fa47)
    virtual void GetText(cIGZString &out) = 0;                                                     // 47 (folded 0x1c1c61)
    virtual const char *GetInitialValue() = 0;                                                     // 48 (folded 0x1c1c80)
    virtual uint32_t GetTextLength() = 0;                                                          // 49 (folded 0x148ba0)
    virtual bool SetText(const cIGZString *text, bool notify) = 0;                                 // 50 (0x9520c0)
    virtual bool SetTextRaw(const char *text, uint32_t len, bool notify) = 0;                      // 51 (0x9520ed)
    virtual uint32_t InsertTextAtPos(const char *text, uint32_t len, uint32_t line, uint32_t col) = 0; // 52 (0x9502db)
    virtual uint32_t InsertText(const char *text, uint32_t len, uint32_t index) = 0;               // 53 (0x9500d2)
    virtual bool DeleteCharAt(uint32_t index, bool singleChar, cIGZString *deleted) = 0;           // 54 (0x950af1)
    virtual uint32_t DeleteRangePos(uint32_t line1, uint32_t col1, uint32_t line2, uint32_t col2,
                                    cIGZString *deleted) = 0;                                      // 55 (0x950cfe)
    virtual uint32_t DeleteAtPos(uint32_t line, uint32_t col, uint32_t count, cIGZString *deleted) = 0; // 56 (0x950d55)
    virtual uint32_t DeleteRange(uint32_t index, uint32_t count, cIGZString *deleted) = 0;         // 57 (0x950d88)
    virtual uint32_t FindText(const char *needle, uint32_t needleLen, uint32_t startPos, bool forward) = 0; // 58 (0x94d75b)
    virtual bool HasPrompt() = 0;                                                                  // 59 (0x94fa9e)
    virtual bool GetPrompt(cRZString *text) = 0;                                                   // 60 (0x94f9b9)
    virtual void SetPrompt(const cRZString *text, int32_t showNow) = 0;                            // 61 (0x951810)
    virtual void ShowPrompt() = 0;                                                                 // 62 (0x950e5f)
    virtual void PointToIndex(uint32_t *outIndex, int32_t x, int32_t y) = 0;                       // 63 (0x94f5a3) eax-ignored: out-param pointer in eax
    virtual void XToLineCol(uint32_t line, uint32_t *outCol, int32_t x) = 0;                       // 64 (0x94f1e6)
    virtual void PointToLineCol(uint32_t *outLine, uint32_t *outCol, int32_t x, int32_t y) = 0;    // 65 (0x94f69a)
    virtual void LineColToPoint(uint32_t line, uint32_t col, int32_t *outX, int32_t *outY) = 0;    // 66 (0x94f91b)
    virtual void IndexToLineCol(uint32_t *outLine, uint32_t *outCol, uint32_t index) = 0;          // 67 (0x94f60e) eax-ignored: out-param pointer in eax
    virtual bool LineColToIndex(uint32_t line, uint32_t col, uint32_t *outIndex) = 0;              // 68 (0x94f55a)
    virtual uint32_t GetLineLength(uint32_t line) = 0;                                             // 69 (0x94f19f)
    virtual bool SetInsertMode(bool insert) = 0;                                                   // 70 (0x9516ff)
    virtual bool GetInsertMode() = 0;                                                              // 71 (0x94f5de)
    virtual bool SetInsertIndex(uint32_t index) = 0;                                               // 72 (0x95171f)
    virtual bool GetInsertIndex(uint32_t *index) = 0;                                              // 73 (folded 0x94f5e9)
    virtual bool SetInsertPos(int32_t line, int32_t col) = 0;                                      // 74 (0x95175b)
    virtual bool GetInsertPos(int32_t *line, int32_t *col) = 0;                                    // 75 (0x94f5f7)
    virtual void MoveInsertByChars(int32_t delta) = 0;                                             // 76 (0x94fab0)
    virtual void MoveInsertByWords(int32_t delta) = 0;                                             // 77 (0x94fc5f)
    virtual bool SetCaretPeriod(uint32_t period) = 0;                                              // 78 (0x95140d)
    virtual bool GetCaretPeriod(uint32_t *period) = 0;                                             // 79 (0x94f14e)
    virtual bool GetSelection(uint32_t *outStart, uint32_t *outEnd) = 0;                           // 80 (0x94fa30)
    virtual bool SetSelection(uint32_t start, uint32_t end) = 0;                                   // 81 (0x95205b)
    virtual void SetFlagBits(uint32_t mask) = 0;                                                   // 82 (0x95151c)
    virtual void SetFlags(uint32_t flags) = 0;                                                     // 83 (0x951537)
    virtual void ClearFlagBits(uint32_t mask) = 0;                                                 // 84 (0x94d3d7)
    virtual bool IsEditFlagSet(uint32_t mask) = 0;                                                 // 85 (0x9504ec)
    virtual uint32_t GetFlags() = 0;                                                               // 86 (folded 0x254bb0)
    virtual void SetMaxUndo(uint32_t count) = 0;                                                   // 87 (0x9517b4)
    virtual int32_t GetMaxUndo() = 0;                                                              // 88 (folded 0x255140)
    virtual bool Undo() = 0;                                                                       // 89 (0x9525aa)
    virtual bool Redo() = 0;                                                                       // 90 (0x95089f)
    virtual bool GetVScrollImage(cIGZLegacyImage **image, int32_t *rect) = 0;                      // 91 (0x94fa09)
    virtual bool GetHScrollImage(cIGZLegacyImage **image, int32_t *rect) = 0;                      // 92 (0x94f9e2)
    virtual bool SetVScrollImage(cIGZLegacyImage *image, const int32_t *rect) = 0;                 // 93 (0x9519bb)
    virtual bool SetHScrollImage(cIGZLegacyImage *image, const int32_t *rect) = 0;                 // 94 (0x95193f)
    virtual bool SetExternalVScrollbar(cIGZWinScrollbar2 *scrollbar) = 0;                          // 95 (0x951f53)
    virtual bool SetExternalHScrollbar(cIGZWinScrollbar2 *scrollbar) = 0;                          // 96 (0x951837)
    virtual bool IsVScrollbarVisible() = 0;                                                        // 97 (0x950530)
    virtual bool IsHScrollbarVisible() = 0;                                                        // 98 (0x9504f9)
    virtual bool SetSound(uint32_t index, uint32_t soundId) = 0;                                   // 99 (0x9520a3)
};
