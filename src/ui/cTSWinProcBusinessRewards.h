#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "rz/cRZWinProc4.h"
#include "simantics/cTSBehaviorConstants.h"
#include "ts/cTSObjectSelector.h"
#include "ui/cIGZWinMessageFilter.h"
#include "ui/cTSUIPropertyTable.h"
#include "ui/cTSWinProcBusinessRewardPopup.h"

#include <cstddef>
#include <cstdint>
#include <unordered_map>

class cIGZScriptableControlSet;
class cITSDataTables;
namespace ifaces {
class cIGZWin;
} // namespace ifaces

// cTSWinProcBusinessRewards (0xf8 bytes; RVAs 1.18.0.187): the modal dialog where a business owner spends reward points.
// The rewards are in tracks (columns), each reward of a track needing the one before it. What the owner has already is
// kept in their data tables by name; accepting adds what was chosen there and tells the scripts.
//   +0x00 cRZWinProc4 (the game's vtable 0xdfc57c, 29 slots)
//   +0x08 cIGZWinMessageFilter (0xdfc5f4, 4 slots): on every reward's button, for the popup
// Tracks and rewards are counted from 1. A reward's id is its track in the high word and its number in the low one.
class cTSWinProcBusinessRewards : public cRZWinProc4, public cIGZWinMessageFilter {
public:
    static constexpr uint32_t kSize = 0xf8;
    static constexpr uint32_t kOriginalVTable = 0xdfc57c;
    static constexpr uint32_t kOriginalFilterVTable = 0xdfc5f4;

    static constexpr uint32_t kScriptInstance = 0xabba4020;
    static constexpr uint32_t kPanelScriptInstance = 0xabba4023;
    static constexpr int32_t kCommandButtonClick = 0x287259f6;

    // The dialog's children.
    enum Control : uint32_t {
        kTrackHost = 0xab00, // with the track's number
        kPointsText = 0xab07,
        kPropertyHost = 0xcccc,
        kAcceptButton = 0xa6002,
        kCancelButton = 0xa6003,
        kTitleText = 0xa6006,          // its caption is the title's format
        kRewardButton = 0x10000000,    // with the reward's id
    };
    // The children of one reward's panel; the button and the icon of a reward the owner has are others.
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

    static const void *OwnVTable();
    static const void *OwnFilterVTable();

    cTSWinProcBusinessRewards();                    // 0x77c6b4
    ~cTSWinProcBusinessRewards() noexcept override; // 0x77c826 (deleting: 0x77c946)

