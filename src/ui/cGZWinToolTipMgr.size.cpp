#include "ui/cGZWinToolTipMgr.h"

#include <new>

#include "gz/cGZClipboardManagerClipboard.h"
#include "gz/cGZMessageServer.h"
#include "gz/cGZWinMgrW32.h"
#include "ifaces/cIGZWin.h"
#include "misc/UtilitiesC.h"
#include "ui/GZWinHelpers.h"
#include "ui/cGZWinToolTip.h"

#pragma comment(linker, "/alternatename:_ts2_cGZWinToolTipMgr_vftable=??_7cGZWinToolTipMgr@@6B@")

namespace {

constexpr uint32_t kUnknownIID = 1;

constexpr uint32_t kAddNotifications[] = {
    cGZWinToolTipMgr::kMsgTimerTick,
    cGZWinToolTipMgr::kMsgShow,
    cGZWinToolTipMgr::kMsgUpdate,
    cGZWinToolTipMgr::kMsgHide,
    cGZWinToolTipMgr::kMsgSetTextColor,
    cGZWinToolTipMgr::kMsgSetBgColor,
    cGZWinToolTipMgr::kMsgHideAll,
};

constexpr uint32_t kRemoveNotifications[] = {
    cGZWinToolTipMgr::kMsgTimerTick,
    cGZWinToolTipMgr::kMsgShow,
    cGZWinToolTipMgr::kMsgHide,
    cGZWinToolTipMgr::kMsgUpdate,
    cGZWinToolTipMgr::kMsgSetTextColor,
    cGZWinToolTipMgr::kMsgSetBgColor,
    cGZWinToolTipMgr::kMsgHideAll,
};

cIGZWinMgr *WindowManager()
{
    return static_cast<cIGZWinMgr *>(GetCachedServiceObjectD());
}

} // namespace

// 0x960ce0 (22 bytes)
cIGZUnknown *__cdecl cGZWinToolTipMgr::Create()
{
    return new cGZWinToolTipMgr;
}

// 0x960b98 (50 bytes)
cGZWinToolTipMgr::cGZWinToolTipMgr() = default;

// 0x960bea (14 bytes; deleting destructor 0x960c1a)
cGZWinToolTipMgr::~cGZWinToolTipMgr() noexcept = default;

// 0x7ce06f (36 bytes, folded across unrelated classes; implemented here, never hooked)
bool cGZWinToolTipMgr::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid == kUnknownIID || riid == cIGZWinToolTipMgr::kIID) {
        *ppv = this;
        AddRef();
        return true;
    }
    return false;
}

// 0x148fb0 (folded, already verified)
uint32_t cGZWinToolTipMgr::AddRef()
{
    return ++mRefCount;
}

// 0x961073 (23 bytes)
uint32_t cGZWinToolTipMgr::Release()
{
    if (static_cast<int32_t>(mRefCount) > 1) {
        return --mRefCount;
    }
    // ORIGINAL-BUG: deleting while initialized does not unregister notifications or destroy the tooltip child.
    delete this;
    return 0;
}

// 0x960dd3 (108 bytes)
bool cGZWinToolTipMgr::DoMessage(cGZMessage *message)
{
    switch (message->mId) {
    case kMsgShow:
        HandleShow(message);
        return true;
    case kMsgUpdate:
        HandleUpdate(message);
        return true;
    case kMsgHideAll:
        message->mData1 = kHideAllId;
        HandleHide(message);
        return true;
    case kMsgHide:
        HandleHide(message);
        return true;
    case kMsgSetTextColor:
        HandleSetTextColor(message);
        return true;
    case kMsgSetBgColor:
        HandleSetBgColor(message);
        return true;
    case kMsgTimerTick:
        HandleTimerTick(message);
        return true;
    default:
        return false;
    }
}

