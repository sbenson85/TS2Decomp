#include "ui/cTSUIPaintingService.h" // ui_image::LoadUIImageResource
#include "ui/cTSWinSceneGraph.h"

#include "app/AppServices2.h" // as2::AcquireTestingService
#include "gz/cGZAny.h"
#include "gz/cGZPropertyManager.h"
#include "gz/cGZWin.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZMessage2Standard.h"
#include "ifaces/cIGZMessageServer2.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSTutorialManager.h"
#include "ifaces/cRZCursorManager.h"
#include "misc/UtilitiesC.h"    // GetCachedServiceObjectD
#include "rz/MiscHelpersB.h"    // MessageIdSet
#include "rz/RZMemory.h"
#include "rz/RZMessageServer.h" // GetCachedMessageServer
#include "rz/Singleton_20ddfb.h" // RZFramework, TSGlobals, ScopedRef
#include "rz/StaticGetters.h"    // GZCOM
#include "rz/StaticGetters2.h"   // GetCachedSingletonB (cITSMainToolbar)
#include "rz/cRZCmdLine.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZStopwatch.h"    // cRZStopwatch::Stop
#include "rz/cRZString.h"
#include "sg/SgSystemService.h" // nTSSG::GetCachedStateService
#include "sg/cDrawStateLight.h"
#include "sg/cITSCameraControllerManager.h"
#include "sg/cIViewerRefNode.h"
#include "sg/cLightRefNode.h"
#include "sg/cSceneManager.h"
#include "ts/cTSCommonSystem.h"
#include "ts/cTSEffectsManager.h"
#include "ui/cHTMLElement.h" // HTMLRect
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUserToolHandler.h"
#include "ui/cTSUIServiceManager.h"

#include <bit>
#include <cstring>
#include <new>

namespace {

constexpr uint32_t kUnknownServiceId = 0x9c55e5f5;
constexpr uint32_t kUnknownServiceIid = 0x1c55e5ec;
constexpr uint32_t kMsgMouseEnterBroadcast = 0xcc8d4a23;
constexpr uint32_t kMsgMouseExitBroadcast = 0xcc8d4a29;
constexpr uint32_t kMsgRelayTarget = 0xeb425393;
constexpr uint32_t kMsgToolFocusTick = 0x4d116b43;
constexpr uint32_t kModeNeighborhood = 0xabea28c7;
constexpr uint32_t kModeLot = 0x0bea28c2;

// 0x20dd4a, 0x1cbb62, 0x5b7e8d: query a system service from the framework into a ScopedRef and release on scope exit.
struct ScopedServiceRef {
    ScopedRef mRef{nullptr};

    ScopedServiceRef(uint32_t serviceId, uint32_t iid)
    {
        cIGZFrameWork *const fw = RZFramework();
        if (fw) fw->GetSystemService(serviceId, iid, &mRef.mObject);
    }
    ScopedServiceRef(const ScopedServiceRef &) = delete;
    ScopedServiceRef &operator=(const ScopedServiceRef &) = delete;
    ~ScopedServiceRef() { mRef.ReleaseObject(); }

    void *Get() const { return mRef.mObject; }
};

struct ScopedRZString {
    union {
        cRZString value;
    };
    explicit ScopedRZString(const char *s) { value.Construct(s); }
    ~ScopedRZString() { value.Destruct(); }
    ScopedRZString(const ScopedRZString &) = delete;
    ScopedRZString &operator=(const ScopedRZString &) = delete;
    const cIGZString *AsInterface() const { return reinterpret_cast<const cIGZString *>(&value); }
};

// 0x2144da: four-word rectangle equality.
bool RectEquals(const int32_t *a, const int32_t *b)
{
    return a[0] == b[0] && a[1] == b[1] && a[2] == b[2] && a[3] == b[3];
}

// Broadcast a cRZMessage2Standard with optional Data1 through GetCachedMessageServer (used by vf162, vf163, DoMessage).
void BroadcastStandardMessage(uint32_t msgType, bool setData1Zero)
{
    auto *const msgSrv = As<ifaces::cIGZMessageServer2>(GetCachedMessageServer());
    if (!msgSrv) return;

    cRZMessage2Standard *const constructed = new cRZMessage2Standard;
    auto *const msg = reinterpret_cast<cIGZMessage2Standard *>(constructed);
    if (msg) msg->AddRef();
    msg->SetType(msgType);
    if (setData1Zero) msg->SetData1(0);
    msgSrv->MessageSend(msg);
    if (msg) msg->Release();
}

void LoadUIResource(uint32_t resId, void **outSlot)
{
    ui_image::LoadUIImageResource(resId, cTSWinSceneGraph::kUIResType, outSlot, cTSWinSceneGraph::kUIResGroup);
}

nTSSG::cISceneManager *SceneManagerOf(nTSSG::cITSSGSystem *sg)
{
    return static_cast<nTSSG::cISceneManager *>(sg->GetSceneManager());
}

cITSCameraControllerManager *CameraControllerManagerOf(nTSSG::cITSSGSystem *sg)
{
    return static_cast<cITSCameraControllerManager *>(sg->GetViewService());
}

} // namespace

