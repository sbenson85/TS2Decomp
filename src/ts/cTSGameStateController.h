#pragma once
#include "gz/PadSlots.h"
#include "gz/cGZEventReflector.h"
#include "gz/cGZDBSegmentPackedFile.h" // GZServiceAllocator
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cRZAutoRefCount.h"
#include "misc/ClassesRound4.h" // cTSUninstalledNeighborhoodTemplatesFilter
#include "rz/MessageIdSet.h"
#include "simantics/ServiceRefVector.h"
#include "ts/cITSGameStateController.h"
#include "ts/cTSLoadLotController.h"
#include "ts/cTSLoadNeighborhoodController.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNeighborhoodDataImportExportContext.h"
#include "ts/cTSSaveLotController.h"
#include "ts/cTSSaveNeighborhoodController.h"
#include "ts/cTSStartupController.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

class cIGZMessage2Standard;                    // gz/cIGZMessage2Standard.h
class cITSFamily;                              // ts/cTSFamily.h
class cITSFamilyManager;                       // ts/cTSFamilyManager.h
class cITSNeighborManager;                     // ts/cTSNeighborManager.h
class cITSNeighborhood;                        // ts/cTSNeighborhood.h
class cITSNeighborhoodGroupData;               // ts/cTSNeighborhoodGroupData.h
class cITSObjectSelector;                      // ts/cTSObjectSelector.h
class cITSPersistSystem;                       // ts/cTSPersistSystem.h
class cRZString;                               // rz/cRZString.h
class GUIDTranslation;                         // ts/ObjectSaveTypeTable.h
namespace gsc {
class cITSNewNeighborhoodSpecification;         // ts/cTSGameStateControllerParts.h
}
namespace ifaces {
class GscObjectTable;
}

// The object slot 31 is given: its slot 19 names a second object the controller keeps.
class cIUnidentifiedItem31 : public padslots::PadAfter<cIGZUnknown, 16> {
public:
    virtual cIGZUnknown *GetLinkedObject() = 0; // slot 19 (+0x4c)
};

// A vector of counted pointers in allocator-service storage that releases them and frees its block when destroyed.
struct OwnedRefVector : ServiceRefVector {
    OwnedRefVector() : ServiceRefVector{} {}
    ~OwnedRefVector() { ReleaseAndFree(); }
    OwnedRefVector(const OwnedRefVector &) = delete;
    OwnedRefVector &operator=(const OwnedRefVector &) = delete;
};
static_assert(sizeof(OwnedRefVector) == 12);

// The filter that picks the neighbourhood templates still to be installed (0x14 bytes; game vtable 0xe99a5c): built with
// the installed product categories and the neighbourhoods made from the current one's file prefix. Its base decides.
class cTSTemplatesToInstallFilter : public cTSUninstalledNeighborhoodTemplatesFilter {
public:
    cTSTemplatesToInstallFilter(); // 0xc2ebbe
    ~cTSTemplatesToInstallFilter();
    cTSTemplatesToInstallFilter(const cTSTemplatesToInstallFilter &) = delete;
    cTSTemplatesToInstallFilter &operator=(const cTSTemplatesToInstallFilter &) = delete;

    void **mInstalledCapacity = nullptr; // +0x10: the end of the block mInstalledBegin points to
};
static_assert(sizeof(cTSTemplatesToInstallFilter) == 0x14);

