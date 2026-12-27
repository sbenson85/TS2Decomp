#pragma once
#include "rz/GameAllocator.h" // GZServiceAllocator

#include <cstdint>
#include <vector>

// What a shop's own object and its wage dialog look up. RVAs are 1.18.0.187.

using WageFactors = std::vector<float, GZServiceAllocator<float>>;

// 0x54a860 (__cdecl): the neighbour who owns the lot; 0 without one (or without a neighbourhood).
int32_t __cdecl OwnerOfLot(int32_t lotNumber);

// 0x54d4b0 (__cdecl): what each wage level pays, as a part of the fair wage: the behaviour constants 0x15f, in percent, of
// the lot's global simulation object. False, *out left alone, without them.
bool __cdecl GetWageFactors(WageFactors *out);
