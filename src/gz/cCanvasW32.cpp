// nGZGraphic4::cCanvasW32 (lane ON): src/gz/cCanvasW32.h.
#include "gz/cCanvasW32.h"
#include "gz/cBehaviorRegistry.h"
#include <iterator>
#include <optional>
#include "gz/cCanvasEvents.h"

#define NOMINMAX
#include <windows.h>

#include "game/game.h"
#include "game/original.h"
#include "game/vtable.h"
#include "gz/MultiMon.h"
#include "gz/cCanvasW32Imports.h"
#include "gz/cIGZString.h"
#include "ifaces/cIGZFrameWork.h"
#include "rz/RZTextConvert.h"
#include "rz/Singleton_20ddfb.h" // RZFramework

#include <cstddef>
#include <cstring>
#include <new>
#include <string>
#include "ifaces/cIGZFrameWorkW32.h"

namespace nGZGraphic4 {

// The layout the game's code and the tests rely on; the gaps after +0x1e, +0xa0, +0xc6 and +0xcc are natural padding.
static_assert(sizeof(cCanvasW32) == cCanvasW32::kSize, "cCanvasW32 size");
static_assert(offsetof(cCanvasW32, mStyleFlags) == 0x10 && offsetof(cCanvasW32, mFullscreen) == 0x18 &&
                  offsetof(cCanvasW32, mInputOff) == 0x19 && offsetof(cCanvasW32, mPaintPending) == 0x1e &&
                  offsetof(cCanvasW32, mStringA) == 0x20, "cCanvasW32 flags");
static_assert(offsetof(cCanvasW32, mRect) == 0x90 && offsetof(cCanvasW32, mAtom) == 0xa0 &&
                  offsetof(cCanvasW32, mHwnd) == 0xa4 && offsetof(cCanvasW32, mBrush) == 0xa8, "cCanvasW32 window");
static_assert(offsetof(cCanvasW32, mHasMouseSonar) == 0xc6 && offsetof(cCanvasW32, mServiceId) == 0xc8 &&
                  offsetof(cCanvasW32, mRunning) == 0xcc && offsetof(cCanvasW32, mHooks) == 0xd0, "cCanvasW32 tail");

namespace {


// Game code and data Init and Show use.
constexpr const char *kClassName = "{0xdb637c87}"; // the window class (the image's 0xd9cd04)
constexpr RECT kProbeRect = {50, 50, 100, 100}; // the rectangle the title bar is measured with (0xd9cd40)
constexpr uint32_t kFrameworkServiceId = 0x23ea70a1;

constexpr int kStyle = -0x10, kExStyle = -0x14, kUserData = -0x15;
const HWND kTopmost = HWND(-1), kNoTopmost = HWND(-2);

// The framework's service 0x23ea70a1 (the one that wants the window): fetched through QueryInterface into a local that
// is released after the call, as the original does (no check that it answered).
void CallWindowService(HWND window)
{
    cIGZUnknown *service = nullptr;
    RZFramework()->QueryInterface(kFrameworkServiceId, reinterpret_cast<void **>(&service));
    As<ifaces::cIGZFrameWorkW32>(service)->SetMainHWND(window);
    if (service) service->Release();
}

} // namespace

namespace {
std::optional<nGZEvent::cEventAttributeMap> gRegistry;
const nGZEvent::ClassEvent kClassEvents[] = {
    {0x1b637474, "CanvasEvent", 0x7b637514, 2},          {0x3b6decd1, "CanvasSizeMoveEvent", 0xfb6dec65, 2},
    {0xed016522, "CanvasCloseEvent", 0x7b256782, 1},     {0x1b637482, "MouseEvent", 0xfb637610, 2},
    {0x5b63748b, "KeyEvent", 0x1b6377b0, 2},             {0x278fdc1f, "PostedMsgEvent", 0x7b22dd0f, 2},
};
} // namespace

nGZEvent::cEventAttributeMap *cCanvasW32Traits::Registry()
{
    const nGZEvent::cEventAttribute defaults = nGZEvent::behavior_mt::DefaultAttribute();
    return RegistryFor(0, &defaults);
}

// 0x156a70.
nGZEvent::cEventAttributeMap *__cdecl cCanvasW32Traits::RegistryFor(uint32_t id, const nGZEvent::cEventAttribute *attribute)
{
    return nGZEvent::ClassRegistryFor(gRegistry, kClassEvents, std::size(kClassEvents), id, attribute);
}

void cCanvasW32Traits::ResetRegistryForTest() { gRegistry.reset(); }

// 0x155c70 (the creator) stores the three vtables and these values; the allocator's other bytes stay (+0x1f, +0xa2,
// +0xc7, +0xcd..+0xcf).
cCanvasW32::cCanvasW32()
    : mStyleFlags(0xb), mPowerFlags(10), mFullscreen(false), mInputOff(false), mInSizeMove(false), mSizedInDrag(false),
      mMovedInDrag(false), mLeaveTracked(false), mPaintPending(false), mPendingCharBytes(0), mPaintLock(0), mMinSize{0, 0},
      mRect{0, 0, 0, 0}, mAtom(0), mHwnd(nullptr), mBrush(nullptr), mWindowStyle(0xc80000), mWindowExStyle(0),
      mCodePage(0), mSavedCursorShadow(0), mSavedMouseTrails(0), mSavedMouseSonar(0), mHasCursorShadow(false),
      mHasMouseTrails(false), mHasMouseSonar(false), mServiceId(kServiceId), mRunning(false), mHooks{nullptr, nullptr, nullptr}
{
    mStringA.Construct();
    mStringB.Construct();
    mTitle.Construct();
}

// 0x154d40: the hooks (counted pointers) released and freed, then the three strings reset, last first.
cCanvasW32::~cCanvasW32()
{
    mHooks.Destroy();
    mTitle.Destruct();
    mStringB.Destruct();
    mStringA.Destruct();
}

cICanvasW32Behavior *__cdecl cCanvasW32::Create() { return static_cast<cICanvasW32Behavior *>(new cCanvasW32); }

// Null out: false. The five behaviour ids answer this face, counted; the service and message target faces counted; the
// behaviour type uncounted.
bool cCanvasW32::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    void *face = nullptr;
    switch (riid) {
    case kIidCanvas:
    case kIidBehavior:
    case 1:
    case kIidBehavior2: face = static_cast<cICanvasW32Behavior *>(this); break;
    case cIGZSystemService::kIID: face = static_cast<cIGZSystemService *>(this); break;
    case cIGZMessageTarget::kIid: face = static_cast<cIGZMessageTarget *>(this); break;
    case kIidBehaviorType: *out = static_cast<cICanvasW32Behavior *>(this); return true;
    default: return false;
    }
    *out = face;
    AddRef();
    return true;
}

