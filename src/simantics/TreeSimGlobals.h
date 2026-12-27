#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"

#include <cstdint>

// The cells every SimAntics interpreter (cTSTreeSim, TreeSim.h) shares, and the debugger service the interpreters report
// to. RVAs are 1.18.0.187.

TS2_OWNED_STATIC(uint8_t, 1016910);       // zero while CallTree runs, which restores it
TS2_OWNED_STATIC(int32_t, 1016914);       // the most nodes one CallTree may run
TS2_OWNED_STATIC(int32_t, 1016918);       // the most frames a stack may hold
TS2_OWNED_STATIC(cIGZUnknown *, 10cc294); // the debugger service; null when none is registered

namespace treesim {

inline uint8_t &RunFlag()
{
    return ts2_rva_1016910;
}
inline int32_t &StepLimit()
{
    return ts2_rva_1016914;
}
inline int32_t &MaxStackDepth()
{
    return ts2_rva_1016918;
}
inline cIGZUnknown *DebugService()
{
    return ts2_rva_10cc294;
}

} // namespace treesim
