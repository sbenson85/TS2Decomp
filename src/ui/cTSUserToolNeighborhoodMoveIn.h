#pragma once
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/MessageIdSet.h"
#include "rz/cRZStopwatch.h"
#include "ts/cTSNHoodUserToolBase.h"
#include "ui/cTSWinProcMergeMoveInChoiceDialog.h"

#include <cstddef>
#include <cstdint>

class cIGZMessage2Standard;
class cIGZVariant;
class cIGZWinBitmap;
class cITSFamily;
class cITSFamilyManager;
class cITSLotInfo;
class cITSNeighborhood;
class cITSWinMultiIconCalloutBox;
class cITSWinProcLotInfoDialog;

// cTSUserToolNeighborhoodMoveIn (0xd8 bytes, game vtable 0xde9084, 38 slots; RVAs 1.18.0.187): the neighbourhood's default
// tool. Moving the mouse outlines the lot under it and shows a callout with what is there; a click opens the lot's dialog,
// a double click enters the lot. With a family in hand its picture follows the mouse and a click moves it in, or says why
// it cannot live there. While a lot is being played the same tool picks where its family goes.
class cTSUserToolNeighborhoodMoveIn : public cTSNHoodUserToolBase {
public:
    static constexpr uint32_t kSize = 0xd8;
    static constexpr uint32_t kVTable = 0xde9084;
    static constexpr uint32_t kClassId = 0x89628273;

    static constexpr uint32_t kOutlineMessage = 0x52001524; // to the lot imposters: which lots to outline (data1)
    static constexpr uint32_t kMoveInMessage = 0x2bea2063;  // loads the lot (data1 0) with the family (data2) on it
    // The family (data2) joins the one on the lot (data3). The tool does it itself, a step (data1) for each message, so
    // that the progress box is drawn in between.
    static constexpr uint32_t kMergeMessage = 0xce920bdd;

    enum Mode : uint32_t {
        kMoveIn = 1,      // the family in hand moves in; without one, the player looks around
        kVisit = 2,       // the family being played goes to a community lot
        kFindLodging = 3, // the family being played is on vacation and has nowhere to stay yet
    };

    cTSUserToolNeighborhoodMoveIn();           // 0x686849
    ~cTSUserToolNeighborhoodMoveIn() noexcept override; // 0x686909 (slot 16, the deleting destructor: 0x6869cc)

    static cTSUserToolNeighborhoodMoveIn *__cdecl Create(); // 0x6874e6, the COM factory

    // cITSUserTool
    bool UnidentifiedSlot3(uint32_t message) override;  // 0x686f18: the message handler (cIGZMessage2 *)
    bool Init(uint32_t family) override;                // 0x6875a8: the family in hand (cIGZVariant *), or null
    bool Shutdown() override;                           // 0x6898af
    bool SetActive(uint32_t active) override;           // 0x6869ee
    uint32_t UnidentifiedSlot10(uint32_t message, uint32_t unused) override; // 0x687941: cancels on kMessageCancel
    void UnidentifiedSlot13() override;                 // 0x68956e: each tick; a click no second one followed takes effect
    uint32_t UnidentifiedSlot15() override;             // 0x68751b: kClassId
    uint32_t OnMouseEventInternal(uint32_t flags, uint32_t eventType, const int32_t *pos) override; // 0x687a3b

    // cTSNHoodUserToolBase
    void HideTooltip() override; // 0x687a17

    // An apartment building was clicked: asks whether to rent there or to join a household, then goes on to ConfirmMoveIn.
    void ChooseApartmentMoveIn(int32_t building); // 0x689812
    // Asks the player to confirm moving the family into mLotId, at its price or with who lives there, and has it done.
    void ConfirmMoveIn(); // 0x686a59
    // Takes up a family (0 for none) and a mode: the cursors and which lots are outlined follow.
    void SetMode(uint32_t mode, uint32_t family); // 0x6895ce

