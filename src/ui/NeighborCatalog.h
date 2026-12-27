#pragma once
#include <cstdint>

class cIGZString;
class cITSNeighbor;

// What the pet dialogs ask about a neighbour, by its person data (its object definition). RVAs are 1.18.0.187.

// 0x54a640 (__cdecl): the first name, as in the catalog. False for null and for a neighbour without one.
bool __cdecl GetNeighborName(cITSNeighbor *neighbor, cIGZString *name);

// 0x54b730 (__cdecl): gives it another first name. False for null and for a neighbour without catalog texts.
bool __cdecl SetNeighborName(cITSNeighbor *neighbor, const cIGZString *name);

// 0x54a1c0 (__cdecl): what a pet is worth, in simoleons: the answer of the tree that the lot's global object has for it.
// 0 for null and when there is no such object or tree.
int32_t __cdecl GetPetValue(cITSNeighbor *neighbor);
