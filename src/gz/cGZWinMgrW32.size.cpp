// cGZWinMgrW32 (lane KQ): the window manager in the standalone shape (src/gz/cGZWinMgrW32.h). Built for size in the game.
#include "rz/RZMessageServer.h"
#include "gz/cGZWinMgrW32.h"

#include "game/import_slots.h"
#include "rz/cRZMessage2Standard.h"
#include "gz/cGZAny.h"          // gz::AnyUint32
#include "gz/cGZCanvas.h"       // cIGZCanvas, cIGZCanvasMessaging, cIGZCanvasMessage, cIGZMouseMessage, cIGZKeyMessage
#include "gz/cGZClipboardManagerClipboard.h" // GetMessageServer
#include "gz/cGZDrawContextRenderToHardware.h" // the UI scale's globals
#include "gz/cGZGraphicSystem.h" // nGZGraphic4::cIGZGraphicSystem
#include "gz/cGZMessageServer.h" // cIGZMessageServer
#include "gz/cGZMessageServer2.h" // cIGZMessageServer2
#include "gz/cIGZCOM.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZPropertySet.h" // GZServiceString
#include "gz/cGZWin.h"
#include "gz/cIGZWin.h"
#include "ui/cGZWinMsgBox.h"
#include "ifaces/cIGZFrameWork.h"
#include "ifaces/cIGZFrameWorkW32.h"
#include "ifaces/cIGZPropertySetString.h"
#include "ifaces/cIGZWinMessageFilter.h"
#include "rz/RZMemory.h"
#include "rz/Singleton_20ddfb.h" // RZFramework, ScopedRef
#include "rz/StaticGetters.h"    // GZCOM
#include "rz/cRZVariant.h"
#include "gz/cRZCursor.h" // cIGZCursorManager, cRZCursorAdapters::ConstructManager

#include <bit>
#include <new>

namespace {

using nGZGraphic4::cGZCanvasRect;
using nGZGraphic4::cGZMousePosition;
using nGZGraphic4::cIGZCanvas;
using nGZGraphic4::cIGZCanvasMessage;
using nGZGraphic4::cIGZCanvasMessaging;
using nGZGraphic4::cIGZKeyMessage;
using nGZGraphic4::cIGZMouseMessage;

// Readable accessors for the UI-scale thresholds the game keeps as globals (declared in cGZDrawContextRenderToHardware.h).
inline float &MinScaledHeight() { return ts2_rva_105f808; }
inline float &DesignHeight() { return ts2_rva_10ecc88; }
inline float &Factor2Height() { return ts2_rva_105f80c; }
inline float &Factor3Height() { return ts2_rva_105f810; }

cIGZWin *Win(const void *window) { return static_cast<cIGZWin *>(const_cast<void *>(window)); }
ifaces::cIGZWin *WinIface(const void *window) { return reinterpret_cast<ifaces::cIGZWin *>(const_cast<void *>(window)); }
cIGZUnknown *AsUnknown(const void *window) { return reinterpret_cast<cIGZUnknown *>(const_cast<void *>(window)); }
cGZMessage *AsMessage(const void *message) { return reinterpret_cast<cGZMessage *>(const_cast<void *>(message)); }

// The window message ids the manager sends.
enum : uint32_t {
    kMsgFocusLost = 0x10,     // (new focus)
    kMsgFocusGained = 0x11,   // (old focus)
    kMsgCaptureChanged = 0x12, // (old capture, new capture)
    kMsgMouseEnter = 0x13,    // (previous mouse-over)
    kMsgMouseLeave = 0x14,    // (next mouse-over)
    kMsgKey = 0x1a,           // (target, event type, event)
    kMsgKeyUnhandled = 0x1b,
    kMsgTimer = 0x1c,         // (stopwatch time)
};

// The notifier's (0x9c5ab4) messages around a modal run, and the message box request.
enum : uint32_t { kNoteModalBegin = 0x62ba7b42, kNoteModalEnd = 0x62ba7b43, kMsgBoxRequest = 0x62ba7b44 };
constexpr uint32_t kMsgBoxIid = 0x57c, kMsgBoxClass = 0x593;
constexpr uint32_t kCursorManagerClass = 0x4352fef3, kCursorManagerIid = 0xa34c498a;
constexpr uint32_t kModalFlag = 0x1000;     // cIGZWin flag set while the window runs modal
constexpr uint32_t kFocusableFlag = 0x8000; // cIGZWin flag: may take the focus
constexpr uint32_t kNoModalResult = 0x80000000, kQuitModalResult = 0x80000001;

// Services: graphics (0x7ae7f4) and settings (0x1cbaf3).
constexpr uint32_t kGraphicsId = 0xc416025c, kGraphicsIid = nGZGraphic4::cIGZGraphicSystem::kIid;
constexpr uint32_t kFrameWorkW32Iid = 0x23ea70a1; // the framework's Win32 face (GetMainHWND)
constexpr uint32_t kSettingsId = 0x0ac1887e, kSettingsIid = 0x4bb0d269;
constexpr uint32_t kInputSourceIid = cIGZCanvasMessaging::kIid;
constexpr uint32_t kCanvasTargetId = 0x1a10630a, kMouseTargetId = 0xfa0c6390, kKeyTargetId = 0x7a104750;
// The canvas messages the targets accept.
constexpr uint32_t kCanvasMessageIid = cIGZCanvasMessage::kIid, kKeyMessageIid = cIGZKeyMessage::kIid,
                   kMouseMessageIid = cIGZMouseMessage::kIid;
constexpr uint32_t kCanvasChanged = 0x4348b111; // posted to every window when the canvas changes

constexpr uint32_t kMinFactor = 1, kMaxFactor = 3;

// The game's import slots (game/import_slots.h).
constexpr IatSlot kIatShowCursor = &ts2_rva_d9a4b0;
constexpr IatSlot kIatSetCursorPos = &ts2_rva_d9a4b4;
constexpr IatSlot kIatClientToScreen = &ts2_rva_d9a5e0;
constexpr IatSlot kIatSleep = &ts2_rva_d9a144;
constexpr IatSlot kIatPeekMessageA = &ts2_rva_d9a578;
constexpr IatSlot kIatPostMessageA = &ts2_rva_d9a570;
constexpr IatSlot kIatTranslateMessage = &ts2_rva_d9a580;
constexpr IatSlot kIatDispatchMessageA = &ts2_rva_d9a57c;
struct Point {
    int32_t x, y;
};
struct Msg { // MSG
    void *hwnd;
    uint32_t message;
    uint32_t wParam;
    uint32_t lParam;
    uint32_t time;
    Point pt;
};
using ShowCursorFn = int(__stdcall *)(int);
using ClientToScreenFn = int(__stdcall *)(void *, Point *);
using SetCursorPosFn = int(__stdcall *)(int, int);
using SleepFn = void(__stdcall *)(uint32_t);
using PeekMessageFn = int(__stdcall *)(Msg *, void *, uint32_t, uint32_t, uint32_t);
using TranslateMessageFn = int(__stdcall *)(const Msg *);
using DispatchMessageFn = intptr_t(__stdcall *)(const Msg *);
using PostMessageFn = int(__stdcall *)(void *, uint32_t, uint32_t, uint32_t);
constexpr uint32_t kWmQuit = 0x12, kPmRemove = 1;

// Message server getters (ours).
cIGZMessageServer *Notifier() { return static_cast<cIGZMessageServer *>(GetMessageServer()); } // 0x9c5ab4, ours
cIGZMessageServer2 *MessageServer() { return static_cast<cIGZMessageServer2 *>(GetCachedMessageServer()); }

// The service `id` from the framework into `ref` (0x7ae7f4 / 0x1cbaf3: null first, nothing without a framework).
void QueryService(ScopedRef &ref, uint32_t id, uint32_t iid)
{
    ref.mObject = nullptr;
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(id, iid, &ref.mObject);
}

// The "uiScaleFactor" setting into `value` (left alone without the setting).
void ReadScaleFactor(void *settings, gz::AnyUint32 &value)
{
    GZServiceString key("uiScaleFactor");
    As<ifaces::cIGZPropertySetString>(settings)->GetPropertyValue(&key, static_cast<cIGZAny *>(&value));
}

// The class object `classId` queried for `iid` from the COM object (a word result; its low byte tested).
bool GetClassObject(uint32_t classId, uint32_t iid, void **out)
{
    return static_cast<uint8_t>(GZCOM()->GetClassObject(classId, iid, out)) != 0;
}

// 0x9739af (cdecl, recursive): the message to `window`, then up its parents, until one handles it.
bool BubbleMessage(void *window, const cIGZWinMgr::WinMessage *message)
{
    if (!window) return false;
    if (Win(window)->DoMessage(AsMessage(message))) return true;
    return BubbleMessage(Win(window)->GetParent(), message);
}

// The posted-message count DispatchPostedMessages works down (the game's 0x10f4e94) and FlushDeferredDestroys' guard (the
// game's 0x10f4e98): only these two functions use them, so they are ours.
int32_t sPostedToDispatch = 0;
int32_t sFlushing = 0;

} // namespace

