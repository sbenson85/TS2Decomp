#include "ui/cTSUINotificationQueue.h"

#include <algorithm>
#include <new>

#include "gz/LoadUIScript.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cGZSndSys.h"
#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZWin.h"
#include "misc/UtilitiesC.h"   // GetCachedServiceObjectD
#include "rz/ServiceGetters.h" // GetCachedSoundProbe
#include "rz/StaticGetters2.h" // GetCachedSingletonB
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIPropertyTable.h"
#include "ui/cTSWinNotification.h"

#pragma comment(linker, "/alternatename:_ts2_cTSUINotificationQueue_vftable=??_7cTSUINotificationQueue@@6BcTSUINotificationPresentationStrategy@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUINotificationQueue_queue_vftable=??_7cTSUINotificationQueue@@6BcITSUINotificationQueue@@@")

namespace {

constexpr uint32_t kLayoutScriptId = 0xccd02692;
constexpr uint32_t kTitleBarChildId = 0x4d2b68a1;
constexpr uint32_t kToolbarTopPanelIds[] = {0x30899910, 0x0f8760d3, 0x8fc81054};
// Constexpr CRC24 | 0xff000000 matching staticinit::InitNameKey (StaticInit.cpp slots 407/408:
// 0x10de57c "ui_text_notification_open" and 0x10de580 "ui_text_notification_close", immutable after init).
constexpr uint32_t SoundKeyHash(const char *text)
{
    uint32_t h = 0xb704ce;
    for (const char *p = text; *p; ++p) {
        uint32_t c = static_cast<uint32_t>(*p);
        if (c >= 'A' && c <= 'Z') c += 32;
        uint32_t v = ((h >> 16) ^ c) & 0xff;
        v <<= 16;
        for (int k = 0; k < 8; ++k) {
            v <<= 1;
            if (v & 0x1000000) v ^= 0x1864cfb;
        }
        h = (h << 8) ^ v;
    }
    return (h & 0xffffffu) | 0xff000000u;
}

constexpr uint32_t kOpenSoundKey = SoundKeyHash("ui_text_notification_open");
constexpr uint32_t kCloseSoundKey = SoundKeyHash("ui_text_notification_close");

constexpr uint32_t kFlagPaused = 1;
constexpr uint32_t kFlagSuppressWhenHidden = 2;
constexpr uint32_t kWinFlagModalSkip = 0x20;
constexpr uint32_t kWinFlagAnchorA = 1;
constexpr uint32_t kWinFlagAnchorB = 2;
constexpr uint32_t kWinFlagAnchorC = 0x1000;

constexpr int32_t kDefaultOffset = 10;
constexpr int32_t kSlideOvershoot = 10;
constexpr int32_t kSlideBounce1 = 15;
constexpr int32_t kSlideBounce2 = -5;
constexpr uint32_t kSlideMainMs = 300;
constexpr uint32_t kSlideBounceMs = 100;

constexpr int32_t kStopwatchCtorMode = 4;
constexpr int32_t kStopwatchStartMode = 5;

cIGZWinMgr *WinMgr() { return static_cast<cIGZWinMgr *>(GetCachedServiceObjectD()); }
cIGZWin *AsWin(cIGZUnknown *window) { return reinterpret_cast<cIGZWin *>(window); }
ifaces::cIGZWin *AsView(cIGZWin *window) { return reinterpret_cast<ifaces::cIGZWin *>(window); }
cIGZSndSys *SoundSys() { return static_cast<cIGZSndSys *>(GetCachedSoundProbe()); }

void PlayNotificationSound(uint32_t key)
{
    if (cIGZSndSys *snd = SoundSys()) {
        snd->PostEvent(1u, key, 0u, 0u, 0u);
    }
}

void RemoveFromParent(cIGZWin *win)
{
    if (ifaces::cIGZWin *parent = win->GetParent()) {
        reinterpret_cast<cIGZWin *>(parent)->RemoveAndDestroyChild(AsView(win));
    }
}

// 0x6c5d83: VisitChildren callback that picks the first child with flags 1, 2, and 0x1000 set.
bool __cdecl FindModalAnchorChild(cIGZWin *, uint32_t, void *child, void *context)
{
    cIGZWin *win = static_cast<cIGZWin *>(child);
    if (win->IsFlagSet(kWinFlagAnchorA) && win->IsFlagSet(kWinFlagAnchorB) && win->IsFlagSet(kWinFlagAnchorC)) {
        static_cast<cRZAutoRefCount<cIGZWin> *>(context)->Assign(win);
        return true;
    }
    return false;
}

bool ByPriorityDesc(const cTSUINotificationQueue::NotifRef &a, const cTSUINotificationQueue::NotifRef &b)
{
    return static_cast<int32_t>(a->GetUserValue()) > static_cast<int32_t>(b->GetUserValue());
}

bool ActiveByPriorityDesc(const cTSUINotificationQueue::ActiveEntry &a,
                          const cTSUINotificationQueue::ActiveEntry &b)
{
    return static_cast<int32_t>(a.mNotification->GetUserValue()) >
           static_cast<int32_t>(b.mNotification->GetUserValue());
}

} // namespace

