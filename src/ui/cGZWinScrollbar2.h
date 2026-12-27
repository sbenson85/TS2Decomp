#pragma once
#include <cstddef>
#include <cstdint>

#include "game/vtable.h"
#include "ui/cIGZLegacyImage.h"
#include "gz/cGZWin.h"
#include "gz/cIGZWinScrollbar2.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZCallbackTimer.h"

// cGZWinScrollbar2: the UI scroll bar (arrows, a track and a thumb, drawn as bevels and triangles or from up to three
// images; RVAs 1.18.0.187). The game creates scroll bars from the window control manager's factory and the list boxes.
//
// Faces (RTTI order): cGZWin at +0 (vtable 0xe579ec, 173 slots), cIGZWinScrollbar2 at +0xf8 (vtable 0xe57ca4, 26
// slots). Size 0x174 (the deleting destructor frees 0x174 bytes).
//
// The bar is horizontal or vertical (mVertical). Along it: the back arrow, the track before the thumb, the thumb, the
// track after it and the forward arrow (the parts HitTest returns). The value runs from the minimum to the maximum less
// the page size. An arrow moves it by the line step, the track by the page size less the overlap (at least 1); holding
// the button repeats through mTimer (300 ms, then 70 ms: each tick posts kRepeatMessage to the bar itself).
class cGZWinScrollbar2 : public cGZWin, public cIGZWinScrollbar2 {
public:
    static constexpr uint32_t kVTable = 0xe579ec;     // cGZWin face
    static constexpr uint32_t kBarVTable = 0xe57ca4;  // cIGZWinScrollbar2 face at +0xf8
    static constexpr uint32_t kSize = 0x174;
    static constexpr uint32_t kRepeatMessage = 0x8b443261;
    static constexpr uint32_t kNotifyValue = 0x4b42dcc7;   // the value changed (SetValue with notify)
    static constexpr uint32_t kNotifyRelease = 0x4b42dcc8; // the mouse button was released on the bar
    static const void *OwnVTable();                   // ours, for both faces' pairing in the tests
    static const void *OwnBarVTable();

    enum Part : uint8_t { kNone = 0, kBackArrow = 1, kPageBack = 2, kPageForward = 3, kForwardArrow = 4, kThumb = 5 };
    // mDirty's bits.
    static constexpr uint8_t kMeasureDirty = 0x1; // MeasureParts pending
    static constexpr uint8_t kThumbDirty = 0x2;   // PlaceThumb pending

    cGZWinScrollbar2(); // 0x9596cd: window flag kFlagCanFocus cleared, then SetArea(0, 0, 0x20, 0x60)
    // 0x959799; the deleting form is slot 170 (0x9597ec). The timer, then the images (last first). noexcept like the
    // base's (the cRZAutoRefCount members' destructor is noexcept(false)).
    ~cGZWinScrollbar2() noexcept override;
    cGZWinScrollbar2(const cGZWinScrollbar2 &) = delete;
    cGZWinScrollbar2 &operator=(const cGZWinScrollbar2 &) = delete;

    // cIGZUnknown, shared by both faces (the compiler emits the +0xf8 adjustor thunks).
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0, 0x95ae54 (thunk 0x95ae82)
    uint32_t AddRef() override { return cGZWin::AddRef(); }  // 1 (folded, 0x15e520; thunk 0x5c51e5)
    uint32_t Release() override { return cGZWin::Release(); } // 2 (0x932619; thunk 0x5c6ab7)

