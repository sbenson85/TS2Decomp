#pragma once
#include "gz/cIGZWinText.h"
#include "ui/cTSWinProcPhoneBookDialog.h"

// cITSWinProcPhoneBookParty (iid 0xec16ca63, 4 slots): the class's own face at +0x124.
class cITSWinProcPhoneBookParty : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0xec16ca63;

    virtual cITSWinProcPhoneBookDialog *AsPhoneBookDialog() = 0; // slot 3
};

// cTSWinProcPhoneBookParty (0x14c bytes; RVAs 1.18.0.187): the phone book from which the player picks the guests of a party.
// The Sims move between the list of those who could come and the list of the invited, up to the number the script asks for.
// Accepting leaves the guests' neighbour ids in the stack object's first id list.
//   +0x000 cTSWinProcPhoneBookDialog (vtables 0xdee748, 0xdee7e4, 0xdee7f8)
//   +0x124 cITSWinProcPhoneBookParty (0xdee830, 4 slots)
class cTSWinProcPhoneBookParty : public cTSWinProcPhoneBookDialog, public cITSWinProcPhoneBookParty {
public:
    static constexpr uint32_t kSize = 0x14c;
    static constexpr uint32_t kOriginalVTable = 0xdee748;
    static constexpr uint32_t kOriginalFaceVTable = 0xdee7e4;
    static constexpr uint32_t kOriginalObjectDialogVTable = 0xdee7f8;
    static constexpr uint32_t kOriginalPartyVTable = 0xdee830;

    static constexpr uint32_t kDialogScript = 0x8c159242;
    static constexpr uint32_t kMaxGuestsArgument = 5; // the target object's script argument with the number of guests

    enum Control : uint32_t {
        kRemoveButton = 0x1000,
        kAddButton = 0x2000,
        kAvailableByName = 0x3000,
        kAvailableByRelationship = 0x4000,
        kAvailableList = 0x5000,
        kInvitedList = 0x6000,
        kInvitedByName = 0x7000,
        kInvitedByRelationship = 0x8000,
        kPortraitFrame = 0x9000,
        kAvailableTitleText = 0xa000,
        kInvitedTitleText = 0xb000,
        kMaxGuestsText = 0xc000,
        kInstructionText = 0xd000,
        kAvailableBySortValue = 0xe000,
        kInvitedBySortValue = 0xf000,
    };

    // The dialog's own texts (kTextTable).
    enum Text : uint16_t {
        kInstructionDefaultText = 1,
        kInvitedTitleDefaultText = 2,
        kAvailableTitleDefaultText = 3,
    };

    // How a list of Sims is ordered.
    enum SortMode : int32_t { kByName = 1, kByRelationship = 2, kBySortValue = 3 };

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnObjectDialogVTable();
    static const void *OwnPartyVTable();

    cTSWinProcPhoneBookParty();                    // 0x6e1619
    ~cTSWinProcPhoneBookParty() noexcept override; // 0x6e169f (deleting: 0x6e1790)

    // 0x6e19f9 (__cdecl, class 0xec16ca68): a new dialog's +0x124 face.
    static cITSWinProcPhoneBookParty *__cdecl Create();

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x6e1f61
    uint32_t AddRef() override { return cTSWinProcPhoneBookDialog::AddRef(); }
    uint32_t Release() override { return cTSWinProcPhoneBookDialog::Release(); }

    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x6e2338
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x6e2748
    bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 25, 0x6e2546
    bool AcceptChoice() override;                                                 // slot 26, 0x6e1b9b
    bool OnBeforeModal() override;                                                // slot 28, 0x6e1c4a

    cITSWinProcPhoneBookDialog *AsPhoneBookDialog() override { return this; } // folded 0x6df598

    // The orders of the lists (cITSWinListBox::SortCompareFn): the row keys are the Sims' person data ids and the cells'
    // data is the dialog, which finds their entries.
    static int8_t __cdecl CompareByName(uint32_t dialogA, uint32_t dialogB, uint32_t idA, uint32_t idB, bool);         // 0x6e1b0f
    static int8_t __cdecl CompareByRelationship(uint32_t dialogA, uint32_t dialogB, uint32_t idA, uint32_t idB, bool); // 0x6e1b55
    static int8_t __cdecl CompareBySortValue(uint32_t dialogA, uint32_t dialogB, uint32_t idA, uint32_t idB, bool);    // 0x6e1ac9