uint32_t cCanvasW32::AddRef() { return Behavior::AddRef(); }
uint32_t cCanvasW32::Release() { return Behavior::Release(); }

// Only the connection manager's change keeps the active bit.
void cCanvasW32::OnEvent(uint32_t type, uint32_t, void *, cIGZUnknown *)
{
    if (type == kConnectionChangedEvent) SyncActive();
}

// ==== the window ====

// 0x155ab0: the window moved to mRect (with the frame the styles add), unless fullscreen, maximized or minimized.
void cCanvasW32::ApplyRect()
{
    if (mFullscreen || IsMaximized() || IsMinimized()) return;
    RECT rect = {mRect.mLeft, mRect.mTop, mRect.mRight, mRect.mBottom};
    iat::AdjustWindowRectEx(&rect, mWindowStyle, FALSE, mWindowExStyle);
    iat::MoveWindow(mHwnd, rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top, TRUE);
}

// 0x157780: the framework's tick flag follows whether the screen saver runs, the window is minimized or the flags
// say to keep running.
void cCanvasW32::CheckScreenSaver()
{
    bool run = !IsMinimized() || ((mPowerFlags >> 4) & 1);
    DWORD saver = 0;
    iat::SystemParametersInfo(SPI_GETSCREENSAVERRUNNING, 0, &saver, 0);
    run = saver == 0 && run && !mInSizeMove && !mInputOff;
    RZFramework()->ToggleTick(run);
}

