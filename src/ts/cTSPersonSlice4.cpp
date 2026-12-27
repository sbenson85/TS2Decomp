// cTSPerson, primary (+0) and cTSTreeSim (+4) faces, slice 4: the simulation overrides of cTSObject's slots. They
// add the person's own steps to the class id, the phase tick, the footprint, naming, attaching to a lot, resetting
// and detaching, and keep the reaction stack (mReactions) in step with the tree stack as frames are pushed and popped.
// Facts from the disassembly of 1.18.0.187; RVAs are given at each declaration in ts/cTSPerson.h.
#include "ts/cTSPerson.h"
#include "game/vtable.h"
#include "gz/cIGZCOM.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/AttributeTable.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/cITSMotives.h"
#include "ifaces/cITSNeighborManager.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cITSRelationshipTable.h"
#include "ifaces/cTSBehavior.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSTreeSim.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/cRZCmdLine.h"
#include "rz/cRZString.h"
#include "simantics/PrimPerson.h"
#include "simantics/cTSInteraction.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSObjectFootprint.h"
#include "ts/cTSRoutingObjectAggregate.h"

#include <cstddef>
#include <cstdint>

namespace {

constexpr uint32_t kPersonClassId = 0x50455253; // 'PERS'

// Person Data indices (word index into mPersonData).
enum : uint32_t {
    kPersonDataSlotA = 0x15,          // cleared with the reaction stack; copied into 0x66
    kPersonDataNeighborId = 0x1f,     // the neighbour record the person belongs to
    kPersonDataKeptA = 0x20,          // the four words a reset keeps
    kPersonDataKeptB = 0x22,
    kPersonDataKeptC = 0x23,
    kPersonDataResetMarker = 0x2b,    // set to kResetMarker by a reset
    kPersonDataFlags44 = 0x44,        // bit 3: the person counts as having state flag 14
    kPersonDataFootprint = 0x49,      // the footprint is rebuilt when this changes
    kPersonDataSlotB = 0x50,          // cleared with the reaction stack; copied into 0x67
    kPersonDataCurveFlags = 0x54,     // bit 9: load the scoring curves from the global string table
    kPersonDataKeptD = 0x58,
    kPersonDataCopyA = 0x66,
    kPersonDataCopyB = 0x67,
    kPersonDataSelectedPending = 0x9d,
};

constexpr uint32_t kResetMarker = 0x26ac;
constexpr uint16_t kStateFlag14Bit = 8;
constexpr uint16_t kGlobalCurvesBit = 0x200;
constexpr uint32_t kCurveInstanceAttribute = 0x33;     // the attribute that names the object's own curve instance
constexpr int32_t kGlobalCurveInstance = 0x298;       // the global string table instance holding the shared curves
constexpr uint32_t kReactionCountAttribute = 0x3e;     // how many reaction records point at an object
constexpr uint32_t kTransientPhaseLimit = 50;          // below this phase stale use counters are dropped
constexpr int32_t kTransientObjectKind = 2;
constexpr uint32_t kStackObjectCancelledEvent = 4;

// The default motive weights a reset installs when all of them are 0, in the order they are written.
struct DefaultMotiveWeight {
    uint32_t field;
    int16_t value;
};
constexpr uint32_t kMotiveWeightFieldsChecked[] = {0x5d, 0x65, 0x5e, 0x5f, 0x62, 0x63, 0x61, 0x60, 0x64, 0x6a};
constexpr DefaultMotiveWeight kDefaultMotiveWeights[] = {
    {0x5d, -400}, {0x5f, -200}, {0x60, -200}, {0x61, -100}, {0x65, -100},
    {0x62, -50},  {0x63, -100}, {0x5e, -30},  {0x64, -30},  {0x6a, -30},
};

// The name the scoring-curve dump file starts with, by life stage: the game's file-name tokens, spelling included.
const char *LifeStageName(uint32_t lifeStage)
{
    switch (lifeStage) {
    case 0: return "Adult";
    case 1: return "Child";
    case 2: return "Toddler";
    case 3: return "Teen";
    case 4: return "Elder";
    case 5: return "AdultLargeDog";
    case 6: return "ElderLargeDog";
    case 7: return "AdultSmallDog";
    case 8: return "ElderSmallDog";
    case 9: return "AdultCat";
    case 10: return "ElderCat";
    case 11: return "Puppie";
    case 12: return "Kitten";
    case 13: return "Baby";
    default: return "Unknown";
    }
}

// Adds `delta` to the reacted-to object's count of reaction records that point at it.
void AdjustReactionCount(void *reactedTo, int delta)
{
    ifaces::cTSObject *const target = As<ifaces::cTSObject>(reactedTo);
    target->SetAttribute(kReactionCountAttribute,
                         static_cast<uint16_t>(target->GetAttribute(kReactionCountAttribute) + delta));
}

// Lets go of every interaction in `history`, clearing each one's object ids, then empties it.
void ClearHistory(RefCountedDeque &history)
{
    for (uint32_t i = 0; i < history.Size(); ++i) {
        const cRZAutoRefCount<cITSInteraction> entry(static_cast<cITSInteraction *>(*history.At(i)));
        entry->ClearObjectIds();
    }
    history.Clear();
}

// Clears an interaction slot: the interaction's object ids, then the slot's reference.
void DropInteraction(cRZAutoRefCount<cITSInteraction> &slot)
{
    if (!slot) return;
    slot->ClearObjectIds();
    slot = nullptr;
}

} // namespace

