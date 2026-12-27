#pragma once
#include <cstdint>

class cITSNeighbor;
namespace ifaces {
class cTSObject;
}

// Lookups of a neighbour, and of the object of a Sim on the lot, through the game's globals. All answer null when the
// globals, the neighbour manager (the object table) or what is asked for is missing; the answer is uncounted. RVAs are
// 1.18.0.187.

// 0x549f80 (__cdecl): the neighbour with this person data id.
cITSNeighbor *__cdecl NeighborOfPersonData(uint32_t personDataId);

// 0x549fb0 (__cdecl): the neighbour with this neighbour id.
cITSNeighbor *__cdecl NeighborById(int32_t neighborId);

// 0x54a130 (__cdecl): the object, on this lot, of the Sim with this person data id.
ifaces::cTSObject *__cdecl SimObjectOfPersonData(uint32_t personDataId);
