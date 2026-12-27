#pragma once
// What Create-a-Sim's panels of pets and babies (cTSUICASComponentPetGenetics, ...PetCoatColors and ...BabyMaker) share: the
// panels inside a panel, its sliders, its tabs and its child windows. RVAs are 1.18.0.187.
#include "ui/cITSUICASComponentOverlays.h"
#include "ui/cTSUICASComponent.h"

#include <cstdint>

namespace nTSUICAS {

// 0x7569dd (a member of the panels' base in the game): `inner` is one of the panel's own from now on, and edits the Sim the
// panel edits. Nothing for one that it has.
void AddPanel(cTSUICASComponent &panel, cITSUICASComponent *inner);

// 0x755d7f (a member of the panels' base in the game): what the panel does when the slider moves.
void SetSliderHandler(cTSUIWinHandler &panel, uint32_t sliderId, cTSUISliderHandler handler);

// 0x745bf7 (a member of the tab group in the game): whether the script has the tab's button.
bool HasTab(const cTSUITabGroup &tabs, uint32_t tabId);

// The overlays panel of the child window `id`, for `target` to be told what is chosen in it. Null without one.
cRZAutoRefCount<cITSUICASComponentOverlays> TakeOverlaysPanel(cTSUICASComponent &target, uint32_t id);

// Shows or hides the child window.
void ShowChild(cTSUICASComponent &panel, uint32_t id, bool shown);

// The game's RVAs of the two that other panels call (src/hook/tables/cTSUICASComponentPanelsB.cpp).
struct CASPetPanelPartsAdapters {
    static void __fastcall AddPanel(cTSUICASComponent *panel, void *, cITSUICASComponent *inner);
    static void __fastcall SetSliderHandler(cTSUIWinHandler *panel, void *, uint32_t sliderId, cTSUISliderHandler handler);
};

} // namespace nTSUICAS
