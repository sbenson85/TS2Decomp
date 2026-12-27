#pragma once
#include "gz/PadSlots.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/GameAllocator.h"
#include "rz/MessageIdSet.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSNeighborManager.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ts/cTSSimSystem.h"

#include "ifaces/GscObjectDefTable.h"
#include "ifaces/cITSPersistSystem.h"

#include <cstddef>
#include <cstdint>

class cITSPersistContext; // ts/cITSPersistContext.h

// The game state controller (GetGameStateController) as the neighbourhood loader uses it: kept counted, asked for the
// current neighbourhood and told of the one being loaded.
class cITSGameStateControllerInfo : public padslots::PadAfter<cIGZUnknown, 3> {
public:
    virtual cITSNeighborhoodInfo *GetNeighborhoodInfo() = 0; // slot 6 (+0x18)
};
class cITSGameStateControllerDefer : public padslots::PadAfter<cITSGameStateControllerInfo, 15> {
public:
    virtual bool ShouldDeferLoadStep() = 0; // slot 22 (+0x58)
};
class cITSGameStateControllerCurrent : public padslots::PadAfter<cITSGameStateControllerDefer, 9> {
public:
    // The current info becomes the previous one; `info`, or the default one when null, becomes current.
    virtual void SetNeighborhoodInfo(cITSNeighborhoodInfo *info) = 0; // slot 32 (+0x80, 0xc3a63a)
};
class cITSGameStateControllerLoader : public padslots::PadAfter<cITSGameStateControllerCurrent, 1> {
public:
    virtual cITSPersistContext *GetPersistContext(uint32_t id) = 0; // slot 34 (+0x88)
};

