#pragma once
#include <cstdint>

class cITSFamily;
class cITSNeighbor;
namespace ifaces {
class cITSObjectSelector;
class cITSPerson;
}

// Free functions that go from a neighbour, a person or a person-data id to the objects around it, through the game's
// globals (TSGlobals(), cITSGlobals). Every object they return is uncounted. RVAs are 1.18.0.187.
//
// A neighbour's "person data id" names its person data object in the object definition table and, while the neighbour's
// person is on the running lot, that person in the object table.

// 0x54a5e0 (__cdecl): the family of the neighbour with this id, by the neighbour's family attribute. Null
// when the globals, a manager or the neighbour is missing.
cITSFamily *__cdecl FamilyOfNeighbor(uint32_t neighborId);

// 0x54a950 (__cdecl): the neighbour a person stands for. Null for a null person or without the
// globals or the neighbour manager.
cITSNeighbor *__cdecl NeighborOfPerson(ifaces::cITSPerson *person);

// 0x54aa00 (__cdecl): the number the neighbour's inventory keeps in the fourth property of its 0xed4cb1a4 token, sign
// extended; 0 without the neighbour, the inventory, the token or that property. What cTSFamily::CountMembers adds for a
// member.
uint32_t __cdecl NeighborExtraMembers(uint32_t personDataId);

// 0x54aad0 (__cdecl): the person data object with this id.
ifaces::cITSObjectSelector *__cdecl PersonDataOf(uint32_t personDataId);

// 0x54ab60 (__cdecl): a person-data field of the person on the running lot, or else of the neighbour, sign extended; 0
// when there is neither. The globals and their managers are used unchecked, as in the original.
uint32_t __cdecl PersonAttribute(uint32_t personDataId, uint32_t field);

// 0x54b0b0 (__cdecl): the person's monster flags (person data 0x54) have bit 0x200, which only Bigfoot has: no friends
// wanted for its job, no secondary aspiration. False without a person.
bool __cdecl IsBigfoot(ifaces::cITSPerson *person);

// 0x54b050 (__cdecl): the same of a neighbour: its person's flags when that is on the running lot, else its own. False
// without a neighbour.
bool __cdecl IsBigfootNeighbor(cITSNeighbor *neighbor);

// 0x54ac40 (__cdecl): the person on the running lot who stands for this neighbour, or null.
ifaces::cITSPerson *__cdecl PersonOfNeighbor(cITSNeighbor *neighbor);

// 0x54ad00 (__cdecl): the neighbour's secondary aspiration, a bit of attribute 0x2e that its inventory's 0x53d08989 token
// keeps (cTSWinProcSetAspirationDialog's SetSecondaryAspiration writes it). -1 when it has none.
int16_t __cdecl SecondaryAspirationOfNeighbor(cITSNeighbor *neighbor);
