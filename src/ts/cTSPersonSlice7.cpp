// cTSPerson, slice 7 (lane 261221k): cTSPerson::OnRunFinished (slot 343, 0x51e320),
// cTSPerson::UpdateMoodFromInventory (0x523970), ActionMotiveSnapshot::ActionMotiveSnapshot (0x5266e0),
// ActionStatsRecord::~ActionStatsRecord (0x526930), ActionStatsTracker::FindOrCreatePersonState (0x526c90),
// and ActionStatsTracker::RecordPersonAction (0x5275c0).
// Facts from the disassembly of 1.18.0.187; RVAs are given at each declaration in ts/cTSPerson.h.
#include "ts/cTSPerson.h"

#include "game/vtable.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/cIGZMessageServer2.h"
#include "ifaces/cITSMotives.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSInteraction.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSPerson.h"
#include "ifaces/cTSTreeSim.h"
#include "rz/RZMessageServer.h"
#include "rz/cRZMessage2Standard.h"
#include "simantics/cTSInteraction.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSInventory.h"
#include "ts/cTSInventoryToken.h"
#include "ts/cTSLearnedBehavior.h"
#include "ts/cTSMotiveEffects.h"
#include "ts/cTSRoutingObjectAggregate.h"
#include "ts/cTSSimulator.h"

#include <cstdint>
#include <cstring>
#include <utility>

namespace {

constexpr uint32_t kMotiveUpdateIntervalTicks = 60u;
constexpr int32_t kPruneTokenThreshold = 1000;
constexpr int32_t kPruneRemainingFloor = 100;
constexpr int16_t kMinMoodTokenProperties = 12;
constexpr uint16_t kTokenFlagActive = 1u;
constexpr uint16_t kTokenFlagMood = 2u;
constexpr uint16_t kTokenFlagMarkedForRemoval = 4u;
constexpr uint32_t kMoodInventoryUpdatedMessage = 0xea990d2u;
constexpr uint16_t kWaitOpcode6A = 0x6au;

constexpr uint32_t kSnapshotMotiveIndices[9] = {3u, 5u, 6u, 7u, 8u, 9u, 13u, 14u, 15u};

// Queries the stack object's master GUID, object id, and interaction index from `interaction`.
void ReadInteractionKey(ifaces::cTSInteraction *interaction, uint32_t &outGuid, uint16_t &outObjectId,
                        int32_t &outInteractionIndex)
{
    outGuid = 0;
    outObjectId = 0;
    outInteractionIndex = -1;
    ifaces::cTSObject *const stackObj = interaction->GetStackObject();
    if (!stackObj) return;
    outGuid = stackObj->GetObjectInfo()->GetLinkedInfo()->GetDataId();
    outObjectId = stackObj->GetObjectId();
    outInteractionIndex = interaction->GetInteractionId();
}

} // namespace

// ---- cTSPerson::OnRunFinished (slot 343, 0x51e320) ----

