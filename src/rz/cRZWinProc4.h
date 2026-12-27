#pragma once
#include "game/owned.h"
#include "gz/cIGZWinProc.h"

#include <cstdint>

// cRZWinProc4 (0x8 bytes, the game's vtable 0xe89534, 25 slots; RVAs 1.18.0.187): the reference-counted window
// procedure the cTSWinProc* family derives from. DoWinProcMessage (slot 3) hands each message it knows to a handler
// slot (6 to 24); the handlers here answer only (true for slots 6, 7, 10 and 11, false for the rest), the derived
// classes override them, and their own slot 3 falls back to this one. A right press no handler takes becomes a context
// request (kContextRequest) sent to the window; a context request no handler takes goes to the window's parent unless
// the window has flag 0x1000.
//
// A real class (lane 261204i): the game's table and ours are a vtable pair to the differential tests
// (tests/vt_pairs.h);
// the constructor and destructor RVAs are hooked to ours by C names (below), the other slot RVAs to cRZWinProc4Adapters
// and QueryInterface to qi::WinProc4QueryInterface (rz/QueryInterfaces.h, the derived classes' fall-through). AddRef
// (slot 1, shared 0x148fb0), slot 4 and slots 6 to 24 are folded with other classes' bodies: ours in our table, never
// hooked. No hand-built class embeds this one: the derived classes are the game's.
class cRZWinProc4 : public cIGZWinProc {
public:
    static constexpr uint32_t kVTable = 0xe89534; // the game's
    static const void *OwnVTable();                // ours: the word our constructor stores

    // The cGZWinGen messages (0xa2bf8ad0 + n; what they mean is not known) and the request a right press no handler
    // takes becomes (our name): param1 and param2 the press in the window's offset coordinates (AddOffset), param3 the
    // window's id.
    static constexpr uint32_t kGenMessage0 = 0xa2bf8ad0, kGenMessage1 = 0xa2bf8ad1, kGenMessage2 = 0xa2bf8ad2,
                              kGenMessage3 = 0xa2bf8ad3, kGenMessage5 = 0xa2bf8ad5, kGenMessage6 = 0xa2bf8ad6;
    static constexpr uint32_t kContextRequest = 0x67d46195;
    static constexpr uint32_t kKeepContextRequest = 0x1000; // the window flag that stops it at the window

    cRZWinProc4();           // 0xb6d920
    virtual ~cRZWinProc4();  // slot 5 (the deleting destructor 0xb6d940); the destructor 0xb6d930 stores the vtable
    cRZWinProc4(const cRZWinProc4 &) = delete;
    cRZWinProc4 &operator=(const cRZWinProc4 &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0xb6e020: ids 1 and kIid (no null check for 1)
    uint32_t AddRef() override;                              // slot 1 (shared 0x148fb0)
    uint32_t Release() override;                             // slot 2, 0xb6e050: deletes this at a count of 0
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0xb6dbc0
    bool HandlesMessage(ifaces::cIGZWin *, uint32_t id, uint32_t, uint32_t, uint32_t) override; // slot 4 (shared): false

    // The handlers (shared bodies in the game), by the message slot 3 gives them.
    virtual bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message);        // 6: true
    virtual bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message);        // 7: true
    virtual bool OnGenMessage3(ifaces::cIGZWin *window, int32_t param1);                // 8: false (param1 not 0)
    virtual bool OnGenMessage2(ifaces::cIGZWin *window, int32_t param1);                // 9: false (param1 not 0)
    virtual bool OnGenMessage0(ifaces::cIGZWin *window, WindowMessage *message);        // 10: true
    virtual bool OnGenMessage1(ifaces::cIGZWin *window, WindowMessage *message);        // 11: true
    virtual bool OnCaptureChanged(ifaces::cIGZWin *window, int32_t oldCapture);             // 12: false
    virtual bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message);            // 13: false
    virtual bool OnContextRequest(ifaces::cIGZWin *window, WindowMessage *message);     // 14: false
    virtual bool OnKeyDown(ifaces::cIGZWin *window, WindowMessage *message);            // 15: false
    virtual bool OnKeyUp(ifaces::cIGZWin *window, WindowMessage *message);              // 16: false
    virtual bool OnMouseDown(ifaces::cIGZWin *window, int32_t x, int32_t y, uint32_t keys);  // 17: false
    virtual bool OnMouseDownR(ifaces::cIGZWin *window, int32_t x, int32_t y, uint32_t keys); // 18: false
    virtual bool OnMouseMove(ifaces::cIGZWin *window, int32_t x, int32_t y, uint32_t keys);  // 19: false
    virtual bool OnMouseUp(ifaces::cIGZWin *window, int32_t x, int32_t y, uint32_t keys);    // 20: false
    // Slot 21 answers false and nothing calls it (the message switch in cRZWinProc4.cpp does not); the arguments are
    // shaped like the neighbouring mouse slots'.
    virtual bool UnidentifiedSlot21(ifaces::cIGZWin *window, int32_t x, int32_t y, uint32_t keys); // 21: false
    virtual bool OnMouseEnter(ifaces::cIGZWin *window, int32_t param1);                 // 22: false
    virtual bool OnMouseExit(ifaces::cIGZWin *window, int32_t param1);                  // 23: false
    virtual bool OnTick(ifaces::cIGZWin *window);                                       // 24: false

    uint32_t mRefCount = 0; // +4
};
static_assert(sizeof(cRZWinProc4) == 8, "cRZWinProc4: vtable, count");

// 0xb6e1d0 (cdecl): the window's DoMessage (slot 3) with the message, false without a window.
bool __cdecl SendMessageToWindow(ifaces::cIGZWin *window, WindowMessage *message);

// The constructor and destructor as C names for their hook rows (`??0` / `??1`, cRZWinProc4.cpp, /alternatename).
extern "C" const uint8_t cRZWinProc4_Constructor; // 0xb6d920
extern "C" const uint8_t cRZWinProc4_Destructor;  // 0xb6d930

// The game's slot RVAs (src/hook/tables/cRZWinProc4.cpp): `this` in ecx (a game-built derived object or ours), each
// running the member qualified; the calls inside stay virtual, as the original's.
struct cRZWinProc4Adapters {
    using Self = cRZWinProc4;
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags); // 0xb6d940
    static uint32_t __fastcall Release(Self *self);                                // 0xb6e050
    static bool __fastcall DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window,
                                            WindowMessage *message); // 0xb6dbc0
};

// Our vtable's address as a link-time constant: a name for `??_7cRZWinProc4@@6B@` (cRZWinProc4.cpp).
extern "C" const OwnedVTable ts2_cRZWinProc4_vftable;
inline const void *cRZWinProc4::OwnVTable() { return &ts2_cRZWinProc4_vftable; }
