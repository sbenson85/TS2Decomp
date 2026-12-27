#pragma once
#include "simantics/cEdithObject.h"

// The tree sim inside a cTSObject (at object + 4): a cEdithObject whose four open slots the object's own class fills.
// cTSObject is not one written class yet, so the files that hold parts of it (ts/cTSObject.h, TreeSimObject.h) embed
// this one. It is never constructed here and its overrides are only declared: the object the game built has the
// image's tables (0xdd2f0c, 0xdd34ac, 0xdd3578, 0xdd3594). novtable: its destructor (run by ~cTSObject) leaves the
// table words alone, so no table of ours is referenced.
class __declspec(novtable) cTSObjectTreeSim : public cEdithObject {
public:
    // 6: one primitive, 0x53e560 (TreeSimRunNode.h)
    int32_t RunNode(cTSTreeStackElem *frame, ifaces::cTSBehaviorNode *node) override;
    // 7: an operand's value (OperandReader.h)
    uint16_t ReadOperand(uint32_t kind, uint32_t id, void *dest, void *floatDest, void *zeroed, uint32_t clearFlag,
                         uint32_t unused) override;
    uint32_t HandleError(uint32_t code) override; // 8
    cITSTreeSim *GetTreeSim() override;           // 3 of the cIEdithObject face, 0x512852
};
