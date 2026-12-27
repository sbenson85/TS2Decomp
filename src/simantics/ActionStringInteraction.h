#pragma once
#include "game/owned.h"

#include <cstdint>

class cITSInteraction; // simantics/cTSInteraction.h
namespace ifaces {
class cITSPerson;
} // namespace ifaces

// What the MakeActionString primitive (opcode 0x32, PrimSObject::Prim32) does while an interaction's check tree runs: the
// check does not show the interaction itself, it offers one interaction per action string. Lane 261217p.

// The interaction whose check tree is running, null outside a check (stored by SetUiManager, 0x4529c0).
TS2_OWNED_STATIC(cITSInteraction *, 10da968);
inline cITSInteraction *&CheckedInteraction() { return ts2_rva_10da968; }
// 0x452680 (__cdecl, no arguments): whether an interaction's check tree is running.
inline bool __cdecl CheckRunning() { return CheckedInteraction() != nullptr; }

// 0x4529d0 (__cdecl, three arguments): tells the checked interaction (there must be one) what it is about: with a nonzero
// `groupId` that id and no group object, otherwise `groupObject` and the id 0. `amount` goes with either; 0 counts as 1.
void __cdecl SetCheckedInteractionParameters(uint32_t groupId, int32_t amount, void *groupObject);

// 0x4526a0 (__cdecl, five arguments): makes the interaction an action string offers: a copy of the checked interaction (there
// must be one) named `name`, with the four tree arguments `arguments`, that counts as checked and passed and is still
// pending. It goes to the list of the menu being gathered when there is one; otherwise to `person`'s autonomy search when one
// runs, together with a copy of the table entry under check; otherwise it is dropped.
// `pathDisabled` greys the pie menu's item together with the categories on its path, `leafDisabled` the item only (the
// interaction's flags 12 and 13); Prim32 (0x59d740) takes them from bits 8 and 9 of its flag word.
void __cdecl AddActionStringInteraction(const char *name, const uint16_t *arguments, ifaces::cITSPerson *person,
                                        bool pathDisabled, bool leafDisabled);