uint32_t cTSPerson::GetGZCLSID()
{
    return kPersonClassId;
}

uint32_t cTSPerson::SetLevel(uint32_t level)
{
    const int16_t current = As<ifaces::cTSObject>(this)->GetCategory();
    if (static_cast<int16_t>(level) != current) return cTSObject::SetLevel(level);
    return static_cast<uint32_t>(static_cast<int32_t>(current));
}

void *cTSPerson::GetFootprintRects(const float *position, const uint32_t *facingNotch)
{
    ifaces::cITSPerson *const face = As<ifaces::cITSPerson>(&mITS);
    if (face->GetPersonData(kPersonDataFootprint, 1) != mITS.mFootprintPersonData49) {
        mITS.mFootprintPersonData49 = face->GetPersonData(kPersonDataFootprint, 1);
        mBaseFootprintBuilt = 0;
    }
    return cTSObjectFootprintAdapters::GetFootprint(this, nullptr, position, facingNotch);
}

uint32_t cTSPerson::HasStateFlags14()
{
    if (mITS.mPersonData[kPersonDataFlags44] & kStateFlag14Bit) return 1;
    return cTSObject::HasStateFlags14();
}

uint32_t cTSPerson::NotifyObjectEventA()
{
    cRZAutoRefCount<cITSRoutingObjectAggregate> routing;
    if (As<ifaces::cTSObject>(this)->FindModelInterface(cTSRoutingObjectAggregate::kClassId,
                                                        cITSRoutingObjectAggregate::kIid, routing.AsPPVoid()))
        routing->UnidentifiedSlot3();
    return cTSObject::NotifyObjectEventA();
}

uint32_t cTSPerson::NotifyObjectEventB()
{
    cRZAutoRefCount<cITSRoutingObjectAggregate> routing;
    if (As<ifaces::cTSObject>(this)->FindModelInterface(cTSRoutingObjectAggregate::kClassId,
                                                        cITSRoutingObjectAggregate::kIid, routing.AsPPVoid()))
        routing->ClearRouteFlagsAgain();
    return cTSObject::NotifyObjectEventB();
}

void cTSPerson::GetNameInto(cIGZString *text, bool skipOwner)
{
    ifaces::cTSObject *const self = As<ifaces::cTSObject>(this);
    if (!skipOwner) {
        ifaces::cITSNeighborManager *const neighbors = mContext->GetNeighborManager();
        if (neighbors != nullptr) {
            const int16_t neighborId =
                static_cast<int16_t>(As<ifaces::cITSPerson>(&mITS)->GetPersonData(kPersonDataNeighborId, 1));
            void *const neighbor = neighbors->GetNeighbor(neighborId, 1);
            if (neighbor != nullptr) {
                As<cITSNeighbor>(neighbor)->BuildDisplayName(text);
                return;
            }
        }
    }
    self->GetObjectInfo()->GetNameInto(text);
}

void cTSPerson::UnidentifiedSlot335()
{
    if (mITS.mCurrentInteraction) mITS.mCurrentInteraction->CancelLinked(&mITS);
    for (uint32_t i = 0; i < mITS.mPendingQueue.Size(); ++i) {
        const cRZAutoRefCount<cITSInteraction> pending(static_cast<cITSInteraction *>(*mITS.mPendingQueue.At(i)));
        pending->CancelLinked(&mITS);
    }
}

