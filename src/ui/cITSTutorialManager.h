#pragma once
#include "gz/cIGZUnknown.h"

#include <cstdint>

class cIGZString;
class cIGZWin;
class cITSNeighborhoodInfo;
class cITSTutorialEpisodeInfo;
class cRZString;

// cITSTutorialManager (iid 0x4cd9da98, 20 slots at +8 of cTSTutorialManager, game vtable 0xdf3538): the tutorials there
// are, the one that is played, and what its objects do to the user interface while it runs. The tutorial's trees reach it
// through the UI Text primitives (simantics/PrimT24.cpp and PrimSText.cpp, with the generated view of the same slots).
class cITSTutorialManager : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x4cd9da98;

    // ---- The episodes ----
    // Reads the episodes and how far the player got with each; true only the first time, when there are any.
    virtual bool Load() = 0;                                                       // slot 3, 0x723807
    virtual uint32_t GetEpisodeCount() = 0;                                        // slot 4, folded 0x153ad0
    virtual cITSTutorialEpisodeInfo *GetEpisode(uint32_t index) = 0;               // slot 5, folded 0x7232e8: not counted
    // Asks the game state controller for the episode's lot; false for an episode without one.
    virtual bool StartTutorial(cITSTutorialEpisodeInfo *episode) = 0;              // slot 6, 0x72354b
    // Shows the list of episodes, `selected` first, and starts the one picked. False when there is no dialog.
    virtual bool ChooseTutorial(int32_t selected, uint32_t *result) = 0;           // slot 7, 0x724120

    // ---- The windows a tutorial changes ----
    // The generated view (ifaces/cITSTutorialManager.h) still has the first guesses for slots 8 to 12: "visible" and
    // "enabled" there are the other way round, and its FocusWindow is PressButton.
    // Whether the window is enabled is kept in a property of the window, and put back from it.
    virtual bool SaveWindowEnabledState(cIGZWin *window) = 0;                      // slot 8, 0x723bac
    virtual bool RestoreWindowEnabledState(cIGZWin *window) = 0;                   // slot 9, 0x723b4b
    virtual bool SetWindowEnabled(cIGZWin *window, bool enabled) = 0;              // slot 10, 0x723d78
    virtual bool SetWindowVisible(cIGZWin *window, bool visible) = 0;              // slot 11, 0x723d8f
    // Posts the command that a press of `button` sends.
    virtual bool PressButton(cIGZWin *button) = 0;                                 // slot 12, 0x722e2e
    // Runs the object's tree each time `button` is pressed. A button has one listener: a new one replaces it.
    virtual bool RegisterWindowEventListener(cIGZWin *button, int16_t objectId, int16_t treeId) = 0; // slot 13, 0x723c33
    virtual void ClearWindowEventListeners() = 0;                                  // slot 14, 0x723af7
    // The arrow that bounces next to `window`; null takes it away.
    virtual bool SetHighlightWindow(cIGZWin *window) = 0;                          // slot 15, 0x723dce

    // ---- The panel with the tutorial's text ----
    virtual void ShowMessage(const cIGZString *title, const cRZString *bodyText, uint32_t pictureInstance, int32_t step,
                             int32_t total, bool modal) = 0;                       // slot 16, 0x724055
    virtual void HideMessage() = 0;                                                // slot 17, 0x723305
    // Without them neither the panel is shown nor the list of episodes (console and options).
    virtual void SetMessagesEnabled(bool enabled) = 0;                             // slot 18, 0x723db1

    // The neighbourhood StartTutorial was called in, to go back to; null from the chooser. Not counted.
    virtual cITSNeighborhoodInfo *GetReturnNeighborhood() = 0;                     // slot 19, folded 0x24bde0
};