// cTSGameStateController (0xb4 bytes; game vtables 0xe9996c at +0, 0xe99a04 at +4): which of its modes the game is in, and
// the way from one to the next. It answers the messages that ask to go somewhere, and those that say a step of the way is
// done (cTSGameStateControllerDoMessage.cpp). The steps are in cTSGameStateControllerHelpers.cpp and
// cTSGameStateControllerHelpers2.cpp, the making of a neighbourhood in cTSGameStateControllerNeighborhoods.cpp.
class cTSGameStateController : public cITSGameStateController, public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kCommunityLotType = 1;
    static constexpr uint32_t kHotelLotType = 5;

    // The mode ids (mModeId).
    static constexpr uint32_t kModeStartup = 0xcbea28f9;
    static constexpr uint32_t kModeNeighborhoodChooser = 0xebf16ba7;  // no neighbourhood is loaded
    static constexpr uint32_t kModeInstallingTemplate = 0xf1492586;   // a neighbourhood is being made from a template
    static constexpr uint32_t kModeEnteringChooser = 0x2c1805be;
    static constexpr uint32_t kModeEnteringNeighborhood = 0x0c18059a;
    static constexpr uint32_t kModeNeighborhood = 0xabea28c7;
    static constexpr uint32_t kModeNeighborhoodInLotTransition = 0x0cb20b77;
    static constexpr uint32_t kModeLeavingNeighborhood = 0xcc18134a;
    static constexpr uint32_t kModeLoadingLot = 0x2c1805b0;
    static constexpr uint32_t kModeLot = 0x0bea28c2;
    static constexpr uint32_t kModeLeavingLot = 0xcc181346;
    static constexpr uint32_t kModeAskingPlayer = 0x6d0a6f70;
    static constexpr uint32_t kModeShuttingDown = 0x0c18069d;
    static constexpr uint32_t kModeShutDown = 0x0bec20c2;

    // The request flags that the steps look at. The unnamed ones are passed on as they come.
    static constexpr uint32_t kFlagAskPlayer = 0x1;          // the player may still say no
    static constexpr uint32_t kFlagReloadNeighborhood = 0x2; // go to the neighbourhood that is already loaded
    static constexpr uint32_t kFlagSkipTemplates = 0x4;      // EnterNeighborhood's; for the chooser, its notification's word
    static constexpr uint32_t kFlagEvictFamily = 0x8;        // of a lot that is cleared: its family moves out
    static constexpr uint32_t kFlagTakeFamilyLots = 0x10;    // ... and loses the other lots it owns
    static constexpr uint32_t kFlagNoSavedName = 0x40;       // no name of a neighbourhood to start with was found
    static constexpr uint32_t kFlagKeepLotTransition = 0x100;
    static constexpr uint32_t kFlagOfferSave = 0x200;        // ask whether to save, rather than whether to leave
    static constexpr uint32_t kFlagSaveLot = 0x800;
    static constexpr uint32_t kFlagSaveNeighborhood = 0x1000;
    static constexpr uint32_t kFlagResetCounts = 0x40000;    // the two counts below start again at 1
    static constexpr uint32_t kFlagSaveMask = kFlagSaveLot | kFlagSaveNeighborhood;

    // The parts of a message that HasMessageParts looks for.
    static constexpr uint32_t kPartData1 = 0x1;
    static constexpr uint32_t kPartData2 = 0x2;
    static constexpr uint32_t kPartData3 = 0x4;
    static constexpr uint32_t kPartData4 = 0x8;
    static constexpr uint32_t kPartString = 0x10;
    static constexpr uint32_t kPartIGZUnknown = 0x20;
    static constexpr uint32_t kPartExtra = 0x40;

    // The steps of ImportNeighborhoodStep, in the order DoMessage asks for them.
    static constexpr int32_t kImportBegin = 0;
    static constexpr int32_t kImportFamilies = 1;
    static constexpr int32_t kImportCharacters = 2;
    static constexpr int32_t kImportLots = 3;
    static constexpr int32_t kImportFinish = 4;

    // The ids Init gives its two persist contexts (SetPersistContext).
    static constexpr uint32_t kBusinessPersistContextId = 0xd0590041;
    static constexpr uint32_t kNeighborhoodPersistContextId = 0x5058ffb2;

    // The categories of CollectSegments: what is done with the segments afterwards.
    static constexpr int32_t kSegmentsFlushed = 0;
    static constexpr int32_t kSegmentsBackedUp = 1;
    static constexpr int32_t kSegmentsCommitted = 2;

    using SegmentList = std::vector<cRZAutoRefCount<cIGZPersistDBSegment>,
                                    GZServiceAllocator<cRZAutoRefCount<cIGZPersistDBSegment>>>;

    cTSGameStateController(); // 0xc2e7c6
    cTSGameStateController(const cTSGameStateController &) = delete;
    cTSGameStateController &operator=(const cTSGameStateController &) = delete;

    bool QueryInterface(uint32_t riid, void **out) override; // 0xc398aa (+4 face: 0xc398dc)
    uint32_t AddRef() override;                              // folded 0x145260
    uint32_t Release() override;                             // 0xc399db (+4 face: 0xc399f3)

    bool Init() override; // 0xc39427
    bool Shutdown() override;
    uint32_t GetModeId() override { return mModeId; }
    cITSNeighborhoodInfo *GetNeighborhoodInfo() override { return mNeighborhoodInfo.Get(); }
    cITSNeighborhoodInfo *GetSeasonController() override { return mNeighborhoodInfo.Get(); }
    cITSNeighborhoodInfo *GetUnidentifiedNeighborhoodInfo() override { return mDestinationNeighborhoodInfo.Get(); }
    cITSLotInfo *CurrentLot() override { return mCurrentLot.Get(); }
    cITSLotInfo *GetCurrentLotInfo() override { return mCurrentLot.Get(); }
    uint32_t GetCurrentLotGroupId() override;
    int32_t GetCurrentLotNumber() override;
    cITSLotInfo *GetUnidentifiedLotInfo() override { return mDestinationLotInfo.Get(); }
    ifaces::cITSFamily *GetActiveFamily() override;
    int32_t GetUnidentified5c() override { return mRequestedApartment; }
    ifaces::cITSFamily *GetCurrentFamily() override;
    cITSNeighborhoodInfo *GetSecondaryNeighborhoodInfo() override { return mPreviousNeighborhoodInfo.Get(); }
    bool IsCommunityLot() override;
    bool IsCasLot() override;
    bool IsHiddenLot() override;
    bool IsHotelLot() override;
    bool ShouldDeferLoadStep() override { return mDeferLoadStep; }
    void SetDeferLoadStep(bool defer) override { mDeferLoadStep = defer; }
    bool HasPendingSaveTransition() override;
    bool CanResetNeighborhood() override;
    bool IsLotFlagsLocked() override { return mLotTransition.mActive; }
    int32_t GetTransitionFamilyLotId() override { return mLotTransition.mLotNumber; }
    void GetLotTransitionInfo(LotTransitionInfo *out) override;
    void SetLotTransitionInfo(const LotTransitionInfo *info) override;
    void ReadActiveFamilyName() override;
    // Keeps the item's linked object, then the item itself.
    void AddUnidentifiedItem(cRZAutoRefCount<cIGZUnknown> item) override;
    void SetNeighborhoodInfo(cITSNeighborhoodInfo *info) override;
    void SetPersistContext(uint32_t id, cITSPersistContext *context) override;
    cITSPersistContext *GetPersistContext(uint32_t id) override;
    void SendToUnidentifiedListener(uint32_t value) override;
    ~cTSGameStateController() noexcept override; // 0xc2ec71 (deleting 0xc2ee1d)

    bool DoMessage(void *message) override; // 0xc31a9e (+4 face)

    static cTSGameStateController *__cdecl Create(); // 0xc373d7: the COM factory, a new one, not counted

    // True when there is a current lot and it has a base lot info.
    bool HasBaseLot();
    // The current lot's type (cITSBaseLotInfo slot 8). HasBaseLot must hold.
    uint32_t CurrentLotType();

    // ---- The steps DoMessage runs (cTSGameStateControllerHelpers.cpp). The names are tentative. ----

    // 0xc37341: sends a message of `type` (nothing for type 0) with two data words. `this` is not used.
    void SendNotification(uint32_t type, uint32_t data1, bool data2);
    // 0xc3981f: posts the request that DoMessage answers with Quit. `this` is not used.
    void PostQuitRequest(uint32_t flags);
    // 0xc39b53: asks to quit, unless a save is pending, a dialog is open or a load step is deferred. Whether it asked.
    bool TryQuit();
    // 0xc397bc: shows a text of the game state's string table in a message box.
    static void __cdecl ShowBusyWarning();
    // 0xc3a7a2: posts the message the start-up controller waits for. `this` is not used.
    void PostStart(uint32_t flags, uint32_t notifyType, const cIGZString *neighborhoodName);
    // 0xc31969: the neighbourhood to start with: `name`, else the last one loaded, else the configured one.
    // kFlagNoSavedName in `flags` (may be null) says whether there is none. `this` is not used.
    void ChooseStartingNeighborhood(const cIGZString *name, cRZString *out, uint32_t *flags);

    // 0xc3a3c4: back to the mode the last request was made in.
    void RestoreMode();
    // 0xc3615d
    void ClearLotTransition();
    // 0xc2f1e8: with kFlagAskPlayer, asks the player whether to leave. *outFlags is `flags` with the save flags as the
    // player chose. Whether to go on.
    bool AskBeforeLeaving(uint32_t flags, uint32_t *outFlags);

    // 0xc3be33: starts to leave the game from where it is, asking the player first.
    void Quit(uint32_t flags);
    // 0xc3c09f: starts to leave for the neighbourhood chooser.
    void GoToNeighborhoodChooser(uint32_t flags);
    // 0xc3ba30: starts to go to a neighbourhood: `info`, or, from the start-up screen, the one called `name`.
    void GoToNeighborhood(uint32_t flags, cITSNeighborhoodInfo *info, const cIGZString *name);
    // 0xc3a866: saves what is global, takes the whole game apart and tells the framework to quit.
    void ShutDownGame();

    // 0xc2ee7a: starts to make a neighbourhood from the next template waiting. False when there is none.
    bool StartNextTemplate();
    // 0xc3671c: the loaded neighbourhood becomes the one on screen. `fromLot`: during a lot transition.
    void EnterNeighborhood(bool fromLot, bool notify, bool skipTemplates);
    // 0xc37230
    void LeaveNeighborhood();
    // 0xc3a44a: posts the request to save the neighbourhood; `completion` is posted when that is done.
    void PostSaveNeighborhood(uint32_t flags, cIGZMessage2Standard *completion, uint32_t notifyType);
    // 0xc2f421: after the save: the packages are written, and the next neighbourhood is asked for if it has the same files.
    void FinishNeighborhoodSave(uint32_t flags, bool succeeded, bool keepLoaded, cIGZMessage2Standard *reply);
    // 0xc3c26c: drops the neighbourhood. Bit 0 of `parts`: terrain, occupants and attributes; bit 1: objects and people.
    void UnloadNeighborhood(uint32_t parts);
    // 0xc3c6d6: drops the apartments no family lives in. `this` is not used.
    void RemoveUnownedApartments();

    // 0xc36489: LoadLot for the lot of this name; "CAS!" and "YACAS!" name the Create-a-Sim lots.
    bool LoadLotByName(uint32_t flags, bool notify, const cIGZString *name, uint32_t data2, uint32_t data3,
                       cIGZMessage2Standard *reply);
    // 0xc36173: makes `lot` the current one and posts the request to load it. `reply` is posted when that is done.
    bool LoadLot(uint32_t flags, bool notify, cITSLotInfo *lot, uint32_t data2, uint32_t data3,
                 cIGZMessage2Standard *reply);
    // 0xc365da: goes on after the player was asked whether to save the lot.
    void AnswerSaveChoice(uint32_t flags, bool proceed, bool save, cIGZMessage2Standard *reply);
    // 0xc36ccd: posts the requests to save and leave the current lot. `completion` is posted when that is done.
    void LeaveLot(uint32_t flags, uint32_t notifyType, cIGZMessage2Standard *completion);
    // 0xc3705e: after the lot was left: writes its package and goes back to the default lot, or to the old mode.
    void FinishLeavingLot(uint32_t flags, bool succeeded, cIGZMessage2Standard *reply);

    // 0xc369e8: moves the family out of a lot that is not the one being played. `unused` is not read.
    bool EvictFamily(uint32_t unused, cITSLotInfo *lot);
    // 0xc36b98: the family gets the lot's value and has no home any more. False when one is missing or no family lives
    // there.
    bool MoveFamilyOut(cITSFamilyManager *families, cITSNeighborhood *neighborhood, cITSLotInfo *lot);
    // 0xc374b1: the money kept in the lot's inventory for the family of an apartment. `this` is not used.
    int32_t GetApartmentDeposit(int32_t lotNumber);
    // 0xc3a53f: puts the lot into the lot catalogue and closes its package. `this` is not used.
    bool AddLotToCatalog(cITSLotInfo *lot);
    // 0xc39b9d: in the tutorial neighbourhood, puts the game's own copy of the lot's package back.
    void RestoreTutorialLot(cITSLotInfo *lot);

    // 0xc37412: deletes every simulation object. When the object table can't be had, a package is closed instead.
    void DeleteAllObjects();
    // 0xc2e5d0: the globals' object table. The result is never looked at.
    static uint32_t __cdecl FindObjectTable(ifaces::GscObjectTable **out);

    // 0xc48ea0: collects the packages of the user's folder that hold the neighbourhood, the lot (may be null) and their
    // people.
    static void __cdecl CollectSegments(cITSPersistSystem *persist, SegmentList *segments, int32_t category,
                                        cITSLotInfo *lot, cITSNeighborhoodInfo *info);
    static void __cdecl CommitSegmentsWithBackup(cITSLotInfo *lot, cITSNeighborhoodInfo *info); // 0xc49151
    static void __cdecl CommitSegments(cITSLotInfo *lot, cITSNeighborhoodInfo *info);           // 0xc491e4
    static void __cdecl FlushSegments(cITSLotInfo *lot, cITSNeighborhoodInfo *info);            // 0xc49278

    // ---- More of them (cTSGameStateControllerHelpers2.cpp). The names are tentative. ----

    // 0xc3c627: whether the message has every one of `parts` (kPart...); the other bits don't matter.
    static bool __cdecl HasMessageParts(cIGZMessage2Standard *message, uint32_t parts);
    // 0xc369b7: the neighbourhood chooser comes on screen.
    // `skippedTemplates` goes out as the notification's data 1 (0xc37341): kFlagSkipTemplates of the request that led here
    // (0xc31a9e); src/ui/cTSWinProcMain.size.cpp listens for gsc::kNotifyEnteringChooser (0xcbf18176) and passes
    // data1 == 1 to ShowNeighborhoodChooser.
    void EnterNeighborhoodChooser(bool skippedTemplates);
    // 0xc3adc3: starts to go to a lot: "neighbourhood;lot", the name of a lot of `info` (null: the loaded neighbourhood),
    // or "*" and a lot's number. `apartment`, when positive, is the apartment to go to in an apartment house.
    void GoToLot(uint32_t flags, const cIGZString *name, int32_t apartment, cITSNeighborhoodInfo *info);

    // 0xc398e4: pays the value of a community lot, or of a residential one in a vacation neighbourhood, to the family of
    // the Sim who owns it. False when something is missing or for another lot. `this` is not used.
    bool RefundLotOwner(cITSFamilyManager *families, cITSNeighborManager *neighbors, cITSNeighborhood *neighborhood,
                        cITSLotInfo *lot);
    // 0xc399fb: takes the lot from its owner when that is one of the family, who gets its value with `refund`.
    static void __cdecl TakeLotFromFamily(cITSFamily *family, cITSLotInfo *lot, cITSNeighborManager *neighbors,
                                          cITSNeighborhoodGroupData *lots, bool refund);
    // 0xc39ae9: the same for every lot there is.
    static void __cdecl TakeLotsFromFamily(cITSFamily *family, cITSNeighborManager *neighbors,
                                           cITSNeighborhoodGroupData *lots, bool refund);

    // 0xc375ae: one step (kImport...) of adding the contents of the neighbourhood `source` to `target`. `withLots`: its
    // lots and playable families too. True when that was the last step.
    bool ImportNeighborhoodStep(cITSNeighborhoodInfo *source, cITSNeighborhoodInfo *target, bool withLots, int32_t step);

    // ---- Neighbourhoods as files (cTSGameStateControllerNeighborhoods.cpp). The names are tentative. ----

    // 0xc3026a: makes the neighbourhood that is specified: its folders, its info, its managers. Then it is added to the
    // one before (messages 0xc5 and 0xeeb870e1). False when it could not be made.
    bool CreateNeighborhood(gsc::cITSNewNeighborhoodSpecification *specification);
    // 0xc2f601: a new main neighbourhood gets the people of the game's own one that every main neighbourhood has.
    void ImportSharedNeighborhood();
    // 0xc39dc0: puts the game's own copy of the tutorial neighbourhood back.
    void RestoreTutorialNeighborhood();
    // 0xc39b1a: drops the lot from the loaded neighbourhood. False when there is none.
    bool RemoveLot(cITSLotInfo *lot);

    uint32_t mRefCount = 0;                                             // +0x08
    MessageIdSet mMessageIds;                                           // +0x0c (node allocator: CRT new)
    uint32_t mModeId = kModeStartup;                                    // +0x14
    cRZAutoRefCount<cITSLotInfo> mCurrentLot;                           // +0x18
    // The lot the game is on its way to: GoToLot (0xc3adc3) sets it before the save and the load that take the game there; the
    // default one otherwise. Slot 13 returns it; the lot intro (cTSWinProcLotIntro) shows its name and family.
    cRZAutoRefCount<cITSLotInfo> mDestinationLotInfo;                   // +0x1c
    cRZAutoRefCount<cITSNeighborhoodInfo> mNeighborhoodInfo;            // +0x20
    cRZAutoRefCount<cITSNeighborhoodInfo> mPreviousNeighborhoodInfo;    // +0x24
    // The neighbourhood the game is on its way to, likewise; once there it equals the current one (0xc3a63a). Slot 8 returns
    // it, again for the lot intro.
    cRZAutoRefCount<cITSNeighborhoodInfo> mDestinationNeighborhoodInfo; // +0x28
    // The lot loaded now is made into a lot template (message 0x0c61e46c).
    // DEVIATION(init): <0xc2e7c6> the constructor leaves it unset.
    bool mMakingLotTemplate = false;                                       // +0x2c
    cRZAutoRefCount<cTSStartupController> mStartupController;           // +0x30
    cRZAutoRefCount<cTSLoadLotController> mLoadLotController;           // +0x34
    cRZAutoRefCount<cTSSaveLotController> mSaveLotController;           // +0x38
    cRZAutoRefCount<cTSSaveNeighborhoodController> mSaveNeighborhoodController; // +0x3c
    cRZAutoRefCount<cTSLoadNeighborhoodController> mLoadNeighborhoodController; // +0x40
    cRZAutoRefCount<nGZEvent::cIGZEventReflector> mEventReflector;             // +0x44
    // StartNextTemplate's last answer: a neighbourhood is being made from one of the templates that wait.
    bool mInstallingTemplates = false;                                       // +0x48
    // The lot that was current before the last one was loaded or left; it is current again when that fails.
    cRZAutoRefCount<cITSLotInfo> mLotBefore;                       // +0x4c
    // The mode the last request was made in (RestoreMode).
    // DEVIATION(init): <0xc2e7c6> the constructor leaves it unset.
    uint32_t mRequestMode = 0;                                       // +0x50
    cRZAutoRefCount<cITSNeighborhoodInfo> mDefaultNeighborhoodInfo;     // +0x54
    cRZAutoRefCount<cITSLotInfo> mDefaultLotInfo;                       // +0x58
    // The apartment GoToLot was asked for (not positive: none). Slot 15 returns it; DoMessage stores -1 in it.
    // DEVIATION(init): <0xc2e7c6> the constructor leaves it unset.
    int32_t mRequestedApartment = 0;                                        // +0x5c
    // The mode of the neighbourhood panel (cITSWinProcNeighborhoodUCP::GetMode) when the neighbourhood was left (0xc3a44a);
    // EnterNeighborhood (0xc3671c) sends it as data 2 of message 0xba, and the panel opens in that mode again.
    uint32_t mNeighborhoodPanelMode = 0;                                       // +0x60
    LotTransitionInfo mLotTransition{};                                 // +0x64
    bool mDeferLoadStep = false;                                        // +0x78
    // Quit sets it once the game is being left; FinishNeighborhoodSave then loads no other neighbourhood.
    bool mLeavingGame = false;                                       // +0x79
    // FinishLeavingLot is to end the lot transition (GoToNeighborhood, message 0x8d338b1c).
    bool mEndLotTransition = false;                                       // +0x7a
    // Slot 24 answers whether it is positive; DoMessage adds or takes one and resets it to 1.
    int32_t mPendingSaveTransitionCount = 1;                            // +0x7c
    // Slot 25 allows a neighbourhood reset only while it is positive; DoMessage adds or takes one and resets it to 1.
    int32_t mResetNeighborhoodAllowCount = 1;                           // +0x80
    // The import under way: which ids of the source became which of the target.
    cRZAutoRefCount<cITSNeighborhoodDataImportExportContext> mImportContext; // +0x84
    // The packages the import under way wrote or read (cIGZPersistDBSegment), committed by its last step.
    OwnedRefVector mImportPackages;                                     // +0x88 (allocator service)
    // The GUIDs of the source's characters and those they got here, for the lots of the import under way.
    std::map<int32_t, uint32_t> mNewCharacterGuids;                        // +0x94 (node allocator: CRT new)
    OwnedRefVector mLinkedObjects;                                      // +0x9c (allocator service)
    OwnedRefVector mItems;                                              // +0xa8 (allocator service)

