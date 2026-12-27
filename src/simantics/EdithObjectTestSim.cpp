#include "simantics/EdithObjectTestSim.h"

#include "ifaces/CheckRecorder.h"
#include "ifaces/InteractionTableEntry.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cTSInteraction.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSSimulator.h"
#include "ifaces/cTSTreeSim.h"
#include "rz/Singleton_20ddfb.h"
#include "simantics/PrimPersonCommon.h"
#include "simantics/SimTraceLog.h"

#include <new>

namespace {

using Interaction = ifaces::cTSInteraction;

constexpr uint32_t kUnknownIid = 1;
constexpr int32_t kObjectKindPerson = 2;
constexpr uint32_t kSourceKindMenu = 0x32;
constexpr int16_t kEntryCheat = -2;
constexpr int16_t kEntryAgeCheat = -1;
constexpr uint16_t kSellBitAttribute = 0x6a;

// Debug interaction flag bits for AppendDebugInteractions (0x44f8d0).
constexpr uint32_t kDebugFlagAddToFamily = 0x10;
constexpr uint32_t kDebugFlagSetAge = 0x01;
constexpr uint32_t kDebugFlagGeneral = 0x02;
constexpr uint32_t kDebugFlagOwnership = 0x04;
constexpr uint32_t kDebugFlagShowFlags = 0x08;

// Attributes of the actor's object the check tree reports through (cleared before a run, copied to the interaction after).
constexpr uint32_t kAttributeCheckFailed = 0x32;
constexpr uint32_t kAttributeCheckSecond = 6;
constexpr uint32_t kAttributeCheckThird = 0x65;
constexpr uint32_t kAttributeCheckFourth = 0x68;

constexpr uint32_t kSourceKindIsOne = 1;
constexpr uint32_t kTuningCheckRestricted = 0x23;
constexpr uint32_t kObjectFlagAutonomyVeto = 0x2000;
constexpr uint32_t kRecorderCounterKind = 0xd;
constexpr uint32_t kTableEntryCheckFlag = 1;

// ORIGINAL-BUG (0x44f8d0): AppendDebugInteractions's 0x10 branch calls three virtual slots on mObjectKey (a cTSObject)
// with stale signatures from an older layout. In 1.18.0.187, cTSObject slot 47 is GetObjectId (ret 0), slot 89 is
// GetTreeOwner (ret 0), and slot 241 takes 7 arguments (ret 0x1c); calling them on a real Sim would corrupt the stack.
// Only this class's own unused vtable slot 8 reaches 0x44f8d0.
template <int N> struct StalePad : StalePad<N - 1> {
    virtual void StalePadSlot(StalePad *) = 0;
};
template <> struct StalePad<0> {};

struct StaleDebugFindTree : StalePad<47> {
    virtual uint16_t FindDebugTree(const char *name, uint32_t a, uint32_t b, uint32_t c, uint32_t d) = 0;
};
struct StaleDebugGetTree : StalePad<89> {
    virtual uint32_t GetDebugTree(uint32_t id) = 0;
};
struct StaleDebugCheckTree : StalePad<241> {
    virtual uint32_t CheckDebugTree(uint32_t tree) = 0;
};

} // namespace

cIGZUnknown *__cdecl cEdithObjectTestSim::Create()
{
    return new cEdithObjectTestSim;
}

cEdithObjectTestSim::cEdithObjectTestSim()
    : mRefCount(0), mPerson(nullptr), mObjectKey(nullptr), mFlagA(0), mFlagB(0), mSavedFor(nullptr)
{
}

cEdithObjectTestSim::~cEdithObjectTestSim() noexcept
{
    if (mSavedFor) {
        for (int i = 0; i < kArgumentCount; ++i) {
            ifaces::cTSObject *const actorObject = As<ifaces::cITSPerson>(mSavedFor)->GetSimObject();
            actorObject->SetArgument(static_cast<uint32_t>(i), mSavedArguments[i]);
        }
        mSavedFor = nullptr;
    }
}

bool cEdithObjectTestSim::QueryInterface(uint32_t iid, void **out)
{
    if (iid != kUnknownIid && iid != cIEdithObjectTestSim::kIid) return false;
    *out = static_cast<cIEdithObjectTestSim *>(this);
    AddRef();
    return true;
}

uint32_t cEdithObjectTestSim::AddRef()
{
    return ++mRefCount;
}

