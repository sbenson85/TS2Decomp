#pragma once
#include "cas/cTSSimOutfitData.h"

// Whether two pets' coats are the same (RVAs 1.18.0.187). The lists of them compare through these.
namespace nTSCASCore {

bool operator==(const CoatLayer &a, const CoatLayer &b);       // 0x7530e8 (__thiscall in the game, `a` in ecx)
bool operator==(const CoatShapeMod &a, const CoatShapeMod &b); // 0x752b21 (__cdecl)
CoatShapeMod *CopyCoatShapeMod(CoatShapeMod *place, const CoatShapeMod &source); // a copy constructor

struct CoatEqualityAdapters {
    static bool __fastcall SameLayer(const CoatLayer *self, void *, const CoatLayer *other);
    static CoatShapeMod *__fastcall CopyShapeMod(CoatShapeMod *self, void *, const CoatShapeMod *source);
};

} // namespace nTSCASCore
