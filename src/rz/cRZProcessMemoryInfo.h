#pragma once
#include "game/owned.h"

// <windows.h> stays out of this header (its `near` / `far` macros reach every includer of cSceneManager.h).
struct HINSTANCE__;
struct _PROCESS_MEMORY_COUNTERS;

#include <cstdint>

// The module handle of psapi.dll, loaded on the first snapshot (0x1bc86c) and freed by a static destructor
// (app/StaticInitHT.cpp, slot 100).
TS2_OWNED_STATIC(HINSTANCE__ *, 10caff4);

namespace rz {

// GetProcessMemoryInfo's shape.
using ProcessMemoryQuery = int(__stdcall *)(void *process, _PROCESS_MEMORY_COUNTERS *counters, unsigned long size);

// 0x1ba010: the stand-in used until psapi.dll supplies the real query (or for good, where there is none): it adds up
// the process's committed private regions and reports that as the pagefile usage, with every other counter zero.
int __stdcall ScanProcessMemory(void *process, _PROCESS_MEMORY_COUNTERS *counters, unsigned long size);

// The query in use (the original's cell 0xff2460, which only 0x1bbf19 and 0x1bc86c touch). Starts as the stand-in.
extern ProcessMemoryQuery gProcessMemoryQuery;

// 0x1bc86c: while the query is still the stand-in, loads psapi.dll and takes its GetProcessMemoryInfo (which may be
// null, leaving no query at all).
void LoadProcessMemoryQuery();

// The process's memory counters as last sampled (original vtable 0xda31e0: only the destructor).
class cRZProcessMemoryInfo {
public:
    struct Usage {
        uint32_t mWorkingSet = 0;
        uint32_t mPeakWorkingSet = 0;
        uint32_t mPagefile = 0;
        uint32_t mPeakPagefile = 0;
        uint32_t mPageFaults = 0;
    };

    cRZProcessMemoryInfo() = default; // 0x1baa57
    virtual ~cRZProcessMemoryInfo() = default;

    // 0x1bbf19: samples the counters; they keep their values when the query fails. Copies them to `out` when one is
    // given, and answers whether the query worked.
    bool Snapshot(Usage *out);

    // 0x1bc1d2, 0x1bc1e7, 0x1bc274, 0x1bc289, 0x1bc1bd: one counter, sampling first while it is still zero.
    uint32_t WorkingSetBytes();
    uint32_t PeakWorkingSetBytes();
    uint32_t PagefileBytes();
    uint32_t PeakPagefileBytes();
    uint32_t PageFaultCount();

    const Usage &Counters() const { return mUsage; }

private:
    Usage mUsage;
};
static_assert(sizeof(cRZProcessMemoryInfo) == 0x18, "layout: vtable and five counters");

} // namespace rz