uint32_t cEdithObjectTestSim::Release()
{
    if (mRefCount < 2) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

uint8_t cEdithObjectTestSim::Begin(void *personInterface, void *stackObject, uint32_t flagA, uint32_t flagB)
{
    mPerson = personInterface;
    mFlagA = static_cast<uint8_t>(flagA);
    mFlagB = static_cast<uint8_t>(flagB);
    mObjectKey = nullptr;
    mSavedFor = nullptr;
    const uint32_t key = As<ifaces::cTSObject>(stackObject)->GetObjectKey();
    SetObjectKey(key);
    return 1;
}

uint8_t cEdithObjectTestSim::SetPerson(void *personInterface, uint32_t flagA, uint32_t flagB)
{
    mPerson = personInterface;
    mFlagA = static_cast<uint8_t>(flagA);
    mFlagB = static_cast<uint8_t>(flagB);
    mObjectKey = nullptr;
    mSavedFor = nullptr;
    return 1;
}

void cEdithObjectTestSim::SetObjectKey(uint32_t key)
{
    mObjectKey = reinterpret_cast<void *>(key);
}

void cEdithObjectTestSim::SetEntryIndexes(const std::vector<uint32_t> *entryIndexes)
{
    mEntryIndexes = entryIndexes;
}

void cEdithObjectTestSim::AppendDebugInteractions(uint32_t flags, ServiceRefVector *list)
{
    if ((flags & kDebugFlagAddToFamily) != 0 && As<ifaces::cTSObject>(mObjectKey)->ObjectKind() == kObjectKindPerson) {
        const uint16_t treeId = static_cast<StaleDebugFindTree *>(mObjectKey)->FindDebugTree(
            "DEBUG - Add Neighbor to Family - TEST", 0, 0, 0, 0);
        const uint32_t tree = static_cast<StaleDebugGetTree *>(mObjectKey)->GetDebugTree(treeId);
        if (static_cast<uint8_t>(static_cast<StaleDebugCheckTree *>(mObjectKey)->CheckDebugTree(tree)) != 0) {
            AddCheatInteraction(list, mPerson, mObjectKey, kEntryCheat, kSourceKindMenu, "Add Sim to Family", 0x237f);
        }
    }
    if ((flags & kDebugFlagSetAge) != 0 && As<ifaces::cTSObject>(mObjectKey)->ObjectKind() == kObjectKindPerson) {
        AddCheatInteraction(list, mPerson, mObjectKey, kEntryAgeCheat, kSourceKindMenu, "Set Age/Toddler", 0x2010);
        AddCheatInteraction(list, mPerson, mObjectKey, kEntryAgeCheat, kSourceKindMenu, "Set Age/Child", 0x2011);
        AddCheatInteraction(list, mPerson, mObjectKey, kEntryAgeCheat, kSourceKindMenu, "Set Age/Teen", 0x202a);
        AddCheatInteraction(list, mPerson, mObjectKey, kEntryAgeCheat, kSourceKindMenu, "Set Age/Adult", 0x202b);
        AddCheatInteraction(list, mPerson, mObjectKey, kEntryAgeCheat, kSourceKindMenu, "Set Age/Elder", 0x202c);
    }
    if ((flags & kDebugFlagGeneral) != 0) {
        AddCheatInteraction(list, mPerson, mObjectKey, kEntryCheat, kSourceKindMenu, "Toggle Debug Window", 0x1ed);
        AddCheatInteraction(list, mPerson, mObjectKey, kEntryCheat, kSourceKindMenu, "Start Playfield Anim Ticker", 0x1ee);
        AddCheatInteraction(list, mPerson, mObjectKey, kEntryCheat, kSourceKindMenu, "Toggle Show Bones", 0x1fc);
        AddCheatInteraction(list, mPerson, mObjectKey, kEntryCheat, kSourceKindMenu, "Toggle Anim Info to Debug Window", 0x103);
        AddCheatInteraction(list, mPerson, mObjectKey, kEntryCheat, kSourceKindMenu, "Ultra Slow Mo", 0x267);
        AddCheatInteraction(list, mPerson, mObjectKey, kEntryCheat, kSourceKindMenu, "Medium Slow Mo", 0x268);
        AddCheatInteraction(list, mPerson, mObjectKey, kEntryCheat, kSourceKindMenu, "Barely Slow Mo", 0x269);
        AddCheatInteraction(list, mPerson, mObjectKey, kEntryCheat, kSourceKindMenu, "Turn Off Slow Mo", 0x26a);
        const bool sellBit = (As<ifaces::cTSObject>(mObjectKey)->GetAttribute(kSellBitAttribute) & 1) != 0;
        AddCheatInteraction(list, mPerson, mObjectKey, kEntryCheat, kSourceKindMenu,
                            sellBit ? "Toggle Sell Bit Off" : "Toggle Sell Bit On", 0x4b5);
    }
    if ((flags & kDebugFlagOwnership) != 0) {
        AddCheatInteraction(list, mPerson, mObjectKey, kEntryCheat, kSourceKindMenu, "Display Ownership value", 0x2c8);
        AddCheatInteraction(list, mPerson, mObjectKey, kEntryCheat, kSourceKindMenu, "Increment Ownership by 5", 0x2c7);
        AddCheatInteraction(list, mPerson, mObjectKey, kEntryCheat, kSourceKindMenu, "Decrement Ownership by 5", 0x2c9);
    }
    if ((flags & kDebugFlagShowFlags) != 0) {
        AddCheatInteraction(list, mPerson, mObjectKey, kEntryCheat, kSourceKindMenu, "Debug - Show Flags", 0x12a);
    }
}

void cEdithObjectTestSim::RunCheckTree(void *interactionPtr, uint32_t callMode, void *recorderPtr, uint32_t runTree,
                                       uint32_t extraArgument, uint32_t bypassVeto)
{
    Interaction *const interaction = As<Interaction>(interactionPtr);
    ifaces::CheckRecorder *const recorder = As<ifaces::CheckRecorder>(recorderPtr);

    if (interaction->GetInteractionId() <= -1) return;
    interaction->SetCheckPassed(0);
    interaction->SetCheckPending(1);
    ifaces::cITSPerson *const actor = interaction->GetActor();
    ifaces::InteractionTableEntry *const tableEntry = interaction->GetTableEntry();
    ifaces::cTSObject *const stackObject = interaction->GetStackObject();
    if (!actor || !stackObject || !tableEntry) return;

    ifaces::cTSObject *const actorObject = actor->GetSimObject();
    // The arguments the check tree gets: flag A, "the interaction's source kind is 1", the caller's word, 0.
    uint16_t treeArguments[4] = {0, 0, 0, 0};
    if (mFlagA) treeArguments[0] = 1;
    if (interaction->GetSourceKind() == kSourceKindIsOne) treeArguments[1] = 1;
    treeArguments[2] = static_cast<uint16_t>(extraArgument);
    actorObject->SetAttribute(kAttributeCheckFailed, 0);
    actorObject->SetAttribute(kAttributeCheckSecond, 0);
    actorObject->SetAttribute(kAttributeCheckThird, 0);
    actorObject->SetAttribute(kAttributeCheckFourth, 0);

    // The tree's answer is kept as it comes (a byte), not reduced to 0 / 1.
    uint8_t verdict;
    bool passed;
    {
        const uint32_t actorMask = actor->GetAgeMask();
        const uint32_t entryMask = tableEntry->GetAllowedAgeMask();
        passed = (actorMask & entryMask) != 0;
        verdict = passed ? 1 : 0;
    }
    if (passed) {
        // Vetoes: each can only clear the verdict.
        if (As<ifaces::cITSPerson>(actor)->PicksBestOnly() != 0) passed = (tableEntry->CheckAllowed(kTableEntryCheckFlag) != 0) && passed;
        if (stackObject->IsAttribute8Bit9Set()) {
            passed = false;
        } else if (As<ifaces::cTSObject>(stackObject)->IsBusy(static_cast<uint32_t>(mFlagA)) != 0) {
            passed = false;
        } else {
            void *const simulator = TSGlobals()->GetSimulator();
            if (As<ifaces::cTSSimulator>(simulator)->GetGlobal(kTuningCheckRestricted) != 0 && tableEntry->IsRestricted()) passed = false;
        }
        verdict = passed ? 1 : 0;

        ifaces::cITSGlobals *const settings = As<ifaces::cITSGlobals>(TSGlobals());
        if (mFlagA == 0 && stackObject->TestFlags(kObjectFlagAutonomyVeto) != 0 && settings->TestingCheatsEnabled() != 0 &&
            (bypassVeto & 0xff) == 0) {
            passed = (tableEntry->IsDebugOnly() != 0) && passed;
            verdict = passed ? 1 : 0;
        } else if (tableEntry->IsDebugOnly() != 0) {
            passed = false;
            verdict = 0;
        }
    }

    if (passed) {
        if (recorder) recorder->RecordTableEntry(tableEntry);
        const uint32_t checkTreeId = tableEntry->GetCheckTreeId();
        if (checkTreeId == 0 || (runTree & 0xff) == 0) {
            verdict = 1;
        } else {
            if (mSavedFor == nullptr) {
                mSavedFor = actor;
                for (int i = 0; i < kArgumentCount; ++i)
                    mSavedArguments[i] = static_cast<uint16_t>(actorObject->GetArgument(static_cast<uint32_t>(i)));
            }
            SimTraceLog *const log = SimTraceLog::Get();
            if (log->IsActive()) {
                const int32_t interactionId = interaction->GetInteractionId();
                const char *const name = stackObject->GetName();
                const int32_t stackObjectId = static_cast<int16_t>(stackObject->GetObjectId());
                log->LogInteractionCheckStart(static_cast<int16_t>(checkTreeId), stackObjectId, name, interactionId);
            }
            ifaces::cTSTreeSim *const treeSim = actor->GetTreeSim();
            const uint32_t actorId = actorObject->GetObjectId();
            const uint32_t stackObjectId = stackObject->GetObjectId();
            ifaces::TreeOwner *const owner = stackObject->GetTreeOwner();
            verdict = treeSim->CallTree(owner, stackObjectId, checkTreeId, actorId, callMode, treeArguments, 0, 0);
            if (log->IsActive()) log->LogInteractionCheckComplete();
            if (mFlagB) {
                verdict = 1;
                actorObject->SetAttribute(kAttributeCheckFailed, 0);
            }
        }
        if (recorder) {
            // When actor and stack object have different owners, a Sim-aware recorder resets or negates its counter.
            const uint16_t actorOwner = actorObject->GetOwnerId();
            const uint16_t stackOwner = stackObject->GetOwnerId();
            if (stackOwner != actorOwner && As<ifaces::cITSPerson>(actor)->IsHuman() != 0) {
                uint16_t *const record = recorder->GetCounterRecord(kRecorderCounterKind, actor->GetLifeStage(), 1, 1);
                if (record) {
                    const int16_t counter = static_cast<int16_t>(record[3]);
                    if (counter <= 0) {
                        record[4] = static_cast<uint16_t>(-counter);
                    } else {
                        record[3] = 0;
                        record[4] = 0;
                    }
                }
            }
        }
    }

    interaction->SetCheckPassed(verdict);
    interaction->SetFlag4(actorObject->GetAttribute(kAttributeCheckFailed) != 0);
    interaction->SetVetoed(actorObject->GetAttribute(kAttributeCheckSecond) != 0);
    interaction->SetWord32(actorObject->GetAttribute(kAttributeCheckThird));
    interaction->SetWord34(actorObject->GetAttribute(kAttributeCheckFourth));
}

// ---- adapters ----

cEdithObjectTestSim *__fastcall cEdithObjectTestSimAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cEdithObjectTestSim();
}