// 0x74392d
bool __cdecl LoadUIPropertyTable(cTSUIPropertyTable *table, uint32_t scriptId, uint32_t childId)
{
    if (!table) return false;
    bool loaded = false;
    cRZAutoRefCount<cIGZScriptableControlSet> controls;
    LoadUIScript(scriptId, nullptr, nullptr, controls.AsOut(), true);
    if (controls && controls->GetCount() != 0) {
        cIGZUnknown *window = childId == 0 ? controls->GetWindowAt(0) : controls->FindWindowById(childId);
        if (window) loaded = table->LoadFromWindow(AsWin(window));
    }
    return loaded;
}

// 0x6c5dcd
cITSUINotificationQueue *__cdecl cTSUINotificationQueue::Create()
{
    cTSUINotificationQueue *queue = new (std::nothrow) cTSUINotificationQueue();
    return queue ? static_cast<cITSUINotificationQueue *>(queue) : nullptr;
}

// 0x6c5b20
cTSUINotificationQueue::cTSUINotificationQueue()
    : mState(0),
      mNextId(0),
      mLastWinWidth(0),
      mTopPosition(kDefaultOffset),
      mTopOffset(kDefaultOffset),
      mRightOffset(kDefaultOffset),
      mNotificationMargin(kDefaultOffset),
      mPropertiesLoaded(false),
      mNeedsRelayout(false)
{
    mStopwatch.Construct(kStopwatchCtorMode);
}

// 0x6c5c45
cTSUINotificationQueue::~cTSUINotificationQueue() noexcept = default;

// 0x6c5ebe
bool cTSUINotificationQueue::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == cITSUINotificationQueue::kIid) {
        *ppv = static_cast<cITSUINotificationQueue *>(this);
        AddRef();
        return true;
    }
    return cTSUINotificationPresentationStrategy::QueryInterface(riid, ppv);
}

// 0x6c5e7c
bool cTSUINotificationQueue::Start()
{
    if (!cTSUINotificationPresentationStrategy::Start()) return false;
    mStopwatch.mMode = kStopwatchStartMode;
    mStopwatch.mStart = 0;
    mStopwatch.mAccumulated = 0;
    mStopwatch.Start();
    return true;
}

// 0x6c63b4
bool cTSUINotificationQueue::Stop()
{
    Clear();
    return cTSUINotificationPresentationStrategy::Stop();
}

// 0x6c5e13
uint16_t cTSUINotificationQueue::AllocateId()
{
    while (mById.find(mNextId) != mById.end()) {
        ++mNextId;
    }
    return mNextId;
}

// 0x6c62cc
int32_t cTSUINotificationQueue::AddNotification(cITSWinNotification *notification)
{
    if (!notification) return -1;
    const uint16_t id = AllocateId();
    cIGZWin *win = notification->AsIGZWin();
    win->SetID(static_cast<uint32_t>(static_cast<int16_t>(id)));
    win->Hide();
    mById[id].Assign(notification);
    {
        NotifRef ref;
        ref.Assign(notification);
        mPending.push_back(ref);
    }
    std::stable_sort(mPending.begin(), mPending.end(), ByPriorityDesc);
    return static_cast<int32_t>(id);
}

// 0x6c5d64
bool cTSUINotificationQueue::Dismiss(uint16_t id)
{
    cITSWinNotification *notif = FindNotification(id);
    if (!notif) return false;
    notif->SetTimedOut(true);
    return true;
}

