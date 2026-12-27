#pragma once
// cTSUIKeyboardAndMouseRouter: the message filter the game's panel window procedures (cTSWinProcLivePanel,
// cTSWinProcPIP, cTSWinProcUCP and the other panels' vf6) hang on their window so key presses and releases go to
// one message target, and a window's mouse enter and leave go to the target the window carries as its user data.
// 0x10 bytes: +0 cRZRefCount (game vtable 0xdf637c: the deleting destructor 0x7418ef, then cRZRefCount's slots), +8
// cIGZWinMessageFilter (0xdf6394: QueryInterface, AddRef and Release through the +0 base, FilterMessage), +0xc the
// target (not counted; the panels' code stores it directly).
//
// The constructor 0x741818 has ten callers, all panels' original code (`new 0x10`, then the constructor), so it is
// hooked to a placement adapter, and so is Attach, which they call next; the slots and the destructor 0x741896 are
// reached through our vtables only and are trapped under that hook.
#include "gz/cIGZMessageTarget.h"
#include "rz/cRZRefCount.h"
#include "ui/cIGZWinMessageFilter.h"

#include <cstddef>
#include <cstdint>

class cTSUIKeyboardAndMouseRouter : public cRZRefCount, public cIGZWinMessageFilter {
public:
    static constexpr uint32_t kRefCountVTable = 0xdf637c;
    static constexpr uint32_t kFilterVTable = 0xdf6394;
    static constexpr uint32_t kSize = 0x10;

    cTSUIKeyboardAndMouseRouter() : mTarget(nullptr) {} // 0x741818
    ~cTSUIKeyboardAndMouseRouter() override = default;  // 0x741896; deleting slot 0 of +0, 0x7418ef

    // slot 0 of +8, 0x743f38: ids 1 and 0xc6ae7085 answer the filter face (counted); anything else clears out and
    // answers false.
    bool QueryInterface(uint32_t riid, void **out) override;
    uint32_t AddRef() override { return cRZRefCount::AddRef(); }   // slots 1 and 2 of +8 forward to the +0 base's
    uint32_t Release() override { return cRZRefCount::Release(); }
    // slot 3 of +8, 0x742b78 (ret 8): key presses and releases (5 and 6) go to the target and its answer is the
    // answer; the mouse entering and leaving (0x13 and 0x14) tell the window's user data a command (3, 0x1000 for
    // entering and 0x2000 for leaving, the window's id); never consumed. Everything else is left alone.
    bool FilterMessage(ifaces::cIGZWin *window, WindowMessage *message) override;

    // 0x741eff: takes the messages of `window`, unless it is the target itself, and of every window in it.
    void Attach(ifaces::cIGZWin *window);

    cIGZMessageTarget *mTarget; // +0xc
};
static_assert(sizeof(cTSUIKeyboardAndMouseRouter) == cTSUIKeyboardAndMouseRouter::kSize, "router size");
static_assert(offsetof(cTSUIKeyboardAndMouseRouter, mTarget) == 0xc, "router layout");

struct cTSUIKeyboardAndMouseRouterAdapters {
    static cTSUIKeyboardAndMouseRouter *__fastcall Construct(void *memory); // 0x741818
};
