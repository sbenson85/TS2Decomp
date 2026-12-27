#pragma once
#include "rz/GameAllocator.h"
#include "rz/cRZString.h"

#include <vector>

namespace nTSCASCore {

// The list of names that Create-a-Sim's classes hand to each other: the body part system fills it, the outfit keeps it and
// a Sim's DNA stores it and gives it back. Whoever holds the list last frees it, so all of them must agree on the
// allocator, and they do: its push_back 0x3a05e0 grows it (0x38c670) with a block from the allocator service (0x194c80:
// slot 3 of the cached service 0x10c95d4) and gives the old one back to it (0x3a00e0, 0x197100: slot 4).
using NameVector = std::vector<cRZString, GZServiceAllocator<cRZString>>;
static_assert(sizeof(NameVector) == 0xc, "MSVC 14.40 vector");

} // namespace nTSCASCore
