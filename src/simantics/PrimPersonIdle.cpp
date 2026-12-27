#include "simantics/PrimPerson.h"

#include "gz/cIGZUnknown.h"
#include "simantics/EdithObjectTestSim.h"
#include "simantics/PrimPersonCommon.h"
#include "ifaces/PersonServices.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cITSTreeStackElem.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSTreeSim.h"
#include "ifaces/cTSTreeStackElem.h"
#include "ifaces/cITSInteraction.h"
#include "ifaces/cTSInteraction.h"

// Opcode 0x11, IdleForInput, 0x521b90 (1,404 bytes). Differential test: tests/simantics_prims_person_idle.cpp. Its helpers
// (the interaction queues, the check-tree runner, the person's bookkeeping members) are ours now: src/simantics/
// PersonInteractions.cpp, RefCountedDeque.cpp, EdithObjectTestSim.cpp.

uint32_t PrimPersonObject::IdleForInput(void *frame, const PrimParamView *param)
{
    void *const sub = mPersonFace;
    const uint16_t inputWord = param->mOperands[0];
    const uint16_t allowInterrupt = param->mOperands[1];
    const uint8_t flags = static_cast<uint8_t>(param->mOperands[2] & 0xffu);

    if (flags & 1) {
        // ---- the input arrived: take the next queued interaction -------------------------------------------------
        if (As<ifaces::cITSPerson>(sub)->GetActionQueueCount() == 0) return 1;

        // The front of the queue at +0x5a8; an empty queue throws a standard range error.
        if (QueueB().Size() == 0) {
            ThrowDequeRangeError();
        }
        {
            void *const frontPtr = QueueB().Front();

            PHeld front;
            front.mObject = frontPtr;
            if (frontPtr) static_cast<cIGZUnknown *>(frontPtr)->AddRef();
            front.mArmed = true;
            QueueB().PopFront();

            void *const tmp = As<ifaces::cITSInteraction>(frontPtr)->GetStackObject();
            if (!tmp) {
                ClearActionQueue();
                front.ReleaseNow();
                return 1;
            }

            TestSimScope l1;
            const uint32_t flag = As<ifaces::PersonServices>(mHolder48)->IsInputBlocked();
            l1->Begin(sub, tmp, 0u, flag);
            void *const recorder = As<ifaces::PersonServices>(mHolder48)->GetOwnEntry();
            l1->RunCheckTree(frontPtr, 2u, recorder, 1u, 0u, 0u);

            if (!As<ifaces::cITSInteraction>(frontPtr)->HasPassedCheck()) {
                ClearActionQueue();
                RejectInteraction(frontPtr);
                l1.Destroy();
                front.ReleaseNow();
                return 1;
            }
            const uint32_t count = static_cast<uint16_t>(As<ifaces::cTSInteraction>(frontPtr)->GetMenuStringId());
            if (count == 0) {
                ClearActionQueue();
                RejectInteraction(frontPtr);
                l1.Destroy();
                front.ReleaseNow();
                return 1;
            }
            if (mSelectedInteraction) As<ifaces::cTSInteraction>(mSelectedInteraction)->SetOwnerPerson(nullptr);
            SelectInteraction(frontPtr);
            CountInteractionUse(frontPtr);
            // Trailing (0, 1): interaction flags passed to cTSObject::QueueTreeCall (slot 248, ret 0x14).
            void *const chosen = As<ifaces::cTSInteraction>(frontPtr)->GetArguments();
            if (!As<ifaces::cTSObject>(this)->QueueTreeCall(As<ifaces::cTSObject>(tmp), chosen, count, 0u, 1u)) {
                ClearActionQueue();
                RejectInteraction(frontPtr);
                l1.Destroy();
                front.ReleaseNow();
                return 1;
            }
            void *const target = reinterpret_cast<void *>(As<ifaces::cTSTreeSim>(mTreeSimFace)->GetTopFrame());
            const uint32_t value = As<ifaces::cTSObject>(tmp)->GetObjectId();
            As<ifaces::cTSTreeStackElem>(target)->SetStackObjectId(value);
            l1.Destroy();
            front.ReleaseNow();
            return 3;
        }
    }

    // ---- polling: count the idle ticks down --------------------------------------------------------------------------
    const bool polled = As<ifaces::cITSPerson>(sub)->HasPendingInterrupt();
    if (static_cast<int16_t>(inputWord) < 0) PRaise(8);
    const uint32_t stackCount = As<ifaces::cTSTreeStackElem>(frame)->GetArgCount();
    const int32_t index = static_cast<int16_t>(inputWord);
    if (index >= static_cast<int32_t>(stackCount)) PRaise(8);
    uint16_t *const counter = As<ifaces::cITSTreeStackElem>(frame)->GetArgAddress(index);

    if (!polled) {
        const uint16_t value = *counter;
        if (value == 0) {
            const uint32_t flags = As<ifaces::cTSObject>(this)->GetAttribute(8u) & 0xffbfu;
            As<ifaces::cTSObject>(this)->SetAttribute(8u, flags);
            return 1;
        }
        *counter = static_cast<uint16_t>(value - 1);
        return 2;
    }

    {
        const uint32_t flags = As<ifaces::cTSObject>(this)->GetAttribute(8u) | 0x40u;
        As<ifaces::cTSObject>(this)->SetAttribute(8u, flags);
    }
    if (allowInterrupt == 0) return 1;
    if (QueueA().Size() == 0) return 1;

    if (static_cast<uint32_t>(As<ifaces::cTSTreeStackElem>(frame)->GetResumeState()) == 1) {
        const uint16_t state = static_cast<uint16_t>(As<ifaces::cTSObject>(this)->GetOwner2Word(0x22u));
        void *const firstQueued = *QueueA().At(0);
        if (!As<ifaces::cITSInteraction>(firstQueued)->GetFlag1()) return 1;
        if (state != 0) return 1;
        if (As<ifaces::cITSInteraction>(mPreviousInteraction)->GetFlag14()) return 1;
    }

    // The next entry of the queue at +0x594 (popped here).
    void *const entry = *QueueA().At(0);
    PHeld held;
    held.mObject = entry;
    if (entry) static_cast<cIGZUnknown *>(entry)->AddRef();
    held.mArmed = true;
    QueueA().PopFront();
    ClearActionQueue();
    void *const tmp = As<ifaces::cITSInteraction>(entry)->GetStackObject(); // (no null check on `entry`, as the original)
    if (!tmp) {
        held.ReleaseNow();
        return 2;
    }

    TestSimScope l2;
    const uint8_t sourceFlag = As<ifaces::cITSInteraction>(entry)->GetFlag11() ? 1u : 0u;
    const uint32_t flag = As<ifaces::PersonServices>(mHolder48)->IsInputBlocked();
    l2->Begin(sub, tmp, sourceFlag, flag);
    SetUiManager(nullptr);
    void *const recorder = As<ifaces::PersonServices>(mHolder48)->GetOwnEntry();
    l2->RunCheckTree(entry, 2u, recorder, 1u, 0u, 0u);
    if (!As<ifaces::cITSInteraction>(entry)->HasPassedCheck()) {
        RejectInteraction(entry);
        l2.Destroy();
        held.ReleaseNow();
        return 2;
    }
    const uint32_t count = static_cast<uint16_t>(As<ifaces::cTSInteraction>(entry)->GetMenuStringId());
    if (count == 0) {
        RejectInteraction(entry);
        l2.Destroy();
        held.ReleaseNow();
        return 2;
    }
    void *const chosen = As<ifaces::cTSInteraction>(entry)->GetArguments(); // slot 248's arguments as above
    if (!As<ifaces::cTSObject>(this)->QueueTreeCall(As<ifaces::cTSObject>(tmp), chosen, count, 0u, 1u)) {
        RejectInteraction(entry);
        l2.Destroy();
        held.ReleaseNow();
        return 2;
    }

    if (!As<ifaces::cITSInteraction>(mCurrentInteraction)->IsDefault()) History().PushBack(&mCurrentInteraction);
    StartInteraction(entry);
    CountInteractionUse(entry);
    *counter = 0;
    As<ifaces::cTSTreeStackElem>(frame)->SetResumeState(1u);
    void *const target = reinterpret_cast<void *>(As<ifaces::cTSTreeSim>(mTreeSimFace)->GetTopFrame());
    const uint32_t value = As<ifaces::cTSObject>(tmp)->GetObjectId();
    As<ifaces::cTSTreeStackElem>(target)->SetStackObjectId(value);
    {
        const uint32_t flags = As<ifaces::cTSObject>(this)->GetAttribute(8u) | 0x40u;
        As<ifaces::cTSObject>(this)->SetAttribute(8u, flags);
    }
    l2.Destroy();
    held.ReleaseNow();
    return 3;
}
