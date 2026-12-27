#pragma once

class cITSNeighbor;
namespace ifaces {
class cITSPerson;
}

// What a neighbour wears and how its person looks, fetched from their owners. RVAs are 1.18.0.187.

// 0x54a990 (__cdecl): the neighbour's stored outfit (an nTSCASCore::cITSSimOutfitData, counted into *out). False without
// a neighbour, its person data or the file that came from, or when the file has no outfit.
bool __cdecl OutfitOfNeighbor(cITSNeighbor *neighbor, void **out);

// 0x54af30 (__cdecl): the person's model in the scene (class 0xfa1c39f7 as 0x1a34f3f4, counted into *out). False for null
// arguments.
bool __cdecl ModelOfPerson(ifaces::cITSPerson *person, void **out);