private:
    struct NeighborhoodImport; // what the steps of an import work with
    struct ImportedLots;       // what the step for the lots gathers

    // GoToLot's parts: the lot to go to and the family that comes along, then the messages.
    void ChooseLot(cRZString *lotName, cITSNeighborhoodInfo *info);
    void PrepareTransition(cITSLotInfo *lot, cITSNeighborhoodInfo *info, cITSNeighborhoodGroupData *groupData,
                           cITSFamilyManager *families, cITSNeighborManager *neighbors);
    void BeginTransitionFrom(cITSFamily *family, cITSNeighborhoodGroupData *groupData);
    bool LeaveForLot(uint32_t flags, cRZString *lotName, cITSNeighborhoodInfo *info);
    bool LeaveLotForLot(uint32_t flags, const cRZString &lotName, cITSNeighborhoodInfo *info);

    void BeginImport(NeighborhoodImport &job);
    void ImportFamilies(NeighborhoodImport &job);
    void ImportCharacters(NeighborhoodImport &job);
    void ImportCharacterPackage(NeighborhoodImport &job, cITSNeighborManager *people, uint32_t group,
                                uint32_t newGuid);
    void ImportCharacter(NeighborhoodImport &job, cITSNeighborManager *people, uint32_t group, uint32_t guid,
                         uint32_t newGuid);
    void SaveCharacter(NeighborhoodImport &job, cITSObjectSelector *character);
    void ImportSharedCharacters(NeighborhoodImport &job, cITSNeighborManager *people);
    void ImportLots(NeighborhoodImport &job);
    void ImportLot(NeighborhoodImport &job, ImportedLots &imported, cITSLotInfo *lot);
    void FinishImport(NeighborhoodImport &job);

    // ---- DoMessage's answers, by what they are about. Each is false when a part of the message is missing. ----

    // With kFlagResetCounts, the two counts start again. Whether a request may go on (a save that is pending stops it).
    bool AcceptRequest(uint32_t flags);
    void EnterNeighborhoodByFlags(uint32_t flags);
    void ReturnToNeighborhoodFromLot(); // the lot could not be loaded
    static void PostLotSaved(cIGZMessage2Standard *completion);

    // Requests.
    bool OnQuitRequest(cIGZMessage2Standard *message);
    bool OnQuitCommand(cIGZMessage2Standard *message);
    bool OnGoToChooser(cIGZMessage2Standard *message);
    bool OnGoToNeighborhood(cIGZMessage2Standard *message);
    bool OnRequestLot(cIGZMessage2Standard *message);
    bool OnPutLotIntoCatalog(cIGZMessage2Standard *message);
    bool OnClearLot(cIGZMessage2Standard *message);
    bool OnLotCleared(cIGZMessage2Standard *message);
    bool OnLotClearedAndSaved(cIGZMessage2Standard *message);
    bool OnRestoreTutorial();
    void OnUserInterfaceReady(cIGZMessage2Standard *message);
    void RunCinematicTree(const char *treeName);

    // One lot after the other is played. UNKNOWN: who asks for it; nothing in src sends message 0xcca60b55 and only 0xc356e6
    // answers it.
    void OnPlayFirstLot();
    bool OnPlayLot(cIGZMessage2Standard *message);
    bool OnPlayedLotLoaded(cIGZMessage2Standard *message);
    bool OnPlayNextLot(cIGZMessage2Standard *message);

    // The start-up controller is done.
    bool OnStartedForNeighborhood(cIGZMessage2Standard *message);
    bool OnStartedForLot(cIGZMessage2Standard *message);
    bool OnStartedForChooser(cIGZMessage2Standard *message);

    // A lot was loaded.
    bool OnLotLoaded(cIGZMessage2Standard *message);
    bool OnLotShown(cIGZMessage2Standard *message);
    bool OnLotShownOrReload(cIGZMessage2Standard *message);
    bool OnLotShownOrNotify(cIGZMessage2Standard *message);
    void OnLotEntered();
    bool OnLotTransitionBegins(); // false when no lot is being played
    void OnLotTransitionEnds();

    // The current lot was saved or left.
    bool OnSaveLotDone(cIGZMessage2Standard *message);
    bool OnLotLeft(cIGZMessage2Standard *message);
    bool OnLotLeftForChooser(cIGZMessage2Standard *message);
    bool OnLotLeftForNeighborhood(cIGZMessage2Standard *message);
    bool OnLotLeftForOtherNeighborhood(cIGZMessage2Standard *message);
    bool OnLotLeftForLot(cIGZMessage2Standard *message);
    bool OnLotLeftForSameLot(cIGZMessage2Standard *message);
    bool OnLotLeftForLotElsewhere(cIGZMessage2Standard *message);
    void OnLotLeftForTemplate(cIGZMessage2Standard *message);

    // The neighbourhood was saved, or need not be.
    bool OnNeighborhoodSaveDone(cIGZMessage2Standard *message);
    bool OnReadyToQuit(cIGZMessage2Standard *message, bool leaveNeighborhood);
    bool OnSavedForChooser(cIGZMessage2Standard *message);
    bool OnSavedForChooserFromLot(cIGZMessage2Standard *message);
    bool OnSavedForNeighborhood(cIGZMessage2Standard *message);
    bool OnSavedForLot(cIGZMessage2Standard *message);

    // A neighbourhood was loaded.
    bool OnLoadNeighborhoodForLot(cIGZMessage2Standard *message);
    bool OnNeighborhoodUnloadedForLot(cIGZMessage2Standard *message);
    bool OnNeighborhoodLoadedForLot(cIGZMessage2Standard *message);
    bool OnNeighborhoodReloadedForLot(cIGZMessage2Standard *message);
    bool OnNeighborhoodLoaded(cIGZMessage2Standard *message);
    bool OnPreviousNeighborhoodLoaded(cIGZMessage2Standard *message);
    bool OnNeighborhoodLoadedOrChooser(cIGZMessage2Standard *message);
    bool OnLoadFirstNeighborhood(cIGZMessage2Standard *message);
    bool OnFirstNeighborhoodLoaded(cIGZMessage2Standard *message);

    // A neighbourhood is made or goes away.
    bool OnNewNeighborhood(cIGZMessage2Standard *message);
    bool OnMakeNeighborhood(cIGZMessage2Standard *message);
    bool OnImportStep(cIGZMessage2Standard *message);
    bool OnNeighborhoodMade(cIGZMessage2Standard *message);
    bool OnNewNeighborhoodSaved(cIGZMessage2Standard *message);
    void OnInstallNextTemplate();
    void OnRemovingNeighborhood(cIGZMessage2Standard *message);
    void SettleLots(cITSNeighborhood *neighborhood, cITSNeighborhoodInfo *info, cITSNeighborhoodInfo *mainInfo);
};

