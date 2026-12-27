#pragma once
#include "game/owned.h"
#include "rz/cRZString.h"
#include "rz/cRZWinProc4.h"
#include "ui/cTSUIWinHandler.h"

#include <cstddef>
#include <cstdint>

namespace ifaces {
class cIGZWin;
} // namespace ifaces

// cTSWinProcFamilyTreeRelDialog (0xd8 bytes, vtable 0xddab78, 27 slots; RVAs 1.18.0.187): the modal dialog of the family
// tree that asks what one Sim is to another. It has a button for each relationship (family_tree::Relation) and shows
// those that suit the two Sims' ages, one under the other. The modal result is the relationship, or 0 when cancelled.
//
// Standalone shape: the constructor, the destructor and every slot body of the class's own are hooked to ours.
class cTSWinProcFamilyTreeRelDialog : public cRZWinProc4 {
public:
    static constexpr uint32_t kSize = 0xd8;
    static constexpr uint32_t kOriginalVTable = 0xddab78;

    static constexpr uint32_t kButtonClicked = 0x287259f6; // WindowMessage::kCommand, param1: param2 the button
    static constexpr uint32_t kButtonToggled = 0x287259f7; // the same, and param3 its state
    static constexpr int32_t kKeyEscape = 0x1b;
    static constexpr uint32_t kRelationCount = 5; // the buttons family_tree::kUnrelated and up

    enum Control : uint32_t {
        kAcceptButton = 0x1000,
        kCancelButton = 0x1001,
        kQuestionText = 0xecdda449,
    };

    static const void *OwnVTable();

    cTSWinProcFamilyTreeRelDialog();                    // 0x5cdc50
    ~cTSWinProcFamilyTreeRelDialog() noexcept override; // 0x5cde0c (deleting: 0x5cdf5f)
    cTSWinProcFamilyTreeRelDialog(const cTSWinProcFamilyTreeRelDialog &) = delete;
    cTSWinProcFamilyTreeRelDialog &operator=(const cTSWinProcFamilyTreeRelDialog &) = delete;

    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x5cff04
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x5d2d04: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x5d3346: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13, 0x5d32ae

    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // slot 25, 0x5d3244
    // Slot 26, 0x5d1f97: the two Sims and the relationship selected at first (none: kUnrelated).
    virtual void Init(const cRZString &firstName, int32_t firstAge, const cRZString &secondName, int32_t secondAge,
                      uint32_t relation, uint32_t firstSpecies, uint32_t secondSpecies);

    // The original's constructor leaves the window, the ages and the species unset; all are set before they are read.
    ifaces::cIGZWin *mWindow = nullptr; // +0x08
    cTSUITabGroup mRelations;           // +0x0c
    cRZString mFirstName;               // +0x84
    cRZString mSecondName;              // +0xa4
    int32_t mFirstAge = 0;              // +0xc4
    int32_t mSecondAge = 0;             // +0xc8
    uint32_t mFirstSpecies = 0;         // +0xcc
    uint32_t mSecondSpecies = 0;        // +0xd0
    uint32_t mRelation;                 // +0xd4

private:
    int32_t NameButtons();
    int32_t StackButton(uint32_t relation, int32_t top);
    void MoveDown(uint32_t control, int32_t distance);
};

static_assert(sizeof(cTSWinProcFamilyTreeRelDialog) == cTSWinProcFamilyTreeRelDialog::kSize, "size");
static_assert(offsetof(cTSWinProcFamilyTreeRelDialog, mWindow) == 0x08, "layout");
static_assert(offsetof(cTSWinProcFamilyTreeRelDialog, mRelations) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcFamilyTreeRelDialog, mFirstName) == 0x84, "layout");
static_assert(offsetof(cTSWinProcFamilyTreeRelDialog, mFirstAge) == 0xc4, "layout");
static_assert(offsetof(cTSWinProcFamilyTreeRelDialog, mRelation) == 0xd4, "layout");

extern "C" const uint8_t cTSWinProcFamilyTreeRelDialog_Constructor; // 0x5cdc50
extern "C" const uint8_t cTSWinProcFamilyTreeRelDialog_Destructor;  // 0x5cde0c

extern "C" const OwnedVTable ts2_cTSWinProcFamilyTreeRelDialog_vftable;
inline const void *cTSWinProcFamilyTreeRelDialog::OwnVTable() { return &ts2_cTSWinProcFamilyTreeRelDialog_vftable; }

// The game's slot RVAs (src/hook/tables/cTSWinProcFamilyTree.cpp): `this` in ecx.
struct cTSWinProcFamilyTreeRelDialogAdapters {
    using Self = cTSWinProcFamilyTreeRelDialog;
    static bool __fastcall DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnButtonClick(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static void __fastcall Init(Self *self, void *, const cRZString *firstName, int32_t firstAge,
                                const cRZString *secondName, int32_t secondAge, uint32_t relation, uint32_t firstSpecies,
                                uint32_t secondSpecies);
};