// ============================================================================
// cTSWinSceneGraphTooltipEntry (0x38 bytes)
// ============================================================================

// 0x5b7fc2 (ret 8): construct a tooltip entry with owner and duration (mUnused00 and mWorldPos left unwritten).
cTSWinSceneGraphTooltipEntry::cTSWinSceneGraphTooltipEntry(cTSWinSceneGraph *owner, uint32_t durationMs)
    : mDurationMs(durationMs), mStopwatch(), mBubbleWin(), mOwner(owner)
{
}

// 0x5b7f5f (ret 4): copy a tooltip entry, AddRef'ing mBubbleWin when non-null.
cTSWinSceneGraphTooltipEntry::cTSWinSceneGraphTooltipEntry(const cTSWinSceneGraphTooltipEntry &other)
    : mUnused00(other.mUnused00), mDurationMs(other.mDurationMs), mStopwatch(other.mStopwatch),
      mBubbleWin(other.mBubbleWin), mOwner(other.mOwner)
{
    mWorldPos[0] = other.mWorldPos[0];
    mWorldPos[1] = other.mWorldPos[1];
    mWorldPos[2] = other.mWorldPos[2];
}

// 0x5b82d6: detach bubble window and stop stopwatch, then release mBubbleWin.
cTSWinSceneGraphTooltipEntry::~cTSWinSceneGraphTooltipEntry() { Shutdown(); }

// 0x5b9651: true once the stopwatch's elapsed ms reaches mDurationMs.
bool cTSWinSceneGraphTooltipEntry::IsExpired() { return mStopwatch.w.Elapsed() >= mDurationMs; }

// 0x5bcf2a: remove bubble window from owner, release it, and stop the stopwatch.
bool cTSWinSceneGraphTooltipEntry::Shutdown()
{
    if (mBubbleWin) {
        mOwner->DestroyWindow(As<ifaces::cIGZWin>(As<ifaces::cITSWinCalloutBox>(mBubbleWin.Get())->AsIGZWin()));
        mBubbleWin.Assign(nullptr);
        mStopwatch.w.Stop();
    }
    return true;
}

// 0x5bd3d2: project mWorldPos to screen space and move the callout bubble's anchor point.
void cTSWinSceneGraphTooltipEntry::UpdatePosition()
{
    auto *const sg = static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService());
    float screenPos[3];
    SceneManagerOf(sg)->GetViewer()->WorldToScreen(screenPos, mWorldPos, 0);
    int32_t x = static_cast<int32_t>(screenPos[0]);
    int32_t y = static_cast<int32_t>(screenPos[1]);
    if (mBubbleWin) {
        ifaces::cIGZWin *const parent = mOwner->GetParent();
        parent->ScreenToWindow(&x, &y);
        As<ifaces::cIGZWinMgr>(GetCachedServiceObjectD())->ScaleDown(&x, &y);
        int32_t pt[2] = {x, y};
        As<ifaces::cITSWinCalloutBox>(mBubbleWin.Get())->SetAnchorPoint(pt);
    }
}

