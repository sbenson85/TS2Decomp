#pragma once
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "ui/cTSUIWinListBox.h"
#include "ui/cTSWinProcBaseObjectDialog.h"
#include "ui/cTSWinProcThumbnail.h"

#include <cstddef>
#include <cstdint>
#include <set>

// cTSWinProcTwoListsBaseDialog (0xb8 bytes; RVAs 1.18.0.187): an object dialog with two lists of Sims and a button each
// way between them. The Sims come from object array 0 of the object the dialog is bound to; accepting puts those of the
// second list there instead. A thumbnail shows the selected Sim.
//
// Abstract (slot 25, the script, is pure): the game has no vtable of its own for it that an object keeps, only the one its
// constructor and destructor pass through. Adoption's give-up dialog is the class derived from it.
class cTSWinProcTwoListsBaseDialog : public cTSWinProcBaseObjectDialog {
public:
    static constexpr uint32_t kSize = 0xb8;

    enum List : uint32_t { kOffered = 0, kChosen = 1, kListCount = 2 };

    enum Control : uint32_t {
        kTakeBackButton = 0x1000,
        kChooseButton = 0x2000,
        kOfferedList = 0x5000,
        kChosenList = 0x6000,
        kThumbnailWindow = 0x9000,
        kListProperties = 0xcccc,
    };

    static constexpr uint32_t kPeopleArray = 0; // the object array with the Sims' neighbour ids

    cTSWinProcTwoListsBaseDialog();           // 0x7c6333
    ~cTSWinProcTwoListsBaseDialog() noexcept override; // 0x7c63ac (deleting: 0x7c6433)

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x7c687a: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x7c69e8: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x7c69b7

    // cTSWinProcBaseDialog
    bool OnCommandId(uint32_t id) override;    // slot 26, 0x7c6526
    bool OnCommandA() override;                // slot 27, 0x7c65b0: the chosen Sims into the object's array
    void FillDialog() override;                // slot 30, 0x7c662b: fills the lists before the dialog runs

    void ReadPeople();                                 // 0x7c6455: all of them offered, none chosen
    void Move(uint32_t from, uint32_t to);             // 0x7c64a2: the Sim selected in list `from`
    void OnRowSelected(uint32_t listId, bool selected); // 0x7c6552: only one of the lists keeps a selection
    void UpdateButtons();                              // 0x7c66e1
    void RefreshLists();                               // 0x7c674c
    void ShowSelected();                               // 0x7c67aa: in the thumbnail

    cTSWinSimListBox mLists[kListCount];             // +0x20
    cRZAutoRefCount<cITSWinProcThumbnail> mThumbnail; // +0xa0
    uint32_t mActiveList = kOffered;                 // +0xa4: the one with the selection
    std::set<int32_t> mPeople[kListCount];           // +0xa8: the neighbour ids in each list

private:
    bool AttachList(uint32_t list, uint32_t windowId, cTSUIPropertyTable *properties);
};
static_assert(sizeof(cTSWinProcTwoListsBaseDialog) == cTSWinProcTwoListsBaseDialog::kSize, "size");
static_assert(offsetof(cTSWinProcTwoListsBaseDialog, mLists) == 0x20, "layout");
static_assert(offsetof(cTSWinProcTwoListsBaseDialog, mThumbnail) == 0xa0, "layout");
static_assert(offsetof(cTSWinProcTwoListsBaseDialog, mActiveList) == 0xa4, "layout");
static_assert(offsetof(cTSWinProcTwoListsBaseDialog, mPeople) == 0xa8, "layout");

extern "C" const uint8_t cTSWinProcTwoListsBaseDialog_Constructor; // 0x7c6333
extern "C" const uint8_t cTSWinProcTwoListsBaseDialog_Destructor;  // 0x7c63ac

struct cTSWinProcTwoListsBaseDialogAdapters {
    using Self = cTSWinProcTwoListsBaseDialog;
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags); // 0x7c6433
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnCommandId(Self *self, void *, uint32_t id);
    static bool __fastcall OnCommandA(Self *self);
    static void __fastcall FillDialog(Self *self);
    static void __fastcall ReadPeople(Self *self);
    static void __fastcall Move(Self *self, void *, uint32_t from, uint32_t to);
    static void __fastcall OnRowSelected(Self *self, void *, uint32_t listId, bool selected);
    static void __fastcall UpdateButtons(Self *self);
    static void __fastcall RefreshLists(Self *self);
    static void __fastcall ShowSelected(Self *self);
};