// ---- cGZWinMgrBase ----

// 0x972aab: the service (id, priority, tick priority), the members in order, the mode-4 stopwatch, the option bytes.
cGZWinMgrBase::cGZWinMgrBase()
    : rz::cRZSystemService(kServiceId, kPriority, kTickPriority), mInitialized(false), mFramework(nullptr),
      mCursorManager(nullptr), mCursorX(0), mCursorY(0), mUnused184(0), mUnused188(0), mModifiers(0), mModalDepth(0),
      mUpdateMainWindow(true), mDeferDepth(0), mNextWindowId(1), mTimerNext(mTimerWindows.end()),
      mCaptureReplaceable(true), mModalMouseOverMain(false), mModalReleasesCapture(true), mModalShows(true),
      mModalActivates(true), mModalNotifiesParent(false), mModalNotifiesNewParent(true)
{
    mStopwatch.Construct(4);
}

// 0x972bcd: the members in reverse (the counted windows released, the lock destroyed); no Shutdown.
cGZWinMgrBase::~cGZWinMgrBase() noexcept = default;

bool cGZWinMgrBase::QueryInterface(uint32_t riid, void **out)
{
    if (riid == cIGZWinMgr::kIid) {
        *out = static_cast<cIGZWinMgr *>(this);
        static_cast<cIGZWinMgr *>(this)->AddRef();
        return true;
    }
    return rz::cRZSystemService::QueryInterface(riid, out);
}

// 0x973692: once: the root window (a cGZWin, 0x92fded, given the manager and the keyboard) made main and activated, the
// framework cached, this service added to its tick, the cursor manager (class 0x4352fef3, else built: 0x9d0158) started,
// the stopwatch restarted.
bool cGZWinMgrBase::Init()
{
    if (mInitialized) return true;
    mInitialized = true;
    if (!mMainWindow) {
        cIGZUnknown *const root = new cGZWin(As<ifaces::cIGZWinMgr>(static_cast<cIGZWinMgr *>(this)), &mKeyboard);
        mMainWindow.Assign(root);
        Win(mMainWindow.Get())->Activate();
    }
    if (!mFramework) mFramework = RZFramework();
    As<ifaces::cIGZFrameWork>(mFramework)->AddToTick(As<ifaces::cIGZSystemService>(static_cast<rz::cRZSystemService *>(this)));
    if (!mCursorManager) {
        if (!GetClassObject(kCursorManagerClass, kCursorManagerIid, reinterpret_cast<void **>(&mCursorManager))) {
            void *const memory = ::operator new(0x2c);
            mCursorManager = memory ? static_cast<cIGZUnknown *>(cRZCursorAdapters::ConstructManager(memory, nullptr)) : nullptr;
            mCursorManager->AddRef();
        }
        static_cast<cIGZCursorManager *>(mCursorManager)->Init();
    }
    mStopwatch.Restart();
    return true;
}

// 0x973e55: the windows held while the capture, modal and mouse-over windows are dropped, the main window torn down and
// dropped, the cursor manager stopped and released, the focus dropped, the service off the tick.
bool cGZWinMgrBase::Shutdown()
{
    if (!mInitialized) return true;
    mInitialized = false;
    const WinRef capture(mCapture), focus(mFocus), modal(mModal), mouseOver(mMouseOver), main(mMainWindow);
    mCapture.Assign(nullptr);
    mModal.Assign(nullptr);
    mMouseOver.Assign(nullptr);
    if (mMainWindow) {
        Win(mMainWindow.Get())->Teardown();
        mMainWindow.Assign(nullptr);
    }
    if (mCursorManager) {
        static_cast<cIGZCursorManager *>(mCursorManager)->Shutdown();
        mCursorManager->Release();
        mCursorManager = nullptr;
    }
    mFocus.Assign(nullptr);
    As<ifaces::cIGZFrameWork>(mFramework)->RemoveFromTick(As<ifaces::cIGZSystemService>(static_cast<rz::cRZSystemService *>(this)));
    return true;
}

// 0x9737eb: the posted messages, then the timers.
bool cGZWinMgrBase::OnTick(uint32_t)
{
    DispatchPostedMessages();
    SendTimerMessages();
    return true;
}

cIGZUnknown *cGZWinMgrBase::GetMainWindow() { return mMainWindow.Get(); }

bool cGZWinMgrBase::QueryMainWindow(uint32_t iid, void **out)
{
    if (!mMainWindow) return false;
    return mMainWindow->QueryInterface(iid, out);
}

