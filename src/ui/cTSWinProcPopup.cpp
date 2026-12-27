// cTSWinProcPopup (src/ui/cTSWinProcPopup.h).
#include "ui/cTSWinProcPopup.h"

#include "gz/LoadUIScript.h"
#include "gz/cGZClipboardManagerClipboard.h" // GetMessageServer
#include "gz/cGZMessageServer.h"             // cIGZMessageServer
#include "gz/cGZSndSys.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "misc/UtilitiesC.h"                 // GetCachedServiceObjectD
#include "rz/ServiceGetters.h"               // GetCachedSoundProbe
#include "rz/cRZString.h"

#include <cstdio>

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPopup_vftable=??_7cTSWinProcPopup@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPopup_face_vftable=??_7cTSWinProcPopup@@6BcITSWinProcPopup@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcPopup_Constructor=??0cTSWinProcPopup@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcPopup_Destructor=??1cTSWinProcPopup@@UAE@XZ")

namespace {

constexpr uint32_t kWinIid = 0x22ba0121;
constexpr uint32_t kFlagTimerWindow = 0x20;
constexpr uint32_t kFlagPopup2000 = 0x2000;
constexpr uint32_t kFlagBringToFront800 = 0x800;
constexpr uint32_t kAlignRightOfAvoid = 0x10;
constexpr uint32_t kAlignBelowAvoid = 0x800000;

// Constexpr CRC24 | 0xff000000 matching staticinit::InitNameKey (StaticInit.cpp slots 411/412:
// 0x10de58c "ui_softwindow_open" and 0x10de590 "ui_softwindow_close", never mutated after init).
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

constexpr uint32_t kSoundSoftWindowOpen = SoundKeyHash("ui_softwindow_open");
constexpr uint32_t kSoundSoftWindowClose = SoundKeyHash("ui_softwindow_close");

ifaces::cIGZWin *AsWin(void *p) { return static_cast<ifaces::cIGZWin *>(p); }
ifaces::cIGZWinMgr *WinMgr() { return static_cast<ifaces::cIGZWinMgr *>(GetCachedServiceObjectD()); }
cIGZSndSys *SoundSystem() { return static_cast<cIGZSndSys *>(GetCachedSoundProbe()); }

void ReleaseAndClear(RZUnknownSlot &slot)
{
    void *obj = slot.mObject;
    if (obj != nullptr) {
        slot.mObject = nullptr;
        static_cast<cIGZUnknown *>(obj)->Release();
    }
}

// 0x5c8b6d: closed-interval containment test (left <= x <= right && top <= y <= bottom).
bool RectContains(const cTSWinProcPopup::Rect &r, int32_t x, int32_t y)
{
    return x >= r.left && y >= r.top && x <= r.right && y <= r.bottom;
}

// 0x5cff35: open-interval overlap test between two rectangles.
bool RectIntersects(const int32_t *a, const cTSWinProcPopup::Rect &b)
{
    return b.left < a[2] && a[0] < b.right && b.top < a[3] && a[1] < b.bottom;
}

// 0x743745: walks the window and every parent checking IsVisible().
bool IsVisibleChain(ifaces::cIGZWin *window)
{
    while (window != nullptr) {
        if (!window->IsVisible()) return false;
        window = AsWin(window->GetParent());
    }
    return true;
}

// Matches cTSAnchorFilter (0x74367d, vtable 0xdf63bc): accepts a visible-in-tree window with mTargetId.
class AnchorWindowFilter {
public:
    explicit AnchorWindowFilter(uint32_t id) : mTargetId(id) {}
    virtual bool IsIncluded(void *window)
    {
        auto *win = AsWin(window);
        return win != nullptr && win->GetID() == mTargetId && win->IsVisibleInTree();
    }
    uint32_t mTargetId;
};

} // namespace

