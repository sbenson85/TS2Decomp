#pragma once
// What the files of cTSGameStateController share: the messages it answers and posts, the services it asks, and views of the
// interfaces whose headers declare texts as words. Internal to the class. The names of the messages are tentative.
#include "game/vtable.h" // As: views what the globals give as the hand-written interfaces
#include "gz/PadSlots.h"
#include "gz/cGZAny.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cIGZPropertySet.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "rz/cTSIniFile.h" // cRZStringTokenizer
#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSPersistSystem.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIServiceManager.h" // AcquireSettingsService

#include <cstdint>

class cITSNeighborhoodInfo;

namespace gsc {

// ---- Requests, from the user interface and the scripts ----
inline constexpr uint32_t kMsgQuitRequest = 0x4beb45bb;
inline constexpr uint32_t kMsgQuitWithoutFlags = 0x8eb07eb9;
inline constexpr uint32_t kMsgQuitCommand = 0xed6c1159;           // quits only for data 1 = kQuitCommandId
inline constexpr uint32_t kMsgGoToChooser = 0xebf16aac;
inline constexpr uint32_t kMsgGoToNeighborhood = 0xcbea26d7;
inline constexpr uint32_t kMsgRequestLot = 0x2bea2063;            // GoToLot
inline constexpr uint32_t kMsgRequestLotFromScript = 0x2f90ce2e;  // the same, after 0xcbccdece
inline constexpr uint32_t kMsgLotRequestedByScript = 0xcbccdece; // data 1: 1, a setting for the sound manager (0x2221e8 reads it)
inline constexpr uint32_t kMsgPlayFirstLot = 0xcca60b55;
inline constexpr uint32_t kMsgPlayLot = 0x4ca60fd7;               // one lot of the walk through all of them
inline constexpr uint32_t kMsgPlayedLotLoaded = 0x4d03c425;
inline constexpr uint32_t kMsgPlayNextLot = 0x4d0444af;
inline constexpr uint32_t kMsgPutLotIntoCatalog = 0xec1aac03;     // by name
inline constexpr uint32_t kMsgClearLot = 0x4cce5a9a;              // the family and the owner lose it
inline constexpr uint32_t kMsgLotCleared = 0xad054f0e;
inline constexpr uint32_t kMsgLotClearedAndSaved = 0xad5181c1;
inline constexpr uint32_t kMsgLotRequestDone = 0x6cce5438;        // the answer to the user interface
inline constexpr uint32_t kMsgCountPendingSave = 0xcd91ece9;
inline constexpr uint32_t kMsgCountResetAllowed = 0xed9217de;
inline constexpr uint32_t kMsgMakingLotTemplate = 0x0c61e46c;     // void 2: a bool (cIGZAny)
inline constexpr uint32_t kMsgLotTransitionBegins = 0x6d338af6;
inline constexpr uint32_t kMsgLotTransitionEnds = 0x8d338b1c;
inline constexpr uint32_t kMsgLotEntered = 0xad750caa;
inline constexpr uint32_t kMsgUserInterfaceReady = 0xcca3d89f;
inline constexpr uint32_t kMsgPrepareMoveInCinematic = 0x4c8e7905;
inline constexpr uint32_t kMsgMoveInCinematic = 0x2ef0d374;
inline constexpr uint32_t kMsgRestoreTutorial = 0xace5bfbe;
inline constexpr uint32_t kMsgRemovingNeighborhood = 0xc6;        // data 1: its number

// ---- Answers: data 1 the request's flags, data 2 = 1 when it succeeded ----
inline constexpr uint32_t kMsgStart = 0x0cb097e6;                 // to the start-up controller
inline constexpr uint32_t kMsgStartedForNeighborhood = 0x6cb0b925;
inline constexpr uint32_t kMsgStartedForLot = 0x8cb0bd47;
inline constexpr uint32_t kMsgStartedForChooser = 0x2cb0b7ed;
inline constexpr uint32_t kMsgLoadLot = 0x8ca4ee32;
inline constexpr uint32_t kMsgLotLoaded = 0xad0bad87;
inline constexpr uint32_t kMsgLotShown = 0x0ca62789;              // else back to the neighbourhood
inline constexpr uint32_t kMsgLotShownOrReload = 0x0ca62e86;      // else the lot that was left is loaded again
inline constexpr uint32_t kMsgLotShownOrNotify = 0xadadd4e2;
inline constexpr uint32_t kMsgSaveLot = 0xacfd5984;
inline constexpr uint32_t kMsgSaveLotDone = 0x2d0d20ad;
inline constexpr uint32_t kMsgLotLeft = 0x8d03c06d;
inline constexpr uint32_t kMsgLotLeftToQuit = 0x6d03d837;
inline constexpr uint32_t kMsgLotLeftForChooser = 0xcd03d191;
inline constexpr uint32_t kMsgLotLeftForNeighborhood = 0x0d03d4d5;      // the lot's own
inline constexpr uint32_t kMsgLotLeftForOtherNeighborhood = 0x0d03d4da;
inline constexpr uint32_t kMsgLotLeftForLot = 0x0d03d6e0;
inline constexpr uint32_t kMsgLotLeftForSameLot = 0x4da3d8d9;           // the neighbourhood is loaded again first
inline constexpr uint32_t kMsgLotLeftForLotElsewhere = 0x2f31d85a;
inline constexpr uint32_t kMsgLotLeftForTemplate = 0xf442da0f;
inline constexpr uint32_t kMsgSaveNeighborhood = 0x8d0d021c;
inline constexpr uint32_t kMsgNeighborhoodSaveDone = 0xed51d9b3;
inline constexpr uint32_t kMsgSavedToQuit = 0x8d51c35b;
inline constexpr uint32_t kMsgSavedForChooser = 0x0d51af08;
inline constexpr uint32_t kMsgSavedForChooserFromLot = 0x6d517f83;
inline constexpr uint32_t kMsgSavedForNeighborhood = 0xed51b0e4;
inline constexpr uint32_t kMsgSavedForLot = 0x0d51ecc5;
inline constexpr uint32_t kMsgLoadNeighborhood = 0x8d0d022a;
inline constexpr uint32_t kMsgLoadNeighborhoodForLot = 0x4cdeb4e5;
inline constexpr uint32_t kMsgNeighborhoodUnloadedForLot = 0x8d0d69ca;
inline constexpr uint32_t kMsgNeighborhoodLoadedForLot = 0x4d0d7373;
inline constexpr uint32_t kMsgNeighborhoodReloadedForLot = 0x8d0441f9;
inline constexpr uint32_t kMsgNeighborhoodLoaded = 0x0d0d7136;          // else the one before is loaded again
inline constexpr uint32_t kMsgPreviousNeighborhoodLoaded = 0x6d0d7287;
inline constexpr uint32_t kMsgNeighborhoodLoadedOrChooser = 0x8da27b63;
inline constexpr uint32_t kMsgLoadFirstNeighborhood = 0xed0d4f32;
inline constexpr uint32_t kMsgFirstNeighborhoodLoaded = 0xed0d4f39;     // else the first there is is tried, then the end

// ---- Making a neighbourhood ----
inline constexpr uint32_t kMsgNewNeighborhood = 0x6c968570;             // a cITSNewNeighborhoodSpecification
inline constexpr uint32_t kMsgMakeNeighborhood = 0xadc99ddf;            // the same, once everything is saved
inline constexpr uint32_t kMsgNeighborhoodAdded = 0xc5;
inline constexpr uint32_t kMsgImportStep = 0xeeb870e1;
inline constexpr uint32_t kMsgPostLater = 0x6da2a629;                   // the message to post again
inline constexpr uint32_t kMsgNeighborhoodMade = 0x4eb8713a;
inline constexpr uint32_t kMsgNewNeighborhoodSaved = 0x6dc9a87c;
inline constexpr uint32_t kMsgInstallNextTemplate = 0xf442d603;
inline constexpr uint32_t kMsgTemplatesInstalled = 0xf442da0a;

inline constexpr uint32_t kMsgUnidentifiedAfterTemplates = 0xbe;        // UNKNOWN: who listens; sent by 0xc31a9e and
                                                                         // 0xc3adc3 before the current lot is loaded again

// The console command that quits the game; Init asks for it.
inline constexpr uint32_t kQuitCommandId = 0xed016522;

// SendNotification's types: what is being left for what.
inline constexpr uint32_t kNotifyQuitting = 0x4c45e476;
inline constexpr uint32_t kNotifyToChooser = 0x8dafc5f2;
inline constexpr uint32_t kNotifyEnteringChooser = 0xcbf18176;
inline constexpr uint32_t kNotifyToNeighborhood = 0x0ce5f8d7;
inline constexpr uint32_t kNotifyMakingNeighborhood = 0x4f5e7fde;
inline constexpr uint32_t kNotifyNeighborhoodEntered = 0xc96153b4;
inline constexpr uint32_t kNotifyNeighborhoodInTransition = 0x4cb33ca7;
inline constexpr uint32_t kNotifyLotEntered = 0x296153bb;
inline constexpr uint32_t kNotifyCasEntered = 0x8c45e2b4;
inline constexpr uint32_t kNotifyToLot = 0x6ca3d06f;
inline constexpr uint32_t kNotifyToCas = 0x8cb55714;

// ---- Classes and interfaces ----
inline constexpr uint32_t kLotInfoClass = 0x0bf999e7; // also its resource type
inline constexpr uint32_t kLotInfoIid = 0x6bf97e03;
inline constexpr uint32_t kNeighborhoodInfoClass = 0xac8a7a2e; // also its resource type
inline constexpr uint32_t kNeighborhoodInfoIid = 0xac8a7a29;
inline constexpr uint32_t kNeighborhoodClass = 0x4e474248; // 'NGBH', also its resource type
inline constexpr uint32_t kNeighborhoodIid = 0x7aa51c46;
inline constexpr uint32_t kFamilyManagerClass = 0x2c1e46ae;
inline constexpr uint32_t kFamilyManagerIid = 0x0c1e4682;
inline constexpr uint32_t kNeighborManagerClass = 0xcc2a6a34; // also its resource type
inline constexpr uint32_t kNeighborManagerIid = 0xcc2a6a30;
inline constexpr uint32_t kNewNeighborhoodClass = 0xcd9e27e2;
inline constexpr uint32_t kNewNeighborhoodIid = 0x8d9e27b3;
inline constexpr uint32_t kPersistDBSegmentIid = 0x656b8f0c;
inline constexpr uint32_t kStringIid = 0x089b7dc8;

// GetAppOptionText's ids: the root of the user's folder and the root of the game's.
inline constexpr uint32_t kUserFolderOption = 0x4c4324c5;
inline constexpr uint32_t kGameFolderOption = 0x8ce453ed;

// The kinds of neighbourhood (cITSNeighborhoodInfo::GetKind).
inline constexpr uint32_t kMainKind = 1;
inline constexpr uint32_t kCollegeKind = 2;
inline constexpr uint32_t kDowntownKind = 3;
inline constexpr uint32_t kTemplateKind = 4;
inline constexpr uint32_t kFirstVacationKind = 5;
inline constexpr uint32_t kLastVacationKind = 7;

// The types of lot (cITSBaseLotInfo::GetLotType).
inline constexpr uint32_t kResidentialLotType = 0;
inline constexpr uint32_t kCommunityLotType = 1;
inline constexpr uint32_t kDormLotType = 2;
inline constexpr uint32_t kGreekHouseLotType = 3;
inline constexpr uint32_t kHotelLotType = 5;
inline constexpr uint32_t kApartmentHouseLotType = 8;
inline constexpr uint32_t kApartmentLotType = 9;
inline constexpr uint32_t kUnidentifiedLotFlag40 = 0x40; // cITSBaseLotInfo's; dropped when a family loses the lot

inline constexpr int32_t kFamilyAttribute = 0x3d; // the neighbour attribute that holds the family's id
inline constexpr uint32_t kAllMembers = 3;        // cITSFamily::CountMembers

// The ids of families: up to this one the player's, then the game's own.
inline constexpr uint32_t kLastPlayableFamily = 0x7cff;
inline constexpr uint32_t kUnidentifiedFamily7ffc = 0x7ffc;
inline constexpr uint32_t kTownieFamily = 0x7ffe;
inline constexpr uint32_t kDefaultFamily = 0x7fff;

inline constexpr const char *kPackageExtension = ".package";
inline constexpr const char *kTutorial = "Tutorial"; // the tutorial neighbourhood's file prefix

// ---- Views of what the interfaces' headers declare as words. Only the slots called here are declared. ----

// cITSPersistSystem, with the texts OpenSegmentFromValues and OpenSegment take.
class cITSPersistOpenSegmentView : public padslots::PadAfter<cIGZUnknown, 18> {
public:
    virtual uint8_t OpenSegmentFromValues(uint32_t iid, void **out, uint32_t mode, const char *folder, const char *name,
                                          uint32_t a6, uint32_t a7) = 0; // slot 21
    virtual uint8_t OpenSegment(uint32_t iid, void **out, uint32_t mode, const cIGZString *folder,
                                const cIGZString *name, uint32_t a6, uint32_t a7) = 0; // slot 22
};

// What a new neighbourhood is made from (class 0xcd9e27e2, cTSNewNeighborhoodSpecification).
class cITSNewNeighborhoodSpecification6 : public padslots::PadAfter<cIGZUnknown, 3> {
public:
    virtual void SetThumbnail(cIGZUnknown *thumbnail) = 0; // slot 6
};
class cITSNewNeighborhoodSpecification : public padslots::PadAfter<cITSNewNeighborhoodSpecification6, 4> {
public:
    virtual void SetTemplate(cITSNeighborhoodInfo *info) = 0;     // slot 11
    virtual const cRZString *GetName() = 0;                       // slot 12
    virtual const cRZString *GetTerrainFile() = 0;                // slot 13
    virtual const cRZString *GetDescription() = 0;                // slot 14
    virtual cIGZUnknown *GetThumbnail() = 0;                      // slot 15
    virtual const cRZString *GetTerrainType() = 0;                // slot 16
    virtual uint32_t GetKind() = 0;                               // slot 17
    virtual int32_t GetCategory() = 0;                            // slot 18
    virtual cITSNeighborhoodInfo *GetTemplate() = 0;              // slot 19
    virtual void DescribeNeighborhood(cITSNeighborhoodInfo *info) = 0; // slot 20: its texts, kind and category go there
};

// ---- Services ----

inline cITSPersistSystem *PersistSystem()
{
    return static_cast<cITSPersistSystem *>(CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>());
}

inline cIGZPersistResourceManager *ResourceManager(cITSPersistSystem *persist)
{
    return static_cast<cIGZPersistResourceManager *>(persist->GetResourceManager());
}

inline cIGZMessageServer2 *MessageServer() { return static_cast<cIGZMessageServer2 *>(GetCachedMessageServer()); }
inline cITSMainToolbar *Toolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }

