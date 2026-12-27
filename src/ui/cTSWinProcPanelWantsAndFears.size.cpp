// cTSWinProcPanelWantsAndFears (src/ui/cTSWinProcPanelWantsAndFears.h).
#include "ui/cTSWinProcPanelWantsAndFears.h"

#include "game/vtable.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZWin.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinProc.h"
#include "rz/Singleton_20ddfb.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSWantDefinition.h"
#include "ts/cTSWantSimulator.h"
#include "ui/cIGZWinGen.h"
#include "ui/cTSUICommandManager.h"
#include "ui/cTSWinProcPopup.h"
#include "ui/cTSWinProcWantInfoPopup.h"

#include <algorithm>

#pragma comment(linker, "/alternatename:_cTSWinProcPanelWantsAndFears_Constructor=??0cTSWinProcPanelWantsAndFears@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcPanelWantsAndFears_Destructor=??1cTSWinProcPanelWantsAndFears@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelWantsAndFears_vftable=??_7cTSWinProcPanelWantsAndFears@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelWantsAndFears_face_vftable=??_7cTSWinProcPanelWantsAndFears@@6BcITSWinProcUCPSubPanel@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelWantsAndFears_wants_vftable=??_7cTSWinProcPanelWantsAndFears@@6B@")

namespace {

using Panel = cTSWinProcPanelWantsAndFears;

// What cTSUIBridge sends for its commands of the same names. Parameter 1: the Sim; of the first two, parameter 2: the slot.
enum BridgeMessage : uint32_t {
    kMsgWantChanged = 0x8fce6d68,
    kMsgFearChanged = 0x8fce6d6e,
    kMsgWantsAndFearsChanged = 0x8fce6d62,
    kMsgWantSlotCountChanged = 0x8fce6d74,
    kMsgLockLimitChanged = 0x8fce6d7b, // its kValue48Changed
};

// The panel's children, besides the layouts.
enum Control : uint32_t {
    kWantsPicture = 0x6eb70ac7,
    kFifthWantPicture = 0x6eb70ac9,
    kSixthWantPicture = 0x6eb70ac8,
    kSeventhWantPicture = 0x6eb70ac6,
    kFearsPicture = 0x6eb70aca,
    // of a layout
    kFirstWant = 0xa001,
    kFirstFear = 0xb001,
    kPopupMayNotCover = 0xc000,
    kPopupAnchorD000 = 0xd000,
    kPopupAnchorE00F = 0xe00f,
    kWants = 0xe000, // around the slots
    kWantsTitle = 0xe001,   // the title of the wants; shown and hidden with them, never fading (0x66384c)
    kFears = 0xf000,
    kFearsBesides = 0xf001,
};

constexpr uint32_t kWindowIid = 0x22ba0121;
constexpr uint32_t kWinProcIid = 0x22e85d8e;
constexpr uint32_t kWantIid = 0xcd806eca;
constexpr uint32_t kThumbnailScript = 0x49064901;
constexpr uint32_t kPopupScripts[] = {0x49064903, 0x49064904}; // by mPopupForOuting

struct LayoutFacts {
    uint32_t mWindow, mWants, mFears;
};
constexpr LayoutFacts kLayouts[Panel::kLayoutCount] = {
    {0x2e9e02ba, 4, 3}, {0xce9c9e38, 4, 4}, {0xee9c9e55, 5, 3}, {0xce9c9f29, 5, 4},
    {0xce9c9f2d, 6, 3}, {0xce9c9f39, 7, 3}, {0xce9c9f40, 6, 4},
};

// ---- the pictures ----------------------------------------------------------------------------------------------------

constexpr uint32_t kPlaysBackwards = 8;

cIGZWin *WindowOf(cITSWinAnimatedBMP *picture) { return static_cast<cIGZWin *>(picture->GetWindow()); }

void OpenPicture(cITSWinAnimatedBMP *picture)
{
    if (!picture) return;
    picture->SetFaceFlag(kPlaysBackwards, false);
    picture->Start();
}
void ClosePicture(cITSWinAnimatedBMP *picture)
{
    if (!picture || !WindowOf(picture)->IsVisible()) return;
    picture->SetFaceFlag(kPlaysBackwards, true);
    picture->Start();
}
void StopPicture(cITSWinAnimatedBMP *picture)
{
    if (!picture) return;
    picture->Stop();
    WindowOf(picture)->Hide();
}
bool IsPlaying(cITSWinAnimatedBMP *picture)
{
    return picture && WindowOf(picture)->IsVisible() && picture->IsRunning();
}

// ---- a layout's parts ------------------------------------------------------------------------------------------------

cIGZWin *Child(cIGZWin *window, uint32_t id) { return As<cIGZWin>(window->GetChildWindowFromID(id)); }

void VisitSlots(cIGZWin *layout, uint32_t group, cIGZWin::ChildVisitor visitor, void *context = nullptr)
{
    if (cIGZWin *const slots = Child(layout, group)) slots->VisitChildren(kWindowIid, visitor, context);
}

// The slots of a layout take as long to fade as the picture over them to open.
void SetFadeTimes(cIGZWin *layout, uint32_t group, cITSWinAnimatedBMP *picture)
{
    if (!picture) return;
    uint32_t time = picture->GetAnimationDuration();
    VisitSlots(layout, group, &WantSlotVisitors::SetFadeTimes, &time);
}

bool Contains(const Panel::Slots &slots, uint32_t slot) { return std::find(slots.begin(), slots.end(), slot) != slots.end(); }

// Runs `act` with the window not fading.
template <class Act> void WithoutFading(cIGZWin *window, Act act)
{
    const uint8_t fades = window->IsFlagSet(cGZWin::kFlagFades);
    window->SetFlag(cGZWin::kFlagFades, 0);
    act();
    window->SetFlag(cGZWin::kFlagFades, fades);
}

// The popup beside the panel that describes a want.
cITSWinProcWantInfoPopup *NewPopup(uint32_t script) { return new cTSWinProcWantInfoPopup(script); }

} // namespace