// 0x741b8f: aligns `window` so its child `anchorId` coincides with the target window named in that child's caption.
bool __cdecl SnapWindowToAnchor(ifaces::cIGZWin *window, ifaces::cIGZWin *root, uint32_t anchorId)
{
    if (root == nullptr) root = AsWin(WinMgr()->GetMainWindow());
    ifaces::cIGZWin *const anchorWin = AsWin(window->GetChildWindowFromIDRecursive(anchorId));
    if (root == nullptr || anchorWin == nullptr) return false;

    cRZString caption(*static_cast<const cIGZString *>(anchorWin->GetCaption()));
    // DEVIATION(init): 0x741b8f leaves targetId uninitialized on the stack when sscanf matches ":%c%c" or fails all
    // three formats; zero-initializing avoids reading uninitialized stack memory.
    uint32_t targetId = 0;
    char alignX = 'c';
    char alignY = 'm';
    const char *text = caption.ToChar();
#pragma warning(push)
#pragma warning(disable : 4996) // sscanf matches 0x741b8f's exact parsing
    if (std::sscanf(text, "%08x:%c%c", &targetId, &alignX, &alignY) != 3) {
        if (std::sscanf(text, ":%c%c", &alignX, &alignY) != 2) {
            std::sscanf(text, "%08x", &targetId);
        }
    }
#pragma warning(pop)
    if (targetId == 0) return false;

    AnchorWindowFilter filter(targetId);
    ifaces::cIGZWin *target = AsWin(root->FindInTree(&filter));
    if (target == nullptr) {
        target = AsWin(root->GetChildWindowFromIDRecursive(targetId));
        if (target == nullptr) return false;
    }

    int32_t targetX = 0;
    int32_t targetY = 0;
    int32_t anchorX = 0;
    int32_t anchorY = 0;
    target->AddOffset(&targetX, &targetY);
    anchorWin->AddOffset(&anchorX, &anchorY);
    window->MoveBy(targetX - anchorX, targetY - anchorY);
    return true;
}

// 0x748d50: initializes fields, constructs mode-4 stopwatch (0x1c9030 + redundant SetMode(4) 0x1c981d).
// DEVIATION(init): default-member initializers zero fields the original ctor leaves untouched (mPointerMarginRight,
// mPointerInsetX, mBodyPointerGap, mInitialPointerHeight, mShowDelayMs, mAvoidRect).
cTSWinProcPopup::cTSWinProcPopup()
{
    mStopwatch.Construct(4);
}

// 0x748def: releases the five held windows in reverse member order, then cRZWinProc4's destructor.
cTSWinProcPopup::~cTSWinProcPopup()
{
    if (mPointerWindow.mObject != nullptr) static_cast<cIGZUnknown *>(mPointerWindow.mObject)->Release();
    if (mBodyWindow.mObject != nullptr) static_cast<cIGZUnknown *>(mBodyWindow.mObject)->Release();
    if (mWindow.mObject != nullptr) static_cast<cIGZUnknown *>(mWindow.mObject)->Release();
    if (mTriggerWindow.mObject != nullptr) static_cast<cIGZUnknown *>(mTriggerWindow.mObject)->Release();
    if (mParentWindow.mObject != nullptr) static_cast<cIGZUnknown *>(mParentWindow.mObject)->Release();
}

bool cTSWinProcPopup::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == cITSWinProcPopup::kIID) {
        *ppv = static_cast<cITSWinProcPopup *>(this);
        AddRef();
        return true;
    }
    return cRZWinProc4::QueryInterface(riid, ppv);
}

// slot 3, 0x748f64
bool cTSWinProcPopup::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id == kMsgHidePopup) Hide();
    return cRZWinProc4::DoWinProcMessage(window, message);
}

