#pragma once
#include <cstdint>

class cITSObject;

// 0x54aab0 (__cdecl): the object of the running lot with this id, or null. Next to PersonDataOf (src/ts/NeighborQueries.h).
// The globals and the object table are used unchecked, as in the original.
cITSObject *__cdecl ObjectOf(int32_t objectId);
