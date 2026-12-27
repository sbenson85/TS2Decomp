#pragma once
#include <cstdint>

// nTSWorld functions (RVAs 1.18.0.187). Each original is __thiscall, so these are written as
// __fastcall with a dummy edx: `this` arrives in ecx, the stack arguments follow, and the callee pops
// them, the same as the original. That makes them plain functions a hook entry can point at.
// cWorldRoof's QueryInterface and GetGZCLSID are members of nTSWorld::cWorldRoof (src/world/cWorldRoof.h).

namespace tsworld {

// 0x801ff0 (cWorldTerrain, GetGZCLSID): `mov eax, 0x4b58975b; ret`.
uint32_t __fastcall WorldTerrainGetGZCLSID(void *self, void *edx);

} // namespace tsworld
