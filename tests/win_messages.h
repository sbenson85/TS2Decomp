#pragma once
// win_messages: a window manager that knows its windows, windows that hear messages and windows that can become a child.
// fakes: cIGZWinMgr, cIGZWin
//
// A drawfx fake answers 0 from every slot nobody programmed. For the window manager's slot 22 (IsWindowRegistered) that
// answer is not neutral: cGZWin::SendMessageStruct (0x9328ab) then delivers nothing and cGZWin::InsertChild (0x9334c2)
// takes nothing in, on both sides alike, so a test compares two early returns and passes whatever the notification says.
// A test of a window with a cGZWin's own SendWindowMessage / InsertChild (no fake embedded over the window's vtable) needs:
//
//   winmsg::Know(manager, {&owner, &childWindow});   // slot 22: these windows are registered, no others (null neither)
//   winmsg::Listen(owner);                           // slot 3: notes the message itself, not only where it lies
//   winmsg::Adoptable(childWindow, oldParent);       // slots 4, 5, 11, 12, 82, 86: InsertChild takes it in
//   winmsg::DestroysWindows(manager);                // slot 21: the parent lets the window go, as the real manager has it
//
// and an assertion that the original got there, before the two sides are compared:
//
//   if (!winmsg::Heard(original, owner, {WindowMessage::kCommand, kNotifyTextChanged, id, 0})) ctx.Fail(...);
#include "drawfx.h"
#include "gz/cGZWin.h"

#include <algorithm>
#include <cstring>
#include <initializer_list>
#include <vector>

namespace winmsg {

using drawfx::Fake;
using drawfx::P;

// ---- messages ----

constexpr const char *kHeard = "heard";

// Notes what a window is told: the window, the message's id and its three parameters. The first parameter of the messages
// named in kObjectIds is an object (noted as a pointer); every other word is data. Call it from a test's own handler to
// note more at that moment.
template <uint32_t... kObjectIds> void NoteMessage(const Fake &window, const WindowMessage &message)
{
    const bool aboutObject = ((message.id == kObjectIds) || ...);
    const uint32_t first = uint32_t(message.param1);
    drawfx::Note(kHeard, {window.id, message.id, aboutObject ? drawfx::Ptr(first) : first, uint32_t(message.param2),
                          message.param3});
}

// cIGZWin slot 3 (DoMessage): notes the message and answers what the test programmed (window.Returns(3, ...)).
template <uint32_t... kObjectIds> uint32_t Hear(Fake &window, const uint32_t *a)
{
    NoteMessage<kObjectIds...>(window, *reinterpret_cast<const WindowMessage *>(uintptr_t(a[0])));
    return window.ret[3];
}

template <uint32_t... kObjectIds> void Listen(Fake &window, uint32_t answer = 1)
{
    window.On(3, &Hear<kObjectIds...>);
    window.Returns(3, answer);
}

struct Expected {
    uint32_t id, param1, param2, param3;
};
// How often the window heard exactly this message in a side's log (param1 as NoteMessage has it: drawfx::Ptr's record for
// an object, taken while the side's fakes are still registered).
inline unsigned Heard(const drawfx::Log &log, uint32_t windowId, const Expected &message)
{
    const uint32_t words[] = {windowId, message.id, message.param1, message.param2, message.param3};
    return unsigned(std::ranges::count_if(log, [&](const drawfx::Call &call) {
        return std::strcmp(call.note, kHeard) == 0 && std::ranges::equal(call.words, words);
    }));
}
// How often the window heard any message of this id.
inline unsigned HeardId(const drawfx::Log &log, uint32_t windowId, uint32_t id)
{
    return unsigned(std::ranges::count_if(log, [&](const drawfx::Call &call) {
        return std::strcmp(call.note, kHeard) == 0 && call.words[0] == windowId && call.words[1] == id;
    }));
}

// ---- registration ----

inline std::vector<uint32_t> gKnown; // the registered windows

// cIGZWinMgr slot 22 (cGZWinMgrBase::IsWindowRegistered 0x9737bf looks the window up; null is none).
inline uint32_t IsWindowRegistered(Fake &, const uint32_t *a)
{
    return a[0] && std::ranges::find(gKnown, a[0]) != gKnown.end();
}

// The manager knows these windows from here on, and no others.
inline void Know(Fake &manager, std::initializer_list<const void *> windows)
{
    difftest::NotCounted bookkeeping;
    gKnown.clear();
    for (const void *window : windows) gKnown.push_back(P(window));
    manager.On(22, &IsWindowRegistered);
}

// ---- children ----

// A window InsertChild can take in: it keeps its parent (value[0]) and flags (value[1]); SetParent and Activate answer what
// the test programs (1 unless it says otherwise). It is visible and draws into its own buffer: its parent turns the chain of
// such a child on and off through slot 113, where the children of any other it walks itself (cGZWin::SetActiveInChildren
// 0x9335b5 reads the child's +0x54, which a fake has not).
inline void Adoptable(Fake &window, const void *parent = nullptr, uint32_t flags = cGZWin::kFlagOwnBuffer | cGZWin::kFlagVisible)
{
    window.value[0] = P(parent);
    window.value[1] = flags;
    window.Returns(4, 1u); // Activate
    window.Returns(5, 1u); // Teardown
    window.On(11, [](Fake &f, const uint32_t *) { return f.value[0]; }); // GetParent
    window.Settle<12, 1>("a"); // SetParent: ret 4 (cGZWin 0x932ff7)
    window.Returns(12, 1u);
    window.On(12, [](Fake &f, const uint32_t *a) {
        if (f.ret[12]) f.value[0] = a[0];
        return f.ret[12];
    });
    window.On(82, [](Fake &f, const uint32_t *a) { return uint32_t((f.value[1] & a[0]) != 0); }); // IsFlagSet
    window.On(86, [](Fake &f, const uint32_t *) { return f.value[1] & cGZWin::kFlagVisible; });      // IsVisible
}

// cIGZWinMgr slot 21, for the Adoptable windows (cGZWinMgrBase::DestroyWindowNow 0x972edd): a registered window with a
// registered parent is the parent's to remove and destroy, which comes back here once the window has no parent: torn down.
inline uint32_t DestroyWindow(Fake &manager, const uint32_t *a)
{
    if (!IsWindowRegistered(manager, a)) return 0;
    auto *const window = reinterpret_cast<cIGZWin *>(uintptr_t(a[0]));
    const uint32_t parent = reinterpret_cast<Fake *>(uintptr_t(a[0]))->value[0];
    if (!IsWindowRegistered(manager, &parent)) {
        window->AddRef();
        window->Teardown();
        window->Release();
        return 1;
    }
    return reinterpret_cast<cIGZWin *>(uintptr_t(parent))->RemoveAndDestroyChild(reinterpret_cast<ifaces::cIGZWin *>(window));
}
inline void DestroysWindows(Fake &manager) { manager.On(21, &DestroyWindow); }

} // namespace winmsg
