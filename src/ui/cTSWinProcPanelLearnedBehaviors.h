#pragma once
#include "game/owned.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZWin.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/MessageIdSet.h"
#include "rz/cNotificationHelp1.h"
#include "ts/cTSPerson.h"
#include "ui/cTSWinProcLearnedBehaviorsGrid.h"
#include "ui/cTSWinProcUCPSubPanel.h"

#include <cstddef>
#include <cstdint>

// cTSWinProcPanelLearnedBehaviors (0x34 bytes; RVAs 1.18.0.187): the third page of cTSWinProcPanelPetology, a grid of what
// the selected pet has learned.
//   +0x00 cRZWinProc4 (the game's vtable 0xdfdcac, 25 slots)
//   +0x08 cITSWinProcUCPSubPanel (0xdfdd14, 16 slots)
//   +0x14 cIGZMessageTarget2 (0xdfdd58, 4 slots)
class cTSWinProcPanelLearnedBehaviors : public cTSWinProcUCPSubPanel, public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0x34;
    static constexpr uint32_t kOriginalVTable = 0xdfdcac;
    static constexpr uint32_t kOriginalFaceVTable = 0xdfdd14;
    static constexpr uint32_t kOriginalTargetVTable = 0xdfdd58;

    enum Control : uint32_t {
        kUnidentifiedButton = 0x100d, // the biography's in cTSWinProcPanelTraits; here a click does nothing
        kGrid = 0x3a000000,
    };

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnTargetVTable();

    cTSWinProcPanelLearnedBehaviors();                    // 0x78c32b
    ~cTSWinProcPanelLearnedBehaviors() noexcept override; // 0x78c3b8 (deleting: 0x78c434)
    cTSWinProcPanelLearnedBehaviors(const cTSWinProcPanelLearnedBehaviors &) = delete;
    cTSWinProcPanelLearnedBehaviors &operator=(const cTSWinProcPanelLearnedBehaviors &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x78c58c
    uint32_t AddRef() override { return cTSWinProcUCPSubPanel::AddRef(); }
    uint32_t Release() override { return cTSWinProcUCPSubPanel::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x78c508
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x78c5e1: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x78c6dd: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13, 0x78c6bf

    // cITSWinProcUCPSubPanel
    void UnidentifiedPanel4() override; // slot 4, 0x78c540: shows the pet that is selected now

    // cIGZMessageTarget2
    bool DoMessage(void *message) override; // slot 3, 0x78c453: the pet is deleted

    void ShowBehaviors(); // 0x78c572

    nRZSTD::cNotificationHelp1 mWindowMessages;            // +0x18
    MessageIdSet mMessageIds;                              // +0x24
    cRZAutoRefCount<cITSPerson> mPerson;                   // +0x2c
    cRZAutoRefCount<cTSWinProcLearnedBehaviorsGrid> mGrid; // +0x30

private:
    cIGZWin *PanelWindow() { return static_cast<cIGZWin *>(GetSecond()); }
};
static_assert(sizeof(cTSWinProcPanelLearnedBehaviors) == cTSWinProcPanelLearnedBehaviors::kSize, "size");
static_assert(offsetof(cTSWinProcPanelLearnedBehaviors, mWindowMessages) == 0x18, "layout");
static_assert(offsetof(cTSWinProcPanelLearnedBehaviors, mMessageIds) == 0x24, "layout");
static_assert(offsetof(cTSWinProcPanelLearnedBehaviors, mPerson) == 0x2c, "layout");
static_assert(offsetof(cTSWinProcPanelLearnedBehaviors, mGrid) == 0x30, "layout");

extern "C" const uint8_t cTSWinProcPanelLearnedBehaviors_Constructor; // 0x78c32b
extern "C" const uint8_t cTSWinProcPanelLearnedBehaviors_Destructor;  // 0x78c3b8

extern "C" const OwnedVTable ts2_cTSWinProcPanelLearnedBehaviors_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPanelLearnedBehaviors_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPanelLearnedBehaviors_target_vftable;
inline const void *cTSWinProcPanelLearnedBehaviors::OwnVTable()
{
    return &ts2_cTSWinProcPanelLearnedBehaviors_vftable;
}
inline const void *cTSWinProcPanelLearnedBehaviors::OwnFaceVTable()
{
    return &ts2_cTSWinProcPanelLearnedBehaviors_face_vftable;
}
inline const void *cTSWinProcPanelLearnedBehaviors::OwnTargetVTable()
{
    return &ts2_cTSWinProcPanelLearnedBehaviors_target_vftable;
}
