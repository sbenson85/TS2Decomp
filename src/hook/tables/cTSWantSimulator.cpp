#include "hook/hooks.h"
#include "ts/cTSWantSimulator.h"

namespace {

void __fastcall MemoryListDestructAdapter(MemoryList *self, void *)
{
    self->~MemoryList();
}

// Functions only the game's vtables (or original code reached only through them) reach have no entry (lane GT, 34: 30 slots,
// the deleting destructor, RestartTick, WantMemoryStore::AddToIds, WantFloatText): their originals are trapped under
// Hooks.cTSWantSimulator_Construct=1 ("in_effect": "callers").
const HookSpec kHooks[] = {
    {"cTSWantSimulator_Construct", 0x4855d0, 32, 0x69dcee90, reinterpret_cast<void *>(&cTSWantSimulatorAdapters::Construct)},
    {"cTSWantSimulator_Destruct", 0x485ba0, 32, 0x4ef1810e, reinterpret_cast<void *>(&cTSWantSimulatorAdapters::Destruct)},
    {"cTSWantSimulator_Release", 0x494800, 26, 0xba9c5405, reinterpret_cast<void *>(&cTSWantSimulatorAdapters::Release)},
    {"cTSWantSimulator_PositiveAttributeA1", 0x48de30, 32, 0x290ca0d3, reinterpret_cast<void *>(&cTSWantSimulatorAdapters::PositiveAttributeA1)},
    {"cTSWantSimulator_TogglePaused", 0x497460, 17, 0xa91b62a3, reinterpret_cast<void *>(&cTSWantSimulatorAdapters::TogglePaused)},
    {"cTSWantSimulator_IsPaused", 0x496920, 7, 0xee471211, reinterpret_cast<void *>(&cTSWantSimulatorAdapters::IsPaused)},
    {"WantMemoryStore_Construct", 0x5509c0, 32, 0x806377ae, MemberAddress(&WantMemoryStore::Construct)},
    {"WantMemoryStore_Destruct", 0x550b70, 32, 0x68aeda8d, MemberAddress(&WantMemoryStore::Destruct)},
    {"WantMemoryStore_Clear", 0x5516d0, 32, 0xfbc0845e, MemberAddress(&WantMemoryStore::Clear)},
    {"WantMemoryStore_SyncTick", 0x551360, 26, 0x1d786efb, MemberAddress(&WantMemoryStore::SyncTick)},
    {"WantMemoryStore_AddMemory", 0x550cb0, 32, 0x314c786e, MemberAddress(&WantMemoryStore::AddMemory)},
    {"WantMemoryStore_Read", 0x551380, 32, 0xd36d36d8, MemberAddress(&WantMemoryStore::Read)},
    {"WantMemoryStore_Write", 0x551700, 32, 0x410abc2d, MemberAddress(&WantMemoryStore::Write)},
    {"cTSWantSimulator_GetMemoryStore", 0x48d650, 32, 0x8f6e5989, reinterpret_cast<void *>(&cTSWantSimulatorAdapters::GetMemoryStore)},
    {"cTSWantSimulator_AddDefaultMemory", 0x486310, 32, 0x4f86aeec, reinterpret_cast<void *>(&cTSWantSimulatorAdapters::AddDefaultMemory)},
    {"cTSWantSimulator_IsWantAllowed", 0x48e2f0, 32, 0x8e85baeb, reinterpret_cast<void *>(&cTSWantSimulatorAdapters::IsWantAllowed)},
    {"cTSWantSimulator_WriteSimWants", 0x4983a0, 32, 0x8566e4b2, reinterpret_cast<void *>(&cTSWantSimulatorAdapters::WriteSimWants)},
    {"cTSWantSimulator_ReadSimWants", 0x492970, 32, 0xbdc46d83, reinterpret_cast<void *>(&cTSWantSimulatorAdapters::ReadSimWants)},
    {"cTSWantSimulator_ReadSimRecord", 0x492ea0, 32, 0xf6e5cd31, reinterpret_cast<void *>(&cTSWantSimulatorAdapters::ReadSimRecord)},
    {"WantSimContext_WantSimContext", 0x4854b0, 32, 0x447a55f4, MemberAddress(&WantSimContext::Construct)},
    {"cTSWantSimulator_DeleteSim", 0x487be0, 32, 0x1c0f75fb, reinterpret_cast<void *>(&cTSWantSimulatorAdapters::DeleteSim)},
    {"cTSWantSimulator_vf55", 0x48d1e0, 32, 0xbb083766, reinterpret_cast<void *>(&cTSWantSimulatorAdapters::FlushUpdates)},
    {"cTSWantSimulator_vf23", 0x48dfc0, 8, 0x99e85cbe, reinterpret_cast<void *>(&cTSWantSimulatorAdapters::GetWantDefinition)},
    {"cTSWantSimulator_vf24", 0x48dfd0, 8, 0x9733d48c, reinterpret_cast<void *>(&cTSWantSimulatorAdapters::GetWantDefinitions)},
    {"FUN_a048df40", 0x48df40, 32, 0xbbdd6670, &cTSWantSimulatorAdapters::FindWantObject},
    {"FUN_a0551320", 0x551320, 32, 0x28423e72, MemberAddress(&WantMemoryStore::AdvanceToTick)},
    {"FUN_a0550d80", 0x550d80, 32, 0x2207e30b, MemberAddress(&WantMemoryStore::CollectMemories)},
    {"WantMemoryStore_CollectMemoriesForGuid", 0x550ff0, 32, 0x260cd276, MemberAddress(&WantMemoryStore::CollectMemoriesForGuid)}, // eax-ignored: void
    {"FUN_a05516a0", 0x5516a0, 32, 0xf19e86d3, MemberAddress(&WantMemoryStore::RestartIds)},
    // Lane GF: the helpers of slot 52 (0x489210 itself has no hook: only the vtable refers to it).
    {"WantSimContext_Assign", 0x485e40, 32, 0xdb7ccf37, MemberAddress(&WantSimContext::Assign)},
    {"cTSWantSimulator_IndexOfMatch", 0x48ce50, 32, 0xefaa3360, MemberAddress<&cTSWantSimulator::IndexOfMatch>()},
    {"WantInstanceParam_Construct", 0x54e500, 22, 0xe69b2739, MemberAddress(&WantInstanceParam::Construct)},
    // Lane 261221aa: bottom-up leaf helpers (src/ts/cTSWantSimulatorLeaves.cpp).
    {"WantRefList_Assign", 0x483930, 32, 0x2aa66237, MemberAddress(&WantRefList::Assign)},
    {"WantQuoteCsv", 0x498d20, 32, 0x207a94d7, reinterpret_cast<void *>(&WantQuoteCsv)},
    {"WantCompareByIdAsc", 0x487bc0, 28, 0xe411a723, reinterpret_cast<void *>(&WantCompareByIdAsc)},
    {"WantCompareByWeightDesc", 0x487b90, 32, 0x230e4ba2, reinterpret_cast<void *>(&WantCompareByWeightDesc)},
    {"WantCopyMemoryNodes", 0x484fe0, 32, 0xde39a7f1, reinterpret_cast<void *>(&WantCopyMemoryNodes)},
    {"WantRefList_AssignFromMemoryNodes", 0x4850c0, 32, 0x1167ab32, MemberAddress(&WantRefList::AssignFromMemoryNodes)},
    {"WantMemoryStore_CollectMatchingMemories", 0x551220, 32, 0x261de9fc, MemberAddress(&WantMemoryStore::CollectMatchingMemories)},
    {"MemoryList_Destruct", 0x485a20, 32, 0xc53b9454, reinterpret_cast<void *>(&MemoryListDestructAdapter)},
    {"WantGetSecondaryAspiration", 0x54add0, 32, 0x84014526, reinterpret_cast<void *>(&WantGetSecondaryAspiration)},
    {"WantLerpFactor", 0x499110, 32, 0xe6e76c9f, reinterpret_cast<void *>(&WantLerpFactor)},
    {"WantBuildInstanceParam", 0x491e80, 32, 0xee9c0f6d, reinterpret_cast<void *>(&WantBuildInstanceParam)},
    // Lane 261221af: gathering, scoring and choosing wants (src/ts/cTSWantSimulatorScoring.cpp).
    {"cTSWantSimulator_GatherCandidates", 0x4978e0, 32, 0xf0425afd, MemberAddress<&cTSWantSimulator::GatherCandidates>()},
    {"WantMemoryStore_CollectMemoriesForNode", 0x5510f0, 32, 0xeb5152df, MemberAddress(&WantMemoryStore::CollectMemoriesForNode)},
    {"cTSWantSimulator_ScoreCandidates", 0x492160, 32, 0x88503698, MemberAddress<&cTSWantSimulator::ScoreCandidates>()},
    {"cTSWantSimulator_ScoreWant", 0x4865b0, 32, 0xf7fedb95, MemberAddress<&cTSWantSimulator::ScoreWant>()},
    {"cTSWantSimulator_ChooseWants", 0x495650, 32, 0x1ed200e3, MemberAddress<&cTSWantSimulator::ChooseWants>()},
    {"cTSWantSimulator_PlaceWant", 0x495990, 32, 0xe94bdd6a, MemberAddress<&cTSWantSimulator::PlaceWant>()},
    {"cTSWantSimulator_PassesCheckTree", 0x48dfe0, 32, 0x6c88b1fd, MemberAddress<&cTSWantSimulator::PassesCheckTree>()},
    {"cTSWantSimulator_IndexOfMatchingEvent", 0x48cdf0, 32, 0xefaa3360, MemberAddress<&cTSWantSimulator::IndexOfMatchingEvent>()},
    // Lane 261221an: the factory and the helpers of slots 25 to 54 (src/ts/cTSWantSimulatorSlots.cpp).
    {"cTSWantSimulator_Create", 0x48d210, 32, 0x3dfda68d, reinterpret_cast<void *>(&cTSWantSimulator::Create)},
    {"WantInstanceParam_Matches", 0x54e620, 32, 0xe45b5bc8, MemberAddress(&WantInstanceParam::Matches)},
    {"WantClampInfluence", 0x496a20, 32, 0x72387606, reinterpret_cast<void *>(&WantClampInfluence)},
    {"cTSWantSimulator_ApplyScore", 0x487250, 32, 0x67dea01a, MemberAddress<&cTSWantSimulator::ApplyScore>()},
    {"cTSWantSimulator_CollectSimArray", 0x48dcc0, 32, 0x87313ec9, MemberAddress<&cTSWantSimulator::CollectSimArray>()},
    {"cTSWantSimulator_RecordEvent", 0x491140, 32, 0x55390fc5, MemberAddress<&cTSWantSimulator::RecordEvent>()},
    {"cTSWantSimulator_SnapshotWants", 0x4963e0, 32, 0x13460f88, reinterpret_cast<void *>(&cTSWantSimulatorAdapters::SnapshotWants)},
    {"cTSWantSimulator_RunFeedbackTree", 0x491bb0, 32, 0x1fe1317e, MemberAddress<&cTSWantSimulator::RunFeedbackTree>()},
    {"cTSWantSimulator_ChooseLifetimeWant", 0x487790, 32, 0x8e03fbd2, MemberAddress<&cTSWantSimulator::ChooseLifetimeWant>()},
    {"cTSWantSimulator_CollectVisibleWants", 0x495360, 32, 0x03f7c7d1, MemberAddress<&cTSWantSimulator::CollectVisibleWants>()},
    // Lane 261221as: the helpers of the want tree test tools (src/ts/cTSWantSimulatorSliceB.cpp).
    {"cTSWantSimulator_LoadTestWants", 0x493730, 32, 0x1804ef18, MemberAddress<&cTSWantSimulator::LoadTestWants>()},
    {"cTSWantSimulator_SaveTestWants", 0x4987c0, 32, 0x9c6ed1db, MemberAddress<&cTSWantSimulator::SaveTestWants>()},
    {"cTSWantSimulator_ChooseTestWants", 0x48ceb0, 32, 0xc5c15ce0, MemberAddress<&cTSWantSimulator::ChooseTestWants>()},
    // Lane 261222i: the update (src/ts/cTSWantSimulatorUpdate.cpp) and the two helpers it had out of line.
    {"cTSWantSimulator_RunUpdate", 0x4880b0, 32, 0xe66d0989, MemberAddress<&cTSWantSimulator::RunUpdate>()},
    {"cTSWantSimulator_AgeUnusedMemories", 0x4921e0, 32, 0x0971b6d6, MemberAddress<&cTSWantSimulator::AgeUnusedMemories>()},
    {"WantRefList_CopyAssign", 0x485e10, 32, 0x9fa8a7b9, MemberAddress(&WantRefList::operator=)},
    {"WantSimContext_Destruct", 0x257a90, 32, 0x9595ffd0, MemberAddress(&WantSimContext::Destruct)},
};
REGISTER_HOOKS(kHooks);

} // namespace