// slot 6, 0x7496dc
bool cTSWinProcPopup::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow.Assign(window);
    ifaces::cIGZWin *const win = AsWin(mWindow.mObject);
    if (win == nullptr) return false;

    win->SetFlag(kFlagTimerWindow, 1);
    win->SetFlag(kFlagPopup2000, 1);

    ReleaseAndClear(mBodyWindow);
    win->GetChildInterface(mBodyControlId, kWinIid, &mBodyWindow.mObject);

    ReleaseAndClear(mPointerWindow);
    win->GetChildInterface(mPointerControlId, kWinIid, &mPointerWindow.mObject);

    ifaces::cIGZWin *const pointer = AsWin(mPointerWindow.mObject);
    if (pointer == nullptr) {
        mPointerMarginRight = 0;
        mPointerInsetX = 0;
        mBodyPointerGap = 0;
    } else {
        const int32_t ptrRight = pointer->GetRight();
        const int32_t winWidth = win->GetWidth();
        mPointerMarginRight = winWidth - ptrRight;
        mInitialPointerHeight = pointer->GetHeight();

        ifaces::cIGZWin *const ptrChild = AsWin(pointer->GetChildWindowFromID(1));
        mPointerInsetX = ptrChild != nullptr ? ptrChild->GetLeft() : 0;

        int32_t bodyBottomMargin = 0;
        ifaces::cIGZWin *const body = AsWin(mBodyWindow.mObject);
        if (body == nullptr) {
            mBodyPointerGap = 0;
        } else if (mPointerAtBottom) {
            const int32_t ptrTop = pointer->GetTop();
            const int32_t bodyBottom = body->GetBottom();
            mBodyPointerGap = bodyBottom - ptrTop;
        } else {
            const int32_t bodyTop = body->GetTop();
            const int32_t ptrBottom = pointer->GetBottom();
            mBodyPointerGap = ptrBottom - bodyTop;
            const int32_t bodyBottom = body->GetBottom();
            const int32_t winHeight = win->GetHeight();
            bodyBottomMargin = winHeight - bodyBottom;
        }
        mBodyBottomMargin = bodyBottomMargin;
    }

    win->Hide();
    static_cast<cIGZMessageServer *>(GetMessageServer())
        ->AddNotification(reinterpret_cast<cIGZMessageTarget *>(mWindow.mObject), kMsgHidePopup);
    return true;
}

// slot 7, 0x749879
bool cTSWinProcPopup::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    if (mWindow.mObject != nullptr) {
        static_cast<cIGZMessageServer *>(GetMessageServer())
            ->RemoveNotification(reinterpret_cast<cIGZMessageTarget *>(mWindow.mObject), kMsgHidePopup);
    }
    mWindow.Assign(nullptr);
    mParentWindow.Assign(nullptr);
    mTriggerWindow.Assign(nullptr);
    mBodyWindow.Assign(nullptr);
    mPointerWindow.Assign(nullptr);
    return true;
}

// slot 24, 0x7498ce
bool cTSWinProcPopup::OnTick(ifaces::cIGZWin *)
{
    bool cursorOutside = false;
    if (mWindow.mObject != nullptr) {
        if (IsShown() && mAutoHide && mParentWindow.mObject != nullptr &&
            !IsVisibleChain(AsWin(mParentWindow.mObject))) {
            Hide();
        }
        if (WinMgr() != nullptr) {
            int32_t x = 0;
            int32_t y = 0;
            WinMgr()->GetCursorPos(&x, &y);
            if (IsShown()) {
                int32_t sx = x;
                int32_t sy = y;
                WinMgr()->ScaleUp(&sx, &sy);
                if (!RectContains(mAvoidRect, x, y) && !RectContains(mAvoidRect, sx, sy)) cursorOutside = true;
                if (mAutoHide && cursorOutside) Hide();
            } else if (mStopwatch.IsRunning()) {
                ifaces::cIGZWin *const trigger = AsWin(mTriggerWindow.mObject);
                if (trigger != nullptr && trigger->ContainsScreenPoint(x, y)) {
                    if (mStopwatch.Elapsed() >= mShowDelayMs) Show();
                } else {
                    mStopwatch.Stop();
                }
            }
        }
    }
    return true;
}