// 0x960ed4 (340 bytes)
bool cGZWinToolTipMgr::Init(cIGZFont *font, int8_t padX, int8_t padY)
{
    if (mInitialized) {
        return true;
    }

    cIGZWinMgr *const winMgr = WindowManager();
    if (!winMgr) {
        return true;
    }

    auto *const mainWin = As<ifaces::cIGZWin>(winMgr->GetMainWindow());
    if (!mainWin) {
        return true;
    }

    if (cIGZMessageServer *const server = GetMessageServer()) {
        for (const uint32_t id : kAddNotifications) {
            server->AddNotification(this, id);
        }
    }

    cIGZWinToolTip *const tip = new cGZWinToolTip();
    tip->AddRef();
    tip->SetFont(font, padX, padY);
    cIGZWin *const tipWin = tip->GetWindow();
    tipWin->SetID(kToolTipWindowId);
    tipWin->Hide();
    const bool added = mainWin->InsertChild(As<ifaces::cIGZWin>(tipWin));
    tip->Release();
    if (added) {
        mTimer.SetPeriod(kTimerPeriodMs);
        // UNKNOWN: cRZCallbackTimer::SetUnidentified10(750) sets an unidentified timer field (see cRZCallbackTimer.h).
        mTimer.SetUnidentified10(kTimerPeriodMs);
        mTimer.SetCallback(&TimerCallback, nullptr);
        mInitialized = true;
        return true;
    }

    // ORIGINAL-BUG: Shutdown() returns early while mInitialized is false, so the 7 AddNotification subscriptions stay registered.
    Shutdown();
    return false;
}

// 0x96112a (182 bytes)
bool cGZWinToolTipMgr::Shutdown()
{
    if (!mInitialized) {
        return true;
    }

    mTimer.Stop();
    if (cIGZMessageServer *const server = GetMessageServer()) {
        for (const uint32_t id : kRemoveNotifications) {
            server->RemoveNotification(this, id);
        }
    }

    if (cIGZWinMgr *const winMgr = WindowManager()) {
        if (auto *const mainWin = As<ifaces::cIGZWin>(winMgr->GetMainWindow())) {
            if (auto *const tipWin = static_cast<ifaces::cIGZWin *>(mainWin->GetChildWindowFromID(kToolTipWindowId))) {
                mainWin->DestroyWindow(tipWin);
            }
        }
    }

    mInitialized = false;
    return true;
}

// 0x961306 (102 bytes)
cIGZWinToolTip *cGZWinToolTipMgr::FindToolTip()
{
    cIGZWinMgr *const winMgr = WindowManager();
    if (!winMgr) {
        return nullptr;
    }

    auto *const mainWin = As<ifaces::cIGZWin>(winMgr->GetMainWindow());
    if (!mainWin) {
        return nullptr;
    }

    void *rawTip = nullptr;
    if (!mainWin->GetChildInterface(kToolTipWindowId, cIGZWinToolTip::kIID, &rawTip)) {
        return nullptr;
    }

    auto *const tip = static_cast<cIGZWinToolTip *>(rawTip);
    const bool registered = winMgr->IsWindowRegistered(tip->GetWindow());
    // Match original: releases the local QI ref; the main window child tree holds the owning reference.
    tip->Release();
    return registered ? tip : nullptr;
}

// 0x9615ba (24 bytes)
void __cdecl cGZWinToolTipMgr::TimerCallback(void *)
{
    if (cIGZMessageServer *const server = GetMessageServer()) {
        cGZMessage message{kMsgTimerTick, 0, 0, 0};
        server->MessagePost(&message, false);
    }
}

// 0x961556 (66 bytes)
bool __stdcall cGZWinToolTipMgr::PostToolTipMessage(uint32_t msgId, uint32_t data1, uint32_t data2)
{
    cIGZWinToolTip *const tip = FindToolTip();
    if (!tip) {
        return false;
    }

    cIGZWinMgr *const winMgr = WindowManager();
    if (!winMgr) {
        return false;
    }

    winMgr->PostWinMessage(tip->GetWindow(), msgId, data1, data2, 0);
    return true;
}

