#pragma once
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cNotificationHelp1.h"
#include "ui/cITSWinProcMotiveBar.h"
#include "ui/cTSWinProcUCPSubPanel.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class cIGZWin;
class cITSPerson;

// cITSWinProcPanelMotives (iid 0x37e17d16): no slots of its own.
class cITSWinProcPanelMotives : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x37e17d16;
};

// cTSWinProcPanelMotives (0x30 bytes; RVAs 1.18.0.187): the live mode panel's motives. The window has a view for each kind
// of Sim, with a bar for each of its motives, and shows the selected Sim's.
//
// Faces: cRZWinProc4 (the game's vtable 0xde21f4), cITSWinProcUCPSubPanel (0xde225c at +8) and cITSWinProcPanelMotives
// (0xde22a0 at +0x14).
class cTSWinProcPanelMotives : public cTSWinProcUCPSubPanel, public cITSWinProcPanelMotives {
public:
    static constexpr uint32_t kSize = 0x30;
    static constexpr uint32_t kOriginalVTable = 0xde21f4;
    static constexpr uint32_t kOriginalFaceVTable = 0xde225c;
    static constexpr uint32_t kOriginalMotivesVTable = 0xde22a0;

    // The children.
    enum Control : uint32_t {
        kWantsShownBackground = 0xa001, // the background while the wants and fears are shown
        kWantsHiddenBackground = 0xa002,
        kToddlerView = 0xa003,
        kChildView = 0xa004,
        kSimView = 0xa005, // everyone from the teens on
        kServoView = 0xa006,
        kPetView = 0xa007,
        kYoungPetView = 0xa008,
        kPlantSimView = 0xa009,
        kFamiliarView = 0xa00a,
    };

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnMotivesVTable();

    static cITSWinProcPanelMotives *Create(); // 0x622bee (__cdecl): a new one, not counted

    cTSWinProcPanelMotives();                    // 0x622706
    ~cTSWinProcPanelMotives() noexcept override; // 0x62284a (deleting: 0x62289c)
    cTSWinProcPanelMotives(const cTSWinProcPanelMotives &) = delete;
    cTSWinProcPanelMotives &operator=(const cTSWinProcPanelMotives &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x622dfd
    uint32_t AddRef() override { return cTSWinProcUCPSubPanel::AddRef(); }
    uint32_t Release() override { return cTSWinProcUCPSubPanel::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x622b6e
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x623aea: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x623f0b: detached

    // cITSWinProcUCPSubPanel
    void UnidentifiedPanel4() override { Refresh(); }  // slot 4 (0x62308e, a jump to 0x622e65): when it is shown
    void SetWantsShown(uint32_t first) override;       // slot 10, 0x623223: child 0xa001 when `first`, or 0xa002

    // Makes the bar `bar` of a view show `need`, one of the motives or else an index of the person's data. False when the
    // window lacks the view or the bar.
    bool AddBar(uint32_t view, uint32_t bar, uint32_t need, bool isMotive); // 0x6228bb
    void Refresh();                                                         // 0x622e65: for the selected Sim

    std::vector<cRZAutoRefCount<cITSWinProcMotiveBar>> mBars; // +0x18
    nRZSTD::cNotificationHelp1 mMessages;                     // +0x24: the interface's messages it listens for

private:
    cIGZWin *PanelWindow() { return static_cast<cIGZWin *>(GetSecond()); }
    void ShowView(uint32_t view, bool shown);
};
static_assert(sizeof(cTSWinProcPanelMotives) == cTSWinProcPanelMotives::kSize, "size");
static_assert(offsetof(cTSWinProcPanelMotives, mBars) == 0x18, "layout");
static_assert(offsetof(cTSWinProcPanelMotives, mMessages) == 0x24, "layout");

extern "C" const uint8_t cTSWinProcPanelMotives_Constructor; // 0x622706
extern "C" const uint8_t cTSWinProcPanelMotives_Destructor;  // 0x62284a

extern "C" const OwnedVTable ts2_cTSWinProcPanelMotives_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPanelMotives_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPanelMotives_motives_vftable;
inline const void *cTSWinProcPanelMotives::OwnVTable() { return &ts2_cTSWinProcPanelMotives_vftable; }
inline const void *cTSWinProcPanelMotives::OwnFaceVTable() { return &ts2_cTSWinProcPanelMotives_face_vftable; }
inline const void *cTSWinProcPanelMotives::OwnMotivesVTable() { return &ts2_cTSWinProcPanelMotives_motives_vftable; }

// The game's slot RVAs (src/hook/tables/cTSWinProcPanelsRewardsWantsMotives.cpp).
struct cTSWinProcPanelMotivesAdapters {
    using Self = cTSWinProcPanelMotives;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static void __fastcall SetWantsShown(cITSWinProcUCPSubPanel *face, void *, uint32_t first);
};