void cGZWinMgrBase::UpdateMainWindow()
{
    if (mUpdateMainWindow) Win(mMainWindow.Get())->DrawTree();
}

// 0x9735e8: the point scaled up, packed (y high, x low), as an input event.
bool cGZWinMgrBase::SendMouseInput(uint32_t type, int32_t x, int32_t y, uint32_t flags)
{
    ScaleUp(&x, &y);
    return SendInputEvent(type, flags, static_cast<uint32_t>(y) << 16 | static_cast<uint16_t>(x));
}

bool cGZWinMgrBase::SendInputEvent2(uint32_t type, uint32_t flags, uint32_t param)
{
    return SendInputEvent(type, flags, param);
}

bool cGZWinMgrBase::SendWinMessage(cIGZUnknown *window, uint32_t id, uint32_t a, uint32_t b, uint32_t c)
{
    if (!IsWindowRegistered(window)) return false;
    WinMessage message{id, a, b, c};
    return Win(window)->DoMessage(AsMessage(&message));
}

bool cGZWinMgrBase::SendWinMessageStruct(cIGZUnknown *window, const WinMessage *message)
{
    if (!window || !IsWindowRegistered(window)) return false;
    return Win(window)->DoMessage(AsMessage(message));
}

void cGZWinMgrBase::PostWinMessage(cIGZUnknown *target, uint32_t id, uint32_t a, uint32_t b, uint32_t c)
{
    mLock.Lock();
    mPosted.push_back(PostedMessage{target, {id, a, b, c}});
    mLock.Unlock();
}

void cGZWinMgrBase::PostWinMessageStruct(cIGZUnknown *target, const WinMessage *message)
{
    mLock.Lock();
    mPosted.push_back(PostedMessage{target, *message});
    mLock.Unlock();
}

// 0x973b83: the messages queued when the count was taken (a nested call works the same count down), one at a time out of
// the lock: to a registered target, or (no target) to every registered window inside a deferral of destruction.
void cGZWinMgrBase::DispatchPostedMessages()
{
    PostedMessage posted{};
    if (sPostedToDispatch <= 0) {
        mLock.Lock();
        sPostedToDispatch = static_cast<int32_t>(mPosted.size());
        mLock.Unlock();
    }
    while (sPostedToDispatch > 0) {
        --sPostedToDispatch;
        mLock.Lock();
        posted = mPosted.front();
        mPosted.pop_front();
        mLock.Unlock();
        if (IsWindowRegistered(posted.target)) {
            Win(posted.target)->DoMessage(AsMessage(&posted.message));
        } else if (!posted.target) {
            BeginDeferDestroy();
            for (cIGZUnknown *window : mWindows) Win(window)->DoMessage(AsMessage(&posted.message));
            EndDeferDestroy();
        }
    }
    --sPostedToDispatch;
}

// 0x9739e6: a mouse event to the capture (in its coordinates), else to the modal window when it is under the mouse and
// takes it, else to the main window; the mouse-over window follows.
bool cGZWinMgrBase::DispatchMouseEvent(MouseEvent *event)
{
    const uint32_t type = event->type;
    if (type == kMsgMouseLeave) {
        if (!mCapture) SetMouseOverWindow(nullptr);
        return true;
    }
    mCursorX = event->x;
    mCursorY = event->y;
    mModifiers = event->modifiers;
    if (cIGZUnknown *const capture = mCapture.Get()) {
        bool result = false;
        capture->AddRef();
        bool deliver = true;
        if (type == 0xd) {
            Win(capture)->ScreenToWindow(&event->x, &event->y);
        } else if (Win(capture)->IsEnabled()) {
            Win(capture)->ScreenToWindow(&event->x, &event->y);
            if (type == 7 || type == 8) {
                Win(capture)->BringToFront();
                SetFocus(capture);
            }
        } else {
            deliver = false;
            if (mMainWindow)
                SetMouseOverWindow(AsUnknown(Win(mMainWindow.Get())->FindVisibleWindowAt(event->x, event->y)));
        }
        if (deliver) {
            SetMouseOverWindow(capture);
            result = Win(capture)->DoMessage(AsMessage(event));
        }
        capture->Release();
        return result;
    }
    if (cIGZUnknown *const modal = mModal.Get()) {
        const bool hit = Win(modal)->ContainsScreenPoint(event->x, event->y);
        if (type == 0xd) {
            if (hit && Win(mModal.Get())->IsVisible())
                return Win(mModal.Get())->RouteMouseMessage(reinterpret_cast<WindowMessage *>(event));
        } else if (hit && Win(mModal.Get())->IsVisible() && Win(mModal.Get())->IsEnabled()) {
            return Win(mModal.Get())->RouteMouseMessage(reinterpret_cast<WindowMessage *>(event));
        }
        if (mModalMouseOverMain && mMainWindow)
            SetMouseOverWindow(AsUnknown(Win(mMainWindow.Get())->FindVisibleWindowAt(event->x, event->y)));
        return false;
    }
    if (mMainWindow) return Win(mMainWindow.Get())->RouteMouseMessage(reinterpret_cast<WindowMessage *>(event));
    return false;
}

// 0x9738b7: the keyboard state first; then the focus (else the main) window when it takes input: the hooks, the key
// message up its parents, the raw event, then the unhandled message up to the modal window, and the hooks again.
bool cGZWinMgrBase::DispatchKeyEvent(const KeyEvent *event)
{
    if (event->type == 5) mKeyboard.KeyDown(event->key);
    else if (event->type == 6) mKeyboard.KeyUp(event->key);
    cIGZUnknown *target;
    if (mFocus && Win(mFocus.Get())->IsEnabled()) target = mFocus.Get();
    else if (mMainWindow && Win(mMainWindow.Get())->IsEnabled()) target = mMainWindow.Get();
    else return false;
    if (!target) return false;
    WinMessage message{kMsgKey, std::bit_cast<uintptr_t>(target), event->type, std::bit_cast<uintptr_t>(event)};
    if (CallMessageHooks(&message)) return true;
    if (BubbleMessage(target, &message)) return true;
    if (Win(target)->DoMessage(AsMessage(event))) return true;
    message.id = kMsgKeyUnhandled;
    do {
        if (Win(target)->DoMessage(AsMessage(&message))) return true;
        if (target == mModal.Get()) break;
        target = AsUnknown(Win(target)->GetParent());
    } while (target);
    return CallMessageHooks(&message);
}

// 0x972cf6: a new window gets an id when it has none; false when it is registered already.
bool cGZWinMgrBase::RegisterWindow(cIGZUnknown *window)
{
    if (mWindows.find(window) != mWindows.end()) return false;
    if (Win(window)->GetStyle() == 0) Win(window)->SetStyle(mNextWindowId++);
    mWindows.insert(window);
    return true;
}

