// cTSUIKeyboardAndMouseRouter (src/ui/cTSUIKeyboardAndMouseRouter.h). The game built this code with /O1 (the 0x74* UI
// objects); so does ours.
#include "ui/cTSUIKeyboardAndMouseRouter.h"

#include "game/vtable.h" // As
#include "gz/cIGZWin.h"
#include "ifaces/cIGZWin.h"

#include <bit>
#include <new>

namespace {

constexpr uint32_t kUnknownIid = 1;
// What the user data is told (a command message, param1 the direction, param2 the window's id).
constexpr uint32_t kEnterCommand = 0x1000;
constexpr uint32_t kLeaveCommand = 0x2000;

// The filter is handed the window as its generated view; the hand-written interface is the same object.
cIGZWin *Win(ifaces::cIGZWin *window) { return reinterpret_cast<cIGZWin *>(window); }

// 0x741f3e: Attach's visitor.
bool AttachToChild(cIGZWin *, uint32_t, void *child, void *router)
{
    static_cast<cTSUIKeyboardAndMouseRouter *>(router)->Attach(static_cast<ifaces::cIGZWin *>(child));
    return true;
}

} // namespace

bool cTSUIKeyboardAndMouseRouter::QueryInterface(uint32_t riid, void **out)
{
    if (riid != kUnknownIid && riid != cIGZWinMessageFilter::kIid) {
        *out = nullptr;
        return false;
    }
    *out = static_cast<cIGZWinMessageFilter *>(this);
    AddRef();
    return true;
}

bool cTSUIKeyboardAndMouseRouter::FilterMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    switch (message->id) {
    case WindowMessage::kKeyDown:
    case WindowMessage::kKeyUp:
        return mTarget->DoMessage(AsTargetMessage(message));
    case WindowMessage::kMouseEnter:
    case WindowMessage::kMouseExit: {
        cIGZWin *const win = Win(window);
        WindowMessage command;
        command.id = WindowMessage::kCommand;
        command.param1 = static_cast<int32_t>(message->id == WindowMessage::kMouseEnter ? kEnterCommand : kLeaveCommand);
        command.param2 = static_cast<int32_t>(win->GetID());
        command.param3 = 0;
        // The window's user data is the object to tell; the original does not check that there is one.
        std::bit_cast<cIGZMessageTarget *>(win->GetUserData())->DoMessage(AsTargetMessage(&command));
        return false;
    }
    default:
        return false;
    }
}

void cTSUIKeyboardAndMouseRouter::Attach(ifaces::cIGZWin *window)
{
    constexpr uint32_t kAnyWindow = 0x22ba0121;
    cIGZWin *const win = Win(window);
    if (As<cIGZMessageTarget>(win) != mTarget)
        win->AddMessageHook(As<ifaces::cIGZWinMessageFilter>(static_cast<cIGZWinMessageFilter *>(this)));
    win->VisitChildren(kAnyWindow, &AttachToChild, this);
}

cTSUIKeyboardAndMouseRouter *__fastcall cTSUIKeyboardAndMouseRouterAdapters::Construct(void *memory)
{
    return ::new (memory) cTSUIKeyboardAndMouseRouter();
}
