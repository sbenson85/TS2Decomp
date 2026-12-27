// cGZWinIMEProxy (lane KN): the whole class in the standalone shape (src/gz/cGZWinIMEProxy.h). Built for size (/O1) in
// the game.
#include "gz/cGZWinIMEProxy.h"

#include "game/vtable.h"
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFont.h"
#include "gz/cIGZFontSys.h"
#include "ifaces/cIGZFrameWork.h"
#include "ifaces/cIGZMessageServer.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "rz/Singleton_20ddfb.h" // RZFramework
#include "rz/StaticGetters.h"    // GZCOM
#include "rz/cRZString.h"
#include "ui/cGZWinIMECandidateList.h"
#include "ui/cGZWinIMEComposition.h"

#include <new>

namespace {

// The framework's GetSystemService (slot 5) into a counted holder (cleared first; untouched without a framework). The
// original's small holder constructors (0x762db4, 0x96c8ee, 0x20dbd8, 0x20db1f, 0x20dbb3) do exactly this.
template <class Ref> void GetService(uint32_t id, uint32_t iid, Ref &out)
{
    void **const slot = out.AsPPVoid();
    if (cIGZFrameWork *const framework = RZFramework()) framework->GetSystemService(id, iid, slot);
}

// The message server's message (slot 3 sends it and the handlers fill it in): the caret query.
struct CaretMessage {
    uint32_t id;
    uint32_t answered; // set by a handler
    int32_t x, y;
};

} // namespace

cGZWinIMEProxy::cGZWinIMEProxy()
    : rz::cRZSystemService(kServiceId, kPriority), mRefCount(0), mProxyId(kServiceId), mInitialized(false), mTickCount(0),
      mCaretX(kNoPosition), mCaretY(kNoPosition), mTickDisabled(false), mFocusWindow(nullptr), mCompositionEnabled(true),
      mCandidateEnabled(true)
{
}

cGZWinIMEProxy::~cGZWinIMEProxy() noexcept = default; // the counted members, then the service part

cIGZWinIMEProxy *__cdecl cGZWinIMEProxy::Create() { return new cGZWinIMEProxy; }

bool cGZWinIMEProxy::QueryInterface(uint32_t riid, void **out)
{
    // No null test on `out` (the original writes it unchecked).
    if (riid == 1 || riid == cIGZWinIMEProxy::kIid) {
        *out = static_cast<cIGZWinIMEProxy *>(this);
        AddRef();
        return true;
    }
    if (riid == kMessageTargetIid) {
        *out = static_cast<cIGZMessageTarget *>(this);
        AddRef();
        return true;
    }
    return rz::cRZSystemService::QueryInterface(riid, out);
}

uint32_t cGZWinIMEProxy::AddRef() { return ++mRefCount; }

uint32_t cGZWinIMEProxy::Release()
{
    if (mRefCount > 1) return --mRefCount;
    Destroy();
    return 0;
}

void cGZWinIMEProxy::Destroy()
{
    Shutdown();
    delete this;
}

void cGZWinIMEProxy::GetIMEServer(IMEServerRef &server) { GetService(kIMEServerId, cIGZWinIMEServer::kIid, server); }

bool cGZWinIMEProxy::Init()
{
    if (mInitialized) return true;
    mInitialized = true;

    UnknownRef messageServer;
    GetService(kMessageServerId, kMessageServerIid, messageServer);
    mMessageServer.Assign(messageServer.Get());

    IMEServerRef imeServer;
    GetIMEServer(imeServer);
    if (imeServer) {
        mIMEServer.Assign(imeServer.Get());
        mIMEServer->SetEnabled(true);
    }

    UnknownRef winRoot;
    GetService(kWinRootServiceId, kWinRootServiceIid, winRoot);
    if (winRoot) mWinRoot.Assign(winRoot.Get());

    UnknownRef notifier; // the message server again: the four notifications (its slot 5: target, message type)
    GetService(kMessageServerId, kMessageServerIid, notifier);
    if (notifier) {
        auto *const server = As<ifaces::cIGZMessageServer>(notifier.Get());
        cIGZMessageTarget *const target = static_cast<cIGZMessageTarget *>(this);
        server->AddNotification(target, kMsgOpenComposition);
        server->AddNotification(target, kMsgCloseComposition);
        server->AddNotification(target, kMsgOpenCandidates);
        server->AddNotification(target, kMsgCloseCandidates);
    }

    if (mIMEServer && mIMEServer->IsAvailable()) {
        if (cIGZFrameWork *const framework = RZFramework())
            framework->AddToTick(
                static_cast<rz::cRZSystemService *>(this));
    }
    return true;
}

