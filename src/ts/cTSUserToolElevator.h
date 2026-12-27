#pragma once
// The object tool for elevators, which go on several levels one above the other and bring walls of their own. RVAs are
// 1.18.0.187; docs/subsystems/ui-game/main-toolbar-and-tools.md.
#include "ts/cTSUserToolObject.h"

#include <cstddef>
#include <cstdint>

namespace nGZSceneGraph {
class cIShapeRefNode;
}

// cTSUserToolElevator (vtable 0xdea6cc, 96 slots; 0x148 bytes). While it is in use a marker floats over every elevator on
// the lot. An elevator may only go where the ones on the levels above and below are exactly over and under it, or where
// there are none; its walls are built as it moves and are part of the foundation walls' or the walls' undo record.
class cTSUserToolElevator : public cTSUserToolObject {
public:
    static constexpr uint32_t kVTable = 0xdea6cc;
    static constexpr uint32_t kClassId = 0xf02c1336;

    cTSUserToolElevator();                    // 0x69ffc9
    ~cTSUserToolElevator() noexcept override; // 0x6a004f (deleting: 0x6a008e)

    static cIGZUnknown *__cdecl Create(); // 0x6a06ef: the COM director's factory: new, uncounted

    bool UnidentifiedSlot3(uint32_t message) override; // 3: 0x6a0488: the markers follow the lot's elevators
    bool Shutdown() override;                          // 5: 0x6a08b5
    uint32_t UnidentifiedSlot15() override;            // 15: 0x6a0724: the class id
    void OnActivateTool() override;                    // 38: 0x6a00b0
    void OnDeactivateTool() override;                  // 49: 0x6a044f

    // 68: 0x6a0960: takes its walls down with it, but for those that are another elevator's too.
    bool PickUpObjectAt(int32_t x, int32_t y) override;
    bool PlaceAt(const GroundCursorPos *position) override;                       // 71: 0x6a0ad4
    bool CanPickUp(nTSSG::cIObject *model) override;                              // 80: 0x6a07fe: elevators only
    bool IsFireplaceOrElevator(ifaces::cTSObject *object) override;               // 92: 0x6a0511: another tool moves it
    void ChangeToFireplaceOrElevatorTool(ifaces::cTSObject *object) override;     // 93: 0x69bca2 (folded): the object tool
    void CommitFoundationUndoable() override;                                     // 94: 0x140fe0 (folded): nothing here
    // 95: 0x6a08cd: the walls taken down go with the elevator's record; a new wall record is started.
    void PushObjectUndoable(cITSUserToolUndoable *undoable) override;

    // ---- the markers ----
    void AddMarkers();   // 0x6a02a5: one over each elevator that is on the lot
    void ClearMarkers(); // 0x6a085f
    // 0x6a072a: a loose shape of the named model, lit by the ambient layer alone. False without the model.
    static bool __cdecl CreateMarker(const char *modelName, nGZSceneGraph::cIShapeRefNode **marker);

    // ---- its place ----

    // 0x6a0cba: builds the walls of the elevator in hand as it would stand at the position, where there are none.
    void BuildWalls(const GroundCursorPos *position);
    // 0x6a0524: on the level above the position there is an elevator over all of it or over none of it, and on the one below
    // under all of it, or under none of it if it may be the lowest.
    static bool __cdecl LinesUpWithOthers(ifaces::cTSObject *object, const GroundCursorPos *position,
                                          nTSWorld::cIWorldDB *world);
    // 0x6a084b: an elevator that only goes on top of another.
    static bool __cdecl NeedsElevatorBelow(ifaces::cTSObject *object);

    // 0x69ec5e: has the mode go back to the object tool. The fireplace tool calls it too.
    static void __cdecl PostObjectToolChosen();

    cRZAutoRefCount<nGZSceneGraph::cIShapeRefNode> mMarkerRoot; // +0x144: the markers' parent in the scene
};
static_assert(offsetof(cTSUserToolElevator, mMarkerRoot) == 0x144, "mMarkerRoot offset");
static_assert(sizeof(cTSUserToolElevator) == 0x148, "cTSUserToolElevator size");
