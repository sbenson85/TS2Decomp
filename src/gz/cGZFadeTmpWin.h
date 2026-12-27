#pragma once
#include <cstdint>

#include "game/vtable.h"
#include "gz/cGZWin.h"

// cGZFadeTmpWin: the stand-in window a hidden window hands its buffer to so the picture can fade out where the
// window was (cGZWin::SetActiveChain makes it, BeginFadeFrom takes the source's place and buffer). It is a timer
// window: each tick it checks the fade and, once done, asks the manager to destroy it. It marks itself with the
// no-fade-out property so hiding it never starts another fade. Adds no members (0xf8 bytes, as cGZWin); its vtable
// is 0xe5320c (173 slots, cGZWin's but for slot 164).
class cGZFadeTmpWin : public cGZWin {
public:
    static constexpr uint32_t kVTable = 0xe5320c;
    static const void *OwnVTable(); // ours: the word our constructor stores

    cGZFadeTmpWin(); // 0x92fda9

    bool OnTick(uint32_t time) override; // slot 164, 0x930f46
};

static_assert(sizeof(cGZFadeTmpWin) == 0xf8, "cGZFadeTmpWin adds nothing to cGZWin");

extern "C" const OwnedVTable ts2_cGZFadeTmpWin_vftable;
inline const void *cGZFadeTmpWin::OwnVTable() { return &ts2_cGZFadeTmpWin_vftable; }

// Entry points at the original RVAs (src/hook/tables/cGZWin.cpp). Slot 170, the deleting destructor, is cGZWin's
// 0x93016d in the game's table and the compiler's in ours (tests/gz_win_lifecycle.cpp compares the two).
struct cGZFadeTmpWinAdapters {
    static cGZFadeTmpWin *__fastcall Construct(void *memory, void *edx);              // 0x92fda9
    static bool __fastcall OnTick(cGZFadeTmpWin *self, void *edx, uint32_t time);     // 0x930f46
};