void cTSPerson::OnRunFinished(uint32_t tick, uint32_t succeeded)
{
    mITS.mVisibleDirty = 1;
    if ((succeeded & 0xffu) != 0) {
        ifaces::cITSPerson *const personFace = As<ifaces::cITSPerson>(&mITS);

        const int32_t currentTick = static_cast<int32_t>(tick);
        const int32_t nextMotiveTick =
            static_cast<int32_t>(static_cast<uint32_t>(mITS.mLastMotiveUpdateTick) + kMotiveUpdateIntervalTicks);
        if (currentTick >= nextMotiveTick) {
            mITS.mLastMotiveUpdateTick = currentTick;
            if (personFace->GetPersonData(cTSPersonITS::kPersonData1D, 1) == 0) {
                mITS.mMotives->Update();
                UpdateMoodFromInventory(false, true);
            }
        }

        const uint16_t counter = personFace->GetPersonData(cTSPersonITS::kPersonData1B, 1);
        personFace->SetPersonData(cTSPersonITS::kPersonData1B, static_cast<uint16_t>(counter + 1u), 1);

        if (static_cast<int16_t>(personFace->GetPersonData(cTSPersonITS::kPersonData1D, 1)) < 2) {
            for (MotiveInc *it = mITS.mMotiveIncs.mFirst; it != mITS.mMotiveIncs.mLast; ++it) {
                auto *const motivePtr = static_cast<float *>(
                    personFace->GetAutonomyScoreTable(static_cast<uint32_t>(static_cast<int32_t>(it->mMotive))));
                const float rate = it->mRate;
                const float target = it->mTarget;
                const float cur = *motivePtr;
                // 0x51e3d4: comiss 0.0f, rate; jbe positive — unordered (NaN) rate sets CF=1/ZF=1 and takes the
                // positive branch, matching `rate < 0.0f` being false for NaN (not Ghidra's inverted `0.0 <= rate`).
                if (rate < 0.0f) {
                    if (cur > target) {
                        const float next = cur + rate;
                        *motivePtr = (target > next) ? target : next;
                    }
                } else {
                    if (target > cur) {
                        const float next = cur + rate;
                        *motivePtr = (next > target) ? target : next;
                    }
                }
            }
        }

        mITS.mLearnedBehaviors->TickTargetCooldown();

        if (personFace->GetPersonData(cTSPersonITS::kPersonData01, 1) != 0) {
            personFace->SetPersonData(cTSPersonITS::kPersonData01, 0, 1);
        }

        ActionStatsTracker &tracker = ActionStats();
        if (tracker.mEnabled != 0) {
            tracker.RecordPersonAction(personFace);
        }
    }

    ifaces::cTSPerson *const selfPerson = As<ifaces::cTSPerson>(this);
    selfPerson->UpdateClosePeople();
    selfPerson->UpdateVisiblePeople();

    if (mInitialized != 0 &&
        (mITS.mKnownInfluenceLevel != mITS.mPersonData[cTSPersonITS::kPersonInfluenceLevel] ||
         mITS.mKnownInfluence != mITS.mPersonData[cTSPersonITS::kPersonInfluence])) {
        mITS.mKnownInfluence = mITS.mPersonData[cTSPersonITS::kPersonInfluence];
        mITS.mKnownInfluenceLevel = mITS.mPersonData[cTSPersonITS::kPersonInfluenceLevel];
        selfPerson->NotifyWantFearService();
    }
}

// ---- cTSPerson::UpdateMoodFromInventory (0x523970) ----

void cTSPerson::UpdateMoodFromInventory(bool tickTokens, bool sendMessage)
{
    ifaces::cITSPerson *const personFace = As<ifaces::cITSPerson>(&mITS);
    cRZAutoRefCount<cITSInventory> inventory(As<cITSInventory>(personFace->GetSimInventory()));
    if (!inventory) return;

    if (!tickTokens) {
        if (!inventory->AreTokensDirty() && mITS.mInventoryMoodUpdated != 0) return;
    } else if (inventory->TokenCount() > kPruneTokenThreshold) {
        cRZAutoRefCount<cITSInventory> pruneInv(As<cITSInventory>(personFace->GetSimInventory()));
        if (pruneInv) {
            int32_t remaining = pruneInv->TokenCount();
            bool anyMarked = false;
            cITSInventory::Iterator it = pruneInv->TokensBegin();
            const cITSInventory::Iterator end = pruneInv->TokensEnd();
            if (it != end) {
                for (; it != end; ++it) {
                    cITSInventoryToken *const token = it->Get();
                    --remaining;
                    if (remaining < kPruneRemainingFloor) break;
                    if (!token) continue;
                    if (static_cast<int16_t>(token->GetPropertyCount()) < kMinMoodTokenProperties) continue;
                    const uint16_t flags = token->GetFlags();
                    if ((flags & kTokenFlagMood) != 0 && (flags & kTokenFlagActive) == 0) {
                        const uint16_t currentVal = token->GetProperty(10);
                        const uint16_t targetVal = token->GetProperty(8);
                        if (currentVal == targetVal) {
                            token->AddFlags(kTokenFlagMarkedForRemoval);
                            anyMarked = true;
                        }
                    }
                }
                if (anyMarked) {
                    pruneInv->PurgeMarkedTokens();
                }
            }
        }
    }

    mITS.mInventoryMoodUpdated = 1;
    inventory->SetTokensDirty(false);
    mITS.mUnidentified5BC.clear();

    cITSInventory::Iterator it = inventory->TokensBegin();
    const cITSInventory::Iterator end = inventory->TokensEnd();
    for (; it != end; ++it) {
        cITSInventoryToken *const token = it->Get();
        if (!token) continue;
        if ((token->GetFlags() & kTokenFlagMood) == 0) continue;
        if (static_cast<int16_t>(token->GetPropertyCount()) < kMinMoodTokenProperties) continue;

        if (tickTokens) {
            const int32_t rawStep = static_cast<int16_t>(token->GetProperty(9));
            const int32_t step = rawStep < 0 ? -rawStep : rawStep;
            if (step != 0) {
                const int32_t currentVal = static_cast<int16_t>(token->GetProperty(10));
                const int32_t boundA = static_cast<int16_t>(token->GetProperty(7));
                const int32_t boundB = static_cast<int16_t>(token->GetProperty(8));
                int32_t nextVal;
                if (boundB < boundA) {
                    nextVal = currentVal - step;
                    if (nextVal < boundB) nextVal = boundB;
                    if (nextVal > boundA) nextVal = boundA;
                } else {
                    nextVal = currentVal + step;
                    if (nextVal < boundA) nextVal = boundA;
                    if (nextVal > boundB) nextVal = boundB;
                }
                token->SetProperty(10, static_cast<int16_t>(nextVal));
            }
        }

        if ((token->GetFlags() & kTokenFlagActive) != 0) {
            MoodEntry entry;
            entry.mUnidentified00 = token->GetGuid();
            entry.mUnidentified08 = static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(token->GetProperty(0))));
            entry.mScore = static_cast<int32_t>(static_cast<int16_t>(token->GetProperty(10)));
            entry.mBonus = static_cast<int32_t>(static_cast<int16_t>(token->GetProperty(7)));
            entry.mUnidentified14 = static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(token->GetProperty(8))));
            entry.mMask = static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(token->GetProperty(11))));
            const uint32_t highWord = static_cast<uint32_t>(token->GetProperty(6)) << 16;
            const uint32_t lowWord = static_cast<uint32_t>(token->GetProperty(5));
            entry.mUnidentified04 = highWord | lowWord;
            mITS.mUnidentified5BC.push_back(entry);
        }
    }

    UpdateMoodFromEntries();

    if (sendMessage && GetCachedMessageServer() != nullptr) {
        cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard());
        if (message) {
            message->SetType(kMoodInventoryUpdatedMessage);
            const uint32_t simGuid = personFace->GetSimObject()->GetObjectInfo()->GetDataId();
            message->SetData1(simGuid);
            As<ifaces::cIGZMessageServer2>(GetCachedMessageServer())->MessagePost(message.Get(), false);
        }
    }
}