    void OnMouseMove(const int32_t *pos); // 0x688bd1
    void OnClick(const int32_t *pos);     // 0x68858d

    // Whether the lot will do in the current mode. `explain` tells the player why not.
    bool CanChooseLot(int32_t lotId, bool explain); // 0x68833d
    bool CanMoveInto(int32_t lotId, bool explain);  // 0x687e65: the family in hand
    bool CanVisit(int32_t lotId, bool explain);     // 0x6881f1: kVisit only, true in other modes
    bool CanLodgeAt(int32_t lotId, bool explain);   // 0x6883af: kFindLodging only, true in other modes

    void ExplainEmptyLot(cITSLotInfo *lot);         // 0x687aad: what a lot nobody lives on is for
    void ExplainEmptyVacationLot(cITSLotInfo *lot); // 0x689c21: the same in a vacation neighbourhood
    void ExplainNoLot();                            // 0x689710: a family in hand wants a lot

    void SetHoveredLot(int32_t lotId);                           // 0x68968b: 0 for none; highlights it
    bool GetHighlightStyle(int32_t lotId, cRZString *outStyle);  // 0x687521: false without the lot
    void PlaceCallout();                                         // 0x689a39: over mLotId, or hidden without one
    void MoveFamilyPicture(const int32_t *pos);                  // 0x688b0d
    void HidePopups();                                           // 0x688aba: the callout and the family's picture

    bool mIsInitialized;                                // +0x78: between Init and Shutdown
    uint32_t mFamilyId;                                 // +0x7c: the family in hand, or 0
    int32_t mLotId;                                     // +0x80: the lot under the mouse; where the family is to go
    uint32_t mMode;                                     // +0x84: Mode
    uint32_t mCursorOverLot;                            // +0x88
    uint32_t mCursor;                                   // +0x8c
    cRZStopwatch mSinceClick;                           // +0x90: runs while a first click waits for a second
    int32_t mClickPoint[2];                             // +0xa8: where the first one was; never read
    bool mIsUniversity;                                 // +0xb0
    bool mHasSeasons;                                   // +0xb1: the callout shows the lot's season
    MessageIdSet mMessageIds;                           // +0xb4
    cRZAutoRefCount<cITSWinProcLotInfoDialog> mLotInfo; // +0xbc
    cRZAutoRefCount<cITSNeighborhood> mLots;            // +0xc0
    cRZAutoRefCount<cITSFamilyManager> mFamilies;       // +0xc4
    cRZAutoRefCount<cITSWinMultiIconCalloutBox> mCallout; // +0xc8
    cRZAutoRefCount<cIGZWinBitmap> mFamilyPicture;      // +0xcc: follows the mouse
    cITSFamily *mPlayedFamily;                          // +0xd0: of the lot being played, not counted
    cRZAutoRefCount<cITSWinProcMergeMoveInChoiceDialog> mChoiceDialog; // +0xd4: made at the first use

private:
    // Init's.
    void MakeCallout();
    void MakeFamilyPicture(uint32_t family);
    uint32_t ModeFor(bool isPlayingLot);
    // kMergeMessage's: moves everybody and the money of `family` over to `resident`.
    void OnMergeStep(cIGZMessage2Standard *message);
    void MergeFamilies(cITSFamily *family, cITSFamily *resident);
    void FinishMerge(cITSFamily *resident);
    // The mouse's.
    bool IsEmptyLotOfInterest(int32_t lotId);
    bool CanEnterLot(int32_t lotId);
    void EnterLot(const cRZString &name);
    void MoveIntoClickedLot();
    void JoinHousehold(int32_t building);
    // What the callout says of the lot, and the pictures in it.
    void DescribeLot(cITSLotInfo *lot);
    void DescribeEmptyLot(cITSLotInfo *lot, bool isUniversity);
    void DescribeTenants(cITSLotInfo *building);
    void AppendPackagePath(cITSLotInfo *lot);
    void ShowSeasons(cITSLotInfo *lot);
    void AddIcon(uint32_t iconId);

