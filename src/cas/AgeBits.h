#pragma once
#include <cstdint>

// The CAS age index -> age bit helper (lane 261126f). A free function the CAS body part system, the CAS system's new-sim
// job and cObject's outfit message (0x267ee0) call. RVAs 1.18.0.187.

// 0x267350 (__cdecl, one argument): the bit of an age index, through a four-entry jump table: 0 -> 1, 1 -> 2, 2 -> 4,
// 3 -> 8; anything else (compared unsigned, so negatives too) -> 1.
uint32_t __cdecl AgeIndexBit(uint32_t ageIndex);

// 0xb5b660 (__cdecl, one argument): maps low-byte age flags to an age code (priority order: 0x20 -> 5, 0x01 -> 0,
// 0x02 -> 1, 0x04 -> 2, 0x40 -> 7, 0x08 -> 3, 0x10 -> 4, otherwise 3).
uint32_t __cdecl AgeFlagsToCode(uint32_t ageFlags);

// 0x701be0 (__cdecl, one argument): maps gender flags to a gender code (low bit: flags & 1).
uint32_t __cdecl GenderFlagsToCode(uint32_t genderFlags);

// 0xb5b700 (__cdecl, one argument): maps a 4-bit age or species flag mask to an index (priority order: 0x01 -> 0,
// 0x02 -> 1, 0x04 -> 2, 0x08 -> 3, otherwise 0). Shared by CAS age mapping (cTSCASBodyPartSystem::SetAge) and
// outfit species mapping (cTSWinSimView::SetOutfit).
uint32_t __cdecl SpeciesFlagsToCode(uint32_t flags);
