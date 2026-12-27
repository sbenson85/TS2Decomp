#pragma once
#include <cstddef>
#include <cstdint>

#include "game/vtable.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinSlider.h"
#include "gz/cGZWin.h"

// cGZWinSlider: a horizontal or vertical slider control (and base of cGZWinScrollbar; RVAs 1.18.0.187). Created by
// cGZWinCtrlMgr::CreateSlider (0x94bb54) and cGZWinScrollbar's constructor (0x9586a8).
//
// Faces (RTTI order): cGZWin at +0 (vtable 0xe5734c, 179 slots: cGZWin's 173 plus six of its own, slots 173..178),
// cIGZWinSlider at +0xf8 (vtable 0xe5761c, 14 slots). Size 0x144 (the deleting destructor frees 0x144 bytes).
//
// When mImage is set, the image is a 4-tile strip (start cap, tiled track middle, end cap, thumb) laid horizontally
// when mOrientation == kHorizontal or vertically when mOrientation == kVertical; mImageRect holds the first tile's
// source rect. Without an image, DrawDefault fills the background, draws a center track line, and fills the thumb.
class cGZWinSlider : public cGZWin, public cIGZWinSlider {
public:
    static constexpr uint32_t kVTable = 0xe5734c;       // cGZWin face
    static constexpr uint32_t kSliderVTable = 0xe5761c; // cIGZWinSlider face at +0xf8
    static constexpr uint32_t kSize = 0x144;
    static constexpr uint32_t kHorizontal = 1;          // height is the image tile's
    static constexpr uint32_t kVertical = 2;            // width is the image tile's
    static constexpr uint32_t kNotifyChanged = 0x887113a3;
    static constexpr uint32_t kNotifyReleased = 0x887113a4;
    static const void *OwnVTable();
    static const void *OwnSliderVTable();

    // 0x957de9: the COM class factory (cGZWinCOMDirector's class table); null when the allocation fails.
    static cGZWinSlider *__cdecl Create();

    cGZWinSlider();                 // 0x957b0e: clears kFlagCanFocus, defaults vertical [0, 32], SetArea(0, 0, 0x20, 0x60)
    ~cGZWinSlider() noexcept override; // 0x957b85 (deleting: slot 170, 0x957b9a)
    cGZWinSlider(const cGZWinSlider &) = delete;
    cGZWinSlider &operator=(const cGZWinSlider &) = delete;

    // cIGZUnknown, shared by both faces (the compiler emits the +0xf8 adjustor thunks).
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0, 0x957fe3 (thunk 0x958011)
    uint32_t AddRef() override { return cGZWin::AddRef(); }  // 1 (folded 0x15e520; thunk 0x5c51e5)
    uint32_t Release() override { return cGZWin::Release(); } // 2 (0x932619; thunk 0x5c6ab7)

    // cGZWin overrides.
    bool Activate() override;                                // 4, 0x957fc5: updates track if not yet activated, then base
    bool Teardown() override;                                // 5, 0x958308: releases mImage, then base
    void SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom) override; // 64, 0x95801c
    bool Draw() override;                                    // 101, 0x957f00: DrawImage or DrawDefault
    bool OnKeyDown(uint32_t key, uint32_t modifiers) override; // 151 (folded 0x937545): forwards to focus fallback
    bool OnKeyUp(uint32_t key, uint32_t modifiers) override;   // 152 (folded 0x93755f): forwards to focus fallback
    bool OnMouseDown(int32_t x, int32_t y, uint32_t keys) override; // 155, 0x957e02
    bool OnMouseUp(int32_t x, int32_t y, uint32_t keys) override;   // 157, 0x957e90
    bool OnMouseMove(int32_t x, int32_t y, uint32_t keys) override; // 159, 0x957e49

    // cGZWinSlider's own virtual slots on the cGZWin face (slots 173..178).
    virtual bool PointToPosition(float *outPosition, int32_t x, int32_t y); // 173, 0x957d4c
    virtual void UpdateThumb();                              // 174, 0x957c35
    virtual void UpdateTrack();                              // 175, 0x957bbc
    virtual int32_t GetThumbWidth();                         // 176, 0x957f76
    virtual int32_t GetThumbHeight();                        // 177, 0x957f49
    virtual bool SetPosition(float position);                // 178, 0x9581da

    // cIGZWinSlider (the face at +0xf8).
    void *GetWindow() override { return static_cast<cGZWin *>(this); } // 3 (folded 0x5b8509)
    int32_t GetValue() override;                             // 4, 0x957fa3
    bool SetValue(int32_t value) override;                   // 5, 0x958268
    void SetMin(int32_t value) override;                     // 6, 0x9581b4
    int32_t GetMin() override { return mMin; }               // 7 (folded 0x46390)
    void SetMax(int32_t value) override;                     // 8, 0x95818e
    int32_t GetMax() override { return mMax; }               // 9 (folded 0x145770)
    void SetDirection(uint32_t direction) override { mOrientation = direction; } // 10 (folded 0x1489e0)
    void GetDirection(uint32_t *direction) override { *direction = mOrientation; } // 11 (0x957f20) eax-ignored: callers ignore eax
    bool SetImage(cIGZLegacyImage *image, const int32_t *rect) override; // 12, 0x958082
    bool GetImage(cIGZLegacyImage **image, int32_t *rect) override;      // 13, 0x957f2c

    // Non-virtual drawing helpers called by Draw().
    bool DrawImage();   // 0x958329: 4-tile image strip (caps, tiled middle, thumb)
    bool DrawDefault(); // 0x958556: solid background, inverted center track line, filled thumb

    uint32_t mOrientation;     // +0x0fc kHorizontal (1) or kVertical (2)
    int32_t mMin;              // +0x100 minimum integer value (0 at construction)
    int32_t mMax;              // +0x104 maximum integer value (32 at construction)
    float mPosition;           // +0x108 normalized position in [0, 1]
    int32_t mTrackStart;       // +0x10c track start coordinate along the slider axis
    int32_t mThumbPos;         // +0x110 thumb coordinate along the slider axis
    int32_t mTrackEnd;         // +0x114 track end coordinate along the slider axis
    int32_t mTrackMargin;      // +0x118 inset at each end of the track (0 at construction)
    int32_t mThumbRect[4];     // +0x11c thumb rectangle in local coordinates
    bool mUpdatingValue;       // +0x12c reentrancy guard during SetValue / SetPosition
    cIGZLegacyImage *mImage;   // +0x130 counted 4-tile strip image (released in Teardown / SetImage, not ~cGZWinSlider)
    int32_t mImageRect[4];     // +0x134 first tile source rect (not set by constructor; {0, 0, 16, 16} on null image)
};
static_assert(offsetof(cGZWinSlider, mOrientation) == 0xfc, "cGZWinSlider layout");
static_assert(offsetof(cGZWinSlider, mMin) == 0x100, "cGZWinSlider layout");
static_assert(offsetof(cGZWinSlider, mMax) == 0x104, "cGZWinSlider layout");
static_assert(offsetof(cGZWinSlider, mPosition) == 0x108, "cGZWinSlider layout");
static_assert(offsetof(cGZWinSlider, mTrackStart) == 0x10c, "cGZWinSlider layout");
static_assert(offsetof(cGZWinSlider, mThumbPos) == 0x110, "cGZWinSlider layout");
static_assert(offsetof(cGZWinSlider, mTrackEnd) == 0x114, "cGZWinSlider layout");
static_assert(offsetof(cGZWinSlider, mTrackMargin) == 0x118, "cGZWinSlider layout");
static_assert(offsetof(cGZWinSlider, mThumbRect) == 0x11c, "cGZWinSlider layout");
static_assert(offsetof(cGZWinSlider, mUpdatingValue) == 0x12c, "cGZWinSlider layout");
static_assert(offsetof(cGZWinSlider, mImage) == 0x130, "cGZWinSlider layout");
static_assert(offsetof(cGZWinSlider, mImageRect) == 0x134, "cGZWinSlider layout");
static_assert(sizeof(cGZWinSlider) == cGZWinSlider::kSize, "cGZWinSlider: 0x144 bytes");

