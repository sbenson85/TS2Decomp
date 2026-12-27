#pragma once
// cTSTutorialManager (0xa8 bytes; RVAs 1.18.0.187): the UI service behind the tutorials. It knows the episodes, starts
// the one picked, and does to the user interface what the tutorial's trees ask for: a panel with text, an arrow that
// bounces next to a window, windows shown or hidden, and trees run when a button is pressed.
//
// Faces (RTTI order):
//   +0    cTSUIService (game vtable 0xdf3518, 7 slots; mRefCount at +4)
//   +8    cITSTutorialManager (game vtable 0xdf3538, 20 slots)
//   +0xc  cIGZMessageTarget2 (game vtable 0xdf358c, 4 slots)
//
// Standalone shape: the factory 0x7232a2 is hooked, so every instance carries our compiler-emitted vtables, and the
// button listeners it makes carry theirs. Everything else is reached through it only, and trapped.
#include "game/owned.h"
#include "gz/cGZScriptableControlSet.h" // cIGZScriptableControlSet
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZWin.h"
#include "gz/cRZAutoRefCount.h"
#include "misc/ClassesRound4.h" // cTSUIService
#include "rz/MessageIdSet.h"
#include "rz/cRZStopwatch.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cIGZWinMessageFilter.h"
#include "ui/cITSTutorialManager.h"
#include "ui/cTSTutorialParser.h" // cITSTutorialEpisodeInfo
#include "ui/cTSWinProcTutorialDialog.h"
#include "ui/cTSWinProcTutorialProgressDialog.h"

#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <vector>

class cITSPersistSystem;

// cTSEdithWinEventListener (0x14 bytes; game vtable 0xdf35a0, 5 slots): tells the tutorial manager, with a message, that
// a button was pressed. It hangs on the window that the button's commands go to.
class cTSEdithWinEventListener : public cIGZWinMessageFilter {
public:
    static constexpr uint32_t kSize = 0x14;
    static constexpr uint32_t kOriginalVTable = 0xdf35a0;
    static const void *OwnVTable();

    // 0x722ba4: `command` and `controlId` are the first two parameters of the command message to listen for, the other
    // two the object and its tree that the manager is to run then.
    cTSEdithWinEventListener(int32_t command, int32_t controlId, int16_t objectId, int16_t treeId);

    cTSEdithWinEventListener(const cTSEdithWinEventListener &) = delete;
    cTSEdithWinEventListener &operator=(const cTSEdithWinEventListener &) = delete;

    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0x723782
    uint32_t AddRef() override;                              // slot 1, folded 0x148fb0
    uint32_t Release() override;                             // slot 2, folded 0x723ae0
    // slot 3, 0x723110: always false, the window gets the message too.
    bool FilterMessage(ifaces::cIGZWin *window, WindowMessage *message) override;
    virtual ~cTSEdithWinEventListener(); // 0x722cf3 (deleting: slot 4, 0x722ded)

private:
    uint32_t mRefCount = 0; // +0x04
    int32_t mCommand;       // +0x08
    int32_t mControlId;     // +0x0c
    int16_t mObjectId;      // +0x10
    int16_t mTreeId;        // +0x12
};
static_assert(sizeof(cTSEdithWinEventListener) == cTSEdithWinEventListener::kSize, "layout");