// 0x6c5e51
cITSWinNotification *cTSUINotificationQueue::FindNotification(uint16_t id)
{
    auto it = mById.find(id);
    return it == mById.end() ? nullptr : it->second.Get();
}

// 0x6c5ea2
void cTSUINotificationQueue::Acknowledge(uint16_t id)
{
    mAcknowledged.insert(id);
}

// 0x6c5f10
void cTSUINotificationQueue::Clear()
{
    for (ActiveEntry &entry : mActive) {
        NotifRef notif = entry.mNotification;
        if (notif) RemoveFromParent(notif->AsIGZWin());
    }
    if (mIncoming) RemoveFromParent(mIncoming->AsIGZWin());
    mIncoming.Assign(nullptr);
    mById.clear();
    mActive.clear();
    mPending.clear();
    mAcknowledged.clear();
    mState = 0;
}

// 0x6c61e7
void cTSUINotificationQueue::SetVisible(bool visible)
{
    mVisible = visible;
    for (ActiveEntry &entry : mActive) {
        NotifRef notif = entry.mNotification;
        if (!notif) continue;
        cIGZWin *win = notif->AsIGZWin();
        if (mVisible) {
            win->SetVisible(1);
        } else {
            win->Hide();
        }
    }
    if (mIncoming) {
        cIGZWin *win = mIncoming->AsIGZWin();
        if (mVisible) {
            win->SetVisible(1);
        } else {
            win->Hide();
        }
    }
}

// 0x6c604f
void cTSUINotificationQueue::Relayout()
{
    if (cIGZWinMgr *winMgr = WinMgr()) {
        if (cIGZWin *mainWin = AsWin(winMgr->GetMainWindow())) {
            int32_t y = mTopPosition;
            for (ActiveEntry &entry : mActive) {
                NotifRef notif = entry.mNotification;
                if (!notif) continue;
                cIGZWin *win = notif->AsIGZWin();
                const int32_t dy = y - win->GetTop();
                const int32_t dx = (win->GetRight() + mRightOffset) - mainWin->GetWidth();
                if (dy != 0) {
                    notif->Enqueue(0, static_cast<uint32_t>(dy - kSlideOvershoot), kSlideMainMs);
                    notif->Enqueue(0, static_cast<uint32_t>(kSlideBounce1), kSlideBounceMs);
                    notif->Enqueue(0, static_cast<uint32_t>(kSlideBounce2), kSlideBounceMs);
                }
                if (dx != 0) {
                    notif->Enqueue(static_cast<uint32_t>(-kSlideOvershoot - dx), 0, kSlideMainMs);
                    notif->Enqueue(static_cast<uint32_t>(kSlideBounce1), 0, kSlideBounceMs);
                    notif->Enqueue(static_cast<uint32_t>(kSlideBounce2), 0, kSlideBounceMs);
                }
                if (dy != 0 || dx != 0) {
                    notif->StartNext();
                }
                y += mNotificationMargin + win->GetHeight();
            }
        }
    }
    mState = 3;
    mNeedsRelayout = false;
}

