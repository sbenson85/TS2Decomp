#include "simantics/TreeSim.h"

#include "rz/cRZString.h"
#include "simantics/TreeSimInternal.h"

using namespace treesim;

// Pushing and running trees: PushTree (slot 12, 0x577460), CallTree (slot 15, 0x577e80) and RunToCompletion (slot 36,
// 0x577890). See TreeSimStep.cpp for the step they drive.

uint8_t cTSTreeSim::PushTree(Owner *owner, uint16_t *args, uint32_t treeId, uint32_t readOnlyData,
                             uint32_t runObjectId, uint32_t stackObjectId, uint32_t callMode)
{
    // The current top frame, asked for without a throw (null when the stack is empty).
    Frame *top = nullptr;
    {
        const int32_t index = static_cast<int32_t>(mStack.mFrames.size()) - 1;
        if (index > -1 && static_cast<uint32_t>(index) < mStack.mFrames.size())
            top = mStack.mFrames[static_cast<uint32_t>(index)].get()->Self();
    }
    // The object table is asked for the object runObjectId names (the answer is not used).
    // ORIGINAL-BUG: a context without an object table (null) is dereferenced here.
    mContext->GetObjectTable()->FindObject(static_cast<int16_t>(runObjectId));

    TreeHeld<Frame> frame;
    void *newFrame = nullptr;
    NewFrame(cTSTreeStackElem::kIidFrame, &newFrame);
    frame.Adopt(newFrame);

    if (!owner) {
        owner = OwnerOf(top); // ORIGINAL-BUG: a null top frame (empty stack) is dereferenced here
        if (!owner) return 0;
    }
    TreeHeld<Tree> tree(owner->GetTree(treeId));
    if (!tree) return 0;

    if (AsStack(this)->Count() > MaxStackDepth()) {
        mErrorCode = static_cast<uint16_t>(kErrorStackDepth);
        return 0;
    }

    frame->SetOwner(owner);
    frame->SetResumeState(0);
    frame->SetTreeId(treeId);
    const uint32_t stackObject = top ? static_cast<uint16_t>(top->GetStackObjectId()) : 0;
    frame->SetStackObjectId(stackObject);
    frame->SetFlag16(readOnlyData);
    frame->SetWord18(runObjectId);
    frame->SetWord1a(stackObjectId);
    frame->SetWord1c(callMode);
    uint16_t *arguments = args ? args : mDefaultArgs;

    if (tree->GetTreeType() == 4) {
        // A type-4 tree starts at the node index its first argument names, clamped to its last node.
        frame->SetNodeIndex(*arguments);
        const int16_t nodeCount = tree->GetNodeCount();
        if (static_cast<int32_t>(frame->GetNodeIndex()) >= nodeCount) {
            frame->SetNodeIndex(static_cast<uint16_t>(tree->GetNodeCount() - 1));
        }
    } else {
        frame->SetNodeIndex(0);
    }
    frame->GetNodeIndex(); // asked once more by the original, result unused
    {
        const int16_t nodeCount = tree->GetNodeCount();
        if (static_cast<int32_t>(frame->GetNodeIndex()) >= nodeCount) return 0; // nothing to run
    }

    try {
        frame->SetLocalCount(tree->GetLocalCount());
        frame->SetArgCount(tree->GetArgCount());
        frame->SetArgs(static_cast<uint8_t>(tree->GetArgCount()), arguments);
        SimTraceLog *log = SimTraceLog::Get();
        if (log->IsActive()) {
            cRZString name;
            owner->GetTreeName(treeId, &name);
            log->LogCall(static_cast<int16_t>(treeId), static_cast<int16_t>(stackObject), name.ToChar());
        }
        AsStack(this)->Push(frame.get(), static_cast<bool>(mDebugService), mContext.Get());
    } catch (int16_t code) {
        HandleError(ErrorArgument(code));
        mErrorCode = static_cast<uint16_t>(code);
        return 0;
    }
    return 1;
}

