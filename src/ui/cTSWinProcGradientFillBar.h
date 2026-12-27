#pragma once
#include "game/owned.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZStopwatch.h"
#include "rz/cRZWinProc4.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cIGZWinMessageFilter.h"
#include "ui/cITSWinProcFillBar.h"
#include "ui/cTSUIPropertyTable.h"

#include <cstddef>
#include <cstdint>

#pragma warning(push)
#pragma warning(disable : 4324) // padded for the stopwatches, which the game keeps on 8 bytes

// cTSWinProcGradientFillBar (COM class 0x4bdf049e, 0xc0 bytes; RVAs 1.18.0.187): the window procedure of a bar whose
// colour changes with its value, as the motives, the aspiration and the dating score. The whole bar is drawn with one
// line of a gradient picture, the one at the value's place, and cut to the bar's shape. While the value glides to a new
// one a pattern runs over the bar instead. Two buttons, when the script has them, take the value a pixel up or down, and
// go on doing so while they are held.
//   +0x00 cRZWinProc4 (the game's vtable 0xde2570, 25 slots)
//   +0x08 cITSWinProcGradientFillBar (0xde25d8, 26 slots)
//   +0x0c cIGZWinMessageFilter (0xde2644, 4 slots): hung on the two buttons
//
// A real class. Its constructor and factory are hooked, so nothing reaches the game's own tables.
class cTSWinProcGradientFillBar : public cRZWinProc4, public cITSWinProcGradientFillBar, public cIGZWinMessageFilter {
public:
    static constexpr uint32_t kSize = 0xc0;
    static constexpr uint32_t kOriginalVTable = 0xde2570;
    static constexpr uint32_t kOriginalBarVTable = 0xde25d8;
    static constexpr uint32_t kOriginalFilterVTable = 0xde2644;

    static constexpr uint32_t kIid = 0x8cb60e2d; // also answered with the cITSWinProcGradientFillBar face

    // The windows of the bar's script.
    enum Control : uint32_t {
        kLessButton = 1,
        kMoreButton = 2,
        kBar = 3, // its picture is the bar's shape
        kGradient = 4,
        kPattern = 5,
        kProperties = 6, // its children's captions are the bar's properties
    };

    static const void *OwnVTable();
    static const void *OwnBarVTable();
    static const void *OwnFilterVTable();

    static cITSWinProcGradientFillBar *__cdecl Create(); // 0x625aeb, the COM factory

    cTSWinProcGradientFillBar();                    // 0x625889
    ~cTSWinProcGradientFillBar() noexcept override; // 0x625957 (deleting: 0x625a3b)

    // cIGZUnknown (every face)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x625b9a
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override;         // slot 3, 0x625aa2
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;            // slot 6, 0x626698: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;            // slot 7, 0x626988: detached
    bool OnMouseDown(ifaces::cIGZWin *window, int32_t x, int32_t y, uint32_t keys) override; // slot 17, 0x626a2f
    bool OnMouseMove(ifaces::cIGZWin *window, int32_t x, int32_t y, uint32_t keys) override; // slot 19, 0x626aeb
    bool OnMouseUp(ifaces::cIGZWin *window, int32_t x, int32_t y, uint32_t keys) override;   // slot 20, 0x626d33
    bool OnTick(ifaces::cIGZWin *window) override;                                           // slot 24, 0x626d74

    // cITSWinProcFillBar
    cIGZWinProc *AsWinProc() override { return this; }                                 // slot 3, folded 0x5bde30
    void SetOrientation(uint32_t orientation) override { mOrientation = orientation; } // slot 4, folded 0x230b70
    void SetStyle(uint32_t style) override { mStyle = style; }                         // slot 5, folded 0x3bdbc0
    void SetMin(int32_t value) override;                                               // slot 6, 0x6262df
    void SetMax(int32_t value) override;                                               // slot 7, 0x6262b2
    void SetValue(int32_t value, bool notify, bool animate) override;                  // slot 8, 0x6262f8
    void SetUpperLimit(int32_t value) override;                                        // slot 9, 0x62629e
    void SetLowerLimit(int32_t value) override;                                        // slot 10, 0x6262cb
    void SetChanged(bool changed) override { mChanged = changed; }                     // slot 11, folded 0x625390
    void SetEditable(bool editable) override { mEditable = editable; }                 // slot 12, folded 0x624f5b
    void SetFilledImage(cIGZBuffer *image) override;                                   // slot 13, 0x62628c
    void SetHostWindow(ifaces::cIGZWin *window) override { mHostWindow = window; }     // slot 14, folded 0x149c60
    int32_t GetValue() override { return mValue; }                                     // slot 15, folded 0x254bb0
    int32_t GetMin() override { return mMin; }                                         // slot 16, folded 0x255730
    int32_t GetMax() override { return mMax; }                                         // slot 17, folded 0x1d3db0
    int32_t GetUpperLimit() override { return mUpperLimit; }                           // slot 18, folded 0x251bf0
    int32_t GetLowerLimit() override { return mLowerLimit; }                           // slot 19, folded 0x24bdc0
    uint32_t GetAnimationTime() override { return mAnimationTime; }                    // slot 20, folded 0x239670
    bool IsAnimating() override { return mAnimationWatch.IsRunning(); }                // slot 21, 0x625b31
    bool IsChanged() override { return mChanged; }                                     // slot 22, folded 0x4c9600
    bool IsEditable() override { return mEditable; }                                   // slot 23, folded 0x6245fe
    ifaces::cIGZWin *GetWindow() override;                                             // slot 24, folded 0x046390

