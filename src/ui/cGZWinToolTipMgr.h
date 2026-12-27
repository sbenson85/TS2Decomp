#pragma once
#include <cstddef>
#include <cstdint>

#include "game/owned.h"
#include "gz/cIGZFont.h"
#include "gz/cIGZMessageTarget.h"
#include "rz/cRZCallbackTimer.h"

class cIGZWinToolTip;
struct GZWinTooltipRequest;

// cIGZWinToolTipMgr (iid 0x22c010cd, 7 slots): single-face interface for the tooltip manager.
class cIGZWinToolTipMgr : public cIGZMessageTarget {
public:
    static constexpr uint32_t kIID = 0x22c010cd;

    virtual bool Init(cIGZFont *font, int8_t padX, int8_t padY) = 0; // slot 4, 0x960ed4
    virtual bool Shutdown() = 0;                                     // slot 5, 0x96112a
    virtual ~cIGZWinToolTipMgr() noexcept = default;                 // slot 6, 0x960c1a (deleting)
};

// cGZWinToolTipMgr (0x4c bytes, vtable 0xe59084, 7 slots; RVAs 1.18.0.187): listens for tooltip show/update/hide/color
// and timer-tick messages on the message server, manages a single cGZWinToolTip child (id 0x82f0121d) on the main
// window, and drives delayed show/hide transitions with a 750 ms repeating cRZCallbackTimer.
class cGZWinToolTipMgr : public cIGZWinToolTipMgr {
public:
    static constexpr uint32_t kVTable = 0xe59084;
    static constexpr uint32_t kSize = 0x4c;
    static constexpr uint32_t kToolTipWindowId = 0x82f0121du;
    static constexpr uint32_t kHideAllId = 0xdeadbeefu;
    static constexpr uint32_t kNoActiveId = 0xffffffffu;
    static constexpr uint32_t kTimerPeriodMs = 750; // 0x2ee
    static constexpr uint32_t kShowDelayTicks = 1;
    static constexpr uint32_t kHideDelayTicks = 3;
    static const void *OwnVTable();

    // Message IDs subscribed to on the message server and posted by TimerCallback / HandleTimerTick.
    static constexpr uint32_t kMsgShow = 0x22c010d0u;
    static constexpr uint32_t kMsgUpdate = 0x22c010d1u;
    static constexpr uint32_t kMsgHide = 0x22c010d2u;
    static constexpr uint32_t kMsgShown = 0x22c010d3u;
    static constexpr uint32_t kMsgHidden = 0x22c010d4u;
    static constexpr uint32_t kMsgSetTextColor = 0x22c010d5u;
    static constexpr uint32_t kMsgSetBgColor = 0x22c010d6u;
    static constexpr uint32_t kMsgHideAll = 0x22c010d8u;
    static constexpr uint32_t kMsgTimerTick = 0x533cca1eu;

    static cIGZUnknown *__cdecl Create();    // 0x960ce0 (COM class 0x22c010ce factory)
    cGZWinToolTipMgr();                      // 0x960b98
    ~cGZWinToolTipMgr() noexcept override;  // 0x960bea (deleting: slot 6, 0x960c1a)
    cGZWinToolTipMgr(const cGZWinToolTipMgr &) = delete;
    cGZWinToolTipMgr &operator=(const cGZWinToolTipMgr &) = delete;

    // cIGZUnknown (slots 0..2).
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0 (folded 0x7ce06f; not hooked)
    uint32_t AddRef() override;                              // slot 1 (folded 0x148fb0; already verified)
    uint32_t Release() override;                             // slot 2, 0x961073

    // cIGZMessageTarget (slot 3).
    bool DoMessage(cGZMessage *message) override;            // slot 3, 0x960dd3

    // cIGZWinToolTipMgr (slots 4..5).
    bool Init(cIGZFont *font, int8_t padX, int8_t padY) override; // slot 4, 0x960ed4
    bool Shutdown() override;                                     // slot 5, 0x96112a

    // Internal helpers called by DoMessage / Init.
    static cIGZWinToolTip *FindToolTip();                                      // 0x961306
    static void __cdecl TimerCallback(void *data);                             // 0x9615ba
    static bool __stdcall PostToolTipMessage(uint32_t msgId, uint32_t data1, uint32_t data2); // 0x961556
    bool ShowToolTip(uint32_t id);                                             // 0x961598
    bool HideToolTip(uint32_t id);                                             // 0x96136c
    bool HandleShow(cGZMessage *message);                                      // 0x96145e
    bool HandleUpdate(cGZMessage *message);                                    // 0x96151d
    void HandleHide(cGZMessage *message);                                      // 0x96150e
    bool HandleSetTextColor(cGZMessage *message);                              // 0x96143e
    bool HandleSetBgColor(cGZMessage *message);                                // 0x96141e
    bool HandleTimerTick(cGZMessage *message);                                 // 0x9613a8

    uint32_t mRefCount = 0;            // +0x04
    bool mInitialized = false;         // +0x08
    cRZCallbackTimer mTimer;           // +0x0c (0x28 bytes)
    uint32_t mShowDelayTicks = 0;      // +0x34
    uint32_t mHideDelayTicks = 0;      // +0x38
    uint32_t mTickCount = 0;           // +0x3c
    bool mVisible = false;             // +0x40
    uint32_t mNextId = 0;              // +0x44
    uint32_t mActiveId = kNoActiveId;  // +0x48
};

static_assert(offsetof(cGZWinToolTipMgr, mRefCount) == 0x04, "cGZWinToolTipMgr layout");
static_assert(offsetof(cGZWinToolTipMgr, mInitialized) == 0x08, "cGZWinToolTipMgr layout");
static_assert(offsetof(cGZWinToolTipMgr, mTimer) == 0x0c, "cGZWinToolTipMgr layout");
static_assert(offsetof(cGZWinToolTipMgr, mShowDelayTicks) == 0x34, "cGZWinToolTipMgr layout");
static_assert(offsetof(cGZWinToolTipMgr, mHideDelayTicks) == 0x38, "cGZWinToolTipMgr layout");
static_assert(offsetof(cGZWinToolTipMgr, mTickCount) == 0x3c, "cGZWinToolTipMgr layout");
static_assert(offsetof(cGZWinToolTipMgr, mVisible) == 0x40, "cGZWinToolTipMgr layout");
static_assert(offsetof(cGZWinToolTipMgr, mNextId) == 0x44, "cGZWinToolTipMgr layout");
static_assert(offsetof(cGZWinToolTipMgr, mActiveId) == 0x48, "cGZWinToolTipMgr layout");
static_assert(sizeof(cGZWinToolTipMgr) == cGZWinToolTipMgr::kSize, "cGZWinToolTipMgr is 0x4c bytes");

extern "C" const OwnedVTable ts2_cGZWinToolTipMgr_vftable;
inline const void *cGZWinToolTipMgr::OwnVTable() { return &ts2_cGZWinToolTipMgr_vftable; }

struct cGZWinToolTipMgrAdapters {
    static cGZWinToolTipMgr *__fastcall Construct(void *memory, void *edx); // 0x960b98
};