uint8_t cTSTreeSim::CallTree(Owner *owner, uint32_t stackObjectId, uint32_t treeId, uint32_t runObjectId,
                             uint32_t callMode, uint16_t *args, uint32_t result, uint32_t readOnlyData)
{
    if (mErrorCode != 0) return 0;
    if (AsStack(this)->Count() > MaxStackDepth()) {
        mErrorCode = static_cast<uint16_t>(kErrorStackDepth);
        return 0;
    }
    const uint32_t savedDepth = mCallDepth;
    mCallDepth = static_cast<uint16_t>(savedDepth + 1);
    mResult = static_cast<uint16_t>(result);

    // The bottom frame: a frame with no tree (id -1) that only exists to be returned to.
    TreeHeld<Frame> bottom;
    void *newFrame = nullptr;
    NewFrame(cTSTreeStackElem::kIidFrame, &newFrame);
    bottom.Adopt(newFrame);
    bottom->SetNodeIndex(0);
    bottom->SetResumeState(1);
    bottom->SetOwner(nullptr);
    bottom->SetTreeId(0xffffffffu);
    bottom->SetStackObjectId(0);
    bottom->SetLocalCount(0);
    bottom->SetArgCount(0);
    bottom->SetFlag16(readOnlyData);
    bottom->SetWord18(runObjectId);
    bottom->SetWord1a(stackObjectId);
    bottom->SetWord1c(callMode);
    AsStack(this)->Push(bottom.get(), static_cast<bool>(mDebugService), mContext.Get());

    // The run state flag of the context's gate is set while a tree runs and restored afterwards.
    const uint32_t savedRunState = As<Gate>(mGate.Get())->GetRunState();
    As<Gate>(mGate.Get())->SetRunState(1);

    if (!PushTree(owner, args, treeId, readOnlyData, runObjectId, stackObjectId, callMode)) {
        AsStack(this)->Pop(static_cast<bool>(mDebugService), mContext.Get());
        mCallDepth = static_cast<uint16_t>(savedDepth);
        OnFramePopped();
        As<Gate>(mGate.Get())->SetRunState(savedRunState);
        return 0;
    }

    TopFrameChecked(this)->SetStackObjectId(stackObjectId);
    const uint8_t savedRunFlag = RunFlag();
    RunFlag() = 0;
    const uint32_t savedSteps = mStepCount;
    uint8_t ok = 0;
    mStepCount = 0;
    try {
        for (;;) {
            Frame *top = TopFrameChecked(this);
            if (top->mTreeWord == 0xffff) {
                // Back at the bottom frame: the run is over.
                AsStack(this)->Pop(static_cast<bool>(mDebugService), mContext.Get());
                OnFramePopped();
                ok = ReturnedTrue();
                break;
            }
            const uint32_t step = DoNodeAction(top, 0);
            if (step == kStepStackEmpty) Raise(kErrorYielded);
            if (step == kStepYield) {
                SimTraceLog *log = SimTraceLog::Get();
                if (log->IsActive()) log->LogErrored();
                Raise(kErrorYielded);
            }
        }
    } catch (int16_t code) {
        mErrorCode = static_cast<uint16_t>(code);
        HandleError(ErrorArgument(code));
        mCallDepth = static_cast<uint16_t>(savedDepth);
        if (savedRunState == 0) {
            // An outermost run that failed: when the service says so, the object it ran on is told to cancel.
            if (As<ifaces::SimServiceC>(mServiceC.Get())->IsEnabled()) {
                if (auto *table = mContext->GetObjectTable()) {
                    if (auto *object = As<ifaces::cTSObject>(table->FindObject(static_cast<int16_t>(runObjectId)))) {
                        const uint32_t flags = object->GetStateFlags();
                        if (As<Gate>(mGate.Get())->GetHaltRequest() != 0 || (flags & 0x71840) != 0) object->CancelAction(1);
                    }
                }
            }
        }
    }
    mStepCount = savedSteps;
    mCallDepth = static_cast<uint16_t>(savedDepth);
    RunFlag() = savedRunFlag;
    As<Gate>(mGate.Get())->SetRunState(savedRunState);
    return ok;
}

uint8_t cTSTreeSim::RunToCompletion(uint32_t, uint32_t, uint32_t)
{
    As<Gate>(mGate.Get())->SetRunState(1);
    mStepCount = 0;
    try {
        for (;;) {
            const uint32_t step = DoNodeAction(TopFrameChecked(this), 0);
            if (step == kStepStackEmpty) {
                As<Gate>(mGate.Get())->SetRunState(0);
                return 1;
            }
            if (step == kStepYield) {
                As<Gate>(mGate.Get())->SetRunState(0);
                return 0;
            }
        }
    } catch (int16_t code) {
        mErrorCode = static_cast<uint16_t>(code);
        HandleError(ErrorArgument(code));
        As<Gate>(mGate.Get())->SetRunState(0);
        return 1;
    }
}
