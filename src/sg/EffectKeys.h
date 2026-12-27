#pragma once
// The effect keys (lane 261125t): an animation's event key of value 8 names an effect (its "effectName" property), the
// bone it plays at ("boneName") and what to do with it ("op": softStart, hardStart, softStop or hardStop). The game's
// event handlers (nTSSG::cCustomEventHandler and cCustomEventHandler2, cEventHandlerCinematics) hand such keys to
// HandleEffectKey, which acts through the effects extension of the scene node the request plays on (EffectManagerOf;
// the extension is nGZSceneGraph::cTSEffectsExtension, ts/cTSEffectsExtension.h). SimAntics' Effect primitive (0x70)
// asks EffectManagerOf too. RVAs are 1.18.0.187.
#include <cstdint>

namespace nGZSceneGraph {
class cICompositionTreeNode;
class cITSEffectsExtension;
} // namespace nGZSceneGraph
namespace nGZSceneDBAnim {
class cIEventKey;
class cIChoreoRequest;
} // namespace nGZSceneDBAnim

namespace nTSSG {

// 0xb3c1d0 (__cdecl): the node's effects extension, uncounted. A node without one gets a new one (the COM director's
// class 0xabb263da) added at the front of its extensions and started (its slot 0); the node's tag is then asked and
// not used. Neither the node nor a director that hands back nothing is checked: both fault in the image.
nGZSceneGraph::cITSEffectsExtension *__cdecl EffectManagerOf(nGZSceneGraph::cICompositionTreeNode *node);

// 0xb3c350 (__cdecl; `now` unused, its callers push it): the key's effect started or stopped at its bone on the
// request's node's owner (asked for its cICompositionTreeNode). A mirrored request (slot 46) swaps the "l_" and "r_"
// prefixes of the effect and bone names; a key without an effect name, an owner that is not a composition tree node and
// an op that is none of the four do nothing.
void __cdecl HandleEffectKey(nGZSceneDBAnim::cIEventKey *key, nGZSceneDBAnim::cIChoreoRequest *request, int32_t now);

} // namespace nTSSG
