#pragma once
#include <cstddef>
#include <cstdint>

#include "game/owned.h"
#include "gz/cGZWin.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZFont.h"
#include "gz/cIGZString.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/CountedRefVector.h"
#include "rz/cRZString.h"

// 0x92c990 as the callout boxes and the HTML window's tables (gz/HTMLTableElements) call it, without an offset or a clip
// rectangle: `dstRect` covered with copies of `srcRect`.
bool TileBlt(cIGZBuffer *dst, cIGZBuffer *src, const cGZRect *srcRect, const cGZRect *dstRect);

// Interface for cTSWinCalloutBox (IID 0xc9b432cf, 25 slots, +0 face; vtable 0xe88e0c).
// Callout / tooltip bubble window with optional title, body text, icon, progress bar,
// 5x5 tiled background with directional tail, and anchor/bounds placement.
class cITSWinCalloutBox : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xc9b432cf;

    virtual cIGZWin *AsIGZWin() = 0;                                                              // 3 (folded 0x1c04e0)
    virtual void SetBackgroundImage(cIGZBuffer *img, int32_t borderX, int32_t borderY) = 0;       // 4 (0xb6cda0)
    virtual cIGZBuffer *GetBackgroundImage() = 0;                                                 // 5 (folded 0x96d2c0)
    virtual void SetTitle(const cIGZString *title) = 0;                                           // 6 (0xb6d0c0)
    virtual cIGZString *GetTitle() = 0;                                                           // 7 (0xb6b930)
    virtual void SetText(const cIGZString *text) = 0;                                             // 8 (0xb6d020)
    virtual cIGZString *GetText() = 0;                                                            // 9 (0xb6b920)
    virtual void SetTitleFontId(uint32_t fontId) = 0;                                             // 10 (0xb6d100)
    virtual void SetTextFontId(uint32_t fontId) = 0;                                              // 11 (0xb6d060)
    virtual void SetIconImage(cIGZBuffer *img) = 0;                                               // 12 (0xb6cea0)
    virtual cIGZBuffer *GetIconImage() = 0;                                                       // 13 (folded 0x142950)
    virtual uint32_t GetIconWidth() = 0;                                                          // 14 (0xb6b8f0)
    virtual uint32_t GetIconHeight() = 0;                                                         // 15 (0xb6b8d0)
    virtual void SetProgressBar(cIGZBuffer *img, uint32_t repeatCount, float fillFraction) = 0;   // 16 (0xb6cf10)
    virtual void SetAnchorPoint(const cGZPoint *pt) = 0;                                          // 17 (0xb6cfe0)
    virtual cGZPoint *GetAnchorPoint() = 0;                                                       // 18 (0xb6b910)
    virtual void SetAnchorOffsetRect(const cGZRect *rect) = 0;                                    // 19 (0xb6cd50)
    virtual cGZRect *GetAnchorOffsetRect() = 0;                                                   // 20 (0xb6b8c0)
    virtual void SetBoundsRect(const cGZRect *rect) = 0;                                          // 21 (0xb6ce40)
    virtual cGZRect *GetBoundsRect() = 0;                                                         // 22 (folded 0x142710)
    virtual void SetMaxTextWidth(int32_t maxWidth) = 0;                                           // 23 (folded 0x7c5b30)
    virtual uint32_t GetTextFontId() = 0;                                                         // 24 (folded 0x1427a0)
};

// Interface for cTSWinMultiIconCalloutBox (IID 0x14ed19a7, 27 slots, +0x214 face; vtable 0xe894c0).
class cITSWinMultiIconCalloutBox : public cITSWinCalloutBox {
public:
    static constexpr uint32_t kIid = 0x14ed19a7;

    virtual void SetLayoutMode(uint32_t mode) = 0;    // 25 (folded 0x1eeb80)
    virtual void SetIconSpacing(int32_t spacing) = 0; // 26 (folded 0x20daf0)
};