// ---- ActionMotiveSnapshot::ActionMotiveSnapshot (0x5266e0) ----

ActionMotiveSnapshot::ActionMotiveSnapshot(ifaces::cITSPerson *person)
{
    if (!person) {
        mSimGuid = 0;
        for (float &m : mMotives) m = 0.0f;
        mMotive0 = 0.0f;
        mMotive1 = 0.0f;
        mPersonDataA0 = 0;
        return;
    }

    mSimGuid = person->GetSimObject()->GetObjectInfo()->GetDataId();
    mPersonDataA0 = static_cast<int16_t>(person->GetPersonData(cTSPersonITS::kPersonDataA0, 1));
    ifaces::cITSMotives *const motives = As<cITSPersonMotivesView>(person)->GetMotives();
    for (size_t i = 0; i < 9; ++i) {
        mMotives[i] = motives->GetMotive(kSnapshotMotiveIndices[i]);
    }
    mMotive0 = motives->GetMotive(0);
    mMotive1 = motives->GetMotive(1);
}

// ---- ActionStatsRecord::~ActionStatsRecord (0x526930) ----

ActionStatsRecord::~ActionStatsRecord() {}

// ---- ActionStatsTracker::FindOrCreatePersonState (0x526c90) ----

PersonActionState *ActionStatsTracker::FindOrCreatePersonState(ifaces::cITSPerson *person)
{
    for (PersonActionState &state : mPersonStates) {
        uint32_t simGuid = 0;
        uint16_t simObjectId = 0;
        if (person) {
            simGuid = person->GetSimObject()->GetObjectInfo()->GetDataId();
            simObjectId = person->GetSimObject()->GetObjectId();
        }
        if (simGuid == state.mSimGuid && simObjectId == state.mSimObjectId) {
            return &state;
        }
    }

    PersonActionState fresh{};
    fresh.mSimGuid = person->GetSimObject()->GetObjectInfo()->GetDataId();
    fresh.mSimObjectId = person->GetSimObject()->GetObjectId();
    fresh.mObjectGuid = 0xffffffffu;
    fresh.mObjectId = 0;
    fresh.mInteractionIndex = -1;
    std::memcpy(fresh.mPersonData, person->GetPersonDataTable(), sizeof(fresh.mPersonData));
    mPersonStates.push_back(fresh);
    return &mPersonStates.back();
}

// ---- ActionStatsTracker::RecordPersonAction (0x5275c0) ----

