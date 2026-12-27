#pragma once

#include <cstdint>

// Reimplementations of the unnamed utility functions in the UtilitiesB group.

// A 32-bit index slot that reads "none" as -1 (the word at +0x34 of the lighting node, +4 of the composition
// tree node, and others; 72 callers construct one this way).
struct InvalidIndex {
    int32_t mIndex;

    // 0x18bf80 (__thiscall, no arguments, plain ret): stores -1 in the word and returns the slot.
    InvalidIndex *SetInvalid();
};
static_assert(sizeof(InvalidIndex) == 4, "one 32-bit word");