    cITSLotInfo *FindLot(int32_t lotId); // null for 0 and without one
};

static_assert(sizeof(cTSUserToolNeighborhoodMoveIn) == cTSUserToolNeighborhoodMoveIn::kSize, "size");
static_assert(offsetof(cTSUserToolNeighborhoodMoveIn, mIsInitialized) == 0x78, "layout");
static_assert(offsetof(cTSUserToolNeighborhoodMoveIn, mFamilyId) == 0x7c, "layout");
static_assert(offsetof(cTSUserToolNeighborhoodMoveIn, mLotId) == 0x80, "layout");
static_assert(offsetof(cTSUserToolNeighborhoodMoveIn, mMode) == 0x84, "layout");
static_assert(offsetof(cTSUserToolNeighborhoodMoveIn, mCursorOverLot) == 0x88, "layout");
static_assert(offsetof(cTSUserToolNeighborhoodMoveIn, mCursor) == 0x8c, "layout");
static_assert(offsetof(cTSUserToolNeighborhoodMoveIn, mSinceClick) == 0x90, "layout");
static_assert(offsetof(cTSUserToolNeighborhoodMoveIn, mClickPoint) == 0xa8, "layout");
static_assert(offsetof(cTSUserToolNeighborhoodMoveIn, mIsUniversity) == 0xb0, "layout");
static_assert(offsetof(cTSUserToolNeighborhoodMoveIn, mHasSeasons) == 0xb1, "layout");
static_assert(offsetof(cTSUserToolNeighborhoodMoveIn, mMessageIds) == 0xb4, "layout");
static_assert(offsetof(cTSUserToolNeighborhoodMoveIn, mLotInfo) == 0xbc, "layout");
static_assert(offsetof(cTSUserToolNeighborhoodMoveIn, mLots) == 0xc0, "layout");
static_assert(offsetof(cTSUserToolNeighborhoodMoveIn, mFamilies) == 0xc4, "layout");
static_assert(offsetof(cTSUserToolNeighborhoodMoveIn, mCallout) == 0xc8, "layout");
static_assert(offsetof(cTSUserToolNeighborhoodMoveIn, mFamilyPicture) == 0xcc, "layout");
static_assert(offsetof(cTSUserToolNeighborhoodMoveIn, mPlayedFamily) == 0xd0, "layout");
static_assert(offsetof(cTSUserToolNeighborhoodMoveIn, mChoiceDialog) == 0xd4, "layout");

// The compiler's symbols under plain names, for the hooks and the tests.
extern "C" const uint8_t cTSUserToolNeighborhoodMoveIn_Constructor;
extern "C" const uint8_t cTSUserToolNeighborhoodMoveIn_Destructor;
extern "C" const OwnedVTable ts2_cTSUserToolNeighborhoodMoveIn_vftable;

// The virtual functions' RVAs: each runs the member qualified; the calls inside stay virtual, as the original's.
struct cTSUserToolNeighborhoodMoveInAdapters {
    using Self = cTSUserToolNeighborhoodMoveIn;
    static bool __fastcall DoMessage(Self *self, void *, uint32_t message);
    static bool __fastcall Init(Self *self, void *, uint32_t family);
    static bool __fastcall Shutdown(Self *self);
    static bool __fastcall SetActive(Self *self, void *, uint32_t active);
    static uint32_t __fastcall UnidentifiedSlot10(Self *self, void *, uint32_t message, uint32_t unused);
    static void __fastcall UnidentifiedSlot13(Self *self);
    static uint32_t __fastcall UnidentifiedSlot15(Self *self);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static uint32_t __fastcall OnMouseEventInternal(Self *self, void *, uint32_t flags, uint32_t eventType,
                                                    const int32_t *pos);
    static void __fastcall HideTooltip(Self *self);
};
