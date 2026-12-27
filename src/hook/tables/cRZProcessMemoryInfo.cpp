#include "hook/hooks.h"
#include "rz/cRZProcessMemoryInfo.h"

#include <new>

namespace {

// 0x1baa57's shape: __thiscall on raw storage, the object returned.
rz::cRZProcessMemoryInfo *__fastcall Construct(void *self) { return new (self) rz::cRZProcessMemoryInfo; }

const HookSpec kHooks[] = {
    {"cRZProcessMemoryInfo_ctor", 0x1baa57, 21, 0x5578d1d3, reinterpret_cast<void *>(&Construct)},
    {"cRZProcessMemoryInfo_Snapshot", 0x1bbf19, 32, 0x00349c76, MemberAddress(&rz::cRZProcessMemoryInfo::Snapshot)},
    {"cRZProcessMemoryInfo_WorkingSetBytes", 0x1bc1d2, 21, 0x25f86e35, MemberAddress(&rz::cRZProcessMemoryInfo::WorkingSetBytes)},
    {"cRZProcessMemoryInfo_PeakWorkingSetBytes", 0x1bc1e7, 21, 0x6d9743a7, MemberAddress(&rz::cRZProcessMemoryInfo::PeakWorkingSetBytes)},
    {"cRZProcessMemoryInfo_PagefileBytes", 0x1bc274, 21, 0x5e000a36, MemberAddress(&rz::cRZProcessMemoryInfo::PagefileBytes)},
    {"cRZProcessMemoryInfo_PeakPagefileBytes", 0x1bc289, 21, 0xec6eba4a, MemberAddress(&rz::cRZProcessMemoryInfo::PeakPagefileBytes)},
    {"cRZProcessMemoryInfo_PageFaultCount", 0x1bc1bd, 21, 0xad0faed3, MemberAddress(&rz::cRZProcessMemoryInfo::PageFaultCount)},
    {"ScanProcessMemory", 0x1ba010, 32, 0x5a3c3fc2, reinterpret_cast<void *>(&rz::ScanProcessMemory)},
    {"LoadProcessMemoryQuery", 0x1bc86c, 32, 0x174f74e1, reinterpret_cast<void *>(&rz::LoadProcessMemoryQuery)},
};
REGISTER_HOOKS(kHooks);

} // namespace
