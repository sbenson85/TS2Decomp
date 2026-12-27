#pragma once
#include "game/owned.h"
#include "gz/cIGZBuffer.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "rz/cRZWinProc4.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ui/VacationDialogParts.h" // ListColors
#include "ui/cIGZLegacyImage.h"
#include "ui/cTSWinListBox.h"
#include "ui/cTSWinProcBaseObjectDialog.h"

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <unordered_map>
#include <vector>

class cITSNeighborhood;
class cITSNeighborhoodManager;
class cTSUIPropertyTable;

namespace ifaces {
class cIGZWin;
class cITSPerson;
class cTSObject;
} // namespace ifaces

// The dialog in which a neighbourhood and a lot of it are picked: where to go, or which lot to buy or sell. RVAs are
// 1.18.0.187.

// The dialog's own face (+8, iid 0x0f663a62, 4 slots).
class cITSWinProcPickNeighborhoodLocationDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x0f663a62;
    virtual cITSObjectDialog *AsObjectDialog() = 0; // slot 3
};

// cTSWinProcPickNeighborhoodLocationDialog (0x178 bytes): the dialog.
//   +0x00 cRZWinProc4 (game vtable 0xdee9b0, 30 slots)
//   +0x08 cITSWinProcPickNeighborhoodLocationDialog (0xdeea2c, 4 slots)
//   +0x0c cITSObjectDialog (0xdeea40, 13 slots)
//
// A list of neighbourhoods, a list of the chosen one's lots, and a picture and texts of what is chosen. The script that
// opens it says what for (Purpose), which decides what is listed. Accepting leaves the neighbourhood's number and the lot's
// (0 for none) in the target's arguments 0 and 1.
class cTSWinProcPickNeighborhoodLocationDialog : public cRZWinProc4,
                                                 public cITSWinProcPickNeighborhoodLocationDialog,
                                                 public cITSObjectDialog {
public:
    static constexpr uint32_t kSize = 0x178;
    static constexpr uint32_t kOriginalVTable = 0xdee9b0;
    static constexpr uint32_t kOriginalFaceVTable = 0xdeea2c;
    static constexpr uint32_t kOriginalObjectVTable = 0xdeea40;

    static constexpr uint32_t kTravelScript = 0xcafe0090;
    static constexpr uint32_t kPropertyScript = 0xabba4500; // with the size and the price of a lot

    // What the lot is picked for: the kinds of dialog the scripts ask for, named after what each lists.
    enum Purpose : uint32_t {
        kNoPurpose = 1,         // before Bind
        // Where to move a grave: lists what kGoToLot does, but asks for a lot and shows the title 0x8000 (0x6e5aa2).
        kMoveGraveTo = 0x1d,
        kGoToLot = 0x1e,        // a community lot, or a neighbourhood
        kBuyBusiness = 0x25,    // a community lot outside the vacation places
        // Its title is "Choose a Lot to Transfer Ownership" for the first and "Choose a Lot" for the second (0x6e5a64,
        // 0x6e5a80).
        kTransferOwnLot = 0x26,
        kPickOwnLot = 0x27,
        kBuyVacationHome = 0x43,
        kPickAnyLot = 0x44,
        kGoOnVacationTo = 0x47, // a hotel or the family's own vacation home
    };

    static constexpr uint32_t kCommandButtonClick = 0x287259f6;
    static constexpr uint32_t kButtonAccept = 0xaaaa;
    static constexpr uint32_t kButtonCancel = 0xbbbb;
    static constexpr uint32_t kNeighborhoodListBox = 0x3001;
    static constexpr uint32_t kLotListBox = 0x4001;

    using LotList = std::vector<cRZAutoRefCount<cITSLotInfo>>;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnObjectVTable();

    static cITSWinProcPickNeighborhoodLocationDialog *__cdecl Create(); // 0x6e4b15: a new one's own face, not counted

    cTSWinProcPickNeighborhoodLocationDialog();                    // 0x6e2e52
    ~cTSWinProcPickNeighborhoodLocationDialog() noexcept override; // 0x6e2fd8 (deleting destructor 0x6e324c)
    cTSWinProcPickNeighborhoodLocationDialog(const cTSWinProcPickNeighborhoodLocationDialog &) = delete;
    cTSWinProcPickNeighborhoodLocationDialog &operator=(const cTSWinProcPickNeighborhoodLocationDialog &) = delete;

    // cIGZUnknown (every face)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x6e526b
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x6e59f6: takes and fills the window
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x6e628d: lets go of its parts
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x6e6056

    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // slot 25, 0x6e6026
    // Answers false (folded 0x1474b0): the dialogs with sliders hear them in this slot, and this one has none.
    virtual bool UnidentifiedPickDialog26(ifaces::cIGZWin *, WindowMessage *) { return false; }
    virtual bool LoadWindow();     // slot 27, 0x6e4d3b: false without a new window
    virtual bool AcceptLocation(); // slot 28, 0x6e4f59: hands the choice to the target and closes, or says why not
    virtual bool CancelChoice();   // slot 29, 0x6e4f32: closes with 0

    // cITSWinProcPickNeighborhoodLocationDialog (+8)
    cITSObjectDialog *AsObjectDialog() override { return this; } // slot 3 (folded 0x1f9910)

    // cITSObjectDialog (+0xc)
    void UnidentifiedObjectDialog3(uint32_t) override {}
    void UnidentifiedObjectDialog4(uint32_t) override {}
    void SetTarget(cTSObject *target) override;                           // slot 5, 0x6e52d2
    void Bind(cITSObjectHandle *object, const void *parameters) override; // slot 6, 0x6e52e6: the purpose and the texts
    uint32_t GetState() override { return mState; }                       // slot 7 (folded 0x5b1920)
    bool Show() override;                                                 // slot 8, 0x6e563d: runs the dialog modally
    void Accept() override;                                               // slot 9, 0x6e326e: cancels
    void MarkClosed() override { mState = kClosed; }                      // slot 10, 0x6e52c7
    cRZString &GetName() override;                                        // slot 11, 0x6e4cbf: an empty static
    cTSObject *GetTarget() override;                                      // slot 12 (folded 0x5b1910)

    // ---- The game's helpers ----
    void ShowPicture(cIGZBuffer *image, const cIGZString &name, const cIGZString &description); // 0x6e33b2
    void ShowLot(cITSLotInfo *lot);                                                             // 0x6e363d
    void ShowNeighborhood(cITSNeighborhoodInfo *info);        // 0x6e392a: no picture and no texts for null
    void FillLots();                                          // 0x6e3b7c: the chosen neighbourhood's
    void FillNeighborhoods();                                 // 0x6e4550: and chooses the first if none is
    bool SetUpListBox(uint32_t id, uint32_t iid, void **out); // 0x6e4b5b
    bool HasHobbyMembership(int32_t neighborId, cITSLotInfo *lot, cITSNeighborhood *neighborhood); // 0x6e3285
    bool IsWitchNeighbor(int32_t neighborId);                 // 0x6e3399
    uint32_t HobbyLotFlag(uint16_t membership);               // 0x6e4d19: the base lot's extra flag of a hobby
    bool IsFamilysLot(cITSLotInfo *lot);                      // 0x6e4e94: its owner is one of the played family
    // 0x6e4e61: the order of the lot list, by the lots' names; a row without a lot is equal to any.
    static int8_t __cdecl CompareRows(uint32_t cellA, uint32_t cellB, uint32_t keyA, uint32_t keyB, bool ascending);

    cRZAutoRefCount<ifaces::cIGZWin> mWindow;                 // +0x10
    bool mBusy = false;                                       // +0x14: Show is running
    uint32_t mPurpose = kNoPurpose;                           // +0x18
    cRZAutoRefCount<cITSNeighborhoodInfo> mNeighborhood;      // +0x1c: the chosen one
    cRZAutoRefCount<cITSNeighborhoodInfo> mHobbyNeighborhood; // +0x20: the one with the secret hobby lots
    cRZAutoRefCount<cITSLotInfo> mLot;                        // +0x24: the chosen lot
    std::unordered_map<uint32_t, LotList> mLots;              // +0x28: by the neighbourhood's number, made when needed
    uint32_t mKindFilter = 0;                                 // +0x48: only neighbourhoods of this kind; 0 for any
    cRZAutoRefCount<cITSWinListBox> mNeighborhoodList;        // +0x4c
    cRZAutoRefCount<cITSWinListBox> mLotList;                 // +0x50
    cRZString mTitleFormat;                                   // +0x54: the title's caption as the script has it
    cRZAutoRefCount<ifaces::cIGZWin> mTitle;                  // +0x74
    vacation_ui::ListColors mColors;                          // +0x78
    uint32_t mDisabledRowColor = vacation_ui::ListColors::kBlack; // +0x8c
    uint32_t mRowHeight = 0;                                  // +0x90
    cRZAutoRefCount<cIGZUnknown> mFont;                       // +0x94
    cRZAutoRefCount<cIGZLegacyImage> mScrollbarContainer;     // +0x98
    cRZAutoRefCount<cIGZLegacyImage> mScrollbarArrows;        // +0x9c
    cRZAutoRefCount<cIGZLegacyImage> mScrollbarThumb;         // +0xa0
    cRZAutoRefCount<cIGZBuffer> mPictureMask;                 // +0xa4
    cRZString mTexts[4];                                      // +0xa8: from the target's strings; the second is the prompt
    cRZString mPriceFormat;                                   // +0x128: the price's caption as the script has it
    cRZAutoRefCount<ifaces::cIGZWin> mPrice;                  // +0x148
    cRZAutoRefCount<cIGZBuffer> mOwnLotIcon;                  // +0x14c
    cRZAutoRefCount<cIGZBuffer> mOwnVacationLotIcon;          // +0x150
    cRZAutoRefCount<cIGZBuffer> mOccupiedLotIcon;             // +0x154
    cRZAutoRefCount<cIGZBuffer> mSecretLotIcon;               // +0x158
    cRZAutoRefCount<cIGZBuffer> mHobbyLotIcon;                // +0x15c
    // Never set: only the constructor writes it. The icon of witches' lots, by its place (0x6e4373 alone reads it).
    cRZAutoRefCount<cIGZBuffer> mWitchLotIcon;                // +0x160
    uint32_t mState = kIdle;                                  // +0x164
    ifaces::cTSObject *mTarget = nullptr;                     // +0x168
    ifaces::cTSObject *mStackObject = nullptr;                // +0x16c
    cRZAutoRefCount<ifaces::cITSPerson> mPerson;              // +0x170: the target as a Sim
    int32_t mNeighborId = 0;                                  // +0x174: the Sim who goes, 0 for none

private:
    struct Refusal { // a text of the game's string tables
        uint16_t table;
        uint16_t entry;
    };

    bool IsAbout(std::initializer_list<Purpose> purposes) const;
    bool ShowsPrices() const;   // the window is kPropertyScript's
    bool ListsLotIcons() const; // the lot list has a column of icons before the names
    ifaces::cIGZWin *FindChild(uint32_t id) const;

    void ShowPurposeParts();
    uint32_t LoadLook(cTSUIPropertyTable &properties);
    void SetUpLotColumns(uint32_t iconWidth);

    void OnNeighborhoodClicked(int32_t row);
    void OnLotSelected(int32_t row);
    void EnableAccept(bool enabled);
    bool NeedsLot() const; // the chosen neighbourhood is a secret one, of which only the lots can be gone to
    bool FindRefusal(Refusal &refusal);
    bool ListsOnlyApartments();

    void ShowLotFacts(cITSLotInfo &lot);
    int32_t GetLotPrice(int32_t lotNumber);

    bool HidesUniversities(cITSNeighborhoodManager &manager, cITSNeighborhoodInfo &current);
    bool ListsNeighborhood(cITSNeighborhoodInfo &info, cITSNeighborhoodInfo &current, bool hideUniversities);
    void AddNeighborhoodRow(cITSNeighborhoodInfo &info);

    LotList CollectLots(bool withHobbyLots);
    bool ListsLot(cITSLotInfo &lot, cITSNeighborhood &neighborhood);
    bool IsOpenTo(cITSLotInfo &lot, cITSNeighborhood &neighborhood);
    bool RunTargetTree(const char *name);
    void AddGoHomeRow();
    void AddLotRow(cITSLotInfo &lot);
    cIGZBuffer *GetLotIcon(cITSLotInfo &lot, bool occupied);
};