// 0x6c63c4
void cTSUINotificationQueue::Update()
{
    if (!mPropertiesLoaded) {
        cTSUIPropertyTable props;
        if (LoadUIPropertyTable(&props, kLayoutScriptId, 0)) {
            if (props.Has("kTopOffset")) mTopOffset = props.GetInt("kTopOffset");
            if (props.Has("kRightOffset")) mRightOffset = props.GetInt("kRightOffset");
            if (props.Has("kNotificationMargin")) mNotificationMargin = props.GetInt("kNotificationMargin");
        }
        mPropertiesLoaded = true;
    }

    cIGZWinMgr *winMgr = WinMgr();
    if (!winMgr) return;
    cIGZWin *mainWin = AsWin(winMgr->GetMainWindow());
    if (!mainWin) return;

    bool dirty = false;
    for (ActiveEntry &entry : mActive) {
        if (entry.mNotification->IsMoving()) {
            dirty = true;
            break;
        }
    }

    if (dirty || !HasFlags(kFlagPaused)) {
        if (mStopwatch.IsRunning()) mStopwatch.Stop();
    } else if (HasFlags(kFlagPaused) && !mStopwatch.IsRunning()) {
        mStopwatch.Start();
    }

    int32_t top = mTopOffset;
    cITSMainToolbar *toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    for (uint32_t panelId : kToolbarTopPanelIds) {
        auto *const panel = static_cast<cIGZWin *>(toolbar->GetControlPanelWindow(panelId));
        if (panel && panel->IsVisible()) {
            const int32_t candidate = panel->GetBottom() + mTopOffset / 2;
            if (candidate > top) top = candidate;
        }
    }
    if (ifaces::cIGZWin *titleBar = mainWin->GetChildWindowFromID(kTitleBarChildId)) {
        const int32_t candidate = reinterpret_cast<cIGZWin *>(titleBar)->GetBottom() + mTopOffset / 2;
        if (candidate > top) top = candidate;
    }

    if (mainWin->GetWidth() != mLastWinWidth || mTopPosition != top) {
        mLastWinWidth = mainWin->GetWidth();
        mTopPosition = top;
        mNeedsRelayout = true;
    }

    if (mState == 3) {
        if (!dirty) mState = 0;
    } else if (mState == 1 && !dirty && mIncoming) {
        cIGZWin *inWin = mIncoming->AsIGZWin();
        if (mainWin->InsertChild(AsView(inWin))) {
            if (winMgr->IsModal()) {
                cRZAutoRefCount<cIGZWin> anchor;
                mainWin->VisitChildren(cIGZWin::kIid, &FindModalAnchorChild, &anchor);
                if (anchor) {
                    mIncoming->AsIGZWin()->MoveNextTo(AsView(anchor.Get()), false);
                }
            }
            if (mVisible) {
                mIncoming->AsIGZWin()->SetFlag(kWinFlagModalSkip, 0);
                mIncoming->AsIGZWin()->SetVisible(1);
                mIncoming->AsIGZWin()->SetFlag(kWinFlagModalSkip, 1);
            }
            cIGZWin *moveWin = mIncoming->AsIGZWin();
            moveWin->MoveTo(mainWin->GetWidth(), mTopPosition);
            const int32_t width = mIncoming->AsIGZWin()->GetWidth();
            mIncoming->Enqueue(static_cast<uint32_t>(-kSlideOvershoot - mRightOffset - width), 0, kSlideMainMs);
            mIncoming->Enqueue(static_cast<uint32_t>(kSlideBounce1), 0, kSlideBounceMs);
            mIncoming->Enqueue(static_cast<uint32_t>(kSlideBounce2), 0, kSlideBounceMs);
            mIncoming->StartNext();
            PlayNotificationSound(kOpenSoundKey);
            mState = 2;
        }
    }

    if (mState == 2 && mIncoming && !mIncoming->IsMoving()) {
        const uint16_t id = static_cast<uint16_t>(mIncoming->AsIGZWin()->GetID());
        if (mById.find(id) != mById.end()) {
            ActiveEntry entry{mIncoming, mStopwatch.Elapsed()};
            mActive.push_front(entry);
            Acknowledge(id);
        }
        mState = 0;
        mIncoming.Assign(nullptr);
    }

    if (mState != 0) return;

    if (mNeedsRelayout) {
        Relayout();
        return;
    }

    bool canPop = !mPending.empty() && !mIncoming;
    if (!mVisible && canPop) {
        canPop = !HasFlags(kFlagSuppressWhenHidden);
    }
    if (canPop) {
        mIncoming = mPending.front();
        mPending.pop_front();
        const int32_t incomingHeight = mIncoming->AsIGZWin()->GetHeight();
        for (ActiveEntry &entry : mActive) {
            NotifRef notif = entry.mNotification;
            if (!notif) continue;
            notif->Enqueue(0, static_cast<uint32_t>(incomingHeight + mNotificationMargin + kSlideOvershoot),
                           kSlideMainMs);
            notif->Enqueue(0, static_cast<uint32_t>(-kSlideBounce1), kSlideBounceMs);
            notif->Enqueue(0, static_cast<uint32_t>(-kSlideBounce2), kSlideBounceMs);
            notif->StartNext();
        }
        mState = 1;
        return;
    }

    dirty = false;
    for (auto it = mActive.begin(); it != mActive.end();) {
        NotifRef notif = it->mNotification;
        if (!notif) {
            ++it;
            continue;
        }
        const uint32_t elapsed = mStopwatch.Elapsed() - it->mStartTime;
        if (!notif->CheckTimeout(elapsed)) {
            ++it;
            continue;
        }
        RemoveFromParent(notif->AsIGZWin());
        it = mActive.erase(it);
        const uint16_t id = static_cast<uint16_t>(notif->AsIGZWin()->GetID());
        auto mapIt = mById.find(id);
        if (mapIt != mById.end()) mById.erase(mapIt);
        PlayNotificationSound(kCloseSoundKey);
        dirty = true;
    }

    if (!mAcknowledged.empty()) {
        bool resortActive = false;
        bool resortPending = false;
        for (uint16_t id : mAcknowledged) {
            if (mById.find(id) == mById.end()) continue;
            bool foundActive = false;
            for (ActiveEntry &entry : mActive) {
                cIGZWin *win = entry.mNotification->AsIGZWin();
                if (static_cast<uint16_t>(win->GetID()) == id) {
                    entry.mStartTime = mStopwatch.Elapsed();
                    win->Invalidate();
                    resortActive = true;
                    dirty = true;
                    foundActive = true;
                    break;
                }
            }
            if (!foundActive) resortPending = true;
        }
        if (resortPending) std::stable_sort(mPending.begin(), mPending.end(), ByPriorityDesc);
        if (resortActive) std::stable_sort(mActive.begin(), mActive.end(), ActiveByPriorityDesc);
    }
    mAcknowledged.clear();

    if (dirty) Relayout();
}