bool cGZWinMgrBase::UnregisterWindow(cIGZUnknown *window)
{
    if (mWindows.find(window) == mWindows.end()) return false;
    mWindows.erase(window);
    return true;
}

// 0x972d5f: a window going away (or one it contains) gives up the capture, the focus (to its successor, else the main
// window) and the mouse-over.
void cGZWinMgrBase::OnWindowRemoved(cIGZUnknown *window)
{
    if (IsWindowRegistered(mCapture.Get()) &&
        (window == mCapture.Get() || Win(mCapture.Get())->IsDescendantOf(WinIface(window))))
        ReleaseCapture(mCapture.Get());
    if (IsWindowRegistered(mFocus.Get())) {
        if (window == mFocus.Get() || Win(mFocus.Get())->IsDescendantOf(WinIface(window))) {
            if (Win(window)->GetUserData())
                SetFocus(std::bit_cast<cIGZUnknown *>(Win(window)->GetUserData()));
            else
                SetFocus(mMainWindow.Get());
        }
    } else {
        SetFocus(mMainWindow.Get());
    }
    if (!IsWindowRegistered(mMouseOver.Get()) || window == mMouseOver.Get() ||
        Win(mMouseOver.Get())->IsDescendantOf(WinIface(window)))
        mMouseOver.Assign(nullptr);
}

// 0x972ea1: destroyed now, or (inside a deferral) queued once.
bool cGZWinMgrBase::DestroyWindow(cIGZUnknown *window)
{
    if (mDeferDepth <= 0) return DestroyWindowNow(window);
    if (!IsDestroyDeferred(window)) mDeferred.push_back(window);
    return true;
}

bool cGZWinMgrBase::IsWindowRegistered(cIGZUnknown *window)
{
    if (!window) return false;
    return mWindows.find(window) != mWindows.end();
}

cIGZUnknown *cGZWinMgrBase::WindowAtPoint(int32_t x, int32_t y)
{
    if (!mMainWindow) return nullptr;
    return AsUnknown(Win(mMainWindow.Get())->FindVisibleWindowAt(x, y));
}

// 0x973d9f: the old window told it is left (0x14), the new (registered) one told it is entered (0x13).
bool cGZWinMgrBase::SetMouseOverWindow(cIGZUnknown *window)
{
    if (mMouseOver.Get() == window) return false;
    if (window) window->AddRef();
    WinMessage message{0, 0, 0, 0};
    if (!IsWindowRegistered(mMouseOver.Get())) mMouseOver.Assign(nullptr);
    cIGZUnknown *const next = IsWindowRegistered(window) ? window : nullptr;
    if (mMouseOver) {
        message.id = kMsgMouseLeave;
        message.a = std::bit_cast<uintptr_t>(next);
        Win(mMouseOver.Get())->DoMessage(AsMessage(&message));
    }
    if (next) {
        message.a = std::bit_cast<uintptr_t>(mMouseOver.Get());
        message.id = kMsgMouseEnter;
        Win(next)->DoMessage(AsMessage(&message));
    }
    mMouseOver.Assign(next);
    if (window) window->Release();
    return true;
}

cIGZUnknown *cGZWinMgrBase::GetMouseOverWindow() { return mMouseOver.Get(); }

void cGZWinMgrBase::AddTimerWindow(cIGZUnknown *window) { mTimerWindows.insert(window); }

// 0x973c9a: SendTimerMessages' position steps past the window first.
void cGZWinMgrBase::RemoveTimerWindow(cIGZUnknown *window)
{
    const auto it = mTimerWindows.find(window);
    if (it == mTimerWindows.end()) return;
    if (it == mTimerNext) ++mTimerNext;
    mTimerWindows.erase(it);
}

cIGZUnknown *cGZWinMgrBase::GetCapture() { return mCapture.Get(); }

// 0x973442: the old and the new capture told (0x12, old, new); a capture stays unless replaceable.
bool cGZWinMgrBase::SetCapture(cIGZUnknown *window)
{
    if (window == mCapture.Get()) return true;
    if (!mCaptureReplaceable && mCapture) return true;
    if (window) window->AddRef();
    cIGZUnknown *const old = mCapture.Get();
    if (old) old->AddRef();
    mCapture.Assign(window);
    const uint32_t oldWord = std::bit_cast<uintptr_t>(old), newWord = std::bit_cast<uintptr_t>(window);
    if (old) SendWinMessage(old, kMsgCaptureChanged, oldWord, newWord, 0);
    if (mCapture) SendWinMessage(mCapture.Get(), kMsgCaptureChanged, oldWord, newWord, 0);
    if (old) old->Release();
    if (window) window->Release();
    return true;
}

// 0x97340a: the capture's release, then a mouse move (0xd) at the last position.
bool cGZWinMgrBase::ReleaseCapture(cIGZUnknown *window)
{
    if (window != mCapture.Get()) return false;
    SetCapture(nullptr);
    SendMouseInput(0xd, mCursorX, mCursorY, mModifiers);
    return true;
}

// 0x973561: the graphics service's cursor (no check for the service).
uint32_t cGZWinMgrBase::ShowCursor(uint32_t show)
{
    ScopedRef graphics;
    QueryService(graphics, kGraphicsId, kGraphicsIid);
    const uint32_t result = static_cast<nGZGraphic4::cIGZGraphicSystem *>(graphics.mObject)->ShowCursor(show);
    graphics.ReleaseObject();
    return result;
}

cIGZUnknown *cGZWinMgrBase::GetCursorManager() { return mCursorManager; }

void cGZWinMgrBase::GetCursorPos(int32_t *x, int32_t *y)
{
    *x = mCursorX;
    *y = mCursorY;
}

void cGZWinMgrBase::GetCursorPosIn(cIGZUnknown *window, int32_t *x, int32_t *y)
{
    GetCursorPos(x, y);
    Win(window)->ScreenToWindow(x, y);
}

cIGZUnknown *cGZWinMgrBase::GetFocus() { return mFocus.Get(); }

// 0x9734cb: a registered window that may take the focus (flag 0x8000) gets it; the old one is told first (0x10, new),
// the new one after (0x11, old). Returns the focus.
cIGZUnknown *cGZWinMgrBase::SetFocus(cIGZUnknown *window)
{
    if (window == mFocus.Get() || !IsWindowRegistered(window)) return mFocus.Get();
    if (window) {
        window->AddRef();
        if (!Win(window)->IsFlagSet(kFocusableFlag)) {
            window->Release();
            return mFocus.Get();
        }
    }
    cIGZUnknown *const old = mFocus.Get();
    if (old) {
        old->AddRef();
        SendWinMessage(old, kMsgFocusLost, std::bit_cast<uintptr_t>(window), 0, 0);
    }
    mFocus.Assign(window);
    if (mFocus) SendWinMessage(mFocus.Get(), kMsgFocusGained, std::bit_cast<uintptr_t>(old), 0, 0);
    if (old) old->Release();
    if (window) window->Release();
    return mFocus.Get();
}

