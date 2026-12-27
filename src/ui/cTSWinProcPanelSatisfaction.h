#pragma once
#include "game/owned.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWin.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/MessageIdSet.h"
#include "rz/cNotificationHelp1.h"
#include "ts/cTSPerson.h"
#include "ui/cTSWinProcSatisfactionPopUp.h"
#include "ui/cTSWinProcUCPSubPanel.h"

#include <cstddef>
#include <cstdint>

// cITSWinProcPanelSatisfaction (iid 0xb5342276): no slots of its own.
class cITSWinProcPanelSatisfaction : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xb5342276;
};

// cTSWinProcPanelSatisfaction (0x38 bytes; RVAs 1.18.0.187): the live mode panel that says how satisfied the selected Sim
// is, with one of eleven windows from its script, and explains it in a popup while the mouse is over the panel.
//   +0x00 cRZWinProc4 (the game's vtable 0xde776c, 25 slots)
//   +0x08 cITSWinProcUCPSubPanel (0xde77d4, 16 slots)
//   +0x14 cITSWinProcPanelSatisfaction (0xde7818, 3 slots)
//   +0x18 cIGZMessageTarget2 (0xde7828, 4 slots)
class cTSWinProcPanelSatisfaction : public cTSWinProcUCPSubPanel,
                                    public cITSWinProcPanelSatisfaction,
                                    public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0x38;
    static constexpr uint32_t kClassId = 0xb534225f;
    static constexpr uint32_t kOriginalVTable = 0xde776c;
    static constexpr uint32_t kOriginalFaceVTable = 0xde77d4;
    static constexpr uint32_t kOriginalPanelVTable = 0xde7818;
    static constexpr uint32_t kOriginalTargetVTable = 0xde7828;
    static constexpr uint32_t kMessageTargetIid = 0x452294aa;

    enum Control : uint32_t {
        kFirstLevel = 1, // a window for each level, the least satisfied first
        kLevelCount = 11,
        kWantsShownBackground = 0xa001, // the background while the wants and fears are shown
        kWantsHiddenBackground = 0xa002,
        kPopupAnchor = 0x1007, // in the window the panel is in: where the popup points
    };

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnPanelVTable();
    static const void *OwnTargetVTable();

    static cITSWinProcPanelSatisfaction *__cdecl Create(); // 0x67149d: a new panel's +0x14 face, not counted

    cTSWinProcPanelSatisfaction();                    // 0x6711e3
    ~cTSWinProcPanelSatisfaction() noexcept override; // 0x6712b1 (deleting: 0x671350)
    cTSWinProcPanelSatisfaction(const cTSWinProcPanelSatisfaction &) = delete;
    cTSWinProcPanelSatisfaction &operator=(const cTSWinProcPanelSatisfaction &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x67152a
    uint32_t AddRef() override { return cTSWinProcUCPSubPanel::AddRef(); }
    uint32_t Release() override { return cTSWinProcUCPSubPanel::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x671458
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x6717af: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x671837: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13, 0x6717fc

    // cITSWinProcUCPSubPanel
    void UnidentifiedPanel4() override { ShowSelectedSim(); }
    void SetWantsShown(uint32_t first) override;       // slot 10, 0x6715e9: child 0xa001 when `first`, or 0xa002

    // cIGZMessageTarget2
    bool DoMessage(void *message) override; // slot 3, 0x671391: the Sim is deleted

    bool ShowSelectedSim(); // 0x671a64: and hides the popup; always true
    bool ShowLevel();       // 0x67189a: false without a window or a Sim
    void ShowPopup();       // 0x671635
    void HidePopup();       // 0x6714e6

    nRZSTD::cNotificationHelp1 mWindowMessages;           // +0x1c
    MessageIdSet mMessageIds;                             // +0x28
    cRZAutoRefCount<cITSPerson> mPerson;                  // +0x30
    cRZAutoRefCount<cITSWinProcSatisfactionPopUp> mPopup; // +0x34: made when first shown

private:
    cIGZWin *PanelWindow() { return static_cast<cIGZWin *>(GetSecond()); }
    ifaces::cIGZWin *PanelWindowArg() { return static_cast<ifaces::cIGZWin *>(GetSecond()); }
};
static_assert(sizeof(cTSWinProcPanelSatisfaction) == cTSWinProcPanelSatisfaction::kSize, "size");
static_assert(offsetof(cTSWinProcPanelSatisfaction, mWindowMessages) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcPanelSatisfaction, mMessageIds) == 0x28, "layout");
static_assert(offsetof(cTSWinProcPanelSatisfaction, mPerson) == 0x30, "layout");
static_assert(offsetof(cTSWinProcPanelSatisfaction, mPopup) == 0x34, "layout");

extern "C" const uint8_t cTSWinProcPanelSatisfaction_Constructor; // 0x6711e3
extern "C" const uint8_t cTSWinProcPanelSatisfaction_Destructor;  // 0x6712b1

extern "C" const OwnedVTable ts2_cTSWinProcPanelSatisfaction_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPanelSatisfaction_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPanelSatisfaction_panel_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPanelSatisfaction_target_vftable;
inline const void *cTSWinProcPanelSatisfaction::OwnVTable() { return &ts2_cTSWinProcPanelSatisfaction_vftable; }
inline const void *cTSWinProcPanelSatisfaction::OwnFaceVTable()
{
    return &ts2_cTSWinProcPanelSatisfaction_face_vftable;
}
inline const void *cTSWinProcPanelSatisfaction::OwnPanelVTable()
{
    return &ts2_cTSWinProcPanelSatisfaction_panel_vftable;
}
inline const void *cTSWinProcPanelSatisfaction::OwnTargetVTable()
{
    return &ts2_cTSWinProcPanelSatisfaction_target_vftable;
}
