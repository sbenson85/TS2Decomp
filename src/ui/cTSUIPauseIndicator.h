#pragma once
// cTSUIPauseIndicator (0x3c bytes, vtable 0xdfb814): the "game is paused" banner the main toolbar puts over the lot view.
// It loads its layout from a UI script (0x8c364b93) of eight windows, takes them off the script's parent and adopts them
// into the window it is attached to, where the layout slot keeps them at the corners and edges of the area (the four
// corner pieces, the four edge strips between them). The window 0x6c364770 is the unpause button; a cTSUIPauseButtonHandler
// is its user data. RVAs are 1.18.0.187.
//
// Standalone shape: the toolbar's `new 0x3c` + constructor 0x774b40 is hooked to ConstructPauseIndicator, so every
// indicator carries our vtable; the destructor 0x774b99 and every slot are trapped under that hook.
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZAutoRefCount.h"
#include "ui/cTSUIPauseButtonHandler.h"

#include <cstddef>
#include <cstdint>

// The pause indicator's interface (iid 0xcc365db5).
class cITSUIPauseIndicator : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xcc365db5;

    // slot 3, 0x774ee6: the layout script loaded once; true when the indicator is loaded.
    virtual bool Load() = 0;
    // slot 4, 0x7755d2: every window and the handler let go; true.
    virtual bool Shutdown() = 0;
    // slot 5, 0x774ccd: the windows adopted into `parent` and the layout run over its area; false without a parent or
    // before Load.
    virtual bool Attach(cIGZWin *parent) = 0;
    // slot 6, 0x774e10: hidden and taken out of the parent it was attached to; true.
    virtual bool Detach() = 0;
    // slot 7, 0x7754b4: every window shown or hidden; true (nothing before Load).
    virtual bool SetVisible(bool visible) = 0;
    // slot 8, 0x7751a2: the windows placed in the area (left, top, right, bottom); true. Nothing before Load and Attach,
    // or when the area is too small for the corner pieces.
    virtual bool Layout(const int32_t *area) = 0;
    // slot 9, 0x775483: the paused state the indicator shows; the button is enabled while it is 1.
    virtual void SetState(uint32_t state) = 0;
    virtual ~cITSUIPauseIndicator() noexcept(false) = default; // slot 10, deleting destructor 0x774cae
};

class cTSUIPauseIndicator : public cITSUIPauseIndicator {
public:
    static constexpr uint32_t kVTable = 0xdfb814;
    static constexpr uint32_t kSize = 0x3c;
    static constexpr uint32_t kScriptId = 0x8c364b93;
    static constexpr uint32_t kFirstWindowId = 0x6c364770; // the eight windows' ids run on from here
    static constexpr int kWindowCount = 8;

    cTSUIPauseIndicator() = default; // 0x774b40
    ~cTSUIPauseIndicator() override;  // 0x774b99 (deleting: slot 10, 0x774cae)
    cTSUIPauseIndicator(const cTSUIPauseIndicator &) = delete;
    cTSUIPauseIndicator &operator=(const cTSUIPauseIndicator &) = delete;

    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0x775169
    uint32_t AddRef() override { return ++mRefCount; }       // slot 1 (folded 0x193620)
    uint32_t Release() override;                             // slot 2, 0x77518b
    bool Load() override;
    bool Shutdown() override;
    bool Attach(cIGZWin *parent) override;
    bool Detach() override;
    bool SetVisible(bool visible) override;
    bool Layout(const int32_t *area) override;
    void SetState(uint32_t state) override;

    using WindowRef = cRZAutoRefCount<cIGZWin>;
    // The eight windows, in the script's order and named by their place in Layout: the top left piece (the button), the
    // top strip, the top right piece, the left strip, the right strip, the bottom left piece, the bottom strip, the
    // bottom right piece.
    WindowRef mWindows[kWindowCount];                       // +0x04
    WindowRef mParent;                                      // +0x24 the window the pieces were adopted into
    uint32_t mRefCount = 0;                                 // +0x28
    uint32_t mState = 0;                                    // +0x2c
    bool mLoaded = false;                                   // +0x30
    cRZAutoRefCount<cTSUIPauseButtonHandler> mHandler;      // +0x34
    cRZAutoRefCount<cIGZWinBtn> mButton;                    // +0x38 the first window's button face
};

static_assert(sizeof(cTSUIPauseIndicator) == cTSUIPauseIndicator::kSize, "the size the game frees");
static_assert(offsetof(cTSUIPauseIndicator, mParent) == 0x24, "layout");
static_assert(offsetof(cTSUIPauseIndicator, mRefCount) == 0x28, "layout");
static_assert(offsetof(cTSUIPauseIndicator, mLoaded) == 0x30, "layout");
static_assert(offsetof(cTSUIPauseIndicator, mButton) == 0x38, "layout");

// Entry point at the original RVA (src/hook/tables/cTSUIPauseIndicator.cpp).
struct cTSUIPauseIndicatorAdapters {
    static cTSUIPauseIndicator *__fastcall Construct(void *memory); // 0x774b40
};
