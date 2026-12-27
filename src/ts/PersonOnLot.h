#pragma once
#include <cstdint>

namespace ifaces {
class cITSPerson;
}

// Questions about a Sim that scripts and dialogs know by its neighbour id. RVAs are 1.18.0.187.

// 0x54a160: the person of this neighbour on the running lot; null when the neighbour is unknown or not there.
ifaces::cITSPerson *__cdecl FindPersonOnLot(int32_t neighborId);

// 0x54b420: whether the person is a witch (a bit of person data 0x54); false for null.
bool __cdecl IsWitch(ifaces::cITSPerson *person);
