#pragma once
#include <cstddef>
#include <cstdint>

#include "game/vtable.h"
#include "rz/cRZStopwatch.h"
#include "ui/cGZWinSlider.h"
#include "ui/cIGZWinScrollbar.h"

// Disambiguates cIGZWinScrollbar::SetDirection (+0x144 slot 9, returns bool and clamps invalid directions to 0)
// from cIGZWinSlider::SetDirection (+0xf8 slot 10, returns void and stores verbatim) without adding vtable slots
// or bytes to the +0x144 face.
class cGZWinScrollbarFace : public cIGZWinScrollbar {
public:
    bool SetDirection(uint32_t direction) override; // slot 9, 0x9590b9
};

// cGZWinScrollbar: a horizontal or vertical scrollbar control built on cGZWinSlider (RVAs 1.18.0.187). Created by
// cGZWinCtrlMgr::CreateScrollbar (0x94ba91) and cGZWinScrollbar::Create (0x95880d, COM class 0x61325a2e).
//
// Faces (RTTI order): cGZWinSlider (+0, vtable 0xe5765c, 190 slots: cGZWinSlider's 179 plus 11 of its own,
// slots 179..189), cIGZWinSlider (+0xf8, vtable 0xe57958, 14 slots), cIGZWinScrollbar (+0x144, vtable 0xe57994,
// 20 slots). Size 0x170 (the deleting destructor frees 0x170 bytes).
//
// When mImage is set, the image is a 12-tile horizontal strip (tiles 0..5 horizontal, tiles 6..11 vertical:
// start arrow normal, start arrow pressed, thumb, tiled track middle, end arrow normal, end arrow pressed);
// mImageRect holds tile 0 (horizontal) or tile 6 (vertical). Without an image, DrawDefault fills the arrows,
// inverted track middle, and thumb.
class cGZWinScrollbar : public cGZWinSlider, public cGZWinScrollbarFace {
public:
    static constexpr uint32_t kVTable = 0xe5765c;          // cGZWinSlider / cGZWin face (+0)
    static constexpr uint32_t kSliderVTable = 0xe57958;    // cIGZWinSlider face (+0xf8)
    static constexpr uint32_t kScrollbarVTable = 0xe57994; // cIGZWinScrollbar face (+0x144)
    static constexpr uint32_t kSize = 0x170;
    static constexpr uint32_t kClassId = cIGZWinScrollbar::kClassID;
    static constexpr uint32_t kRepeatDelayMs = 200;
    using cIGZWinScrollbar::kHorizontal;
    using cIGZWinScrollbar::kVertical;

    static constexpr int32_t kPartNone = 0;
    static constexpr int32_t kPartLineUp = 1;
    static constexpr int32_t kPartLineDown = 2;
    static constexpr int32_t kPartPageUp = 3;
    static constexpr int32_t kPartPageDown = 4;
    static constexpr int32_t kPartThumb = 5;

    static const void *OwnVTable();
    static const void *OwnSliderVTable();
    static const void *OwnScrollbarVTable();

    static cIGZWinScrollbar *__cdecl Create(); // 0x95880d: COM class 0x61325a2e factory

    cGZWinScrollbar();                    // 0x9586a8
    ~cGZWinScrollbar() noexcept override; // 0x958712 (deleting: slot 170, 0x958742)
    cGZWinScrollbar(const cGZWinScrollbar &) = delete;
    cGZWinScrollbar &operator=(const cGZWinScrollbar &) = delete;

    // cIGZUnknown, shared across all three faces (compiler emits +0xf8 and +0x144 adjustor thunks).
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0, 0x958f1a (thunks 0x958f53, 0x958f48)
    uint32_t AddRef() override { return cGZWin::AddRef(); }  // 1 (folded 0x15e520; thunks 0x5c51e5, 0x958764)
    uint32_t Release() override { return cGZWin::Release(); } // 2 (0x932619; thunks 0x5c6ab7, 0x958f5e)

    // cGZWin / cGZWinSlider overrides (+0).
    bool Draw() override;                                           // 101, 0x958a8c
    bool OnMouseDown(int32_t x, int32_t y, uint32_t keys) override; // 155, 0x95891e
    bool OnMouseUp(int32_t x, int32_t y, uint32_t keys) override;   // 157, 0x958a27
    bool OnMouseMove(int32_t x, int32_t y, uint32_t keys) override; // 159, 0x9589ad
    void UpdateTrack() override;                                    // 175, 0x958786

    // cGZWinScrollbar's own virtual slots on the +0 face (slots 179..189).
    virtual void LineUp();                                               // 179, 0x958e70
    virtual void LineDown();                                             // 180, 0x958e38
    virtual void PageUp();                                               // 181, 0x958ee1
    virtual void PageDown();                                             // 182, 0x958ea8
    virtual bool HitTest(int32_t *outPart, int32_t x, int32_t y);        // 183, 0x958834
    virtual int32_t GetArrowWidth() { return GetThumbWidth(); }          // 184 (folded 0x756fca)
    virtual int32_t GetArrowHeight() { return GetThumbHeight(); }        // 185 (folded 0x7568b0)
    virtual uint32_t GetLine();                                          // 186, 0x958b3b
    virtual int32_t LineToValue(uint32_t line);                          // 187, 0x958d49
    virtual uint32_t GetPage();                                          // 188, 0x958ba6
    virtual int32_t PageToValue(uint32_t page);                          // 189, 0x958db7

