#include "hook/hooks.h"
#include "sg/ShaderControllers.h"
#include "sg/cFindAttributeNodesTraversal.h"
#include "sg/cObjectShadowQueryFilter.h"
#include "sg/cQueryAnyStrategy.h"
#include "sg/cTagExtension.h"

namespace {

// The COM directors' factories of nine small scene graph classes: every object of theirs is ours from here, and their
// other bodies are reached only through the vtables our objects replace (db/status/SGCOMDirectorClasses.jsonl).
const HookSpec kHooks[] = {
    {"nTSSG_cObjectShadowQueryFilter_Create", 0x2c0ff0, 32, 0x3c723b2d, reinterpret_cast<void *>(&nTSSG::cObjectShadowQueryFilter::Create)},
    {"nGZSceneGraph_cFindAttributeNodesTraversal_Create", 0xa96050, 32, 0x23f3a2bd, reinterpret_cast<void *>(&nGZSceneGraph::cFindAttributeNodesTraversal::Create)},
    {"nGZSceneGraph_cTagExtension_Create", 0xa964b0, 32, 0xf76bb2e3, reinterpret_cast<void *>(&nGZSceneGraph::cTagExtension::Create)},
    {"nGZSceneGraph_cApplyColorScalarRadiance_Create", 0xac3120, 32, 0x24ddba42, reinterpret_cast<void *>(&nGZSceneGraph::cApplyColorScalarRadiance::Create)},
    {"nGZSceneGraph_cApplyForceDepthTestFailCondition_Create", 0xac3160, 32, 0x5c67dcb2, reinterpret_cast<void *>(&nGZSceneGraph::cApplyForceDepthTestFailCondition::Create)},
    {"nGZSceneGraph_cApplyNonStandardLightState_Create", 0xac3180, 32, 0xabf7a9c2, reinterpret_cast<void *>(&nGZSceneGraph::cApplyNonStandardLightState::Create)},
    {"nGZSceneGraph_cApplyStencilStateForOverlappingReflections_Create", 0xac3220, 32, 0x8c916291, reinterpret_cast<void *>(&nGZSceneGraph::cApplyStencilStateForOverlappingReflections::Create)},
    {"nGZSceneGraph_cShaderControllerNotify_Create", 0xac3310, 32, 0x0aea2ae3, reinterpret_cast<void *>(&nGZSceneGraph::cShaderControllerNotify::Create)},
    {"nGZSceneGraph_cQueryAnyStrategy_Create", 0xac69f0, 32, 0xfd64bb48, reinterpret_cast<void *>(&nGZSceneGraph::cQueryAnyStrategy::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