// 0x157220: shows (or restyles) the window as the flags say; the event goes out unless nothing changed.
void cCanvasW32::Show(int32_t flags, bool restore)
{
    if (flags != -1) mStyleFlags = uint32_t(flags);
    const uint32_t f = mStyleFlags;
    uint32_t style = 0x80000;
    mWindowStyle = style;
    mWindowExStyle = 0;
    if (f & 2) style = 0xa0000;
    if (f & 4) style |= 0x10000;
    if (f & 1) {
        style |= 0x40000;
        mWindowExStyle = 0x300;
    }
    if (f & 8) style |= 0xc00000;
    mWindowStyle = style;

    const HWND hwnd = mHwnd;
    RECT rectA;
    iat::GetWindowRect(hwnd, &rectA);
    const bool captionless = !(f & 8);
    if (mFullscreen) return;

    iat::SetLastError(0);
    const uint32_t current = iat::GetWindowLong(hwnd, kStyle);
    const uint32_t currentEx = iat::GetWindowLong(hwnd, kExStyle);
    if ((current & 0x80cf0000) == style && (currentEx & 0x300) == mWindowExStyle) return;

    const uint32_t newStyle = (current & 0x7f30ffff) | style;
    const uint32_t newEx = (currentEx & 0xfffffcff) | mWindowExStyle;
    iat::SetLastError(0);
    iat::SetWindowLong(hwnd, kStyle, LONG(newStyle));
    iat::SetWindowLong(hwnd, kExStyle, LONG(newEx));
    iat::GetWindowRect(hwnd, &rectA);
    iat::ShowWindow(hwnd, captionless ? 3 : 1);
    // Function-local statics in the original; the game's storage here (cCanvasW32.h).
    bool &rectSaved = ts2_rva_10c96dc;
    RECT &savedRect = ts2_rva_10c96e0;
    if (captionless) {
        rectSaved = true;
        savedRect = rectA;
        iat::SetWindowPos(hwnd, kTopmost, 0, 0, 0, 0, 0x2b);
    } else {
        RECT rectB;
        iat::GetWindowRect(hwnd, &rectB);
        if (!restore) {
            iat::SetWindowPos(hwnd, kNoTopmost, 0, 0, 0, 0, 0x2b);
        } else if (rectSaved) {
            rectB = savedRect;
            iat::SetWindowPos(hwnd, kNoTopmost, savedRect.left, savedRect.top, savedRect.right - savedRect.left,
                              savedRect.bottom - savedRect.top, 0x28);
        } else {
            const int width = rectB.right - rectB.left;
            const int height = rectB.bottom - rectB.top;
            iat::SetWindowPos(hwnd, kNoTopmost, (rectA.right - rectA.left - width) / 2 + rectA.left,
                              (rectA.bottom - rectA.top - height) / 2 + rectA.top, width, height, 0x28);
        }
        rectSaved = false;
    }
    cCanvasEvent event(4);
    NotifyListeners(kCanvasEvent, 0, &event);
}

int32_t cCanvasW32::SetTopmost(bool topmost)
{
    const HWND after = IsCaptionless() && topmost ? kTopmost : kNoTopmost;
    return iat::SetWindowPos(mHwnd, after, 0, 0,
                                                                                           0, 0, 0x503);
}

// The title kept as given, then converted (to the window's encoding) for the window.
void cCanvasW32::SetTitle(const char *title)
{
    mTitle.mString.assign(title);
    cRZString converted;
    RZText::ConvertStringToString(*mTitle.AsInterface(), *converted.AsInterface(), -1);
    iat::SetWindowText(mHwnd, converted.mString.c_str());
}

void cCanvasW32::SetSize(int32_t width, int32_t height)
{
    mRect.mRight = mRect.mLeft + width;
    mRect.mBottom = mRect.mTop + height;
    ApplyRect();
}

// Stores the minimum, then grows the window to it if the client area is smaller.
void cCanvasW32::SetMinSize(int32_t width, int32_t height)
{
    mMinSize.mWidth = width;
    mMinSize.mHeight = height;
    cCanvasRect client;
    GetClientRect(&client);
    int32_t w = client.mRight - client.mLeft;
    if (w < width || client.mBottom - client.mTop < height) {
        int32_t h = client.mBottom - client.mTop;
        if (h < height) h = height;
        if (w < width) w = width;
        SetSize(w, h);
    }
}