void cTSPerson::OnDetach()
{
    As<ifaces::cTSObject>(this)->RemoveAggregateById(cTSRoutingObjectAggregate::kClassId);

    mITS.mCandidates.clear();
    mITS.mCandidateScores.clear();
    As<ifaces::cITSMotives>(&mITS.mSnapshotA)->SetPerson(nullptr);
    As<ifaces::cITSMotives>(&mITS.mSnapshotB)->SetPerson(nullptr);
    mITS.mRejected.clear();
    mITS.mRejectedScores.clear();
    As<ifaces::cITSMotives>(&mITS.mSnapshotC)->SetPerson(nullptr);
    As<ifaces::cITSMotives>(&mITS.mSnapshotD)->SetPerson(nullptr);
    mITS.mRecentActions.clear();
    mITS.mPending.Clear();
    mITS.mChoices.clear();
    mITS.mChosen = nullptr;

    if (mITS.mMotives) {
        mITS.mMotives->SetPerson(nullptr);
        mITS.mMotives = nullptr;
    }
    cITSMotiveEffects *const effects = &mITS.mMotiveEffects;
    effects->DetachPerson();
    As<PrimPersonObject>(this)->ClearActionQueue();

    DropInteraction(mITS.mCurrentInteraction);
    DropInteraction(mITS.mPreviousInteraction);
    DropInteraction(mITS.mSelectedInteraction);

    while (mITS.mPendingQueue.Size() != 0) CancelFrontPending();
    mITS.mPendingQueue.Clear();
    while (mITS.mActionQueue.Size() != 0) CancelFrontAction();
    mITS.mActionQueue.Clear();
    ClearHistory(mITS.mHistory);

    mITS.mReactions.clear();
    if (mITS.mMotiveIncs.mFirst != mITS.mMotiveIncs.mLast) mITS.mMotiveIncs.mLast = mITS.mMotiveIncs.mFirst;
    mITS.mUnidentified5BC.clear();
}

// Takes the front interaction off `queue`, ends its linked chain, tells the object it was stacked on that it was
// cancelled and clears its object ids. The person's pending and action queues share this body.
static void CancelFront(cTSPerson *person, RefCountedDeque &queue)
{
    if (queue.Size() == 0) return;
    const cRZAutoRefCount<cITSInteraction> front(static_cast<cITSInteraction *>(queue.Front()));
    queue.PopFront();
    if (!front) return;
    void *const stackObject = front->GetStackObject();
    front->CancelLinked(&person->mITS);
    if (stackObject != nullptr) {
        const uint16_t personId = As<ifaces::cTSObject>(person)->GetObjectId();
        As<ifaces::cTSObject>(stackObject)->NotifyObjectEvent(kStackObjectCancelledEvent, personId, nullptr, 0, 0);
    }
    front->ClearObjectIds();
}

void cTSPerson::CancelFrontPending()
{
    CancelFront(this, mITS.mPendingQueue);
}

void cTSPerson::CancelFrontAction()
{
    CancelFront(this, mITS.mActionQueue);
}

bool cTSPerson::ShouldSkipReset(uint32_t)
{
    ifaces::cITSPerson *const face = As<ifaces::cITSPerson>(&mITS);
    const uint16_t keptB = face->GetPersonData(kPersonDataKeptB, 1);
    const uint16_t keptA = face->GetPersonData(kPersonDataKeptA, 1);
    const uint16_t keptC = face->GetPersonData(kPersonDataKeptC, 1);
    const uint16_t keptD = face->GetPersonData(kPersonDataKeptD, 1);
    for (uint32_t field = 0; field < cTSPersonITS::kPersonDataCount; ++field) face->SetPersonData(field, 0, 1);
    face->SetPersonData(kPersonDataKeptB, keptB, 1);
    face->SetPersonData(kPersonDataKeptA, keptA, 1);
    face->SetPersonData(kPersonDataKeptC, keptC, 1);
    face->SetPersonData(kPersonDataKeptD, keptD, 1);

    bool weightsUnset = true;
    for (const uint32_t field : kMotiveWeightFieldsChecked) {
        if (face->GetPersonData(field, 1) != 0) {
            weightsUnset = false;
            break;
        }
    }
    if (weightsUnset) {
        // The negative weights are handed over sign-extended to 32 bits.
        for (const DefaultMotiveWeight &weight : kDefaultMotiveWeights)
            face->SetPersonData(weight.field, static_cast<uint32_t>(weight.value), 1);
    }
    face->SetPersonData(kPersonDataResetMarker, kResetMarker, 1);

    mContext->GetNeighborhood()->CopyNeighborToPerson(face);
    LoadMotiveCurves();
    mITS.mUnidentified33C = 1;
    mITS.mUnidentified33D = 1;
    return false;
}