bool cGZWinIMEProxy::Shutdown()
{
    if (!mInitialized) return true;
    mInitialized = false;
    if (cIGZFrameWork *const framework = RZFramework())
        framework->RemoveFromTick(
            static_cast<rz::cRZSystemService *>(this));
    mMessageServer.Assign(nullptr);
    mIMEServer.Assign(nullptr);
    mWinRoot.Assign(nullptr);
    mFocusWindow = nullptr;
    mCompositionFont.Assign(nullptr);
    mCandidateFont.Assign(nullptr);
    // The open windows (+0x54, +0x60) stay.

    IMEServerRef imeServer;
    GetIMEServer(imeServer);
    if (imeServer) imeServer->SetEnabled(false);

    UnknownRef notifier; // its slot 6: the notification removed
    GetService(kMessageServerId, kMessageServerIid, notifier);
    if (notifier) {
        auto *const server = As<ifaces::cIGZMessageServer>(notifier.Get());
        cIGZMessageTarget *const target = static_cast<cIGZMessageTarget *>(this);
        server->RemoveNotification(target, kMsgOpenComposition);
        server->RemoveNotification(target, kMsgCloseComposition);
        server->RemoveNotification(target, kMsgOpenCandidates);
        server->RemoveNotification(target, kMsgCloseCandidates);
    }
    return true;
}

bool cGZWinIMEProxy::IsCompositionWindowEnabled() { return mCompositionEnabled; }

void cGZWinIMEProxy::EnableCompositionWindow(bool enable)
{
    if (mCompositionEnabled != enable) mCompositionEnabled = enable;
}

cIGZUnknown *cGZWinIMEProxy::GetCompositionWindow() { return mCompositionWindow.Get(); }
cIGZUnknown *cGZWinIMEProxy::GetCompositionFont() { return mCompositionFont.Get(); }

UnknownRef *cGZWinIMEProxy::SetCompositionFont(cIGZUnknown *font)
{
    mCompositionFont.Assign(font);
    return &mCompositionFont;
}

bool cGZWinIMEProxy::IsCandidateWindowEnabled() { return mCandidateEnabled; }

void cGZWinIMEProxy::EnableCandidateWindow(bool enable)
{
    if (mCandidateEnabled != enable) mCandidateEnabled = enable;
}

cIGZUnknown *cGZWinIMEProxy::GetCandidateWindow() { return mCandidateWindow.Get(); }
cIGZUnknown *cGZWinIMEProxy::GetCandidateFont() { return mCandidateFont.Get(); }

UnknownRef *cGZWinIMEProxy::SetCandidateFont(cIGZUnknown *font)
{
    mCandidateFont.Assign(font);
    return &mCandidateFont;
}

bool cGZWinIMEProxy::OnTick(uint32_t)
{
    if (++mTickCount & 3) return true;
    if (!mWinRoot || !mIMEServer) return true;
    cIGZUnknown *const focus = reinterpret_cast<cIGZUnknown *>(As<ifaces::cIGZWinMgr>(mWinRoot.Get())->GetFocus()); // the focused window
    if (mFocusWindow == focus && (mTickCount & 7)) return true;
    mFocusWindow = focus;
    mCaretX = kNoPosition;
    mCaretY = kNoPosition;
    if (mTickDisabled) return true;

    if (focus) {
        // A window that edits text itself, or one of the IME windows, has the focus: nothing to do.
        UnknownRef textFocus, composition, candidates;
        const bool handled = focus->QueryInterface(kTextFocusIid, textFocus.AsPPVoid()) ||
                             mFocusWindow->QueryInterface(kCompositionIid, composition.AsPPVoid()) ||
                             mFocusWindow->QueryInterface(kCandidateIid, candidates.AsPPVoid());
        if (handled) return true;
    }

    CaretMessage message = {kCaretMessage, 0, 2, 2};
    As<ifaces::cIGZMessageServer>(mMessageServer.Get())->MessageSend(&message);
    if (message.answered) {
        mCaretX = message.x;
        mCaretY = message.y;
    } else if (mIMEServer->IsOpen()) {
        mIMEServer->SetOpen(false); // nobody shows a caret: close the input method
    }
    return true;
}

bool cGZWinIMEProxy::DoMessage(cGZMessage *message)
{
    const uint32_t id = message->mId;
    if (id == kMsgOpenComposition) OpenCompositionWindow();
    else if (id == kMsgCloseComposition) CloseCompositionWindow();
    else if (id == kMsgOpenCandidates) OpenCandidateWindow();
    else if (id == kMsgCloseCandidates) CloseCandidateWindow();
    return true;
}