bool __cdecl WantSlotVisitors::SetFadeTimes(cIGZWin *, uint32_t, void *child, void *time)
{
    if (child && time) {
        const uint32_t milliseconds = *static_cast<uint32_t *>(time);
        static_cast<cIGZWin *>(child)->SetDelays(milliseconds, milliseconds);
    }
    return true;
}
bool __cdecl WantSlotVisitors::Hide(cIGZWin *, uint32_t, void *child, void *)
{
    if (child) static_cast<cIGZWin *>(child)->Hide();
    return true;
}
bool __cdecl WantSlotVisitors::HideAtOnce(cIGZWin *, uint32_t, void *child, void *)
{
    auto *const slot = static_cast<cIGZWin *>(child);
    if (slot) WithoutFading(slot, [slot] { slot->Hide(); });
    return true;
}
bool __cdecl WantSlotVisitors::Show(cIGZWin *, uint32_t, void *child, void *)
{
    if (child) static_cast<cIGZWin *>(child)->SetVisible(1);
    return true;
}
bool __cdecl WantSlotVisitors::ShowAtOnce(cIGZWin *, uint32_t, void *child, void *)
{
    auto *const slot = static_cast<cIGZWin *>(child);
    if (slot) WithoutFading(slot, [slot] { slot->SetVisible(1); });
    return true;
}

// ---- construction ----------------------------------------------------------------------------------------------------

cTSWinProcPanelWantsAndFears::cTSWinProcPanelWantsAndFears()
{
    for (const uint32_t id : {kMsgWantChanged, kMsgFearChanged, kMsgWantsAndFearsChanged, kMsgWantSlotCountChanged,
                              kMsgLockLimitChanged})
        mMessages.mIds.insert(id);
}

cTSWinProcPanelWantsAndFears::~cTSWinProcPanelWantsAndFears() noexcept {}

cITSWinProcPanelWantsAndFears *cTSWinProcPanelWantsAndFears::Create() { return new cTSWinProcPanelWantsAndFears; }

bool cTSWinProcPanelWantsAndFears::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcPanelWantsAndFears::kIid) return cTSWinProcUCPSubPanel::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcPanelWantsAndFears *>(this);
    AddRef();
    return true;
}

