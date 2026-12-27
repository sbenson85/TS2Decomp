#include "ts/cTSSaveNeighborhoodController.h"

#include "game/vtable.h" // As: views what the globals give as the hand-written interfaces
#include "gz/PadSlots.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZString.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cITSPerson.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "sg/SgSystemService.h"
#include "sg/cITSSGSystem.h"
#include "ts/cITSGameStateController.h"
#include "ts/cITSPersistContext.h"
#include "ts/cTSNHoodOccupantManager.h"
#include "ts/cTSNHoodTerrain.h"
#include "ts/cTSNeighborGeneticDataTable.h"
#include "ts/cTSNeighborManager.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSNeighborhoodGroupData.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ts/cTSNeighborhoodManager.h"
#include "ts/cTSFamilyManager.h"
#include "ts/cTSObjectTypeAttributeManager.h"
#include "ts/cTSPersistSystem.h"
#include "ts/cTSSaveGameInfo.h"
#include "ts/cTSWantSimulator.h"

#include <new>

namespace {

constexpr uint32_t kUnknownIid = 1;
constexpr uint32_t kMessage2StandardIid = 0x65297976;
constexpr uint32_t kNeighborhoodInfoIid = 0xac8a7a29;
constexpr uint32_t kBusinessPersistContextId = 0xd0590041;
constexpr uint32_t kSaveGameInfoClsid = 0xcdcbe0e3;
constexpr uint32_t kSaveGameInfoIid = 0xcdcbe0dd;

// Slot 29 of cITSGlobals: an object nobody has identified yet. Only these two slots are called here (names tentative).
class cITSUnidentified84Modified : public padslots::PadAfter<cIGZUnknown, 2> {
public:
    virtual bool IsModified() = 0; // slot 5
};
class cITSUnidentified84 : public padslots::PadAfter<cITSUnidentified84Modified, 10> {
public:
    virtual void Save() = 0; // slot 16
};

cITSPersistSystem *PersistSystem()
{
    return static_cast<cITSPersistSystem *>(CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>());
}

cIGZMessageServer2 *MessageServer() { return static_cast<cIGZMessageServer2 *>(GetCachedMessageServer()); }


} // namespace

cTSSaveNeighborhoodController::cTSSaveNeighborhoodController()
{
    mMessageIds.insert(kMsgSaveNeighborhood);
    mMessageIds.insert(kMsgSaveNeighborhoodStep);
}

cTSSaveNeighborhoodController::~cTSSaveNeighborhoodController() noexcept {} // the members release what they hold

