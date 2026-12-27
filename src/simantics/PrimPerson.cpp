#include "simantics/PrimPerson.h"

#include "game/vtable.h"
#include "ifaces/AttributeTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/InteractionTable.h"
#include "ifaces/InteractionTableEntry.h"
#include "ifaces/KindEntry.h"
#include "ifaces/KindList.h"
#include "ifaces/ObjectModule.h"
#include "ifaces/ObjectTracker.h"
#include "ifaces/ObjectTrackerHost.h"
#include "ifaces/PersonEnvironment.h"
#include "ifaces/PersonMotives.h"
#include "ifaces/SimRowTable.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/cIGZCOM.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cITSSimulatorScriptParser.h"
#include "ifaces/cTSInteraction.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSTreeSim.h"
#include "ifaces/cTSTreeStackElem.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "simantics/AutonomyHelpers.h"
#include "simantics/PrimPersonCommon.h"
#include "simantics/cTSBehaviorTree.h"
#include "simantics/cTSInteraction.h"
#include "simantics/cTSTreeTableEntry.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSSimSystem.h"

#include <cstring>
#include <new>

namespace {

// The Person Data field of the Sim's kind (the row of the preference tables) and the flag its reads pass.
constexpr uint32_t kPersonDataKind = 0x1f;
constexpr uint32_t kPersonDataFlag = 1;
constexpr uint32_t kAttributeChosenEntry = 0x14;
constexpr uint32_t kObjectKindSim = 2;
constexpr uint32_t kUseTrackingInterface = 0x5a6216f6;
constexpr uint32_t kAttributeUsesCounter = 0x19;
constexpr uint32_t kUseCounterRowColumns = 2;
constexpr uint32_t kUseCounterColumn = 1;
constexpr uint32_t kUseCounterLimit = 100;

} // namespace

// ---------------------------------------------------------------------------------------------------------------------
// 0x521860, opcode 3
// ---------------------------------------------------------------------------------------------------------------------

uint32_t PrimPersonObject::Prim03(void *frame, const PrimParamView *param)
{
    const uint16_t input = param->mOperands[0];
    const uint8_t flags = static_cast<uint8_t>(param->mOperands[1] >> 8);

    mFrame = frame;
    mLimitToTargetObject = (flags >> 1) & 1;
    mIncludeBecameUnavailable = (flags >> 2) & 1;
    mRequestedInput = input;
    mRespectCurrentInteraction = (flags >> 3) & 1;
    mSameObjectAsCurrent = (flags >> 4) & 1;
    mActiveInput = input;
    mScoringObject = this;
    mUseNodeObject = (flags >> 5) & 1;
    mCheckedCount = 0;
    mAcceptedCount = 0;

    ifaces::cITSSimulatorScriptParser *const parser =
        As<ifaces::cITSSimulatorScriptParser>(As<::cITSSimSystem>(mHolder48)->GetSubsystem());
    uint32_t result = 0;
    const uint8_t savedBusy = mBusy;
    const uint8_t savedTestMode = parser->IsTestMode();

    if (BeginSearch()) {
        mBusy = 1;
        parser->SetTestMode(1u);

        if (mUseNodeObject != 0) {
            if (::cITSGlobals *const singleton = TSGlobals()) {
                if (ifaces::GscObjectTable *const lookup = singleton->GetObjectTable()) {
                    const int16_t id = As<ifaces::cTSObject>(this)->GetArgument(1u);
                    mScoringObject = lookup->FindObject(static_cast<int32_t>(id));
                }
            }
        }

        // The table of the object functions of the Sim's life stage (16 dwords: the original's frame slots S+0x1c..S+0x5b, up to the
        // return address), which the input object reads. (A 60-byte block, as the decompiler suggested, is overrun by the callee:
        // the stack cookie check then ends the process.)
        uint32_t functionTable[16];
        As<ifaces::cTSObject>(this)->GetObjectModule()->GetFunctionTable(
            functionTable, As<ifaces::cITSPerson>(mPersonFace)->GetLifeStage());

        mLoopFlag = 1;
        uint32_t accumulated = 0;
        for (;;) {
            if (mRequestedInput == 0) {
                mActiveInput = As<ifaces::PersonMotives>(mMotivesFace)->SelectWorstMotiveMask(
                    RandomWorstMotiveCount(), functionTable, accumulated);
            }
            const uint32_t value = mActiveInput;
            accumulated |= value;
            if (flags & 1) mRequestedInput = 0;

            if (value != 0) {
                GatherInteractions();
                ScorePending();
                // The interactions queued in the two reference vectors (an interaction and its table entry each) are scored against
                // the preference table of the Sim's kind, as ScorePending's own ones are, but as not gathered and already checked.
                ifaces::KindList *const kinds = As<ifaces::PersonEnvironment>(mEnvironment)->GetKindList();
                const int32_t kind = static_cast<int16_t>(
                    As<ifaces::cITSPerson>(mPersonFace)->GetPersonData(kPersonDataKind, kPersonDataFlag));
                ifaces::SimRowTable *const preferences = kinds->GetKind(kind, 1)->GetPreferences();
                void **queuedInteraction = mRefsA.mFirst;
                void **queuedEntry = mRefsB.mFirst;
                while (queuedInteraction != mRefsA.mLast) {
                    ScoreInteraction(*queuedInteraction, *queuedEntry, preferences, 0, 1);
                    ++queuedInteraction;
                    ++queuedEntry;
                }
                ChooseAction();
            }

            const int32_t limit = autonomy_tuning::CheckLimit();
            bool again;
            if (limit != 0 && mCheckedCount < limit && mActiveInput != 0 && mRequestedInput == 0) {
                again = true;
            } else {
                again = mCandidates.empty() && mActiveInput != 0 && mRequestedInput == 0;
            }
            mLoopFlag = 0;
            if (!again) break;
        }

        if (savedBusy == 0) As<ifaces::cTSTreeSim>(mTreeSimFace)->ClearReplayCache(8u);
        if (savedTestMode == 0) parser->ClearCache();
        mBusy = savedBusy;
        // The original pushes the whole stack slot that held the flag byte; its upper three bytes are left over from an
        // earlier use of the slot. The callee reads only the low byte, so the byte is passed zero-extended.
        parser->SetTestMode(static_cast<uint32_t>(savedTestMode));
        result = StartChosenAction();
    }

    // Runs on normal exit only: 0x521860 installs no EH unwind handler for mBusy/parser/mRefsA/mRefsB
    // (verified across >2,000 injected-exception seeds in tests/simantics_prims_person_03.cpp).
    mRefsAInUse = nullptr;
    mRefsBInUse = nullptr;
    mRefsA.Clear();
    mRefsB.Clear();
    SetUiManager(nullptr);
    return result;
}

