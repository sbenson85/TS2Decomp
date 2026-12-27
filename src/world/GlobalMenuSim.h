#pragma once
#include "game/owned.h"

class cEdithObjectTestSim;
struct ServiceRefVector;

TS2_OWNED_STATIC(cEdithObjectTestSim *, 10da960);
TS2_OWNED_STATIC(ServiceRefVector *, 10da964);

// The interaction gather whose menu is being built (simantics/EdithObjectTestSimGather.cpp publishes itself here while
// it runs), null otherwise.
inline cEdithObjectTestSim *&GlobalMenuSim() { return ts2_rva_10da960; }

// The list that gather fills: the interactions of action strings made meanwhile join it (AddActionStringInteraction).
// Not cleared with GlobalMenuSim(), so it only means something while that one is set.
inline ServiceRefVector *&GlobalMenuList() { return ts2_rva_10da964; }

// 0x4519b0: forgets it. The route manager does so when a lot has loaded.
void __cdecl ClearGlobalMenuSim();
