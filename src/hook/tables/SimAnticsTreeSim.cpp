#include "hook/hooks.h"
#include "simantics/SimTraceLog.h"
#include "simantics/cEdithMTObject.h"
#include "simantics/cEdithObject.h"
#include "simantics/TreeFrame.h"
#include "simantics/TreeReplay.h"
#include "simantics/TreeSimObject.h"
#include "simantics/TreeSim.h"
#include "simantics/TreeSimRunNode.h"
#include "simantics/TreeStack.h"
#include "ts/cTSObject.h"

namespace {

struct cEdithMTObjectAdapters {
    using Self = cEdithMTObject;
    static cIEdithMTObject *__fastcall GetHost(cIEdithMTObject *face, void *)
    {
        [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::GetHost();
    }
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t iid, void **out)
    {
        [[msvc::forceinline_calls]] return self->Self::QueryInterface(iid, out);
    }
    static uint32_t __fastcall AppendRoomPortalLinks(Self *self, void *, uint32_t links)
    {
        [[msvc::forceinline_calls]] return self->Self::UnidentifiedSlot232(links);
    }
};

// The SimAntics interpreter: cTSTreeSim (the sim subobject of every object: stack, steps, running trees), cEdithObject
// (a cTSTreeSim with components, the base of cTSObject's sim subobject), the call stack
// cTSTreeStack and the stack frames cTSTreeStackElem, plus the trace log functions the interpreter calls.
// Not hooked: the slots the classes share with unrelated ones (the stack's Count/AddRef/Release, the frames' plain getters
// and setters of the +0x18/+0x1a/+0x1c words, stack object id, node index, resume state, owner; the sim's accessors
// 0x450fe0 0x158f90 0x145770 0x15e850 0x5773e0), the thunks of the subobject vtables (0x577b17, 0x575c28, 0x578cd7,
// 0x579301, 0x579309: the compiler makes ours), and the
// STL instantiations the replay table's std::vector members make (vector<TreeReplayRow> growth, assignment and the row
// destructor and copies: 0x575000 0x574df0 0x575950 0x575460 0x5754f0 0x575b00 0x4ebd10 0x4dffe0 0x4124c0; 0x575580 and
// 0x5758c0 are library matches). 0x577390 serves stack slots 8 and 9.
const HookSpec kHooks[] = {
    // cTSTreeSim
    {"cTSTreeSim_Construct", 0x5755e0, 32, 0x9217da82, reinterpret_cast<void *>(&cTSTreeSimAdapters::Construct)},
    {"cTSTreeSim_Destruct", 0x5759f0, 32, 0x1cd2c9fb, reinterpret_cast<void *>(&cTSTreeSimAdapters::Destruct)},
    {"cTSTreeSim_DeletingDestructor", 0x575c30, 32, 0xb95b248a, reinterpret_cast<void *>(&cTSTreeSimAdapters::DeletingDestructor)},
    {"cTSTreeSim_QueryInterface", 0x577af0, 32, 0x9eab77ab, reinterpret_cast<void *>(&cTSTreeSimAdapters::QueryInterface)},
    {"cTSTreeSim_vf5", 0x5761f0, 11, 0x73567cf4, reinterpret_cast<void *>(&cTSTreeSimAdapters::NewFrame)},
    {"cTSTreeSim_vf10", 0x577060, 32, 0xac8ac7d9, reinterpret_cast<void *>(&cTSTreeSimAdapters::GetPosition)},
    {"cTSTreeSim_vf11", 0x577e10, 32, 0x7898712d, reinterpret_cast<void *>(&cTSTreeSimAdapters::StartTree)},
    {"cTSTreeSim_vf12", 0x577460, 32, 0x20540770, reinterpret_cast<void *>(&cTSTreeSimAdapters::PushTree)},
    {"cTSTreeSim_vf13", 0x5762d0, 32, 0xf0d32f34, reinterpret_cast<void *>(&cTSTreeSimAdapters::DoNodeAction)},
    {"cTSTreeSim_vf14", 0x577810, 32, 0xf6046294, reinterpret_cast<void *>(&cTSTreeSimAdapters::ResumeFrame)},
    {"cTSTreeSim_vf15", 0x577e80, 32, 0xd19f0d1f, reinterpret_cast<void *>(&cTSTreeSimAdapters::CallTree)},
    {"cTSTreeSim_vf16", 0x5779d0, 27, 0xe011d2be, reinterpret_cast<void *>(&cTSTreeSimAdapters::PrepareStack)},
    {"cTSTreeSim_vf18", 0x5761d0, 7, 0x5b338253, reinterpret_cast<void *>(&cTSTreeSimAdapters::ClearErrorCode)},
    {"cTSTreeSim_vf19", 0x577220, 32, 0xa20bab52, reinterpret_cast<void *>(&cTSTreeSimAdapters::FindOwnerBaseFrame)},
    {"cTSTreeSim_vf20", 0x577040, 20, 0x418d2ca5, reinterpret_cast<void *>(&cTSTreeSimAdapters::GetTopFrame)},
    {"cTSTreeSim_vf21", 0x5772e0, 32, 0xc5ce8f52, reinterpret_cast<void *>(&cTSTreeSimAdapters::FindLastRealFrame)},
    {"cTSTreeSim_vf22", 0x577370, 18, 0x17cc95c3, reinterpret_cast<void *>(&cTSTreeSimAdapters::GetFrameAt)},
    {"cTSTreeSim_vf24", 0x5770e0, 32, 0xae10f63e, reinterpret_cast<void *>(&cTSTreeSimAdapters::GetCurrentOpcode)},
    {"cTSTreeSim_vf26", 0x5773f0, 5, 0x1021a142, reinterpret_cast<void *>(&cTSTreeSimAdapters::GetResult)},
    {"cTSTreeSim_vf27", 0x577e70, 7, 0x6905e0d1, reinterpret_cast<void *>(&cTSTreeSimAdapters::ClearResult)},
    {"cTSTreeSim_vf28", 0x5772b0, 11, 0x732bdacf, reinterpret_cast<void *>(&cTSTreeSimAdapters::ReturnedTrue)},
    {"cTSTreeSim_vf30", 0x577360, 6, 0x047f9eb6, reinterpret_cast<void *>(&cTSTreeSimAdapters::GetStepLimit)},
    {"cTSTreeSim_vf31", 0x5782d0, 12, 0xb1134390, reinterpret_cast<void *>(&cTSTreeSimAdapters::SetStepLimit)},
    {"cTSTreeSim_vf32", 0x5761e0, 11, 0x24be8b69, reinterpret_cast<void *>(&cTSTreeSimAdapters::ClearReplayCache)},
    {"cTSTreeSim_vf33", 0x5779b0, 6, 0x3aa3ebd3, reinterpret_cast<void *>(&cTSTreeSimAdapters::GetRunFlag)},
    {"cTSTreeSim_vf36", 0x577890, 32, 0x474f6f79, reinterpret_cast<void *>(&cTSTreeSimAdapters::RunToCompletion)},
    {"cTSTreeSim_vf37", 0x578450, 32, 0x531fe3b1, reinterpret_cast<void *>(&cTSTreeSimAdapters::Detach)},
    {"cTSTreeSim_RecordResult", 0x575ed0, 32, 0x9aaf6c1d, MemberAddress<&cTSTreeSim::RecordResult>()},
    {"cTSTreeSim_ReplayResult", 0x576e70, 32, 0x15bb1574, MemberAddress<&cTSTreeSim::ReplayResult>()},
    {"TreeReplayMap_Insert", 0x575280, 32, 0x327de7ba, MemberAddress(&TreeReplayMap::Insert)},
    {"TreeReplayMap_Rehash", 0x578680, 32, 0xa7ca523b, MemberAddress(&TreeReplayMap::Rehash)},
    {"TreeReplayList_FreeNodes", 0x575860, 32, 0xf4adeff5, MemberAddress(&TreeReplayList::FreeNodes)},
    {"TreeReplayMap_Clear", 0x5787b0, 32, 0xce401fa2, MemberAddress(&TreeReplayMap::Clear)},
    {"cTSObject_vf4_15", 0x53d2d0, 32, 0xc481cc22, reinterpret_cast<void *>(&cTSObjectAdapters::CallTree)},
    {"cTSObject_vf4_36", 0x5315a0, 32, 0xdbd426ce, reinterpret_cast<void *>(&cTSObjectAdapters::RunToCompletion)},
    {"TreeNodeParam_HasNoOperands", 0x577990, 18, 0xb713daea, MemberAddress(&TreeNodeParam::HasNoOperands)},
    {"cTSObject_vf246", 0x53e560, 32, 0x54ec477d, reinterpret_cast<void *>(&cTSObjectAdapters::RunNode)},
    // the trace log
    {"SimTraceLog_IsActive", 0x526fb0, 16, 0xc462d4ed, MemberAddress(&SimTraceLog::IsActive)},
    {"SimTraceLog_LogCall", 0x526e20, 32, 0x5bce43d5, MemberAddress(&SimTraceLog::LogCall)},
    {"SimTraceLog_LogErrored", 0x526be0, 32, 0x0dc93402, MemberAddress(&SimTraceLog::LogErrored)},
    {"SimTraceLog_LogNode", 0x5270a0, 32, 0xb9a59635, MemberAddress(&SimTraceLog::LogNode)},
    {"SimTraceLog_WriteIndent", 0x527540, 32, 0xfa3244b5, MemberAddress(&SimTraceLog::WriteIndent)},
    // cTSTreeStack
    {"cTSTreeStack_QueryInterface", 0x577b20, 32, 0xfb71e0e8, reinterpret_cast<void *>(&cTSTreeStackAdapters::QueryInterface)},
    {"cTSTreeStack_vf3", 0x577850, 32, 0x88c53a39, reinterpret_cast<void *>(&cTSTreeStackAdapters::Reset)},
    {"cTSTreeStack_vf4", 0x576200, 32, 0x4dea2022, reinterpret_cast<void *>(&cTSTreeStackAdapters::NewFrame)},
    {"cTSTreeStack_vf5", 0x577a70, 32, 0x12f579cf, reinterpret_cast<void *>(&cTSTreeStackAdapters::Push)},
    {"cTSTreeStack_vf6", 0x577a00, 32, 0xfa8d78ed, reinterpret_cast<void *>(&cTSTreeStackAdapters::Pop)},
    {"cTSTreeStack_vf7", 0x577e60, 8, 0xefc6c9b6, reinterpret_cast<void *>(&cTSTreeStackAdapters::Clear)},
    {"cTSTreeStack_vf8", 0x577390, 32, 0x2cb4e5e2, reinterpret_cast<void *>(&cTSTreeStackAdapters::GetAt)},
    {"cTSTreeStack_vf11", 0x5784c0, 32, 0x553a2336, reinterpret_cast<void *>(&cTSTreeStackAdapters::Write)},
    {"cTSTreeStack_vf12", 0x577b80, 32, 0xfcf520a4, reinterpret_cast<void *>(&cTSTreeStackAdapters::Read)},
    {"cTSTreeStack_vf16", 0x575d40, 32, 0x6e226b9d, reinterpret_cast<void *>(&cTSTreeStackAdapters::DeletingDestructor)},
    // cTSTreeStackElem
    {"cTSTreeStackElem_QueryInterface", 0x577b50, 32, 0x806ce07b, reinterpret_cast<void *>(&cTSTreeStackElemAdapters::QueryInterface)},
    {"cTSTreeStackElem_vf9", 0x577400, 22, 0x12a2e36d, reinterpret_cast<void *>(&cTSTreeStackElemAdapters::GetTreeId)},
    {"cTSTreeStackElem_vf10", 0x578420, 32, 0x3575f080, reinterpret_cast<void *>(&cTSTreeStackElemAdapters::SetTreeId)},
    {"cTSTreeStackElem_vf17", 0x578290, 10, 0x0ce5832f, reinterpret_cast<void *>(&cTSTreeStackElemAdapters::SetFlag16)},
    {"cTSTreeStackElem_vf22", 0x576e50, 21, 0xba0d41a2, reinterpret_cast<void *>(&cTSTreeStackElemAdapters::IsPaused)},
    {"cTSTreeStackElem_vf23", 0x578260, 32, 0x789c47e2, reinterpret_cast<void *>(&cTSTreeStackElemAdapters::SetPaused)},
    {"cTSTreeStackElem_vf25", 0x5782a0, 10, 0xc951abc0, reinterpret_cast<void *>(&cTSTreeStackElemAdapters::SetByte1e)},
    {"cTSTreeStackElem_vf28", 0x578350, 32, 0xb5b3bad8, reinterpret_cast<void *>(&cTSTreeStackElemAdapters::SetArgCount)},
    {"cTSTreeStackElem_vf29", 0x5782e0, 32, 0x0131b38d, reinterpret_cast<void *>(&cTSTreeStackElemAdapters::SetLocalCount)},
    {"cTSTreeStackElem_vf30", 0x5773c0, 27, 0xf3947feb, reinterpret_cast<void *>(&cTSTreeStackElemAdapters::GetArg)},
    {"cTSTreeStackElem_vf31", 0x5772c0, 27, 0x8a40251d, reinterpret_cast<void *>(&cTSTreeStackElemAdapters::GetLocal)},
    {"cTSTreeStackElem_vf32", 0x5783c0, 27, 0x3f48385d, reinterpret_cast<void *>(&cTSTreeStackElemAdapters::SetArg)},
    {"cTSTreeStackElem_vf33", 0x5783e0, 32, 0x8426bb87, reinterpret_cast<void *>(&cTSTreeStackElemAdapters::SetArgs)},
    {"cTSTreeStackElem_vf34", 0x5782b0, 19, 0x9ea72356, reinterpret_cast<void *>(&cTSTreeStackElemAdapters::SetLocal)}, // eax-ignored: original leaves scratch eax, callers ignore return
    {"cTSTreeStackElem_vf35", 0x5779f0, 13, 0x45f15cf4, reinterpret_cast<void *>(&cTSTreeStackElemAdapters::GetArgAddress)},
    {"cTSTreeStackElem_vf36", 0x5779c0, 13, 0x5bdeebbd, reinterpret_cast<void *>(&cTSTreeStackElemAdapters::GetLocalAddress)},
    {"cTSTreeStackElem_vf37", 0x577420, 32, 0x29caada4, reinterpret_cast<void *>(&cTSTreeStackElemAdapters::GetTreeName)},
    {"cTSTreeStackElem_vf38", 0x578520, 32, 0xa9b38c01, reinterpret_cast<void *>(&cTSTreeStackElemAdapters::Write)},
    {"cTSTreeStackElem_vf39", 0x577cf0, 32, 0x0e35a3fd, reinterpret_cast<void *>(&cTSTreeStackElemAdapters::Read)},
    {"cTSTreeStackElem_vf42", 0x575d70, 32, 0x89c799e7, reinterpret_cast<void *>(&cTSTreeStackElemAdapters::Destroy)},
    {"cEdithObject_vf112_5", 0x578e50, 32, 0x44c76a46, reinterpret_cast<void *>(&cEdithObjectAdapters::QueryComponent)},
    {"cEdithObject_QueryInterface", 0x5792d0, 32, 0xd4e96501, reinterpret_cast<void *>(&cEdithObjectAdapters::QueryInterface)},
    {"cEdithObject_vf4_3", 0x578ce0, 32, 0x6c44418e, reinterpret_cast<void *>(&cEdithObjectAdapters::DeletingDestructor)},
    {"cEdithObject_AddRef", 0x578d30, 5, 0x46c43bec, reinterpret_cast<void *>(&cEdithObjectAdapters::AddRef)},
    {"cEdithObject_Release", 0x579320, 5, 0xc2a43318, reinterpret_cast<void *>(&cEdithObjectAdapters::Release)},
    {"cEdithObject_vf37", 0x579340, 32, 0xdfda4055, reinterpret_cast<void *>(&cEdithObjectAdapters::Detach)},
    {"cEdithObject_vf38", 0x579210, 32, 0xc30cdf14, reinterpret_cast<void *>(&cEdithObjectAdapters::RunEdithNode)},
    {"cEdithObject_vf39", 0x5790e0, 32, 0xfb746121, reinterpret_cast<void *>(&cEdithObjectAdapters::AfterEdithNode)},
    {"cEdithObject_vf40", 0x578f90, 32, 0xe0178fe9, reinterpret_cast<void *>(&cEdithObjectAdapters::UnidentifiedSlot40)},
    {"cEdithObject_vf41", 0x578fc0, 32, 0x9245ce9f, reinterpret_cast<void *>(&cEdithObjectAdapters::OnTreeSimInitialized)},
    {"cEdithObject_vf42", 0x5791e0, 32, 0x74713d8b, reinterpret_cast<void *>(&cEdithObjectAdapters::DetachComponents)},
    {"cEdithObject_vf43", 0x579170, 32, 0x3943a198, reinterpret_cast<void *>(&cEdithObjectAdapters::ShouldSkipReset)},
    {"cEdithObject_vf44", 0x579050, 32, 0x07acac55, reinterpret_cast<void *>(&cEdithObjectAdapters::LoadOrQueueModel)},
    {"cEdithObject_vf45", 0x578f50, 32, 0x83bee681, reinterpret_cast<void *>(&cEdithObjectAdapters::ObjectRemoved)},
    {"cEdithObject_vf46", 0x579020, 32, 0x08c34763, reinterpret_cast<void *>(&cEdithObjectAdapters::OnPhaseAdvance)},
    {"cEdithObject_vf47", 0x579110, 32, 0x10b44c3c, reinterpret_cast<void *>(&cEdithObjectAdapters::UnidentifiedSlot47)},
    {"cEdithObject_vf48", 0x578ff0, 32, 0xd744d92f, reinterpret_cast<void *>(&cEdithObjectAdapters::LoadFromFileRef)},
    {"cEdithObject_vf49", 0x5791b0, 32, 0x230bfd3c, reinterpret_cast<void *>(&cEdithObjectAdapters::SaveToFileRef)},
    {"cEdithObject_vf112_4", 0x578d50, 32, 0xa27c0169, reinterpret_cast<void *>(&cEdithObjectAdapters::AddComponent)},
    {"cEdithObject_vf112_6", 0x578e90, 32, 0x8c0d2d91, reinterpret_cast<void *>(&cEdithObjectAdapters::QueryComponents)},
    {"cEdithObject_vf112_7", 0x579290, 32, 0xd1c05c69, reinterpret_cast<void *>(&cEdithObjectAdapters::RemoveComponent)},
    {"cEdithObject_vf112_8", 0x579250, 32, 0xaaa69da7, reinterpret_cast<void *>(&cEdithObjectAdapters::RemoveComponentById)},
    {"cEdithObject_vf112_9", 0x578e10, 32, 0xa9e74393, reinterpret_cast<void *>(&cEdithObjectAdapters::VisitComponents)},
    {"cEdithObject_vf112_10", 0x578ed0, 32, 0xb58ee8f3, reinterpret_cast<void *>(&cEdithObjectAdapters::CollectHelpers)},
    {"cEdithObject_vf112_11", 0x579140, 32, 0x8c296736, reinterpret_cast<void *>(&cEdithObjectAdapters::OnRunStarting)},
    {"cEdithObject_vf112_12", 0x5790b0, 32, 0x0f857913, reinterpret_cast<void *>(&cEdithObjectAdapters::OnResetMain)},
    {"cEdithObject_vf112_13", 0x579080, 32, 0xe9b18a07, reinterpret_cast<void *>(&cEdithObjectAdapters::OnResetComplete)},
    {"cEdithMTObject_vf752_6", 0x547520, 20, 0x08b1c25a, reinterpret_cast<void *>(&cEdithMTObjectAdapters::GetHost)},
    {"cEdithMTObject_QueryInterface", 0x548830, 32, 0xd78ec2fc, reinterpret_cast<void *>(&cEdithMTObjectAdapters::QueryInterface)},
    {"cEdithMTObject_vf232", 0x548630, 32, 0x21cbe67e, reinterpret_cast<void *>(&cEdithMTObjectAdapters::AppendRoomPortalLinks)},
};
REGISTER_HOOKS(kHooks);

} // namespace
