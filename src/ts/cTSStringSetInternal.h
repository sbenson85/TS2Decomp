#pragma once
// Shared internal helpers for cTSStringSet TUs (cTSStringSetEdit.cpp, cTSStringSetLoad.cpp, cTSStringSetRead.cpp).
#include "gz/cIGZUnknown.h"
#include "ts/cTSStringSet.h"

#include <cstdint>

extern "C" signed char ts2_rva_ff275c; // owned by cTSStringSetLoad.cpp

namespace tsstringset_detail {

inline signed char &CurrentLanguageCache() { return ts2_rva_ff275c; }

constexpr uint32_t kSegmentKind = 0x656b8f0c; // what FindSegment is asked for

// A string living on the stack: the game's cRZString, constructed, and destroyed with its std::string.
struct TempString : cRZString {
    TempString() { Construct(); }
    TempString(const TempString &) = delete;
    TempString &operator=(const TempString &) = delete;
};

// A held COM reference (the original's smart pointers): released through slot 2 when it goes out of scope.
struct Ref {
    void *object = nullptr;
    Ref() = default;
    Ref(const Ref &) = delete;
    Ref &operator=(const Ref &) = delete;
    ~Ref()
    {
        if (object) static_cast<cIGZUnknown *>(object)->Release();
    }
};

} // namespace tsstringset_detail
