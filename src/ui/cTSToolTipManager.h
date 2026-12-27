#pragma once
#include <cstddef>
#include <cstdint>

#include "gz/cGZScriptableControlSet.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZFont.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinText.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZCallbackTimer.h"
#include "ui/cGZWinToolTipMgr.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cIGZWinGen.h"
#include "ui/cTSWinCalloutBox.h"

// cTSToolTipManager (vtable 0xe02398, 0x80 bytes; RVAs 1.18.0.187): Sims 2 tooltip manager replacing the GZ default.
// Created by cTSUIServiceManager::SetUpToolTipManager (0x7436b1) and stored in 0x10de488.
//
// Supports three display modes parsed from the pipe-separated tooltip string:
//   mode 0: callout bubble (cTSWinCalloutBox) anchored to the request rect
//   mode 1 ("L"): corner panel (cIGZWinGen) with title, body, and optional left/right icons positioned above the UCP bar
//   mode 2 (hex script ID): custom UI script loaded via LoadUIScript and anchored via AnchorWindowToControl
//
// Also declares the two UI window helpers used by cTSToolTipManager (and external UI callers):
//   0x741a0c FitTextAndShiftSiblings (plus 0x741b1e ShiftSiblingCallback)
//   0xb6e230 SetWindowUint32Property
// (0x741b8f is owned by lane 261219bc cTSWinProcPopup::SnapWindowToAnchor.)
class cTSToolTipManager : public cIGZWinToolTipMgr {
public:
    static constexpr uint32_t kVTable = 0xe02398;
    static constexpr uint32_t kSize = 0x80;

    static constexpr uint32_t kMsgShowTimer = 0xca56dd76u;
    static constexpr uint32_t kMsgShow = 0x22c010d0u;
    static constexpr uint32_t kMsgUpdate = 0x22c010d1u;
    static constexpr uint32_t kMsgHide = 0x22c010d2u;
    static constexpr uint32_t kMsgSetTextColor = 0x22c010d5u;
    static constexpr uint32_t kMsgSetBgColor = 0x22c010d6u;
    static constexpr uint32_t kMsgHideAll = 0x22c010d8u;
    static constexpr uint32_t kMsgCustomShowNotify = 0x0ddefa33u;

    static constexpr uint32_t kTitleFontId = 0xe9c86c9du;
    static constexpr uint32_t kBodyFontId = 0xa85f1a83u;
    static constexpr uint32_t kImageGroupId = 0x499db772u;
    static constexpr uint32_t kCalloutBgInstanceId = 0x14416190u;
    static constexpr uint32_t kPanelBgInstanceId = 0x14416192u;
    static constexpr uint32_t kCalloutPropId = 0x0300d422u;
    static constexpr uint32_t kPanelTextColor = 0xffaebdffu;
    static constexpr uint32_t kControlIdDefault = 0x4c7c752bu;
    static constexpr uint32_t kControlIdLeftIcon = 0xac7c753eu;
    static constexpr uint32_t kUcpBarId = 0x77d986a1u;
    static constexpr uint32_t kUcpAnchorChildId = 0xa94e97eau;
    static constexpr uint32_t kCustomAnchorId = 0xaaaau;

    static constexpr uint32_t kInitShowDelayMs = 750;
    static constexpr uint32_t kShowDelayMs = 400;
    static constexpr uint32_t kHideDelayMs = 3000;

    enum Mode : uint32_t {
        kModeCallout = 0,
        kModePanel = 1,
        kModeCustomScript = 2,
    };

    static const void *OwnVTable();

    cTSToolTipManager();                    // 0x7cce38
    ~cTSToolTipManager() noexcept override; // 0x7cce9f (non-virtual in original; base cIGZWinToolTipMgr adds slot 6)
    cTSToolTipManager(const cTSToolTipManager &) = delete;
    cTSToolTipManager &operator=(const cTSToolTipManager &) = delete;

    // cIGZUnknown (slots 0..2).
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0 (folded 0x7ce06f; never hooked)
    uint32_t AddRef() override;                              // slot 1 (folded 0x148fb0)
    uint32_t Release() override;                             // slot 2, 0x7ce093

    // cIGZMessageTarget (slot 3).
    bool DoMessage(cGZMessage *message) override;            // slot 3, 0x7ccf7c

