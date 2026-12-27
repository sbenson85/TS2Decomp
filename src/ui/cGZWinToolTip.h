#pragma once
#include <cstddef>
#include <cstdint>

#include "game/owned.h"
#include "gz/cGZWin.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZFont.h"
#include "gz/cIGZUnknown.h"
#include "ui/GZWinHelpers.h"

// cIGZWinToolTip (iid 0x22c010cf, 6 slots): the tooltip face of cGZWinToolTip (+0xf8, vtable 0xe59068).
class cIGZWinToolTip : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x22c010cf;

    virtual cIGZWin *GetWindow() = 0;                                         // slot 3 (folded 0x5b8509)
    virtual bool SetFont(cIGZFont *font, int8_t padX, int8_t padY) = 0;       // slot 4, 0x96108a
    virtual bool SetRequest(const GZWinTooltipRequest *request) = 0;          // slot 5, 0x960c39
};

// cGZWinToolTip: floating tooltip window rendering multi-line caption text into an offscreen buffer with background
// fill, optional border, and anchor-relative placement clamped inside the main window (RVAs 1.18.0.187).
//
// Faces (RTTI order): cGZWin at +0 (vtable 0xe58da8, 175 slots), cIGZWinToolTip at +0xf8 (vtable 0xe59068, 6 slots).
// Size 0x138 (deleting destructor 0x960bf8 frees 0x138 bytes).
class cGZWinToolTip : public cGZWin, public cIGZWinToolTip {
public:
    static constexpr uint32_t kVTable = 0xe58da8;        // cGZWin face (+0)
    static constexpr uint32_t kToolTipVTable = 0xe59068; // cIGZWinToolTip face (+0xf8)
    static constexpr uint32_t kSize = 0x138;
    static constexpr uint32_t kBufferWidth = 0x100;
    static constexpr uint32_t kBufferHeight = 0x40;
    static const void *OwnVTable();
    static const void *OwnToolTipVTable();

    // Message IDs handled by DoMessage (0x960cf6).
    static constexpr uint32_t kMsgShow = 0xe2c7c838;
    static constexpr uint32_t kMsgHide = 0xe2c7c839;
    static constexpr uint32_t kMsgSetTextColor = 0xe2c7c83a;
    static constexpr uint32_t kMsgSetBgColor = 0xe2c7c83b;
    static constexpr uint32_t kMsgSetBorderColor = 0xe2c7c83c;

    // Placement bits in mTipFlags (high 16 bits; default 0x8000000 = below centered).
    static constexpr uint32_t kPlaceTopLeft = 0x00010000u;
    static constexpr uint32_t kPlaceLeftTop = 0x00020000u;
    static constexpr uint32_t kPlaceLeftCenter = 0x00040000u;
    static constexpr uint32_t kPlaceLeftBottom = 0x00080000u;
    static constexpr uint32_t kPlaceRightTop = 0x00100000u;
    static constexpr uint32_t kPlaceRightCenter = 0x00200000u;
    static constexpr uint32_t kPlaceRightBottom = 0x00400000u;
    static constexpr uint32_t kPlaceAboveLeft = 0x00800000u;
    static constexpr uint32_t kPlaceAboveCenter = 0x01000000u;
    static constexpr uint32_t kPlaceAboveRight = 0x02000000u;
    static constexpr uint32_t kPlaceBelowLeft = 0x04000000u;
    static constexpr uint32_t kPlaceBelowCenter = 0x08000000u;
    static constexpr uint32_t kPlaceBelowRight = 0x10000000u;
    static constexpr uint32_t kPlaceMask = 0xffff0000u;

    cGZWinToolTip();                     // 0x960b37
    ~cGZWinToolTip() noexcept override;  // 0x960bca (deleting: slot 170, 0x960bf8)
    cGZWinToolTip(const cGZWinToolTip &) = delete;
    cGZWinToolTip &operator=(const cGZWinToolTip &) = delete;

    // cIGZUnknown, shared by both faces (compiler emits the +0xf8 adjustor thunks).
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x961028 (thunk 0x961068)
    uint32_t AddRef() override { return cGZWin::AddRef(); }  // slot 1 (folded 0x15e520, thunk 0x5c51e5)
    uint32_t Release() override { return cGZWin::Release(); } // slot 2 (0x932619, thunk 0x5c6ab7)