// cTSWinCalloutBox: callout bubble window (CLSID 0xc9b432d0; RVAs 1.18.0.187).
// Faces (RTTI order): cITSWinCalloutBox at +0 (vtable 0xe88e0c, 25 slots), cGZWin at +4 (vtable 0xe88e74, 173 slots).
// Size 0x214. Created only by COM factory 0xb6b5d0 (registered by cTSUICOMDirector) and as base of
// cTSWinMultiIconCalloutBox.
class cTSWinCalloutBox : public cITSWinCalloutBox, public cGZWin {
public:
    static constexpr uint32_t kClassId = 0xc9b432d0;
    // Original vtables: cITSWinCalloutBox +0 (0xe88e0c, 25 slots), cGZWin +4 (0xe88e74, 173 slots).
    static constexpr uint32_t kSize = 0x214;

    static constexpr uint32_t kWindowId = 0x2aab8cc1;
    static constexpr uint32_t kDefaultFontId = 0x68963c4c;
    static constexpr int32_t kDefaultMaxTextWidth = 240;
    static constexpr int32_t kDefaultBorderX = 8;
    static constexpr int32_t kDefaultBorderY = 3;
    static constexpr uint32_t kTextColorDefault = 0x8000000u;
    static constexpr uint32_t kBufferLockFlags = 0x8010u;
    static constexpr uint32_t kTimerMessageType = 0x1cu;

    static constexpr uint32_t kDirtyMeasure = 1u;
    static constexpr uint32_t kDirtyPlacement = 2u;
    static constexpr uint32_t kDirtyRender = 4u;

    enum TailSide : uint8_t {
        kTailRight = 0,  // bubble left of anchor, tail on right edge
        kTailBottom = 1, // bubble above anchor, tail on bottom edge
        kTailLeft = 2,   // bubble right of anchor, tail on left edge
        kTailTop = 3,    // bubble below anchor, tail on top edge
        kTailNone = 4,
    };

    static const void *OwnFaceVTable();
    static const void *OwnVTable();

    static cITSWinCalloutBox *__cdecl Create(); // 0xb6b5d0: COM factory

    cTSWinCalloutBox();                    // 0xb6b1c0
    ~cTSWinCalloutBox() noexcept override; // 0xb6b3b0 (deleting: face +4 slot 170, 0xb6b560, thunk 0xb6b558)
    cTSWinCalloutBox(const cTSWinCalloutBox &) = delete;
    cTSWinCalloutBox &operator=(const cTSWinCalloutBox &) = delete;

    // cIGZUnknown, shared by both faces (compiler emits +4 adjustor thunks).
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0, 0xb6ba40 (thunk 0xb6ba67)
    uint32_t AddRef() override { return cGZWin::AddRef(); }  // 1 (folded 0x15e520)
    uint32_t Release() override { return cGZWin::Release(); } // 2 (0x932619)

    // cITSWinCalloutBox (face at +0).
    cIGZWin *AsIGZWin() override { return static_cast<cGZWin *>(this); }                      // 3 (folded 0x1c04e0)
    void SetBackgroundImage(cIGZBuffer *img, int32_t borderX, int32_t borderY) override;      // 4, 0xb6cda0
    cIGZBuffer *GetBackgroundImage() override { return mBackgroundImage.Get(); }              // 5 (folded 0x96d2c0)
    void SetTitle(const cIGZString *title) override;                                          // 6, 0xb6d0c0
    cIGZString *GetTitle() override { return &mTitle; }                                       // 7, 0xb6b930
    void SetText(const cIGZString *text) override;                                            // 8, 0xb6d020
    cIGZString *GetText() override { return &mText; }                                         // 9, 0xb6b920
    void SetTitleFontId(uint32_t fontId) override;                                            // 10, 0xb6d100
    void SetTextFontId(uint32_t fontId) override;                                             // 11, 0xb6d060
    void SetIconImage(cIGZBuffer *img) override;                                              // 12, 0xb6cea0
    cIGZBuffer *GetIconImage() override { return mIconImage.Get(); }                          // 13 (folded 0x142950)
    uint32_t GetIconWidth() override;                                                         // 14, 0xb6b8f0
    uint32_t GetIconHeight() override;                                                        // 15, 0xb6b8d0
    void SetProgressBar(cIGZBuffer *img, uint32_t repeatCount, float fillFraction) override;  // 16, 0xb6cf10
    void SetAnchorPoint(const cGZPoint *pt) override;                                         // 17, 0xb6cfe0
    cGZPoint *GetAnchorPoint() override { return &mAnchorPoint; }                             // 18, 0xb6b910
    void SetAnchorOffsetRect(const cGZRect *rect) override;                                   // 19, 0xb6cd50
    cGZRect *GetAnchorOffsetRect() override { return &mAnchorOffsetRect; }                    // 20, 0xb6b8c0
    void SetBoundsRect(const cGZRect *rect) override;                                         // 21, 0xb6ce40
    cGZRect *GetBoundsRect() override { return &mBoundsRect; }                                // 22 (folded 0x142710)
    void SetMaxTextWidth(int32_t maxWidth) override { mMaxTextWidth = maxWidth; }             // 23 (folded 0x7c5b30)
    uint32_t GetTextFontId() override { return mTextFontId; }                                 // 24 (folded 0x1427a0)