void cTSPerson::OnPhaseAdvance(uint32_t phase)
{
    ifaces::cTSObject *const self = As<ifaces::cTSObject>(this);
    mContext->GetNeighborhood()->CopyNeighborToPerson(As<ifaces::cITSPerson>(&mITS));

    ifaces::GscObjectTable *const table = mContext->GetObjectTable();
    void *const transientSelector = mContext->GetObjectDefTable()->GetTransientPersonSelector();
    if (self->GetObjectInfo() == transientSelector) {
        As<ifaces::GscObjectTable>(self->GetObjectModule())->TryQueuedActionsWith(self);
        self->TryStartQueuedAction(nullptr, 0);
        ifaces::GscObjectTable *const module = As<ifaces::GscObjectTable>(self->GetObjectModule());
        const uint32_t id = self->GetObjectId();
        module->DeleteObjectDeferred(static_cast<uint16_t>(id), 1);
    }

    if (static_cast<int32_t>(phase) < static_cast<int32_t>(kTransientPhaseLimit)) {
        // Drops every use counter that names a transient object, starting the walk again after each removal.
        bool removed;
        do {
            removed = false;
            // The use counters are asked for afresh at every step, as the original does.
            int32_t count =
                static_cast<int32_t>(As<ifaces::cITSRelationshipTable>(self->GetUseCounters())->GetPersonCount());
            uint32_t id = As<ifaces::cITSRelationshipTable>(self->GetUseCounters())->GetFirstPerson();
            for (; count > 0; --count) {
                void *const object = table->FindObject(static_cast<int32_t>(id));
                if (object != nullptr && As<ifaces::cTSObject>(object)->ObjectKind() == kTransientObjectKind) {
                    As<ifaces::cITSRelationshipTable>(self->GetUseCounters())->RemovePerson(id);
                    removed = true;
                    break;
                }
                id = As<ifaces::cITSRelationshipTable>(self->GetUseCounters())->GetNextPerson(id);
            }
        } while (removed);
    }

    LoadMotiveCurves();
    mITS.mUnidentified33C = 1;
    mITS.mUnidentified33D = 1;
}

void cTSPerson::UnidentifiedSlot341()
{
    mContext->GetNeighborhood()->CopyPersonToNeighbor(As<ifaces::cITSPerson>(&mITS));
}

void cTSPerson::UnidentifiedSlot345(cTSObject *object, uint32_t setsGroupObject)
{
    // The record takes its reference to the object before the frame count is asked for.
    cTSPersonObjectRecord record(As<cIGZUnknown>(object), 0, static_cast<uint8_t>(setsGroupObject) != 0);
    record.mFrame = static_cast<int16_t>(As<ifaces::cTSTreeSim>(static_cast<cEdithObject *>(this))->GetFrameCount());
    if (record.mSetsGroupObject) {
        // Unchecked, as in the original (it takes +0x2d4, else +0x2cc, and calls through it): a simulated person always
        // has a current interaction; only OnDetach, the teardown path, clears it.
        cITSInteraction *const target =
            mITS.mSelectedInteraction ? mITS.mSelectedInteraction.Get() : mITS.mCurrentInteraction.Get();
        target->SetGroupObject(object);
        target->SetParameters(0, 0);
    }
    mITS.mReactions.push_back(record);
    AdjustReactionCount(object, 1);
}

void cTSPerson::LoadMotiveCurves()
{
    ifaces::cTSObject *const self = As<ifaces::cTSObject>(this);
    ifaces::cITSPerson *const face = As<ifaces::cITSPerson>(&mITS);
    cITSMotiveCurveSet *const curves = &mITS.mMotiveEffects;

    const int32_t instance = static_cast<int32_t>(self->GetAttributeTable()->GetFlags(kCurveInstanceAttribute));
    if (face->GetPersonData(kPersonDataCurveFlags, 1) & kGlobalCurvesBit)
        curves->LoadFromGlobalStringTable(kGlobalCurveInstance);
    else if (instance != 0)
        curves->LoadFromObject(As<ifaces::cTSBehavior>(self->GetTreeOwner())->GetPrivateSource(), instance);
    else
        curves->LoadForAgeCategory(static_cast<int32_t>(face->GetLifeStage()));

    // With testing cheats on, -dumpCurves writes the curves to "<life stage>EffectWeights.txt".
    cIGZCmdLine *const cmdLine = RZFramework()->CommandLine();
    bool dump = false;
    if (TSGlobals()->TestingCheatsEnabled()) {
        const cRZString switchName("dumpCurves");
        dump = cmdLine->IsSwitchPresent(switchName);
    }
    if (dump) {
        cRZString fileName(LifeStageName(face->GetLifeStage()));
        fileName += "EffectWeights.txt";
        curves->DumpToFile(fileName.ToChar());
    }
}

