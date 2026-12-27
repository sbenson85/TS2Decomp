#include "hook/hooks.h"
#include "world/PathHeuristics.h"
#include "world/PathPlanner.h"
#include "world/PathPlannerAStar.h"
#include "world/PathPlannerPath.h"
#include "world/PathPlannerQuadTree.h"
#include "world/PathPlannerSearch.h"
#include "world/PathPlannerTree.h"
#include "world/cTSPathFilter.h"

namespace {

using namespace nPathPlanner;

// PathPlanner (lane 261211q, row WL-P1a): the path planner's leaf classes. The constructors are our compiler's (by their
// C names) or placement-new adapters; bodies the planner calls directly, or reaches under tables it writes inline
// (the heuristics in 0x201b40, the filters in 0x452a30), are hooked through their adapters. The other slots are reached
// only through the image's tables, which our constructors no longer install (in_effect "callers").
const HookSpec kHooks[] = {
    {"nPathPlanner_cPath_Construct", 0x204660, 32, 0xcaac23d1, const_cast<uint8_t *>(&PP_cPath_Constructor)},
    {"nPathPlanner_cPath_Destruct", 0x204790, 32, 0x4179ad79, const_cast<uint8_t *>(&PP_cPath_Destructor)},
    {"nPathPlanner_cPath_Create", 0x204960, 32, 0x2d96f378, reinterpret_cast<void *>(&cPath::Create)},
    {"nPathPlanner_cPath_PointCount", 0x204b10, 24, 0xe0d5a9a3, reinterpret_cast<void *>(&cPathAdapters::PointCount)},
    {"nPathPlanner_cPath_PointAt", 0x204ad0, 11, 0xde36bfef, reinterpret_cast<void *>(&cPathAdapters::PointAt)},
    {"nPathPlanner_cPathObstacleInfo_Construct", 0x2046c0, 32, 0x3a3bb69a,
     const_cast<uint8_t *>(&PP_cPathObstacleInfo_Constructor)},
    {"nPathPlanner_cPathObstacleInfo_Create", 0x204990, 32, 0x01eaa6ec, reinterpret_cast<void *>(&cPathObstacleInfo::Create)},
    {"nPathPlanner_cPortal_Construct", 0x204c30, 32, 0x6e2e86c5, reinterpret_cast<void *>(&cPortalAdapters::Construct)},
    {"nPathPlanner_cDistancePathHeuristic_Estimate", 0x20d380, 32, 0xfb6166b5,
     reinterpret_cast<void *>(&cPathHeuristicAdapters::Distance)},
    {"nPathPlanner_cNoisyDistancePathHeuristic_Estimate", 0x20d3f0, 32, 0xb3172928,
     reinterpret_cast<void *>(&cPathHeuristicAdapters::NoisyDistance)},
    {"cTSPathFilter_SetObject", 0x457840, 32, 0x02d48993, reinterpret_cast<void *>(&cTSPathFilterAdapters::SetObject)},
    {"cTSPathFilter_Clearance", 0x4564e0, 7, 0xb6171dc9, reinterpret_cast<void *>(&cTSPathFilterAdapters::Clearance)},
    {"cTSPathFilter_IsRestricted", 0x4582f0, 8, 0x3902bbcd, reinterpret_cast<void *>(&cTSPathFilterAdapters::IsRestricted)},
    {"cTSPathFilter_SnapAngle", 0x457560, 32, 0x7d857757, reinterpret_cast<void *>(&cTSPathFilterAdapters::SnapAngle)},
    {"cTSPortalPointFilter_SetObject", 0x457940, 32, 0xa63b100d, reinterpret_cast<void *>(&cTSPathFilterAdapters::PortalSetObject)},
    {"cTSPortalPointFilter_AdjustPoint", 0x4574d0, 32, 0xdebe907b, reinterpret_cast<void *>(&cTSPathFilterAdapters::AdjustPoint)},
    // Lane 261211u (row WL-P1b): the search, its nodes and the quad tree's cells. The constructors the planner and the
    // cell factory call are hooked (our tables go on every node, cell and search), with the helpers the unreplaced
    // planner and quad tree call directly; the slot bodies and helpers only ours reach are in effect through callers.
    {"nPathPlanner_cAStarSearch_cAStarSearch", 0x20aaf0, 32, 0x278cbe66, const_cast<uint8_t *>(&PP_cAStarSearch_Constructor)},
    {"nPathPlanner_cAStarSearch_Begin", 0x20c4b0, 32, 0xce3d9d91, MemberAddress(&cAStarSearch::Begin)},
    {"nPathPlanner_cAStarSearch_Reset", 0x20b210, 16, 0x19db0294, MemberAddress(&cAStarSearch::Reset)},
    {"nPathPlanner_cAStarSearch_Consider", 0x20ac80, 32, 0x2733e104, MemberAddress(&cAStarSearch::Consider)},
    {"nPathPlanner_cAStarStartNode_cAStarStartNode", 0x20c5e0, 32, 0xa40b164b,
     reinterpret_cast<void *>(&cAStarNodeAdapters::ConstructStart)},
    {"nPathPlanner_cAStarGoalNode_cAStarGoalNode", 0x20d220, 32, 0xa40b164b,
     reinterpret_cast<void *>(&cAStarNodeAdapters::ConstructGoal)},
    {"nPathPlanner_cAStarPortalNode_cAStarPortalNode", 0x20c920, 32, 0xb77c4095,
     reinterpret_cast<void *>(&cAStarNodeAdapters::ConstructPortal)},
    {"nPathPlanner_cAStarGraphNode_cAStarGraphNode", 0x20d540, 32, 0xdd77898c,
     const_cast<uint8_t *>(&PP_cAStarGraphNode_Destructor)},
    {"nPathPlanner_cQuadTreeCell_cQuadTreeCell", 0x205200, 32, 0xb01aedc9,
     reinterpret_cast<void *>(&cQuadTreeCellAdapters::Construct)},
    {"nPathPlanner_cQuadTreeCell_operator_new", 0x2053b0, 32, 0xc103350f,
     reinterpret_cast<void *>(static_cast<void *(*)(size_t)>(&cQuadTreeCell::operator new))},
    {"nPathPlanner_cQuadTreeCell_operator_delete", 0x2053e0, 32, 0xe1639bd8,
     reinterpret_cast<void *>(static_cast<void (*)(void *)>(&cQuadTreeCell::operator delete))},
    {"nPathPlanner_cQuadTreeCell_Init", 0x206760, 32, 0xe678a1e2, MemberAddress(&cQuadTreeCell::Init)},
    {"nPathPlanner_cQuadTreeCell_SetChild", 0x206d30, 32, 0xc4287bd4, MemberAddress(&cQuadTreeCell::SetChild)},
    {"nPathPlanner_cQuadTreeCell_Recompute", 0x206d90, 32, 0xc678859a, MemberAddress(&cQuadTreeCell::Recompute)},
    {"nPathPlanner_cQuadTreeCell_Uniform", 0x2064d0, 32, 0xad30bba6, MemberAddress(&cQuadTreeCell::Uniform)},
    {"nPathPlanner_cQuadTreeCell_HasCallbackEdge", 0x206480, 32, 0x0be5b371, MemberAddress(&cQuadTreeCell::HasCallbackEdge)},
    {"nPathPlanner_cQuadTreeCell_HasSide1Edge", 0x2063e0, 32, 0x1fc8ac38, MemberAddress(&cQuadTreeCell::HasSide1Edge)},
    {"nPathPlanner_cQuadTreeCell_HasSide0Edge", 0x206430, 32, 0x726d9c11, MemberAddress(&cQuadTreeCell::HasSide0Edge)},
    {"nPathPlanner_cQuadTreeCell_FindPortalEdge", 0x206070, 32, 0x9f0326ce, MemberAddress(&cQuadTreeCell::FindPortalEdge)},
    {"nPathPlanner_cQuadTreeCell_CrossPortal", 0x206a90, 32, 0xf77406b1, MemberAddress(&cQuadTreeCell::CrossPortal)},
    {"nPathPlanner_cPortal_IsClosed", 0x204e70, 12, 0xcf2e59c0, MemberAddress(&cPortal::IsClosed)},
    {"nPathPlanner_cPortal_SetClosed", 0x204da0, 16, 0x06c2324a, MemberAddress(&cPortal::SetClosed)},
    {"nPathPlanner_cPortal_SideOf", 0x204db0, 32, 0x2bb5c935, MemberAddress(&cPortal::SideOf)},
    {"nPathPlanner_cAStarPortalNode_IsBlockedFromHere", 0x20d000, 32, 0x2bdb4916,
     MemberAddress(&cAStarPortalNode::IsBlockedFromHere)},
    {"nPathPlanner_cPortal_IsBlocked", 0x204e80, 32, 0x7d0b06c3, MemberAddress(&cPortal::IsBlocked)},
    {"nPathPlanner_cAStarSearch_Search", 0x20b3e0, 32, 0x93ea1b3c, MemberAddress(&cAStarSearch::Search)},
    {"nPathPlanner_cAStarSearch_BuildPath", 0x20b220, 32, 0x765fdda0, MemberAddress(&cAStarSearch::BuildPath)},
    {"FUN_a02074d0", 0x2074d0, 32, 0xfe479b92, const_cast<uint8_t *>(&PP_cQuadTree_Constructor)},
    {"FUN_a0207730", 0x207730, 32, 0x2a311e37, const_cast<uint8_t *>(&PP_cQuadTree_Destructor)},
    {"nPathPlanner_cQuadTree_QueryInterface", 0x209980, 32, 0xe79e38a7, reinterpret_cast<void *>(&cQuadTreeAdapters::QueryInterface)},
    {"nPathPlanner_cQuadTree_Release", 0x2099b0, 32, 0x9cc6e767, reinterpret_cast<void *>(&cQuadTreeAdapters::Release)},
    {"nPathPlanner_cQuadTree_vf4", 0x209de0, 32, 0xbec49ba8, reinterpret_cast<void *>(&cQuadTreeAdapters::SetSummaryMode)},
    {"FUN_a0207d80", 0x207d80, 32, 0xf160f734, MemberAddress(&cQuadTree::MakeCell)},
    {"FUN_a02081c0", 0x2081c0, 32, 0x9d7d31a6, MemberAddress(&cQuadTree::RecycleCells)},
    {"FUN_a0207ea0", 0x207ea0, 32, 0xf6095a57, MemberAddress(&cQuadTree::ClearSummaries)},
    {"FUN_a0208290", 0x208290, 32, 0x49341df7, MemberAddress(&cQuadTree::Summarize)},
    {"FUN_a0207960", 0x207960, 16, 0xb5ff66a4, MemberAddress(&cQuadTree::SummarizeCell)},
    {"FUN_a02099e0", 0x2099e0, 32, 0x5074670e, MemberAddress(&cQuadTree::RemoveSummary)},
    {"FUN_a020a390", 0x20a390, 32, 0xff2a3a65, MemberAddress(&cQuadTree::RefreshCaches)},
    {"FUN_a020a220", 0x20a220, 9, 0xd277fcf4, MemberAddress(&cQuadTree::RefreshAllCaches)},
    {"FUN_a0209280", 0x209280, 23, 0xf8c816fa, MemberAddress(&cQuadTree::Lock)},
    {"FUN_a0209310", 0x209310, 32, 0x722b6775, MemberAddress(&cQuadTree::InvalidatePortalCells)},
    {"FUN_a0208790", 0x208790, 32, 0xd24f93ad, MemberAddress(&cQuadTreeCell::Square)},
    {"FUN_a0206cc0", 0x206cc0, 5, 0x709d9eb7, MemberAddress(&cQuadTreeCell::MarkCostDirty)},
    {"FUN_a0206b80", 0x206b80, 32, 0x6af0e637, MemberAddress(&cQuadTreeCell::CrossesPortal)},
    {"FUN_a0207970", 0x207970, 32, 0xb6d74afd, MemberAddress(&cQuadTree::AddEdge)},
    {"FUN_a0208140", 0x208140, 32, 0x309cb0d2, MemberAddress(&cQuadTree::EdgeCount)},
    {"FUN_a0208830", 0x208830, 32, 0x09067c7c, MemberAddress(&cQuadTree::Init)},
    {"FUN_a02092a0", 0x2092a0, 32, 0x34886b21, MemberAddress(&cQuadTree::InvalidateCallbackEdges)},
    {"FUN_a0209c70", 0x209c70, 32, 0xc0455a06, MemberAddress(&cQuadTree::RemoveEdge)},
    {"FUN_a02085f0", 0x2085f0, 32, 0x8df08a1d, MemberAddress(&cQuadTree::CellAt)},
    {"FUN_a0207fc0", 0x207fc0, 32, 0x1a795754, MemberAddress(&cQuadTree::LinkNode)},
    {"FUN_a0208440", 0x208440, 32, 0x2f953632, MemberAddress(&cQuadTree::PathCost)},
    {"FUN_a0208cc0", 0x208cc0, 32, 0x3a042a4f, MemberAddress(&cQuadTree::SegmentBlocked)},
    {"FUN_a0208ec0", 0x208ec0, 32, 0x80be886c, MemberAddress(&cQuadTree::SegmentUniformCost)},
    {"FUN_a0209560", 0x209560, 32, 0xc0a39bf0, MemberAddress(&cQuadTree::PushOut)},
    {"FUN_a020a400", 0x20a400, 28, 0x377a773c, MemberAddress(&cQuadTree::LinkAllCells)},
    // Lane 261213k (row WL-P1f1): the planner itself. Its factory is hooked (our planner and its compiler table reach
    // our slots and helpers, in effect through callers); so are the portal and node helpers and the cell's obstacle
    // report, which the unreplaced planner helpers (WL-P1f2) call directly.
    {"nPathPlanner_cPathPlanner_Create", 0x1fed50, 32, 0x63dff5ce, reinterpret_cast<void *>(&cPathPlanner::Create)},
    {"nPathPlanner_cPortal_DetachNodes", 0x204fa0, 32, 0xb0a405b0, MemberAddress(&cPortal::DetachNodes)},
    {"nPathPlanner_cAStarPortalNode_Detach", 0x20d190, 30, 0xe3f1998a, MemberAddress(&cAStarPortalNode::Detach)},
    {"nPathPlanner_cQuadTreeCell_ReportObstacles", 0x206160, 32, 0x937f8655,
     MemberAddress(&cQuadTreeCell::ReportObstacles)},
    // Lanes 261213s and 261213zh (rows WL-P1f2a, WL-P1f2b): the link and portal helpers, the path builder and its
    // smoothing passes are reached only from our planner (callers).
};
REGISTER_HOOKS(kHooks);

} // namespace
