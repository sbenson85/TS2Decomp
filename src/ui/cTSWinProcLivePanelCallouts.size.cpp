// The callouts of cTSWinProcLivePanel (src/ui/cTSWinProcLivePanel.h): what a bar's numbers mean, shown while the mouse is
// over the bar. Built /O1 as the game's.
#include "ui/cTSWinProcLivePanelInternal.h"

using namespace live_panel;

namespace {

constexpr uint32_t kDelay = 500; // milliseconds the mouse has to stay

// Where the callouts point; the mood's by whether the wants are shown.
constexpr uint32_t kAspirationAnchor = 0xcd8b8b20;
constexpr uint32_t kInfluenceAnchor = 0x8e9b1ab7;
constexpr uint32_t kLifetimeAnchor = 0x8e9b1ab8;
constexpr uint32_t kMoodAnchors[2] = {0x4906480d, 0x4906480e};

void Create(cRZAutoRefCount<cITSWinProcAspirationScorePopup> &callout)
{
    callout = new cTSWinProcAspirationScorePopup(0);
}
void Create(cRZAutoRefCount<cITSWinProcInfluenceScorePopup> &callout)
{
    callout = new cTSWinProcInfluenceScorePopup(0);
}
void Create(cRZAutoRefCount<cITSWinProcLTAScorePopup> &callout)
{
    callout = new cTSWinProcLTAScorePopup(0);
}
void Create(cRZAutoRefCount<cITSWinProcMoodPopup> &callout)
{
    callout = new cTSWinProcMoodPopup(0);
}

// The callout's popup, made the first time; null when its window does not load, which is tried again the next time.
template <class Popup> cITSWinProcPopup *PopupOf(cRZAutoRefCount<Popup> &callout)
{
    if (!callout) {
        Create(callout);
        if (!callout->AsPopup()->LoadWindow()) callout = nullptr;
    }
    return callout ? callout->AsPopup() : nullptr;
}

template <class Popup> void Hide(const cRZAutoRefCount<Popup> &callout)
{
    if (callout) callout->AsPopup()->Hide();
}

// Points the callout at the window `anchorId`, clear of the window `triggerId`, and answers with the latter.
ifaces::cIGZWin *Place(cITSWinProcPopup *popup, cIGZWin *panel, uint32_t anchorId, uint32_t triggerId)
{
    if (ifaces::cIGZWin *const anchor = panel->GetChildWindowFromIDRecursive(anchorId)) {
        const int32_t *const area = As<cIGZWin>(anchor)->GetScreenAreaPtr();
        popup->SetAnchorPosition(area[0], area[3], As<cIGZWin>(anchor)->GetWidth());
    }
    ifaces::cIGZWin *const trigger = panel->GetChildWindowFromIDRecursive(triggerId);
    if (trigger) popup->SetAvoidRect(As<cIGZWin>(trigger)->GetScreenAreaPtr());
    popup->SetParentWindow(panel);
    return trigger;
}

void ShowSoon(cITSWinProcPopup *popup, ifaces::cIGZWin *trigger)
{
    if (trigger) popup->RequestShow(trigger, kDelay);
    else popup->Show();
}

} // namespace

void cTSWinProcLivePanel::ShowCalloutOf(uint32_t trigger, bool show)
{
    switch (trigger) {
    case kLifetimeTrigger: show ? ShowLifetimeCallout() : HideLifetimeCallout(); break;
    case kAspirationTrigger: show ? ShowAspirationCallout() : HideAspirationCallout(); break;
    case kInfluenceTrigger: show ? ShowInfluenceCallout() : HideInfluenceCallout(); break;
    case kMoodTriggers[0]:
    case kMoodTriggers[1]: show ? ShowMoodCallout() : HideMoodCallout(); break;
    }
}

// The wide frame around the wants reaches higher than the narrow one, and so must the pointer.
int32_t cTSWinProcLivePanel::CalloutPointerDelta()
{
    if (!mWideWantsFrame || !mWideWantsFrame->IsVisible()) return 0;
    return mNarrowWantsFrame->GetTop() - mWideWantsFrame->GetTop();
}

void cTSWinProcLivePanel::ShowAspirationCallout()
{
    cITSWinProcPopup *const popup = PanelWindow() ? PopupOf(mAspirationCallout) : nullptr;
    if (!popup) return;
    ifaces::cIGZWin *const trigger = Place(popup, PanelWindow(), kAspirationAnchor, kAspirationTrigger);
    popup->SetPointerHeightDelta(CalloutPointerDelta());
    ShowSoon(popup, trigger);
}

void cTSWinProcLivePanel::ShowInfluenceCallout()
{
    cITSWinProcPopup *const popup = PanelWindow() ? PopupOf(mInfluenceCallout) : nullptr;
    if (!popup) return;
    ifaces::cIGZWin *const trigger = Place(popup, PanelWindow(), kInfluenceAnchor, kInfluenceTrigger);
    popup->SetPointerHeightDelta(CalloutPointerDelta());
    ShowSoon(popup, trigger);
}

void cTSWinProcLivePanel::ShowLifetimeCallout()
{
    cITSWinProcPopup *const popup = PanelWindow() ? PopupOf(mLifetimeCallout) : nullptr;
    if (!popup) return;
    ifaces::cIGZWin *const trigger = Place(popup, PanelWindow(), kLifetimeAnchor, kLifetimeTrigger);
    popup->SetPointerHeightDelta(CalloutPointerDelta());
    ShowSoon(popup, trigger);
}

void cTSWinProcLivePanel::ShowMoodCallout()
{
    cITSWinProcPopup *const popup = PanelWindow() ? PopupOf(mMoodCallout) : nullptr;
    if (!popup) return;
    ShowSoon(popup, Place(popup, PanelWindow(), kMoodAnchors[mShowsWants], kMoodTriggers[mShowsWants]));
}

void cTSWinProcLivePanel::HideAspirationCallout() { Hide(mAspirationCallout); }
void cTSWinProcLivePanel::HideInfluenceCallout() { Hide(mInfluenceCallout); }
void cTSWinProcLivePanel::HideMoodCallout() { Hide(mMoodCallout); }
void cTSWinProcLivePanel::HideLifetimeCallout() { Hide(mLifetimeCallout); }