cIGZKeyboard *cGZWinMgrBase::GetKeyboard() { return &mKeyboard; }

// 0x97338d: appended once (a counted entry).
void cGZWinMgrBase::AddMessageHook(cIGZUnknown *hook)
{
    auto it = mHooks.begin();
    {
        const WinRef key(hook);
        while (it != mHooks.end() && it->Get() != key.Get()) ++it;
    }
    if (it == mHooks.end()) {
        const WinRef entry(hook);
        mHooks.push_back(entry);
    }
}

void cGZWinMgrBase::RemoveMessageHook(cIGZUnknown *hook)
{
    auto it = mHooks.begin();
    {
        const WinRef key(hook);
        while (it != mHooks.end() && it->Get() != key.Get()) ++it;
    }
    if (it != mHooks.end()) mHooks.erase(it);
}

// 0x972f48: a registered window with a registered parent (or, parentless, adopted by the registered main window) runs
// modal: the notifier told before and after, the focus and capture taken, the window shown and brought up, flagged
// 0x1000 for the loop (RunModalLoop), its result returned (0x80000000 when it never ran). A result posted for the window
// the modal one interrupted is delivered after; the focus goes back to where it was when that is outside the window.
uint32_t cGZWinMgrBase::DoModal(cIGZUnknown *window)
{
    uint32_t result = kNoModalResult;
    if (!IsWindowRegistered(window)) return result;
    cIGZUnknown *const main = GetMainWindow();
    cIGZUnknown *const parent = AsUnknown(Win(window)->GetParent());
    if (!(parent && IsWindowRegistered(parent)) && !(main && IsWindowRegistered(main))) return result;
    cIGZMessageServer *const notifier = Notifier();
    if (!notifier) return result;
    cIGZUnknown *const focus = GetFocus();
    if (focus) focus->AddRef();
    cIGZUnknown *const interrupted = mModal.Get();
    if (interrupted) interrupted->AddRef();
    const bool noParent = !(parent && IsWindowRegistered(parent));
    window->AddRef();
    WinMessage note{kNoteModalBegin, Win(window)->GetID(), std::bit_cast<uintptr_t>(window),
                    static_cast<uint32_t>(mModalDepth)};
    notifier->MessageSend(AsMessage(&note));
    if (parent || Win(main)->InsertChild(WinIface(window))) {
        SetFocus(window);
        if (mModalReleasesCapture && GetCapture() != window) SetCapture(nullptr);
        if (mModalShows) Win(window)->SetVisible(1);
        if (mModalActivates) Win(window)->BringToFront();
        mModal.Assign(window);
        Win(window)->SetFlag(kModalFlag, 1);
        ++mModalDepth;
        result = RunModalLoop(window, mFramework, kNoModalResult, kQuitModalResult);
        --mModalDepth;
        Win(window)->SetFlag(kModalFlag, 0);
        mModal.Assign(interrupted);
        if (cIGZUnknown *const now = mModal.Get()) {
            const auto it = mModalResults.find(std::bit_cast<uintptr_t>(now));
            if (it != mModalResults.end()) {
                PostModalResult(now, it->second);
                mModalResults.erase(it);
            }
        }
        if (mModalNotifiesParent || (mModalNotifiesNewParent && noParent))
            Win(Win(window)->GetParent())->RemoveChild(WinIface(window));
        if (IsWindowRegistered(focus) && !Win(window)->IsAncestorOf(WinIface(focus))) SetFocus(focus);
        else if (IsWindowRegistered(mModal.Get()) && !Win(window)->IsAncestorOf(WinIface(mModal.Get())))
            SetFocus(mModal.Get());
        else if (IsWindowRegistered(mFocus.Get()) && Win(window)->IsAncestorOf(WinIface(mFocus.Get())))
            SetFocus(nullptr);
        As<ifaces::cIGZFrameWork>(mFramework)->OnIdle();
    }
    note = {kNoteModalEnd, Win(window)->GetID(), std::bit_cast<uintptr_t>(window), static_cast<uint32_t>(mModalDepth)};
    notifier->MessageSend(AsMessage(&note));
    window->Release();
    if (interrupted) interrupted->Release();
    if (focus) focus->Release();
    return result;
}

bool cGZWinMgrBase::IsModal() { return mModalDepth != 0; }
uint32_t cGZWinMgrBase::GetModalDepth() { return static_cast<uint32_t>(mModalDepth); }

// 0x973264: a message box (from the message server's request 0x62ba7b44, else class 0x593, else a cGZWinMsgBox, 0x952874)
// set up with (text, caption, style) and its window run modal; -1 when it is not shown. d and e are unused.
uint32_t cGZWinMgrBase::DoMessageBox(const cIGZString *text, const cIGZString *caption, uint32_t style, uint32_t,
                                     uint32_t)
{
    cIGZWinMsgBox *box = nullptr;
    uint32_t result = 0xffffffff;
    if (MessageServer()) {
        cIGZMessage2Standard *const message = new cRZMessage2Standard;
        if (message) message->AddRef();
        message->SetType(kMsgBoxRequest);
        message->SetData1(kMsgBoxIid);
        message->SetVoid2(&box);
        MessageServer()->MessageSend(message);
        if (message) message->Release();
    }
    if (!box) {
        void *rawBox = nullptr;
        if (GetClassObject(kMsgBoxClass, kMsgBoxIid, &rawBox)) {
            box = static_cast<cIGZWinMsgBox *>(rawBox);
        } else {
            box = new cGZWinMsgBox();
            box->AddRef();
        }
    }
    if (box->InitTextAndCaption(text, caption, style)) {
        if (cIGZUnknown *const window = box->GetWindow()) {
            window->AddRef();
            result = DoModal(window);
            Win(window)->Teardown();
            window->Release();
        }
    }
    box->Release();
    return result;
}

bool cGZWinMgrBase::Unused46(uint32_t, uint32_t, uint32_t) { return false; }
bool cGZWinMgrBase::Unused47(uint32_t, uint32_t, uint32_t) { return false; }
bool cGZWinMgrBase::Unused56() { return false; }
void cGZWinMgrBase::Unused57(uint32_t) {}
bool cGZWinMgrBase::Unused58() { return false; }
void cGZWinMgrBase::Unused59(uint32_t) {}
bool cGZWinMgrBase::Unused60() { return false; }
void cGZWinMgrBase::Unused61(uint32_t) {}
void cGZWinMgrBase::Unused62() {}

// 0x973252: the result as input event 0xf (the modal loop's message 0x700).
bool cGZWinMgrBase::PostModalResult(cIGZUnknown *window, uint32_t value)
{
    return SendInputEvent(0xf, std::bit_cast<uintptr_t>(window), value);
}

