#pragma once
#include "simantics/ObjectTreeSim.h"

#include <cstddef>
#include <cstdint>

// The cTSObject end of the interpreter: the object's own versions of two slots of the sim subobject, which run the
// generic cTSTreeSim code and then tell the object about it. `this` is the sim subobject (object + 4); the fields below
// are the object's, listed by their offset from the sim.
//
//   slot 15, CallTree: cTSObject::vf4_15 (0x53d2d0, __thiscall ret 0x20). Runs the tree; when the object left an action
//     pending while a tree was running (the byte at +0x298) and no tree call is active any more, clears the byte and lets
//     the object start it (object slot 204).
//   slot 36, RunToCompletion: cTSObject::vf4_36 (0x5315a0, __thiscall ret 0xc). Ends a run of the stack: announces it to
//     its components (the cIEdithObject face at +0x70), finds the last frame below the first one that has no tree, runs it to completion
//     and tells the object (slot 343) how it went, then counts the object's two countdown words down.
struct TreeSimObject {
    // 0x53d2d0: CallTree, then the pending action. The arguments go to cTSTreeSim::CallTree as they are: the stack
    // object the frames start with, and the object a failed outermost run is cancelled on (see cTSTreeSim::CallTree in
    // TreeSimRun.cpp).
    // `callMode` and `readOnlyData` go into the frames (TreeFrame.h, +0x1c and +0x16).
    uint8_t CallTree(ifaces::TreeOwner *owner, uint32_t stackObjectId, uint32_t treeId, uint32_t runObjectId,
                     uint32_t callMode, uint16_t *args, uint32_t result, uint32_t readOnlyData);
    // 0x5315a0: ends a run. `actor` and `reportSuccess` are passed on to the object (the base RunToCompletion ignores its
    // arguments); `announceStart` also gates the message to the components. Returns whether the run completed (1 when there was
    // nothing to run).
    uint8_t RunToCompletion(uint32_t actor, uint32_t reportSuccess, uint32_t announceStart);

    cTSObjectTreeSim mSim;            // +0x000
    // The mObjectFields gaps are other cTSObject fields (ts/cTSObject.h), not used here.
    uint8_t mObjectFields80[0xd4 - 0x80];
    uint16_t mCountdownA;             // +0x0d4 counted down by RunToCompletion while nonzero
    uint8_t mObjectFieldsD6[0x150 - 0xd6];
    uint16_t mCountdownB;             // +0x150 likewise
    uint8_t mObjectFields152[0x28c - 0x152];
    uint8_t mAnnounceRuns;            // +0x28c the components are told about runs while this is set
    uint8_t mObjectFields28D[0x298 - 0x28d];
    uint8_t mActionPending;           // +0x298 an action waits for the outermost tree call to end
};

static_assert(offsetof(TreeSimObject, mCountdownA) == 0xd4, "TreeSimObject layout");
static_assert(offsetof(TreeSimObject, mCountdownB) == 0x150, "TreeSimObject layout");
static_assert(offsetof(TreeSimObject, mAnnounceRuns) == 0x28c, "TreeSimObject layout");
static_assert(offsetof(TreeSimObject, mActionPending) == 0x298, "TreeSimObject layout");