    cTSWinProcBusinessRewards(const cTSWinProcBusinessRewards &) = delete;
    cTSWinProcBusinessRewards &operator=(const cTSWinProcBusinessRewards &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override { return cRZWinProc4::QueryInterface(riid, ppv); }
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, folded 0x77e0df: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x77e1ad: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, folded 0x5d6cc9

    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // slot 25, 0x77e149
    virtual bool LoadDialog(int32_t neighborId);                                 // slot 26, 0x77d808
    // slot 27, 0x77dd26: shows the dialog until it is closed, and closes its window. 0 when it cannot be shown.
    virtual uint32_t ShowModal();
    virtual ifaces::cIGZWin *GetWindow() { return mWindow.Get(); } // slot 28, folded 0x149cf0

    // cIGZWinMessageFilter: slot 3, 0x77d537: the popup comes and goes with the pointer.
    bool FilterMessage(ifaces::cIGZWin *window, WindowMessage *message) override;

    void AcceptRewards(); // 0x77c968: gives the owner what was chosen
    bool LoadRewards();   // 0x77cb4a: the owner's points and rewards, and the panels; false without the owner
    void CreatePanels();  // 0x77d489
    void CreateTrackPanels(int32_t track, ifaces::cIGZWin *host);                 // 0x77d3c6: the last reward on top
    void UpdatePanels();                                                          // 0x77de6e: and the points left
    void UpdatePanel(int32_t track, int32_t reward, ifaces::cIGZWin *panel);      // 0x77cf60
    bool SetReward(uint32_t id, bool chosen);                                     // 0x77d8e6
    bool GetRewardImage(int32_t track, int32_t reward, uint32_t iid, void **out); // 0x77d7ae
    bool GetRewardTexts(int32_t track, int32_t reward, cIGZString *title, cIGZString *description); // 0x77d6dd
    bool CanChoose(int32_t track, int32_t reward); // 0x77d969: or take back
    bool IsChosen(int32_t track, int32_t reward);  // 0x77d9d1: or owned

    using RewardCounts = std::unordered_map<int32_t, int32_t>;

    bool mShowing = false;                               // +0x0c
    cRZAutoRefCount<ifaces::cIGZWin> mWindow;            // +0x10
    cRZAutoRefCount<cIGZScriptableControlSet> mControls; // +0x14
    cTSUIPropertyTable mProperties;                      // +0x18
    cRZAutoRefCount<cTSWinProcBusinessRewardPopup> mPopup; // +0x3c
    cRZString mTitleFormat;                              // +0x40
    int32_t mNeighborId = 0;                             // +0x60
    int32_t mTrackCount = 5;                             // +0x64
    int32_t mRewardsPerTrack = 5;                        // +0x68
    int32_t mPoints = 0;                                 // +0x6c: left to spend
    RewardCounts mOwned;                                 // +0x70: by track, how many rewards the owner has
    RewardCounts mChosen;                                // +0x90: and how many with those chosen here
    cRZAutoRefCount<cITSObjectSelector> mRewardObject;   // +0xb0: has the rewards' texts and pictures
    cRZAutoRefCount<cITSBehaviorConstants> mTracks;      // +0xb4: the id of each track's constants
    std::unordered_map<int32_t, cRZAutoRefCount<cITSBehaviorConstants>> mTrackRewards; // +0xb8: a track's reward indices
    std::unordered_map<int32_t, const char *> mRewardNames; // +0xd8: by reward index; the scripts own the names

private:
    int16_t GetRewardIndex(int32_t track, int32_t reward);
    void ShowTitle(cIGZString *ownerName);
    void LoadRewardNames();
    void LoadTrack(int32_t track, cITSDataTables &ownerData);
    void ShowPoints();
};

static_assert(sizeof(cTSWinProcBusinessRewards) == cTSWinProcBusinessRewards::kSize, "size");
static_assert(offsetof(cTSWinProcBusinessRewards, mShowing) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcBusinessRewards, mWindow) == 0x10, "layout");
static_assert(offsetof(cTSWinProcBusinessRewards, mProperties) == 0x18, "layout");
static_assert(offsetof(cTSWinProcBusinessRewards, mPopup) == 0x3c, "layout");
static_assert(offsetof(cTSWinProcBusinessRewards, mTitleFormat) == 0x40, "layout");
static_assert(offsetof(cTSWinProcBusinessRewards, mNeighborId) == 0x60, "layout");
static_assert(offsetof(cTSWinProcBusinessRewards, mPoints) == 0x6c, "layout");
static_assert(offsetof(cTSWinProcBusinessRewards, mOwned) == 0x70, "layout");
static_assert(offsetof(cTSWinProcBusinessRewards, mChosen) == 0x90, "layout");
static_assert(offsetof(cTSWinProcBusinessRewards, mRewardObject) == 0xb0, "layout");
static_assert(offsetof(cTSWinProcBusinessRewards, mTrackRewards) == 0xb8, "layout");
static_assert(offsetof(cTSWinProcBusinessRewards, mRewardNames) == 0xd8, "layout");

extern "C" const uint8_t cTSWinProcBusinessRewards_Constructor; // 0x77c6b4
extern "C" const uint8_t cTSWinProcBusinessRewards_Destructor;  // 0x77c826

extern "C" const OwnedVTable ts2_cTSWinProcBusinessRewards_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcBusinessRewards_filter_vftable;
inline const void *cTSWinProcBusinessRewards::OwnVTable() { return &ts2_cTSWinProcBusinessRewards_vftable; }
inline const void *cTSWinProcBusinessRewards::OwnFilterVTable() { return &ts2_cTSWinProcBusinessRewards_filter_vftable; }

// The game's RVAs (src/hook/tables/cTSWinProcBusinessRewardsBadges.cpp): each runs the member qualified.
struct cTSWinProcBusinessRewardsAdapters {
    using Self = cTSWinProcBusinessRewards;
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnButtonClick(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall LoadDialog(Self *self, void *, int32_t neighborId);
    static uint32_t __fastcall ShowModal(Self *self);
    static bool __fastcall FilterMessage(cIGZWinMessageFilter *face, void *, ifaces::cIGZWin *window,
                                         WindowMessage *message);
    static void __fastcall AcceptRewards(Self *self);
    static bool __fastcall LoadRewards(Self *self);
    static void __fastcall CreatePanels(Self *self);
    static void __fastcall CreateTrackPanels(Self *self, void *, int32_t track, ifaces::cIGZWin *host);
    static void __fastcall UpdatePanels(Self *self);
    static void __fastcall UpdatePanel(Self *self, void *, int32_t track, int32_t reward, ifaces::cIGZWin *panel);
    static bool __fastcall SetReward(Self *self, void *, uint32_t id, bool chosen);
    static bool __fastcall GetRewardImage(Self *self, void *, int32_t track, int32_t reward, uint32_t iid, void **out);
    static bool __fastcall GetRewardTexts(Self *self, void *, int32_t track, int32_t reward, cIGZString *title,
                                          cIGZString *description);
    static bool __fastcall CanChoose(Self *self, void *, int32_t track, int32_t reward);
    static bool __fastcall IsChosen(Self *self, void *, int32_t track, int32_t reward);
};
