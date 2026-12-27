#pragma once
#include "ui/PetDialogShared.h"

#include <cstdint>

// The panels of the dialogs that edit a pet (cTSWinProcMakePetDialog, cTSWinProcPetVanityDialog, cTSWinProcChooseBreedDialog):
// windows of their scripts, in the order of the buttons that open them. Create-a-Sim's pet panels have the same ids
// (ui/cTSUISimEditorWindow.size.cpp). RVAs are 1.18.0.187.
namespace pet_editor {

enum Panel : uint32_t {
    kBreedPanel = 0xfeedca02,
    kHeadPanel = 0xfeedca03,
    kOverlayPanel = 0xfeedca04, // what the pet wears (cITSUICASComponentOverlays)
    kFeaturePanel = 0xfeedca05,
    kLastPanel = 0xfeedca07,
};
constexpr uint32_t kFirstPanelButton = 0x8c6b0001; // kBreedPanel's

constexpr uint32_t PanelOfButton(uint32_t button) { return button - kFirstPanelButton + kBreedPanel; }
constexpr uint32_t ButtonOfPanel(uint32_t panel) { return panel - kBreedPanel + kFirstPanelButton; }

// Of the buttons of the panels `first` to `last`, the one of the panel that is open goes on, the others off.
inline void ShowOpenPanel(const cTSWinProcBaseDialog *dialog, uint32_t first, uint32_t last, uint32_t open)
{
    for (uint32_t panel = first; panel <= last; ++panel)
        pet_dialogs::SetChildButtonOn(dialog, ButtonOfPanel(panel), panel == open);
}

} // namespace pet_editor