void ActionStatsTracker::RecordPersonAction(ifaces::cITSPerson *person)
{
    if (mEnabled == 0) return;

    PersonActionState *const state = FindOrCreatePersonState(person);
    if (!state) return;

    ifaces::cTSInteraction *const current = person->GetCurrentInteraction();
    uint32_t curObjGuid = 0;
    uint16_t curObjId = 0;
    int32_t curInteractionIdx = -1;
    ReadInteractionKey(current, curObjGuid, curObjId, curInteractionIdx);

    if (curObjGuid != state->mObjectGuid || curObjId != state->mObjectId ||
        curInteractionIdx != state->mInteractionIndex) {
        ActionStatsRecord *record = nullptr;
        for (ActionStatsRecord &entry : mRecords) {
            if (state->mObjectGuid == entry.mObjectGuid &&
                static_cast<uint32_t>(state->mInteractionIndex) == entry.mInteractionIndex) {
                record = &entry;
                break;
            }
        }
        if (!record) {
            ActionStatsSource source{};
            source.mUnidentified00 = state->mSimGuid;
            source.mUnidentified04 = state->mSimObjectId;
            source.mObjectGuid = state->mObjectGuid;
            source.mUnidentified0C = state->mObjectId;
            source.mInteractionIndex = static_cast<uint32_t>(state->mInteractionIndex);
            mRecords.push_back(ActionStatsRecord(&source));
            record = &mRecords.back();
        }

        if (record->mObjectGuid == 0) {
            state->mSample.mBranchFlag = 1;
        } else {
            ifaces::cTSInteraction *const prev = person->GetPreviousInteraction();
            state->mSample.mBranchFlag = static_cast<uint8_t>(As<cITSInteraction>(prev)->GetBranchFlag());
        }

        const ActionMotiveSnapshot endSnap(person);
        if (mRecordDeltas != 0) {
            for (size_t i = 0; i < 9; ++i) {
                state->mSample.mSnapshot.mMotives[i] = endSnap.mMotives[i] - state->mSample.mSnapshot.mMotives[i];
            }
            state->mSample.mSnapshot.mMotive0 = endSnap.mMotive0 - state->mSample.mSnapshot.mMotive0;
            state->mSample.mSnapshot.mMotive1 = endSnap.mMotive1 - state->mSample.mSnapshot.mMotive1;
        } else {
            for (size_t i = 0; i < 9; ++i) {
                state->mSample.mSnapshot.mMotives[i] = endSnap.mMotives[i];
            }
            state->mSample.mSnapshot.mMotive0 = endSnap.mMotive0;
            state->mSample.mSnapshot.mMotive1 = endSnap.mMotive1;
        }

        if (state->mSample.mTickCount != 0) {
            record->mSamples.push_back(state->mSample);
        }

        uint32_t nextObjGuid = 0;
        uint16_t nextObjId = 0;
        int32_t nextInteractionIdx = -1;
        ReadInteractionKey(current, nextObjGuid, nextObjId, nextInteractionIdx);
        state->mObjectGuid = nextObjGuid;
        state->mObjectId = nextObjId;
        state->mInteractionIndex = nextInteractionIdx;
        state->mSample.mTickCount = 0;
        state->mSample.mOpcode6ATicks = 0;
        state->mSample.mRoutingTicks = 0;
        state->mSample.mSnapshot = ActionMotiveSnapshot(person);
        state->mSample.mStartTick = As<cITSSimulator>(TSGlobals()->GetSimulator())->GetSimulationTicks();
    }

    ++state->mSample.mTickCount;

    cITSSimulator *const simulator = As<cITSSimulator>(TSGlobals()->GetSimulator());
    const int32_t hour = simulator->GetGlobal(cTSSimulator::kHour);
    const int32_t minute = simulator->GetGlobal(cTSSimulator::kMinute);
    state->mSample.mSimTimeMinutes = hour * 60 + minute;

    cRZAutoRefCount<cITSRoutingObjectAggregate> routing;
    ifaces::cTSObject *const simObj = person->GetSimObject();
    if (simObj->FindModelInterface(cTSRoutingObjectAggregate::kClassId, cITSRoutingObjectAggregate::kIid,
                                   routing.AsPPVoid()) != 0) {
        if (routing->HasRoute() != 0) {
            ++state->mSample.mRoutingTicks;
        }
    } else {
        ifaces::cTSTreeSim *const treeSim = person->GetTreeSim();
        if (treeSim->GetCurrentOpcode() == kWaitOpcode6A) {
            ++state->mSample.mOpcode6ATicks;
        }
    }
}