// 0x5baa68 (ret 0x1c): create and configure the callout bubble, attach to owner, position, show, and start timer.
bool cTSWinSceneGraphTooltipEntry::Init(cIGZUnknown *bgImg, const cIGZString *text, const float *worldPos,
                                        int32_t borderX, int32_t borderY, uint32_t iconResId, const char *titleStr)
{
    cIGZCOM *const com = GZCOM();
    com->GetClassObject(cTSWinSceneGraph::kCalloutClassId, cTSWinSceneGraph::kCalloutIid, mBubbleWin.AsPPVoid());

    auto *const callout = As<ifaces::cITSWinCalloutBox>(mBubbleWin.Get());
    callout->SetText(const_cast<cIGZString *>(text));
    callout->SetBackgroundImage(bgImg, borderX, borderY);

    cGZWin *const winH = static_cast<cITSWinSceneGraph *>(mOwner)->AsIGZWin();
    cGZWin *const winW = static_cast<cITSWinSceneGraph *>(mOwner)->AsIGZWin();
    const int32_t h = winH->GetHeight();
    const int32_t w = winW->GetWidth();
    int32_t bounds[4] = {8, 8, w - 16, h - 16};
    callout->SetBoundsRect(bounds);

    if (titleStr != nullptr) {
        ScopedRZString title(titleStr);
        callout->SetTitle(const_cast<cIGZString *>(title.AsInterface()));
    }

    if (iconResId != 0) {
        cRZAutoRefCount<cIGZUnknown> icon;
        LoadUIResource(iconResId, icon.AsPPVoid());
        callout->SetIconImage(icon.Get());
    }

    mWorldPos[0] = worldPos[0];
    mWorldPos[1] = worldPos[1];
    mWorldPos[2] = worldPos[2];

    static_cast<cGZWin *>(callout->AsIGZWin())->Hide();
    mOwner->InsertChild(As<ifaces::cIGZWin>(callout->AsIGZWin()));
    UpdatePosition();
    static_cast<cGZWin *>(callout->AsIGZWin())->SetVisible(1);
    mStopwatch.w.mStart = 0;
    mStopwatch.w.mAccumulated = 0;
    mStopwatch.w.Start();
    return true;
}

// ============================================================================
// cTSWinSceneGraph: lifecycle & faces
// ============================================================================

// 0x5b9972 (__cdecl, COM factory): allocate and construct cTSWinSceneGraph, returning its +0xf8 face or null.
cITSWinSceneGraph *__cdecl cTSWinSceneGraph::Create()
{
    void *const raw = ::operator new(sizeof(cTSWinSceneGraph));
    if (!raw) return nullptr;
    return static_cast<cITSWinSceneGraph *>(::new (raw) cTSWinSceneGraph());
}

// 0x5b7fff: construct cTSWinSceneGraph, populate default message ids, sync initial area and clear colour.
cTSWinSceneGraph::cTSWinSceneGraph()
{
    static constexpr uint32_t kInitialMsgIds[5] = {
        kMsgDemoEffect, kMsgRelayAction, kMsgDebugDrawStateB, kMsgDebugDrawStateA, kMsgServiceToggle,
    };
    for (uint32_t id : kInitialMsgIds) mMessageIds.insert(id);
    mMessageIds.insert(kMsgFloatingCost);
    mMessageIds.insert(kMsgFocusTick);

    const int32_t *const area = cGZWin::GetAreaPtr();
    const int32_t l = area[0];
    const int32_t t = area[1];
    const int32_t r = area[2];
    const int32_t b = area[3];
    cTSWinSceneGraph::SetArea(l, t, r, b);

    uint8_t top = 0;
    uint8_t middle = 0;
    uint8_t bottom = 0;
    cGZWin::GetBackgroundRGB(&top, &middle, &bottom);
    cTSWinSceneGraph::SetBackgroundColor(top, middle, bottom);
}

// 0x5b8320: members and bases destroyed in exact reverse declaration order.
cTSWinSceneGraph::~cTSWinSceneGraph() noexcept = default;

// 0x5bbc7a (+0 slot 0; +0xf8 thunk 0x5bbcd2, +0x100 thunk 0x5bbcc7).
bool cTSWinSceneGraph::QueryInterface(uint32_t riid, void **ppv)
{
    static constexpr uint32_t kIidUnknown = 1;
    static constexpr uint32_t kIidBehavior = 0x3b253dc7;
    static constexpr uint32_t kIidBehaviorUncounted = 0xfb859324;

    auto *const face = static_cast<cITSWinSceneGraph *>(this);
    if (riid == cITSWinSceneGraph::kIid) {
        *ppv = face;
        AddRef();
        return true;
    }
    if (ppv != nullptr) {
        if (riid == kIidUnknown || riid == kIidBehavior) {
            *ppv = face;
            face->AddRef();
            return true;
        }
        if (riid == kIidBehaviorUncounted) {
            *ppv = face;
            return true;
        }
    }
    return cGZWin::QueryInterface(riid, ppv);
}

// 0x5b84e8 (+0 slot 1; +0xf8 thunk 0x5b84fe, +0x100 thunk 0x5b84f3).
uint32_t cTSWinSceneGraph::AddRef() { return cTSWinSceneGraphBehaviorBase::AddRef(); }

