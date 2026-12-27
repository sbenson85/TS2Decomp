#include "rz/cRZProcessMemoryInfo.h"

#include <windows.h>
#include <psapi.h> // PROCESS_MEMORY_COUNTERS

#include "game/import_slots.h"

namespace rz {

namespace {
constexpr IatSlot kIatGetCurrentProcess = &ts2_rva_d9a1b8, kIatGetSystemInfo = &ts2_rva_d9a1c4;
constexpr IatSlot kIatVirtualQuery = &ts2_rva_d9a1cc;
constexpr IatSlot kIatLoadLibraryA = &ts2_rva_d9a128, kIatGetProcAddress = &ts2_rva_d9a124;
} // namespace

ProcessMemoryQuery gProcessMemoryQuery = &ScanProcessMemory;

int __stdcall ScanProcessMemory(void *, PROCESS_MEMORY_COUNTERS *counters, unsigned long)
{
    if (counters->cb < sizeof(PROCESS_MEMORY_COUNTERS)) return FALSE;
    *counters = PROCESS_MEMORY_COUNTERS{counters->cb};

    SYSTEM_INFO system;
    ImportSlot<decltype(&::GetSystemInfo), kIatGetSystemInfo>()(&system);
    MEMORY_BASIC_INFORMATION region{};
    uint32_t committed = 0;
    auto address = reinterpret_cast<uintptr_t>(system.lpMinimumApplicationAddress);
    const auto last = reinterpret_cast<uintptr_t>(system.lpMaximumApplicationAddress);
    while (address <= last) {
        if (!ImportSlot<decltype(&::VirtualQuery), kIatVirtualQuery>()(reinterpret_cast<const void *>(address),
                                                                         &region, sizeof(region)))
            break;
        if (region.State == MEM_COMMIT && region.Type == MEM_PRIVATE) committed += region.RegionSize;
        address += region.RegionSize;
    }
    counters->PagefileUsage = committed;
    return TRUE;
}

void LoadProcessMemoryQuery()
{
    if (gProcessMemoryQuery != &ScanProcessMemory) return;
    HMODULE &psapi = ts2_rva_10caff4;
    if (!psapi) {
        psapi = ImportSlot<decltype(&::LoadLibraryA), kIatLoadLibraryA>()("psapi.dll");
        if (!psapi) return;
    }
    gProcessMemoryQuery = reinterpret_cast<ProcessMemoryQuery>(
        ImportSlot<decltype(&::GetProcAddress), kIatGetProcAddress>()(psapi, "GetProcessMemoryInfo"));
}

bool cRZProcessMemoryInfo::Snapshot(Usage *out)
{
    bool sampled = false;
    LoadProcessMemoryQuery();
    if (gProcessMemoryQuery) {
        // Deviation: 0x1bbf19 leaves cb unset, which the stand-in (0x1ba010) tests; ours sets it.
        PROCESS_MEMORY_COUNTERS counters{};
        counters.cb = sizeof(counters);
        HANDLE process = ImportSlot<decltype(&::GetCurrentProcess), kIatGetCurrentProcess>()();
        if (gProcessMemoryQuery(process, &counters, sizeof(counters))) {
            sampled = true;
            mUsage.mWorkingSet = counters.WorkingSetSize;
            mUsage.mPeakWorkingSet = counters.PeakWorkingSetSize;
            mUsage.mPagefile = counters.PagefileUsage;
            mUsage.mPeakPagefile = counters.PeakPagefileUsage;
            mUsage.mPageFaults = counters.PageFaultCount;
        }
    }
    if (out) *out = mUsage;
    return sampled;
}

uint32_t cRZProcessMemoryInfo::WorkingSetBytes()
{
    if (!mUsage.mWorkingSet) Snapshot(nullptr);
    return mUsage.mWorkingSet;
}

uint32_t cRZProcessMemoryInfo::PeakWorkingSetBytes()
{
    if (!mUsage.mPeakWorkingSet) Snapshot(nullptr);
    return mUsage.mPeakWorkingSet;
}

uint32_t cRZProcessMemoryInfo::PagefileBytes()
{
    if (!mUsage.mPagefile) Snapshot(nullptr);
    return mUsage.mPagefile;
}

uint32_t cRZProcessMemoryInfo::PeakPagefileBytes()
{
    if (!mUsage.mPeakPagefile) Snapshot(nullptr);
    return mUsage.mPeakPagefile;
}

uint32_t cRZProcessMemoryInfo::PageFaultCount()
{
    if (!mUsage.mPageFaults) Snapshot(nullptr);
    return mUsage.mPageFaults;
}

} // namespace rz
