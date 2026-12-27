#pragma once
#include "game/owned.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZWin.h"
#include "rz/MessageIdSet.h"
#include "rz/cRZWinProc4.h"
#include "ui/cITSWinProcSceneGraph.h"
#include "ui/cITSWinProcUCP.h"

#include <cstddef>
#include <cstdint>

class cIGZScriptableControlSet;
class cIGZWinText;
class cITSWinSceneGraph;

// cTSWinProcSceneGraph (0x2c bytes; class id 0x380bff24; RVAs 1.18.0.187): the lot view: a window that holds the scene, the
// control panel at the bottom, the live mode's Sim chooser and, with the testing cheats on, the game's version in the top
// right corner. cTSWinProcMain makes it for a lot and for Create-a-Sim, which has a panel and a chooser of its own.
//   +0x00 cRZWinProc4 (the game's vtable 0xdd8e90, 25 slots)
//   +0x08 cITSWinProcSceneGraph (0xdd8ef8, 4 slots)
//   +0x0c cIGZMessageTarget2 (0xdd8f0c, 4 slots; QueryInterface does not answer it)
class cTSWinProcSceneGraph : public cRZWinProc4, public cITSWinProcSceneGraph, public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0x2c;
    static constexpr uint32_t kClassId = 0x380bff24;
    static constexpr uint32_t kOriginalVTable = 0xdd8e90;
    static constexpr uint32_t kOriginalFaceVTable = 0xdd8ef8;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xdd8f0c;

    static constexpr uint32_t kMsgDisplayModeChanged = 0x0dab45a0; // cTSUIBridge sends it
    static constexpr uint32_t kVersionText = 0x12345678;           // the window of the panel's script that shows the version

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnMsgTargetVTable();

    static cITSWinProcSceneGraph *__cdecl Create(); // 0x5bdf32: the class factory; not counted

    cTSWinProcSceneGraph();                    // 0x5bd836
    ~cTSWinProcSceneGraph() noexcept override; // 0x5bd8ae (deleting: slot 5, 0x5bd95a)

    // cIGZUnknown (all faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x5bdf75
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x5bdfd7: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x5be0f2: detached
    bool OnGenMessage3(ifaces::cIGZWin *window, int32_t area) override; // slot 8, 0x5be178: `area` is the address of its new area

    // cITSWinProcSceneGraph (+0x08)
    cIGZWinProc *AsWinProc() override { return this; } // slot 3, folded 0x5bde30

    // cIGZMessageTarget2 (+0x0c)
    bool DoMessage(void *message) override; // slot 3, 0x5bde34

    MessageIdSet mMessageIds;                            // +0x10
    cRZAutoRefCount<ifaces::cIGZWin> mWindow;            // +0x18
    cRZAutoRefCount<cITSWinProcUCP> mPanel;              // +0x1c
    cRZAutoRefCount<cIGZScriptableControlSet> mControls; // +0x20: of the panel's script
    cRZAutoRefCount<cIGZWinText> mVersionText;           // +0x24
    cRZAutoRefCount<cITSWinSceneGraph> mScene;           // +0x28

private:
    // Each says whether it did what it is for; nothing asks.
    bool MakeScene();         // 0x5bdc08: the window the scene is drawn in
    bool MakeDebugDisplay();  // 0x5bd979: the debug display's window, a child of the main one
    bool MakePanel();         // 0x5bdd6b: the control panel, but in Create-a-Sim
    bool AttachSimChooser();  // 0x5bdcc8: the chooser, just behind the panel; not in Create-a-Sim either
    bool ShowGameVersion();   // 0x5bda91: the same, and only with the testing cheats
};
static_assert(sizeof(cTSWinProcSceneGraph) == cTSWinProcSceneGraph::kSize, "size");
static_assert(offsetof(cTSWinProcSceneGraph, mMessageIds) == 0x10, "layout");
static_assert(offsetof(cTSWinProcSceneGraph, mWindow) == 0x18, "layout");
static_assert(offsetof(cTSWinProcSceneGraph, mPanel) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcSceneGraph, mControls) == 0x20, "layout");
static_assert(offsetof(cTSWinProcSceneGraph, mVersionText) == 0x24, "layout");
static_assert(offsetof(cTSWinProcSceneGraph, mScene) == 0x28, "layout");

extern "C" const OwnedVTable ts2_cTSWinProcSceneGraph_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSceneGraph_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSceneGraph_msgtarget_vftable;
inline const void *cTSWinProcSceneGraph::OwnVTable() { return &ts2_cTSWinProcSceneGraph_vftable; }
inline const void *cTSWinProcSceneGraph::OwnFaceVTable() { return &ts2_cTSWinProcSceneGraph_face_vftable; }
inline const void *cTSWinProcSceneGraph::OwnMsgTargetVTable() { return &ts2_cTSWinProcSceneGraph_msgtarget_vftable; }