bool cTSSaveNeighborhoodController::QueryInterface(uint32_t riid, void **out)
{
    if (riid != kUnknownIid && riid != kMessageTarget2Iid) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cTSSaveNeighborhoodController::AddRef() { return ++mRefCount; }

uint32_t cTSSaveNeighborhoodController::Release()
{
    const uint32_t refs = --mRefCount;
    if (refs == 0) {
        delete this;
        return 0;
    }
    return refs;
}

bool cTSSaveNeighborhoodController::Init()
{
    mMessageIds.AddNotifications(this, nullptr);
    return true;
}

bool cTSSaveNeighborhoodController::Shutdown()
{
    mMessageIds.RemoveNotifications(this, nullptr);
    return true;
}

cITSGameStateController *cTSSaveNeighborhoodController::GameStateController()
{
    if (!mGameStateController) mGameStateController = As<cITSGameStateController>(GetGameStateController());
    return mGameStateController.Get();
}

bool cTSSaveNeighborhoodController::IsSaving() const { return mState != kIdle && mState != kCommit; }

bool cTSSaveNeighborhoodController::DoMessage(void *message)
{
    if (!message) return false;
    cRZAutoRefCount<cIGZMessage2Standard> request;
    auto *const unknown = static_cast<cIGZUnknown *>(message);
    if (!unknown->QueryInterface(kMessage2StandardIid, request.AsPPVoid())) return false;

    const uint32_t type = static_cast<cIGZMessage2 *>(message)->GetType();
    if (type == kMsgSaveNeighborhoodStep) {
        Advance();
        return true;
    }
    if (type != kMsgSaveNeighborhood) return false;
    if (IsSaving()) return false;

    if (request->HasData1() && request->HasData4() && request->HasIGZUnknown()) {
        const uint32_t flags = request->GetData1();
        // The sender hands over an owned reference to the completion message: the holder takes its own count and the
        // explicit Release() drops the sender's.
        // ORIGINAL-BUG: 0xc48924 releases GetVoid4() without a null check.
        cRZAutoRefCount<cIGZMessage2Standard> completion(static_cast<cIGZMessage2Standard *>(request->GetVoid4()));
        completion->Release();

        // ORIGINAL-BUG: 0xc48965 dereferences GetIGZUnknown() without a null check.
        cRZAutoRefCount<cITSNeighborhoodInfo> info;
        request->GetIGZUnknown()->QueryInterface(kNeighborhoodInfoIid, info.AsPPVoid());
        StartSave(flags, info.Get(), completion.Get());
    }
    return true;
}

void cTSSaveNeighborhoodController::StartSave(uint32_t flags, cITSNeighborhoodInfo *info,
                                              cIGZMessage2Standard *completion)
{
    TSGlobals(); // the result goes unused; the first call fills the cache
    mGameStateController = As<cITSGameStateController>(GetGameStateController());
    mState = kCollectSegments;
    mSaveFlags = flags;
    mInfo = info;
    mCompletion = completion;
    mSaveAnything = (flags & (kFlagSaveHood | kFlagSaveFamilies)) != 0;
    mSaveFamilies = (flags & kFlagSaveFamilies) != 0;
    mSaveHoodData = (flags & kFlagSaveHood) != 0;

    cRZAutoRefCount<cRZMessage2Standard> step(new cRZMessage2Standard);
    step->SetType(kMsgSaveNeighborhoodStep);
    MessageServer()->MessagePost(step.Get(), false);
}

void cTSSaveNeighborhoodController::Advance()
{
    if (Step()) {
        cRZAutoRefCount<cRZMessage2Standard> step(new cRZMessage2Standard);
        step->SetType(kMsgSaveNeighborhoodStep);
        if (GameStateController()->ShouldDeferLoadStep()) {
            cRZAutoRefCount<cRZMessage2Standard> wrapper(new cRZMessage2Standard);
            wrapper->SetType(kMsgDeferLoadStep);
            wrapper->SetIGZUnknown(step.Get());
            MessageServer()->MessageSend(wrapper.Get());
        } else {
            MessageServer()->MessagePost(step.Get(), false);
        }
        return;
    }

    if (mCompletion) {
        mCompletion->SetData2(mState == kCommit ? 1u : 0u);
        MessageServer()->MessagePost(mCompletion.Get(), false);
        mCompletion = nullptr;
    }
    mInfo = nullptr;
    mGameStateController = nullptr;
}

bool cTSSaveNeighborhoodController::Step()
{
    cITSGlobals *const globals = TSGlobals();
    switch (mState) {
    case kCollectSegments: {
        mState = kSaveGroupData;
        cITSPersistSystem *const persist = PersistSystem();
        mSegments.clear();
        cRZString *const prefix = GameStateController()->GetNeighborhoodInfo()->GetFilePrefix();
        auto *const manager = As<cITSNeighborhoodManager>(globals->GetNeighborhoodManager());
        auto *const named = static_cast<cITSNeighborhoodInfo *>(manager->GetByName(prefix->ToChar()));
        const uint32_t namedGroup = named->AsPersistResource()->GetGroup();
        const uint32_t loadedGroup = globals->GetNeighborhood()->GetPersistResource()->GetGroup();
        if (namedGroup != loadedGroup) persist->GetSegmentsForGroup(namedGroup, &mSegments);
        persist->GetSegmentsForGroup(loadedGroup, &mSegments);
        persist->FlushRollbackSegments(static_cast<void *const *>(static_cast<void *>(&mSegments)));
        break;
    }
    case kSaveGroupData: {
        mState = kSaveHood;
        cITSNeighborhood *const hood = globals->GetNeighborhood();
        hood->ValidateInventories();
        As<cITSNeighborhoodGroupData>(hood->GetSecondOwner())->Flush();
        As<cITSFamilyManager>(globals->GetFamilyManager())->Save();
        break;
    }
    case kSaveHood:
        mState = kSaveGeneticData;
        if (mSaveHoodData) {
            globals->GetNeighborhoodTerrain()->Save();
            As<cITSNHoodOccupantManager>(globals->GetOccupantManager())->Save();
            globals->GetObjectTypeAttributes()->Save();
            const uint32_t group = globals->GetObjectTypeAttributes()->GetPersistFace()->GetGroup();
            static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService())->SaveEntry(group, "neighborhood");
        }
        break;
    case kSaveGeneticData: {
        mState = kSaveNeighbors;
        auto *const genetics = As<cITSNeighborGeneticDataTable>(globals->GetNeighborGeneticDataTable());
        // ORIGINAL-BUG: 0xc48be9 calls through the table without a null check when families are saved.
        if (mSaveFamilies || (genetics && genetics->IsModified())) genetics->Save();
        auto *const other = As<cITSUnidentified84>(globals->GetUnidentified84());
        // ORIGINAL-BUG: 0xc48c10 calls through the object without a null check when families are saved.
        if (mSaveFamilies || (other && other->IsModified())) other->Save();
        if (!mSaveFamilies &&
            !As<cITSGameStateController>(globals->GetGameStateController())->IsCommunityLot())
            break;
        auto *const controller = As<cITSGameStateController>(globals->GetGameStateController());
        cITSWantSimulator *const wants = globals->GetWantFearService();
        wants->SaveAllSims(!controller->IsCasLot());
        break;
    }
    case kSaveNeighbors: {
        mState = kCommit;
        cITSNeighborhood *const hood = globals->GetNeighborhood();
        if (!As<cITSGameStateController>(globals->GetGameStateController())->IsCasLot() &&
            (mSaveFamilies ||
             As<cITSGameStateController>(globals->GetGameStateController())->IsCommunityLot())) {
            struct Persons {
                ifaces::cITSPerson **mBegin;
                ifaces::cITSPerson **mEnd;
            };
            const auto *const persons = static_cast<const Persons *>(globals->GetObjectTable()->GetPersonsVector());
            for (ifaces::cITSPerson **person = persons->mBegin, **const end = persons->mEnd; person != end; ++person)
                if (*person) hood->CopyPersonToNeighbor(*person);
        }
        auto *const neighbors = As<cITSNeighborManager>(globals->GetNeighborManager());
        if (!mSaveFamilies && (!neighbors || !neighbors->IsDirty())) break;
        // ORIGINAL-BUG: 0xc48ba6 calls through the manager without a null check when families are saved.
        neighbors->Save(0);
        break;
    }
    case kCommit: {
        cITSPersistContext *const context = GameStateController()->GetPersistContext(kBusinessPersistContextId);
        if (context) context->Save(0, 0xffffffffu);
        cRZAutoRefCount<cITSSaveGameInfo> saveInfo;
        GZCOM()->GetClassObject(kSaveGameInfoClsid, kSaveGameInfoIid, saveInfo.AsPPVoid());
        if (saveInfo) {
            saveInfo->Fill();
            saveInfo->Save(globals->GetNeighborhood()->GetPersistResource()->GetGroup(), 1);
        }
        PersistSystem()->CommitSegmentsWithBackup(static_cast<void *const *>(static_cast<void *>(&mSegments)), 1);
        return false;
    }
    default:
        break;
    }
    return true;
}

