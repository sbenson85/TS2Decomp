// nGZGraphic4::cCanvasW32's window procedure and its helpers (lane OQ, rendering campaign R2b step 4b):
// src/gz/cCanvasW32.h. Every Win32 call goes through the game's import table, as the original's do.
#include "gz/cCanvasW32.h"
#include "gz/cCanvasEvents.h"

#define NOMINMAX
#include <windows.h>

#include "app/AppServices2.h" // as2::ConvertStringFrom
#include "game/game.h"
#include "game/original.h"
#include "game/vtable.h"
#include "gz/MultiMon.h"
#include "gz/cCanvasW32Imports.h"
#include "ifaces/cIGZFrameWork.h"
#include "gz/cEventFaces.h" // the null and scalar events' vtables
#include "rz/RZAutoRef.h"
#include "rz/RZTextConvert.h"
#include "rz/RZTextTrail.h"
#include "rz/Singleton_20ddfb.h" // RZFramework

#include <intrin.h>

#include <cstdlib>

// The thread-safe statics helpers of our CRT, used on the game's guard (as src/gz/LoadUIScript.cpp).
extern "C" void __cdecl _Init_thread_header(int *target) noexcept;
extern "C" __declspec(thread) int _Init_thread_epoch; // our CRT's statics epoch, not the image's TLS block (docs/standalone-shape.md, "Owned statics")
extern "C" void __cdecl _Init_thread_footer(int *target) noexcept;

namespace nGZGraphic4 {

namespace {


constexpr int kUserData = -0x15;
constexpr uint32_t kWheelDeltaPerNotch = 120;

BOOL SystemParameters(UINT action, UINT param, void *data)
{
    return iat::SystemParametersInfo(action, param, data, 0);
}


// A framework service held for a scope (released through 0x1466e0's guarded release, also on unwinding).
class HeldService {
public:
    HeldService(uint32_t id, uint32_t iid)
    {
        mRef.mObject = nullptr;
        if (cIGZFrameWork *const framework = RZFramework())
            framework->GetSystemService(id, iid, &mRef.mObject);
    }
    ~HeldService() { mRef.ReleaseObject(); }
    HeldService(const HeldService &) = delete;
    HeldService &operator=(const HeldService &) = delete;
    void *Get() const { return mRef.mObject; }

private:
    RZAutoRef mRef;
};

} // namespace

// ==== the procedure ====

LRESULT __stdcall cCanvasW32::WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    // Init stores the behaviour face in the window's user data.
    auto *const behavior = reinterpret_cast<cICanvasW32Behavior *>(iat::GetWindowLong(window, kUserData));
    if (!behavior) return iat::DefWindowProc(window, message, wParam, lParam);
    cCanvasW32 *const self = static_cast<cCanvasW32 *>(behavior);
    // The hooks in order, up to the end as it was before the first (the original keeps it in a local).
    void **const end = self->mHooks.mLast;
    for (void **it = self->mHooks.mFirst; it != end; ++it) {
        // The original leaves the flag uninitialised (a hook that never writes it is read as the stack had it); ours
        // reads such a hook as "not handled".
        bool handled = false;
        const LRESULT result =
            static_cast<cICanvasMessageHook *>(*it)->FilterMessage(window, message, wParam, lParam, &handled);
        if (handled) return result;
    }
    return self->OnMessage(window, message, wParam, lParam);
}

