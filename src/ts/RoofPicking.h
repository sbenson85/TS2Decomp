#pragma once
// The roof under the mouse, for the eyedropper's two relatives that also take roofs: the sledgehammer and the roof angle tool.
// The original has the function twice, 0x6b0dd5 and 0x6b560b, for the two places the tools keep the answer in.
#include "ts/cTSUserToolEyedropper.h"
#include "world/cWorldDB.h"

#include <cstdint>

// Their slot 58 (cTSUserToolEyedropper::PickOther): the roof at the mouse position `point`, when it is nearer than `distance`,
// what was picked there. Its id and the point on it go to `roofId` and `roofPoint`.
//
// In an apartment building, what the player may not touch hides the roof behind it: then `kind` is kNothing, and the answer is
// true as well.
bool PickRoofAt(cTSUserToolBuyBuild *tool, const int32_t *point, float distance, int32_t *roofId,
                nTSWorld::WorldPoint *roofPoint, uint32_t *kind);