    // cGZWin overrides (face at +4).
    bool DoMessage(cGZMessage *message) override;     // 3, 0xb6b590
    bool Activate() override;                         // 4, 0xb6b940
    bool Teardown() override;                         // 5, 0xb6d190
    void SetVisible(uint32_t visible) override;       // 84, 0xb6d150
    bool Draw() override;                             // 101, 0xb6b640

    // Internal helpers (non-virtual).
    void MarkDirty(uint32_t flags);                   // 0xb6ce90
    void UpdateLayoutAndRender();                     // 0xb6ba70

    // Fields past cITSWinCalloutBox (+0) and cGZWin (+4..+0xfb).
    cGZRect mBoundsRect;                              // +0xfc clamping rectangle for bubble placement
    cGZPoint mAnchorPoint;                            // +0x10c target point the tail aims at
    cRZString mTitle;                                 // +0x114 title line text
    cRZString mText;                                  // +0x134 body text
    cGZRect mAnchorOffsetRect;                        // +0x154 clearance offsets around anchor (-28,-28,28,28)
    int32_t mMaxTextWidth;                            // +0x164 initial FitRect wrap width (default 240)
    uint32_t mTextFontId;                             // +0x168 font id stored by SetTextFontId
    cRZAutoRefCount<cIGZBuffer> mBackgroundImage;     // +0x16c 5x5 tiled bubble background & tail sheet
    cRZAutoRefCount<cIGZBuffer> mIconImage;           // +0x170 single icon drawn on left of bubble
    cRZAutoRefCount<cIGZFont> mTitleFont;             // +0x174 font for title & BeginDraw/EndDraw
    cRZAutoRefCount<cIGZFont> mTextFont;              // +0x178 font for body text
    cRZAutoRefCount<cIGZBuffer> mProgressBarImage;    // +0x17c two-row meter strip (top filled, bottom empty)
    // Never set: nulled by the ctor (0xb6b1c0), released by Teardown (0xb6d190) and the dtor (0xb6b3b0); none of the
    // class's 31 functions stores to it.
    cRZAutoRefCount<cIGZUnknown> mUnidentified180;    // +0x180
    cRZAutoRefCount<cIGZBuffer> mOffscreenBuffer;     // +0x184 cached rendered bubble + text buffer
    int32_t mContentWidth;                            // +0x188 measured content width (title/text/bar)
    int32_t mContentHeight;                           // +0x18c measured content height (+2 after bubble height)
    int32_t mBubbleWidth;                             // +0x190 bubble body width
    int32_t mBubbleHeight;                            // +0x194 bubble body height
    uint8_t mTailSide;                                // +0x198 TailSide (ctor 4 = none)
    cGZRect mAreaRect;                                // +0x19c total window area (bubble + tail overhang)
    cGZRect mTailRect;                                // +0x1ac tail piece rectangle in parent coordinates
    cGZRect mProgressBarRect;                         // +0x1bc progress bar rectangle relative to content origin
    cGZRect mTitleRect;                               // +0x1cc measured/positioned title rectangle
    cGZRect mTextRect;                                // +0x1dc measured/positioned body text rectangle
    uint32_t mProgressBarRepeat;                      // +0x1ec multiplier for progress bar image width
    int32_t mHeaderHeight;                            // +0x1f0 title-band divider height (titleH + borderY + 3)
    float mProgressFill;                              // +0x1f4 progress fill fraction clamped to [0, 1]
    int32_t mBorderX;                                 // +0x1f8 horizontal inner border padding
    int32_t mBorderY;                                 // +0x1fc vertical inner border padding
    cGZRect mBubbleRect;                              // +0x200 bubble body rectangle in parent coordinates
    uint32_t mDirtyFlags;                             // +0x210 bitmask: 1 measure, 2 placement, 4 render
};