LRESULT cCanvasW32::OnMessage(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    const int32_t x = int16_t(lParam), y = int16_t(uint32_t(lParam) >> 16);
    switch (message) {
    case WM_MOVE: {
        uint32_t code = 1;
        if (mInSizeMove) {
            code = 0x11;
            mMovedInDrag = true;
        }
        UpdateRect();
        if (IsMinimized()) return 0;
        SendSizeMove(code);
        return 0;
    }
    case WM_SIZE: {
        // The rectangle is taken first; minimizing sends an empty one, other kinds (shown / hidden by another window
        // being maximized) nothing.
        cCanvasRect client;
        cCanvasSizeMoveEvent event(*GetClientRect(&client), 2);
        switch (wParam) {
        case SIZE_RESTORED:
            if (mInSizeMove) {
                event.mCode = 0x12;
                mSizedInDrag = true;
            }
            break;
        case SIZE_MINIMIZED:
            event.mRect = cCanvasRect{0, 0, 0, 0};
            event.mCode = 0xa;
            break;
        case SIZE_MAXIMIZED: event.mCode = 6; break;
        default: return 0;
        }
        CheckScreenSaver();
        UpdateRect();
        NotifyListeners(kSizeMoveEvent, 0, &event);
        return 0;
    }
    case WM_ACTIVATE: {
        const uint16_t state = LOWORD(wParam);
        CheckScreenSaver();
        HeldService service(kServiceId, kIidBehavior);
        static_cast<cICanvasW32Behavior *>(service.Get())->SetTopmost(state != 0);
        SendCanvasEvent(state == 0 ? 2 : 1);
        if (state == WA_ACTIVE && HIWORD(wParam) != 0) SendCanvasEvent(9);
        return 0;
    }
    case WM_PAINT: {
        if (!IsActiveWindow() && (mPowerFlags & 4)) iat::Sleep(15);
        PAINTSTRUCT paint;
        const HDC dc = iat::BeginPaint(window, &paint);
        if (RZFramework()->IsTickEnabled() && mPaintPending) {
            if (mPaintLock != 0) {
                RECT client;
                iat::GetClientRect(window, &client);
                iat::FillRect(dc, &client, mBrush);
            } else {
                mPaintPending = false;
                if (!mFullscreen && !(mPowerFlags & 0x20)) {
                    if (const HMONITOR monitor = GetMonitor()) {
                        // The other monitors get the background (multimon.h's EnumDisplayMonitors stub).
                        OtherMonitorsFill fill = {monitor, mBrush};
                        nMultiMon::EnumDisplayMonitorsStub(dc, nullptr, &FillOtherMonitors,
                                                           reinterpret_cast<LPARAM>(&fill));
                    }
                }
                SendCanvasEvent(3);
            }
        }
        iat::EndPaint(window, &paint);
        return 0;
    }
    case WM_CLOSE: {
        rzface::cNullEvent event;
        if (!AskListeners(kCloseQuery, 0, &event)) {
            iat::ShowWindow(window, SW_HIDE);
            RZFramework()->Quit(0);
        }
        return 0;
    }
    case WM_ERASEBKGND:
        if (!RZFramework()->IsTickEnabled() && !mFullscreen) {
            RECT client;
            iat::GetClientRect(window, &client);
            iat::FillRect(HDC(wParam), &client, HBRUSH(mBrush));
        }
        return 1;
    case WM_SETTINGCHANGE:
        // A setting Init saved changed (the wParam is the setter's action): read again (Shutdown puts it back).
        if (wParam == 0x5d) mHasMouseTrails = SystemParameters(0x5e, 0, &mSavedMouseTrails) != 0;
        else if (wParam == 0x101b) mHasCursorShadow = SystemParameters(0x101a, 0, &mSavedCursorShadow) != 0;
        else if (wParam == 0x101d) mHasMouseSonar = SystemParameters(0x101c, 0, &mSavedMouseSonar) != 0;
        return 0;
    case WM_ACTIVATEAPP: {
        CheckScreenSaver();
        HeldService service(kServiceId, kIidBehavior);
        static_cast<cICanvasW32Behavior *>(service.Get())->SetTopmost(wParam != 0);
        SendCanvasEvent(wParam != 0 ? 5 : 6);
        return 0;
    }
    case WM_GETMINMAXINFO: {
        // The smallest window: the minimum client size with the frame the styles add (the client rectangle's own
        // size cancels out: the frame is measured around it).
        RECT frame = {mRect.mLeft, mRect.mTop, mRect.mRight, mRect.mBottom};
        iat::AdjustWindowRectEx(&frame, mWindowStyle, FALSE,
                                                                                     mWindowExStyle);
        auto *const info = reinterpret_cast<MINMAXINFO *>(lParam);
        info->ptMinTrackSize.x = LONG(uint32_t(mMinSize.mWidth) - uint32_t(mRect.mRight) - uint32_t(frame.left) +
                                      uint32_t(mRect.mLeft) + uint32_t(frame.right));
        info->ptMinTrackSize.y = LONG(uint32_t(mRect.mTop) - uint32_t(mRect.mBottom) + uint32_t(mMinSize.mHeight) -
                                      uint32_t(frame.top) + uint32_t(frame.bottom));
        return 0;
    }
    case WM_INPUTLANGCHANGE: {
        // The new layout's code page (0: UTF-16), then the default procedure.
        char text[0x80];
        iat::GetLocaleInfo(LCID(LOWORD(lParam)), 0x1004, text, 0x80);
        mCodePage = uint32_t(atoi(text));
        if (mCodePage == 0) mCodePage = 0x10;
        break;
    }
    case WM_DISPLAYCHANGE: SendCanvasEvent(8); return 0;
    case WM_KEYDOWN:
        // ORIGINAL-BUG: the key flags are lParam >> 16, so KeyModifiers' 0x40000000 test (the previous key state, bit 30
        // of lParam) never sees it.
        if (!mInputOff) SendKeyEvent(5, int32_t(wParam), x, KeyModifiers(uint32_t(lParam) >> 16));
        return 0;
    case WM_KEYUP:
    case WM_SYSKEYUP: OnKey(6, wParam, x, uint32_t(lParam) >> 16); return 0;
    case WM_SYSKEYDOWN: OnKey(5, wParam, x, uint32_t(lParam) >> 16); return 0;
    case WM_CHAR: OnChar(window, wParam, x); return 0;
    case WM_TIMER:
        // The screen saver kept from starting within a minute, unless the power flags let the display sleep.
        if (!(mPowerFlags & 2)) {
            int32_t timeout = 0;
            SystemParameters(SPI_GETSCREENSAVETIMEOUT, 0, &timeout);
            if (timeout < 60) timeout = 60;
            SystemParameters(SPI_SETSCREENSAVETIMEOUT, UINT(timeout), nullptr);
        }
        CheckScreenSaver();
        SendCanvasEvent(7);
        return 0;
    case WM_MOUSEMOVE:
        if (!mInputOff) {
            TrackMouseLeave(window);
            const uint32_t modifiers = MouseModifiers(wParam);
            SendMouseEvent(0xd, x, y, modifiers, false, 0, 0.0f);
        }
        return 0;
    case WM_LBUTTONDOWN: OnButtonDown(7, window, 0, x, y, wParam); return 0;
    case WM_LBUTTONDBLCLK: OnButtonDown(7, window, 1, x, y, wParam); return 0;
    case WM_RBUTTONDOWN: OnButtonDown(8, window, 0, x, y, wParam); return 0;
    case WM_RBUTTONDBLCLK: OnButtonDown(8, window, 1, x, y, wParam); return 0;
    case WM_MBUTTONDOWN: OnButtonDown(9, window, 0, x, y, wParam); return 0;
    case WM_MBUTTONDBLCLK: OnButtonDown(9, window, 1, x, y, wParam); return 0;
    case WM_LBUTTONUP: OnButtonUp(0xa, wParam, lParam); return 0;
    case WM_RBUTTONUP: OnButtonUp(0xb, wParam, lParam); return 0;
    case WM_MBUTTONUP: OnButtonUp(0xc, wParam, lParam); return 0;
    case WM_MOUSEWHEEL:
        if (!mInputOff) {
            TrackMouseLeave(window);
            POINT point = {x, y};
            iat::ScreenToClient(window, &point);
            uint32_t lines = 1;
            SystemParameters(SPI_GETWHEELSCROLLLINES, 0, &lines);
            const int32_t delta = int16_t(HIWORD(wParam));
            const float amount = float(delta) * float(lines) / float(kWheelDeltaPerNotch);
            const uint32_t modifiers = MouseModifiers(LOWORD(wParam));
            SendMouseEvent(0xe, point.x, point.y, modifiers, false, delta, amount);
        }
        return 0;
    case WM_SIZING:
        // Power flag 1 keeps the window's shape: the edge across from the one dragged follows it.
        if (mPowerFlags & 1) {
            RECT before;
            iat::GetWindowRect(window, &before);
            auto *const rect = reinterpret_cast<RECT *>(lParam);
            const uint32_t left = uint32_t(rect->left) - uint32_t(before.left);
            const uint32_t top = uint32_t(rect->top) - uint32_t(before.top);
            const uint32_t right = uint32_t(rect->right) - uint32_t(before.right);
            const uint32_t bottom = uint32_t(rect->bottom) - uint32_t(before.bottom);
            switch (wParam) {
            case WMSZ_LEFT: rect->top = LONG(uint32_t(before.top) + left); break;
            case WMSZ_RIGHT: rect->bottom = LONG(uint32_t(before.bottom) + right); break;
            case WMSZ_TOP:
            case WMSZ_TOPLEFT: rect->left = LONG(uint32_t(before.left) + top); break;
            case WMSZ_TOPRIGHT: rect->right = LONG(uint32_t(before.right) - top); break;
            case WMSZ_BOTTOM:
            case WMSZ_BOTTOMRIGHT: rect->right = LONG(uint32_t(before.right) + bottom); break;
            case WMSZ_BOTTOMLEFT: rect->left = LONG(uint32_t(before.left) - bottom); break;
            default: break;
            }
        }
        return 1;
    case WM_CAPTURECHANGED: ExitSizeMove(window); return 0;
    case WM_ENTERSIZEMOVE:
        // The original inlines CheckScreenSaver here (the ticks stop: the drag flag is set).
        mInSizeMove = true;
        CheckScreenSaver();
        return 0;
    case WM_EXITSIZEMOVE: ExitSizeMove(window); return 0;
    case WM_MOUSELEAVE:
        if (!mInputOff) {
            // The settings TrackMouseLeave cleared put back.
            mLeaveTracked = false;
            if (mHasCursorShadow) SystemParameters(0x101b, 0, ULongToPtr(mSavedCursorShadow));
            if (mHasMouseTrails) SystemParameters(0x5d, mSavedMouseTrails, nullptr);
            if (mHasMouseSonar) SystemParameters(0x101d, 0, ULongToPtr(mSavedMouseSonar));
            SendMouseEvent(0x14, 0, 0, 0, false, 0, 0.0f);
        }
        return 0;
    case 0x702: {
        rzface::cScalarEvent<unsigned long> event(wParam);
        NotifyListeners(kUserMessageEvent, 0, &event);
        return 0;
    }
    default: break;
    }
    return iat::DefWindowProc(window, message, wParam, lParam);
}

