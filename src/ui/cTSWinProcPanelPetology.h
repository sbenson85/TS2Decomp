#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWin.h"
#include "gz/cRZAutoRefCount.h"
#include "ui/cTSWinProcUCPSubPanel.h"

#include <cstddef>
#include <cstdint>

// cITSWinProcPanelPetology (iid 0xf14a8247, no slots of its own): the +0x14 face, by which the panel is known.
class cITSWinProcPanelPetology : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xf14a8247;
};

// cTSWinProcPanelPetology (0x2c bytes; class 0xd14a8232; RVAs 1.18.0.187): cTSWinProcPanelSimology for a pet: tabs for the
// traits, interests, learned behaviours and memories, each a panel of its own in a child window. The tab that was open is
// remembered in the toolbar's cITSUCPState.
//   +0x00 cRZWinProc4 (the game's vtable 0xde7684, 25 slots)
//   +0x08 cITSWinProcUCPSubPanel (0xde76ec, 16 slots)
//   +0x14 cITSWinProcPanelPetology (0xde7730, 3 slots)
class cTSWinProcPanelPetology : public cTSWinProcUCPSubPanel, public cITSWinProcPanelPetology {
public:
    static constexpr uint32_t kSize = 0x2c;
    static constexpr uint32_t kClassId = 0xd14a8232;
    static constexpr uint32_t kOriginalVTable = 0xde7684;
    static constexpr uint32_t kOriginalFaceVTable = 0xde76ec;
    static constexpr uint32_t kOriginalPanelVTable = 0xde7730;

    enum Tab : uint32_t { kTraits, kInterests, kLearnedBehaviors, kMemories, kTabCount };

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnPanelVTable();

    cTSWinProcPanelPetology();                    // 0x670ce7
    ~cTSWinProcPanelPetology() noexcept override; // 0x670d49 (deleting: 0x670da3)
    cTSWinProcPanelPetology(const cTSWinProcPanelPetology &) = delete;
    cTSWinProcPanelPetology &operator=(const cTSWinProcPanelPetology &) = delete;

    static cITSWinProcPanelPetology *__cdecl Create(); // 0x670dc2: a new panel's +0x14 face
    static uint32_t __cdecl GetClassId();              // 0x670dff

    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x670e99
    uint32_t AddRef() override { return cTSWinProcUCPSubPanel::AddRef(); }
    uint32_t Release() override { return cTSWinProcUCPSubPanel::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x670f82: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x671193: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x67114a

    // cITSWinProcUCPSubPanel
    void UnidentifiedPanel4() override;               // slot 4, 0x670ee6: shows the tab again
    void SetWantsShown(uint32_t look) override;       // slot 10, 0x670eef: tells every tab's panel
    void UnidentifiedPanel12(uint32_t page) override; // slot 12, 0x670f18: opens a tab by its page number

    uint32_t ButtonOf(uint32_t tab) const { return 0xb1 + tab; } // 0x670e05
    uint32_t PageOf(uint32_t tab) const { return tab + 1; }      // folded 0x6707f0
    cITSWinProcUCPSubPanel *PanelOf(uint32_t tab) const;         // 0x670e11: not counted; null past the last

    cRZAutoRefCount<cITSWinProcUCPSubPanel> mPanels[kTabCount]; // +0x18
    uint32_t mShownPage = PageOf(kTraits);                      // +0x28

private:
    cIGZWin *PanelWindow() { return static_cast<cIGZWin *>(GetSecond()); }
    void AddPanel(Tab tab, uint32_t window, cITSWinProcUCPSubPanel *panel);
};
static_assert(sizeof(cTSWinProcPanelPetology) == cTSWinProcPanelPetology::kSize, "size");
static_assert(offsetof(cTSWinProcPanelPetology, mPanels) == 0x18, "layout");
static_assert(offsetof(cTSWinProcPanelPetology, mShownPage) == 0x28, "layout");

extern "C" const uint8_t cTSWinProcPanelPetology_Constructor; // 0x670ce7
extern "C" const uint8_t cTSWinProcPanelPetology_Destructor;  // 0x670d49

extern "C" const OwnedVTable ts2_cTSWinProcPanelPetology_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPanelPetology_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPanelPetology_panel_vftable;
inline const void *cTSWinProcPanelPetology::OwnVTable() { return &ts2_cTSWinProcPanelPetology_vftable; }
inline const void *cTSWinProcPanelPetology::OwnFaceVTable() { return &ts2_cTSWinProcPanelPetology_face_vftable; }
inline const void *cTSWinProcPanelPetology::OwnPanelVTable() { return &ts2_cTSWinProcPanelPetology_panel_vftable; }