// ---------------------------------------------------------------------------------------------------------------------
// 0x522110, opcode 0x1d (vtable slot 361)
// ---------------------------------------------------------------------------------------------------------------------

uint32_t PrimPersonObject::Prim1D(void *frame, const PrimParamView *param)
{
    (void)frame;
    const uint8_t firstScope = static_cast<uint8_t>(param->mOperands[0] & 0xffu);
    const uint8_t secondScope = static_cast<uint8_t>(param->mOperands[0] >> 8);
    const uint8_t motiveIndex = static_cast<uint8_t>(param->mOperands[1] & 0xffu);
    const uint8_t flags = static_cast<uint8_t>(param->mOperands[1] >> 8);
    const uint16_t firstId = param->mOperands[2];
    const uint16_t secondId = param->mOperands[3];

    if (flags & 1) {
        if (mMotives.mFirst != mMotives.mLast) mMotives.mLast = mMotives.mFirst;
        return 1;
    }

    uint32_t motive;
    switch (motiveIndex) {
    case 0: motive = 0x64; break;
    case 1: motive = 0x6a; break;
    case 5: motive = 0x60; break;
    case 6: motive = 0x5e; break;
    case 7: motive = 0x5d; break;
    case 8: motive = 0x61; break;
    case 9: motive = 0x5f; break;
    case 14: motive = 0x63; break;
    case 15: motive = 0x65; break;
    default: PRaise(0x1a);
    }

    // The rate and the target: operands read through the tree sim subobject (slot 7, seven arguments, value in ax).
    const uint32_t first = As<ifaces::cTSTreeSim>(mTreeSimFace)->ReadOperand(
        static_cast<uint32_t>(firstScope), static_cast<uint32_t>(firstId), nullptr, nullptr, nullptr, 0u, 0u);
    const uint32_t second = As<ifaces::cTSTreeSim>(mTreeSimFace)->ReadOperand(
        static_cast<uint32_t>(secondScope), static_cast<uint32_t>(secondId), nullptr, nullptr, nullptr, 0u, 0u);

    MotiveInc element;
    element.mMotive = static_cast<int16_t>(motiveIndex);
    element.mRate = static_cast<float>(static_cast<int16_t>(first)) / 60.0f / 30.0f;
    element.mTarget = static_cast<float>(static_cast<int16_t>(second));

    if (flags & 2) As<ifaces::cITSPerson>(mPersonFace)->SetPersonData(motive, 0u, 1u);

    if (mMotives.mLast != mMotives.mEnd) {
        ::new (mMotives.mLast) MotiveInc(element);
        ++mMotives.mLast;
        return 1;
    }
    // The vector is full: its reallocating insert (std::vector<cMotiveInc>::emplace at the end) takes the element.
    mMotives.EmplaceReallocate(mMotives.mLast, &element);
    return 1;
}

// ---------------------------------------------------------------------------------------------------------------------
// 0x522300, opcode 0x25 (vtable slot 362)
// ---------------------------------------------------------------------------------------------------------------------

uint32_t PrimPersonObject::Prim25(void *frame, const PrimParamView *param)
{
    (void)param;
    const uint32_t stackObject = As<ifaces::cTSTreeStackElem>(frame)->GetStackObjectId();
    return As<ifaces::cITSPerson>(mPersonFace)->IsInteractingWith(stackObject) != 0 ? 1u : 0u;
}

