// The cost and size shown while building (src/ts/cTSUserToolWallFloorIndicators.h). Built for size, as the original is.
#include "ts/cTSUserToolWallFloorIndicators.h"

#include "ts/UserToolBuyBuildHelpers.h"
#include "ui/cTSWinSceneGraph.h"

namespace toolindicators {

// 0x78e149
void HideCost(cTSUserToolBuyBuild *tool) { tool->mSceneGraphWin->HideCostIndicator(); }

// 0x78e154
void HideDimensions(cTSUserToolBuyBuild *tool) { tool->mSceneGraphWin->HideDimensionsIndicator(); }

// 0x78e7c8
void ShowCost(cTSUserToolBuyBuild *tool, int32_t cost)
{
    tool->mSceneGraphWin->ShowCostIndicator(cost, !UserToolBuyBuildHelpers::CanAfford(cost));
}

// 0x78e7ee
void ShowRectangle(cTSUserToolBuyBuild *tool, int32_t x1, int32_t y1, int32_t x2, int32_t y2, bool diagonal)
{
    tool->mSceneGraphWin->ShowRectDimensions(x1, y1, x2, y2, diagonal);
}

// 0x78e7fd
void ShowLength(cTSUserToolBuyBuild *tool, float length) { tool->mSceneGraphWin->ShowLengthDimensions(length); }

// ---- hook entry points ----

void __fastcall Adapters::HideCost(cTSUserToolBuyBuild *tool, void *) { toolindicators::HideCost(tool); }
void __fastcall Adapters::HideDimensions(cTSUserToolBuyBuild *tool, void *) { toolindicators::HideDimensions(tool); }
void __fastcall Adapters::ShowCost(cTSUserToolBuyBuild *tool, void *, int32_t cost)
{
    toolindicators::ShowCost(tool, cost);
}
void __fastcall Adapters::ShowRectangle(cTSUserToolBuyBuild *tool, void *, int32_t x1, int32_t y1, int32_t x2, int32_t y2,
                                        bool diagonal)
{
    toolindicators::ShowRectangle(tool, x1, y1, x2, y2, diagonal);
}
void __fastcall Adapters::ShowLength(cTSUserToolBuyBuild *tool, void *, float length)
{
    toolindicators::ShowLength(tool, length);
}

} // namespace toolindicators
