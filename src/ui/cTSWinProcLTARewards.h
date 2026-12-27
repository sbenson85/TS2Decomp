#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "rz/cRZWinProc4.h"
#include "simantics/cTSBehaviorConstants.h"
#include "ts/cTSInventoryToken.h"
#include "ts/cTSObjectSelector.h"
#include "ui/cIGZWinMessageFilter.h"
#include "ui/cTSUIPropertyTable.h"
#include "ui/cTSWinProcLTARewardPopup.h"

#include <cstddef>
#include <cstdint>
#include <unordered_map>

class cIGZScriptableControlSet;
class cITSInventory;
class cITSNeighbor;
namespace ifaces {
class cIGZWin;
class cITSPerson;
} // namespace ifaces

// The benefits a Sim gets for its lifetime aspiration (the game's "LTA"): an object of the game's data has their texts,
// pictures and constants. The game has what is here inlined, so it has no RVA of its own.
namespace lifetime_benefits {

constexpr uint32_t kObjectId = 0x13e4861c;
// The object's constants. Of the first, the numbers of the two general tracks (0 and 1), then the number of each
// aspiration's track, by the aspiration's index; of the second, each benefit's cost in points.
constexpr uint16_t kTrackConstants = 0x1019;
constexpr int32_t kFirstAspirationTrack = 2;
constexpr uint16_t kCostConstants = 0x101a;

// The object, not counted; null when the game's data has none.
cITSObjectSelector *FindObject();
// The two texts of a benefit, by its index: what it is called and what it does.
void GetTexts(cITSObjectSelector *object, uint16_t index, cIGZString *title, cIGZString *description);
// A benefit's picture, by the same index.
bool GetImage(cITSObjectSelector *object, int32_t index, uint32_t iid, void **out);

} // namespace lifetime_benefits

// cTSWinProcLTARewards (0x108 bytes; RVAs 1.18.0.187): the modal dialog where the player spends the points a Sim earned
// with its lifetime aspiration. A sister of cTSWinProcBusinessRewards: the benefits are in tracks (columns), each benefit
// of a track needing the one before it. Two tracks are anybody's, the third is the primary aspiration's. The fourth is the
// secondary aspiration's: its first benefit is to have one, which another dialog asks for
// (cTSWinProcSecondaryAspirationChooser). What the Sim has is kept in a token of its inventory; accepting writes it there
// and tells the scripts.
//   +0x00 cRZWinProc4 (the game's vtable 0xdfd29c, 28 slots)
//   +0x08 cIGZWinMessageFilter (0xdfd310, 4 slots): on every benefit's button, for the popup
// Tracks and rewards are counted from 1. A reward's id is its track in the high word and its number in the low one.
class cTSWinProcLTARewards : public cRZWinProc4, public cIGZWinMessageFilter {
public:
    static constexpr uint32_t kSize = 0x108;
    static constexpr uint32_t kOriginalVTable = 0xdfd29c;
    static constexpr uint32_t kOriginalFilterVTable = 0xdfd310;

    static constexpr uint32_t kScriptInstance = 0xbb40008;
    static constexpr uint32_t kPanelScriptInstance = 0xbb40016;
    static constexpr int32_t kCommandButtonClick = 0x287259f6;

    // The dialog's children.
    enum Control : uint32_t {
        kTrackHost = 0xab00, // with the track's number
        kPointsText = 0xab07,
        kPropertyHost = 0xcccc,
        kAcceptButton = 0xa6002,
        kCancelButton = 0xa6003,
        kTitleText = 0xa6006, // its caption is the title's format
        kPrimaryAspirationText = 0x14063051,
        kSecondaryAspirationText = 0x14063052,
        kRewardButton = 0x10000000, // with the reward's id
    };
    // The children of one reward's panel; the button and the icon of a reward the Sim has are others.
    enum PanelControl : uint32_t {
        kPanelLinkOpen = 0xaa01, // the line to the reward before it
        kPanelLinkClosed = 0xaa02,
        kPanelButton = 0xaa03, // until it gets its reward's id
        kPanelOwnedButton = 0xaa04,
        kPanelMask = 0xaa0a,
        kPanelDisabledMark = 0xaa0b,
        kPanelIcon = 0xaa0c,
        kPanelOwnedIcon = 0xaa0d,
        kPanelChosenMark = 0xaa10,
        kPanelOwnedMark = 0xaa11,
    };

    enum Track : int32_t {
        kLastGeneralTrack = 2,
        kPrimaryTrack = 3,
        kSecondaryTrack = 4,
    };

    static const void *OwnVTable();
    static const void *OwnFilterVTable();

    cTSWinProcLTARewards();                    // 0x78607f
    ~cTSWinProcLTARewards() noexcept override; // 0x786203 (deleting: 0x786365)

