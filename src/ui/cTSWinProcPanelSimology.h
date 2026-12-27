#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWin.h"
#include "gz/cRZAutoRefCount.h"
#include "ui/cTSWinProcUCPSubPanel.h"

#include <cstddef>
#include <cstdint>

// cITSWinProcPanelSimology (iid 0x0da73b7f, no slots of its own): the +0x14 face, by which the panel is known.
class cITSWinProcPanelSimology : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x0da73b7f;
};

// cTSWinProcPanelSimology (0x38 bytes; class 0x0da73b79; RVAs 1.18.0.187): the live mode panel about who the selected Sim
// is: tabs for the personality, interests, memories, chemistry and hobbies, each a panel of its own in a child window. The
// tab that was open is remembered in the toolbar's cITSUCPState.
//   +0x00 cRZWinProc4 (the game's vtable 0xde75a4, 25 slots)
//   +0x08 cITSWinProcUCPSubPanel (0xde760c, 16 slots)
//   +0x14 cITSWinProcPanelSimology (0xde7650, 3 slots)
class cTSWinProcPanelSimology : public cTSWinProcUCPSubPanel, public cITSWinProcPanelSimology {
public:
    static constexpr uint32_t kSize = 0x38;
    static constexpr uint32_t kClassId = 0x0da73b79;
    static constexpr uint32_t kOriginalVTable = 0xde75a4;
    static constexpr uint32_t kOriginalFaceVTable = 0xde760c;
    static constexpr uint32_t kOriginalPanelVTable = 0xde7650;

    enum Tab : uint32_t { kPersonality, kInterests, kMemories, kChemistry, kHobbies, kTabCount };

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnPanelVTable();

    cTSWinProcPanelSimology();                    // 0x670632
    ~cTSWinProcPanelSimology() noexcept override; // 0x67069f (deleting: 0x6706f9)
    cTSWinProcPanelSimology(const cTSWinProcPanelSimology &) = delete;
    cTSWinProcPanelSimology &operator=(const cTSWinProcPanelSimology &) = delete;

    static cITSWinProcPanelSimology *__cdecl Create(); // 0x670718: a new panel's +0x14 face
    static uint32_t __cdecl GetClassId();              // 0x670755

    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x6707f8
    uint32_t AddRef() override { return cTSWinProcUCPSubPanel::AddRef(); }
    uint32_t Release() override { return cTSWinProcUCPSubPanel::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x670a2c: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x670c97: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x670c4e

    // cITSWinProcUCPSubPanel
    void UnidentifiedPanel4() override;               // slot 4, 0x670845: shows the tab again
    void SetWantsShown(uint32_t look) override;       // slot 10, 0x67084e: tells every tab's panel
    void UnidentifiedPanel12(uint32_t page) override; // slot 12, 0x6708d8: opens a tab by its page number
    // Slot 13, 0x670877: the selected Sim. Toddlers, children and Bigfoot have no chemistry.
    void UnidentifiedPanel13(cITSPerson *person) override;

    uint32_t ButtonOf(uint32_t tab) const { return (tab + 4) << 28; } // 0x67075b
    uint32_t PageOf(uint32_t tab) const { return tab + 1; }           // 0x6707f0
    cITSWinProcUCPSubPanel *PanelOf(uint32_t tab) const;              // 0x670768: not counted; null past the last

    cRZAutoRefCount<cITSWinProcUCPSubPanel> mPanels[kTabCount];    // +0x18
    bool mAvailable[kTabCount] = {true, true, true, true, true};   // +0x2c
    uint32_t mShownPage = PageOf(kPersonality);                    // +0x34

private:
    cIGZWin *PanelWindow() { return static_cast<cIGZWin *>(GetSecond()); }
    ifaces::cIGZWin *PanelWindowArg() { return static_cast<ifaces::cIGZWin *>(GetSecond()); }
    void AddPanel(Tab tab, uint32_t window, cITSWinProcUCPSubPanel *panel);
    void DisableHobbies();
};
static_assert(sizeof(cTSWinProcPanelSimology) == cTSWinProcPanelSimology::kSize, "size");
static_assert(offsetof(cTSWinProcPanelSimology, mPanels) == 0x18, "layout");
static_assert(offsetof(cTSWinProcPanelSimology, mAvailable) == 0x2c, "layout");
static_assert(offsetof(cTSWinProcPanelSimology, mShownPage) == 0x34, "layout");

extern "C" const uint8_t cTSWinProcPanelSimology_Constructor; // 0x670632
extern "C" const uint8_t cTSWinProcPanelSimology_Destructor;  // 0x67069f

extern "C" const OwnedVTable ts2_cTSWinProcPanelSimology_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPanelSimology_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPanelSimology_panel_vftable;
inline const void *cTSWinProcPanelSimology::OwnVTable() { return &ts2_cTSWinProcPanelSimology_vftable; }
inline const void *cTSWinProcPanelSimology::OwnFaceVTable() { return &ts2_cTSWinProcPanelSimology_face_vftable; }
inline const void *cTSWinProcPanelSimology::OwnPanelVTable() { return &ts2_cTSWinProcPanelSimology_panel_vftable; }