void cTSWinProcPanelWantsAndFears::SetScoreIsEmpty(bool on)
{
    mScoreIsEmpty = on;
    if (mPopup) mPopup->SetScoreIsEmpty(on);
}

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSWinProcPanelWantsAndFears::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcUCPSubPanel::OnGenMessage5(window, message) || !PanelWindow()) return false;
    mMessages.AddNotifications(nullptr, As<cIGZUnknown>(PanelWindow()));
    const std::pair<uint32_t, cRZAutoRefCount<cITSWinAnimatedBMP> *> pictures[] = {
        {kWantsPicture, &mWantsPicture},           {kFifthWantPicture, &mFifthWantPicture},
        {kSixthWantPicture, &mSixthWantPicture},   {kFearsPicture, &mFearsPicture},
        {kSeventhWantPicture, &mSeventhWantPicture},
    };
    for (const auto &[id, picture] : pictures)
        PanelWindow()->GetChildInterfaceRecursive(id, cITSWinAnimatedBMP::kIid, picture->AsPPVoid());

    for (uint32_t layout = 0; layout < kLayoutCount; ++layout) {
        cIGZWin *const layoutWindow = WindowOfLayout(layout);
        if (!layoutWindow) continue;
        const auto makeThumbnails = [&](Thumbnails &thumbnails, uint32_t count, uint32_t firstChild) {
            thumbnails.resize(count);
            for (uint32_t i = 0; i < count; ++i)
                MakeThumbnail(layoutWindow, firstChild + i, cITSWinProcWantThumbnail::kIID, thumbnails[i].AsPPVoid());
        };
        makeThumbnails(mWants[layout], kLayouts[layout].mWants, kFirstWant);
        makeThumbnails(mFears[layout], kLayouts[layout].mFears, kFirstFear);
        SetFadeTimes(layoutWindow, kWants, mWantsPicture.Get());
        SetFadeTimes(layoutWindow, kFears, mFearsPicture.Get());

        const bool isCurrent = layout == mLayout;
        if (isCurrent) ShowLayout(layoutWindow, true, true, true, true);
        else HideLayout(layoutWindow, true, true);
        layoutWindow->SetFlag(cGZWin::kFlagIgnoresMouse, !isCurrent);
        layoutWindow->SetVisible(1);
        mState = kStill;
        mShownLayout = mLayout;
    }
    return true;
}

bool cTSWinProcPanelWantsAndFears::MakeThumbnail(cIGZWin *window, uint32_t id, uint32_t iid, void **out)
{
    cRZAutoRefCount<cIGZWinGen> place;
    if (!window || !window->GetChildInterfaceRecursive(id, cIGZWinGen::kIID, place.AsPPVoid())) return false;
    const cRZAutoRefCount<cITSWinProcWantThumbnail> thumbnail(new cTSWinProcWantThumbnail);
    cRZAutoRefCount<cIGZWinProc> winProc;
    if (!thumbnail->QueryInterface(kWinProcIid, winProc.AsPPVoid())) return false;
    if (!LoadUIScript(kThumbnailScript, As<cIGZUnknown>(place->GetWindow()), nullptr, nullptr, true)) return false;
    return place->SetWinProc(winProc.Get()) && thumbnail->QueryInterface(iid, out);
}

bool cTSWinProcPanelWantsAndFears::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mMessages.RemoveNotifications(nullptr, As<cIGZUnknown>(window));
    for (uint32_t layout = 0; layout < kLayoutCount; ++layout) {
        mWants[layout].clear();
        mFears[layout].clear();
    }
    if (mPopup) {
        mPopup->GetPopup()->DestroyWindow();
        mPopup = nullptr;
    }
    mWantsPicture = nullptr;
    mFifthWantPicture = nullptr;
    mSixthWantPicture = nullptr;
    mFearsPicture = nullptr;
    mSeventhWantPicture = nullptr;
    return cTSWinProcUCPSubPanel::OnGenMessage6(window, message);
}