// cTSWinMultiIconCalloutBox: callout bubble supporting multiple icon images (CLSID 0x54ed19d7; RVAs 1.18.0.187).
// Faces (RTTI order): cTSWinCalloutBox (+0 vtable 0xe891a0, +4 vtable 0xe89208),
// cITSWinMultiIconCalloutBox at +0x214 (vtable 0xe894c0, 27 slots). Size 0x22c.
// Created only by COM factory 0xb6d340 (registered by cTSUICOMDirector).
class cTSWinMultiIconCalloutBox : public cTSWinCalloutBox, public cITSWinMultiIconCalloutBox {
public:
    static constexpr uint32_t kClassId = 0x54ed19d7;
    // Original vtables: +0 (0xe891a0, 25 slots), +4 (0xe89208, 173 slots), +0x214 (0xe894c0, 27 slots).
    static constexpr uint32_t kSize = 0x22c;

    enum LayoutMode : uint32_t {
        kLayoutSingle = 0,     // delegate to base single icon
        kLayoutVertical = 1,   // append icons stacked vertically with mIconSpacing
        kLayoutHorizontal = 2, // append icons arranged horizontally with 4 px gap
    };

    static const void *OwnFaceVTable();
    static const void *OwnVTable();
    static const void *OwnMultiFaceVTable();

    static cITSWinMultiIconCalloutBox *__cdecl Create(); // 0xb6d340: COM factory (returns +0x214 face)

    cTSWinMultiIconCalloutBox();                    // 0xb6d250
    ~cTSWinMultiIconCalloutBox() noexcept override; // 0xb6d2c0 (deleting: face +4 slot 170, 0xb6d300, thunk 0xb6d2ed)
    cTSWinMultiIconCalloutBox(const cTSWinMultiIconCalloutBox &) = delete;
    cTSWinMultiIconCalloutBox &operator=(const cTSWinMultiIconCalloutBox &) = delete;

    // cIGZUnknown across all three faces (compiler emits +4 and +0x214 adjustor thunks).
    bool QueryInterface(uint32_t riid, void **ppv) override;  // 0, 0xb6d6d0 (thunks 0xb6d71b, 0xb6d723)
    uint32_t AddRef() override { return cGZWin::AddRef(); }   // 1 (folded 0x15e520)
    uint32_t Release() override { return cGZWin::Release(); } // 2 (0x932619)

