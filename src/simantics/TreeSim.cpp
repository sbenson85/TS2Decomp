#include "simantics/TreeSim.h"

#include "simantics/TreeSimInternal.h"

#include <algorithm>
#include <iterator>

using namespace treesim;

bool TreeNodeParam::HasNoOperands() const
{
    return std::all_of(std::begin(mOperandBytes), std::end(mOperandBytes), [](uint8_t byte) { return byte == 0xff; });
}

bool cTSTreeSim::QueryInterface(uint32_t iid, void **out)
{
    if (iid == kIidTreeSim) {
        *out = static_cast<cITSTreeSim *>(this);
        AddRef();
        return true;
    }
    return cRZUnknown::QueryInterface(iid, out);
}

uint8_t cTSTreeSim::NewFrame(uint32_t iid, void **out)
{
    return AsStack(this)->NewFrame(iid, out);
}

void cTSTreeSim::GetPosition(uint16_t *treeId, uint16_t *nodeIndex)
{
    const int32_t index = AsStack(this)->Count() - 1;
    if (index <= -1 || static_cast<uint32_t>(index) >= mStack.mFrames.size()) throw cTSTreeStack::kStackErrorNoFrame;
    cTSTreeStackElem *frame = mStack.mFrames[static_cast<uint32_t>(index)].get()->Self();
    const uint16_t word = frame->mTreeWord;
    *treeId = word == 0xffff ? static_cast<uint16_t>(0xffff) : static_cast<uint16_t>(word & 0x7fff);
    *nodeIndex = frame->mNodeIndex;
}

uint32_t cTSTreeSim::StartTree(Owner *owner, uint32_t treeId, uint32_t value)
{
    AsStack(this)->Clear();
    // Differs from the original on purpose: it passes the address of two zeroed dwords as the argument block, and a tree
    // with more than four arguments reads past them. Here the block is long enough, and zero.
    uint16_t noArguments[8] = {};
    cTSTreeSim::PushTree(owner, noArguments, treeId, 0, value, value, 3);
    mErrorCode = 0;
    return 0;
}

uint32_t cTSTreeSim::ResumeFrame(Frame *frame, Node *node)
{
    if (frame) frame->SetPaused(0);
    if (node) node->SetFlag(0);
    return DoNodeAction(frame, 0);
}

void cTSTreeSim::PrepareStack(uint32_t reserve, uint16_t *defaultArgs)
{
    AsStack(this)->Reset(reserve);
    mDefaultArgs = defaultArgs;
}

void cTSTreeSim::ClearErrorCode()
{
    mErrorCode = 0;
}

Frame *cTSTreeSim::FindOwnerBaseFrame()
{
    uint32_t index = static_cast<uint16_t>(AsStack(this)->Count() - 2);
    const void *const owner = GetTopFrame()->GetOwner(); // ORIGINAL-BUG: 0x577220 / an empty stack has no top frame
    if (!owner) Raise(kErrorNoOwner);
    // Walk down from the frame below the top while the owner stays the same; the frame after the first mismatch
    // is the answer (frame 0 when the owner never changes).
    while (static_cast<int16_t>(index) >= 0) {
        if (GetFrameAt(static_cast<int32_t>(index))->GetOwner() != owner)
            return GetFrameAt(static_cast<int32_t>(index + 1));
        --index;
    }
    return GetFrameAt(0);
}

Frame *cTSTreeSim::GetTopFrame()
{
    const int32_t index = static_cast<int32_t>(mStack.mFrames.size()) - 1;
    return AsStack(this)->GetAt(index);
}

Frame *cTSTreeSim::FindLastRealFrame()
{
    int32_t index = 0;
    int32_t last = static_cast<int32_t>(mStack.mFrames.size()) - 1;
    if (last >= 0) {
        for (;;) {
            const uint32_t slot = static_cast<uint16_t>(index);
            // Stop at a missing frame, at a tree id of 0 or at the bottom frame's -1.
            Frame *frame = GetFrameAt(static_cast<int32_t>(slot));
            if (!frame) {
                last = index - 1;
                break;
            }
            if (static_cast<uint16_t>(GetFrameAt(static_cast<int32_t>(slot))->GetTreeId()) == 0) {
                last = index - 1;
                break;
            }
            if (static_cast<uint16_t>(GetFrameAt(static_cast<int32_t>(slot))->GetTreeId()) == 0xffff) {
                last = index - 1;
                break;
            }
            ++index;
            if (index > last) break;
        }
    }
    if (last == -1) return nullptr;
    return GetFrameAt(last);
}

Frame *cTSTreeSim::GetFrameAt(int32_t index)
{
    return AsStack(this)->GetAt(static_cast<int16_t>(index));
}

uint32_t cTSTreeSim::GetCurrentOpcode()
{
    TreeHeld<Frame> top(GetTopFrame());
    uint32_t opcode = 0xffffffffu;
    if (top) {
        TreeHeld<Owner> owner(OwnerOf(top.get()));
        if (owner) {
            TreeHeld<Tree> tree(owner->GetTree(static_cast<uint16_t>(top->GetTreeId())));
            if (tree) {
                TreeHeld<Node> node(tree->GetNode(top->GetNodeIndex()));
                if (node) opcode = node->GetOpcode();
            }
        }
    }
    return static_cast<uint16_t>(opcode);
}

uint32_t cTSTreeSim::GetResult()
{
    return mResult;
}

void cTSTreeSim::ClearResult()
{
    mResult = 0;
}

uint8_t cTSTreeSim::ReturnedTrue()
{
    return mNextNode == kTargetTrue;
}

int32_t cTSTreeSim::GetStepLimit()
{
    return StepLimit();
}

void cTSTreeSim::SetStepLimit(int32_t limit)
{
    StepLimit() = limit;
}

uint8_t cTSTreeSim::GetRunFlag()
{
    return RunFlag();
}

void cTSTreeSim::ClearReplayCache(uint32_t)
{
    mReplayMap.Clear();
}

void cTSTreeSim::Detach()
{
    AsStack(this)->ClearAll();
    mDefaultArgs = nullptr;
    mDebugService = nullptr;
    mGate = nullptr;
    mServiceC = nullptr;
    mContext = nullptr;
}
