#pragma once
// What a sim wears on its head besides its skins: glasses and hats are models of their own, hung on a grip of the skeleton.
// RVAs are 1.18.0.187.
#include "sg/SGNodeInterfaces.h"

namespace nTSSG {
class cIObject;
} // namespace nTSSG

// 0x3a98d0 (__cdecl): hangs copies of the objects on `source`'s node `gripName` ("glasses_grip", "hat_grip") on the node of
// that name in `model`, in the same skins and position. Nothing when either has no such node.
// Not inlined into its callers: their tests stand in for it.
__declspec(noinline) void __cdecl CopyGripObjects(const char *gripName, nTSSG::cIObject *source,
                                                  nGZSceneGraph::cICompositionTreeNode *model);

// 0x3aa130 (__cdecl): gives each named node under `copy` the local transform of the node under `source` with its name.
__declspec(noinline) void __cdecl CopyNodeTransforms(nGZSceneGraph::cICompositionTreeNode *source,
                                                     nGZSceneGraph::cICompositionTreeNode *copy);