// slot 28, 0x74904d
void cTSWinProcPopup::UpdateLayout()
{
    ifaces::cIGZWin *const win = AsWin(mWindow.mObject);
    if (win == nullptr) return;

    ifaces::cIGZWin *const body = AsWin(mBodyWindow.mObject);
    if (body != nullptr) {
        ifaces::cIGZWin *const pointer = AsWin(mPointerWindow.mObject);
        if (pointer != nullptr) {
            int32_t extra = 0;
            int32_t ptrHeight = 0;
            if (mPointerAtBottom) {
                const int32_t bodyTop = body->GetTop();
                extra = mBodyPointerGap - bodyTop;
                ptrHeight = pointer->GetHeight();
            } else {
                ptrHeight = pointer->GetHeight();
                extra = mBodyPointerGap - mBodyBottomMargin;
            }
            const int32_t newHeight = win->GetHeight() + (extra - ptrHeight);
            const int32_t winWidth = win->GetWidth();
            body->SetSize(winWidth, newHeight);
        } else {
            const int32_t bodyTop = body->GetTop();
            const int32_t newHeight = win->GetHeight() - bodyTop;
            const int32_t winWidth = win->GetWidth();
            body->SetSize(winWidth, newHeight);
        }
    }

    ifaces::cIGZWin *const pointer = AsWin(mPointerWindow.mObject);
    if (pointer != nullptr && mPointerAtBottom) {
        const int32_t ptrHeight = pointer->GetHeight();
        const int32_t winHeight = win->GetHeight();
        const int32_t ptrLeft = pointer->GetLeft();
        pointer->MoveTo(ptrLeft, winHeight - ptrHeight);
    }

    if (!SnapWindowToAnchor(win, AsWin(mParentWindow.mObject), kAnchorControlId)) {
        if (pointer != nullptr) {
            const int32_t winWidth = win->GetWidth();
            const int32_t maxSpan = winWidth - mPointerMarginRight * 2;
            int32_t anchorX = mAnchorX;
            if (mAnchorWidth != 0) {
                const uint32_t doubleInset = static_cast<uint32_t>(mPointerInsetX) * 2u;
                const uint32_t available = static_cast<uint32_t>(maxSpan) - doubleInset;
                const uint32_t desiredWidth = mAnchorWidth + doubleInset;
                if (mAnchorWidth > available) {
                    anchorX += static_cast<int32_t>((desiredWidth - static_cast<uint32_t>(maxSpan)) >> 1);
                    pointer->SetWidth(maxSpan);
                    const int32_t ptrTop = pointer->GetTop();
                    pointer->MoveTo(mPointerMarginRight, ptrTop);
                } else {
                    pointer->SetWidth(static_cast<int32_t>(desiredWidth));
                    const int32_t curWinWidth = win->GetWidth();
                    const int32_t ptrTop = pointer->GetTop();
                    const int32_t ptrWidth = pointer->GetWidth();
                    pointer->MoveTo((curWinWidth - mPointerMarginRight) - ptrWidth, ptrTop);
                }
            }
            if (mPointerAtBottom) {
                const int32_t winHeight = win->GetHeight();
                const int32_t destY = mAnchorY - winHeight;
                const int32_t ptrLeft = pointer->GetLeft();
                win->MoveTo(anchorX - mPointerInsetX - ptrLeft, destY);
            } else {
                const int32_t ptrLeft = pointer->GetLeft();
                win->MoveTo(anchorX - ptrLeft - mPointerInsetX, mAnchorY);
            }
            win->Invalidate();
        } else if (mUseAvoidRect) {
            int32_t destX = 0;
            if ((mAlignFlags & kAlignRightOfAvoid) != 0) {
                destX = mAvoidRect.right;
            } else {
                destX = mAvoidRect.left - win->GetWidth();
            }
            int32_t destY = 0;
            if ((mAlignFlags & kAlignBelowAvoid) != 0) {
                destY = mAvoidRect.bottom;
            } else {
                destY = mAvoidRect.top - win->GetHeight();
            }
            win->MoveTo(destX, destY);
        }
    }

    int32_t dx = 0;
    int32_t dy = 0;
    ifaces::cIGZWin *const mainWin = AsWin(WinMgr()->GetMainWindow());
    if (mainWin != nullptr) {
        if (mMinX == static_cast<int32_t>(0x80000000u)) {
            mMinX = AsWin(WinMgr()->GetMainWindow())->GetScreenAreaPtr()[0];
        }
        if (mMaxX == 0x7fffffff) {
            mMaxX = AsWin(WinMgr()->GetMainWindow())->GetScreenAreaPtr()[2];
        }
        const int32_t mainTop = AsWin(WinMgr()->GetMainWindow())->GetScreenAreaPtr()[1];
        const int32_t mainBottom = AsWin(WinMgr()->GetMainWindow())->GetScreenAreaPtr()[3];
        if (win->GetScreenAreaPtr()[1] < mainTop) {
            dy = mainTop - win->GetScreenAreaPtr()[1];
        }
        if (win->GetScreenAreaPtr()[3] > mainBottom) {
            // ORIGINAL-BUG: 0x7493bf computes winBottom - mainBottom (positive, moving down) instead of
            // mainBottom - winBottom.
            dy = win->GetScreenAreaPtr()[3] - mainBottom;
        }
    }

    if (win->GetScreenAreaPtr()[0] < mMinX) {
        dx = mMinX - win->GetScreenAreaPtr()[0];
    }
    if (win->GetScreenAreaPtr()[2] > mMaxX) {
        dx = mMaxX - win->GetScreenAreaPtr()[2];
    }
    win->MoveBy(dx, dy);

    if (pointer != nullptr) {
        pointer->MoveBy(-dx, -dy);
    } else if (mUseAvoidRect) {
        const uint32_t flags = mAlignFlags;
        int32_t attempts = 3;
        while (RectIntersects(win->GetScreenAreaPtr(), mAvoidRect) && attempts > 0) {
            --attempts;
            const int32_t *const area = win->GetScreenAreaPtr();
            const int32_t winLeft = area[0];
            const int32_t winTop = area[1];
            const int32_t winRight = area[2];
            const int32_t winBottom = area[3];
            if ((mAvoidRect.top < winTop && mAvoidRect.bottom > winBottom) ||
                (mAvoidRect.top > winTop && mAvoidRect.bottom < winBottom)) {
                int32_t newY = mAvoidRect.bottom;
                if ((flags & kAlignBelowAvoid) != 0) {
                    newY = mAvoidRect.top - win->GetHeight();
                }
                const int32_t curLeft = win->GetLeft();
                win->MoveTo(curLeft, newY);
            } else if ((mAvoidRect.left < winLeft && mAvoidRect.right > winLeft) ||
                       (mAvoidRect.left > winLeft && mAvoidRect.left < winRight)) {
                int32_t newX = mAvoidRect.right;
                if ((flags & kAlignRightOfAvoid) != 0) {
                    newX = mAvoidRect.left - win->GetWidth();
                }
                const int32_t curTop = win->GetTop();
                win->MoveTo(newX, curTop);
            }
        }
    }
}

