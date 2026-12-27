// cTSWantSimulator: the update, which gives the queued sims new wants and fears one after another, a step at a time.
//   0x4880b0 RunUpdate           one step: begin, gather (time-sliced), score, choose, finish
//   0x4921e0 AgeUnusedMemories   drops the memories no unfinished want chain needs any more
// Library functions, called only as such: 0x498c80 (std::map::find), 0x472800 and 0x486050 (std::map::operator[]).
#include "ts/cTSWantSimulator.h"

#include "game/vtable.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZMessageServer2.h"
#include "ifaces/cITSPerson.h"
#include "rz/RZMessageServer.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZMessage2Standard.h"
#include "ts/cTSWantDefinition.h"
#include "ts/cTSWantInstance.h"
#include "ts/cTSWantTreeManager.h"

#include <cstdint>
#include <map>
#include <set>

namespace {

// How urgent an update is (mPendingPriority).
enum UpdatePriority : uint32_t {
    kReplaceAllSilently = 0, // every slot that is not locked is filled anew; one message without a slot
    kReplaceAll = 1,
    kReplaceFears = 2,       // only the fears are; a higher number fills empty slots only
};

constexpr uint32_t kMessageWantsChanged = 0x2d2fa4e6; // about a person; data 1: the want slot, data 2: the fear slot
using MessageRef = cRZAutoRefCount<cRZMessage2Standard>;

MessageRef NewWantsChangedMessage(void *person)
{
    MessageRef message(new cRZMessage2Standard);
    message->SetType(kMessageWantsChanged);
    message->SetIGZUnknown(As<cIGZUnknown>(person));
    return message;
}

void Post(const MessageRef &message)
{
    As<ifaces::cIGZMessageServer2>(GetCachedMessageServer())->MessagePost(message.Get(), false);
}

// Whether a slot shows something else than before the update. An empty slot always counts as changed.
bool IsSlotChanged(const WantRefList &before, const WantRefList &now, uint32_t slot)
{
    if (slot >= before.Size()) return true;
    cITSWantInstance *const old = before.At(slot);
    cITSWantInstance *const want = now.At(slot);
    if (!old || !want || old->HasId() || !want->Equals(old)) return true;
    return want->GetScore() != old->GetScore() || want->GetInfluence() != old->GetInfluence();
}

void *SelectedPerson() { return TSGlobals()->GetObjectTable()->GetSelectedPerson(); }

} // namespace

// 0x4880b0.
void cTSWantSimulator::RunUpdate(uint32_t budgetMs, int16_t simId)
{
    switch (mUpdateState) {
    case kUpdateIdle:
        BeginUpdate(simId);
        break;
    case kUpdateGathering:
        EnsureCurrentStore();
        if (GatherCandidates(budgetMs)) mUpdateState = kUpdateScoring;
        break;
    case kUpdateScoring:
        EnsureCurrentStore();
        ScoreCandidates(&mUpdateContext, &mCandidates);
        mUpdateState = kUpdateChoosing;
        break;
    case kUpdateChoosing:
        EnsureCurrentStore();
        ChooseUpdatedWants();
        mUpdateState = kUpdateFinishing;
        break;
    case kUpdateFinishing:
        FinishUpdate();
        break;
    }
}

// Takes a sim out of the queue and prepares its update.
void cTSWantSimulator::BeginUpdate(int16_t simId)
{
    if (mPendingSims.empty()) return;
    auto next = mPendingSims.end();
    if (simId != 0) {
        next = mPendingSims.find(simId);
        if (next == mPendingSims.end()) return;
    } else if (ifaces::cITSPerson *const selected = TSGlobals()->GetObjectTable()->GetSelectedPerson()) {
        next = mPendingSims.find(static_cast<int16_t>(selected->GetSimRow()));
    }
    if (next == mPendingSims.end()) next = mPendingSims.begin();
    const auto [sim, priority] = *next;
    mPendingSims.erase(next);
    mPendingPriority = static_cast<uint32_t>(priority);

    mUpdateState = kUpdateGathering;
    mUpdateContext = WantSimContext(sim);
    mCurrentStore = GetMemoryStore(sim);
    mUpdateClock = static_cast<uint32_t>(mCurrentStore->AdvanceToTick());
    mPreviousWants = mMap50[sim];
    mPreviousFears = mMap58[sim];
    mCandidates.Clear();
    mNextTree = As<cITSWantTreeManager>(mDefinitions.object)->GetTrees()->begin();
    mRefMap98.clear();
    mOpenChainLinks.clear();
    // Never so in the game: GetMemoryStore has just made the store when there was none.
    if (!mUpdateContext.person && !mMemoryStores.contains(sim)) RestoreSimWants(static_cast<uint16_t>(sim));
}