    // Shared between cIGZWinSlider (+0xf8) and cIGZWinScrollbar (+0x144).
    void *GetWindow() override { return static_cast<cGZWin *>(this); }        // +0xf8/+0x144 slot 3 (folded 0x5b8509)
    int32_t GetValue() override { return cGZWinSlider::GetValue(); }          // +0xf8 slot 4 / +0x144 slot 6 (0x957fa3)
    bool SetValue(int32_t value) override { return cGZWinSlider::SetValue(value); } // +0xf8/+0x144 slot 5 (0x958268)

    // cIGZWinSlider override (+0xf8).
    using cGZWinSlider::GetDirection;
    using cGZWinSlider::GetImage;
    bool SetImage(cIGZLegacyImage *image, const int32_t *rect) override; // +0xf8 slot 12, 0x958f69

    // cIGZWinScrollbar (+0x144).
    cIGZWinSlider *GetSlider() override { return static_cast<cIGZWinSlider *>(this); } // 4, 0x958777
    bool SetRange(int32_t low, int32_t high) override;                                 // 7, 0x959099
    bool GetRange(int32_t *low, int32_t *high) override;                               // 8, 0x958c63
    bool SetScrollbarDirection(uint32_t direction);                                    // 9, 0x9590b9 (via cGZWinScrollbarFace)
    uint32_t GetDirection() override;                                                  // 10, 0x958d09
    bool SetPageSize(uint32_t size) override;                                          // 11, 0x9590e7
    uint32_t GetPageSize() override;                                                   // 12, 0x958d26
    bool SetLineSize(uint32_t size) override;                                          // 13, 0x95906d
    uint32_t GetLineSize() override;                                                   // 14, 0x958c4e
    void SetLinePageCount(int32_t lines, int32_t pages) override;                      // 15, 0x95903b
    void GetLinePageCount(int32_t *lines, int32_t *pages) override;                    // 16, 0x958c39
    bool SetImage(const int32_t *rect, cIGZLegacyImage *image, int32_t flag) override; // 17, 0x958e25
    bool GetImage(int32_t *rect, cIGZLegacyImage **image, int32_t *flag) override;     // 18, 0x958c11
    bool GetSizeLimits(int32_t *outLimits) override;                                   // 19, 0x958c7a

    // Non-virtual drawing helpers called by Draw().
    bool DrawImage();   // 0x959120: 12-tile horizontal strip (arrows, tiled middle, thumb)
    bool DrawDefault(); // 0x959443: solid arrow boxes, inverted track middle, thumb

    uint32_t mLineCount;       // +0x148 number of line steps across [mMin, mMax] (mMax - mMin at construction)
    uint32_t mPageCount;       // +0x14c number of page steps across [mMin, mMax] (mMax - mMin at construction)
    cRZStopwatch mRepeatTimer; // +0x150 mode-4 stopwatch for auto-repeat while arrow/page track is held
    int32_t mPressedPart;      // +0x168 active hit part (kPartNone..kPartThumb; 0 at construction)
    bool mPointerOnPressedPart; // +0x16c true while pointer stays over mPressedPart during capture
};
static_assert(offsetof(cGZWinScrollbar, mLineCount) == 0x148, "cGZWinScrollbar layout");
static_assert(offsetof(cGZWinScrollbar, mPageCount) == 0x14c, "cGZWinScrollbar layout");
static_assert(offsetof(cGZWinScrollbar, mRepeatTimer) == 0x150, "cGZWinScrollbar layout");
static_assert(offsetof(cGZWinScrollbar, mPressedPart) == 0x168, "cGZWinScrollbar layout");
static_assert(offsetof(cGZWinScrollbar, mPointerOnPressedPart) == 0x16c, "cGZWinScrollbar layout");
static_assert(sizeof(cGZWinScrollbar) == cGZWinScrollbar::kSize, "cGZWinScrollbar: 0x170 bytes");

// Our tables' addresses as link-time constants (cGZWinScrollbar.size.cpp, /alternatename).
extern "C" const OwnedVTable ts2_cGZWinScrollbar_vftable;
extern "C" const OwnedVTable ts2_cGZWinScrollbar_cIGZWinSlider_vftable;
extern "C" const OwnedVTable ts2_cGZWinScrollbar_cIGZWinScrollbar_vftable;
inline const void *cGZWinScrollbar::OwnVTable() { return &ts2_cGZWinScrollbar_vftable; }
inline const void *cGZWinScrollbar::OwnSliderVTable() { return &ts2_cGZWinScrollbar_cIGZWinSlider_vftable; }
inline const void *cGZWinScrollbar::OwnScrollbarVTable() { return &ts2_cGZWinScrollbar_cIGZWinScrollbar_vftable; }
// The constructor under a C name, for test stand-ins over callers that build scrollbars with `new`.
extern "C" const uint8_t cGZWinScrollbar_Constructor;