// ---------------------------------------------------------------------------------------------------------------------
// 0x525520, opcode 0x1e selector 0
// ---------------------------------------------------------------------------------------------------------------------

uint32_t PrimPersonObject::Prim1E0(void *frame, const PrimParamView *param)
{
    (void)param;
    auto *const stackFrame = As<ifaces::cTSTreeStackElem>(frame);
    if (static_cast<int16_t>(stackFrame->GetStackObjectId()) == 0) PRaise(0x15);

    ifaces::GscObjectTable *const objectTable = As<ifaces::cITSGlobals>(mEnvironment)->GetObjectTable();
    const int32_t stackId = static_cast<int16_t>(stackFrame->GetStackObjectId());
    ifaces::cTSObject *const targetObj = static_cast<ifaces::cTSObject *>(objectTable->FindObject(stackId));
    if (!targetObj) return 0;
    ifaces::InteractionTable *const interactionTable = targetObj->GetInteractionTable(1u);
    if (!interactionTable) return 0;

    const int32_t index = static_cast<int16_t>(As<ifaces::cTSObject>(this)->GetAttribute(kAttributeChosenEntry));
    if (index == -1) PRaise(0x91);
    ifaces::InteractionTableEntry *const entry = interactionTable->FindEntry(index);
    if (!entry) PRaise(0x16);
    const uint32_t actionTreeId = As<::cITSTreeTableEntry>(entry)->GetActionTreeId();
    if (!As<ifaces::cTSObject>(this)->QueueTreeCall(targetObj, mActionArguments, actionTreeId, 0u, 1u)) PRaise(0x44f);

    // The new interaction lives in the frame from here on (unwind state 0).
    PHeld created;
    created.mArmed = true;
    cIGZCOM *const director = GZCOM();
    As<ifaces::cIGZCOM>(director)->GetClassObject(cTSInteraction::kClassId, cTSInteraction::kInterfaceId, &created.mObject);

    // SetUp's first argument is this person's cITSPerson subobject (non-null for a member handler);
    // the trailing nullptr is the optional extraObject parameter.
    auto *const interaction = As<::cITSInteraction>(created.mObject);
    interaction->SetUp(mPersonFace, targetObj, index, 0x14u, nullptr);
    interaction->SetArguments(mActionArguments);
    interaction->SetName(mActionName.AsInterface());
    interaction->SetFlag10(true);
    interaction->SetFlag11(true);
    interaction->SetParameters(mActionParameterB, mActionParameterA);
    void *const groupObj = objectTable->FindObject(mActionParameterC);
    interaction->SetGroupObject(groupObj);
    StartInteraction(created.mObject);

    if (created.mObject) {
        auto *const createdView = As<ifaces::cTSInteraction>(created.mObject);
        ifaces::InteractionTableEntry *const tableEntry = createdView->GetTableEntry();
        if (tableEntry && tableEntry->IsUseTracked() != 0) {
            ifaces::cTSObject *const stackObject = createdView->GetStackObject();
            if (stackObject && stackObject->ObjectKind() != kObjectKindSim) {
                ifaces::cTSObject *counterOwner = stackObject;
                ifaces::AttributeTable *attributes = stackObject->GetAttributeTable();
                if (stackObject->ForwardsPrimitives() != 0) {
                    PHeld tracker;
                    tracker.mArmed = true; // unwind state 1
                    stackObject->QueryInterface(kUseTrackingInterface, &tracker.mObject);
                    if (tracker.mObject) {
                        ifaces::ObjectTrackerHost *const trackerHost =
                            As<ifaces::ObjectTracker>(tracker.mObject)->GetHost();
                        counterOwner = trackerHost->GetMainObject();
                        ifaces::TokenObjectInfo *const linked = stackObject->GetObjectInfo()->GetLinkedInfo();
                        attributes = As<ifaces::AttributeTable>(linked->GetDefinition());
                    }
                    tracker.ReleaseNow();
                }
                if ((attributes->GetFlags(kAttributeUsesCounter) & 1) != 0) {
                    if (ifaces::SimRowTable *const counters = counterOwner->GetUseCounters()) {
                        const int32_t row = static_cast<int16_t>(As<ifaces::cITSPerson>(mPersonFace)->GetSimRow());
                        const int32_t objectId = static_cast<int16_t>(counterOwner->GetObjectId());
                        bool proceed = true;
                        if (counters->GetColumnCount(row) <= 1) {
                            counters->CreateRow(objectId, row, kUseCounterRowColumns);
                            if (counters->GetColumnCount(row) <= 1) {
                                proceed = false;
                            } else {
                                counters->SetCell(row, kUseCounterColumn, 0u);
                            }
                        }
                        if (proceed) {
                            const uint32_t count = counters->GetCell(row, kUseCounterColumn);
                            if (count < kUseCounterLimit) counters->SetCell(row, kUseCounterColumn, count + 1);
                        }
                    }
                }
            }
        }
    }
    created.ReleaseNow();
    return 3;
}