// cTSLoadNeighborhoodController (0x4c bytes, vtable 0xe9a05c): the message target that loads a neighbourhood. A load
// request (kMsgLoadNeighborhood) names the neighbourhood info and what to load; the controller then runs one state of
// the load per step message it posts to itself, so the load spreads over frames, and answers with the completion
// message the request carried. The game state controller (0xc39427) owns it. RVAs are 1.18.0.187.
class cTSLoadNeighborhoodController : public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kOriginalVTable = 0xe9a05c;
    static constexpr uint32_t kMessageTarget2Iid = 0x452294aa;
    static constexpr uint32_t kMsgLoadNeighborhood = 0x8d0d022a;
    static constexpr uint32_t kMsgLoadNeighborhoodStep = 0x8d0d0923;
    static constexpr uint32_t kMsgDeferLoadStep = 0x6da2a629;

    // What a request asks for (mLoadFlags).
    static constexpr uint32_t kLoadTerrain = 1; // the terrain, its occupants, the object type attributes, the 3D scene
    static constexpr uint32_t kLoadSims = 2;    // the neighbours, families and their relationships

    // The states of the load, in the order they run. Each is one step.
    enum State : int32_t {
        kStart = 0,
        kLoadConstants = 1,
        kRegisterPackages = 2,
        kAnnounceFolder = 3,
        kApplyWeather = 4,
        kCreateGroupData = 5,
        kLoadLots = 6,
        kLoadTerrainResource = 7,
        kLoadOccupants = 8,
        kLoadObjectTypeAttributes = 9,
        kLoadScene = 10,
        kLoadNeighbors = 11,
        kCreateMissingNeighbors = 12,
        kLoadGeneticData = 13,
        kAddBinSource = 14,
        kLoadFamilies = 15,
        kLoadRelationships = 16,
        kRebuildFamilies = 17,
        kValidateInventories = 18,
        kFinish = 19,
        kDone = 20,
    };

    cTSLoadNeighborhoodController();                         // 0xc46be5
    cTSLoadNeighborhoodController(const cTSLoadNeighborhoodController &) = delete;
    cTSLoadNeighborhoodController &operator=(const cTSLoadNeighborhoodController &) = delete;

    bool QueryInterface(uint32_t riid, void **out) override; // slot 0 (folded 0xc3e271)
    uint32_t AddRef() override;                              // slot 1 (folded 0x148fb0)
    uint32_t Release() override;                             // slot 2 (folded 0x2c1150)
    bool DoMessage(void *message) override;                  // slot 3 (0xc4706d)
    virtual ~cTSLoadNeighborhoodController() noexcept;       // slot 4 (deleting 0xc46d3b, base 0xc46c58)
    virtual bool Init();                                     // slot 5 (folded 0xc3de9a)
    virtual bool Shutdown();                                 // slot 6 (folded 0xc3fcfc)

    // 0xc47efc: takes the managers the load uses, stores the request and posts the first step message.
    void StartLoad(uint32_t requestValue, uint32_t loadFlags, cITSNeighborhoodInfo *info, cIGZUnknown *completion);

    // 0xc46ee9: runs one state. While more remain, the next step message is posted (sent at once, wrapped in
    // kMsgDeferLoadStep, when the game state controller defers load steps); at the end the completion message is posted
    // with the result and everything held for the load is dropped.
    void Step();

    // 0xc471da: the state machine, one state per call. True while there are more states to run.
    bool StepStateMachine();

    // 0xc49442: the neighbourhood's weather becomes the global weather, and the scene shows it. False without an info.
    static bool __cdecl ApplyNeighborhoodWeather(cITSNeighborhoodInfo *info);

    // 0xc46d5a: undoes what the expansions that aren't installed put into this neighbourhood, so that a neighbourhood
    // played with them still works. Each expansion has its own function below.
    void RemoveMissingExpansionContent();
    void RemoveUniversityContent();      // 0xc480a8
    void RemoveNightlifeContent();       // 0xc480e2
    void RemoveOpenForBusinessContent(); // 0xc480ec
    void RemovePetsContent();            // 0xc48270
    void RemoveSeasonsContent();         // 0xc48339
    void RemoveBonVoyageContent();       // 0xc483ae
    void RemoveFreeTimeContent();        // 0xc483d2
    void RemoveApartmentLifeContent();   // 0xc483dc

    // 0xc47fef: removes this neighbourhood's attached ones of that kind and category.
    void RemoveAttachedNeighborhoods(uint32_t kind, int32_t category);
    // 0xc47dae: homeless families whose field +0xc is `from` get `to`.
    void ReplaceHomelessFamilyField0C(uint32_t from, uint32_t to);
    // 0xc47e4e: deletes the business records of the neighbourhood's group.
    void DeleteBusinessRecords(cITSNeighborhoodInfo *info);

    uint32_t mRefCount = 0;                                        // +0x04
    MessageIdSet mMessageIds;                                      // +0x08
    int32_t mState = kStart;                                       // +0x10
    uint32_t mRequestValue = 0;                                    // +0x14 the request's data 1; nothing reads it
    uint32_t mLoadFlags = 0;                                       // +0x18 kLoadTerrain, kLoadSims
    cRZAutoRefCount<cITSNeighborhoodInfo> mInfo;                   // +0x1c
    uint32_t mNeighborhoodGroup = 0;                               // +0x20 group of "<prefix>_Neighborhood"
    uint32_t mInfoGroup = 0;                                       // +0x24 group of the info's own resource
    bool mSucceeded = false;                                       // +0x28
    cRZAutoRefCount<cITSGlobals> mGlobals;                         // +0x2c
    cRZAutoRefCount<cITSNeighborhood> mNeighborhood;               // +0x30
    cRZAutoRefCount<ifaces::GscObjectDefTable> mObjectDefTable;    // +0x34
    cRZAutoRefCount<cITSGameStateControllerLoader> mGameStateController; // +0x38
    cRZAutoRefCount<ifaces::cITSPersistSystem> mPersistSystem;     // +0x3c
    cRZAutoRefCount<cITSSimSystem> mSimSystem;                     // +0x40
    cRZAutoRefCount<cITSNeighborManager> mNeighborManager;         // +0x44
    cRZAutoRefCount<cIGZUnknown> mCompletionMessage;               // +0x48

