#pragma once
// The buy and build tools' shared non-virtual helpers that UserTools.size.cpp does not have, and the two that chain undo
// records. RVAs are 1.18.0.187; __thiscall in the original (`self` is its this). Built for size.
#include "ts/UserTools.h"
#include "ts/cTSUserToolUndoable.h"
#include "world/SnapState.h"

#include <cstdint>
#include <set>

namespace ifaces {
class cTSObject;
}

struct UserToolBuyBuildHelpers {
    // The positions that have shown an error already.
    using ShownPositions = std::set<ObjectPlacement::Vec3, ObjectPlacement::PositionLess>;

    // 0x78d690 (ret 4): the tool's own keyboard shortcuts, on or off.
    static void EnableToolShortcuts(cTSUserToolBase *self, bool on);

    // 0x78e54e (ret 8; does not use its this): the object's placement type (attribute 0x3b).
    static bool HasPlacementType(ifaces::cTSObject *object, int32_t type);
    // 0x78e695 (ret 4; does not use its this): the guid the object was made from: the lead part's of a multi-tile one.
    static uint32_t ObjectGuid(ifaces::cTSObject *object);
    // 0x78e3d4 (ret 0xc): an object that belongs to an apartment building; from inside an apartment (`subLot`) more kinds
    // do. The last argument is not used.
    static bool IsApartmentFixture(ifaces::cTSObject *object, bool subLot, bool baseLot);

    // 0x78e121 (ret 4; does not use its this): the family has the money. What costs nothing is always affordable.
    static bool CanAfford(int32_t cost);

    // 0x78ea2b (ret 4): has the world grow to the level. False when it has it already or cannot.
    static bool EnsureLevel(cTSUserToolBuyBuild *self, int32_t level);

    // 0x78e94f (ret 8): shows the worst of the errors as a tooltip where it is, with the error sound. `flag` is not used.
    static void ShowSnapErrors(cTSUserToolBuyBuild *self, const ObjectPlacement::SnapState *state, uint32_t flag);
    // 0x78e817 (ret 8): the tooltip of one error; nothing when its position has shown one.
    static void ShowSnapError(cTSUserToolBuyBuild *self, const ObjectPlacement::SnapErrorReport *report,
                              ShownPositions *shown);

    // 0x78edc0 (ret 4): a record undone and redone after `self`'s own.
    static void AddPostChild(cTSUserToolUndoable *self, cITSUserToolUndoable *child);
    // 0x78ee25 (ret 4): one before it.
    static void AddPreChild(cTSUserToolUndoable *self, cITSUserToolUndoable *child);
    // 0x78ed5b (ret 4): one that belongs to `self`'s own part.
    static void AddMidChild(cTSUserToolUndoable *self, cITSUserToolUndoable *child);
};

struct UserToolBuyBuildHelpersAdapters {
    static void __fastcall EnableToolShortcuts(cTSUserToolBase *self, void *, bool on);
    static bool __fastcall HasPlacementType(void *, void *, ifaces::cTSObject *object, int32_t type);
    static uint32_t __fastcall ObjectGuid(void *, void *, ifaces::cTSObject *object);
    static bool __fastcall IsApartmentFixture(void *, void *, ifaces::cTSObject *object, bool subLot, bool baseLot);
    static bool __fastcall CanAfford(void *, void *, int32_t cost);
    static bool __fastcall EnsureLevel(cTSUserToolBuyBuild *self, void *, int32_t level);
    static void __fastcall ShowSnapErrors(cTSUserToolBuyBuild *self, void *, const ObjectPlacement::SnapState *state,
                                          uint32_t flag);
    static void __fastcall ShowSnapError(cTSUserToolBuyBuild *self, void *,
                                         const ObjectPlacement::SnapErrorReport *report,
                                         UserToolBuyBuildHelpers::ShownPositions *shown);
    static void __fastcall AddPostChild(cTSUserToolUndoable *self, void *, cITSUserToolUndoable *child);
    static void __fastcall AddPreChild(cTSUserToolUndoable *self, void *, cITSUserToolUndoable *child);
    static void __fastcall AddMidChild(cTSUserToolUndoable *self, void *, cITSUserToolUndoable *child);
};
