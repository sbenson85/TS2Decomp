#pragma once
// What the parts of cTSWinProcLivePanel (cTSWinProcLivePanel*.size.cpp) share, some of it with
// cTSWinProcLivePetPanel. Not for other files.
#include "game/vtable.h"
#include "gz/cGZWin.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIBridge.h"
#include "ui/cTSWinProcLivePanel.h"

#include <cstdint>

namespace live_panel {

using SubPanel = cTSWinProcLivePanel::SubPanel;

// Controls that more than one part uses.
constexpr uint32_t kMoodTriggers[2] = {0x49064809, 0x4906480a}; // over the mood bars: the callout, and a click for motives
constexpr uint32_t kAspirationTrigger = 0xbb0001;
constexpr uint32_t kInfluenceTrigger = 0xcc0001;
constexpr uint32_t kLifetimeTrigger = 0xaa0001;
constexpr uint32_t kFirstInfluenceBar = 0xce9375a1;
constexpr uint32_t kFirstYear = 0xee9af901; // the parts of the years of college
constexpr uint32_t kGraduatePart = 0xee9af905;
constexpr uint32_t kVacationBarHost = 0x1320bd2a;
constexpr uint32_t kVacationBarChild = 0x1320bd2b;

// The marks of the aspirations, which also open and close the wants, and the aspiration each stands for.
struct AspirationMark {
    uint32_t mWindow;
    int16_t mAspiration;
};
constexpr AspirationMark kAspirationMarks[] = {
    {0xcd8b8b13, 0x1},  {0xcd8b8b11, 0x2},  {0xcd8b8b14, 0x4},  {0xcd8b8b15, 0x10},
    {0xcd8b8b16, 0x40}, {0xcd8b8b12, 0x20}, {0xcd8b8b17, 0x80}, {0xcd8b8b18, 0x100}};

// Of the parts with the days left in an age (cTSWinProcLivePanel::AgePart).
constexpr uint32_t kAgePartWindows[cTSWinProcLivePanel::kAgePartCount] = {
    0xad8a9f0b, 0xad8a9f0c, 0xad8a9f0d, 0xad8a9f0e, 0xad8a9f0f, 0xad8a9f1d,
    0xad8a9f1e, 0xad8a9f1f, 0xad8a9f1a, 0xad8a9f1b, 0xad8a9f1c};

// The buttons of the sub-panels, by SubPanel (0x63f15a).
constexpr uint32_t kSubPanelButtons[cTSWinProcLivePanel::kSubPanelCount] = {0x0d8ab291, 0x17defbf5, 0x57defbf4,
                                                                            0x47defbf2, 0x8b85ba4e, 0x8b85badd};
// Their windows (0x63f1fc).
constexpr uint32_t kSubPanelWindows[cTSWinProcLivePanel::kSubPanelCount] = {0x49064905, 0x49065002, 0x49065003,
                                                                            0x49064820, 0x49064800, 0xc11f0009};

constexpr uint32_t kPlaysBackwards = 8; // for cITSWinAnimatedBMP::SetFaceFlag

inline cITSMainToolbar *Toolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }

inline cITSUIBridge *Bridge()
{
    cITSGlobals *const globals = TSGlobals();
    return globals ? static_cast<cITSUIBridge *>(globals->GetUIBridge()) : nullptr;
}
inline cITSPerson *SelectedPerson()
{
    cITSUIBridge *const bridge = Bridge();
    return bridge ? bridge->GetSelectedPerson() : nullptr;
}
inline cITSWantSimulator *Wants()
{
    cITSGlobals *const globals = TSGlobals();
    return globals ? globals->GetWantFearService() : nullptr;
}

inline cIGZWin *WindowOf(cITSWinAnimatedBMP *animation) { return static_cast<cIGZWin *>(animation->GetWindow()); }

// Shows or hides the child `id` anywhere below `window`.
inline void ShowDescendant(cIGZWin *window, uint32_t id, bool shown)
{
    SetChildFlagNotify(As<ifaces::cIGZWin>(window), id, shown, 0);
}

void PlayOpenSound();
void PlayCloseSound();
void PlayPlatinumSound(bool isPlatinum); // the mood turns platinum, or does so no longer

} // namespace live_panel