// slot 29, 0x748f8d
int32_t cTSWinProcPopup::GetPointerHeightDelta()
{
    ifaces::cIGZWin *const pointer = AsWin(mPointerWindow.mObject);
    if (pointer != nullptr) return pointer->GetHeight() - mInitialPointerHeight;
    return 0;
}

// cITSWinProcPopup slot 3, 0x748f02
bool cTSWinProcPopup::LoadWindow()
{
    if (WinMgr() == nullptr) return false;
    cIGZUnknown *const mainWin = static_cast<cIGZUnknown *>(WinMgr()->GetMainWindow());
    const uint32_t scriptInstance = GetScriptInstance();
    return LoadUIScript(scriptInstance, mainWin, static_cast<cIGZWinProc *>(this), nullptr, true);
}

// cITSWinProcPopup slot 4, 0x748f39
bool cTSWinProcPopup::DestroyWindow()
{
    ifaces::cIGZWin *const win = AsWin(mWindow.mObject);
    if (win != nullptr && win->GetParent() != nullptr) {
        return AsWin(win->GetParent())->DestroyWindow(win);
    }
    return false;
}

// cITSWinProcPopup slot 5, 0x748fa8
void cTSWinProcPopup::Hide()
{
    mStopwatch.Stop();
    OnBeforeHide();
    ifaces::cIGZWin *const win = AsWin(mWindow.mObject);
    if (win != nullptr) {
        if (win->IsVisible() && SoundSystem() != nullptr) {
            SoundSystem()->PostEvent(1, kSoundSoftWindowClose, 0, 0, 0);
        }
        win->Hide();
    }
}

