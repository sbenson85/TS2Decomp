#pragma once
#include "game/owned.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZStopwatch.h"
#include "rz/cRZWinProc4.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cITSWinProcFillBar.h"

#include <cstddef>
#include <cstdint>

// 0x624359 (cdecl): `value` carried from the range [fromMin, fromMax] into the range [toMin, toMax]. The bars, the
// sliders and the preview dialogs all use it; an empty source range gives an infinity or a NaN.
float __cdecl ScaleBetweenRanges(float value, float fromMin, float fromMax, float toMin, float toMax);

#pragma warning(push)
#pragma warning(disable : 4324) // padded for the stopwatch, which the game keeps on 8 bytes

// cTSWinProcStepFillBar (COM class 0xcc30c4fb, 0x98 bytes; RVAs 1.18.0.187): the window procedure of a bar that shows a
// value in steps, as in the skills, the personality and the days of an age. The filled part is a bitmap window of which
// only a rectangle is drawn; a button, when the script has one, marks the value and can be dragged. While the value
// glides to a new one a pattern runs over the filled part.
//   +0x00 cRZWinProc4 (the game's vtable 0xde23f4, 25 slots)
//   +0x08 cITSWinProcStepFillBar (0xde245c, 31 slots)
//
// A real class. Its constructor and factory are hooked, so nothing reaches the game's own tables.
class cTSWinProcStepFillBar : public cRZWinProc4, public cITSWinProcStepFillBar {
public:
    static constexpr uint32_t kSize = 0x98;
    static constexpr uint32_t kOriginalVTable = 0xde23f4;
    static constexpr uint32_t kOriginalBarVTable = 0xde245c;

    static constexpr uint32_t kIid = 0x8cb60e2d; // also answered with the cITSWinProcStepFillBar face

    // The windows of the bar's script.
    enum Control : uint32_t {
        kLessButton = 1,
        kMoreButton = 2,
        kBar = 3,
        kButton = 6,
        kRisingPattern = 7,
        kFallingPattern = 8,
        kProperties = 9, // its children's captions are the bar's properties
    };

    static const void *OwnVTable();
    static const void *OwnBarVTable();

    static cITSWinProcStepFillBar *__cdecl Create(); // 0x6245b8, the COM factory

    cTSWinProcStepFillBar();                    // 0x623f89
    ~cTSWinProcStepFillBar() noexcept override; // 0x624033 (deleting: 0x6240de)

    // cIGZUnknown (both faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x62491c
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override;         // slot 3, 0x624391
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;            // slot 6, 0x62539d: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;            // slot 7, 0x6255b4: detached
    bool OnMouseDown(ifaces::cIGZWin *window, int32_t x, int32_t y, uint32_t keys) override; // slot 17, 0x6255fd
    bool OnMouseMove(ifaces::cIGZWin *window, int32_t x, int32_t y, uint32_t keys) override; // slot 19, 0x62570b
    bool OnMouseUp(ifaces::cIGZWin *window, int32_t x, int32_t y, uint32_t keys) override;   // slot 20, 0x62576f
    bool OnMouseEnter(ifaces::cIGZWin *window, int32_t param1) override;                     // slot 22, 0x625685
    bool OnMouseExit(ifaces::cIGZWin *window, int32_t param1) override;                      // slot 23, 0x6256e8
    bool OnTick(ifaces::cIGZWin *window) override;                                           // slot 24, 0x6257b2

    // cITSWinProcFillBar
    cIGZWinProc *AsWinProc() override { return this; }                                 // slot 3, folded 0x5bde30
    void SetOrientation(uint32_t orientation) override { mOrientation = orientation; } // slot 4, folded 0x230ec0
    void SetStyle(uint32_t style) override { mStyle = style; }                         // slot 5, folded 0x230b70
    void SetMin(int32_t value) override;                                               // slot 6, 0x6250ab
    void SetMax(int32_t value) override;                                               // slot 7, 0x62508a
    void SetValue(int32_t value, bool notify, bool animate) override;                  // slot 8, 0x6250cd
    void SetUpperLimit(int32_t value) override;                                        // slot 9, 0x625076
    void SetLowerLimit(int32_t value) override;                                        // slot 10, 0x625097
    void SetChanged(bool changed) override { mChanged = changed; }                     // slot 11, folded 0x625390
    void SetEditable(bool editable) override { mEditable = editable; }                 // slot 12, folded 0x624f5b
    void SetFilledImage(cIGZBuffer *) override {}                                      // slot 13, folded 0x0300a0
    void SetHostWindow(ifaces::cIGZWin *window) override { mHostWindow = window; }     // slot 14, folded 0x14a260
    int32_t GetValue() override { return mValue; }                                     // slot 15, folded 0x22fca0
    int32_t GetMin() override { return mMin; }                                         // slot 16, folded 0x254bb0
    int32_t GetMax() override { return mMax; }                                         // slot 17, folded 0x255730
    int32_t GetUpperLimit() override { return mUpperLimit; }                           // slot 18, folded 0x1d3db0
    int32_t GetLowerLimit() override { return mLowerLimit; }                           // slot 19, folded 0x251bf0
    uint32_t GetAnimationTime() override { return mAnimationTime; }                    // slot 20, folded 0x239670
    bool IsAnimating() override { return mAnimationWatch.IsRunning(); }                // slot 21, 0x624605
    bool IsChanged() override { return mChanged; }                                     // slot 22, folded 0x4c9600
    bool IsEditable() override { return mEditable; }                                   // slot 23, folded 0x6245fe
    ifaces::cIGZWin *GetWindow() override;                                             // slot 24, folded 0x147a30