void cGZWinMgrBase::UpdateAllWindows()
{
    for (cIGZUnknown *window : mWindows) Win(window)->SetNeedsRedraw();
}

// 0x972edd: a registered window leaves the manager's slots, then its registered parent removes it, else it is torn down.
bool cGZWinMgrBase::DestroyWindowNow(cIGZUnknown *window)
{
    const bool registered = IsWindowRegistered(window);
    OnWindowRemoved(window);
    cIGZUnknown *const parent = registered ? AsUnknown(Win(window)->GetParent()) : nullptr;
    if (IsWindowRegistered(parent)) return Win(parent)->RemoveAndDestroyChild(WinIface(window));
    if (!registered) return false;
    window->AddRef();
    Win(window)->Teardown();
    window->Release();
    return true;
}

// 0x972e47: the deferred windows destroyed (outside a deferral), not reentered.
bool cGZWinMgrBase::FlushDeferredDestroys()
{
    if (sFlushing > 0) return false;
    ++sFlushing;
    if (mDeferDepth <= 0) {
        for (cIGZUnknown *window : mDeferred) DestroyWindowNow(window);
        mDeferred.clear();
    }
    --sFlushing;
    return true;
}

// 0x973788: the window or one of its parents is queued.
bool cGZWinMgrBase::IsDestroyDeferred(cIGZUnknown *window)
{
    for (cIGZUnknown *deferred : mDeferred)
        for (void *w = window; w; w = Win(w)->GetParent())
            if (w == deferred) return true;
    return false;
}

int32_t cGZWinMgrBase::BeginDeferDestroy() { return ++mDeferDepth; }

// 0x972e14: the deferral's end (the queue flushed at the outermost); an unbalanced end resets the depth.
int32_t cGZWinMgrBase::EndDeferDestroy()
{
    if (mDeferDepth <= 0) {
        mDeferDepth = 0;
        return 0;
    }
    if (--mDeferDepth == 0) FlushDeferredDestroys();
    return mDeferDepth;
}

// 0x973f77: every timer window gets 0x1c with the stopwatch's time (the position steps first: a window may remove itself).
void cGZWinMgrBase::SendTimerMessages()
{
    if (mTimerWindows.size() == 0) return;
    const uint32_t time = mStopwatch.Elapsed();
    mTimerNext = mTimerWindows.begin();
    while (mTimerNext != mTimerWindows.end()) {
        cIGZUnknown *const window = *mTimerNext;
        ++mTimerNext;
        SendWinMessage(window, kMsgTimer, time, 0, 0);
    }
}

bool cGZWinMgrBase::CallMessageHooks(const WinMessage *message)
{
    for (const WinRef &hook : mHooks)
        if (As<ifaces::cIGZWinMessageFilter>(hook.Get())->FilterMessage(nullptr, const_cast<WinMessage *>(message)))
            return true;
    return false;
}

void cGZWinMgrBase::SetModalResult(uint32_t window, uint32_t value) { mModalResults[window] = value; }

// ---- cGZWinMgrW32 ----

// 0x970ea0: the base, the unused set, the three message targets (each pointing at the manager); no canvas or input source.
cGZWinMgrW32::cGZWinMgrW32()
    : mCanvasTarget(this), mMouseTarget(this), mKeyTarget(this), mCanvas(nullptr), mInputSource(nullptr)
{
}

// 0x970f16: Shutdown, then the members and the base.
cGZWinMgrW32::~cGZWinMgrW32() noexcept { cGZWinMgrW32::Shutdown(); }

cIGZSystemService *__cdecl cGZWinMgrW32::Create() { return new cGZWinMgrW32; }

// 0x9714f4: the base's Init, then (once) the canvas from the graphics service, its input source (the canvas's 0x3ac7a210
// face's slot 3) given the three targets, and the "uiScaleFactor" setting (1 without one).
bool cGZWinMgrW32::Init()
{
    if (mInitialized) return true;
    cGZWinMgrBase::Init();
    if (!mCanvas) {
        ScopedRef graphics;
        QueryService(graphics, kGraphicsId, kGraphicsIid);
        mCanvas = static_cast<nGZGraphic4::cIGZGraphicSystem *>(graphics.mObject)->GetCanvas();
        if (mCanvas) {
            mCanvas->AddRef();
            cIGZCanvasMessaging *face = nullptr;
            void *rawFace = nullptr;
            if (mCanvas->QueryInterface(kInputSourceIid, &rawFace)) {
                face = static_cast<cIGZCanvasMessaging *>(rawFace);
                if (!mInputSource) {
                    mInputSource = face->GetMessageServer();
                    mInputSource->AddRef();
                }
                if (mInputSource) {
                    auto *const input = static_cast<cIGZMessageServer2 *>(mInputSource);
                    input->AddNotification(&mCanvasTarget, kCanvasTargetId);
                    input->AddNotification(&mMouseTarget, kMouseTargetId);
                    input->AddNotification(&mKeyTarget, kKeyTargetId);
                }
            }
            if (face) face->Release();
        }
        graphics.ReleaseObject();
    }
    ScopedRef settings;
    QueryService(settings, kSettingsId, kSettingsIid);
    gz::AnyUint32 factor(1);
    mUIScaleFactor = 1;
    if (settings.mObject) {
        ReadScaleFactor(settings.mObject, factor);
        mUIScaleFactor = factor.mValue;
    }
    settings.ReleaseObject();
    mInitialized = true;
    return true;
}

// 0x971955: the canvas released, the targets taken off the input source and it released, then the base's Shutdown.
bool cGZWinMgrW32::Shutdown()
{
    if (!mInitialized) return true;
    if (mCanvas) {
        mCanvas->Release();
        mCanvas = nullptr;
    }
    if (mInputSource) {
        auto *const input = static_cast<cIGZMessageServer2 *>(mInputSource);
        input->RemoveNotification(&mCanvasTarget, kCanvasTargetId);
        input->RemoveNotification(&mMouseTarget, kMouseTargetId);
        input->RemoveNotification(&mKeyTarget, kKeyTargetId);
        mInputSource->Release();
        mInputSource = nullptr;
    }
    cGZWinMgrBase::Shutdown();
    mInitialized = false;
    return true;
}

// 0x971897: the focus and the capture dropped, the window made main; with the manager running, sized to the canvas (in
// UI units), activated and focused.
bool cGZWinMgrW32::SetMainWindow(cIGZUnknown *window)
{
    if (mMainWindow.Get() == window) return true;
    if (mInitialized) {
        SetFocus(nullptr);
        ReleaseCapture(mCapture.Get());
    }
    cIGZUnknown *const old = mMainWindow.Get();
    if (old) old->AddRef();
    mMainWindow.Assign(window);
    if (old) old->Release();
    if (mInitialized && mMainWindow) {
        if (mCanvas) {
            int32_t rect[4];
            static_cast<cIGZCanvas *>(mCanvas)->GetClientRect(reinterpret_cast<cGZCanvasRect *>(rect));
            ScaleRectDown(rect);
            Win(mMainWindow.Get())->SetArea(0, 0, rect[2] - rect[0], rect[3] - rect[1]);
        }
        Win(mMainWindow.Get())->Activate();
        SetFocus(mMainWindow.Get());
    }
    return true;
}

