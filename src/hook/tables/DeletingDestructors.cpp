#include "hook/hooks.h"
#include "gz/cIEventHeader.h"
#include "misc/DeletingDestructors.h"
#include "sg/cCompositionTreeIterators.h"

namespace {

using A = DeletingDestructorAdapters;

const HookSpec kHooks[] = {
    {"AVcBranchNodesNoFilter_A0x56c0fdbf_vf1", 0xa35070, 32, 0xe7e39cf3, reinterpret_cast<void *>(&nGZSceneGraph::cBranchNodesNoFilterAdapters::DeletingDestructor)},
    {"nGZEvent_cIEventHeader_vf0", 0x154e80, 32, 0xf517faa2, reinterpret_cast<void *>(&nGZEvent::cIEventHeaderAdapters::DeletingDestructor)},
    {"HTTPMessage_vf0", 0x98da4f, 32, 0xdfd0464c, reinterpret_cast<void *>(&A::DeleteHTTPMessage)},
    {"cRZProcessMemoryInfo_Destruct", 0x1bab4e, 7, 0x13bd6ac0, reinterpret_cast<void *>(&A::DestroyProcessMemoryInfo)},
    {"cRZProcessMemoryInfo_vf0", 0x1babf3, 31, 0xb520f935, reinterpret_cast<void *>(&A::DeleteProcessMemoryInfo)},
    {"cTSRampGenerator_Destruct", 0x7d86ef, 7, 0x9460c3cb, reinterpret_cast<void *>(&A::DestroyNotificationRamp)},
    {"cTSRampGenerator_vf0", 0x7d86f6, 31, 0xb36496a4, reinterpret_cast<void *>(&A::DeleteNotificationRamp)},
    {"cITSUIModeObject_vf0", 0x61aa47, 32, 0x1ee19ab8, reinterpret_cast<void *>(&A::DeleteUIModeObject)},
};
REGISTER_HOOKS(kHooks);

} // namespace