    // cITSWinProcGradientFillBar
    void CopyFilledImage() override; // slot 25, 0x625a5d

    // cIGZWinMessageFilter: a button of the bar is pressed or let go. Never consumes the message.
    bool FilterMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x625a7d

    cIGZWin *mWindow = nullptr;                  // +0x10: not counted
    ifaces::cIGZWin *mHostWindow = nullptr;      // +0x14: not counted
    cRZAutoRefCount<cIGZWinBitmap> mBar;         // +0x18
    cRZAutoRefCount<cIGZBuffer> mImage;          // +0x1c: the bar as it is at its value
    cRZAutoRefCount<cIGZBuffer> mAnimationImage; // +0x20: the bar with the pattern on it
    cRZAutoRefCount<cIGZBuffer> mGradient;       // +0x24
    cRZAutoRefCount<cIGZBuffer> mShape;          // +0x28: its alpha is the bar's
    cRZAutoRefCount<cIGZBuffer> mPattern;        // +0x2c
    cRZAutoRefCount<cIGZWinBtn> mMoreButton;     // +0x30
    cRZAutoRefCount<cIGZWinBtn> mLessButton;     // +0x34
    alignas(8) cRZStopwatch mHoldWatch;          // +0x38: in milliseconds; runs while one of the buttons is held
    alignas(8) cRZStopwatch mAnimationWatch;     // +0x50: in milliseconds; runs while the value glides
    uint32_t mOrientation = kHorizontal;         // +0x68
    uint32_t mStyle;                             // +0x6c: only kept; not set by the constructor
    int32_t mValue = 0;                          // +0x70
    int32_t mMin = 0;                            // +0x74
    int32_t mMax = 100;                          // +0x78
    int32_t mUpperLimit = 100;                   // +0x7c
    int32_t mLowerLimit = 0;                     // +0x80
    uint32_t mPatternPixelTime;                  // +0x84: milliseconds a pixel of the pattern stays; set when attached
    uint32_t mAnimationTime = 1000;              // +0x88: milliseconds
    int32_t mAnimationStart;                     // +0x8c: the value it glides from; set when it starts to
    bool mChanged = false;                       // +0x90
    bool mEditable = true;                       // +0x91
    bool mPropertiesLoaded = false;              // +0x92
    bool mDrawn = false;                         // +0x93
    bool mRangeChanged = true;                   // +0x94: since the bar was drawn
    cTSUIPropertyTable mProperties;              // +0x98

private:
    float PositionOf(int32_t value, uint32_t length) const; // of a value on a bar that is `length` pixels long
    float ValueAtPosition(float position, uint32_t length) const;

    void LoadProperties();       // 0x625b39
    void HookButton(Control control, cRZAutoRefCount<cIGZWinBtn> &button);
    void StepBy(int32_t pixels); // 0x626568
    void SelectImage(cIGZBuffer *image);
    void DrawGradient(int32_t from, int32_t to, float fraction); // 0x625dae: `fraction` of the way between the two
    void DrawPattern(uint32_t offset, bool falling);             // 0x625bf1
    void NotifyHost(Notification what, int32_t value);
};
#pragma warning(pop)
static_assert(sizeof(cTSWinProcGradientFillBar) == cTSWinProcGradientFillBar::kSize, "size");
static_assert(offsetof(cTSWinProcGradientFillBar, mWindow) == 0x10, "layout");
static_assert(offsetof(cTSWinProcGradientFillBar, mShape) == 0x28, "layout");
static_assert(offsetof(cTSWinProcGradientFillBar, mHoldWatch) == 0x38, "layout");
static_assert(offsetof(cTSWinProcGradientFillBar, mAnimationWatch) == 0x50, "layout");
static_assert(offsetof(cTSWinProcGradientFillBar, mValue) == 0x70, "layout");
static_assert(offsetof(cTSWinProcGradientFillBar, mAnimationTime) == 0x88, "layout");
static_assert(offsetof(cTSWinProcGradientFillBar, mRangeChanged) == 0x94, "layout");
static_assert(offsetof(cTSWinProcGradientFillBar, mProperties) == 0x98, "layout");

extern "C" const uint8_t cTSWinProcGradientFillBar_Constructor; // 0x625889
extern "C" const uint8_t cTSWinProcGradientFillBar_Destructor;  // 0x625957

extern "C" const OwnedVTable ts2_cTSWinProcGradientFillBar_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcGradientFillBar_bar_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcGradientFillBar_filter_vftable;
inline const void *cTSWinProcGradientFillBar::OwnVTable() { return &ts2_cTSWinProcGradientFillBar_vftable; }
inline const void *cTSWinProcGradientFillBar::OwnBarVTable() { return &ts2_cTSWinProcGradientFillBar_bar_vftable; }
inline const void *cTSWinProcGradientFillBar::OwnFilterVTable() { return &ts2_cTSWinProcGradientFillBar_filter_vftable; }