void cGZWinIMEProxy::LoadFonts()
{
    if (mCompositionFont && mCandidateFont) return;
    UnknownRef fonts, ctrlMgr;
    GetService(kFontServiceId, kFontServiceIid, fonts);
    GetService(kWinMgrServiceId, kWinMgrIid, ctrlMgr);
    if (!fonts || !ctrlMgr) return;
    cIGZFont *const defaultFont =
        static_cast<cIGZFont *>(static_cast<cIGZWinCtrlMgr *>(ctrlMgr.Get())->GetFont(kFontWindowId));
    cRZString name;
    if (defaultFont) defaultFont->GetFamily(name.AsInterface());
    // The font service's FindFont (name, 0, size 0x12, 0, true) hands out a counted font: stored without AddRef.
    auto *const fontSys = static_cast<cIGZFontSys *>(fonts.Get());
    if (!mCompositionFont) *mCompositionFont.AsPPVoid() = fontSys->FindFont(name.AsInterface(), 0u, 0x12u, 0u, true);
    if (!mCandidateFont) *mCandidateFont.AsPPVoid() = fontSys->FindFont(name.AsInterface(), 0u, 0x12u, 0u, true);
}

void cGZWinIMEProxy::OpenCompositionWindow()
{
    if (!mCompositionEnabled || mCompositionWindow) return;
    UnknownRef winRoot;
    GetService(kWinRootServiceId, kWinRootServiceIid, winRoot);
    auto *const mainWindow = As<ifaces::cIGZWin>(As<ifaces::cIGZWinMgr>(winRoot.Get())->GetMainWindow()); // no null test (as the original)
    cIGZCOM *const com = GZCOM();
    if (!static_cast<uint8_t>(com->GetClassObject(kCompositionClass, kCompositionIid, mCompositionWindow.AsPPVoid()))) {
        mCompositionWindow.Assign(cGZWinIMEComposition::Create());
    }
    if (!mCompositionWindow) return;
    LoadFonts();
    auto *const composition = static_cast<cIGZWinIMEComposition *>(mCompositionWindow.Get());
    composition->SetFontObject(mCompositionFont.Get());
    auto *const window = As<ifaces::cIGZWin>(composition->GetWindow());
    mainWindow->InsertChild(window);
    window->BringToFront();
    if (mCaretX != kNoPosition) window->MoveTo(mCaretX, mCaretY);
    window->SetFlag(0x800, 0);
}

void cGZWinIMEProxy::OpenCandidateWindow()
{
    if (!mCandidateEnabled || mCandidateWindow) return;
    UnknownRef winRoot;
    GetService(kWinRootServiceId, kWinRootServiceIid, winRoot);
    auto *const mainWindow = As<ifaces::cIGZWin>(As<ifaces::cIGZWinMgr>(winRoot.Get())->GetMainWindow());
    cIGZCOM *const com = GZCOM();
    if (!static_cast<uint8_t>(com->GetClassObject(kCandidateClass, kCandidateIid, mCandidateWindow.AsPPVoid()))) {
        mCandidateWindow.Assign(cGZWinIMECandidateList::Create());
    }
    if (!mCandidateWindow) return;
    LoadFonts();
    auto *const candidate = static_cast<cIGZWinIMECandidateList *>(mCandidateWindow.Get());
    candidate->SetFontObject(mCandidateFont.Get());
    auto *const window = As<ifaces::cIGZWin>(candidate->GetWindow());
    mainWindow->InsertChild(window);
    window->BringToFront();
    window->SetFlag(0x800, 0);
}

void cGZWinIMEProxy::CloseCompositionWindow()
{
    if (!mCompositionWindow) return;
    UnknownRef winRoot;
    GetService(kWinRootServiceId, kWinRootServiceIid, winRoot);
    auto *const composition = static_cast<cIGZWinIMEComposition *>(mCompositionWindow.Get());
    As<ifaces::cIGZWinMgr>(winRoot.Get())->DestroyWindow(composition->GetWindow()); // off the root (no null test)
    mCompositionWindow.Assign(nullptr);
}

void cGZWinIMEProxy::CloseCandidateWindow()
{
    if (!mCandidateWindow) return;
    UnknownRef winRoot;
    GetService(kWinRootServiceId, kWinRootServiceIid, winRoot);
    auto *const candidate = static_cast<cIGZWinIMECandidateList *>(mCandidateWindow.Get());
    As<ifaces::cIGZWinMgr>(winRoot.Get())->DestroyWindow(candidate->GetWindow());
    mCandidateWindow.Assign(nullptr);
}