// ==== the helpers ====

void cCanvasW32::UpdateRect()
{
    if (mFullscreen || IsMaximized() || IsMinimized()) return;
    cCanvasRect client;
    mRect = *GetClientRect(&client);
}

void cCanvasW32::SendSizeMove(uint32_t code)
{
    cCanvasRect client;
    cCanvasSizeMoveEvent event(*GetClientRect(&client), code);
    NotifyListeners(kSizeMoveEvent, 0, &event);
}

void cCanvasW32::SendCanvasEvent(uint32_t code)
{
    cCanvasEvent event(code);
    NotifyListeners(kCanvasEvent, 0, &event);
}

void cCanvasW32::SendMouseEvent(uint32_t kind, int32_t x, int32_t y, uint32_t modifiers, bool doubleClick,
                                int32_t wheelDelta, float wheelLines)
{
    cMouseEvent event(kind, x, y, modifiers, doubleClick, wheelDelta, wheelLines);
    NotifyListeners(kMouseEvent, 0, &event);
}

void cCanvasW32::SendKeyEvent(uint32_t kind, int32_t key, int32_t repeat, uint32_t modifiers)
{
    cKeyEvent event(kind, key, repeat, modifiers);
    NotifyListeners(kKeyEvent, 0, &event);
}

uint32_t cCanvasW32::MouseModifiers(uint32_t buttons)
{
    uint32_t modifiers = (buttons & MK_SHIFT) ? 1 : 0;
    if (buttons & MK_CONTROL) modifiers |= 2;
    if (iat::GetAsyncKeyState(VK_MENU) < 0) modifiers |= 4;
    if (buttons & MK_LBUTTON) modifiers |= 0x10;
    if (buttons & MK_RBUTTON) modifiers |= 0x20;
    if (buttons & MK_MBUTTON) modifiers |= 0x40;
    return modifiers;
}