bool cTSWinProcPanelWantsAndFears::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!IsWindowVisibleInHierarchy(PanelWindow())) return cRZWinProc4::DoWinProcMessage(window, message);
    switch (message->id) {
    case cITSWinProcWantThumbnail::kSelectWant:
    case cITSWinProcWantThumbnail::kUnlockWant:
    case cITSWinProcWantThumbnail::kLockWant: {
        cRZAutoRefCount<cITSWantInstance> want;
        auto *const object = static_cast<cIGZUnknown *>(message->object);
        if (!object || !object->QueryInterface(kWantIid, want.AsPPVoid())) return true;
        if (message->id == cITSWinProcWantThumbnail::kSelectWant) SelectWant(want.Get());
        else if (message->id == cITSWinProcWantThumbnail::kLockWant) LockWant(want.Get());
        else UnlockWant(want.Get());
        return true;
    }
    case kMsgWantsAndFearsChanged:
        if (message->param1 == mNeighborId) Refresh(true, true);
        return true;
    case kMsgWantChanged:
        if (message->param1 == mNeighborId) RefreshWant(message->param2);
        return true;
    case kMsgFearChanged:
        if (message->param1 == mNeighborId) RefreshFear(message->param2);
        return true;
    case kMsgWantSlotCountChanged:
        if (message->param1 == mNeighborId) OnSlotCountChanged();
        return true;
    case kMsgLockLimitChanged:
        if (message->param1 == mNeighborId) {
            mLockLimit = LockLimit();
            UnlockOverLimit();
        }
        return true;
    default: return cRZWinProc4::DoWinProcMessage(window, message);
    }
}

// ---- the layouts -----------------------------------------------------------------------------------------------------

uint32_t cTSWinProcPanelWantsAndFears::LayoutFor(uint32_t wants, uint32_t fears)
{
    const bool hasFourthFear = fears > 3;
    if (wants <= 4) return hasFourthFear ? 1 : 0;
    if (wants == 5) return hasFourthFear ? 3 : 2;
    if (wants == 6) return hasFourthFear ? 6 : 4;
    return 5;
}

bool cTSWinProcPanelWantsAndFears::GetLayout(uint32_t layout, uint32_t *windowId, uint32_t *wants, uint32_t *fears)
{
    if (layout >= kLayoutCount) return false;
    if (wants) *wants = kLayouts[layout].mWants;
    if (fears) *fears = kLayouts[layout].mFears;
    if (windowId) *windowId = kLayouts[layout].mWindow;
    return true;
}

cIGZWin *cTSWinProcPanelWantsAndFears::WindowOfLayout(uint32_t layout)
{
    uint32_t id;
    return PanelWindow() && GetLayout(layout, &id, nullptr, nullptr) ? Child(PanelWindow(), id) : nullptr;
}

cIGZWin *cTSWinProcPanelWantsAndFears::LayoutWindow() { return WindowOfLayout(mLayout); }

void cTSWinProcPanelWantsAndFears::HideLayout(cIGZWin *window, bool wantsAtOnce, bool fearsAtOnce)
{
    if (!window) return;
    VisitSlots(window, kWants, wantsAtOnce ? &WantSlotVisitors::HideAtOnce : &WantSlotVisitors::Hide);
    VisitSlots(window, kFears, fearsAtOnce ? &WantSlotVisitors::HideAtOnce : &WantSlotVisitors::Hide);
    if (cIGZWin *const besides = Child(window, kWantsTitle)) besides->Hide();
    if (cIGZWin *const besides = Child(window, kFearsBesides)) besides->Hide();
}

void cTSWinProcPanelWantsAndFears::ShowLayout(cIGZWin *window, bool wantsAtOnce, bool fearsAtOnce, bool wants, bool fears)
{
    if (!window) return;
    if (wants) VisitSlots(window, kWants, wantsAtOnce ? &WantSlotVisitors::ShowAtOnce : &WantSlotVisitors::Show);
    if (fears) VisitSlots(window, kFears, fearsAtOnce ? &WantSlotVisitors::ShowAtOnce : &WantSlotVisitors::Show);
    if (cIGZWin *const besides = Child(window, kWantsTitle)) besides->SetVisible(1);
    if (cIGZWin *const besides = Child(window, kFearsBesides)) besides->SetVisible(1);
}