    // cGZWin overrides (+0).
    bool DoMessage(cGZMessage *message) override;                          // slot 3, 0x960cf6
    bool Activate() override;                                              // slot 4, 0x960e65
    bool Teardown() override;                                              // slot 5, 0x9610e8
    bool ContainsScreenPoint(int32_t, int32_t) override { return false; }  // slot 77 (folded 0x1474b0)
    bool Draw() override;                                                  // slot 101, 0x960e3f
    bool ContainsPoint(uint32_t, uint32_t) override { return false; }      // slot 134 (folded 0x1474b0)
    bool ContainsParentPoint(int32_t, int32_t) override { return false; }  // slot 135 (folded 0x1474b0)

    // New virtual slots on cGZWin face (+0).
    virtual bool UpdateLayout();                                           // slot 173, 0x9615f7
    virtual void ConvertColor(uint32_t *outColor, uint32_t rgb);           // slot 174, 0x9615d2

    // cIGZWinToolTip overrides (+0xf8).
    cIGZWin *GetWindow() override { return this; }                         // slot 3 (folded 0x5b8509)
    bool SetFont(cIGZFont *font, int8_t padX, int8_t padY) override;       // slot 4, 0x96108a
    bool SetRequest(const GZWinTooltipRequest *request) override;          // slot 5, 0x960c39

    cIGZFont *mFont = nullptr;         // +0xfc counted font
    int8_t mPadX = 0;                  // +0x100 horizontal padding (signed)
    int8_t mPadY = 0;                  // +0x101 vertical padding (signed)
    cIGZBuffer *mBuffer = nullptr;     // +0x104 counted offscreen buffer (256x64)
    cGZRect mBufferRect{};             // +0x108 drawn sub-rect inside mBuffer (reset in UpdateLayout)
    cGZRect mAnchorRect{};             // +0x118 screen anchor rect copied from request
    uint32_t mTextColor = 0;           // +0x128 native text color
    uint32_t mBgColor = 0;             // +0x12c native background fill color
    uint32_t mBorderColor = 0;         // +0x130 native border color
    uint32_t mTipFlags = 0;            // +0x134 request flags (placement bits in high word)
};

static_assert(offsetof(cGZWinToolTip, mFont) == 0xfc, "cGZWinToolTip layout");
static_assert(offsetof(cGZWinToolTip, mPadX) == 0x100, "cGZWinToolTip layout");
static_assert(offsetof(cGZWinToolTip, mPadY) == 0x101, "cGZWinToolTip layout");
static_assert(offsetof(cGZWinToolTip, mBuffer) == 0x104, "cGZWinToolTip layout");
static_assert(offsetof(cGZWinToolTip, mBufferRect) == 0x108, "cGZWinToolTip layout");
static_assert(offsetof(cGZWinToolTip, mAnchorRect) == 0x118, "cGZWinToolTip layout");
static_assert(offsetof(cGZWinToolTip, mTextColor) == 0x128, "cGZWinToolTip layout");
static_assert(offsetof(cGZWinToolTip, mBgColor) == 0x12c, "cGZWinToolTip layout");
static_assert(offsetof(cGZWinToolTip, mBorderColor) == 0x130, "cGZWinToolTip layout");
static_assert(offsetof(cGZWinToolTip, mTipFlags) == 0x134, "cGZWinToolTip layout");
static_assert(sizeof(cGZWinToolTip) == cGZWinToolTip::kSize, "cGZWinToolTip is 0x138 bytes");

extern "C" const OwnedVTable ts2_cGZWinToolTip_vftable;
extern "C" const OwnedVTable ts2_cGZWinToolTip_cIGZWinToolTip_vftable;
inline const void *cGZWinToolTip::OwnVTable() { return &ts2_cGZWinToolTip_vftable; }
inline const void *cGZWinToolTip::OwnToolTipVTable() { return &ts2_cGZWinToolTip_cIGZWinToolTip_vftable; }

// 0x9611e0 (294 bytes, cdecl): truncates `text` to fit `maxWidth` pixels in `font`, appending localized ellipsis
// string 0x5377be31 from cGZWinCtrlMgr (or "...") and trimming trailing spaces/tabs. Returns true if truncated.
bool __cdecl GZWinToolTipTruncateToWidth(cRZString *text, uint32_t maxWidth, cIGZFont *font);

// 0x9ce130 (150 bytes, cdecl): draws the four edges of `rect` into `buffer` using DrawLine with `color` and
// `thickness`. Returns false on the first DrawLine failure, true if all four succeed.
bool __cdecl GZWinDrawBufferRectOutline(cIGZBuffer *buffer, const cGZRect *rect, uint32_t color, int32_t thickness);

struct cGZWinToolTipAdapters {
    static cGZWinToolTip *__fastcall Construct(void *memory, void *edx); // 0x960b37
};