cTSSaveNeighborhoodController *__fastcall cTSSaveNeighborhoodControllerAdapters::Construct(Self *self, void *)
{
    return ::new (self) cTSSaveNeighborhoodController;
}

void __fastcall cTSSaveNeighborhoodControllerAdapters::Destruct(Self *self, void *)
{
    self->cTSSaveNeighborhoodController::~cTSSaveNeighborhoodController();
}

cTSSaveNeighborhoodController *__fastcall cTSSaveNeighborhoodControllerAdapters::DeletingDestructor(Self *self,
                                                                                                    void *,
                                                                                                    uint32_t flags)
{
    self->cTSSaveNeighborhoodController::~cTSSaveNeighborhoodController();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}

bool __fastcall cTSSaveNeighborhoodControllerAdapters::DoMessage(Self *self, void *, void *message)
{
    return self->cTSSaveNeighborhoodController::DoMessage(message);
}

cITSGameStateController *__fastcall cTSSaveNeighborhoodControllerAdapters::GameStateController(Self *self, void *)
{
    return self->GameStateController();
}

bool __fastcall cTSSaveNeighborhoodControllerAdapters::IsSaving(Self *self, void *) { return self->IsSaving(); }

void __fastcall cTSSaveNeighborhoodControllerAdapters::StartSave(Self *self, void *, uint32_t flags,
                                                                 cITSNeighborhoodInfo *info,
                                                                 cIGZMessage2Standard *completion)
{
    self->StartSave(flags, info, completion);
}

void __fastcall cTSSaveNeighborhoodControllerAdapters::Advance(Self *self, void *) { self->Advance(); }

bool __fastcall cTSSaveNeighborhoodControllerAdapters::Step(Self *self, void *) { return self->Step(); }