void cTSWinProcPanelWantsAndFears::UnidentifiedPanel4()
{
    int32_t wantCount = 0, fearCount = 0, lockLimit = 1;
    if (cITSWantSimulator *const service = WantsOfNeighbor()) {
        service->Counts(mNeighborId, &wantCount, &fearCount);
        service->Value48(mNeighborId, &lockLimit);
    }
    const auto wants = static_cast<uint32_t>(wantCount), fears = static_cast<uint32_t>(fearCount);
    const bool isLockLimitNew = static_cast<uint32_t>(lockLimit) != mLockLimit;
    mLockLimit = lockLimit;
    if (wants != mWantCount || fears != mFearCount) {
        mWantCount = wants;
        mFearCount = fears;
        const uint32_t layout = LayoutFor(wants, fears);
        if (layout != mLayout) {
            ClearLayout(mLayout);
            mLockedSlots.clear();
            mLayout = mShownLayout = layout;
        }
    }
    for (uint32_t layout = 0; layout < kLayoutCount; ++layout) {
        cIGZWin *const window = WindowOfLayout(layout);
        if (!window) continue;
        const bool isCurrent = layout == mLayout;
        if (isCurrent) ShowLayout(window, true, true, true, true);
        else HideLayout(window, true, true);
        window->SetFlag(cGZWin::kFlagIgnoresMouse, !isCurrent);
        window->Invalidate();
    }
    mState = kStill;
    for (const auto *picture : {&mWantsPicture, &mFifthWantPicture, &mSixthWantPicture, &mFearsPicture, &mSeventhWantPicture})
        StopPicture(picture->Get());
    Refresh(false, false);
    if (isLockLimitNew) UnlockOverLimit();
}

// More slots come with an animation, fewer at once.
void cTSWinProcPanelWantsAndFears::OnSlotCountChanged()
{
    int32_t wantCount = 0, fearCount = 0;
    cITSWantSimulator *const service = TSGlobals() ? TSGlobals()->GetWantFearService() : nullptr;
    if (service && mNeighborId >= 0) service->Counts(mNeighborId, &wantCount, &fearCount);
    const auto wants = static_cast<uint32_t>(wantCount), fears = static_cast<uint32_t>(fearCount);
    if (wants == mWantCount && fears == mFearCount) return;
    if (wants > mWantCount) {
        mState = mWantCount == 4 ? kFifthWant : kWantsGrow;
    } else if (fears > mFearCount) {
        mState = kFearsGrow;
    } else {
        mState = kStill;
        UnidentifiedPanel4();
        return;
    }
    mShownLayout = mLayout;
    mLayout = LayoutFor(wants, fears);
    if (mLayout == mShownLayout) return;
    mWantCount = wants;
    mFearCount = fears;
    for (uint32_t layout = 0; layout < kLayoutCount; ++layout) {
        if (cIGZWin *const window = WindowOfLayout(layout)) window->SetFlag(cGZWin::kFlagIgnoresMouse, layout != mLayout);
    }
}

// The half that grows fades away; the new layout shows the other half only, until its picture has opened.
void cTSWinProcPanelWantsAndFears::SwitchLayout(bool doWantsGrow)
{
    if (!PanelWindow() || mShownLayout == mLayout) return;
    HideLayout(WindowOfLayout(mShownLayout), !doWantsGrow, doWantsGrow);
    Refresh(false, false);
    ShowLayout(WindowOfLayout(mLayout), !doWantsGrow, doWantsGrow, !doWantsGrow, doWantsGrow);
    mShownLayout = mLayout;
}

void cTSWinProcPanelWantsAndFears::OpenWantsPictures()
{
    switch (mWantCount) {
    case 5:
        OpenPicture(mWantsPicture.Get());
        OpenPicture(mFifthWantPicture.Get());
        break;
    case 6:
        OpenPicture(mWantsPicture.Get());
        OpenPicture(mSixthWantPicture.Get());
        break;
    case 7:
        OpenPicture(mSixthWantPicture.Get());
        OpenPicture(mSeventhWantPicture.Get());
        break;
    default:
        for (const auto *picture : {&mWantsPicture, &mFifthWantPicture, &mSixthWantPicture, &mSeventhWantPicture})
            StopPicture(picture->Get());
        break;
    }
}

void cTSWinProcPanelWantsAndFears::ShowSlots(uint32_t group)
{
    if (cIGZWin *const window = LayoutWindow()) VisitSlots(window, group, &WantSlotVisitors::Show);
}

