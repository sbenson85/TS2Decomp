// What Create-a-Sim's panels of pets and babies share (src/ui/CASPetPanelParts.h).
#include "ui/CASPetPanelParts.h"

#include "gz/cGZWin.h" // SetChildFlagNotify
#include "ifaces/cIGZWin.h"

#include <algorithm>

namespace nTSUICAS {

void AddPanel(cTSUICASComponent &panel, cITSUICASComponent *inner)
{
    const auto isInner = [&](const cRZAutoRefCount<cITSUICASComponent> &known) { return known.Get() == inner; };
    if (std::any_of(panel.mPanels.begin(), panel.mPanels.end(), isInner)) return;
    if (panel.mSimEditor) inner->Init(panel.mSimEditor);
    panel.mPanels.emplace_back(inner);
}

void SetSliderHandler(cTSUIWinHandler &panel, uint32_t sliderId, cTSUISliderHandler handler)
{
    panel.mSliderHandlers[sliderId] = handler;
}

bool HasTab(const cTSUITabGroup &tabs, uint32_t tabId)
{
    const auto tab = tabs.mTabs.find(tabId);
    return tab != tabs.mTabs.end() && tab->second.mButton;
}

cRZAutoRefCount<cITSUICASComponentOverlays> TakeOverlaysPanel(cTSUICASComponent &target, uint32_t id)
{
    cRZAutoRefCount<cITSUICASComponentOverlays> overlays;
    const cRZAutoRefCount<ifaces::cIGZWin> window(target.GetChildWindowFromIDRecursive(id));
    if (window && window->QueryInterface(cITSUICASComponentOverlays::kIid, overlays.AsPPVoid())) {
        overlays->SetTarget(&target);
        AddPanel(target, overlays->GetComponent());
    }
    return overlays;
}

void ShowChild(cTSUICASComponent &panel, uint32_t id, bool shown) { SetChildFlagNotify(panel.GetWindow(), id, shown, false); }

// ---- the game's RVAs -------------------------------------------------------------------------------------------------

void __fastcall CASPetPanelPartsAdapters::AddPanel(cTSUICASComponent *panel, void *, cITSUICASComponent *inner)
{
    nTSUICAS::AddPanel(*panel, inner);
}
void __fastcall CASPetPanelPartsAdapters::SetSliderHandler(cTSUIWinHandler *panel, void *, uint32_t sliderId,
                                                           cTSUISliderHandler handler)
{
    nTSUICAS::SetSliderHandler(*panel, sliderId, handler);
}

} // namespace nTSUICAS