// 0x5bbe91 (+0 slot 2; +0xf8 thunk 0x5bbea7, +0x100 thunk 0x5bbe9c).
uint32_t cTSWinSceneGraph::Release() { return cTSWinSceneGraphBehaviorBase::Release(); }

// ============================================================================
// cGZWin (+0) overrides
// ============================================================================

// 0x5b8c9b (+0 slot 3): save mouse-move, route to active user tool and camera controller, track focus, bubble keys.
bool cTSWinSceneGraph::DoMessage(cGZMessage *message)
{
    if (!mActivated) return false;

    const auto *const words = reinterpret_cast<const uint32_t *>(message);
    if (words[0] == 0xd) {
        mLastMouseMoveMsg[0] = 0xd;
        mLastMouseMoveMsg[1] = words[1];
        mLastMouseMoveMsg[2] = words[2];
        mLastMouseMoveMsg[3] = words[3];
    }

    if (!mEdgeScrollingActive) {
        auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
        if (toolbar) {
            cITSUserToolHandler *const tools = toolbar->GetToolHandler();
            if (tools && tools->DoWinMessage(reinterpret_cast<const WindowMessage *>(message))) return true;
        }
    }

    cRZAutoRefCount<cITSCameraControllerManager> cam;
    cam.Assign(CameraControllerManagerOf(mSGSystem.Get()));

    const uint32_t msgKind = words[0];
    if (msgKind == 5 || msgKind == 6) {
        if ((cam && cam->TranslateInput(reinterpret_cast<const nGZEvent::cInputRecord *>(message))) ||
            cGZWin::DoMessage(message)) {
            return true;
        }
        if (GetParent() != nullptr) return GetParent()->DoMessage(message);
        return false;
    }

    if (msgKind == 0x13) {
        mHasKeyboardFocus = true;
    } else if (msgKind == 0x14) {
        mHasKeyboardFocus = false;
    }

    if (cam && cam->TranslateInput(reinterpret_cast<const nGZEvent::cInputRecord *>(message))) return true;
    return cGZWin::DoMessage(message);
}

// 0x5bac11 (+0 slot 4): activate viewport, bind SG system, register messages and properties, create indicators.
bool cTSWinSceneGraph::Activate()
{
    if (mActivated) return true;

    mShowStatus = false;
    mFrameCount = 0;

    cIGZFrameWork *const fw = RZFramework();
    cIGZCmdLine *const cmdLine = fw->CommandLine();
    {
        ScopedRZString sw("showStatus");
        if (cmdLine->IsSwitchPresent(*sw.AsInterface())) {
            mShowStatus = true;
        }
    }

    mSGSystem.Assign(static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService()));
    if (!mSGSystem) return false;

    mRootSceneNode.Assign(SceneManagerOf(mSGSystem.Get())->GetScene());

    auto *const msgTarget = static_cast<cIGZMessageTarget2 *>(this);
    mMessageIds.AddNotifications(msgTarget, nullptr);

    const int32_t *const curArea = cGZWin::GetAreaPtr();
    const int32_t areaCopy[4] = {curArea[0], curArea[1], curArea[2], curArea[3]};
    SetArea(areaCopy[0], areaCopy[1], areaCopy[2], areaCopy[3]);
    if (!cGZWin::Activate()) return false;

    SetFlag(0x80000, 1);

    ScopedRef propRef{nullptr};
    as2::AcquireTestingService(propRef);
    auto *const propMgr = static_cast<cIGZPropertyManagerString *>(propRef.mObject);

    {
        GZServiceString key("edgeScrolling");
        gz::AnyBoolean defVal(1);
        propMgr->AddNotification(msgTarget, kMsgEdgeScrollingProp, &key, &defVal);
    }
    {
        GZServiceString key("horzedgescrollrate");
        gz::AnyFloat32 defVal(1.25f);
        propMgr->AddNotification(msgTarget, kMsgHorzScrollRateProp, &key, &defVal);
    }
    {
        GZServiceString key("vertedgescrollrate");
        gz::AnyFloat32 defVal(1.25f);
        propMgr->AddNotification(msgTarget, kMsgVertScrollRateProp, &key, &defVal);
    }

    mActivated = true;

    LoadUIResource(kTooltipBgAResId, mTooltipBgA.AsPPVoid());
    LoadUIResource(kTooltipBgBResId, mTooltipBgB.AsPPVoid());

    mCostIndicator.Assign(new cTSSceneCostIndicator());
    mCostIndicator->Init(this);

    mDimensionsIndicator.Assign(new cTSSceneDimensionsIndicator());
    mDimensionsIndicator->Init(this);

    mStopwatch.w.Start();
    mLastTickMs = mStopwatch.w.Elapsed();

    As<ifaces::cIGZWinMgr>(GetWinMgr())->GetCursorPosIn(this, &mCursorX, &mCursorY);
    SetCursorAtPriority(1, 0);
    SetFlag(0x2000, 1);

    propRef.ReleaseObject();
    return true;
}