void cTSWinProcPanelWantsAndFears::Animate(bool canClear, bool canOpen)
{
    if (!IsShown()) return;
    cITSWinAnimatedBMP *const wantsPictures[] = {mWantsPicture.Get(), mFifthWantPicture.Get(), mSixthWantPicture.Get(),
                                                 mSeventhWantPicture.Get()};
    cITSWinAnimatedBMP *const fearsPicture = mFearsPicture.Get();
    const auto areWantsPlaying = [&] { return std::any_of(std::begin(wantsPictures), std::end(wantsPictures), IsPlaying); };
    switch (mState) {
    case kStill: break;
    case kFifthWant:
        if (canClear) mState = kWantsGrow;
        break;

    case kWantsGrow:
        mState = kWantsCleared;
        SwitchLayout(true);
        break;
    case kWantsCleared:
        if (canOpen) mState = kOpenWants;
        break;
    case kOpenWants:
        OpenWantsPictures();
        StopPicture(fearsPicture);
        mState = kWantsOpening;
        break;
    case kWantsOpening:
        if (areWantsPlaying()) break;
        for (cITSWinAnimatedBMP *picture : wantsPictures) ClosePicture(picture);
        ShowSlots(kWants);
        Refresh(true, false);
        mState = kWantsClosing;
        break;
    case kWantsClosing:
        if (areWantsPlaying()) break;
        for (cITSWinAnimatedBMP *picture : wantsPictures) StopPicture(picture);
        mState = kStill;
        ClearOtherLayouts();
        break;

    case kFearsGrow:
        mState = kOpenFears;
        SwitchLayout(false);
        break;
    case kOpenFears:
        if (mFearCount == 4) OpenPicture(fearsPicture);
        else StopPicture(fearsPicture);
        for (cITSWinAnimatedBMP *picture : wantsPictures) StopPicture(picture);
        mState = kFearsOpening;
        break;
    case kFearsOpening:
        if (IsPlaying(fearsPicture)) break;
        ClosePicture(fearsPicture);
        ShowSlots(kFears);
        Refresh(false, true);
        mState = kFearsClosing;
        break;
    case kFearsClosing:
        if (IsPlaying(fearsPicture)) break;
        StopPicture(fearsPicture);
        mState = kStill;
        ClearOtherLayouts();
        break;
    }
}

// ---- the wants -------------------------------------------------------------------------------------------------------

cITSWantSimulator *cTSWinProcPanelWantsAndFears::WantsOfNeighbor()
{
    return TSGlobals() && mNeighborId > 0 ? TSGlobals()->GetWantFearService() : nullptr;
}

cITSWinProcWantThumbnail *cTSWinProcPanelWantsAndFears::ThumbnailAt(uint32_t slot)
{
    const bool isFear = slot >= kFirstFearSlot;
    const Thumbnails &thumbnails = isFear ? mFears[mLayout] : mWants[mLayout];
    const uint32_t index = isFear ? slot - kFirstFearSlot : slot;
    return index < thumbnails.size() ? thumbnails[index].Get() : nullptr;
}

template <class Visit> void cTSWinProcPanelWantsAndFears::ForEachThumbnail(uint32_t layout, Visit visit)
{
    const auto visitAll = [&visit](const Thumbnails &thumbnails, uint32_t slot) {
        for (const auto &thumbnail : thumbnails) {
            if (thumbnail) visit(thumbnail.Get(), slot);
            ++slot;
        }
    };
    visitAll(mWants[layout], 0);
    visitAll(mFears[layout], kFirstFearSlot);
}

void cTSWinProcPanelWantsAndFears::ClearLayout(uint32_t layout)
{
    ForEachThumbnail(layout, [](cITSWinProcWantThumbnail *thumbnail, uint32_t) {
        thumbnail->SetWant(nullptr, false, false, false);
        thumbnail->SetNeighbor(0);
    });
}

void cTSWinProcPanelWantsAndFears::ClearOtherLayouts()
{
    for (uint32_t layout = 0; layout < kLayoutCount; ++layout) {
        if (layout != mLayout) ClearLayout(layout);
    }
}