// Our tables' addresses as link-time constants (cGZWinSlider.size.cpp, /alternatename).
extern "C" const OwnedVTable ts2_cGZWinSlider_vftable;
extern "C" const OwnedVTable ts2_cGZWinSlider_cIGZWinSlider_vftable;
inline const void *cGZWinSlider::OwnVTable() { return &ts2_cGZWinSlider_vftable; }
inline const void *cGZWinSlider::OwnSliderVTable() { return &ts2_cGZWinSlider_cIGZWinSlider_vftable; }
// The constructor under a C name, for the tests' stand-ins over callers that build sliders with `new`.
extern "C" const uint8_t cGZWinSlider_Constructor;

// Hook entry points (src/hook/tables/cGZWinSlider.cpp, the tests): each runs the body named, qualified.
struct cGZWinSliderAdapters {
    static cGZWinSlider *__fastcall Construct(void *memory, void *);
    static void __fastcall Destruct(cGZWinSlider *self, void *);
    static cGZWinSlider *__fastcall DeletingDestructor(cGZWinSlider *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(cGZWinSlider *self, void *, uint32_t riid, void **ppv);
    static bool __fastcall Activate(cGZWinSlider *self, void *);
    static bool __fastcall Teardown(cGZWinSlider *self, void *);
    static void __fastcall SetArea(cGZWinSlider *self, void *, int32_t left, int32_t top, int32_t right, int32_t bottom);
    static bool __fastcall Draw(cGZWinSlider *self, void *);
    static bool __fastcall DrawImage(cGZWinSlider *self, void *);
    static bool __fastcall DrawDefault(cGZWinSlider *self, void *);
    static bool __fastcall OnMouseDown(cGZWinSlider *self, void *, int32_t x, int32_t y, uint32_t keys);
    static bool __fastcall OnMouseUp(cGZWinSlider *self, void *, int32_t x, int32_t y, uint32_t keys);
    static bool __fastcall OnMouseMove(cGZWinSlider *self, void *, int32_t x, int32_t y, uint32_t keys);
    static bool __fastcall PointToPosition(cGZWinSlider *self, void *, float *outPosition, int32_t x, int32_t y);
    static void __fastcall UpdateThumb(cGZWinSlider *self, void *);
    static void __fastcall UpdateTrack(cGZWinSlider *self, void *);
    static int32_t __fastcall GetThumbWidth(cGZWinSlider *self, void *);
    static int32_t __fastcall GetThumbHeight(cGZWinSlider *self, void *);
    static bool __fastcall SetPosition(cGZWinSlider *self, void *, float position);

    static int32_t __fastcall GetValue(cIGZWinSlider *face, void *);
    static bool __fastcall SetValue(cIGZWinSlider *face, void *, int32_t value);
    static void __fastcall SetMin(cIGZWinSlider *face, void *, int32_t value);
    static void __fastcall SetMax(cIGZWinSlider *face, void *, int32_t value);
    static bool __fastcall SetImage(cIGZWinSlider *face, void *, cIGZLegacyImage *image, const int32_t *rect);
    static bool __fastcall GetImage(cIGZWinSlider *face, void *, cIGZLegacyImage **image, int32_t *rect);
};