    // cITSWinCalloutBox overrides (satisfy both +0 and +0x214 cITSWinCalloutBox subobjects).
    cIGZWin *AsIGZWin() override { return cTSWinCalloutBox::AsIGZWin(); } // 3 (0xb6d330)
    void SetBackgroundImage(cIGZBuffer *img, int32_t borderX, int32_t borderY) override
    {
        cTSWinCalloutBox::SetBackgroundImage(img, borderX, borderY);
    } // 4 (0xb6d750)
    cIGZBuffer *GetBackgroundImage() override { return cTSWinCalloutBox::GetBackgroundImage(); } // 5 (0xb6d5f0)
    void SetTitle(const cIGZString *title) override { cTSWinCalloutBox::SetTitle(title); }       // 6 (0xb6d8f0)
    cIGZString *GetTitle() override { return cTSWinCalloutBox::GetTitle(); }                     // 7 (0xb6d6b0)
    void SetText(const cIGZString *text) override { cTSWinCalloutBox::SetText(text); }           // 8 (0xb6d8d0)
    cIGZString *GetText() override { return cTSWinCalloutBox::GetText(); }                       // 9 (0xb6d690)
    void SetTitleFontId(uint32_t fontId) override { cTSWinCalloutBox::SetTitleFontId(fontId); }  // 10 (0xb6d900)
    void SetTextFontId(uint32_t fontId) override { cTSWinCalloutBox::SetTextFontId(fontId); }    // 11 (0xb6d8e0)
    void SetIconImage(cIGZBuffer *img) override;                                                 // 12, 0xb6d770
    cIGZBuffer *GetIconImage() override { return cTSWinCalloutBox::GetIconImage(); }             // 13 (0xb6d610)
    uint32_t GetIconWidth() override;                                                            // 14, 0xb6d650
    uint32_t GetIconHeight() override;                                                           // 15, 0xb6d620
    void SetProgressBar(cIGZBuffer *img, uint32_t repeatCount, float fillFraction) override;     // 16, 0xb6d880
    void SetAnchorPoint(const cGZPoint *pt) override { cTSWinCalloutBox::SetAnchorPoint(pt); }   // 17 (0xb6d8c0)
    cGZPoint *GetAnchorPoint() override { return cTSWinCalloutBox::GetAnchorPoint(); }           // 18 (0xb6d680)
    void SetAnchorOffsetRect(const cGZRect *rect) override { cTSWinCalloutBox::SetAnchorOffsetRect(rect); } // 19 (0xb6d740)
    cGZRect *GetAnchorOffsetRect() override { return cTSWinCalloutBox::GetAnchorOffsetRect(); }  // 20 (0xb6d5e0)
    void SetBoundsRect(const cGZRect *rect) override { cTSWinCalloutBox::SetBoundsRect(rect); }  // 21 (0xb6d760)
    cGZRect *GetBoundsRect() override { return cTSWinCalloutBox::GetBoundsRect(); }              // 22 (0xb6d600)
    void SetMaxTextWidth(int32_t maxWidth) override { cTSWinCalloutBox::SetMaxTextWidth(maxWidth); } // 23 (0xb6d8b0)
    uint32_t GetTextFontId() override { return cTSWinCalloutBox::GetTextFontId(); }              // 24 (0xb6d6a0)

    // cITSWinMultiIconCalloutBox (face at +0x214).
    void SetLayoutMode(uint32_t mode) override { mLayoutMode = mode; }       // 25 (folded 0x1eeb80)
    void SetIconSpacing(int32_t spacing) override { mIconSpacing = spacing; } // 26 (folded 0x20daf0)

    // cGZWin overrides (face at +4).
    bool Draw() override; // 101, 0xb6d3b0

    // Fields past cTSWinCalloutBox (+0..+0x213) and cITSWinMultiIconCalloutBox vptr (+0x214).
    CountedHeapVector mIconImages; // +0x218 vector of counted cIGZBuffer* icons
    uint32_t mLayoutMode;          // +0x224 LayoutMode (0 single, 1 vertical, 2 horizontal)
    int32_t mIconSpacing;          // +0x228 vertical pixel spacing between icons in mode 1
};

extern "C" const OwnedVTable ts2_cTSWinCalloutBox_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinCalloutBox_vftable;
extern "C" const OwnedVTable ts2_cTSWinMultiIconCalloutBox_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinMultiIconCalloutBox_vftable;
extern "C" const OwnedVTable ts2_cTSWinMultiIconCalloutBox_multi_vftable;

inline const void *cTSWinCalloutBox::OwnFaceVTable() { return &ts2_cTSWinCalloutBox_face_vftable; }
inline const void *cTSWinCalloutBox::OwnVTable() { return &ts2_cTSWinCalloutBox_vftable; }
inline const void *cTSWinMultiIconCalloutBox::OwnFaceVTable() { return &ts2_cTSWinMultiIconCalloutBox_face_vftable; }
inline const void *cTSWinMultiIconCalloutBox::OwnVTable() { return &ts2_cTSWinMultiIconCalloutBox_vftable; }
inline const void *cTSWinMultiIconCalloutBox::OwnMultiFaceVTable()
{
    return &ts2_cTSWinMultiIconCalloutBox_multi_vftable;
}

