// cRZWinProc4 (a real class since lane 261204i; src/rz/cRZWinProc4.h).
#include "rz/cRZWinProc4.h"

#include "ifaces/cIGZWin.h"

#include <new>

// Our vtable under a C name (cRZWinProc4::OwnVTable, the header): the compiler's table for the class.
#pragma comment(linker, "/alternatename:_ts2_cRZWinProc4_vftable=??_7cRZWinProc4@@6B@")
// The constructor and destructor under C names, for their hook rows (the header).
#pragma comment(linker, "/alternatename:_cRZWinProc4_Constructor=??0cRZWinProc4@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cRZWinProc4_Destructor=??1cRZWinProc4@@UAE@XZ")

cRZWinProc4::cRZWinProc4() = default;
cRZWinProc4::~cRZWinProc4() = default;

// The cTSWinProc* family's QueryInterfaces fall through to this one (qi::WinProc4QueryInterface).
bool cRZWinProc4::QueryInterface(uint32_t riid, void **ppv)
{
    // ORIGINAL-BUG: riid 1 stores through ppv without a null check, so a null ppv faults; only kIid checks it.
    if (riid == 1) {
        *ppv = this;
        AddRef();
        return true;
    }
    if (riid != kIid || ppv == nullptr) return false;
    *ppv = this;
    AddRef();
    return true;
}

uint32_t cRZWinProc4::AddRef() { return ++mRefCount; }

uint32_t cRZWinProc4::Release()
{
    if (--mRefCount != 0) return mRefCount;
    delete this;
    return 0;
}

bool cRZWinProc4::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    switch (message->id) {
    case WindowMessage::kCommand: return OnCommand(window, message);
    case WindowMessage::kKeyDown: return OnKeyDown(window, message);
    case WindowMessage::kKeyUp: return OnKeyUp(window, message);
    case WindowMessage::kMouseDown:
        return OnMouseDown(window, message->param1, message->param2, message->Keys());
    case WindowMessage::kMouseDownR: {
        int32_t x = message->param1, y = message->param2;
        if (!OnMouseDownR(window, x, y, message->Keys())) {
            // Nothing took the press: ask the window (and its parents, slot 3's kContextRequest case) for a context
            // menu at the press in offset coordinates.
            window->AddOffset(&x, &y);
            WindowMessage request{kContextRequest, x, y, window->GetID()};
            window->DoMessage(&request);
        }
        return true;
    }
    case WindowMessage::kMouseUp: return OnMouseUp(window, message->param1, message->param2, message->Keys());
    case WindowMessage::kMouseMove: return OnMouseMove(window, message->param1, message->param2, message->Keys());
    case WindowMessage::kCaptureChanged: return OnCaptureChanged(window, message->param1);
    case WindowMessage::kMouseEnter: return OnMouseEnter(window, message->param1);
    case WindowMessage::kMouseExit: return OnMouseExit(window, message->param1);
    case WindowMessage::kTick: return OnTick(window);
    case kContextRequest:
        if (OnContextRequest(window, message)) return true;
        if (window->IsFlagSet(kKeepContextRequest)) return true;
        return SendMessageToWindow(static_cast<ifaces::cIGZWin *>(window->GetParent()), message);
    case kGenMessage0: return OnGenMessage0(window, message);
    case kGenMessage1: return OnGenMessage1(window, message);
    case kGenMessage2: return message->param1 != 0 && OnGenMessage2(window, message->param1);
    case kGenMessage3: return message->param1 != 0 && OnGenMessage3(window, message->param1);
    case kGenMessage5: return OnGenMessage5(window, message);
    case kGenMessage6: return OnGenMessage6(window, message);
    default: return false;
    }
}

bool cRZWinProc4::HandlesMessage(ifaces::cIGZWin *, uint32_t, uint32_t, uint32_t, uint32_t) { return false; }

bool cRZWinProc4::OnGenMessage5(ifaces::cIGZWin *, WindowMessage *) { return true; }
bool cRZWinProc4::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *) { return true; }
bool cRZWinProc4::OnGenMessage3(ifaces::cIGZWin *, int32_t) { return false; }
bool cRZWinProc4::OnGenMessage2(ifaces::cIGZWin *, int32_t) { return false; }
bool cRZWinProc4::OnGenMessage0(ifaces::cIGZWin *, WindowMessage *) { return true; }
bool cRZWinProc4::OnGenMessage1(ifaces::cIGZWin *, WindowMessage *) { return true; }
bool cRZWinProc4::OnCaptureChanged(ifaces::cIGZWin *, int32_t) { return false; }
bool cRZWinProc4::OnCommand(ifaces::cIGZWin *, WindowMessage *) { return false; }
bool cRZWinProc4::OnContextRequest(ifaces::cIGZWin *, WindowMessage *) { return false; }
bool cRZWinProc4::OnKeyDown(ifaces::cIGZWin *, WindowMessage *) { return false; }
bool cRZWinProc4::OnKeyUp(ifaces::cIGZWin *, WindowMessage *) { return false; }
bool cRZWinProc4::OnMouseDown(ifaces::cIGZWin *, int32_t, int32_t, uint32_t) { return false; }
bool cRZWinProc4::OnMouseDownR(ifaces::cIGZWin *, int32_t, int32_t, uint32_t) { return false; }
bool cRZWinProc4::OnMouseMove(ifaces::cIGZWin *, int32_t, int32_t, uint32_t) { return false; }
bool cRZWinProc4::OnMouseUp(ifaces::cIGZWin *, int32_t, int32_t, uint32_t) { return false; }
bool cRZWinProc4::UnidentifiedSlot21(ifaces::cIGZWin *, int32_t, int32_t, uint32_t) { return false; }
bool cRZWinProc4::OnMouseEnter(ifaces::cIGZWin *, int32_t) { return false; }
bool cRZWinProc4::OnMouseExit(ifaces::cIGZWin *, int32_t) { return false; }
bool cRZWinProc4::OnTick(ifaces::cIGZWin *) { return false; }

bool __cdecl SendMessageToWindow(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!window) return false;
    return window->DoMessage(message);
}

// The hooks' entries: the members, qualified.
cRZWinProc4 *__fastcall cRZWinProc4Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cRZWinProc4::~cRZWinProc4();
    if (flags & 1) ::operator delete(self, sizeof(cRZWinProc4));
    return self;
}

uint32_t __fastcall cRZWinProc4Adapters::Release(Self *self) { return self->cRZWinProc4::Release(); }

bool __fastcall cRZWinProc4Adapters::DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window,
                                                      WindowMessage *message)
{
    return self->cRZWinProc4::DoWinProcMessage(window, message);
}