void cTSWinProcPanelWantsAndFears::Refresh(bool rollWants, bool rollFears)
{
    SelectNothing();
    cITSWantSimulator *const service = WantsOfNeighbor();
    if (!service) return;
    const WantRefList &wants = *service->List30(mNeighborId);
    const WantRefList &fears = *service->List38(mNeighborId);
    mLockedSlots.clear();
    FillSlots(mWants[mLayout], wants, 0, rollWants);
    FillSlots(mFears[mLayout], fears, kFirstFearSlot, rollFears);
    UnlockOverLimit();
}

void cTSWinProcPanelWantsAndFears::FillSlots(Thumbnails &thumbnails, const WantRefList &wants, uint32_t firstSlot, bool roll)
{
    for (uint32_t i = 0; i < thumbnails.size(); ++i) {
        cITSWinProcWantThumbnail *const thumbnail = thumbnails[i].Get();
        if (!thumbnail) continue;
        thumbnail->SetNeighbor(mNeighborId);
        const bool hasSlot = i < wants.Size();
        cITSWantInstance *const want = hasSlot ? wants.At(i) : nullptr;
        thumbnail->SetWant(want, false, hasSlot && roll, mState == kStill);
        if (want && want->IsLocked()) mLockedSlots.push_back(firstSlot + i);
    }
}

void cTSWinProcPanelWantsAndFears::RefreshWant(uint32_t index)
{
    cITSWantSimulator *const service = WantsOfNeighbor();
    if (!service || index >= mWants[mLayout].size()) return;
    RefreshSlot(mWants[mLayout][index].Get(), *service->List30(mNeighborId), index, index);
}

void cTSWinProcPanelWantsAndFears::RefreshFear(uint32_t index)
{
    cITSWantSimulator *const service = WantsOfNeighbor();
    if (!service || index >= mFears[mLayout].size()) return;
    RefreshSlot(mFears[mLayout][index].Get(), *service->List38(mNeighborId), index, kFirstFearSlot + index);
}

void cTSWinProcPanelWantsAndFears::RefreshSlot(cITSWinProcWantThumbnail *thumbnail, const WantRefList &wants, uint32_t index,
                                               uint32_t slot)
{
    if (!thumbnail) return;
    const auto isLocked = [thumbnail] { return thumbnail->GetWant() && thumbnail->GetWant()->IsLocked(); };
    thumbnail->SetNeighbor(mNeighborId);
    if (thumbnail->IsSelected()) SelectNothing();
    const bool wasLocked = isLocked();
    const bool hasSlot = index < wants.Size();
    thumbnail->SetWant(hasSlot ? wants.At(index) : nullptr, hasSlot, false, mState == kStill);
    if (isLocked() == wasLocked) return;
    if (wasLocked) {
        RemoveLockedSlots(Slots{slot});
    } else {
        AddLockedSlots(Slots{slot});
        UnlockOverLimit();
    }
}

void cTSWinProcPanelWantsAndFears::SelectNothing() { SelectWant(nullptr); }

void cTSWinProcPanelWantsAndFears::SelectWant(cITSWantInstance *want)
{
    ForEachThumbnail(mLayout, [want](cITSWinProcWantThumbnail *thumbnail, uint32_t) {
        thumbnail->SetSelected(thumbnail->GetWant() == want);
    });
    if (!want || !PanelWindow()) {
        if (mPopup) mPopup->GetPopup()->Hide();
        return;
    }
    if (!mPopup && !MakePopup()) return;
    cITSWinProcPopup *const popup = mPopup->GetPopup();
    if (cIGZWin *const layout = LayoutWindow()) {
        const uint32_t anchorId = mPopupBesidePanel ? kPopupAnchorD000 : kPopupAnchorE00F;
        if (auto *const anchor = As<cIGZWin>(layout->GetChildWindowFromIDRecursive(anchorId))) {
            const int32_t *const area = anchor->GetScreenAreaPtr(); // left, top, right, bottom
            popup->SetAnchorPosition(area[0], area[1], area[2] - area[0]);
        }
        if (auto *const uncovered = As<cIGZWin>(layout->GetChildWindowFromIDRecursive(kPopupMayNotCover)))
            popup->SetAvoidRect(uncovered->GetScreenAreaPtr());
    }
    popup->SetParentWindow(As<cIGZUnknown>(PanelWindow()));
    mPopup->SetWant(want);
    popup->Show();
}

