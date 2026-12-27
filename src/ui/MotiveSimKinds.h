#pragma once

class cITSNeighbor;
class cITSPerson;

// The kinds of Sims whose motives differ from the others'; the third is HasFixedHair (ui/cTSWinProcVanityDialog.h), the
// PlantSims. RVAs are 1.18.0.187.

// 0x54b290: a Servo, by the marker in its object definition; false when the expansion that brought them is not there, and
// without a person.
bool __cdecl IsServo(cITSPerson *person);

// 0x54b250: the same of a neighbour, through the object its person data belongs to; false without a neighbour or its person
// data.
bool __cdecl IsServoNeighbor(cITSNeighbor *neighbor);

// 0x54b3e0: a cat of the breed 0x42, a witch's familiar as far as the panel tells: it has the sixth of the pets' motives.
// False when the expansion that brought them is not there, and without a person.
bool __cdecl IsFamiliar(cITSPerson *person);

// 0x54b330: the same of a neighbour: its person's body and breed when that is on the running lot, else its own. False
// without a neighbour.
bool __cdecl IsFamiliarNeighbor(cITSNeighbor *neighbor);