    // 0x6e17b2: a new last row for the entry; false without the list, the entry or its neighbour.
    bool AddEntryRow(cITSUIPhoneBookEntryNeighbor *entry, cITSWinListBox *list);
    bool AddToInvited(uint32_t personDataId);   // 0x6e199d
    bool AddToAvailable(uint32_t personDataId); // 0x6e19cb
    bool GetGuestIds(ObjectIds *out);           // 0x6e1a42: the invited Sims' neighbour ids; false for none
    void SortInvited(int32_t mode);             // 0x6e1fbc
    void SortAvailable(int32_t mode);           // 0x6e2069
    void UpdatePortrait();                      // 0x6e2116: the selected Sim's

    cRZAutoRefCount<cIGZWinBtn> mAddBtn;            // +0x128
    cRZAutoRefCount<cIGZWinBtn> mRemoveBtn;         // +0x12c
    cRZAutoRefCount<cITSWinListBox> mAvailableList; // +0x130
    cRZAutoRefCount<cITSWinListBox> mInvitedList;   // +0x134
    cRZAutoRefCount<cIGZWinText> mAvailableTitle;   // +0x138
    cRZAutoRefCount<cIGZWinText> mInvitedTitle;     // +0x13c
    cRZAutoRefCount<cIGZWinText> mMaxGuestsLabel;   // +0x140
    cRZAutoRefCount<cIGZWinText> mInstruction;      // +0x144
    int32_t mMaxGuests = 0;                         // +0x148: 0 for no limit. DEVIATION(init): 0x6e1619 leaves it unset

private:
    void SortList(cITSWinListBox *list, int32_t mode, const uint32_t (&buttons)[3]);
    // Moves the selected Sim of `from` to the other list with `add` and selects a Sim to go on with.
    void MoveSelected(cITSWinListBox *from, cITSWinListBox *to, bool (cTSWinProcPhoneBookParty::*add)(uint32_t));
};

static_assert(sizeof(cTSWinProcPhoneBookParty) == cTSWinProcPhoneBookParty::kSize, "size");
static_assert(offsetof(cTSWinProcPhoneBookParty, mAddBtn) == 0x128, "layout");
static_assert(offsetof(cTSWinProcPhoneBookParty, mInvitedList) == 0x134, "layout");
static_assert(offsetof(cTSWinProcPhoneBookParty, mMaxGuests) == 0x148, "layout");

extern "C" const uint8_t cTSWinProcPhoneBookParty_Constructor; // 0x6e1619
extern "C" const uint8_t cTSWinProcPhoneBookParty_Destructor;  // 0x6e169f

extern "C" const OwnedVTable ts2_cTSWinProcPhoneBookParty_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPhoneBookParty_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPhoneBookParty_object_dialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPhoneBookParty_party_vftable;
inline const void *cTSWinProcPhoneBookParty::OwnVTable() { return &ts2_cTSWinProcPhoneBookParty_vftable; }
inline const void *cTSWinProcPhoneBookParty::OwnFaceVTable() { return &ts2_cTSWinProcPhoneBookParty_face_vftable; }
inline const void *cTSWinProcPhoneBookParty::OwnObjectDialogVTable()
{
    return &ts2_cTSWinProcPhoneBookParty_object_dialog_vftable;
}
inline const void *cTSWinProcPhoneBookParty::OwnPartyVTable() { return &ts2_cTSWinProcPhoneBookParty_party_vftable; }

// The game's RVAs (src/hook/tables/cTSWinProcPhoneBookDialog.cpp).
struct cTSWinProcPhoneBookPartyAdapters {
    using Self = cTSWinProcPhoneBookParty;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnButtonClick(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall AcceptChoice(Self *self);
    static bool __fastcall OnBeforeModal(Self *self);
};