// 0x961598 (34 bytes)
bool cGZWinToolTipMgr::ShowToolTip(uint32_t id)
{
    PostToolTipMessage(cGZWinToolTip::kMsgShow, 0, 0);
    mVisible = true;
    mActiveId = id;
    return true;
}

// 0x96136c (60 bytes)
bool cGZWinToolTipMgr::HideToolTip(uint32_t id)
{
    if (id != kHideAllId && mActiveId != id) {
        return false;
    }

    mActiveId = kNoActiveId;
    mTimer.Stop();
    mVisible = false;
    return PostToolTipMessage(cGZWinToolTip::kMsgHide, 0, 0);
}

// 0x96145e (176 bytes)
bool cGZWinToolTipMgr::HandleShow(cGZMessage *message)
{
    auto *const request = static_cast<GZWinTooltipRequest *>(message->mData1Ptr);
    if (!request || !WindowManager()) {
        return false;
    }

    cIGZWinToolTip *const tip = FindToolTip();
    if (!tip) {
        return false;
    }

    HideToolTip(mActiveId);
    tip->SetRequest(request);
    const uint32_t id = ++mNextId;
    request->id = id;
    mActiveId = id;

    if (request->flags & 1u) {
        ShowToolTip(request->id);
    }

    if ((request->flags & 2u) == 0) {
        mShowDelayTicks = kShowDelayTicks;
        mTickCount = 0;
        mHideDelayTicks = kHideDelayTicks;
        mTimer.Stop();
        mTimer.StartRepeating(0, nullptr);
    } else {
        if (!mVisible) {
            ShowToolTip(request->id);
        }
        mTimer.Stop();
    }
    return true;
}

// 0x96151d (57 bytes)
bool cGZWinToolTipMgr::HandleUpdate(cGZMessage *message)
{
    if (!mVisible) {
        return false;
    }

    auto *const request = static_cast<GZWinTooltipRequest *>(message->mData1Ptr);
    if (!request) {
        return false;
    }

    cIGZWinToolTip *const tip = FindToolTip();
    if (!tip) {
        return false;
    }

    tip->SetRequest(request);
    return ShowToolTip(request->id);
}

// 0x96150e (15 bytes)
void cGZWinToolTipMgr::HandleHide(cGZMessage *message)
{
    HideToolTip(message->mData1);
}

// 0x96143e (32 bytes)
bool cGZWinToolTipMgr::HandleSetTextColor(cGZMessage *message)
{
    if (message->mData1 != mActiveId) {
        return false;
    }
    // ORIGINAL-BUG: 0x96144c forwards mData1 (the tooltip id) rather than a color word.
    return PostToolTipMessage(cGZWinToolTip::kMsgSetTextColor, message->mData1, 0);
}

// 0x96141e (32 bytes)
bool cGZWinToolTipMgr::HandleSetBgColor(cGZMessage *message)
{
    if (message->mData1 != mActiveId) {
        return false;
    }
    // ORIGINAL-BUG: 0x96142c forwards mData1 (the tooltip id) rather than a color word.
    return PostToolTipMessage(cGZWinToolTip::kMsgSetBgColor, message->mData1, 0);
}

// 0x9613a8 (118 bytes)
bool cGZWinToolTipMgr::HandleTimerTick(cGZMessage *)
{
    cIGZMessageServer *const server = GetMessageServer();
    if (!server) {
        return false;
    }

    ++mTickCount;
    if (!mVisible) {
        if (mTickCount < mShowDelayTicks) {
            return true;
        }
        ShowToolTip(mActiveId);
        cGZMessage message{kMsgShown, mActiveId, 0, 0};
        server->MessagePost(&message, false);
    } else {
        if (mTickCount < mHideDelayTicks) {
            return true;
        }
        HideToolTip(mActiveId);
        cGZMessage message{kMsgHidden, mActiveId, 0, 0};
        server->MessagePost(&message, false);
    }
    return true;
}

// ---- cGZWinToolTipMgrAdapters ----

cGZWinToolTipMgr *__fastcall cGZWinToolTipMgrAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cGZWinToolTipMgr();
}