class cTSTutorialManager : public cTSUIService, public cITSTutorialManager, public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0xa8;
    static constexpr uint32_t kOriginalVTable = 0xdf3518;
    static constexpr uint32_t kOriginalManagerVTable = 0xdf3538;
    static constexpr uint32_t kOriginalMessageTargetVTable = 0xdf358c;
    static constexpr uint32_t kClassId = 0x4cd9da94;

    // The messages it listens to. A listener's button was pressed: data 1 is the object's id, data 2 the tree's.
    static constexpr uint32_t kMsgRunObjectTree = 0x8d86bf62;
    static constexpr uint32_t kMsgClearListeners = 0xcdafda21;

    static const void *OwnVTable();
    static const void *OwnManagerVTable();
    static const void *OwnMessageTargetVTable();

    cTSTutorialManager();                    // 0x722bd3
    ~cTSTutorialManager() noexcept override; // 0x722cfa (deleting: slot 6, 0x722e0c)

    cTSTutorialManager(const cTSTutorialManager &) = delete;
    cTSTutorialManager &operator=(const cTSTutorialManager &) = delete;

    // 0x7232a2 (cdecl): the COM factory; a new object's +8 face.
    static cITSTutorialManager *__cdecl Create();

    // cIGZUnknown, of all faces
    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0x7237ba (thunks 0x7237f7, 0x7237ff)
    uint32_t AddRef() override { return cTSUIService::AddRef(); }
    uint32_t Release() override { return cTSUIService::Release(); }

    // cITSUIService
    bool Init() override;                   // slot 3, 0x723329
    bool Shutdown() override;               // slot 4, 0x7241e6
    bool OnTick(uint32_t counter) override; // slot 5, 0x723541: moves the arrow

    // cITSTutorialManager
    bool Load() override;                                                        // slot 3, 0x723807
    uint32_t GetEpisodeCount() override { return static_cast<uint32_t>(mEpisodes.size()); } // slot 4, folded 0x153ad0
    cITSTutorialEpisodeInfo *GetEpisode(uint32_t index) override;                // slot 5, folded 0x7232e8
    bool StartTutorial(cITSTutorialEpisodeInfo *episode) override;               // slot 6, 0x72354b
    bool ChooseTutorial(int32_t selected, uint32_t *result) override;            // slot 7, 0x724120
    bool SaveWindowEnabledState(cIGZWin *window) override;                       // slot 8, 0x723bac
    bool RestoreWindowEnabledState(cIGZWin *window) override;                    // slot 9, 0x723b4b
    bool SetWindowEnabled(cIGZWin *window, bool enabled) override;               // slot 10, 0x723d78
    bool SetWindowVisible(cIGZWin *window, bool visible) override;               // slot 11, 0x723d8f
    bool PressButton(cIGZWin *button) override;                                  // slot 12, 0x722e2e
    bool RegisterWindowEventListener(cIGZWin *button, int16_t objectId, int16_t treeId) override; // slot 13, 0x723c33
    void ClearWindowEventListeners() override;                                   // slot 14, 0x723af7
    bool SetHighlightWindow(cIGZWin *window) override;                           // slot 15, 0x723dce
    void ShowMessage(const cIGZString *title, const cRZString *bodyText, uint32_t pictureInstance, int32_t step,
                     int32_t total, bool modal) override;                        // slot 16, 0x724055
    void HideMessage() override;                                                 // slot 17, 0x723305
    void SetMessagesEnabled(bool enabled) override;                              // slot 18, 0x723db1
    cITSNeighborhoodInfo *GetReturnNeighborhood() override { return mReturnNeighborhood; } // slot 19, folded 0x24bde0

    // cIGZMessageTarget2
    bool DoMessage(void *message) override; // slot 3, 0x72319f