uint32_t __cdecl cCanvasW32::KeyModifiers(uint32_t keyFlags)
{
    uint32_t modifiers = iat::GetAsyncKeyState(VK_SHIFT) < 0 ? 1 : 0;
    if (iat::GetAsyncKeyState(VK_CONTROL) < 0) modifiers |= 2;
    if (iat::GetAsyncKeyState(VK_MENU) < 0) modifiers |= 4;
    if (iat::GetAsyncKeyState(VK_LBUTTON) < 0) modifiers |= 0x10;
    if (iat::GetAsyncKeyState(VK_RBUTTON) < 0) modifiers |= 0x20;
    if (iat::GetAsyncKeyState(VK_MBUTTON) < 0) modifiers |= 0x40;
    if (keyFlags & 0x40000000) modifiers |= 0x40000000;
    return modifiers;
}

// A character: as it is when the layout's code page is the string encoding (UTF-8); otherwise its bytes collected
// until the lead byte's length is in, then converted and sent one byte at a time.
void cCanvasW32::OnChar(HWND, uint32_t character, int32_t repeat)
{
    if (mInputOff) return;
    if (RZText::DefaultEncoding() == int32_t(mCodePage)) {
        SendKeyEvent(4, int8_t(character), repeat, 0);
        return;
    }
    mStringA.mString.push_back(char(character));
    if (mPendingCharBytes == 0) {
        // The bytes after this lead byte in the code page (0x1b06a6).
        mPendingCharBytes = int32_t(RZText::TrailCount(character, int32_t(mCodePage))) + 1;
    }
    if (mStringA.Strlen() < mPendingCharBytes) return;
    as2::ConvertStringFrom(mStringA.AsInterface(), int32_t(mCodePage), mStringB.AsInterface());
    const int32_t count = int32_t(mStringB.Strlen());
    for (int32_t i = 0; i < count; ++i) SendKeyEvent(4, int8_t(mStringB.mString[size_t(i)]), repeat, 0);
    mStringA.mString.clear();
    mPendingCharBytes = 0;
    mStringB.mString.clear();
}