static_assert(sizeof(cTSGameStateController) == 0xb4);
// The cITSGameStateController face is at +0, the cIGZMessageTarget2 one at +4.
static_assert(offsetof(cTSGameStateController, mRefCount) == 0x08);
static_assert(offsetof(cTSGameStateController, mMessageIds) == 0x0c);
static_assert(offsetof(cTSGameStateController, mModeId) == 0x14);
static_assert(offsetof(cTSGameStateController, mStartupController) == 0x30);
static_assert(offsetof(cTSGameStateController, mEventReflector) == 0x44);
static_assert(offsetof(cTSGameStateController, mDefaultNeighborhoodInfo) == 0x54);
static_assert(offsetof(cTSGameStateController, mLotTransition) == 0x64);
static_assert(offsetof(cTSGameStateController, mDeferLoadStep) == 0x78);
static_assert(offsetof(cTSGameStateController, mImportContext) == 0x84);
static_assert(offsetof(cTSGameStateController, mNewCharacterGuids) == 0x94);
static_assert(offsetof(cTSGameStateController, mItems) == 0xa8);

// The original's entry points, but for the vtables' slots: every object has our vtables.
class cTSGameStateControllerAdapters {
public:
    static cTSGameStateController *__fastcall Construct(void *memory, void *);

    // cTSGameStateControllerDoMessage.cpp
    static bool __fastcall DoMessage(cIGZMessageTarget2 *face, void *, void *message);

