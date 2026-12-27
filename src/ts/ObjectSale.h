#pragma once
// Selling an object with everything it holds, as undo records: what the sledgehammer does to an object, and a roof record to
// what loses its ceiling. Free functions (__cdecl, RVAs 1.18.0.187), built for size.
//
// Each object sold gets a record of its own from the manager, a child of `parent` that is undone before the parent's own part.
// The reasons why something may not be sold are filed in `state`.
#include <cstdint>

class cITSUserToolUndoManager;
class cTSUserToolUndoable;
namespace ifaces {
class cTSObject;
}
namespace ObjectPlacement {
class SnapState;
}

namespace objectsale {

using ifaces::cTSObject;
using ObjectPlacement::SnapState;

// ---- for the sledgehammer ----

// 0x6b07b0: sells the object. One that may not be picked up as it is (it holds something) has its contents sold first.
bool __cdecl SellObject(cTSObject *sold, cTSUserToolUndoable *parent, cITSUserToolUndoManager *manager,
                        SnapState *state);
// 0x6afce0: sells what stands in the object's slots: with the object's own record, or with its parent's when the object
// itself stays (`keepsObject`). Stops at the first that may not go.
bool __cdecl SellContents(cTSObject *holder, cTSUserToolUndoable *parent, cTSUserToolUndoable *record, bool keepsObject,
                          cITSUserToolUndoManager *manager, SnapState *state);
// 0x6b062a: sells an elevator's object with those linked to it above and below.
bool __cdecl SellElevator(cTSObject *elevatorPart, cTSUserToolUndoable *parent, cITSUserToolUndoManager *manager,
                          SnapState *state);
// 0x6b06e7: sells an object that links to its neighbours (a fireplace's chimney) with all of them.
bool __cdecl SellLinkedObjects(cTSObject *linkedObject, cTSUserToolUndoable *parent, cITSUserToolUndoManager *manager,
                               SnapState *state);

// ---- for the roof record: the same for what hangs from a ceiling, which is no part of the building ----

bool __cdecl SellRoofObject(cTSObject *sold, cTSUserToolUndoable *parent, cITSUserToolUndoManager *manager,
                            SnapState *state); // 0x6be03c
bool __cdecl SellRoofObjectContents(cTSObject *holder, cTSUserToolUndoable *parent, cTSUserToolUndoable *record,
                                    bool keepsObject, cITSUserToolUndoManager *manager, SnapState *state); // 0x6bdf07

// ---- about an object (null is allowed) ----

// 0x6b0a4d: an object of placement type 0x70 or 0x71 that nobody is using. It is sold though it may not be moved.
bool __cdecl IsUnusedType70Or71(cTSObject *candidate);
// 0x6b0a92: an object of placement type 0x7b. Only what it holds is sold.
bool __cdecl IsPlacementType7B(cTSObject *candidate);

} // namespace objectsale