    // cGZWin overrides.
    bool DoMessage(cGZMessage *message) override;           // 3, 0x959b69: kRepeatMessage repeats the pressed part
    bool Activate() override;                               // 4, 0x95ad1d: the timer's callback, sizes
    bool Teardown() override;                               // 5, 0x95b0c3: the timer stopped, the images released
    void SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom) override; // 64, 0x95ae8d
    bool Draw() override;                                   // 101, 0x959f6c
    bool OnMouseDown(int32_t x, int32_t y, uint32_t keys) override; // 155, 0x959c88 (answers false)
    bool OnMouseUp(int32_t x, int32_t y, uint32_t keys) override;   // 157, 0x959ee7 (answers false)
    bool OnMouseMove(int32_t x, int32_t y, uint32_t keys) override; // 159, 0x959de2 (answers false)
    bool OnMouseExit(uint32_t keys) override;                       // 163, 0x959d96 (answers false)

    // cIGZWinScrollbar2 (the face at +0xf8).
    cIGZWin *GetWindow() override { return this; }          // 3 (folded 0x5b8509)
    bool SetVertical(uint32_t vertical) override;           // 4, 0x95afb6
    bool GetVertical(uint32_t *vertical) override;          // 5, 0x95ace4
    bool SetValue(int32_t value, bool notify) override;     // 6, 0x95b015
    bool GetValue(int32_t *value) override;                 // 7, 0x95ad01
    int32_t Value() override { return mValue; }             // 8 (folded 0x147a30)
    bool SetMinValue(int32_t value, bool notify) override;  // 9, 0x95af83
    bool GetMinValue(int32_t *value) override               // 10 (folded 0x95acd6)
    {
        *value = mMin;
        return true;
    }
    bool SetMaxValue(int32_t value, bool notify) override;  // 11, 0x95af50
    bool GetMaxValue(int32_t *value) override;              // 12, 0x95ac9f
    bool SetVisibleRange(int32_t value, bool notify) override; // 13, 0x95b089
    bool GetVisibleRange(int32_t *value) override           // 14 (folded 0x95ad0f)
    {
        *value = mPageSize;
        return true;
    }
    bool SetPageOverlap(int32_t value) override;            // 15, 0x95afdb
    bool GetPageOverlap(int32_t *value) override            // 16 (folded 0x95acf3)
    {
        *value = mPageOverlap;
        return true;
    }
    bool SetIncrement(int32_t value) override;              // 17, 0x95af3d
    bool GetIncrement(int32_t *value) override              // 18 (folded 0x95692a)
    {
        *value = mLineStep;
        return true;
    }
    bool SetArrowsImage(cIGZLegacyImage *image) override;   // 19, 0x95aeef
    cIGZLegacyImage *GetArrowsImage() override { return mArrowsImage.Get(); } // 20 (folded 0x147d00)
    bool SetContainerImage(cIGZLegacyImage *image) override; // 21, 0x95af16
    cIGZLegacyImage *GetContainerImage() override { return mTrackImage.Get(); } // 22 (folded 0x15e550)
    bool SetThumbImage(cIGZLegacyImage *image) override;    // 23, 0x95afee
    cIGZLegacyImage *GetThumbImage() override { return mThumbImage.Get(); } // 24 (folded 0x15e970)
    bool GetMinSize(int32_t *size) override;                // 25, 0x95acad

    void MeasureParts();                                    // 0x95980e: arrow, track and minimum sizes
    void PlaceThumb();                                      // 0x959a77: thumb position and length
    Part HitTest(int32_t x, int32_t y);                     // 0x95ad49
    // 0x95b10e: the repeat timer's callback (data: the bar): interval 70 ms, then kRepeatMessage to the bar.
    static void __cdecl RepeatTick(void *bar);

    int32_t Width() const { return mArea[2] - mArea[0]; }
    int32_t Height() const { return mArea[3] - mArea[1]; }

    int32_t mValue = 0;                     // +0x0fc
    int32_t mMin = 0;                       // +0x100
    int32_t mMax = 0x100;                   // +0x104
    int32_t mPageSize = 0x10;               // +0x108
    int32_t mPageOverlap = 1;               // +0x10c a page jump is mPageSize - mPageOverlap (at least 1)
    int32_t mLineStep = 1;                  // +0x110 an arrow click
    // Arrows (both side by side along the bar, four states across it), track, thumb.
    cRZAutoRefCount<cIGZLegacyImage> mArrowsImage;  // +0x114
    cRZAutoRefCount<cIGZLegacyImage> mTrackImage;   // +0x118
    cRZAutoRefCount<cIGZLegacyImage> mThumbImage;   // +0x11c
    int32_t mArrowLength = 0;               // +0x120 along the bar
    int32_t mTrackEnd = 0;                  // +0x124 track image: end cap length
    int32_t mTrackMiddle = 0;               // +0x128 track image: half its length
    int32_t mThumbEnd = 0;                  // +0x12c thumb: end cap length (the minimum thumb is twice it)
    int32_t mThumbMiddle = 0;               // +0x130 thumb image: half its length
    int32_t mMinWidth = 0;                  // +0x134 0: any (SetArea keeps a vertical bar's width at this)
    int32_t mMinHeight = 0;                 // +0x138 (and a horizontal bar's height)
    int32_t mThumbPos = 0;                  // +0x13c from the end of the back arrow
    int32_t mThumbLength = 1;               // +0x140
    int32_t mDragOffset;                    // +0x144 pointer position less mThumbPos when the thumb was grabbed
                                            // (the constructor leaves it unset: OnMouseDown writes it before any drag)
    uint8_t mDirty = 0;                     // +0x148 kMeasureDirty, kThumbDirty
    uint8_t mVertical = 1;                  // +0x149
    Part mHotPart = kNone;                  // +0x14a under the pointer
    Part mPressedPart = kNone;              // +0x14b
    cRZCallbackTimer mTimer;                // +0x14c

private:
    bool HasImages() const { return mArrowsImage || mTrackImage || mThumbImage; }
    bool SetImage(cRZAutoRefCount<cIGZLegacyImage> &slot, cIGZLegacyImage *image);
    int32_t PageStep() const;
};

