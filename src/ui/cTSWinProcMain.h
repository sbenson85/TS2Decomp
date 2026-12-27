#pragma once
#include "game/owned.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinProc.h"
#include "gz/cRZAutoRefCount.h"
#include "ui/cRZWinKeyAccelerator.h"
#include "ui/cTSUIAcceleratorManager.h"

#include <cstddef>
#include <cstdint>

class cIGZString;

// The neighbourhood chooser's notices have not been shown yet.
TS2_OWNED_STATIC(bool, 101e234);

// The main window procedure, as the UI makes it: nothing but cIGZUnknown is asked of this face.
class cITSWinProcMain : public cIGZUnknown {};

// cTSWinProcMain (COM class 0x57aa295e, 0x28 bytes; RVAs 1.18.0.187): the procedure of the game's main window. It fills the
// window with one thing at a time, as the game state controller says where the game is: the loading screen, the
// neighbourhood chooser, a neighbourhood, a lot or create-a-Sim. It also keeps the keys that work everywhere
// (accelerator tables, whose commands come back to it as messages).
//   +0x00 cIGZWinProc (the game's vtable 0xde1774, 12 slots)
//   +0x04 cITSWinProcMain (0xde17a8)
//   +0x08 cIGZMessageTarget2 (0xde17b8)
//
// A real class. The game makes one only through the COM factory, which is hooked, so every slot is in effect.
class cTSWinProcMain : public cIGZWinProc, public cITSWinProcMain, public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0x28;
    static constexpr uint32_t kOriginalVTable = 0xde1774;
    static constexpr uint32_t kOriginalMainVTable = 0xde17a8;
    static constexpr uint32_t kOriginalMessageTargetVTable = 0xde17b8;
    static const void *OwnVTable();
    static const void *OwnMainVTable();
    static const void *OwnMessageTargetVTable();

    static constexpr uint32_t kMsgTransitionOver = 0xaefc1192; // the keys work again
    static constexpr uint32_t kMsgCoverScreen = 0xcdf19382;    // data 1: 0 for no longer

    static cITSWinProcMain *__cdecl Create(); // 0x6144be: the COM factory

    cTSWinProcMain(); // 0x613856

    // cIGZUnknown, shared by the three faces.
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x614d81
    uint32_t AddRef() override { return ++mRefCount; }       // slot 1, folded 0x15e520
    uint32_t Release() override;                             // slot 2, folded 0x23d140

    // cIGZWinProc
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x613c55
    bool HandlesMessage(ifaces::cIGZWin *, uint32_t, uint32_t, uint32_t, uint32_t) override { return false; } // folded

    // Its own virtuals: the window's messages. An argument without a name is not used.
    virtual bool OnAttached(cIGZWin *window, const WindowMessage *);  // slot 5, 0x614db9
    virtual bool OnDetached(cIGZWin *, const WindowMessage *);        // slot 6, 0x614f15
    virtual bool OnLayout(cIGZWin *window, const int32_t *area);      // slot 7, 0x614f6e
    virtual bool OnActivated(cIGZWin *, const WindowMessage *);       // slot 8, 0x614fc7
    virtual bool OnTeardown(cIGZWin *window, const WindowMessage *);  // slot 9, 0x614fd1
    virtual ~cTSWinProcMain() noexcept;                               // slot 10, 0x61394c (0x6138af)
    // slot 11, 0x6145fe: a command of the accelerator tables, or of a control of the window. False for one it does not know.
    virtual bool OnCommand(uint32_t command);

    cTSWinProcMain(const cTSWinProcMain &) = delete;
    cTSWinProcMain &operator=(const cTSWinProcMain &) = delete;

    // cIGZMessageTarget2
    bool DoMessage(void *message) override; // slot 3, 0x61396b

    // Each takes away what the main window shows and puts something else up.
    void ShowNeighborhoodChooser(cIGZWin *window, bool openLearn);          // 0x614187
    void ShowNeighborhood(cIGZWin *window, bool isInTransition);            // 0x613f76
    void ShowLot(cIGZWin *window, bool startPaused);                        // 0x613e64
    void ShowCreateASim(cIGZWin *window);                                   // 0x613d82
    void ShowBlackScreen(cIGZWin *window);                                  // 0x614096: the game is quitting
    void ShowTransitionScreen(cIGZWin *window, uint32_t procClass, uint32_t windowId, uint32_t transition); // 0x614373
    static void __stdcall ClearScreen(cIGZWin *window);                     // 0x61453c

    // The chooser's notices, once: about custom content, then about what is missing.
    void ShowStartNotices();       // 0x6149d7
    void WarnAboutMissingPacks();  // 0x614b22
    // 0x614501: a bit for each expansion or stuff pack that a neighbourhood of the player's needs.
    static uint32_t __cdecl GetNeededPacks();
    // 0x614be8: asks the player whether to go on; false for no, after asking the game to quit.
    static bool __stdcall ConfirmMissingPack(const cIGZString *text);

    uint32_t mRefCount = 0;                                   // +0x0c
    bool mHasScreen = false;                                  // +0x10: something was put up
    bool mShowsWaitCursor = false;                            // +0x11: since the last layout, until it is painted
    bool mIsInTransition = false;                             // +0x12: a transition screen is up; the keys do nothing
    cRZAutoRefCount<cIGZUnknown> mGraphicSystem;              // +0x14
    cRZAutoRefCount<cITSUIAcceleratorManager> mAccelerators;  // +0x18
    cRZAutoRefCount<cIGZWinKeyAccelerator> mCheatKeys;        // +0x1c: only while testing cheats are enabled
    cRZAutoRefCount<cIGZWinKeyAccelerator> mKeys;             // +0x20
    cRZAutoRefCount<cIGZWin> mCover;                          // +0x24: over everything, with the wait cursor

private:
    void CoverScreen(bool on);
};
static_assert(sizeof(cTSWinProcMain) == cTSWinProcMain::kSize, "size");
static_assert(offsetof(cTSWinProcMain, mRefCount) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcMain, mIsInTransition) == 0x12, "layout");
static_assert(offsetof(cTSWinProcMain, mGraphicSystem) == 0x14, "layout");
static_assert(offsetof(cTSWinProcMain, mCover) == 0x24, "layout");

extern "C" const OwnedVTable ts2_cTSWinProcMain_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcMain_main_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcMain_target_vftable;
inline const void *cTSWinProcMain::OwnVTable() { return &ts2_cTSWinProcMain_vftable; }
inline const void *cTSWinProcMain::OwnMainVTable() { return &ts2_cTSWinProcMain_main_vftable; }
inline const void *cTSWinProcMain::OwnMessageTargetVTable() { return &ts2_cTSWinProcMain_target_vftable; }