    // cTSGameStateControllerNeighborhoods.cpp
    static bool __fastcall CreateNeighborhood(cTSGameStateController *self, void *,
                                              gsc::cITSNewNeighborhoodSpecification *specification);
    static void __fastcall ImportSharedNeighborhood(cTSGameStateController *self, void *); // eax-ignored: 0xc35dc1 drops it
    static void __fastcall RestoreTutorialNeighborhood(cTSGameStateController *self, void *);
    static bool __fastcall RemoveLot(cTSGameStateController *self, void *, cITSLotInfo *lot);

    // cTSGameStateControllerHelpers.cpp
    static cTSTemplatesToInstallFilter *__fastcall ConstructFilter(void *memory, void *);
    static void __fastcall SendNotification(cTSGameStateController *self, void *, uint32_t type, uint32_t data1,
                                            bool data2);
    static void __fastcall PostQuitRequest(cTSGameStateController *self, void *, uint32_t flags);
    static bool __fastcall TryQuit(cTSGameStateController *self, void *);
    static void __fastcall PostStart(cTSGameStateController *self, void *, uint32_t flags, uint32_t notifyType,
                                     const cIGZString *neighborhoodName);
    static void __fastcall ChooseStartingNeighborhood(cTSGameStateController *self, void *, const cIGZString *name,
                                                      cRZString *out, uint32_t *flags);
    static void __fastcall RestoreMode(cTSGameStateController *self, void *);
    static void __fastcall ClearLotTransition(cTSGameStateController *self, void *);
    static bool __fastcall AskBeforeLeaving(cTSGameStateController *self, void *, uint32_t flags, uint32_t *outFlags);
    static void __fastcall Quit(cTSGameStateController *self, void *, uint32_t flags);
    static void __fastcall GoToNeighborhoodChooser(cTSGameStateController *self, void *, uint32_t flags);
    static void __fastcall GoToNeighborhood(cTSGameStateController *self, void *, uint32_t flags,
                                            cITSNeighborhoodInfo *info, const cIGZString *name);
    static void __fastcall ShutDownGame(cTSGameStateController *self, void *);
    static bool __fastcall StartNextTemplate(cTSGameStateController *self, void *);
    static void __fastcall EnterNeighborhood(cTSGameStateController *self, void *, bool fromLot, bool notify,
                                             bool skipTemplates);
    static void __fastcall LeaveNeighborhood(cTSGameStateController *self, void *);
    static void __fastcall PostSaveNeighborhood(cTSGameStateController *self, void *, uint32_t flags,
                                                cIGZMessage2Standard *completion, uint32_t notifyType);
    static void __fastcall FinishNeighborhoodSave(cTSGameStateController *self, void *, uint32_t flags, bool succeeded,
                                                  bool keepLoaded, cIGZMessage2Standard *reply);
    static void __fastcall UnloadNeighborhood(cTSGameStateController *self, void *, uint32_t parts);
    static void __fastcall RemoveUnownedApartments(cTSGameStateController *self, void *);
    static bool __fastcall LoadLotByName(cTSGameStateController *self, void *, uint32_t flags, bool notify,
                                         const cIGZString *name, uint32_t data2, uint32_t data3,
                                         cIGZMessage2Standard *reply);
    static bool __fastcall LoadLot(cTSGameStateController *self, void *, uint32_t flags, bool notify, cITSLotInfo *lot,
                                   uint32_t data2, uint32_t data3, cIGZMessage2Standard *reply);
    static void __fastcall AnswerSaveChoice(cTSGameStateController *self, void *, uint32_t flags, bool proceed,
                                            bool save, cIGZMessage2Standard *reply);
    static void __fastcall LeaveLot(cTSGameStateController *self, void *, uint32_t flags, uint32_t notifyType,
                                    cIGZMessage2Standard *completion);
    static void __fastcall FinishLeavingLot(cTSGameStateController *self, void *, uint32_t flags, bool succeeded,
                                            cIGZMessage2Standard *reply);
    static bool __fastcall EvictFamily(cTSGameStateController *self, void *, uint32_t unused, cITSLotInfo *lot);
    static bool __fastcall MoveFamilyOut(cTSGameStateController *self, void *, cITSFamilyManager *families,
                                         cITSNeighborhood *neighborhood, cITSLotInfo *lot);
    static int32_t __fastcall GetApartmentDeposit(cTSGameStateController *self, void *, int32_t lotNumber);
    static bool __fastcall AddLotToCatalog(cTSGameStateController *self, void *, cITSLotInfo *lot);
    static void __fastcall RestoreTutorialLot(cTSGameStateController *self, void *, cITSLotInfo *lot);
    static void __fastcall DeleteAllObjects(cTSGameStateController *self, void *);