static_assert(sizeof(cTSWinCalloutBox) == cTSWinCalloutBox::kSize, "cTSWinCalloutBox size");
static_assert(offsetof(cTSWinCalloutBox, mBoundsRect) == 0xfc, "mBoundsRect");
static_assert(offsetof(cTSWinCalloutBox, mAnchorPoint) == 0x10c, "mAnchorPoint");
static_assert(offsetof(cTSWinCalloutBox, mTitle) == 0x114, "mTitle");
static_assert(offsetof(cTSWinCalloutBox, mText) == 0x134, "mText");
static_assert(offsetof(cTSWinCalloutBox, mAnchorOffsetRect) == 0x154, "mAnchorOffsetRect");
static_assert(offsetof(cTSWinCalloutBox, mMaxTextWidth) == 0x164, "mMaxTextWidth");
static_assert(offsetof(cTSWinCalloutBox, mTextFontId) == 0x168, "mTextFontId");
static_assert(offsetof(cTSWinCalloutBox, mBackgroundImage) == 0x16c, "mBackgroundImage");
static_assert(offsetof(cTSWinCalloutBox, mIconImage) == 0x170, "mIconImage");
static_assert(offsetof(cTSWinCalloutBox, mTitleFont) == 0x174, "mTitleFont");
static_assert(offsetof(cTSWinCalloutBox, mTextFont) == 0x178, "mTextFont");
static_assert(offsetof(cTSWinCalloutBox, mProgressBarImage) == 0x17c, "mProgressBarImage");
static_assert(offsetof(cTSWinCalloutBox, mUnidentified180) == 0x180, "mUnidentified180");
static_assert(offsetof(cTSWinCalloutBox, mOffscreenBuffer) == 0x184, "mOffscreenBuffer");
static_assert(offsetof(cTSWinCalloutBox, mContentWidth) == 0x188, "mContentWidth");
static_assert(offsetof(cTSWinCalloutBox, mContentHeight) == 0x18c, "mContentHeight");
static_assert(offsetof(cTSWinCalloutBox, mBubbleWidth) == 0x190, "mBubbleWidth");
static_assert(offsetof(cTSWinCalloutBox, mBubbleHeight) == 0x194, "mBubbleHeight");
static_assert(offsetof(cTSWinCalloutBox, mTailSide) == 0x198, "mTailSide");
static_assert(offsetof(cTSWinCalloutBox, mAreaRect) == 0x19c, "mAreaRect");
static_assert(offsetof(cTSWinCalloutBox, mTailRect) == 0x1ac, "mTailRect");
static_assert(offsetof(cTSWinCalloutBox, mProgressBarRect) == 0x1bc, "mProgressBarRect");
static_assert(offsetof(cTSWinCalloutBox, mTitleRect) == 0x1cc, "mTitleRect");
static_assert(offsetof(cTSWinCalloutBox, mTextRect) == 0x1dc, "mTextRect");
static_assert(offsetof(cTSWinCalloutBox, mProgressBarRepeat) == 0x1ec, "mProgressBarRepeat");
static_assert(offsetof(cTSWinCalloutBox, mHeaderHeight) == 0x1f0, "mHeaderHeight");
static_assert(offsetof(cTSWinCalloutBox, mProgressFill) == 0x1f4, "mProgressFill");
static_assert(offsetof(cTSWinCalloutBox, mBorderX) == 0x1f8, "mBorderX");
static_assert(offsetof(cTSWinCalloutBox, mBorderY) == 0x1fc, "mBorderY");
static_assert(offsetof(cTSWinCalloutBox, mBubbleRect) == 0x200, "mBubbleRect");
static_assert(offsetof(cTSWinCalloutBox, mDirtyFlags) == 0x210, "mDirtyFlags");

static_assert(sizeof(cTSWinMultiIconCalloutBox) == cTSWinMultiIconCalloutBox::kSize, "cTSWinMultiIconCalloutBox size");
static_assert(offsetof(cTSWinMultiIconCalloutBox, mIconImages) == 0x218, "mIconImages");
static_assert(offsetof(cTSWinMultiIconCalloutBox, mLayoutMode) == 0x224, "mLayoutMode");
static_assert(offsetof(cTSWinMultiIconCalloutBox, mIconSpacing) == 0x228, "mIconSpacing");