// Centres the window (as wide and tall as it is, at most the monitor's) in the monitor, below the title bar offset the
// first call measures.
void cCanvasW32::PlaceOnMonitor(cICanvasMonitor *monitor)
{
    int32_t &titleHeight = ts2_rva_10c96f0; // a function-local static in the original (cCanvasW32.h)
    if (titleHeight == 0) {
        RECT probe = kProbeRect;
        iat::AdjustWindowRectEx(&probe, 0x80c00000, FALSE, 0);
        titleHeight = 0x32 - probe.top;
    }
    const int32_t windowHeight = mRect.mBottom - mRect.mTop;
    const int32_t windowWidth = mRect.mRight - mRect.mLeft;
    cCanvasRect area;
    monitor->GetWorkRect(&area);
    const int32_t top = titleHeight + area.mTop;
    const int32_t availableWidth = area.mRight - area.mLeft;
    const int32_t width = windowWidth <= availableWidth ? windowWidth : availableWidth;
    const int32_t availableHeight = area.mBottom - top;
    const int32_t height = windowHeight <= availableHeight ? windowHeight : availableHeight;
    mRect.mLeft = (availableWidth - width) / 2 + area.mLeft;
    mRect.mTop = (availableHeight - height) / 2 + top;
    mRect.mRight = width + mRect.mLeft;
    mRect.mBottom = height + mRect.mTop;
    ApplyRect();
}

uint32_t cCanvasW32::SetPowerFlags(uint32_t flags)
{
    mPowerFlags = flags;
    return iat::SetThreadExecutionState((flags & 2) ? 0x80000000 : 0x80000003);
}

HWND cCanvasW32::SetActive(bool active)
{
    return iat::SetActiveWindow(active ? mHwnd : nullptr);
}

void cCanvasW32::LockPaint()
{
    if (mPaintLock == 0 && mPaintPending)
        iat::ValidateRect(mHwnd, nullptr);
    ++mPaintLock;
}

void cCanvasW32::UnlockPaint()
{
    if (mPaintLock == 0) return;
    if (--mPaintLock != 0) return;
    mPaintPending = true;
    iat::InvalidateRect(mHwnd, nullptr, FALSE);
}

void cCanvasW32::Repaint()
{
    mPaintPending = true;
    if (mPaintLock != 0) return;
    iat::InvalidateRect(mHwnd, nullptr, FALSE);
    iat::UpdateWindow(mHwnd);
}

void cCanvasW32::FillBackground()
{
    const HDC dc = iat::GetDC(mHwnd);
    if (!dc) return;
    RECT client;
    iat::GetClientRect(mHwnd, &client);
    iat::FillRect(dc, &client, HBRUSH(mBrush));
    iat::ReleaseDC(mHwnd, dc);
}

uint32_t cCanvasW32::GetStyleFlags() { return mStyleFlags; }

// A copy of the title handed to the caller's string.
void cCanvasW32::GetTitle(cIGZString *out)
{
    cRZString copy(mTitle, 0, std::string::npos);
    out->Copy(*copy.AsInterface());
}

// The client area in screen coordinates.
cCanvasRect *cCanvasW32::GetClientRect(cCanvasRect *out)
{
    RECT client;
    iat::GetClientRect(mHwnd, &client);
    POINT topLeft = {client.left, client.top};
    iat::ClientToScreen(mHwnd, &topLeft);
    POINT bottomRight = {client.right, client.bottom};
    iat::ClientToScreen(mHwnd, &bottomRight);
    out->mLeft = topLeft.x;
    out->mRight = bottomRight.x;
    out->mTop = topLeft.y;
    out->mBottom = bottomRight.y;
    return out;
}

cCanvasSize *cCanvasW32::GetMinSize(cCanvasSize *out)
{
    *out = mMinSize;
    return out;
}

uint32_t cCanvasW32::GetPowerFlags() { return mPowerFlags; }

bool cCanvasW32::IsActiveWindow()
{
    return iat::GetActiveWindow() == mHwnd;
}

bool cCanvasW32::IsMinimized()
{
    const HWND root = iat::GetAncestor(mHwnd, 3);
    return iat::IsIconic(root) != 0;
}

bool cCanvasW32::IsMaximized()
{
    const HWND root = iat::GetAncestor(mHwnd, 3);
    return iat::IsZoomed(root) != 0;
}

bool cCanvasW32::IsCaptionless()
{
    return (iat::GetWindowLong(mHwnd, kStyle) & 0xc00000) == 0;
}

bool cCanvasW32::IsPaintUnlocked() { return mPaintLock == 0; }

