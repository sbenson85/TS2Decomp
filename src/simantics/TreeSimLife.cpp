#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "simantics/TreeSim.h"
#include "simantics/TreeSimGlobals.h"

#include <new>

// Construction and destruction of the interpreter state (cTSTreeSim), and the entry points of the hook table.

cTSTreeSim::cTSTreeSim()
    : mStepCount(0), mStepBase(0), mUnidentified14(0), mNextNode(kTargetNone), mLastBranch(0), mDefaultArgs(nullptr),
      mErrorCode(0), mResult(0), mCallDepth(0), mRecording(0)
{
    // The services: the context, the service C, the context's gate, and the debugger service when there is one.
    mContext = TSGlobals();
    mServiceC = static_cast<cIGZUnknown *>(GetCachedSingletonC());
    mGate = static_cast<cIGZUnknown *>(mContext->GetSimulator());
    if (cIGZUnknown *debug = treesim::DebugService()) mDebugService = debug;
}

cTSTreeSim::~cTSTreeSim() noexcept
{
    mDebugService = nullptr;
    mGate = nullptr;
    mServiceC = nullptr;
    mContext = nullptr;
}

namespace {

// The abstract interpreter made whole for the hooked constructor 0x5755e0: its callers (the constructors of cTSObject
// and of the tree test object) store their own vtables right after, as they do over the image's.
class Shell : public cTSTreeSim {
public:
    int32_t RunNode(cTSTreeStackElem *, ifaces::cTSBehaviorNode *) override
    {
        return _purecall();
    }
    uint16_t ReadOperand(uint32_t, uint32_t, void *, void *, void *, uint32_t, uint32_t) override
    {
        return static_cast<uint16_t>(_purecall());
    }
    uint32_t HandleError(uint32_t) override
    {
        return static_cast<uint32_t>(_purecall());
    }
};
static_assert(sizeof(Shell) == cTSTreeSim::kSize);

} // namespace

cTSTreeSim *__fastcall cTSTreeSimAdapters::Construct(void *storage)
{
    return ::new (storage) Shell;
}

void __fastcall cTSTreeSimAdapters::Destruct(Self *self)
{
    [[msvc::forceinline_calls]] self->cTSTreeSim::~cTSTreeSim();
}

cTSTreeSim *__fastcall cTSTreeSimAdapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cTSTreeSim::~cTSTreeSim();
    if (flags & 1) ::operator delete(self, sizeof(cTSTreeSim));
    return self;
}

bool __fastcall cTSTreeSimAdapters::QueryInterface(Self *self, void *, uint32_t iid, void **out)
{
    [[msvc::forceinline_calls]] return self->cTSTreeSim::QueryInterface(iid, out);
}

uint8_t __fastcall cTSTreeSimAdapters::NewFrame(Self *self, void *, uint32_t iid, void **out)
{
    [[msvc::forceinline_calls]] return self->cTSTreeSim::NewFrame(iid, out);
}

void __fastcall cTSTreeSimAdapters::GetPosition(Self *self, void *, uint16_t *treeId, uint16_t *nodeIndex)
{
    [[msvc::forceinline_calls]] self->cTSTreeSim::GetPosition(treeId, nodeIndex);
}

uint32_t __fastcall cTSTreeSimAdapters::StartTree(Self *self, void *, ifaces::TreeOwner *owner, uint32_t treeId,
                                                  uint32_t value)
{
    [[msvc::forceinline_calls]] return self->cTSTreeSim::StartTree(owner, treeId, value);
}

uint8_t __fastcall cTSTreeSimAdapters::PushTree(Self *self, void *, ifaces::TreeOwner *owner, uint16_t *args,
                                                uint32_t treeId, uint32_t readOnlyData, uint32_t runObjectId,
                                                uint32_t stackObjectId, uint32_t callMode)
{
    [[msvc::forceinline_calls]] return self->cTSTreeSim::PushTree(owner, args, treeId, readOnlyData, runObjectId,
                                                                  stackObjectId, callMode);
}