    cTSWinProcLTARewards(const cTSWinProcLTARewards &) = delete;
    cTSWinProcLTARewards &operator=(const cTSWinProcLTARewards &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override { return cRZWinProc4::QueryInterface(riid, ppv); }
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, folded 0x77e0df: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x788039: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, folded 0x5d6cc9

    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // slot 25, 0x787fce
    virtual bool LoadDialog(int32_t neighborId);                                 // slot 26, 0x78757a
    // slot 27, 0x787d93: shows the dialog until it is closed, and closes its window. 0 when it cannot be shown.
    virtual uint32_t ShowModal();

    // cIGZWinMessageFilter: slot 3, 0x7870dd: the popup comes and goes with the pointer.
    bool FilterMessage(ifaces::cIGZWin *window, WindowMessage *message) override;

    void AcceptRewards(); // 0x786387: gives the Sim what was chosen
    void CancelRewards(); // 0x7864ee: takes a secondary aspiration that was chosen here away again
    bool LoadRewards();   // 0x786537: the selected Sim's points and rewards, and the panels; false without a Sim
    void CreatePanels();  // 0x78702f
    void CreateTrackPanels(int32_t track, ifaces::cIGZWin *host);                 // 0x786f6c: the last reward on top
    void UpdatePanels();                                                          // 0x787ef3: and the points left
    void UpdatePanel(int32_t track, int32_t reward, ifaces::cIGZWin *panel);      // 0x786b06
    bool SetReward(uint32_t id, bool chosen); // 0x787650: false when the player did not choose a secondary aspiration
    int16_t GetAspirationIndex(uint16_t bits);               // 0x78730c: the last of the nine, below 0 for none
    int16_t GetRewardIndex(int32_t track, int32_t reward);   // 0x787345: from 1, below 0 for none
    bool GetRewardImage(int32_t track, int32_t reward, uint32_t iid, void **out);                   // 0x7874e9
    bool GetRewardTexts(int32_t track, int32_t reward, cIGZString *title, cIGZString *description); // 0x7873dc
    bool CanChoose(int32_t track, int32_t reward);                                                  // 0x78798f: or take back
    bool IsChosen(int32_t track, int32_t reward); // folded 0x77d9d1 (cTSWinProcBusinessRewards::IsChosen): or owned

    using RewardCounts = std::unordered_map<int32_t, int32_t>;

    static constexpr int16_t kNoAspiration = -1;

    bool mShowing = false;                               // +0x0c
    cRZAutoRefCount<ifaces::cIGZWin> mWindow;            // +0x10
    cRZAutoRefCount<cIGZScriptableControlSet> mControls; // +0x14
    cTSUIPropertyTable mProperties;                      // +0x18
    cRZAutoRefCount<cTSWinProcLTARewardPopup> mPopup;    // +0x3c
    cRZString mTitleFormat;                              // +0x40
    int32_t mNeighborId = 0;                             // +0x60
    int32_t mTrackCount = 5;                             // +0x64
    int32_t mRewardsPerTrack = 5;                        // +0x68
    int32_t mPoints = 0;                                 // +0x6c: left to spend
    RewardCounts mOwned;                                 // +0x70: by track, how many rewards the Sim has
    RewardCounts mChosen;                                // +0x90: and how many with those chosen here
    cRZAutoRefCount<cITSObjectSelector> mRewardObject;   // +0xb0: lifetime_benefits::FindObject
    cRZAutoRefCount<cITSInventoryToken> mToken;          // +0xb4: the Sim's, with the rewards it has by track
    // DEVIATION(init): 0x78607f leaves the two aspirations as the block had them; LoadRewards sets them for a teen or older.
    int16_t mPrimaryAspiration = kNoAspiration;          // +0xb8: by index
    int16_t mSecondaryAspiration = kNoAspiration;        // +0xba
    cRZAutoRefCount<ifaces::cITSPerson> mPerson;         // +0xbc
    cRZAutoRefCount<cITSBehaviorConstants> mTracks;      // +0xc0: lifetime_benefits::kTrackConstants
    cRZAutoRefCount<cITSBehaviorConstants> mCosts;       // +0xc4: lifetime_benefits::kCostConstants
    // Never filled. The types are those of cTSWinProcBusinessRewards::mTrackRewards and mRewardNames, whose
    // constructor, tidy and clear bodies the game uses here as well; probably left from copying that class.
    std::unordered_map<int32_t, cRZAutoRefCount<cITSBehaviorConstants>> mUnidentifiedC8; // +0xc8
    std::unordered_map<int32_t, const char *> mUnidentifiedE8;                           // +0xe8

private:
    int32_t GetPersonData(uint32_t field);
    bool IsTrackLocked(int32_t track);
    int32_t GetCost(int32_t track, int32_t reward);
    bool ChooseSecondaryAspiration();
    void ShowTitle(cITSNeighbor *neighbor);
    void ShowText(uint32_t textId, uint16_t table, uint16_t entry);
    void ShowAspirations();
    void ShowAspiration(uint32_t textId, int16_t aspiration);
    void LoadToken(cITSInventory *inventory);
    void LoadRewardObject();
    void ShowPoints();
};

static_assert(sizeof(cTSWinProcLTARewards) == cTSWinProcLTARewards::kSize, "size");
static_assert(offsetof(cTSWinProcLTARewards, mShowing) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcLTARewards, mWindow) == 0x10, "layout");
static_assert(offsetof(cTSWinProcLTARewards, mControls) == 0x14, "layout");
static_assert(offsetof(cTSWinProcLTARewards, mProperties) == 0x18, "layout");
static_assert(offsetof(cTSWinProcLTARewards, mPopup) == 0x3c, "layout");
static_assert(offsetof(cTSWinProcLTARewards, mTitleFormat) == 0x40, "layout");
static_assert(offsetof(cTSWinProcLTARewards, mNeighborId) == 0x60, "layout");
static_assert(offsetof(cTSWinProcLTARewards, mPoints) == 0x6c, "layout");
static_assert(offsetof(cTSWinProcLTARewards, mOwned) == 0x70, "layout");
static_assert(offsetof(cTSWinProcLTARewards, mChosen) == 0x90, "layout");
static_assert(offsetof(cTSWinProcLTARewards, mRewardObject) == 0xb0, "layout");
static_assert(offsetof(cTSWinProcLTARewards, mToken) == 0xb4, "layout");
static_assert(offsetof(cTSWinProcLTARewards, mPrimaryAspiration) == 0xb8, "layout");
static_assert(offsetof(cTSWinProcLTARewards, mSecondaryAspiration) == 0xba, "layout");
static_assert(offsetof(cTSWinProcLTARewards, mPerson) == 0xbc, "layout");
static_assert(offsetof(cTSWinProcLTARewards, mTracks) == 0xc0, "layout");
static_assert(offsetof(cTSWinProcLTARewards, mCosts) == 0xc4, "layout");
static_assert(offsetof(cTSWinProcLTARewards, mUnidentifiedC8) == 0xc8, "layout");
static_assert(offsetof(cTSWinProcLTARewards, mUnidentifiedE8) == 0xe8, "layout");