bool cTSWinProcPanelWantsAndFears::MakePopup()
{
    mPopup = NewPopup(kPopupScripts[mPopupForOuting]);
    mPopup->SetIsPointerBelow(mPopupBesidePanel);
    mPopup->SetScoreIsEmpty(mScoreIsEmpty);
    if (!mPopup->GetPopup()->LoadWindow()) mPopup = nullptr;
    return static_cast<bool>(mPopup);
}

// ---- the locks -------------------------------------------------------------------------------------------------------

int32_t cTSWinProcPanelWantsAndFears::LockLimit()
{
    int32_t limit = 1;
    if (cITSWantSimulator *const service = WantsOfNeighbor()) service->Value48(mNeighborId, &limit);
    return limit;
}

cTSWinProcPanelWantsAndFears::Slots cTSWinProcPanelWantsAndFears::SlotsOf(cITSWantInstance *want)
{
    Slots slots;
    if (want) {
        ForEachThumbnail(mLayout, [&](cITSWinProcWantThumbnail *thumbnail, uint32_t slot) {
            if (thumbnail->GetWant() == want) slots.push_back(slot);
        });
    }
    return slots;
}

void cTSWinProcPanelWantsAndFears::LockWant(cITSWantInstance *want)
{
    if (!want || want->IsLocked()) return;
    const Slots slots = SlotsOf(want);
    for (const uint32_t slot : slots) ThumbnailAt(slot)->SetLocked(true);
    AddLockedSlots(slots);
    UnlockOverLimit();
}

void cTSWinProcPanelWantsAndFears::UnlockWant(cITSWantInstance *want)
{
    if (!want || !want->IsLocked()) return;
    const Slots slots = SlotsOf(want);
    for (const uint32_t slot : slots) ThumbnailAt(slot)->SetLocked(false);
    RemoveLockedSlots(slots);
}

void cTSWinProcPanelWantsAndFears::AddLockedSlots(const Slots &slots)
{
    RemoveLockedSlots(slots);
    mLockedSlots.insert(mLockedSlots.end(), slots.begin(), slots.end());
}

void cTSWinProcPanelWantsAndFears::RemoveLockedSlots(const Slots &slots)
{
    std::erase_if(mLockedSlots, [&slots](uint32_t slot) { return Contains(slots, slot); });
}

void cTSWinProcPanelWantsAndFears::UnlockOverLimit()
{
    while (mLockedSlots.size() > mLockLimit) {
        const uint32_t oldest = mLockedSlots.front();
        mLockedSlots.pop_front();
        if (cITSWinProcWantThumbnail *const thumbnail = ThumbnailAt(oldest)) thumbnail->SetLocked(false);
    }
}

// ---- the game's slot RVAs --------------------------------------------------------------------------------------------

using Adapters = cTSWinProcPanelWantsAndFearsAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
cTSWinProcPanelWantsAndFears *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSWinProcPanelWantsAndFears::~cTSWinProcPanelWantsAndFears();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall Adapters::DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::DoWinProcMessage(window, message);
}
bool __fastcall Adapters::OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall Adapters::OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
void __fastcall Adapters::UnidentifiedPanel4(cITSWinProcUCPSubPanel *face)
{
    static_cast<Self *>(face)->Self::UnidentifiedPanel4();
}
cITSWinProcUCPSubPanel *__fastcall Adapters::GetSubPanel(Face *face) { return static_cast<Self *>(face)->Self::GetSubPanel(); }
void __fastcall Adapters::SetNeighbor(Face *face, void *, int16_t neighborId)
{
    static_cast<Self *>(face)->Self::SetNeighbor(neighborId);
}
void __fastcall Adapters::SetPopupBesidePanel(Face *face, void *, bool on)
{
    static_cast<Self *>(face)->Self::SetPopupBesidePanel(on);
}
void __fastcall Adapters::SetScoreIsEmpty(Face *face, void *, bool on)
{
    static_cast<Self *>(face)->Self::SetScoreIsEmpty(on);
}
void __fastcall Adapters::SetPopupForOuting(Face *face, void *, bool on)
{
    static_cast<Self *>(face)->Self::SetPopupForOuting(on);
}
void __fastcall Adapters::Animate(Face *face, void *, bool canClear, bool canOpen)
{
    static_cast<Self *>(face)->Self::Animate(canClear, canOpen);
}