// 0x970f72.
uint32_t __cdecl cGZWinMgrW32::MapMouseFlags(uint32_t flags)
{
    uint32_t mapped = (flags & 1) << 2;
    if (flags & 2) mapped |= 8;
    if (flags & 0x10) mapped |= 1;
    if (flags & 0x20) mapped |= 2;
    if (flags & 0x40) mapped |= 0x10;
    return mapped;
}

// 0x970fad: key down / up WM_KEYDOWN / WM_KEYUP, the buttons' down / up, the move, the wheel, a modal result 0x700, the
// canvas change 0x1c.
uint32_t __cdecl cGZWinMgrW32::MapEventType(uint32_t type)
{
    switch (type) {
    case 5: return 0x100;
    case 6: return 0x101;
    case 7: return 0x201;
    case 8: return 0x204;
    case 10: return 0x202;
    case 11: return 0x205;
    case 13: return 0x200;
    case 14: return 0x20a;
    case 15: return 0x700;
    case kCanvasChanged: return 0x1c;
    default: return 0;
    }
}

// 0x971333: {message, flags (the mouse ones mapped), param} as a uint32 array variant to the canvas's input.
bool cGZWinMgrW32::SendInputEvent(uint32_t type, uint32_t flags, uint32_t param)
{
    bool result = false;
    cRZVariant variant;
    const uint32_t mappedFlags = type - 7 <= 7 ? MapMouseFlags(flags) : flags;
    const uint32_t words[3] = {MapEventType(type), mappedFlags, param};
    variant.SetUint32Array(words, 3);
    if (mCanvas) result = static_cast<cIGZCanvas *>(mCanvas)->PostWindowMessage(&variant);
    return result;
}

uint32_t cGZWinMgrW32::GetCanvasState()
{
    if (!mCanvas) return 0;
    return static_cast<cIGZCanvas *>(mCanvas)->UnidentifiedSlot20();
}

cIGZUnknown *cGZWinMgrW32::GetCanvas() { return mCanvas; }

// 0x971314: Win32's cursor count (the low byte of show), then the graphics service's.
uint32_t cGZWinMgrW32::ShowCursor(uint32_t show)
{
    ImportSlot<ShowCursorFn, kIatShowCursor>()(static_cast<uint8_t>(show));
    return cGZWinMgrBase::ShowCursor(show);
}

// 0x971823: the position kept, and the Win32 cursor moved there (from the main window's client area).
void cGZWinMgrW32::SetCursorPos(int32_t x, int32_t y)
{
    mCursorX = x;
    mCursorY = y;
    cIGZFrameWork *const framework = RZFramework();
    void *w32 = nullptr;
    if (!framework || !framework->QueryInterface(kFrameWorkW32Iid, &w32)) return;
    void *const hwnd = As<ifaces::cIGZFrameWorkW32>(w32)->GetMainHWND();
    As<ifaces::cIGZFrameWorkW32>(w32)->Release();
    if (!hwnd) return;
    Point point{x, y};
    ImportSlot<ClientToScreenFn, kIatClientToScreen>()(hwnd, &point);
    ImportSlot<SetCursorPosFn, kIatSetCursorPos>()(point.x, point.y);
}

// 0x9713be: the scale for a screen rectangle's height: 1 below the minimum height, else by the "uiScaleFactor" setting
// (clamped to 1..3): 1 the height over the design height, 2 over the factor-2 height, 3 over the factor-3 height (also when
// the design height is the factor-3 height); 1 when the height is not above the design height.
float cGZWinMgrW32::GetUIScale(const int32_t *rect)
{
    ScopedRef settings;
    QueryService(settings, kSettingsId, kSettingsIid);
    gz::AnyUint32 factor(1);
    const float height = static_cast<float>(rect[3] - rect[1]);
    float scale;
    if (MinScaledHeight() > height) {
        scale = 1.0f;
    } else {
        if (settings.mObject) ReadScaleFactor(settings.mObject, factor);
        if (factor.mValue < kMinFactor) factor.mValue = kMinFactor;
        else if (factor.mValue > kMaxFactor) factor.mValue = kMaxFactor;
        const float design = DesignHeight();
        if (height > design) {
            const float factor3 = Factor3Height();
            scale = factor.mValue == 3 || design == factor3 ? height / factor3 : 1.0f;
            if (factor.mValue == 2) scale = height / Factor2Height();
            if (factor.mValue == 1) scale = height / design;
        } else {
            scale = 1.0f;
        }
    }
    settings.ReleaseObject();
    return scale;
}

// 0x97163c: screen to UI units (truncated).
void cGZWinMgrW32::ScaleDown(int32_t *x, int32_t *y)
{
    int32_t rect[4];
    static_cast<cIGZCanvas *>(mCanvas)->GetClientRect(reinterpret_cast<cGZCanvasRect *>(rect));
    const float scale = GetUIScale(rect);
    *x = static_cast<int32_t>(static_cast<float>(*x) / scale);
    *y = static_cast<int32_t>(static_cast<float>(*y) / scale);
}

// 0x971694: UI to screen units (truncated, then one more when scaled up).
void cGZWinMgrW32::ScaleUp(int32_t *x, int32_t *y)
{
    int32_t rect[4];
    static_cast<cIGZCanvas *>(mCanvas)->GetClientRect(reinterpret_cast<cGZCanvasRect *>(rect));
    const float scale = GetUIScale(rect);
    *x = static_cast<int32_t>(static_cast<float>(*x) * scale);
    *y = static_cast<int32_t>(static_cast<float>(*y) * scale);
    if (scale > 1.0f) {
        ++*x;
        ++*y;
    }
}

// 0x9710b5: the rectangle divided by its own scale.
void cGZWinMgrW32::ScaleRectDown(int32_t *rect)
{
    const float scale = GetUIScale(rect);
    for (int i = 0; i < 4; ++i) rect[i] = static_cast<int32_t>(static_cast<float>(rect[i]) / scale);
}

// 0x971035: the rectangle times the canvas's scale.
void cGZWinMgrW32::ScaleRectUp(int32_t *rect)
{
    int32_t canvas[4];
    static_cast<cIGZCanvas *>(mCanvas)->GetClientRect(reinterpret_cast<cGZCanvasRect *>(canvas));
    const float scale = GetUIScale(canvas);
    for (int i = 0; i < 4; ++i) rect[i] = static_cast<int32_t>(static_cast<float>(rect[i]) * scale);
}