// cITSWinProcPopup slot 6, 0x7495da
void cTSWinProcPopup::Show()
{
    mStopwatch.Stop();
    OnBeforeShow();
    ifaces::cIGZWin *const win = AsWin(mWindow.mObject);
    if (win != nullptr) {
        if (!win->IsVisible() && SoundSystem() != nullptr) {
            SoundSystem()->PostEvent(1, kSoundSoftWindowOpen, 0, 0, 0);
        }
        win->SetVisible(1);
        win->SetFlag(kFlagBringToFront800, 1);
        win->BringToFront();
        win->SetFlag(kFlagBringToFront800, 0);
    }
}

// cITSWinProcPopup slot 7, 0x748ffe
bool cTSWinProcPopup::IsShown()
{
    ifaces::cIGZWin *const win = AsWin(mWindow.mObject);
    return win != nullptr && win->IsVisible();
}

// cITSWinProcPopup slot 8, 0x74955a
void cTSWinProcPopup::SetAnchorPosition(int32_t x, int32_t y, uint32_t width)
{
    mAnchorX = x;
    mAnchorY = y;
    mAnchorWidth = width;
    UpdateLayout();
}

// cITSWinProcPopup slot 9, thunk 0x7495d2 -> 0x142080
RZUnknownSlot *cTSWinProcPopup::SetParentWindow(cIGZUnknown *window)
{
    return mParentWindow.Assign(window);
}

// cITSWinProcPopup slot 10, 0x7495a7
void cTSWinProcPopup::SetAvoidRect(const int32_t *rect)
{
    mAvoidRect.left = rect[0];
    mAvoidRect.top = rect[1];
    mAvoidRect.right = rect[2];
    mAvoidRect.bottom = rect[3];
}

// cITSWinProcPopup slot 11, 0x7495b9
void cTSWinProcPopup::SetAvoidPlacement(bool enable, uint32_t alignFlags)
{
    mUseAvoidRect = enable;
    mAlignFlags = alignFlags;
    UpdateLayout();
}

// cITSWinProcPopup slot 15, 0x748ea8
void cTSWinProcPopup::UnionAvoidRect(const int32_t *rect)
{
    if (rect[0] < mAvoidRect.left) mAvoidRect.left = rect[0];
    if (rect[1] < mAvoidRect.top) mAvoidRect.top = rect[1];
    if (rect[2] > mAvoidRect.right) mAvoidRect.right = rect[2];
    if (rect[3] > mAvoidRect.bottom) mAvoidRect.bottom = rect[3];
}

// cITSWinProcPopup slot 16, 0x74965d
void cTSWinProcPopup::RequestShow(ifaces::cIGZWin *triggerWindow, uint32_t delayMs)
{
    if (!IsShown()) {
        if (triggerWindow != nullptr) {
            if (!mStopwatch.IsRunning() || mTriggerWindow.mObject != triggerWindow) {
                mStopwatch.Restart();
            }
            mTriggerWindow.Assign(triggerWindow);
            mShowDelayMs = delayMs;
        }
    } else {
        OnBeforeShow();
        ifaces::cIGZWin *const win = AsWin(mWindow.mObject);
        if (win != nullptr) {
            win->SetFlag(kFlagBringToFront800, 1);
            win->BringToFront();
            win->SetFlag(kFlagBringToFront800, 0);
        }
    }
}

