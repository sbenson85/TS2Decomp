#pragma once
#include <cstdint>

#include "gz/cIGZUnknown.h"

class cIGZLegacyImage;
class cIGZWin;

// cIGZWinScrollbar2: the scroll bar's face (GZWinScrollbar2, iid 0x4b42da53; cGZWinScrollbar2's table at +0xf8,
// 0xe57ca4, 26 slots). The value runs from the minimum to the maximum less the visible range (the page). A setter's
// `notify` sends the parent the value-changed message when the value moves. Every slot answers true unless its comment
// says otherwise.
class cIGZWinScrollbar2 : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x4b42da53;

    virtual cIGZWin *GetWindow() = 0;                           // 3: the window (folded 0x5b8509: this less the face)
    virtual bool SetVertical(uint32_t vertical) = 0;            // 4: 0 horizontal (see the class for 1)
    virtual bool GetVertical(uint32_t *vertical) = 0;           // 5: a whole word, 0 horizontal
    virtual bool SetValue(int32_t value, bool notify) = 0;      // 6: clamped to the range
    virtual bool GetValue(int32_t *value) = 0;                  // 7
    virtual int32_t Value() = 0;                                // 8 (folded getter)
    virtual bool SetMinValue(int32_t value, bool notify) = 0;   // 9: the value clamped again (slot 6)
    virtual bool GetMinValue(int32_t *value) = 0;               // 10
    virtual bool SetMaxValue(int32_t value, bool notify) = 0;   // 11: the value clamped again (slot 6)
    virtual bool GetMaxValue(int32_t *value) = 0;               // 12
    virtual bool SetVisibleRange(int32_t value, bool notify) = 0; // 13: the page size (at least 0); slot 6 again
    virtual bool GetVisibleRange(int32_t *value) = 0;           // 14
    virtual bool SetPageOverlap(int32_t value) = 0;             // 15: a page jump is the page less this (at least 0)
    virtual bool GetPageOverlap(int32_t *value) = 0;            // 16
    virtual bool SetIncrement(int32_t value) = 0;               // 17: an arrow's step (at least 0)
    virtual bool GetIncrement(int32_t *value) = 0;              // 18
    virtual bool SetArrowsImage(cIGZLegacyImage *image) = 0;    // 19: counted; null clears (both arrows, four states)
    virtual cIGZLegacyImage *GetArrowsImage() = 0;              // 20 (folded getter, not counted)
    virtual bool SetContainerImage(cIGZLegacyImage *image) = 0; // 21: the track
    virtual cIGZLegacyImage *GetContainerImage() = 0;           // 22
    virtual bool SetThumbImage(cIGZLegacyImage *image) = 0;     // 23
    virtual cIGZLegacyImage *GetThumbImage() = 0;               // 24
    virtual bool GetMinSize(int32_t *size) = 0;                 // 25: width then height (0: any)
};