// 0x5bcf5f (+0 slot 5): deactivate viewport, detach indicators, unregister messages/properties, drop SG refs.
bool cTSWinSceneGraph::Teardown()
{
    if (mActivated) {
        mCursorStack.clear();

        if (mCostIndicator) {
            mCostIndicator->Detach();
            mCostIndicator.Assign(nullptr);
        }
        // ORIGINAL-BUG: original 0x5bcf5f omits detaching mDimensionsIndicator here (its window ref is dropped only
        // when ~cTSWinSceneGraph releases mDimensionsIndicator).

        for (auto &entry : mFloatingCosts) {
            entry->Detach();
        }
        mFloatingCosts.clear();

        mTooltipBgA.Assign(nullptr);
        mTooltipBgB.Assign(nullptr);

        auto *const msgTarget = static_cast<cIGZMessageTarget2 *>(this);
        mMessageIds.RemoveNotifications(msgTarget, nullptr);

        ScopedRef propRef{nullptr};
        as2::AcquireTestingService(propRef);
        auto *const propMgr = static_cast<cIGZPropertyManagerString *>(propRef.mObject);

        {
            GZServiceString key("edgeScrolling");
            propMgr->RemoveNotification(msgTarget, kMsgEdgeScrollingProp, &key);
        }
        {
            GZServiceString key("horzedgescrollrate");
            propMgr->RemoveNotification(msgTarget, kMsgHorzScrollRateProp, &key);
        }
        {
            GZServiceString key("vertedgescrollrate");
            propMgr->RemoveNotification(msgTarget, kMsgVertScrollRateProp, &key);
        }

        if (mDebugAxesNode) {
            mRootSceneNode->RemoveChild(mDebugAxesNode.Get());
            mDebugAxesNode.Assign(nullptr);
        }

        {
            ScopedServiceRef uiSvcRef(cTSUIServiceManager::kServiceId, cITSUIServiceManager::kIid);
            if (auto *const uiSvc = static_cast<cITSUIServiceManager *>(uiSvcRef.Get())) {
                if (auto *const tutorial = As<ifaces::cITSTutorialManager>(uiSvc->GetService10())) {
                    tutorial->HideMessage();
                    tutorial->SetHighlightWindow(nullptr);
                }
            }
            mRootSceneNode.Assign(nullptr);
            mSGSystem.Assign(nullptr);
            mActivated = false;
        }
        propRef.ReleaseObject();
    }

    return cGZWin::Teardown();
}

// 0x5bc6e7 (+0 slot 64): save requested area, match main window bounds if changed, update camera viewport.
void cTSWinSceneGraph::SetArea(int32_t l, int32_t t, int32_t r, int32_t b)
{
    mRequestedArea[0] = l;
    mRequestedArea[1] = t;
    mRequestedArea[2] = r;
    mRequestedArea[3] = b;

    auto *const winMgr = mWinMgr;
    auto *const mainWin = static_cast<cGZWin *>(winMgr->GetMainWindow());
    const int32_t *const mainAreaSrc = mainWin->GetAreaPtr();
    const int32_t mainArea[4] = {mainAreaSrc[0], mainAreaSrc[1], mainAreaSrc[2], mainAreaSrc[3]};

    if (!RectEquals(mainArea, GetAreaPtr())) {
        cGZWin::SetArea(0, 0, mainArea[2] - mainArea[0], mainArea[3] - mainArea[1]);
    }

    if (mSGSystem) {
        SceneManagerOf(mSGSystem.Get())->GetViewer()->SetViewport(0, 0.0f, 0.0f, 1.0f, 1.0f);
    }
}

// 0x5bc888 (+0 slot 120): set window colour bytes and propagate clear colour to camera controller manager.
void cTSWinSceneGraph::SetBackgroundColor(uint8_t top, uint8_t middle, uint8_t bottom)
{
    cGZWin::SetBackgroundColor(top, middle, bottom);
    if (mSGSystem) {
        CameraControllerManagerOf(mSGSystem.Get())->SetClearColor(top, middle, bottom);
    }
}