// On: borderless over the desktop, topmost. Off: the styles Show gives back.
void cCanvasW32::SetFullscreen(bool fullscreen)
{
    if (fullscreen) {
        if (mFullscreen) return;
        mFullscreen = true;
        iat::SetLastError(0);
        const HWND hwnd = mHwnd;
        const uint32_t style = iat::GetWindowLong(hwnd, kStyle);
        const uint32_t exStyle = iat::GetWindowLong(hwnd, kExStyle);
        iat::SetWindowLong(hwnd, kStyle, LONG((style & 0xff30ffff) | 0x80000000));
        iat::SetWindowLong(hwnd, kExStyle, LONG((exStyle & 0xfffffcff) | 8));
        RECT desktop;
        iat::GetWindowRect(iat::GetDesktopWindow(), &desktop);
        iat::SetWindowPos(hwnd, kTopmost, desktop.left, desktop.top, 0, 0, 0x31);
        iat::ShowWindow(hwnd, 1);
    } else if (mFullscreen) {
        mFullscreen = false;
        iat::SetLastError(0);
        Show(-1, false);
        ApplyRect();
    }
}

void cCanvasW32::SetInputOff(bool off)
{
    mInputOff = off;
    CheckScreenSaver();
}

bool cCanvasW32::IsFullscreen() { return mFullscreen; }
HWND cCanvasW32::GetHwnd() { return mHwnd; }
uint16_t cCanvasW32::GetWindowClass() { return mAtom; }

HMONITOR cCanvasW32::GetMonitor() { return nMultiMon::MonitorFromWindowStub(mHwnd, 0); }

// Adds the hook (counted) unless it is there; removes it (the later ones shifted down, the last one released) when it
// is there; false for adding a present one or removing an absent one.
bool cCanvasW32::SetMessageHook(cICanvasMessageHook *hook, bool add)
{
    void **it = mHooks.mFirst;
    for (; it != mHooks.mLast; ++it)
        if (*it == hook) break;
    if (it == mHooks.mLast) {
        if (!add) return false;
        if (hook) hook->AddRef();
        if (mHooks.mLast != mHooks.mEnd) {
            *mHooks.mLast = hook;
            if (hook) hook->AddRef();
            ++mHooks.mLast;
        } else {
            void *value = hook;
            mHooks.EmplaceReallocate(mHooks.mLast, &value);
        }
        if (hook) hook->Release();
        return true;
    }
    if (add) return false;
    void **const end = mHooks.mLast;
    for (; it + 1 != end; ++it) {
        auto *const next = static_cast<cIGZUnknown *>(it[1]);
        auto *const old = static_cast<cIGZUnknown *>(*it);
        if (next != old) {
            if (next) next->AddRef();
            *it = next;
            if (old) old->Release();
        }
    }
    if (auto *const last = static_cast<cIGZUnknown *>(mHooks.mLast[-1])) last->Release();
    --mHooks.mLast;
    return true;
}

// ==== the service faces ====

uint32_t cCanvasW32::GetServiceID() { return mServiceId; }
void cCanvasW32::SetServiceID(uint32_t id) { mServiceId = id; }
int32_t cCanvasW32::GetServicePriority() { return kPriority; }
bool cCanvasW32::IsServiceRunning() { return mRunning; }
void cCanvasW32::SetServiceRunning(bool running) { mRunning = running; }
bool cCanvasW32::OnIdle(uint32_t) { return true; }
int32_t cCanvasW32::GetServiceTickPriority() { return kPriority; }
bool cCanvasW32::DoMessage(cGZMessage *) { return true; }

// Bit 3 of the power flags: a repaint each tick.
bool cCanvasW32::OnTick(uint32_t)
{
    if (mPowerFlags & 8) {
        mPaintPending = true;
        if (mPaintLock == 0)
            iat::InvalidateRect(mHwnd, nullptr, FALSE);
    }
    return true;
}

