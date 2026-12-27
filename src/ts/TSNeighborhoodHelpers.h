#pragma once
#include "gz/cIGZUnknown.h"
#include "ts/cTSBusinessInfo.h" // the one cITSBusinessInfo (GetLotBusinessInfo hands out slot 16/29/30 users)
#include "rz/GameAllocator.h" // GZServiceAllocator

#include <cstdint>
#include <functional>
#include <set>

class cIGZPersistDBSegment;

// Known object-id set used by cTSNeighborhood::ValidateInventories and RemoveUnknownGroupResources.
// Element comparison in RemoveUnknownGroupResources (0x4eab86) is signed (jl).
using KnownResourceIds = std::set<int32_t, std::less<int32_t>, GZServiceAllocator<int32_t>>;

// Neighbourhood load-stack leaf helpers (lane 261216l; RVAs 1.18.0.187).

// 0x4a5570 (__cdecl): removes `neighborhoodName` from the visited-neighbourhoods hash map stored
// under `listName` in the options property set service (0x0ac1887e / 0x4bb0d269). Returns true if removed.
bool __cdecl ForgetVisitedNeighborhood(const char *listName, const char *neighborhoodName);

// 0x4eaa70 (__cdecl): removes resource records of types 0xaf74f8cd, 0xaf74f8e0, or 0x4f6fd33d whose
// instance id is not present in `known` from `segment` (or the segment owning group `group` / type
// 0x0f9f0c21 when `segment` is null), flushes the segment, and returns the number of deleted records.
int32_t __cdecl RemoveUnknownGroupResources(KnownResourceIds *known, uint32_t group, cIGZPersistDBSegment *segment);

// 0x54c930 (__cdecl): resolves `lotNumber` via TSGlobals()->GetUnidentified34() and fetches its
// cITSBusinessInfo (type 0x104f6a6e, IID 0x104f6a72) from the business persist context (0xd0590041).
bool __cdecl GetLotBusinessInfo(cITSBusinessInfo **out, uint32_t lotNumber);

// 0x54c810 (__cdecl): what part of its price a business pays for its stock: 1 less the discount in percent that the
// behaviour constants 0x159 hold; 1 without them.
float __cdecl WholesaleFactor();
// 0x54c8f0 (__cdecl): that part of the price, to the nearest whole; at least 1.
int32_t __cdecl WholesalePrice(int32_t price);
// 0x54ccb0 (__cdecl): the price times the factor in the summary of the current lot's business (1 without one), to the
// nearest whole; at least 1.
int32_t __cdecl PriceForLotBusiness(int32_t price);

// 0x54ca20 (__cdecl): computes the business value contribution for `lotNumber` using tuning floats
// 4 and 5 from SimServiceC::GetTuning(). Clamps negative results to 0 and releases the info object.
int32_t __cdecl ComputeBusinessLotValue(int32_t lotNumber);
