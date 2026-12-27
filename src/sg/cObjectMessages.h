#pragma once
// nTSSG::cObject's after-primitive body: the aggregate's slot 16, which the simulator's primitive dispatcher calls once a
// SimAntics primitive has run (the counterpart of slot 15, RunPrimitive, sg/cObjectPrimitives.h), lane 261126k. As in
// sg/cObjectPlacement.h the class itself is not declared yet, so the body is the hook's entry point, taking `this` as the
// game hands it (layout and member names: sg/cObject.h, cObjectMembers). Hooked at its RVA
// (src/hook/tables/cObjectMessages.cpp).
//
// What it does, by the behaviour node's opcode (`node`: ifaces::cTSBehaviorNode; `elem`: the running tree's stack element,
// ifaces::cTSTreeStackElem):
//   SnapInto (0x71): when the object holds a scene object (+0x90, which RunPrimitive set), that object hears
//     OnEvent(0, "OnTryElement") if the operand's byte +0xf has bit 2, then OnPostEvent("OnPostTryElement"); then it is
//     let go (+0x90 cleared, the old one released through its aggregate).
//   Snap (0x2e): the object's OnPostEvent("OnPostTryElement").
//   Expression (2), by the operand's data owner (+0xa) and field (+4, a word), the object being the owner or (owner 4 /
//   0x13) the stack object:
//     3 / 4, field 0 (the model's string-table entry): when attribute 0 is no longer the copy RunPrimitive kept (+0x94),
//       the model named by string table 0x85's entry attribute0 + 1 (the tree owner's group) is loaded into the object's
//       scene object (0xfa1c39f7 / cIObject). The object's slotted children (the multi-tile tracker's hosts' main
//       objects' children when it has a tracker, else its own) are taken out first (their slot 175) and put back after
//       (slot 174, each in its container at its index). With option 7 (seasons) on the state service's loader loads it,
//       else the scene object's LoadModel(name, 1); a loaded model whose owner's slot 71 answers 0 gets that owner's
//       slot 221. Then, when attribute 0x3b is 0x9c, message 0x318853dc (data: the object id) is sent.
//     3 / 4, field 0x38: for a person (ObjectKind 2) with a component face (0xfa1c39f7 / 0x1a34f3f4), the animation
//       queue (cIChoreoQueue) is enabled when attribute 0x38 is 0 and disabled otherwise ("Expression primitive: disable
//       Sim" to the component's log first, when that is on).
//     0x12 / 0x13, field 0x51: when the person's data 0x51 has changed in its low three bits from the copy RunPrimitive
//       kept (+0x98), the component face's slot 9.
// Throws the simulator's short error 0x17 when the object is missing, 0x48 when it has no scene object to load into.
#include "sg/cObject.h"

#include <cstdint>

namespace nTSSG {

struct cObjectMessagesBodies {
    // ---- aggregate slot 16 (`this` = the object + 0x13c) ----
    // 0x2601d0 AfterPrimitive (ret 8).
    static void __fastcall AfterPrimitive(void *aggregate, void *, void *elem, void *node);
};

} // namespace nTSSG
