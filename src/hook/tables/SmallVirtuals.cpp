#include "hook/hooks.h"
#include "gz/GraphicsError.h"
#include "misc/SmallVirtuals.h"
#include "ts/cTSUserToolTerrainBrush.h"

namespace {

// The real classes' virtual slots, through static adapters.
uint32_t __fastcall ObjectsFilterClassify(nTSSG::cTSSGObjectsFilter *self, void *,
                                          const nGZSceneGraph::cICompositionTreeNode *node)
{
    return self->nTSSG::cTSSGObjectsFilter::Classify(node);
}

const HookSpec kHooks[] = {
    {"nGZEvent_cNullEvent_vf6", 0x1559b0, 13, 0xc887428e, reinterpret_cast<void *>(&nGZEvent::cNullEventAdapters::CloneInto)},
    {"nGZEvent_cNullEvent_vf3", 0x157710, 6, 0xdaacabcf, reinterpret_cast<void *>(&nGZEvent::cNullEventAdapters::GetEventType)},
    {"nTSSG_cTSSGObjectsFilter_vf0", 0x3ac280, 28, 0xb6a63bb7, reinterpret_cast<void *>(&ObjectsFilterClassify)},
    {"nGZGraphic4_cError_vf0", 0x15a900, 32, 0x62dbaf5b, reinterpret_cast<void *>(&nGZGraphic4::cErrorAdapters::GetText)},
    {"AVcGameTipFilter_A0x1b5bdced_vf0", 0x6549fa, 32, 0xe8c28492, reinterpret_cast<void *>(&cGameTipFilterAdapters::IsIncluded)},
    {"cTSUISimCtrl_vf0", 0x77f908, 31, 0x786bb651, reinterpret_cast<void *>(&cTSUISimCtrlAdapters::DeletingDestructor)},
    {"nTSSG_cObjectImposterFilter_vf0", 0x3f8950, 32, 0x92fb2b9e, reinterpret_cast<void *>(&nTSSG::cObjectImposterFilterAdapters::Classify)},
    {"nRZSceneGraph_cBranchNodesIIDFilter_vf0", 0xaeacb0, 28, 0x4170626f, reinterpret_cast<void *>(&nRZSceneGraph::cBranchNodesIIDFilterAdapters::Classify)},
    {"cBranchNodesIIDFilter_Destruct", 0xaea7e0, 7, 0xbcf0d343, reinterpret_cast<void *>(&nRZSceneGraph::cBranchNodesIIDFilterAdapters::Destruct)},
    {"nRZSceneGraph_cBranchNodesIIDFilter_vf1", 0xaea800, 32, 0x852de22e, reinterpret_cast<void *>(&nRZSceneGraph::cBranchNodesIIDFilterAdapters::DeletingDestructor)},
    {"nRZSceneGraph_cBranchNodesMaskBitAndIIDFilter_vf0", 0xaeacd0, 32, 0xed991286, reinterpret_cast<void *>(&nRZSceneGraph::cBranchNodesMaskBitAndIIDFilterAdapters::Classify)},
    {"cBranchNodesMaskBitAndIIDFilter_Destruct", 0xaea7f0, 7, 0xe851cd05, reinterpret_cast<void *>(&nRZSceneGraph::cBranchNodesMaskBitAndIIDFilterAdapters::Destruct)},
    {"nRZSceneGraph_cBranchNodesMaskBitAndIIDFilter_vf1", 0xaea820, 32, 0x934452c0, reinterpret_cast<void *>(&nRZSceneGraph::cBranchNodesMaskBitAndIIDFilterAdapters::DeletingDestructor)},
    {"AVcTSAnchorFilter_A0xdb977827_vf0", 0x74367d, 32, 0xbb201004, reinterpret_cast<void *>(&cTSAnchorFilterAdapters::IsIncluded)},
    {"cTSUserToolTerrainBrush_vf0", 0x79bcea, 31, 0xca001bbb, reinterpret_cast<void *>(&cTSUserToolTerrainBrushAdapters::DeletingDestructor)},
    {"cTSUserToolTerrainBrush_vf7", 0x79c51d, 30, 0x1821bf90, reinterpret_cast<void *>(&cTSUserToolTerrainBrushAdapters::SetPosition)},
};
REGISTER_HOOKS(kHooks);

} // namespace