// The code page of the keyboard layout, the background brush, the window class (our window procedure and icon
// callback) and the window, the framework's window service told, the timer, the tick, the power flags,
// and the three system settings saved.
bool cCanvasW32::Init()
{
    char text[0x80];
    const HKL layout = iat::GetKeyboardLayout(0);
    iat::GetLocaleInfo(LCID(WORD(uintptr_t(layout))), 0x1004, text, 0x80);
    mCodePage = uint32_t(atoi(text));
    if (mCodePage == 0) mCodePage = 0x10;
    mBrush = iat::CreateSolidBrush(0xa85e02);

    WNDCLASSEXA wc;
    wc.cbSize = 0x30;
    wc.style = 8;
    wc.lpfnWndProc = &WindowProc;
    wc.cbClsExtra = 0;
    wc.cbWndExtra = 0;
    wc.hInstance = iat::GetModuleHandle(nullptr);
    wc.hIcon = nullptr;
    wc.hCursor = nullptr;
    wc.hbrBackground = nullptr;
    wc.lpszMenuName = nullptr;
    wc.lpszClassName = kClassName;
    wc.hIconSm = nullptr;
    // The first icon resource (RT_ICON) becomes the class's icon.
    iat::EnumResourceNames(iat::GetModuleHandle(nullptr), MAKEINTRESOURCEA(0xe), &LoadClassIcon,
                           reinterpret_cast<LONG_PTR>(&wc));
    mAtom = iat::RegisterClassEx(&wc);
    const HMODULE module = iat::GetModuleHandle(nullptr);
    mHwnd = iat::CreateWindowEx(0, MAKEINTATOM(mAtom), nullptr, 0x90000000, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT,
                                CW_USEDEFAULT, nullptr, nullptr, module, nullptr);
    const HWND hwnd = mHwnd;
    // WindowProc finds the window through its user data: the behaviour face.
    iat::SetWindowLong(hwnd, kUserData, reinterpret_cast<LONG>(static_cast<cICanvasW32Behavior *>(this)));
    iat::ShowWindow(hwnd, 1);
    iat::UpdateWindow(hwnd);
    cCanvasRect client;
    GetClientRect(&client);
    mRect = client;
    cIGZUnknown *windowService = nullptr;
    RZFramework()->QueryInterface(kFrameworkServiceId, reinterpret_cast<void **>(&windowService));
    As<ifaces::cIGZFrameWorkW32>(windowService)->SetMainHWND(mHwnd);
    iat::SetTimer(hwnd, 0, 2000, nullptr);
    RZFramework()->AddToTick(static_cast<cIGZSystemService *>(this));
    SetPowerFlags(10);
    mHasCursorShadow = iat::SystemParametersInfo(0x101a, 0, &mSavedCursorShadow, 0) != 0;
    mHasMouseTrails = iat::SystemParametersInfo(0x5e, 0, &mSavedMouseTrails, 0) != 0;
    mHasMouseSonar = iat::SystemParametersInfo(0x101c, 0, &mSavedMouseSonar, 0) != 0;
    if (windowService) windowService->Release();
    return true;
}

// The window told it is going (the canvas event, code 0), the hooks let go, the timer and the window gone (the
// framework's window service told), the class and the brush deleted, the system settings put back.
bool cCanvasW32::Shutdown()
{
    if (mHwnd) {
        cCanvasEvent event(0);
        NotifyListeners(kCanvasEvent, 0, &event);
    }
    for (void **it = mHooks.mFirst; it != mHooks.mLast; ++it)
        if (auto *const hook = static_cast<cIGZUnknown *>(*it)) hook->Release();
    mHooks.mLast = mHooks.mFirst;
    if (mHwnd) {
        iat::KillTimer(mHwnd, 0);
        iat::DestroyWindow(mHwnd);
        mHwnd = nullptr;
        CallWindowService(nullptr);
    }
    if (mAtom) {
        iat::UnregisterClass(MAKEINTATOM(mAtom), iat::GetModuleHandle(nullptr));
        mAtom = 0;
    }
    if (mBrush) {
        iat::DeleteObject(mBrush);
        mBrush = nullptr;
    }
    if (mHasCursorShadow) iat::SystemParametersInfo(0x101b, 0, reinterpret_cast<PVOID>(uintptr_t(mSavedCursorShadow)), 0);
    if (mHasMouseTrails) iat::SystemParametersInfo(0x5d, mSavedMouseTrails, nullptr, 0);
    if (mHasMouseSonar) iat::SystemParametersInfo(0x101d, 0, reinterpret_cast<PVOID>(uintptr_t(mSavedMouseSonar)), 0);
    return true;
}

} // namespace nGZGraphic4