// The store may have been deleted between two steps (ResetMemories, Shutdown).
void cTSWantSimulator::EnsureCurrentStore()
{
    if (!mCurrentStore) mCurrentStore = GetMemoryStore(mUpdateContext.simId);
}

void cTSWantSimulator::ChooseUpdatedWants()
{
    const int16_t simId = mUpdateContext.simId;
    const bool replaceWants = mPendingPriority <= kReplaceAll;
    const bool replaceFears = mPendingPriority <= kReplaceFears;
    ChooseWants(&mUpdateContext, &mCandidates, &mWants[simId], &mFears[simId], replaceWants, replaceFears, true);
    if (!mLifetimeWants[simId].object) ChooseLifetimeWant(&mUpdateContext, 1, 1);
}

// Tells the user interface what changed for a live sim, and leaves the simulator idle.
void cTSWantSimulator::FinishUpdate()
{
    const int16_t simId = mUpdateContext.simId;
    if (mUpdateContext.person) {
        if (mPendingPriority == kReplaceAllSilently) {
            Post(NewWantsChangedMessage(mUpdateContext.person));
        } else {
            const WantRefList &wants = mWants[simId];
            for (uint32_t slot = 0; slot < wants.Size(); ++slot) {
                if (!IsSlotChanged(mPreviousWants, wants, slot)) continue;
                const MessageRef message = NewWantsChangedMessage(mUpdateContext.person);
                message->SetData1(slot);
                Post(message);
            }
            const WantRefList &fears = mFears[simId];
            for (uint32_t slot = 0; slot < fears.Size(); ++slot) {
                if (!IsSlotChanged(mPreviousFears, fears, slot)) continue;
                const MessageRef message = NewWantsChangedMessage(mUpdateContext.person);
                message->SetData2(slot);
                Post(message);
            }
        }
        if (mDebugOptions.keepDumpOptions && mUpdateContext.person == SelectedPerson()) {
            mUpdateState = kUpdateIdle; // the dump runs the queued updates first
            mCandidates.Clear();
            DumpScoredWants(simId, mDebugOptions.dumpWithMemories, mDebugOptions.dumpPlainName, 1);
        }
    }
    if (mDebugOptions.agesMemories) AgeUnusedMemories(simId);
    mUpdateState = kUpdateIdle;
    mCandidates.Clear();
    mUpdateContext.simId = 0;
}

// The memories the open want chains are made of. Of the links open at one tree node only the latest about each subject
// counts, with the links before it.
void cTSWantSimulator::CollectChainMemories(std::set<const cITSWantInstance *> *out)
{
    for (const auto &[node, links] : mOpenChainLinks) {
        std::map<int32_t, cITSWantInstance *> latest; // by the parameter's value
        for (uint32_t i = 0; i < links.Size(); ++i) {
            cITSWantInstance *const link = links.At(i);
            cITSWantInstance *&known = latest[static_cast<int32_t>(link->GetParam()->value)];
            if (!known || static_cast<int32_t>(link->GetId()) >= static_cast<int32_t>(known->GetId())) known = link;
        }
        for (const auto &[subject, last] : latest) {
            for (cITSWantInstance *link = last; link; link = link->GetParentInstance()) {
                link->AddRef();
                const WantRef key(link); // releases it
                const auto source = mRefMap98.find(key);
                if (source != mRefMap98.end()) out->insert(static_cast<const cITSWantInstance *>(source->second.object));
            }
        }
    }
}

// 0x4921e0: a memory is unused when no open chain has it, unless it is the default memory or its want has a level. Such a
// memory is marked "fulfilled" after one update and becomes transient (not written with the sim) after the next; one that is
// used again loses the mark.
void cTSWantSimulator::AgeUnusedMemories(int16_t simId)
{
    std::set<const cITSWantInstance *> used;
    CollectChainMemories(&used);

    MemoryList memories;
    GetMemoryStore(simId)->CollectMemories(&memories, false);
    for (MemoryNode *it = memories.head->next; it != memories.head; it = it->next) {
        cITSWantInstance *const memory = As<cITSWantInstance>(it->memory);
        const bool isUnused = memory->GetGuid() != kDefaultMemoryGuid && memory->GetDefinition()->GetLevel() == 0 &&
                              !used.contains(memory);
        const bool isMarked = memory->IsFulfilled();
        if (isUnused && isMarked) memory->SetTransient(true);
        else if (isUnused != isMarked) memory->SetFulfilled(isUnused);
    }
}
