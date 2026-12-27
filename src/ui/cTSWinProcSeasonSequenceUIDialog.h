#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZWin.h"
#include "ui/cTSUIMultiButton.h"
#include "ui/cTSWinProcBaseUIDialog.h"
#include "ui/cTSWinProcNeighborhoodMainMenu.h" // cITSWinProcNeighborhoodMainMenu

#include <cstddef>
#include <cstdint>

class cITSNeighborhoodInfo;

// cITSWinProcSeasonSequenceUIDialog (iid 0x923f86ed): nothing but cIGZUnknown's slots.
class cITSWinProcSeasonSequenceUIDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x923f86ed;
};

// cTSWinProcSeasonSequenceUIDialog (0x6c bytes; RVAs 1.18.0.187): the dialog that sets the order of the current
// neighbourhood's seasons. The neighbourhood's controls open it in the place of a neighbourhood chooser, whose interface
// it has for that.
//   +0x00 cTSWinProcBaseUIDialog (the game's vtable 0xe02bd4, 31 slots)
//   +0x14 cITSWinProcSeasonSequenceUIDialog (0xe02c54, 3 slots)
//   +0x18 cITSWinProcNeighborhoodMainMenu (0xe02c64, 6 slots)
//
// The year has four places, each with a button that shows its season. Pressing one opens the choice of seasons for that
// place; the dialog cannot be accepted while a choice is open.
class cTSWinProcSeasonSequenceUIDialog : public cTSWinProcBaseUIDialog,
                                         public cITSWinProcSeasonSequenceUIDialog,
                                         public cITSWinProcNeighborhoodMainMenu {
public:
    static constexpr uint32_t kSize = 0x6c;
    static constexpr uint32_t kOriginalVTable = 0xe02bd4;
    static constexpr uint32_t kOriginalFaceVTable = 0xe02c54;
    static constexpr uint32_t kOriginalMenuVTable = 0xe02c64;

    static constexpr uint32_t kScriptInstance = 0xdafe0050;
    static constexpr uint32_t kPlaces = 4;

    // The ids of the script's windows. A button's low word has a digit for each place, the first the lowest, of which one
    // is not 0; that digit has a bit for each season.
    static constexpr uint32_t kPlaceButtons = 0x10000;  // commands: a place's button
    static constexpr uint32_t kChoiceButtons = 0x20000; // commands: a season chosen for a place
    static constexpr uint32_t kPlaceWindows = 0x40000;  // a window for each place, by its bit: the button's
    static constexpr uint32_t kChoiceWindows = 0x80000; // the choice's

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnMenuVTable();

    cTSWinProcSeasonSequenceUIDialog();                    // 0x7d7fb6
    ~cTSWinProcSeasonSequenceUIDialog() noexcept override; // 0x7d8033 (deleting: 0x7d809f)
    cTSWinProcSeasonSequenceUIDialog(const cTSWinProcSeasonSequenceUIDialog &) = delete;
    cTSWinProcSeasonSequenceUIDialog &operator=(const cTSWinProcSeasonSequenceUIDialog &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x7d8448
    uint32_t AddRef() override { return cTSWinProcBaseUIDialog::AddRef(); }
    uint32_t Release() override { return cTSWinProcBaseUIDialog::Release(); }

    // cTSWinProcBaseDialog
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x7d8517: finds the controls
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x7d8687
    uint32_t GetScriptInstance() override;                                        // slot 25, 0x7d818a
    bool OnCommandId(uint32_t id) override;                                       // slot 26, 0x7d8261
    bool OnCommandA() override;                                                   // slot 27, 0x7d8291: stores the order

    // cITSWinProcNeighborhoodMainMenu. The window is this dialog's own; there is nothing for *controls, and one kind only.
    bool Init(cIGZScriptableControlSet **controls, uint32_t kind, uint32_t category) override; // slot 3, 0x7d8256
    void Show(bool modal, bool openLearn) override;                                            // slot 4, 0x7d84fc
    ifaces::cIGZWin *GetWindow() override;                                                     // slot 5, 0x7d8120

    // 0x7d80be: the current neighbourhood's record; null without a neighbourhood.
    static cITSNeighborhoodInfo *__cdecl CurrentNeighborhood();
    bool ShowStoredOrder();                         // 0x7d8190: puts the dialog in step with the neighbourhood
    bool SetSeason(uint32_t place, uint32_t season); // 0x7d84cd
    bool ShowChoice(uint32_t place, bool shown);    // 0x7d84a4: the choice of seasons for a place
    bool OnPlaceButton(uint32_t id);                // 0x7d838e: opens its place's choice, or closes them all
    bool OnChoiceButton(uint32_t id);               // 0x7d8320: gives the place that season and closes the choice
    // 0x7d8124 and 0x7d8154: which place and which season a button's id is for; kPlaces and kNoSeason for none.
    uint32_t PlaceOfButton(uint32_t id);
    uint32_t SeasonOfButton(uint32_t id);

    cTSUISeasonMultiButton mPlaceButtons[kPlaces];              // +0x1c
    cRZAutoRefCount<ifaces::cIGZWin> mChoiceWindows[kPlaces];   // +0x5c
};
static_assert(sizeof(cTSWinProcSeasonSequenceUIDialog) == cTSWinProcSeasonSequenceUIDialog::kSize, "size");
static_assert(offsetof(cTSWinProcSeasonSequenceUIDialog, mPlaceButtons) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcSeasonSequenceUIDialog, mChoiceWindows) == 0x5c, "layout");

extern "C" const uint8_t cTSWinProcSeasonSequenceUIDialog_Constructor; // 0x7d7fb6
extern "C" const uint8_t cTSWinProcSeasonSequenceUIDialog_Destructor;  // 0x7d8033

extern "C" const OwnedVTable ts2_cTSWinProcSeasonSequenceUIDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSeasonSequenceUIDialog_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSeasonSequenceUIDialog_menu_vftable;
inline const void *cTSWinProcSeasonSequenceUIDialog::OwnVTable()
{
    return &ts2_cTSWinProcSeasonSequenceUIDialog_vftable;
}
inline const void *cTSWinProcSeasonSequenceUIDialog::OwnFaceVTable()
{
    return &ts2_cTSWinProcSeasonSequenceUIDialog_face_vftable;
}
inline const void *cTSWinProcSeasonSequenceUIDialog::OwnMenuVTable()
{
    return &ts2_cTSWinProcSeasonSequenceUIDialog_menu_vftable;
}

// The game's RVAs (src/hook/tables/cTSWinProcNeighborhoodName.cpp): each runs the member qualified.
struct cTSWinProcSeasonSequenceUIDialogAdapters {
    using Self = cTSWinProcSeasonSequenceUIDialog;
    using Menu = cITSWinProcNeighborhoodMainMenu;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static uint32_t __fastcall GetScriptInstance(Self *self);
    static bool __fastcall OnCommandId(Self *self, void *, uint32_t id);
    static bool __fastcall OnCommandA(Self *self);
    static bool __fastcall Init(Menu *face, void *, cIGZScriptableControlSet **controls, uint32_t kind, uint32_t category);
    static void __fastcall Show(Menu *face, void *, bool modal, bool openLearn);
};
