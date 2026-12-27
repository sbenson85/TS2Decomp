#pragma once
// nTSSG::cLocomotable's walk style change (lane 261127r, cluster AN-LOCO): primary slot 57, the SimAntics side's way to
// push a pair of walk/run loco sets for a style on the walker's loco handler, or pop them again. cLocomotable and cPerson
// share the body (0x288120). Hooks: src/hook/tables/LocomotableWalkStyleChange.cpp, test:
// tests/sg_locomotable_walk_style.cpp (SG_LocomotableWalkStyle_ChangeWalkStyle), status: db/status/LocomotableWalkStyleChange.jsonl.
#include "sg/LocomotableFollow.h"

#include <cstdint>

namespace nTSSG {

// The operands the primitive reads (the SimAntics instruction's operand bytes).
struct WalkStyleChangeOperands {
    enum : uint32_t {
        kMode = 4,  // uint16: 0 back to the first pair, 1 pop the top pair, 2 and above push style mode - 2
        kFlags = 6, // byte: 1 marks the pushed sets' words (bit 31), 2 the definition's slot 70 group, 4 the fixed group
    };
    enum : uint8_t { kFlagMarked = 1, kFlagSecondGroup = 2, kFlagFixedGroup = 4 };
};

struct cLocomotableWalkStyleChangeBodies {
    // Primary slot 57 (0x288120, ret 8; cLocomotable's and cPerson's): `sim` is the cTSTreeStackElem running the
    // primitive. Throws SimAntics error codes (`short`, ThrowInfo 0xf52a40) 0x17 without an owner (cObject slot 120), 0x41 without the choreo queue (FindExtension
    // 0x1aff3bd4), 0x5f without its loco handler (FindHandler 0xdc152dbf). With n the handler's entry count (unsigned):
    //   - mode 0: while n > 2, the top entry removed twice (n read again after each);
    //   - mode 1: throws 0x60 when n <= 2, else the top entry removed twice;
    //   - otherwise: throws 0x61 when n + 2 > 20; the definition service (TSGlobals slot 24) is asked for the
    //     sim's definition (slot 14 of the stack object's slot 38), for the owner's catalogue (slot 19, its object info's
    //     slot 73) and slot 18 (both answers unused); the walker's name parts (primary 25); then for walk and run (k 0,
    //     1): the suffix "walk"/"run" for a 'p' prefix, a new loco set (class 0xcb05b68b) given the next index (n, n + 1;
    //     bit 31 with flag 1), pushed on the handler and made its set, and the three style specs of string table 0x84,
    //     instance (mode - 2) * 6 + k * 3 + j + 1, in the group flag 2: of the definition's slot 70 (none when it has no
    //     slot 70 object), flag 4: 0x7fd46cd0, otherwise of its slot 18, each non-empty one read (ParseWalkStyle) into
    //     the handler's set while it has one.
    // True.
    static uint8_t __fastcall ChangeWalkStyle(cLocomotableMembers *self, void *, void *sim, const uint8_t *operands);
};

} // namespace nTSSG