// The game's settings, held while this lives.
class Settings {
public:
    Settings() { AcquireSettingsService(&mService); }
    ~Settings() { mService.ReleaseObject(); }
    Settings(const Settings &) = delete;
    Settings &operator=(const Settings &) = delete;

    void Set(const char *name, cIGZAny &&value)
    {
        const GZServiceString key(name);
        Properties()->SetProperty(&key, &value);
    }
    bool Get(const char *name, cIGZAny *out)
    {
        const GZServiceString key(name);
        return Properties()->GetPropertyValue(&key, out);
    }

private:
    cIGZPropertySetString *Properties() { return static_cast<cIGZPropertySetString *>(mService.mObject); }

    ScopedRef mService;
};

// ---- Messages ----

using MessageRef = cRZAutoRefCount<cRZMessage2Standard>;

inline MessageRef NewMessage(uint32_t type)
{
    MessageRef message(new cRZMessage2Standard);
    message->SetType(type);
    return message;
}

inline void Send(const MessageRef &message) { MessageServer()->MessageSend(message.Get()); }
inline void Post(cIGZMessage2Standard *message) { MessageServer()->MessagePost(message, false); }
inline void Post(const MessageRef &message) { Post(message.Get()); }

// The message to post once `message` was dealt with goes along in its fourth word, with a reference its receiver drops.
inline void SetCompletion(const MessageRef &message, cIGZMessage2Standard *completion)
{
    message->SetVoid4(completion);
    completion->AddRef();
}

// ---- Texts and lots ----

// Takes the text up to the next `delimiter` off the front of `text`.
inline void NextToken(cRZString *text, char delimiter, cRZString *token)
{
    As<cRZStringTokenizer>(text)->NextToken(delimiter, token);
}

inline const cIGZString *BaseName(cITSLotInfo *lot) { return static_cast<const cIGZString *>(lot->GetBaseName()); }

inline cITSBaseLotInfo *BaseLot(cITSLotInfo *lot) { return static_cast<cITSBaseLotInfo *>(lot->GetBaseLotInfo()); }

} // namespace gsc
