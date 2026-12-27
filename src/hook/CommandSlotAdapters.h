#pragma once
// Hook entry points for slots 4-6 and 9 of the commands that are real classes (this in ecx, a dummy edx): qualified calls, so
// an adapter never dispatches through the object's table (the game's objects carry the game's tables, whose slots are
// these hooks).
#include <cstdint>

#include "gz/cICommand.h"

struct CommandSlotAdapters {
    template <class C> static void __fastcall Execute(C *self, int, nGZCommandParser::cIArguments *args)
    {
        [[msvc::forceinline_calls]] self->C::Execute(args);
    }
    template <class C> static const char *__fastcall GetName(C *self, int)
    {
        [[msvc::forceinline_calls]] return self->C::GetName();
    }
    template <class C> static const char *__fastcall GetHelp(C *self, int, uint32_t index)
    {
        [[msvc::forceinline_calls]] return self->C::GetHelp(index);
    }
    // Slot 9 of a block command.
    template <class C> static void __fastcall EndBlock(C *self, int)
    {
        [[msvc::forceinline_calls]] self->C::EndBlock();
    }
};