uint8_t cTSPerson::RunToCompletion(uint32_t actor, uint32_t reportSuccess, uint32_t announceStart)
{
    As<ifaces::cITSPerson>(&mITS)->UpdateUnidentified2EC(true);
    return cTSObject::RunToCompletion(actor, reportSuccess, announceStart);
}

void cTSPerson::OnFramePopped()
{
    cTSPersonITS &its = mITS;
    ifaces::cITSPerson *const face = As<ifaces::cITSPerson>(&its);
    std::vector<cTSPersonObjectRecord> &reactions = its.mReactions;

    // Pops the reaction pushed by the frame just popped (one deeper than the stack is now), or a stale one left above
    // it. Leaving a reaction that sets the group object hands the group back to every such reaction still below.
    const int16_t frame = static_cast<int16_t>(As<ifaces::cTSTreeSim>(static_cast<cEdithObject *>(this))->GetFrameCount());
    if (reactions.empty()) return;
    const cTSPersonObjectRecord &back = reactions.back();
    if (frame == back.mFrame - 1) {
        AdjustReactionCount(back.mObject, -1);
        for (const cTSPersonObjectRecord &record : reactions) {
            if (!record.mSetsGroupObject) continue;
            cITSInteraction *const target =
                its.mSelectedInteraction ? its.mSelectedInteraction.Get() : its.mCurrentInteraction.Get();
            target->SetGroupObject(record.mObject);
        }
        reactions.pop_back();
    } else if (frame < back.mFrame) {
        AdjustReactionCount(back.mObject, -1);
        reactions.pop_back();
    }

    // The selected interaction ends when the stack is back where it started.
    if (its.mSelectedInteraction && reactions.size() == its.mReactionCountSelected) {
        its.mSelectedInteraction = nullptr;
        face->SetPersonData(kPersonDataSelectedPending, 0, 1);
        its.mReactionCountSelected = 0;
        face->SetPersonData(kPersonDataCopyA, face->GetPersonData(kPersonDataSlotA, 1), 1);
        face->SetPersonData(kPersonDataCopyB, face->GetPersonData(kPersonDataSlotB, 1), 1);
    }

    // So does the current one; the next interaction starts in its place.
    if (!reactions.empty() && reactions.size() != static_cast<uint32_t>(its.mReactionCountCurrent - 1)) return;
    cRZAutoRefCount<cITSInteraction> fresh;
    GZCOM()->GetClassObject(cTSInteraction::kClassId, cTSInteraction::kInterfaceId, fresh.AsPPVoid());
    fresh->SetGroupObject(nullptr);
    fresh->SetFlag4(true);
    // Called unchecked and only then tested for null, as in the original: a simulated person reaching here always has a
    // current interaction (only OnDetach, the teardown path, clears it), so the test is the original's own guard.
    its.mCurrentInteraction->CancelLinked(&its);

    if (!its.mCurrentInteraction || !its.mCurrentInteraction->IsDefault()) {
        // The history is asked first: the pending front is only consulted when there is something to resume.
        if (its.mHistory.Size() != 0 &&
            !(its.mPendingQueue.Size() != 0 &&
              static_cast<cITSInteraction *>(its.mPendingQueue.Front())->GetFlag1())) {
            // Resumes the last interaction the person left; the counters stay as they are.
            const cRZAutoRefCount<cITSInteraction> resumed(static_cast<cITSInteraction *>(its.mHistory.Back()));
            its.mHistory.PopBack();
            As<PrimPersonObject>(this)->StartInteraction(resumed.Get());
            return;
        }
        As<PrimPersonObject>(this)->StartInteraction(fresh.Get());
    } else {
        its.mCurrentInteraction = fresh;
        its.mCurrentInteraction->SetLinkNext(its.mCurrentInteraction->AssignLinkId());
        ClearHistory(its.mHistory);
    }

    its.mReactionCountCurrent = 1;
    face->SetPersonData(kPersonDataSlotA, 0, 1);
    face->SetPersonData(kPersonDataCopyA, 0, 1);
    face->SetPersonData(kPersonDataCopyB, 0, 1);
    face->SetPersonData(kPersonDataSlotB, 0, 1);
}
