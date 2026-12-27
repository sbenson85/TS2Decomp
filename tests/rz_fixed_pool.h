#pragma once
// fakes: the game's 12-byte fixed-size pool (cRZFastFixedAllocator2Common) as the image lays it, for tests that hand
// the original and our adapters (RZFixedAllocatorBase, RZFastFixedAllocatorN) a pool with a fake vtable.
#include "rz/RZFixedAllocator.h"

struct GamePool {
    void *const *vtable = nullptr; // +0: a fake table (the slots the code under test calls)
    RZFixedPage *mCurrent = nullptr; // +4
    RZFixedPage *mFull = nullptr;    // +8

    // The same address as our handle, the view the adapters are members of.
    template <class View = RZFixedAllocatorBase> View *As() { return reinterpret_cast<View *>(this); }
};
static_assert(sizeof(GamePool) == sizeof(rz::cRZFastFixedAllocator2Common), "GamePool: the pool's 12 bytes");
