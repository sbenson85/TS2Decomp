#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>

#include "gz/cGZAny.h" // GZStringSet
#include "vt_pairs.h"

// An 8-byte cIGZAny value as the game's code builds it inline (src/gz/cGZAny.h): a vtable word (usually one of the
// image's: GameAddress(gzany::k*VTable)) and one payload dword (AnyBoolean: the low byte; AnyString: its
// cIGZString*; AnyAny: the held clone). The tests' way to hand the original code a value of a chosen type and bytes.
struct InlineAny {
    const void *mVTable; // +0
    union {
        uint32_t mValue; // +4
        void *mHeld;     // +4
    };
};
static_assert(sizeof(InlineAny) == 8);

// An AnyStringSet as the game's code builds it (gz::AnyStringSet's 0x24 bytes): a vtable word (usually
// GameAddress(gzany::kStringSetVTable)) and the set, built and destroyed in place (GZStringSetOps or placement new).
struct InlineAnyStringSet {
    const void *mVTable; // +0
    GZStringSet mSet;    // +4
};
static_assert(sizeof(InlineAnyStringSet) == sizeof(gz::AnyStringSet));
static_assert(offsetof(InlineAnyStringSet, mSet) == offsetof(gz::AnyStringSet, mSet));

// The value a property entry (cGZPropertyEntry, src/gz/cGZPropertySet.h) holds inline, as its two words. Values our
// code stored carry our class's vtable: that word is read back as the game's (vtable pairs, tests/vt_pairs.cpp), so
// the two sides of a test compare as one.
template <class Entry> InlineAny InlineValue(const Entry &entry)
{
    static_assert(sizeof(entry.mValue) == sizeof(InlineAny));
    InlineAny value;
    std::memcpy(&value, entry.mValue, sizeof(value));
    value.mVTable = vtpair::ToGamePtr(value.mVTable);
    return value;
}
