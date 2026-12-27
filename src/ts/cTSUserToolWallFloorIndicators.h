#pragma once
// What the wall and floor tools show beside the mouse in the scene window: the cost and the size of what is being built.
// They are members of cTSUserToolBuyBuild in the original (__thiscall, `tool` is its this); the scene window is not
// checked for null. RVAs are 1.18.0.187.
#include "ts/UserTools.h"

#include <cstdint>

namespace toolindicators {

void HideCost(cTSUserToolBuyBuild *tool);       // 0x78e149
void HideDimensions(cTSUserToolBuyBuild *tool); // 0x78e154
// 0x78e7c8 (ret 4): the cost, marked when the family cannot pay it.
void ShowCost(cTSUserToolBuyBuild *tool, int32_t cost);
// 0x78e7ee (ret 0x14): the sides of the rectangle between two corners; `diagonal`: turned by 45 degrees.
void ShowRectangle(cTSUserToolBuyBuild *tool, int32_t x1, int32_t y1, int32_t x2, int32_t y2, bool diagonal);
// 0x78e7fd (ret 4): the length of a line.
void ShowLength(cTSUserToolBuyBuild *tool, float length);

struct Adapters {
    static void __fastcall HideCost(cTSUserToolBuyBuild *tool, void *);
    static void __fastcall HideDimensions(cTSUserToolBuyBuild *tool, void *);
    static void __fastcall ShowCost(cTSUserToolBuyBuild *tool, void *, int32_t cost);
    static void __fastcall ShowRectangle(cTSUserToolBuyBuild *tool, void *, int32_t x1, int32_t y1, int32_t x2, int32_t y2,
                                         bool diagonal);
    static void __fastcall ShowLength(cTSUserToolBuyBuild *tool, void *, float length);
};

} // namespace toolindicators