    // cITSWinProcStepFillBar
    void SetStep(int32_t step) override;                     // slot 25, 0x6250b8
    int32_t GetStep() override { return mStepCount; }        // slot 26, folded 0x24bdc0
    void SetFlags(uint32_t flags) override;                  // slot 27, 0x625046
    uint32_t GetFlags() override { return mFlags; }          // slot 28, folded 0x1e0950
    cIGZBuffer *GetImage() override { return mImage.Get(); } // slot 29, folded 0x149d00
    bool SetImage(cIGZBuffer *image) override;               // slot 30, 0x624f68

    cIGZWin *mWindow = nullptr;                  // +0x0c: not counted
    ifaces::cIGZWin *mHostWindow = nullptr;      // +0x10: not counted
    cRZAutoRefCount<cIGZWinBitmap> mBar;         // +0x14
    cRZAutoRefCount<cIGZWinBtn> mButton;         // +0x18
    cRZAutoRefCount<cIGZBuffer> mImage;          // +0x1c: the bar filled
    cRZAutoRefCount<cIGZBuffer> mAnimationImage; // +0x20: a copy of it that the patterns are drawn on
    cRZAutoRefCount<cIGZBuffer> mRisingPattern;  // +0x24
    cRZAutoRefCount<cIGZBuffer> mFallingPattern; // +0x28: null when the rising one serves for both
    alignas(8) cRZStopwatch mAnimationWatch;     // +0x30: in milliseconds; runs while the value glides
    cGZRect mFilledArea;                         // +0x48: of the image; read from the bar before it is used
    uint32_t mFlags = 0;                         // +0x58: Flags
    int32_t mButtonLeft = 0;                     // +0x5c: where the button is at the least value
    int32_t mButtonTop = 0;                      // +0x60
    uint32_t mOrientation = kHorizontal;         // +0x64
    uint32_t mStyle = kFromLeft;                 // +0x68
    int32_t mValue = -1;                         // +0x6c
    int32_t mMin = 0;                            // +0x70
    int32_t mMax = 100;                          // +0x74
    int32_t mUpperLimit = 100;                   // +0x78
    int32_t mLowerLimit = 0;                     // +0x7c
    int32_t mStepCount = 100;                    // +0x80
    uint32_t mPatternPixelTime;                  // +0x84: milliseconds a pixel of the pattern stays; set when attached
    uint32_t mAnimationTime = 1000;              // +0x88: milliseconds
    int32_t mAnimationStart;                     // +0x8c: the value it glides from; set when it starts to
    bool mChanged = false;                       // +0x90
    bool mEditable = true;                       // +0x91
    bool mPropertiesLoaded = false;              // +0x92
    bool mDrawn = false;                         // +0x93: with the image it has now

private:
    int32_t StepSize() const { return mMax / mStepCount; }
    int32_t BarLength() const; // of the bar's window along its orientation
    float PositionOf(int32_t value, int32_t length) const;
    float ValueAtPosition(float position, int32_t length) const;

    void LoadProperties(); // 0x62460d
    void SelectImage(cIGZBuffer *image);
    void CopyImageForAnimation();
    void ShowFilledPart(int32_t from, int32_t to, float fraction); // 0x624b29: `fraction` of the way between the two
    void DrawPattern(uint32_t offset, bool falling);               // 0x62496b
    int32_t ValueAtPoint(int32_t x, int32_t y) const;              // 0x624100
    void MoveButton(int32_t value, bool pointedAt);                // 0x624697
    void ResetButton();                                            // 0x624f45: back to the bar's value
    void NotifyHost(Notification what, int32_t value);
};
#pragma warning(pop)
static_assert(sizeof(cTSWinProcStepFillBar) == cTSWinProcStepFillBar::kSize, "size");
static_assert(offsetof(cTSWinProcStepFillBar, mWindow) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcStepFillBar, mAnimationWatch) == 0x30, "layout");
static_assert(offsetof(cTSWinProcStepFillBar, mFilledArea) == 0x48, "layout");
static_assert(offsetof(cTSWinProcStepFillBar, mValue) == 0x6c, "layout");
static_assert(offsetof(cTSWinProcStepFillBar, mAnimationTime) == 0x88, "layout");
static_assert(offsetof(cTSWinProcStepFillBar, mDrawn) == 0x93, "layout");

extern "C" const uint8_t cTSWinProcStepFillBar_Constructor; // 0x623f89
extern "C" const uint8_t cTSWinProcStepFillBar_Destructor;  // 0x624033

extern "C" const OwnedVTable ts2_cTSWinProcStepFillBar_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcStepFillBar_bar_vftable;
inline const void *cTSWinProcStepFillBar::OwnVTable() { return &ts2_cTSWinProcStepFillBar_vftable; }
inline const void *cTSWinProcStepFillBar::OwnBarVTable() { return &ts2_cTSWinProcStepFillBar_bar_vftable; }