// 0x5b99bb (+0 slot 151): on Escape when flag 0x1000 is set, post input event 0xf to win manager.
bool cTSWinSceneGraph::OnKeyDown(uint32_t key, uint32_t /*modifiers*/)
{
    if (key == 0x1b && IsFlagSet(0x1000)) {
        // SendInputEvent's second parameter carries the window pointer as a 32-bit word (win manager ABI).
        As<ifaces::cIGZWinMgr>(GetWinMgr())
            ->SendInputEvent(0xf, std::bit_cast<uint32_t>(static_cast<cIGZWin *>(this)), 0x75bcd15);
        return true;
    }
    return false;
}

// 0x5b99f6 (+0 slot 162): show active cost indicator if state == 1 and broadcast mouse-enter message.
bool cTSWinSceneGraph::OnMouseEnter(uint32_t /*keys*/)
{
    if (mCostIndicator && mCostIndicator->mState == 1) {
        mCostIndicator->ShowWindow();
    }
    BroadcastStandardMessage(kMsgMouseEnterBroadcast, false);
    return false;
}

// 0x5b9a98 (+0 slot 163): hide active cost indicator if state == 1 and broadcast mouse-exit message.
bool cTSWinSceneGraph::OnMouseExit(uint32_t /*keys*/)
{
    if (mCostIndicator && mCostIndicator->mState == 1) {
        mCostIndicator->HideWindow();
    }
    BroadcastStandardMessage(kMsgMouseExitBroadcast, false);
    return false;
}

// 0x5b9b3a (+0 slot 164): compute clamped dt <= 0.1s, update/expire tooltips, tick cost & dimensions indicators.
bool cTSWinSceneGraph::OnTick(uint32_t /*arg*/)
{
    const uint32_t now = mStopwatch.w.Elapsed();
    const uint32_t diff = now - mLastTickMs;
    mLastTickMs = now;

    float dt = static_cast<float>(static_cast<double>(diff) * 0.001);
    if (dt > 0.1f) dt = 0.1f;

    for (auto it = mTooltips.begin(); it != mTooltips.end();) {
        if (it->IsExpired()) {
            it->Shutdown();
            it = mTooltips.erase(it);
        } else {
            it->UpdatePosition();
            ++it;
        }
    }

    TickCostIndicators(dt);
    TickDimensionsIndicator(dt);
    return true;
}

// 0x5bd7ab (+0 slot 171): true when (x,y) is outside mRequestedArea and inside parent's rect inset by 4 or 16 px.
bool cTSWinSceneGraph::IsBufferPixelTransparent(int32_t x, int32_t y)
{
    if (reinterpret_cast<const HTMLRect *>(mRequestedArea)->Contains(x, y)) return false;

    const int32_t *const parentRect = GetParent()->GetScreenAreaPtr();
    const int32_t margin = (mEdgeScrollVelX == 0.0f && mEdgeScrollVelY == 0.0f) ? 4 : 16;
    HTMLRect inset{parentRect[0] + margin, parentRect[1] + margin, parentRect[2] - margin, parentRect[3] - margin};
    return inset.Contains(x, y);
}

// ============================================================================
// cITSWinSceneGraph (+0xf8) overrides — cursor, tooltips, accelerator table
// ============================================================================

// 0x5ba203 (+0xf8 slot 17): set cursor at priority 0.
void cTSWinSceneGraph::SetCursor(uint32_t cursorId) { SetCursorAtPriority(cursorId, 0); }

// 0x5bc7e9 (+0xf8 slot 18): store cursor id for priority and apply highest-priority non-zero cursor.
void cTSWinSceneGraph::SetCursorAtPriority(uint32_t cursorId, int32_t priority)
{
    mCursorStack[priority] = cursorId;

    uint32_t activeId = 0;
    for (auto it = mCursorStack.rbegin(); it != mCursorStack.rend(); ++it) {
        if (it->second != 0) {
            activeId = it->second;
            break;
        }
    }

    auto *const winMgr = mWinMgr;
    auto *const cursorMgr = As<ifaces::cRZCursorManager>(winMgr->GetCursorManager());
    cIGZCursor *const cursor = static_cast<cIGZCursor *>(cursorMgr->GetCursor(activeId));
    static_cast<cGZWin *>(this)->SetCursor(cursor, true);
}

// 0x5bc8bb (+0xf8 slot 19): store mHoverPickIncludesWalls.
void cTSWinSceneGraph::SetHoverPickIncludesWalls(bool value) { mHoverPickIncludesWalls = value; }