extern "C" const uint8_t cTSWinProcLTARewards_Constructor; // 0x78607f
extern "C" const uint8_t cTSWinProcLTARewards_Destructor;  // 0x786203

extern "C" const OwnedVTable ts2_cTSWinProcLTARewards_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcLTARewards_filter_vftable;
inline const void *cTSWinProcLTARewards::OwnVTable() { return &ts2_cTSWinProcLTARewards_vftable; }
inline const void *cTSWinProcLTARewards::OwnFilterVTable() { return &ts2_cTSWinProcLTARewards_filter_vftable; }

// The game's RVAs (src/hook/tables/cTSWinProcLTARewards.cpp): each runs the member qualified.
struct cTSWinProcLTARewardsAdapters {
    using Self = cTSWinProcLTARewards;
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnButtonClick(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall LoadDialog(Self *self, void *, int32_t neighborId);
    static uint32_t __fastcall ShowModal(Self *self);
    static bool __fastcall FilterMessage(cIGZWinMessageFilter *face, void *, ifaces::cIGZWin *window,
                                         WindowMessage *message);
    static void __fastcall AcceptRewards(Self *self);
    static void __fastcall CancelRewards(Self *self);
    static bool __fastcall LoadRewards(Self *self);
    static void __fastcall CreatePanels(Self *self);
    static void __fastcall CreateTrackPanels(Self *self, void *, int32_t track, ifaces::cIGZWin *host);
    static void __fastcall UpdatePanels(Self *self);
    static void __fastcall UpdatePanel(Self *self, void *, int32_t track, int32_t reward, ifaces::cIGZWin *panel);
    static bool __fastcall SetReward(Self *self, void *, uint32_t id, bool chosen);
    static int16_t __fastcall GetAspirationIndex(Self *self, void *, uint16_t bits);
    // The game's callers take the whole register.
    static int32_t __fastcall GetRewardIndex(Self *self, void *, int32_t track, int32_t reward);
    static bool __fastcall GetRewardImage(Self *self, void *, int32_t track, int32_t reward, uint32_t iid, void **out);
    static bool __fastcall GetRewardTexts(Self *self, void *, int32_t track, int32_t reward, cIGZString *title,
                                          cIGZString *description);
    static bool __fastcall CanChoose(Self *self, void *, int32_t track, int32_t reward);
};