// cITSWinProcPopup slot 17, 0x74957a
void cTSWinProcPopup::SetPointerHeightDelta(int32_t deltaHeight)
{
    ifaces::cIGZWin *const pointer = AsWin(mPointerWindow.mObject);
    if (pointer != nullptr) pointer->SetHeight(mInitialPointerHeight + deltaHeight);
}

// cITSWinProcPopup slot 19, 0x749596
void cTSWinProcPopup::SetPointerControl(uint32_t id, bool pointerAtBottom)
{
    mPointerControlId = id;
    mPointerAtBottom = pointerAtBottom;
}

// cITSWinProcPopup slot 20, 0x748eeb
void cTSWinProcPopup::SnapToAnchor(ifaces::cIGZWin *targetRoot)
{
    SnapWindowToAnchor(AsWin(mWindow.mObject), targetRoot, kAnchorControlId);
}

// ---- Adapters ----

using Adapters = cTSWinProcPopupAdapters;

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
bool __fastcall Adapters::OnTick(Self *self, void *, ifaces::cIGZWin *window)
{
    return self->Self::OnTick(window);
}
void __fastcall Adapters::UpdateLayout(Self *self) { self->Self::UpdateLayout(); }
int32_t __fastcall Adapters::GetPointerHeightDelta(Self *self) { return self->Self::GetPointerHeightDelta(); }

bool __fastcall Adapters::LoadWindow(cITSWinProcPopup *face) { return static_cast<Self *>(face)->Self::LoadWindow(); }
bool __fastcall Adapters::DestroyWindow(cITSWinProcPopup *face) { return static_cast<Self *>(face)->Self::DestroyWindow(); }
void __fastcall Adapters::Hide(cITSWinProcPopup *face) { static_cast<Self *>(face)->Self::Hide(); }
void __fastcall Adapters::Show(cITSWinProcPopup *face) { static_cast<Self *>(face)->Self::Show(); }
bool __fastcall Adapters::IsShown(cITSWinProcPopup *face) { return static_cast<Self *>(face)->Self::IsShown(); }
void __fastcall Adapters::SetAnchorPosition(cITSWinProcPopup *face, void *, int32_t x, int32_t y, uint32_t width)
{
    static_cast<Self *>(face)->Self::SetAnchorPosition(x, y, width);
}
void __fastcall Adapters::SetAvoidRect(cITSWinProcPopup *face, void *, const int32_t *rect)
{
    static_cast<Self *>(face)->Self::SetAvoidRect(rect);
}
void __fastcall Adapters::SetAvoidPlacement(cITSWinProcPopup *face, void *, bool enable, uint32_t alignFlags)
{
    static_cast<Self *>(face)->Self::SetAvoidPlacement(enable, alignFlags);
}
void __fastcall Adapters::UnionAvoidRect(cITSWinProcPopup *face, void *, const int32_t *rect)
{
    static_cast<Self *>(face)->Self::UnionAvoidRect(rect);
}
void __fastcall Adapters::RequestShow(cITSWinProcPopup *face, void *, ifaces::cIGZWin *triggerWindow, uint32_t delayMs)
{
    static_cast<Self *>(face)->Self::RequestShow(triggerWindow, delayMs);
}
void __fastcall Adapters::SetPointerHeightDelta(cITSWinProcPopup *face, void *, int32_t deltaHeight)
{
    static_cast<Self *>(face)->Self::SetPointerHeightDelta(deltaHeight);
}
void __fastcall Adapters::SetPointerControl(cITSWinProcPopup *face, void *, uint32_t id, bool pointerAtBottom)
{
    static_cast<Self *>(face)->Self::SetPointerControl(id, pointerAtBottom);
}
void __fastcall Adapters::SnapToAnchor(cITSWinProcPopup *face, void *, ifaces::cIGZWin *targetRoot)
{
    static_cast<Self *>(face)->Self::SnapToAnchor(targetRoot);
}