namespace cTSUINotificationQueueAdapters {

void *__fastcall Construct(void *self, void *) { return ::new (self) cTSUINotificationQueue(); }

void __fastcall Destruct(void *self, void *)
{
    static_cast<cTSUINotificationQueue *>(self)->cTSUINotificationQueue::~cTSUINotificationQueue();
}

cTSUINotificationQueue *__fastcall DeletingDestruct(void *self, void *, uint32_t flags)
{
    auto *queue = static_cast<cTSUINotificationQueue *>(self);
    queue->cTSUINotificationQueue::~cTSUINotificationQueue();
    if (flags & 1) ::operator delete(queue, cTSUINotificationQueue::kSize);
    return queue;
}

bool __fastcall QueryInterface(void *self, void *, uint32_t riid, void **ppv)
{
    return static_cast<cTSUINotificationQueue *>(self)->cTSUINotificationQueue::QueryInterface(riid, ppv);
}

bool __fastcall Start(void *self, void *)
{
    return static_cast<cTSUINotificationQueue *>(self)->cTSUINotificationQueue::Start();
}

void __fastcall Update(void *self, void *)
{
    static_cast<cTSUINotificationQueue *>(self)->cTSUINotificationQueue::Update();
}

bool __fastcall Stop(void *self, void *)
{
    return static_cast<cTSUINotificationQueue *>(self)->cTSUINotificationQueue::Stop();
}

int32_t __fastcall AddNotification(void *self, void *, cITSWinNotification *notification)
{
    return static_cast<cTSUINotificationQueue *>(self)->cTSUINotificationQueue::AddNotification(notification);
}

bool __fastcall Dismiss(void *self, void *, uint16_t id)
{
    return static_cast<cTSUINotificationQueue *>(self)->cTSUINotificationQueue::Dismiss(id);
}

cITSWinNotification *__fastcall FindNotification(void *self, void *, uint16_t id)
{
    return static_cast<cTSUINotificationQueue *>(self)->cTSUINotificationQueue::FindNotification(id);
}

void __fastcall Acknowledge(void *self, void *, uint16_t id)
{
    static_cast<cTSUINotificationQueue *>(self)->cTSUINotificationQueue::Acknowledge(id);
}

void __fastcall Clear(void *self, void *)
{
    static_cast<cTSUINotificationQueue *>(self)->cTSUINotificationQueue::Clear();
}

void __fastcall SetVisible(void *self, void *, uint32_t visible)
{
    static_cast<cTSUINotificationQueue *>(self)->cTSUINotificationQueue::SetVisible((visible & 0xff) != 0);
}

uint16_t __fastcall AllocateId(void *self, void *)
{
    return static_cast<cTSUINotificationQueue *>(self)->AllocateId();
}

void __fastcall Relayout(void *self, void *)
{
    static_cast<cTSUINotificationQueue *>(self)->Relayout();
}

} // namespace cTSUINotificationQueueAdapters
