#pragma once
#include "gz/cIGZUnknown.h"

#include <cstdint>

class cIGZBuffer;
class cIGZWinProc;
namespace ifaces {
class cIGZWin;
}

// cITSWinProcFillBar (iid 0x6bdf04ba): the +8 face of a bar that shows a value as the filled part of its window, and
// that the player can drag when it is editable.
class cITSWinProcFillBar : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x6bdf04ba;
    static constexpr uint32_t kClassId = 0x4bdf049e;

    enum Orientation : uint32_t { kVertical = 0, kHorizontal = 1 };
    // The end the filled part grows from.
    enum Style : uint32_t { kFromTop = 0, kFromBottom = 1, kFromLeft = 2, kFromRight = 3 };

    // What the bar tells its host window: a command (message 3) with this as the first parameter, the bar's interface as
    // the second and the value as the third.
    enum Notification : uint32_t {
        kValueChanged = 0x2c43a897,      // the third parameter is 0
        kValueOutOfLimits = 0x2d13d3e5,  // the value that was asked for
        kValuePointedAt = 0xedbdd421,    // the value the button was moved to; the value itself is as it was
        kDragEnded = 0x8d26253c,         // the third parameter is 0
    };

    virtual cIGZWinProc *AsWinProc() = 0;                  // slot 3
    virtual void SetOrientation(uint32_t orientation) = 0; // slot 4: an Orientation
    virtual void SetStyle(uint32_t style) = 0;             // slot 5: a Style, one of the orientation's
    virtual void SetMin(int32_t value) = 0;                // slot 6
    virtual void SetMax(int32_t value) = 0;                // slot 7
    // Slot 8. `notify`: the host window is told when the value is out of the limits; `animate`: the bar glides there.
    virtual void SetValue(int32_t value, bool notify, bool animate) = 0;
    virtual void SetUpperLimit(int32_t value) = 0;         // slot 9: values above it count as it; the maximum at most
    virtual void SetLowerLimit(int32_t value) = 0;         // slot 10: values below it count as it; the minimum at least
    virtual void SetChanged(bool changed) = 0;             // slot 11
    virtual void SetEditable(bool editable) = 0;           // slot 12
    // Slot 13: nothing in the step bar. In the gradient bar (0x62628c) not the filled part but the pattern that runs over
    // the bar while it glides; null keeps the one it has.
    virtual void SetFilledImage(cIGZBuffer *image) = 0;
    virtual void SetHostWindow(ifaces::cIGZWin *window) = 0; // slot 14: told of changes; not counted
    virtual int32_t GetValue() = 0;                        // slot 15
    virtual int32_t GetMin() = 0;                          // slot 16
    virtual int32_t GetMax() = 0;                          // slot 17
    virtual int32_t GetUpperLimit() = 0;                   // slot 18
    virtual int32_t GetLowerLimit() = 0;                   // slot 19
    // Slot 20: how long the bar glides, 0 when it cannot; the live mode panel fades the marks of a bar in that time.
    virtual uint32_t GetAnimationTime() = 0;
    virtual bool IsAnimating() = 0;                        // slot 21
    virtual bool IsChanged() = 0;                          // slot 22: by the player, since SetChanged(false)
    virtual bool IsEditable() = 0;                         // slot 23
    virtual ifaces::cIGZWin *GetWindow() = 0;              // slot 24
};

// The bar behind that iid, which shows its value by its colour (src/ui/cTSWinProcGradientFillBar.h): it answers one slot
// more.
class cITSWinProcGradientFillBar : public cITSWinProcFillBar {
public:
    // Slot 25, 0x625a5d: makes the image that the pattern is drawn on, a copy of the bar's shape, when there is none yet:
    // a script without a pattern leaves the bar without it.
    virtual void CopyFilledImage() = 0;
};

// cITSWinProcStepFillBar (iid 0xcc30c503): a fill bar whose filled part grows in steps (src/ui/cTSWinProcStepFillBar.h).
class cITSWinProcStepFillBar : public cITSWinProcFillBar {
public:
    static constexpr uint32_t kIid = 0xcc30c503;
    static constexpr uint32_t kClassId = 0xcc30c4fb;

    enum Flags : uint32_t {
        kShowButton = 0x1,    // the window that marks the value on the bar
        kKeepInLimits = 0x2,  // the button stays within the lower and upper limits
        kClickLowers = 0x4,   // a click on the current value takes the bar one step down
    };

    virtual void SetStep(int32_t step) = 0; // slot 25: how many steps the maximum is cut into, 1 at least
    virtual int32_t GetStep() = 0;          // slot 26
    virtual void SetFlags(uint32_t flags) = 0; // slot 27: replaces all of them
    virtual uint32_t GetFlags() = 0;           // slot 28
    virtual cIGZBuffer *GetImage() = 0;           // slot 29: what the filled part is drawn with; not counted
    virtual bool SetImage(cIGZBuffer *image) = 0; // slot 30, 0x624f68: the window takes its size
};
