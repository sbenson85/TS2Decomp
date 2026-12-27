#pragma once
// The render states' hook entry points (this in ecx, a dummy edx): qualified calls, so an adapter never dispatches
// through the object's table (the game's objects carry the game's tables, whose slots are these hooks).
#include <new>

#include "gz/RenderStates.h"

namespace nGZGraphic4 {

struct RenderStateAdapters {
    // Slot 0: the folded deleting destructors, one per state size (State is a class of that size).
    template <class State> static cStateHeader *__fastcall DeletingDestructor(State *self, int, uint32_t flags)
    {
        self->cStateHeader::~cStateHeader();
        if (flags & 1) ::operator delete(self, sizeof(State));
        return static_cast<cStateHeader *>(self);
    }

    // Slot 1.
    template <class State> static void __fastcall CloneInto(const State *self, int, void *dest)
    {
        [[msvc::forceinline_calls]] self->State::CloneInto(dest);
    }

    // The out-of-line copy constructors (this = the destination, returns it).
    template <class State> static State *__fastcall Copy(void *self, int, const State &other)
    {
        return ::new (self) State(other);
    }
};

} // namespace nGZGraphic4