private:
    void RegisterNeighborhoodPackages();       // state 2
    void CreateNeighborsForSimDefinitions();   // state 12
    void AddNeighborhoodToBinCatalog();        // state 14
    void RememberLastLoadedNeighborhood();     // state 19
    bool GetNeighborhoodResource(uint32_t type, uint32_t group, uint32_t instance, uint32_t iid, void **out);
};

static_assert(sizeof(cTSLoadNeighborhoodController) == 0x4c);
static_assert(offsetof(cTSLoadNeighborhoodController, mRefCount) == 0x04);
static_assert(offsetof(cTSLoadNeighborhoodController, mMessageIds) == 0x08);
static_assert(offsetof(cTSLoadNeighborhoodController, mState) == 0x10);
static_assert(offsetof(cTSLoadNeighborhoodController, mRequestValue) == 0x14);
static_assert(offsetof(cTSLoadNeighborhoodController, mLoadFlags) == 0x18);
static_assert(offsetof(cTSLoadNeighborhoodController, mInfo) == 0x1c);
static_assert(offsetof(cTSLoadNeighborhoodController, mNeighborhoodGroup) == 0x20);
static_assert(offsetof(cTSLoadNeighborhoodController, mInfoGroup) == 0x24);
static_assert(offsetof(cTSLoadNeighborhoodController, mSucceeded) == 0x28);
static_assert(offsetof(cTSLoadNeighborhoodController, mGlobals) == 0x2c);
static_assert(offsetof(cTSLoadNeighborhoodController, mNeighborhood) == 0x30);
static_assert(offsetof(cTSLoadNeighborhoodController, mObjectDefTable) == 0x34);
static_assert(offsetof(cTSLoadNeighborhoodController, mGameStateController) == 0x38);
static_assert(offsetof(cTSLoadNeighborhoodController, mPersistSystem) == 0x3c);
static_assert(offsetof(cTSLoadNeighborhoodController, mSimSystem) == 0x40);
static_assert(offsetof(cTSLoadNeighborhoodController, mNeighborManager) == 0x44);
static_assert(offsetof(cTSLoadNeighborhoodController, mCompletionMessage) == 0x48);

struct cTSLoadNeighborhoodControllerAdapters {
    using Self = cTSLoadNeighborhoodController;
    static Self *__fastcall Construct(Self *self, void *);
    static void __fastcall Destruct(Self *self, void *);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall DoMessage(Self *self, void *, void *message);
    static bool __fastcall Shutdown(Self *self, void *);
    static void __fastcall StartLoad(Self *self, void *, uint32_t requestValue, uint32_t loadFlags,
                                     cITSNeighborhoodInfo *info, cIGZUnknown *completion);
    static void __fastcall Step(Self *self, void *);
    static bool __fastcall StepStateMachine(Self *self, void *);
    static void __fastcall RemoveMissingExpansionContent(Self *self, void *);
    static void __fastcall RemoveUniversityContent(Self *self, void *);
    static void __fastcall RemoveNightlifeContent(Self *self, void *);
    static void __fastcall RemoveOpenForBusinessContent(Self *self, void *);
    static void __fastcall RemovePetsContent(Self *self, void *);
    static void __fastcall RemoveSeasonsContent(Self *self, void *);
    static void __fastcall RemoveBonVoyageContent(Self *self, void *);
    static void __fastcall RemoveFreeTimeContent(Self *self, void *);
    static void __fastcall RemoveApartmentLifeContent(Self *self, void *);
    static void __fastcall RemoveAttachedNeighborhoods(Self *self, void *, uint32_t kind, int32_t category);
    static void __fastcall ReplaceHomelessFamilyField0C(Self *self, void *, uint32_t from, uint32_t to);
    static void __fastcall DeleteBusinessRecords(Self *self, void *, cITSNeighborhoodInfo *info);
};
