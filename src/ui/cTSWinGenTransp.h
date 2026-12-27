#pragma once
#include <cstddef>
#include <cstdint>

#include "game/owned.h"
#include "ui/cGZWinGen.h"

// cTSWinGenTransp (RVAs 1.18.0.187, COM class 0x49495e7f): the general-purpose window that takes hits only through its
// children. It adds no fields to cGZWinGen; where a child that accepts the mouse is under the point it counts as opaque,
// anywhere else as transparent, so clicks beside the children reach what lies behind the window.
//
// Faces (RTTI order): cGZWin at +0 (vtable 0xde3704, 174 slots), cIGZWinGen at +0xf8 (vtable 0xde39c0, 32 slots). Size
// 0x144 (deleting destructor 0x62a306 frees 0x144). The factory is the only code that builds one.
class cTSWinGenTransp : public cGZWinGen {
public:
    static constexpr uint32_t kVTable = 0xde3704;    // cGZWin face (+0)
    static constexpr uint32_t kGenVTable = 0xde39c0; // cIGZWinGen face (+0xf8)
    static const void *OwnVTable();
    static const void *OwnGenVTable();

    cTSWinGenTransp();                    // 0x62a298
    ~cTSWinGenTransp() noexcept override; // 0x62a2cf (deleting: slot 170, 0x62a306)
    cTSWinGenTransp(const cTSWinGenTransp &) = delete;
    cTSWinGenTransp &operator=(const cTSWinGenTransp &) = delete;

    static cIGZWinGen *__cdecl Create(); // 0x62a36b: the COM director's factory, a new window's cIGZWinGen face

    // Slot 171, 0x62a427: (x, y) in window coordinates; false where a visible child that takes the mouse is hit.
    bool IsBufferPixelTransparent(int32_t x, int32_t y) override;
};
static_assert(sizeof(cTSWinGenTransp) == 0x144, "cTSWinGenTransp is 0x144 bytes");

extern "C" const OwnedVTable ts2_cTSWinGenTransp_vftable;
extern "C" const OwnedVTable ts2_cTSWinGenTransp_cIGZWinGen_vftable;
inline const void *cTSWinGenTransp::OwnVTable() { return &ts2_cTSWinGenTransp_vftable; }
inline const void *cTSWinGenTransp::OwnGenVTable() { return &ts2_cTSWinGenTransp_cIGZWinGen_vftable; }