    // cIGZWinToolTipMgr (slots 4..5).
    bool Init(cIGZFont *font, int8_t padX, int8_t padY) override; // slot 4, 0x7cdb4e
    bool Shutdown() override;                                     // slot 5, 0x7ce0ba

    // Timer callbacks (cdecl).
    static void __cdecl OnShowTimer(void *data); // 0x7ce1c2
    static void __cdecl OnHideTimer(void *data); // 0x7ce1da

    uint32_t mRefCount = 0;                                    // +0x04
    bool mInitialized = false;                                 // +0x08
    bool mPendingShow = false;                                 // +0x09
    cRZAutoRefCount<cITSWinCalloutBox> mCalloutBox;            // +0x0c
    cRZAutoRefCount<cIGZBuffer> mCalloutBgImage;               // +0x10
    cRZCallbackTimer mShowTimer;                               // +0x14 (0x28 bytes)
    cRZCallbackTimer mHideTimer;                               // +0x3c (0x28 bytes)
    uint32_t mMode = kModeCallout;                             // +0x64
    cRZAutoRefCount<cIGZWinGen> mPanelWin;                     // +0x68
    cRZAutoRefCount<cIGZWinBitmap> mLeftIconWin;               // +0x6c
    cRZAutoRefCount<cIGZWinBitmap> mRightIconWin;              // +0x70
    cRZAutoRefCount<cIGZWinText> mTitleWin;                    // +0x74
    cRZAutoRefCount<cIGZWinText> mBodyWin;                     // +0x78
    cRZAutoRefCount<cIGZScriptableControlSet> mCustomScriptSet; // +0x7c
};

static_assert(offsetof(cTSToolTipManager, mRefCount) == 0x04, "cTSToolTipManager layout");
static_assert(offsetof(cTSToolTipManager, mInitialized) == 0x08, "cTSToolTipManager layout");
static_assert(offsetof(cTSToolTipManager, mPendingShow) == 0x09, "cTSToolTipManager layout");
static_assert(offsetof(cTSToolTipManager, mCalloutBox) == 0x0c, "cTSToolTipManager layout");
static_assert(offsetof(cTSToolTipManager, mCalloutBgImage) == 0x10, "cTSToolTipManager layout");
static_assert(offsetof(cTSToolTipManager, mShowTimer) == 0x14, "cTSToolTipManager layout");
static_assert(offsetof(cTSToolTipManager, mHideTimer) == 0x3c, "cTSToolTipManager layout");
static_assert(offsetof(cTSToolTipManager, mMode) == 0x64, "cTSToolTipManager layout");
static_assert(offsetof(cTSToolTipManager, mPanelWin) == 0x68, "cTSToolTipManager layout");
static_assert(offsetof(cTSToolTipManager, mLeftIconWin) == 0x6c, "cTSToolTipManager layout");
static_assert(offsetof(cTSToolTipManager, mRightIconWin) == 0x70, "cTSToolTipManager layout");
static_assert(offsetof(cTSToolTipManager, mTitleWin) == 0x74, "cTSToolTipManager layout");
static_assert(offsetof(cTSToolTipManager, mBodyWin) == 0x78, "cTSToolTipManager layout");
static_assert(offsetof(cTSToolTipManager, mCustomScriptSet) == 0x7c, "cTSToolTipManager layout");
static_assert(sizeof(cTSToolTipManager) == cTSToolTipManager::kSize, "cTSToolTipManager is 0x80 bytes");

// 0x741a0c (__cdecl): resizes textWin to fit its caption (restoring its original rect if it shrank) and grows container
// vertically while shifting overlapping siblings below textWin's original bottom edge (via 0x741b1e).
void __cdecl FitTextAndShiftSiblings(cIGZWin *container, cIGZWin *textWin);

// 0x741b1e (__cdecl): VisitChildren callback used by FitTextAndShiftSiblings.
bool __cdecl ShiftSiblingCallback(cIGZWin *container, uint32_t childId, void *childPtr, void *context);

// 0xb6e230 (__cdecl): updates or creates a uint32 cRZVariant property on win.
bool __cdecl SetWindowUint32Property(cIGZWin *win, uint32_t propId, uint32_t value);