uint32_t __fastcall cTSTreeSimAdapters::DoNodeAction(Self *self, void *, cTSTreeStackElem *frame, uint32_t unused)
{
    [[msvc::forceinline_calls]] return self->cTSTreeSim::DoNodeAction(frame, unused);
}

uint32_t __fastcall cTSTreeSimAdapters::ResumeFrame(Self *self, void *, cTSTreeStackElem *frame,
                                                    ifaces::cTSBehaviorNode *node)
{
    [[msvc::forceinline_calls]] return self->cTSTreeSim::ResumeFrame(frame, node);
}

uint8_t __fastcall cTSTreeSimAdapters::CallTree(Self *self, void *, ifaces::TreeOwner *owner, uint32_t stackObjectId,
                                                uint32_t treeId, uint32_t runObjectId, uint32_t callMode,
                                                uint16_t *args, uint32_t result, uint32_t readOnlyData)
{
    [[msvc::forceinline_calls]] return self->cTSTreeSim::CallTree(owner, stackObjectId, treeId, runObjectId,
                                                                  callMode, args, result, readOnlyData);
}

void __fastcall cTSTreeSimAdapters::PrepareStack(Self *self, void *, uint32_t reserve, uint16_t *defaultArgs)
{
    [[msvc::forceinline_calls]] self->cTSTreeSim::PrepareStack(reserve, defaultArgs);
}

void __fastcall cTSTreeSimAdapters::ClearErrorCode(Self *self, void *)
{
    [[msvc::forceinline_calls]] self->cTSTreeSim::ClearErrorCode();
}

cTSTreeStackElem *__fastcall cTSTreeSimAdapters::FindOwnerBaseFrame(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->cTSTreeSim::FindOwnerBaseFrame();
}

cTSTreeStackElem *__fastcall cTSTreeSimAdapters::GetTopFrame(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->cTSTreeSim::GetTopFrame();
}

cTSTreeStackElem *__fastcall cTSTreeSimAdapters::FindLastRealFrame(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->cTSTreeSim::FindLastRealFrame();
}

cTSTreeStackElem *__fastcall cTSTreeSimAdapters::GetFrameAt(Self *self, void *, int32_t index)
{
    [[msvc::forceinline_calls]] return self->cTSTreeSim::GetFrameAt(index);
}

uint32_t __fastcall cTSTreeSimAdapters::GetCurrentOpcode(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->cTSTreeSim::GetCurrentOpcode();
}

uint32_t __fastcall cTSTreeSimAdapters::GetResult(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->cTSTreeSim::GetResult();
}

void __fastcall cTSTreeSimAdapters::ClearResult(Self *self, void *)
{
    [[msvc::forceinline_calls]] self->cTSTreeSim::ClearResult();
}

uint8_t __fastcall cTSTreeSimAdapters::ReturnedTrue(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->cTSTreeSim::ReturnedTrue();
}

int32_t __fastcall cTSTreeSimAdapters::GetStepLimit(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->cTSTreeSim::GetStepLimit();
}

void __fastcall cTSTreeSimAdapters::SetStepLimit(Self *self, void *, int32_t limit)
{
    [[msvc::forceinline_calls]] self->cTSTreeSim::SetStepLimit(limit);
}

void __fastcall cTSTreeSimAdapters::ClearReplayCache(Self *self, void *, uint32_t unused)
{
    [[msvc::forceinline_calls]] self->cTSTreeSim::ClearReplayCache(unused);
}

uint8_t __fastcall cTSTreeSimAdapters::GetRunFlag(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->cTSTreeSim::GetRunFlag();
}

uint8_t __fastcall cTSTreeSimAdapters::RunToCompletion(Self *self, void *, uint32_t actor, uint32_t reportSuccess,
                                                       uint32_t announceStart)
{
    [[msvc::forceinline_calls]] return self->cTSTreeSim::RunToCompletion(actor, reportSuccess, announceStart);
}

void __fastcall cTSTreeSimAdapters::Detach(Self *self, void *)
{
    [[msvc::forceinline_calls]] self->cTSTreeSim::Detach();
}