// The end of a size / move drag: the code says whether it moved (bit 0) or sized (bit 1), the flags cleared, the
// rectangle kept, the ticks back on, the listeners told.
void cCanvasW32::ExitSizeMove(HWND)
{
    if (!mInSizeMove) return;
    uint32_t code = (mMovedInDrag ? 1 : 0) + 0x20;
    mMovedInDrag = false;
    if (mSizedInDrag) code |= 2;
    mInSizeMove = false;
    mSizedInDrag = false;
    UpdateRect();
    CheckScreenSaver();
    SendSizeMove(code);
}

void cCanvasW32::OnKey(uint32_t kind, uint32_t key, int32_t repeat, uint32_t keyFlags)
{
    if (mInputOff) return;
    SendKeyEvent(kind, int32_t(key), repeat, KeyModifiers(keyFlags));
}

void cCanvasW32::OnButtonDown(uint32_t kind, HWND window, uint32_t doubleClick, int32_t x, int32_t y, uint32_t buttons)
{
    if (mInputOff) return;
    TrackMouseLeave(window);
    iat::SetCapture(window);
    const uint32_t modifiers = MouseModifiers(buttons);
    SendMouseEvent(kind, x, y, modifiers, doubleClick == 1, 0, 0.0f);
}

void cCanvasW32::OnButtonUp(uint32_t kind, uint32_t buttons, int32_t lParam)
{
    if (mInputOff) return;
    iat::ReleaseCapture();
    const uint32_t modifiers = MouseModifiers(buttons);
    SendMouseEvent(kind, int16_t(lParam), int16_t(uint32_t(lParam) >> 16), modifiers, false, 0, 0.0f);
}

// The window asks to hear when the mouse leaves it (once until it has), and the settings Init saved are switched off
// meanwhile (WM_MOUSELEAVE puts them back). Without TrackMouseEvent nothing happens.
void cCanvasW32::TrackMouseLeave(HWND window)
{
    if (mLeaveTracked) return;
    // The original's function-local static (`static auto track = GetProcAddress(...)`), spelled out because the cell
    // and its guard are the game's storage (cCanvasW32.h); the thread's epoch is our CRT's, as for every
    // function-local static of the image we build.
    cCanvasTrackMouseEventFn &cell = ts2_rva_10c96f4;
    int &guard = ts2_rva_10c96f8;
    if (guard > _Init_thread_epoch) {
        _Init_thread_header(&guard);
        if (guard == -1) {
            const HMODULE user32 = iat::GetModuleHandle("user32.dll");
            cell = reinterpret_cast<cCanvasTrackMouseEventFn>(iat::GetProcAddress(user32, "TrackMouseEvent"));
            _Init_thread_footer(&guard);
        }
    }
    const cCanvasTrackMouseEventFn track = cell;
    if (!track) return;
    TRACKMOUSEEVENT request = {sizeof(TRACKMOUSEEVENT), TME_LEAVE, window, 0};
    mLeaveTracked = true;
    track(&request);
    if (mHasCursorShadow) SystemParameters(0x101b, 0, nullptr);
    if (mHasMouseTrails) SystemParameters(0x5d, 0, nullptr);
    if (mHasMouseSonar) SystemParameters(0x101d, 0, nullptr);
}

BOOL __stdcall cCanvasW32::FillOtherMonitors(HMONITOR monitor, HDC dc, RECT *rect, LPARAM param)
{
    const auto *const fill = reinterpret_cast<const OtherMonitorsFill *>(param);
    if (monitor != fill->skip) iat::FillRect(dc, rect, fill->brush);
    return TRUE;
}

BOOL __stdcall cCanvasW32::LoadClassIcon(HMODULE module, const char *, char *name, LPARAM param)
{
    reinterpret_cast<WNDCLASSEXA *>(param)->hIcon = iat::LoadIcon(module, name);
    return FALSE;
}

} // namespace nGZGraphic4