void __fastcall cEdithObjectTestSimAdapters::Destruct(cEdithObjectTestSim *self, void *)
{
    [[msvc::forceinline_calls]] self->cEdithObjectTestSim::~cEdithObjectTestSim();
}

cEdithObjectTestSim *__fastcall cEdithObjectTestSimAdapters::DeletingDestructor(cEdithObjectTestSim *self, void *,
                                                                                  uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cEdithObjectTestSim::~cEdithObjectTestSim();
    if (flags & 1) ::operator delete(self, sizeof(cEdithObjectTestSim));
    return self;
}

bool __fastcall cEdithObjectTestSimAdapters::QueryInterface(cEdithObjectTestSim *self, void *, uint32_t iid, void **out)
{
    [[msvc::forceinline_calls]] return self->cEdithObjectTestSim::QueryInterface(iid, out);
}

uint8_t __fastcall cEdithObjectTestSimAdapters::Begin(cEdithObjectTestSim *self, void *, void *personInterface,
                                                      void *stackObject, uint32_t flagA, uint32_t flagB)
{
    [[msvc::forceinline_calls]] return self->cEdithObjectTestSim::Begin(personInterface, stackObject, flagA, flagB);
}

uint8_t __fastcall cEdithObjectTestSimAdapters::SetPerson(cEdithObjectTestSim *self, void *, void *personInterface,
                                                          uint32_t flagA, uint32_t flagB)
{
    [[msvc::forceinline_calls]] return self->cEdithObjectTestSim::SetPerson(personInterface, flagA, flagB);
}

void __fastcall cEdithObjectTestSimAdapters::AppendInteractions(cEdithObjectTestSim *self, void *, ServiceRefVector *list,
                                                                uint32_t functionMask, uint32_t stopAtFirst)
{
    [[msvc::forceinline_calls]] self->cEdithObjectTestSim::AppendInteractions(list, functionMask, stopAtFirst);
}

void __fastcall cEdithObjectTestSimAdapters::AppendDebugInteractions(cEdithObjectTestSim *self, void *, uint32_t flags,
                                                                     ServiceRefVector *list)
{
    [[msvc::forceinline_calls]] self->cEdithObjectTestSim::AppendDebugInteractions(flags, list);
}

void __fastcall cEdithObjectTestSimAdapters::RunCheckTree(cEdithObjectTestSim *self, void *, void *interaction,
                                                          uint32_t callMode, void *recorder, uint32_t runTree,
                                                          uint32_t extraArgument, uint32_t bypassVeto)
{
    [[msvc::forceinline_calls]] self->cEdithObjectTestSim::RunCheckTree(interaction, callMode, recorder, runTree,
                                                                        extraArgument, bypassVeto);
}