    // cTSGameStateControllerHelpers2.cpp
    static void __fastcall EnterNeighborhoodChooser(cTSGameStateController *self, void *, bool notifyFlag);
    static void __fastcall GoToLot(cTSGameStateController *self, void *, uint32_t flags, const cIGZString *name,
                                   int32_t apartment, cITSNeighborhoodInfo *info);
    static bool __fastcall RefundLotOwner(cTSGameStateController *self, void *, cITSFamilyManager *families,
                                          cITSNeighborManager *neighbors, cITSNeighborhood *neighborhood,
                                          cITSLotInfo *lot);
    static bool __fastcall ImportNeighborhoodStep(cTSGameStateController *self, void *, cITSNeighborhoodInfo *source,
                                                  cITSNeighborhoodInfo *target, bool withLots, int32_t step);

    // The out-of-line copies of small helpers that the steps have inline.
    // 0xc2ee3f: adds a pair to a GUID translation.
    static void __fastcall AddGuidPair(GUIDTranslation *translation, void *, uint32_t from, uint32_t to);
    // cRZAutoRefCount: the constructor from a pointer (0x1d8960) and AsPPVoid (0x57cf70 and 0xc2ee65).
    static cRZAutoRefCount<cIGZUnknown> *__fastcall ConstructRef(void *memory, void *, cIGZUnknown *object);
    static void **__fastcall RefAsPPVoid(cRZAutoRefCount<cIGZUnknown> *self, void *);
};
