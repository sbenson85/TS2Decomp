#pragma once
#include "game/owned.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinText.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "rz/cRZWinProc4.h"
#include "simantics/cTSBehaviorConstants.h"
#include "ts/cTSInventoryToken.h"
#include "ui/VacationDialogParts.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinGen.h"
#include "ui/cITSWinProcFillBar.h"
#include "ui/cTSUIPropertyTable.h"
#include "ui/cTSWinListBox.h"
#include "ui/cTSWinProcBaseObjectDialog.h"
#include "ui/cTSWinProcReagentGrid.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <vector>

class cITSObjectSelector;
namespace ifaces {
class cIGZWin;
class cITSPerson;
class cTSObject;
} // namespace ifaces

// cITSWinProcWitchSpellbook (iid 0x54fdd9bc): the +8 face, without slots of its own.
class cITSWinProcWitchSpellbook : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x54fdd9bc;
};

// cTSWinProcWitchSpellbook (0x168 bytes; RVAs 1.18.0.187): the modal spellbook of a witch: the spells the Sim knows on a
// page for each side, with what a spell does and takes, a page of the reagents they can make, their alignment and how far
// their magic has come. The script names the Sim, by their neighbour id, in the target object's argument 0. What the Sim
// knows is in the properties of a token of their inventory.
//   +0x00 cRZWinProc4 (vtable 0xdf2e6c, 30 slots)
//   +0x08 cITSWinProcWitchSpellbook (0xdf2ee8, 3 slots)
//   +0x0c cITSObjectDialog (0xdf2ef8, 13 slots)
//
// Standalone shape: every instance comes from the COM factory (Create), which is hooked. Bodies the linker folded with
// other classes' are overridden here (docs/subsystems/ui-game.md).
class cTSWinProcWitchSpellbook : public cRZWinProc4, public cITSWinProcWitchSpellbook, public cITSObjectDialog {
public:
    static constexpr uint32_t kSize = 0x168;
    static constexpr uint32_t kOriginalVTable = 0xdf2e6c;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf2ee8;
    static constexpr uint32_t kOriginalObjectDialogVTable = 0xdf2ef8;

    static constexpr uint32_t kScript = 0xc11f0008;
    static constexpr uint32_t kTokenGuid = 0x74acbaf4; // the inventory token that holds what a witch knows

    // The dialog's children.
    enum Control : uint32_t {
        kTabs = 0x30,
        kSpellPage = 0x40,
        kNameText = 0x1000,
        kGoodBar = 0x1001,
        kEvilBar = 0x1002,
        kGridProperties = 0x3000,
        kSpellList = 0x7000,
        kPortrait = 0x9000,
        kPortraitMask = 0x9001,
        kPortraitPicture = 0x9002,
        kAcceptButton = 0xaaaa,
        kListProperties = 0xcccc,
        kNeutralMark = 0x0abcdef0, // by the bars; the other two are for a Sim at the end of a bar
        kEvilMark = 0x0abcdef8,
        kGoodMark = 0x0abcdef9,
        kProgressBar = 0x5098330a,
        kGoodPicture = 0xbeefdead,
        kEvilPicture = 0xdeadbeef,
        kNeutralPicture = 0xdebeefad,
        kReagents = 0xeccdf759,
    };
    // The buttons of kTabs.
    enum Tab : int32_t { kNeutralTab = 1, kGoodTab = 2, kEvilTab = 3, kReagentTab = 4 };
    enum Page : uint32_t { kEvilPage = 0, kNeutralPage = 1, kGoodPage = 2, kReagentsPage = 3 };
    // The texts of kSpellPage.
    enum PageText : uint32_t { kSpellName = 0, kSpellDescription = 1, kReagentsTitle = 5 };

    // The properties of the Sim's token. A set of things known or seen has a bit for each, sixteen to a property.
    enum TokenProperty : int16_t {
        kAlignment = 0, // from -1000, evil, to 1000, good
        kProgress = 1,  // from 0 to 1000
        kKnownSpells = 2,   // two of them
        kKnownReagents = 4, // two
        kMoreKnownSpells = 6,
        kSeenSpells = 7,    // three
        kSeenReagents = 10, // two
    };

    // A line of the list: a spell, or a reagent on the reagent page.
    struct Spell {
        Spell();  // 0x71b5a2
        ~Spell(); // 0x71b90a

        cRZAutoRefCount<cITSBehaviorConstants> mReagentCounts; // +0x00: by the reagent's number; null for a reagent
        cRZAutoRefCount<cIGZString> mName;                     // +0x04
        cRZAutoRefCount<cIGZString> mDescription;              // +0x08
        uint32_t mGuid = 0;                                    // +0x0c
        cRZAutoRefCount<cITSBehaviorConstants> mInfo;          // +0x10: see SpellInfo; null for a reagent
        bool mKnown = false;                                   // +0x14
        int32_t mNumber = 0;                                   // +0x18
        bool mIsNew = false;                                   // +0x1c: known, and not in the list the last time
    };
    static_assert(sizeof(Spell) == 0x20, "layout");
    using SpellList = std::vector<std::unique_ptr<Spell>>;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnObjectDialogVTable();
    static cITSWinProcWitchSpellbook *__cdecl Create(); // 0x71be3e: a new dialog's +8 face, not counted