private:
    // How far the player got with an episode; kept in the episode (its slots 3 and 13, SetUnidentified90 and
    // GetUnidentified90). For an episode with a lot it is a global of the lot's simulator, so other values can occur.
    enum EpisodeState : uint32_t {
        kNotStarted = 0,
        kComplete = 2,
        kLocked = 4, // an episode before it is not complete
    };

    // 0x723345: reads the episodes from the definition files when there are none; whether there are any.
    bool LoadEpisodes();
    void LoadEpisodeState(cITSPersistSystem *persist, cITSTutorialEpisodeInfo *episode); // inline in 0x723807
    // 0x722fc7: whether there is a family the player made in the tutorial neighbourhood, and only one.
    bool IsCasTutorialComplete();

    cIGZWin *ArrowWindow() const { return static_cast<cIGZWin *>(mArrow->GetWindow()); }
    // The parts of SetHighlightWindow (0x723dce, where they are inline). The first puts the arrow on the side of
    // `target` where there is room for it and answers the id of its picture; the last shows it with that picture.
    uint32_t ChooseArrowSide(const cGZRect &target, cIGZWin *mainWindow);
    bool MakeArrow(cIGZWin *mainWindow);
    void ShowArrow(cIGZBuffer *picture);
    // 0x722e6a: the arrow's place at this time; it hides with the window it points at.
    void UpdateArrow();

    std::vector<cRZAutoRefCount<cITSTutorialEpisodeInfo>> mEpisodes; // +0x10
    // The listeners by the button they listen for (not counted: a button may be gone).
    std::unordered_map<cIGZWin *, cRZAutoRefCount<cTSEdithWinEventListener>> mListeners; // +0x1c
    // Unused: +0x3c and +0x40 are cleared by the constructor (0x722bd3), and the destructor (0x722cfa) releases +0x3c;
    // none of the class's 28 functions reads or sets any of the four.
    cRZAutoRefCount<cIGZUnknown> mUnidentified3c;             // +0x3c
    uint32_t mUnidentified40 = 0;                             // +0x40
    uint32_t mUnidentified44 = 0, mUnidentified48 = 0;        // +0x44 DEVIATION(init): 0x722bd3 leaves the two unset
    cRZAutoRefCount<cIGZWinBitmap> mArrow;                    // +0x4c
    cRZAutoRefCount<cIGZWin> mHighlightWindow;                // +0x50
    // DEVIATION(init): 0x722bd3 leaves the numbers from here to mArrowSideY and mArrowDistance unset.
    int32_t mTargetX = 0, mTargetY = 0;                       // +0x54 the middle of the highlighted window
    int32_t mArrowSideX = 0, mArrowSideY = 0;                 // +0x5c the side the arrow is on: -1 left or above, 1
    alignas(8) cRZStopwatch mArrowWatch;                      // +0x68 the time of the arrow's bounce (its counts are 64-bit)
    int32_t mArrowDistance = 0;                               // +0x80 from the target, before the bounce
    cRZAutoRefCount<cITSTutorialEpisodeInfo> mCurrentEpisode; // +0x84
    cRZAutoRefCount<cIGZScriptableControlSet> mDialogControls; // +0x88
    cRZAutoRefCount<cITSWinProcTutorialDialog> mDialog;       // +0x8c the list of episodes
    cRZAutoRefCount<cTSWinProcTutorialProgressDialog> mMessagePanel; // +0x90
    MessageIdSet mMessageIds;                                 // +0x94
    cITSNeighborhoodInfo *mReturnNeighborhood = nullptr;      // +0x9c
    bool mLoaded = false;                                     // +0xa0
    bool mMessagesEnabled = true;                             // +0xa1

    static void CheckLayout();
};

extern "C" const OwnedVTable ts2_cTSEdithWinEventListener_vftable;
extern "C" const OwnedVTable ts2_cTSTutorialManager_vftable;
extern "C" const OwnedVTable ts2_cTSTutorialManager_manager_vftable;
extern "C" const OwnedVTable ts2_cTSTutorialManager_msgtarget_vftable;
inline const void *cTSEdithWinEventListener::OwnVTable() { return &ts2_cTSEdithWinEventListener_vftable; }
inline const void *cTSTutorialManager::OwnVTable() { return &ts2_cTSTutorialManager_vftable; }
inline const void *cTSTutorialManager::OwnManagerVTable() { return &ts2_cTSTutorialManager_manager_vftable; }
inline const void *cTSTutorialManager::OwnMessageTargetVTable() { return &ts2_cTSTutorialManager_msgtarget_vftable; }