// 0x5b8b60 (+0xf8 slot 20): look up cursor id at priority, or 0 if absent.
uint32_t cTSWinSceneGraph::GetCursorAtPriority(int32_t priority)
{
    const auto it = mCursorStack.find(priority);
    return it == mCursorStack.end() ? 0u : it->second;
}

// 0x5bcb37 (+0xf8 slot 36): prepend a new 3D floating tooltip entry and initialise its callout bubble.
bool cTSWinSceneGraph::AddTooltip(const float *worldPos, const cIGZString *text, uint32_t durationMs, int32_t style,
                                  const char *titleStr, uint32_t iconResId)
{
    cTSWinSceneGraphTooltipEntry entry(this, durationMs);
    mTooltips.push_front(entry);

    cIGZUnknown *bgImg = nullptr;
    int32_t borderX = -1;
    int32_t borderY = -1;
    uint32_t icon = 0;
    const char *title = nullptr;
    if (style == 1) {
        bgImg = mTooltipBgB.Get();
        borderX = 8;
        borderY = 6;
        icon = iconResId;
        title = titleStr;
    } else {
        bgImg = mTooltipBgA.Get();
    }

    mTooltips.front().Init(bgImg, text, worldPos, borderX, borderY, icon, title);
    return true;
}

// 0x5ba6ff (+0xf8 slot 37): shut down and erase every tooltip from front to back.
void cTSWinSceneGraph::RemoveAllTooltips()
{
    while (!mTooltips.empty()) {
        mTooltips.front().Shutdown();
        mTooltips.pop_front();
    }
}

// 0x5bc8e5 (+0xf8 slot 46): swap active accelerator table resource with the UI accelerator manager.
void cTSWinSceneGraph::SetAcceleratorTable(uint32_t resId)
{
    if (resId == mAcceleratorTableId) return;

    ScopedServiceRef uiSvcRef(cTSUIServiceManager::kServiceId, cITSUIServiceManager::kIid);
    auto *const uiSvc = static_cast<cITSUIServiceManager *>(uiSvcRef.Get());
    if (!uiSvc) return;

    auto *const accelMgr = static_cast<cITSUIAcceleratorManager *>(uiSvc->GetService6());
    if (!accelMgr) return;

    if (mAcceleratorTable) {
        accelMgr->RemoveAccelerator(static_cast<cIGZWinKeyAccelerator *>(mAcceleratorTable.Get()));
    }

    if (resId != 0) {
        LoadAcceleratorResource(resId, mAcceleratorTable.AsPPVoid());
    } else {
        mAcceleratorTable.Assign(nullptr);
    }

    if (mAcceleratorTable) {
        accelMgr->AddAccelerator(static_cast<cIGZWinKeyAccelerator *>(mAcceleratorTable.Get()), true);
    }
    mAcceleratorTableId = resId;
}

// 0x5ba251 (+0xf8 slot 48): refresh mCursorX/mCursorY when not frozen, then return them.
void cTSWinSceneGraph::GetCursorPos(int32_t *outX, int32_t *outY)
{
    if (!mUseFrozenCursor) {
        As<ifaces::cIGZWinMgr>(GetWinMgr())->GetCursorPosIn(this, &mCursorX, &mCursorY);
    }
    *outX = mCursorX;
    *outY = mCursorY;
}

// 0x5bc8d7 (+0xf8 slot 49): flag pending wait cursor and push cursor 0xf at priority 100.
void cTSWinSceneGraph::SetWaitCursor()
{
    mWaitCursorPending = true;
    SetCursorAtPriority(0xf, 100);
}

// ============================================================================
// cIGZMessageTarget2 (+0x100) override
// ============================================================================