// 0x9717c7: the design height stored (the game's global), then the main window resized.
void cGZWinMgrW32::SetDesignHeight(float height)
{
    DesignHeight() = height;
    ApplyUIScale();
}

// 0x971a55: the main window sized to the canvas in UI units.
void cGZWinMgrW32::ApplyUIScale()
{
    int32_t rect[4];
    static_cast<cIGZCanvas *>(GetCanvas())->GetClientRect(reinterpret_cast<cGZCanvasRect *>(rect));
    ScaleRectDown(rect);
    Win(GetMainWindow())->SetArea(0, 0, rect[2] - rect[0], rect[3] - rect[1]);
}

// 0x9719de: the setting read again; a change applied.
void cGZWinMgrW32::ReloadUIScale()
{
    ScopedRef settings;
    QueryService(settings, kSettingsId, kSettingsIid);
    gz::AnyUint32 factor(1);
    if (settings.mObject) {
        ReadScaleFactor(settings.mObject, factor);
        if (mUIScaleFactor != factor.mValue) {
            mUIScaleFactor = factor.mValue;
            ApplyUIScale();
        }
    }
    settings.ReleaseObject();
}

// 0x9716fc: the Win32 message pump: the idle object's slot 16 each round, Sleep(0) every fourth; the result message
// (0x700) for `window` ends it with its value, others are kept (SetModalResult); WM_QUIT is put back and ends it.
uint32_t cGZWinMgrW32::RunModalLoop(cIGZUnknown *window, void *idle, uint32_t, uint32_t quitResult)
{
    const uint32_t resultMessage = MapEventType(0xf);
    uint32_t round = 0;
    Msg msg;
    for (;;) {
        if (idle) As<ifaces::cIGZFrameWork>(idle)->OnIdle();
        if ((round++ & 3) == 0) ImportSlot<SleepFn, kIatSleep>()(0);
        while (ImportSlot<PeekMessageFn, kIatPeekMessageA>()(&msg, nullptr, 0, 0, kPmRemove)) {
            if (msg.message == kWmQuit) {
                ImportSlot<PostMessageFn, kIatPostMessageA>()(msg.hwnd, kWmQuit, msg.wParam, msg.lParam);
                return quitResult;
            }
            if (msg.message == resultMessage) {
                if (msg.wParam == std::bit_cast<uintptr_t>(window)) return msg.lParam;
                SetModalResult(msg.wParam, msg.lParam);
            } else {
                ImportSlot<TranslateMessageFn, kIatTranslateMessage>()(&msg);
                ImportSlot<DispatchMessageFn, kIatDispatchMessageA>()(&msg);
            }
        }
    }
}

// ---- the message targets ----

bool cGZWinMgrW32::cCanvasMessageTarget::QueryInterface(uint32_t, void **) { return false; }
uint32_t cGZWinMgrW32::cCanvasMessageTarget::AddRef() { return 1; }
uint32_t cGZWinMgrW32::cCanvasMessageTarget::Release() { return 1; }
bool cGZWinMgrW32::cMouseMessageTarget::QueryInterface(uint32_t, void **) { return false; }
uint32_t cGZWinMgrW32::cMouseMessageTarget::AddRef() { return 1; }
uint32_t cGZWinMgrW32::cMouseMessageTarget::Release() { return 1; }
bool cGZWinMgrW32::cKeyMessageTarget::QueryInterface(uint32_t, void **) { return false; }
uint32_t cGZWinMgrW32::cKeyMessageTarget::AddRef() { return 1; }
uint32_t cGZWinMgrW32::cKeyMessageTarget::Release() { return 1; }

// 0x97111c: the canvas's notices (the message queried in place): 0, 5, 7 the scale applied; 4 slot 6 then the scale
// reloaded; 3 the capture dropped, then (as 2) the canvas change posted to every window ({0x4348b111, kind == 2}).
bool cGZWinMgrW32::cCanvasMessageTarget::DoMessage(void *message)
{
    if (!static_cast<cIGZUnknown *>(message)->QueryInterface(kCanvasMessageIid, &message)) return false;
    auto *const canvasMsg = static_cast<cIGZCanvasMessage *>(message);
    const uint32_t kind = canvasMsg->GetCode();
    switch (kind) {
    case 0:
    case 5:
    case 7: mOwner->ApplyUIScale(); break;
    case 4:
        mOwner->UpdateMainWindow();
        mOwner->ReloadUIScale();
        break;
    case 3: mOwner->SetCapture(nullptr); [[fallthrough]];
    case 2: {
        const cIGZWinMgr::WinMessage change{kCanvasChanged, kind == 2 ? 1u : 0u, 0, 0};
        mOwner->PostWinMessageStruct(nullptr, &change);
        break;
    }
    default: break;
    }
    canvasMsg->Release();
    return true;
}

// 0x9711d1: a key message as a key event (slots 9 to 12) to DispatchKeyEvent.
bool cGZWinMgrW32::cKeyMessageTarget::DoMessage(void *message)
{
    if (!static_cast<cIGZUnknown *>(message)->QueryInterface(kKeyMessageIid, &message)) return false;
    auto *const keyMsg = static_cast<cIGZKeyMessage *>(message);
    cIGZWinMgr::KeyEvent event;
    event.type = keyMsg->GetCode();
    event.key = keyMsg->GetKey();
    event.a = keyMsg->GetModifiers();
    event.b = keyMsg->GetRepeat();
    mOwner->DispatchKeyEvent(&event);
    keyMsg->Release();
    return true;
}

// 0x971239: a mouse message as a mouse event (the point from slot 10, buttons slot 11, modifiers slot 12), the point
// scaled down for button and move events (types 7 to 14), up for 0x14, to DispatchMouseEvent.
bool cGZWinMgrW32::cMouseMessageTarget::DoMessage(void *message)
{
    if (!static_cast<cIGZUnknown *>(message)->QueryInterface(kMouseMessageIid, &message)) return false;
    auto *const mouseMsg = static_cast<cIGZMouseMessage *>(message);
    cGZMousePosition scratch;
    cIGZWinMgr::MouseEvent event;
    const int32_t x = mouseMsg->GetPosition(&scratch)->mX;
    const int32_t y = mouseMsg->GetPosition(&scratch)->mY;
    event.type = mouseMsg->GetCode();
    event.x = x;
    event.y = y;
    event.modifiers = static_cast<uint16_t>(mouseMsg->GetKeys());
    event.buttons = static_cast<uint16_t>(mouseMsg->GetWheel());
    if (event.type - 7 <= 7) mOwner->ScaleDown(&event.x, &event.y);
    if (event.type == kMsgMouseLeave) mOwner->ScaleUp(&event.x, &event.y);
    mOwner->DispatchMouseEvent(&event);
    mouseMsg->Release();
    return true;
}