static_assert(sizeof(cTSWinProcPickNeighborhoodLocationDialog) == cTSWinProcPickNeighborhoodLocationDialog::kSize, "size");
static_assert(offsetof(cTSWinProcPickNeighborhoodLocationDialog, mWindow) == 0x10, "layout");
static_assert(offsetof(cTSWinProcPickNeighborhoodLocationDialog, mBusy) == 0x14, "layout");
static_assert(offsetof(cTSWinProcPickNeighborhoodLocationDialog, mPurpose) == 0x18, "layout");
static_assert(offsetof(cTSWinProcPickNeighborhoodLocationDialog, mNeighborhood) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcPickNeighborhoodLocationDialog, mHobbyNeighborhood) == 0x20, "layout");
static_assert(offsetof(cTSWinProcPickNeighborhoodLocationDialog, mLot) == 0x24, "layout");
static_assert(offsetof(cTSWinProcPickNeighborhoodLocationDialog, mLots) == 0x28, "layout");
static_assert(offsetof(cTSWinProcPickNeighborhoodLocationDialog, mKindFilter) == 0x48, "layout");
static_assert(offsetof(cTSWinProcPickNeighborhoodLocationDialog, mTitleFormat) == 0x54, "layout");
static_assert(offsetof(cTSWinProcPickNeighborhoodLocationDialog, mTitle) == 0x74, "layout");
static_assert(offsetof(cTSWinProcPickNeighborhoodLocationDialog, mColors) == 0x78, "layout");
static_assert(offsetof(cTSWinProcPickNeighborhoodLocationDialog, mFont) == 0x94, "layout");
static_assert(offsetof(cTSWinProcPickNeighborhoodLocationDialog, mPictureMask) == 0xa4, "layout");
static_assert(offsetof(cTSWinProcPickNeighborhoodLocationDialog, mTexts) == 0xa8, "layout");
static_assert(offsetof(cTSWinProcPickNeighborhoodLocationDialog, mPriceFormat) == 0x128, "layout");
static_assert(offsetof(cTSWinProcPickNeighborhoodLocationDialog, mPrice) == 0x148, "layout");
static_assert(offsetof(cTSWinProcPickNeighborhoodLocationDialog, mState) == 0x164, "layout");
static_assert(offsetof(cTSWinProcPickNeighborhoodLocationDialog, mTarget) == 0x168, "layout");
static_assert(offsetof(cTSWinProcPickNeighborhoodLocationDialog, mPerson) == 0x170, "layout");
static_assert(offsetof(cTSWinProcPickNeighborhoodLocationDialog, mNeighborId) == 0x174, "layout");