// 0x5b8de0 (+0x100 slot 3): dispatch standard messages for properties, floating costs, debug draw state,
// demo effects, focus tick, relay action, and service 0x9c55e5f5 toggle.
bool cTSWinSceneGraph::DoMessage(void *message)
{
    if (!message) return false;

    cRZAutoRefCount<cIGZMessage2Standard> msg;
    if (!static_cast<cIGZUnknown *>(message)->QueryInterface(kIidMessage2Standard, msg.AsPPVoid())) {
        return false;
    }

    const uint32_t type = msg->GetType();
    if (type == kMsgDebugDrawStateA || type == kMsgDebugDrawStateB) {
        if (mDebugAxesNode) {
            SceneManagerOf(mSGSystem.Get())->GetScene()->RemoveChild(mDebugAxesNode.Get());
            mDebugAxesNode.Assign(nullptr);
            return true;
        }

        cIGZCOM *const com = GZCOM();
        com->GetClassObject(kLightRefNodeClassId, kLightRefNodeIid, mDebugAxesNode.AsPPVoid());

        cRZAutoRefCount<nGZSceneGraph::cIDrawStateLight> drawState;
        cIGZCOM *const com2 = GZCOM();
        com2->GetClassObject(kDrawStateLightClassId, kDrawStateLightIid, drawState.AsPPVoid());

        mDebugAxesNode->SetLight(drawState.Get());
        mDebugAxesNode->AddLayerBits(0xffffffffu);
        mDebugAxesNode->SetLightFlag(2);
        SceneManagerOf(mSGSystem.Get())->GetScene()->AddChild(mDebugAxesNode.Get());

        if (msg->GetType() == kMsgDebugDrawStateA) {
            drawState->SetFirstFlag(0);
        } else {
            drawState->SetSecondFlag(0);
        }
        return true;
    }

    if (type == kMsgFloatingCost) {
        const auto *const amountPtr = static_cast<const int32_t *>(msg->GetVoid1());
        const auto *const worldPos = static_cast<const float *>(msg->GetVoid2());
        if (worldPos != nullptr) {
            SpawnFloatingCostAtWorldPos(*amountPtr, worldPos);
        } else {
            SpawnFloatingCostAtCursor(*amountPtr);
        }
        return true;
    }

    if (type == kMsgEdgeScrollingProp) {
        if (!msg->HasData2()) return false;
        const auto *const val = static_cast<const uint8_t *>(msg->GetVoid2());
        mEdgeScrollingEnabled = val[4];
        return true;
    }

    if (type == kMsgHorzScrollRateProp) {
        if (msg->HasData2()) {
            const auto *const val = static_cast<const uint8_t *>(msg->GetVoid2());
            std::memcpy(&mHorzEdgeScrollRate, val + 4, sizeof(float));
        }
        return false;
    }

    if (type == kMsgVertScrollRateProp) {
        if (msg->HasData2()) {
            const auto *const val = static_cast<const uint8_t *>(msg->GetVoid2());
            std::memcpy(&mVertEdgeScrollRate, val + 4, sizeof(float));
        }
        return false;
    }

    if (type == kMsgDemoEffect) {
        cITSEffectsManager *fxMgr = nullptr;
        {
            ScopedServiceRef commonRef(cTSCommonSystem::kServiceId, cITSCommonSystem::kIid);
            fxMgr = static_cast<cITSEffectsManager *>(
                static_cast<cITSCommonSystem *>(commonRef.Get())->GetEffectsManager());
        }
        if (fxMgr) {
            auto *const stateCtrl = As<ifaces::cITSGameStateController>(TSGlobals()->GetGameStateController());
            if (stateCtrl) {
                cRZAutoRefCount<cITSVisualEffect> effect;
                const char *effectName = nullptr;
                if (stateCtrl->GetModeId() == kModeNeighborhood) {
                    effectName = "nhoodDemoEffect";
                } else if (stateCtrl->GetModeId() == kModeLot) {
                    effectName = "lotDemoEffect";
                }
                if (effectName) {
                    if (fxMgr->CreateVisualEffect(effectName, effect.AsPPVoid())) {
                        effect->StartEffect(0);
                    }
                }
            }
        }
        return true;
    }

    if (type == kMsgFocusTick) {
        if (mHasKeyboardFocus && !mEdgeScrollingActive) {
            if (auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB())) {
                if (cITSUserToolHandler *const tools = toolbar->GetToolHandler()) {
                    const WindowMessage tick{kMsgToolFocusTick, 0, 0, 0};
                    tools->DoWinMessage(&tick);
                }
            }
        }
        return true;
    }

    if (type == kMsgRelayAction) {
        BroadcastStandardMessage(kMsgRelayTarget, true);
        return true;
    }

    if (type == kMsgServiceToggle) {
        void *svcPtr = nullptr;
        {
            ScopedServiceRef probe(kUnknownServiceId, kUnknownServiceIid);
            svcPtr = probe.Get();
        }
        if (svcPtr) {
            ScopedServiceRef svc(kUnknownServiceId, kUnknownServiceIid);
            const uint32_t enabled = msg->GetData1() != 0 ? 1u : 0u;
            static_cast<winsg_detail::cIUnidentifiedDebugToggleService *>(svc.Get())->UnidentifiedToggle(enabled);
        }
        return true;
    }

    return false;
}
