#pragma once
// cNHoodTerrain's terrain mesh (lane 261112m, row LT2c3d): see nTSSGNHoodOccupantManagerTerrain.cpp.
#include "sg/GeometryRangeCopy.h"
#include "sg/cLotImposterDisplay.h" // LotEntry

class cIGZString;
class cIGZUnknown;

namespace nTSSG {

// 0x29de40 (__stdcall, ret 0xc; the caller cNHoodTerrain::vf8_11 0x29bd30 loads ecx, which is never read). The lot's
// terrain group as one indexed mesh (positions, texture coordinates and normals re-indexed through three alias maps,
// group "subset0"), bound to the material `name`, in a new shape under a new shape-reference node raised 1.5 above the
// imposter node's transform; *out gets that node's shape-reference face. `entry` is the caller's six-reference local
// (refs[0] the lot, refs[1] the imposter node, refs[3] the subtree read; the layout of cLotImposterDisplay's entries).
bool __stdcall BuildNHoodTerrainMesh(const cIGZString *name, LotEntry *entry, cIGZUnknown **out);

} // namespace nTSSG