    cTSWinProcWitchSpellbook();                    // 0x71b735
    ~cTSWinProcWitchSpellbook() noexcept override; // 0x71ba23 (deleting: 0x71bdb4)

    cTSWinProcWitchSpellbook(const cTSWinProcWitchSpellbook &) = delete;
    cTSWinProcWitchSpellbook &operator=(const cTSWinProcWitchSpellbook &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x71c0ae
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, folded 0x6f6b44
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x71cb9e: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x71d1d9: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13, 0x71d181

    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // slot 25, 0x71d043
    // Answers false (folded 0x1474b0): the dialogs with sliders hear them in this slot, and this one has none.
    virtual bool UnidentifiedSlot26(ifaces::cIGZWin *, WindowMessage *) { return false; } // slot 26
    virtual bool CloseDialog(); // slot 27, 0x71bfb7
    virtual bool LoadDialog();  // slot 28, 0x71bee4
    virtual void ShowName();    // slot 29, 0x71c6df

    // cITSObjectDialog
    void UnidentifiedObjectDialog3(uint32_t) override {}
    void UnidentifiedObjectDialog4(uint32_t) override {}
    void SetTarget(cTSObject *target) override; // slot 5, 0x71c598
    // slot 6, 0x71c5ac: takes the Sim from the target's argument 0, and clears that for the answer.
    void Bind(cITSObjectHandle *object, const void *parameters) override;
    uint32_t GetState() override { return mState; } // slot 7, folded
    bool Show() override;                           // slot 8, 0x71c745
    void Accept() override;                         // slot 9, 0x71bdf5: closes the dialog
    void MarkClosed() override;                     // slot 10, 0x71c58d
    cRZString &GetName() override;                  // slot 11, 0x71be84: an empty string
    cTSObject *GetTarget() override;                // slot 12, folded

    SpellList mGoodSpells;                              // +0x10
    SpellList mEvilSpells;                              // +0x1c
    SpellList mNeutralSpells;                           // +0x28
    SpellList mReagentPage;                             // +0x34
    cITSWinProcReagentGrid::ReagentList mReagentCounts; // +0x40: what the selected spell takes; the grid shows them
    // The spells' places in the lists, which SortSpells fills in their order.
    std::vector<int16_t> mGoodOrder;                          // +0x4c
    std::vector<int16_t> mEvilOrder;                          // +0x58
    std::vector<int16_t> mNeutralOrder;                       // +0x64
    std::map<uint16_t, std::unique_ptr<Spell>> mSpellsByPlace; // +0x70
    vacation_ui::ListColors mColors;                    // +0x78
    cRZAutoRefCount<cIGZLegacyImage> mScrollbarArrows;    // +0x8c
    cRZAutoRefCount<cIGZLegacyImage> mScrollbarThumb;     // +0x90
    cRZAutoRefCount<cIGZLegacyImage> mScrollbarContainer; // +0x94
    cRZAutoRefCount<cIGZWinGen> mReagentWindow;         // +0x98
    cRZAutoRefCount<cIGZBuffer> mNewIcon;               // +0x9c
    cRZAutoRefCount<cITSWinProcReagentGrid> mReagentGrid; // +0xa0
    uint32_t mScriptInstance = kScript;                 // +0xa4
    cRZAutoRefCount<ifaces::cIGZWin> mWindow;           // +0xa8
    cRZAutoRefCount<cIGZWinBtn> mAcceptBtn;             // +0xac
    cRZAutoRefCount<cIGZWinText> mNameText;             // +0xb0
    // Never set: only made null (0x71b735) and let go of (0x71d1d9, 0x71ba23), these two.
    cRZAutoRefCount<cIGZUnknown> mUnidentifiedB4;       // +0xb4
    cRZAutoRefCount<ifaces::cIGZWin> mPortrait;         // +0xb8
    cRZAutoRefCount<cIGZUnknown> mUnidentifiedBc;       // +0xbc
    cRZAutoRefCount<cITSWinProcFillBar> mGoodBar;       // +0xc0
    cRZAutoRefCount<cITSWinProcFillBar> mEvilBar;       // +0xc4
    cRZAutoRefCount<ifaces::cIGZWin> mSpellPage;        // +0xc8
    cRZAutoRefCount<cIGZWinText> mDescriptionText;      // +0xcc
    cRZAutoRefCount<cIGZWinText> mSpellNameText;        // +0xd0
    cRZAutoRefCount<cIGZWinText> mReagentsTitle;        // +0xd4
    bool mShowing = false;                              // +0xd8
    // DEVIATION(init): 0x71b735 leaves the bits, the page, the state, the target and +0x164 unset.
    uint16_t mKnownSpells[3] = {};                      // +0xda
    uint16_t mKnownReagents[2] = {};                    // +0xe0
    uint16_t mSeenSpells[3] = {};                       // +0xe4
    uint16_t mSeenReagents[2] = {};                     // +0xea
    cTSUIPropertyTable mListProperties;                 // +0xf0
    cTSUIPropertyTable mGridProperties;                 // +0x114
    cRZAutoRefCount<cITSInventoryToken> mToken;         // +0x138
    uint32_t mPage = kEvilPage;                         // +0x13c: a Page; not read
    cRZAutoRefCount<cIGZWinBtn> mGoodTab;               // +0x140
    cRZAutoRefCount<cIGZWinBtn> mEvilTab;               // +0x144
    cRZAutoRefCount<cIGZWinBtn> mNeutralTab;            // +0x148
    cRZAutoRefCount<cIGZWinBtn> mReagentTab;            // +0x14c
    cRZAutoRefCount<cITSWinListBox> mSpellListBox;      // +0x150
    cRZAutoRefCount<ifaces::cITSPerson> mPerson;        // +0x154
    Spell *mSelected = nullptr;                         // +0x158
    uint32_t mState = kIdle;                            // +0x15c
    ifaces::cTSObject *mTarget = nullptr;               // +0x160
    // Unused: nothing in the class writes or reads it, not even 0x71b735 and 0x71ba23.
    uint32_t mUnidentified164 = 0;                      // +0x164

private:
    void LoadToken(); // 0x71d35f
    // Runs a script of the definition for the target object; false when it fails or isn't there.
    bool RunScript(cITSObjectSelector *definition, const char *name, uint32_t flag) const;
    // The spell or reagent `number`, by the script that says its guid; null when there is none.
    std::unique_ptr<Spell> LoadListItem(cITSObjectSelector *scripts, const char *guidTree, int32_t number) const;
    void LoadSpells(); // 0x71e282
    void AddByPlace(std::unique_ptr<Spell> spell);
    void SortSpells();   // 0x71c48d
    void LoadReagents(); // 0x71dc3f

    void SetUpList(ifaces::cIGZWin *window); // 0x71df81
    void ShowPage(Page page);
    void PressTab(cIGZWinBtn *tab);
    void FillList(const SpellList &spells); // 0x71c88f
    const SpellList &GetShownList() const;
    void ShowSelectedSpell(); // 0x71ca90

    void ClearSpells(SpellList &spells);                                    // 0x71ca50
    void CreateReagentGrid(ifaces::cIGZWin *window);                        // 0x71db29
    void ClearReagentCounts(cITSWinProcReagentGrid::ReagentList &reagents); // 0x71ca20
    void ShowReagents();                                                    // 0x71e889

    void ShowPortrait();                             // 0x71e6fc
    void ShowProgress(ifaces::cIGZWin *window);      // 0x71de67
    void ShowAlignmentBars(ifaces::cIGZWin *window); // 0x71d68e
    void CreateAlignmentBar(uint32_t id, uint32_t style, cRZAutoRefCount<cITSWinProcFillBar> &bar);
    void ShowAlignmentPicture(ifaces::cIGZWin *window); // 0x71d4b6
};

static_assert(sizeof(cTSWinProcWitchSpellbook) == cTSWinProcWitchSpellbook::kSize, "size");
static_assert(offsetof(cTSWinProcWitchSpellbook, mReagentCounts) == 0x40, "layout");
static_assert(offsetof(cTSWinProcWitchSpellbook, mSpellsByPlace) == 0x70, "layout");
static_assert(offsetof(cTSWinProcWitchSpellbook, mScrollbarArrows) == 0x8c, "layout");
static_assert(offsetof(cTSWinProcWitchSpellbook, mWindow) == 0xa8, "layout");
static_assert(offsetof(cTSWinProcWitchSpellbook, mReagentsTitle) == 0xd4, "layout");
static_assert(offsetof(cTSWinProcWitchSpellbook, mKnownSpells) == 0xda, "layout");
static_assert(offsetof(cTSWinProcWitchSpellbook, mListProperties) == 0xf0, "layout");
static_assert(offsetof(cTSWinProcWitchSpellbook, mToken) == 0x138, "layout");
static_assert(offsetof(cTSWinProcWitchSpellbook, mSpellListBox) == 0x150, "layout");
static_assert(offsetof(cTSWinProcWitchSpellbook, mTarget) == 0x160, "layout");

extern "C" const uint8_t cTSWinProcWitchSpellbook_Constructor; // 0x71b735
extern "C" const uint8_t cTSWinProcWitchSpellbook_Destructor;  // 0x71ba23

extern "C" const OwnedVTable ts2_cTSWinProcWitchSpellbook_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcWitchSpellbook_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcWitchSpellbook_object_dialog_vftable;
inline const void *cTSWinProcWitchSpellbook::OwnVTable() { return &ts2_cTSWinProcWitchSpellbook_vftable; }
inline const void *cTSWinProcWitchSpellbook::OwnFaceVTable() { return &ts2_cTSWinProcWitchSpellbook_face_vftable; }
inline const void *cTSWinProcWitchSpellbook::OwnObjectDialogVTable()
{
    return &ts2_cTSWinProcWitchSpellbook_object_dialog_vftable;
}