// The compiler's symbols under plain names, for the hooks and the tests.
extern "C" const uint8_t cTSWinProcPickNeighborhoodLocationDialog_Constructor; // 0x6e2e52
extern "C" const uint8_t cTSWinProcPickNeighborhoodLocationDialog_Destructor;  // 0x6e2fd8

extern "C" const OwnedVTable ts2_cTSWinProcPickNeighborhoodLocationDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPickNeighborhoodLocationDialog_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPickNeighborhoodLocationDialog_object_vftable;
inline const void *cTSWinProcPickNeighborhoodLocationDialog::OwnVTable()
{
    return &ts2_cTSWinProcPickNeighborhoodLocationDialog_vftable;
}
inline const void *cTSWinProcPickNeighborhoodLocationDialog::OwnFaceVTable()
{
    return &ts2_cTSWinProcPickNeighborhoodLocationDialog_face_vftable;
}
inline const void *cTSWinProcPickNeighborhoodLocationDialog::OwnObjectVTable()
{
    return &ts2_cTSWinProcPickNeighborhoodLocationDialog_object_vftable;
}

// The game's RVAs (src/hook/tables/cTSWinProcPickNeighborhoodLocationDialog.cpp): each runs the member qualified; the calls
// inside stay virtual, as the original's.
struct cTSWinProcPickNeighborhoodLocationDialogAdapters {
    using Self = cTSWinProcPickNeighborhoodLocationDialog;
    using Face = cITSObjectDialog;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnButtonClick(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall LoadWindow(Self *self);
    static bool __fastcall AcceptLocation(Self *self);
    static bool __fastcall CancelChoice(Self *self);
    static void __fastcall SetTarget(Face *face, void *, cTSObject *target);
    static void __fastcall Bind(Face *face, void *, cITSObjectHandle *object, const void *parameters);
    static bool __fastcall Show(Face *face);
    static void __fastcall Accept(Face *face);
    static void __fastcall MarkClosed(Face *face);
    static cRZString *__fastcall GetName(Face *face);

    static void __fastcall ShowPicture(Self *self, void *, cIGZBuffer *image, const cIGZString *name,
                                       const cIGZString *description);
    static void __fastcall ShowLot(Self *self, void *, cITSLotInfo *lot);
    static void __fastcall ShowNeighborhood(Self *self, void *, cITSNeighborhoodInfo *info);
    static void __fastcall FillLots(Self *self);
    static void __fastcall FillNeighborhoods(Self *self);
    static bool __fastcall SetUpListBox(Self *self, void *, uint32_t id, uint32_t iid, void **out);
    static bool __fastcall HasHobbyMembership(Self *self, void *, int32_t neighborId, cITSLotInfo *lot,
                                              cITSNeighborhood *neighborhood);
    static bool __fastcall IsWitchNeighbor(Self *self, void *, int32_t neighborId);
    static uint32_t __fastcall HobbyLotFlag(Self *self, void *, uint16_t membership);
    static bool __fastcall IsFamilysLot(Self *self, void *, cITSLotInfo *lot);
};
