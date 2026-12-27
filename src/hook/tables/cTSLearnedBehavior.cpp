#include "hook/hooks.h"
#include "ts/cTSLearnedBehavior.h"

namespace {

#define ADAPTER(name) reinterpret_cast<void *>(&cTSLearnedBehaviorAdapters::name)
#define COLLECTOR(name) reinterpret_cast<void *>(&cTSLearnedBehaviorsAdapters::name)

const HookSpec kHooks[] = {
    {"cTSLearnedBehavior_DeletingDestructor", 0x55c780, 32, 0x45e95645, ADAPTER(DeletingDestructor)},
    {"cTSLearnedBehavior_QueryInterface", 0x55d2f0, 32, 0x1e96e053, ADAPTER(QueryInterface)},
    {"cTSLearnedBehavior_GetKind", 0x55cf70, 32, 0x47d6e36f, ADAPTER(GetKind)},
    {"cTSLearnedBehavior_IsLearned", 0x55d1c0, 11, 0x698e0c01, ADAPTER(IsLearned)},
    {"cTSLearnedBehavior_GetName", 0x55ced0, 32, 0xd9eef9cc, ADAPTER(GetName)},
    {"cTSLearnedBehavior_GetDescription", 0x55cc50, 32, 0xd9eef9cc, ADAPTER(GetDescription)},
    {"cTSLearnedBehavior_GetObjectData", 0x55cf60, 12, 0xba189ba3, ADAPTER(GetObjectData)},
    {"cTSLearnedBehaviors_Construct", 0x55c6d0, 32, 0x5a3a9291, COLLECTOR(Construct)},
    {"cTSLearnedBehaviors_Destruct", 0x55c730, 32, 0x19930163, COLLECTOR(Destruct)},
    {"cTSLearnedBehaviors_QueryInterface", 0x55d340, 22, 0x0d7ad101, COLLECTOR(QueryInterface)},
    {"cTSLearnedBehaviors_Collect", 0x55cce0, 32, 0x72ae253a, COLLECTOR(Collect)},
    {"cTSLearnedBehaviors_HasKind", 0x55cfe0, 32, 0xd8e371f4, COLLECTOR(HasKind)},
    {"cTSLearnedBehaviors_CollectRequiredCommands", 0x55c810, 32, 0xf5816c0f, COLLECTOR(CollectRequiredCommands)}, // eax-ignored: void
    {"cTSLearnedBehaviors_IsTargetCoolingDown", 0x55d1d0, 32, 0x032d69c8, COLLECTOR(IsTargetCoolingDown)},
};
REGISTER_HOOKS(kHooks);

} // namespace