static_assert(offsetof(cGZWinScrollbar2, mValue) == 0xfc, "cGZWinScrollbar2 layout");
static_assert(offsetof(cGZWinScrollbar2, mArrowsImage) == 0x114, "cGZWinScrollbar2 layout");
static_assert(offsetof(cGZWinScrollbar2, mArrowLength) == 0x120, "cGZWinScrollbar2 layout");
static_assert(offsetof(cGZWinScrollbar2, mMinWidth) == 0x134, "cGZWinScrollbar2 layout");
static_assert(offsetof(cGZWinScrollbar2, mThumbPos) == 0x13c, "cGZWinScrollbar2 layout");
static_assert(offsetof(cGZWinScrollbar2, mDragOffset) == 0x144, "cGZWinScrollbar2 layout");
static_assert(offsetof(cGZWinScrollbar2, mDirty) == 0x148, "cGZWinScrollbar2 layout");
static_assert(offsetof(cGZWinScrollbar2, mPressedPart) == 0x14b, "cGZWinScrollbar2 layout");
static_assert(offsetof(cGZWinScrollbar2, mTimer) == 0x14c, "cGZWinScrollbar2 layout");
static_assert(sizeof(cGZWinScrollbar2) == cGZWinScrollbar2::kSize, "cGZWinScrollbar2: 0x174 bytes");

// Our tables' addresses as link-time constants (cGZWinScrollbar2.size.cpp, /alternatename).
extern "C" const OwnedVTable ts2_cGZWinScrollbar2_vftable;
extern "C" const OwnedVTable ts2_cGZWinScrollbar2_cIGZWinScrollbar2_vftable;
inline const void *cGZWinScrollbar2::OwnVTable() { return &ts2_cGZWinScrollbar2_vftable; }
inline const void *cGZWinScrollbar2::OwnBarVTable() { return &ts2_cGZWinScrollbar2_cIGZWinScrollbar2_vftable; }
// The constructor under a C name, for the tests' stand-ins over the callers that build bars with `new`.
extern "C" const uint8_t cGZWinScrollbar2_Constructor;

// Hook entry points (src/hook/tables/cGZWinScrollbar2.cpp, the tests): each runs the body named, qualified.
struct cGZWinScrollbar2Adapters {
    static cGZWinScrollbar2 *__fastcall Construct(void *memory, void *);
    static void __fastcall Destruct(cGZWinScrollbar2 *self, void *);
    static cGZWinScrollbar2 *__fastcall DeletingDestructor(cGZWinScrollbar2 *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(cGZWinScrollbar2 *self, void *, uint32_t riid, void **ppv);
    static bool __fastcall DoMessage(cGZWinScrollbar2 *self, void *, cGZMessage *message);
    static bool __fastcall Activate(cGZWinScrollbar2 *self, void *);
    static bool __fastcall Teardown(cGZWinScrollbar2 *self, void *);
    static void __fastcall SetArea(cGZWinScrollbar2 *self, void *, int32_t left, int32_t top, int32_t right,
                                   int32_t bottom);
    static bool __fastcall Draw(cGZWinScrollbar2 *self, void *);
    static bool __fastcall OnMouseDown(cGZWinScrollbar2 *self, void *, int32_t x, int32_t y, uint32_t keys);
    static bool __fastcall OnMouseUp(cGZWinScrollbar2 *self, void *, int32_t x, int32_t y, uint32_t keys);
    static bool __fastcall OnMouseMove(cGZWinScrollbar2 *self, void *, int32_t x, int32_t y, uint32_t keys);
    static bool __fastcall OnMouseExit(cGZWinScrollbar2 *self, void *, uint32_t keys);
    static void __fastcall MeasureParts(cGZWinScrollbar2 *self, void *);
    static void __fastcall PlaceThumb(cGZWinScrollbar2 *self, void *);
    static cGZWinScrollbar2::Part __fastcall HitTest(cGZWinScrollbar2 *self, void *, int32_t x, int32_t y);

    static bool __fastcall SetVertical(cIGZWinScrollbar2 *face, void *, uint32_t vertical);
    static bool __fastcall GetVertical(cIGZWinScrollbar2 *face, void *, uint32_t *vertical);
    static bool __fastcall SetValue(cIGZWinScrollbar2 *face, void *, int32_t value, bool notify);
    static bool __fastcall GetValue(cIGZWinScrollbar2 *face, void *, int32_t *value);
    static bool __fastcall SetMinValue(cIGZWinScrollbar2 *face, void *, int32_t value, bool notify);
    static bool __fastcall SetMaxValue(cIGZWinScrollbar2 *face, void *, int32_t value, bool notify);
    static bool __fastcall GetMaxValue(cIGZWinScrollbar2 *face, void *, int32_t *value);
    static bool __fastcall SetVisibleRange(cIGZWinScrollbar2 *face, void *, int32_t value, bool notify);
    static bool __fastcall SetPageOverlap(cIGZWinScrollbar2 *face, void *, int32_t value);
    static bool __fastcall SetIncrement(cIGZWinScrollbar2 *face, void *, int32_t value);
    static bool __fastcall SetArrowsImage(cIGZWinScrollbar2 *face, void *, cIGZLegacyImage *image);
    static bool __fastcall SetContainerImage(cIGZWinScrollbar2 *face, void *, cIGZLegacyImage *image);
    static bool __fastcall SetThumbImage(cIGZWinScrollbar2 *face, void *, cIGZLegacyImage *image);
    static bool __fastcall GetMinSize(cIGZWinScrollbar2 *face, void *, int32_t *size);
};
