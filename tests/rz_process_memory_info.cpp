// rz::cRZProcessMemoryInfo (original vtable 0xda31e0): ctor 0x1baa57, Snapshot 0x1bbf19, the three counter getters
// 0x1bc1d2 / 0x1bc274 / 0x1bc1bd, the loader 0x1bc86c and the stand-in query 0x1ba010, against the originals with the
// imports pointed at recorders; and the realtime debug display getters 0x9c5afa / 0x9c5954 over a fake framework.
// The original keeps its query pointer in 0xff2460, ours in rz::gProcessMemoryQuery; both are set alike per case and
// compared by kind (stand-in, the fake, none).
// Narrowed: Snapshot is not compared with the stand-in as the query, because 0x1bbf19 never stores counters.cb (the
// stand-in's size check at 0x1ba018 then reads a stale stack word); the stand-in is compared directly instead.

#include <windows.h>
#include <psapi.h> // PROCESS_MEMORY_COUNTERS

#include "difftest.h"
#include "vt_pairs.h"
#include "worldfx.h"

#include "rz/ServiceGetters.h"
#include "rz/cRZProcessMemoryInfo.h"

#include <cstdint>
#include <cstring>
#include <random>
#include <vector>

extern "C" const uint8_t ts2_cRZProcessMemoryInfo_vt;
#pragma comment(linker, "/alternatename:_ts2_cRZProcessMemoryInfo_vt=??_7cRZProcessMemoryInfo@rz@@6B@")

namespace {

using Info = rz::cRZProcessMemoryInfo;

const vtpair::Entry kPairs[] = {
    {"cRZProcessMemoryInfo", 0xda31e0, [] { return static_cast<const void *>(&ts2_cRZProcessMemoryInfo_vt); }}};
REGISTER_VT_PAIRS(kPairs);

std::vector<uint32_t> gLog;
uint32_t gQueryAnswer, gSeed, gModule, gProc;
std::vector<MEMORY_BASIC_INFORMATION> gRegions;
size_t gNextRegion;
uintptr_t gLow, gHigh;

BOOL WINAPI FakeQuery(HANDLE process, PROCESS_MEMORY_COUNTERS *counters, DWORD size)
{
    gLog.insert(gLog.end(), {1, uint32_t(uintptr_t(process)), size});
    auto *words = reinterpret_cast<uint32_t *>(counters);
    std::mt19937 r(gSeed);
    for (int i = 1; i < 10; ++i) words[i] = r() % 4 == 0 ? 0 : r();
    return BOOL(gQueryAnswer);
}
HANDLE WINAPI FakeCurrentProcess() { return gLog.push_back(2), reinterpret_cast<HANDLE>(0x1234); }
HMODULE WINAPI FakeLoad(const char *name)
{
    gLog.push_back(3);
    for (; *name; ++name) gLog.push_back(uint8_t(*name));
    return reinterpret_cast<HMODULE>(uintptr_t(gModule));
}
FARPROC WINAPI FakeProc(HMODULE module, const char *name)
{
    gLog.insert(gLog.end(), {4, uint32_t(uintptr_t(module))});
    for (; *name; ++name) gLog.push_back(uint8_t(*name));
    return gProc ? reinterpret_cast<FARPROC>(&FakeQuery) : nullptr;
}
void WINAPI FakeSystemInfo(SYSTEM_INFO *info)
{
    gLog.push_back(5);
    std::memset(info, 0xcc, sizeof(*info));
    info->lpMinimumApplicationAddress = reinterpret_cast<void *>(gLow);
    info->lpMaximumApplicationAddress = reinterpret_cast<void *>(gHigh);
}
SIZE_T WINAPI FakeVirtualQuery(const void *address, MEMORY_BASIC_INFORMATION *out, SIZE_T size)
{
    gLog.insert(gLog.end(), {6, uint32_t(uintptr_t(address)), uint32_t(size)});
    if (gNextRegion == gRegions.size()) return 0;
    *out = gRegions[gNextRegion++];
    return sizeof(*out);
}

struct Slot {
    void **slot;
    void *old;
    Slot(difftest::Context &ctx, uint32_t rva, const void *fake) : slot(ctx.image.At<void *>(rva)), old(*slot)
    {
        *slot = const_cast<void *>(fake);
    }
    ~Slot() { *slot = old; }
};

struct Imports {
    Slot process, load, proc, info, query;
    explicit Imports(difftest::Context &ctx)
        : process(ctx, 0xd9a1b8, reinterpret_cast<const void *>(&FakeCurrentProcess)),
          load(ctx, 0xd9a128, reinterpret_cast<const void *>(&FakeLoad)),
          proc(ctx, 0xd9a124, reinterpret_cast<const void *>(&FakeProc)),
          info(ctx, 0xd9a1c4, reinterpret_cast<const void *>(&FakeSystemInfo)),
          query(ctx, 0xd9a1cc, reinterpret_cast<const void *>(&FakeVirtualQuery))
    {
    }
};

enum Kind { kStandIn, kFake, kNone };

void SetQuery(difftest::Context &ctx, Kind kind)
{
    *ctx.image.At<void *>(0xff2460) = kind == kStandIn ? ctx.image.At<void>(0x1ba010)
                                      : kind == kFake  ? reinterpret_cast<void *>(&FakeQuery)
                                                       : nullptr;
    rz::gProcessMemoryQuery = kind == kStandIn ? &rz::ScanProcessMemory : kind == kFake ? &FakeQuery : nullptr;
}
int OriginalKind(difftest::Context &ctx)
{
    void *const q = *ctx.image.At<void *>(0xff2460);
    return q == ctx.image.At<void>(0x1ba010) ? kStandIn : q == reinterpret_cast<void *>(&FakeQuery) ? kFake : q ? -1 : kNone;
}
int OurKind()
{
    return rz::gProcessMemoryQuery == &rz::ScanProcessMemory ? kStandIn
           : rz::gProcessMemoryQuery == &FakeQuery           ? kFake
           : rz::gProcessMemoryQuery                         ? -1
                                                             : kNone;
}

// The globals of both sides, put back afterwards.
struct Globals {
    difftest::Context &ctx;
    void *cell;
    rz::ProcessMemoryQuery ours;
    HMODULE module;
    explicit Globals(difftest::Context &c)
        : ctx(c), cell(*c.image.At<void *>(0xff2460)), ours(rz::gProcessMemoryQuery), module(ts2_rva_10caff4)
    {
    }
    ~Globals()
    {
        *ctx.image.At<void *>(0xff2460) = cell;
        rz::gProcessMemoryQuery = ours;
        ts2_rva_10caff4 = module;
    }
};

} // namespace

DIFF_TEST(ProcessMemory_Ctor, 0x1baa57)
{
    alignas(4) uint8_t a[0x1c], b[0x1c];
    std::memset(a, 0x5a, sizeof(a));
    std::memset(b, 0x5a, sizeof(b));
    auto original = ctx.Original<void *(__fastcall *)(void *)>(0x1baa57);
    void *const returned = original(a);
    new (b) Info;
    ++ctx.cases;
    uint32_t vtable;
    std::memcpy(&vtable, b, 4);
    if (returned != a || std::memcmp(a + 4, b + 4, sizeof(a) - 4) != 0 || vtable != uint32_t(uintptr_t(&ts2_cRZProcessMemoryInfo_vt)))
        ctx.Fail("construction differs");
}

DIFF_TEST(ProcessMemory_Loader, 0x1bc86c)
{
    Globals globals(ctx);
    Imports imports(ctx);
    auto original = ctx.Original<void(__cdecl *)()>(0x1bc86c);
    for (int mask = 0; mask < 24; ++mask) {
        const Kind kind = Kind(mask % 3);
        const uint32_t handle = (mask / 3) % 2 ? 0x7000 : 0;
        gModule = (mask / 6) % 2 ? 0x8000 : 0;
        gProc = (mask / 12) % 2;
        SetQuery(ctx, kind);
        ts2_rva_10caff4 = reinterpret_cast<HMODULE>(uintptr_t(handle));
        gLog.clear();
        original();
        const std::vector<uint32_t> log = gLog;
        const int after = OriginalKind(ctx);
        const HMODULE module = ts2_rva_10caff4;
        SetQuery(ctx, kind);
        ts2_rva_10caff4 = reinterpret_cast<HMODULE>(uintptr_t(handle));
        gLog.clear();
        rz::LoadProcessMemoryQuery();
        ++ctx.cases;
        if (log != gLog || after != OurKind() || module != ts2_rva_10caff4) ctx.Fail("loader case %d differs", mask);
    }
}

DIFF_TEST(ProcessMemory_Snapshot, 0x1bbf19)
{
    Globals globals(ctx);
    Imports imports(ctx);
    auto original = ctx.Original<bool(__fastcall *)(void *, void *, uint32_t *)>(0x1bbf19);
    std::mt19937 r(0x1bbf19);
    for (int i = 0; i < 2000; ++i) {
        const Kind kind = i % 5 == 0 ? kNone : kFake;
        gQueryAnswer = r() % 4 != 0;
        gSeed = r();
        const bool wantOut = r() % 3 != 0;
        Info ours;
        uint32_t a[6], outA[6], outB[6];
        auto *words = reinterpret_cast<uint32_t *>(&ours);
        for (int w = 1; w < 6; ++w) a[w] = words[w] = r();
        std::memset(outA, 0x33, sizeof(outA));
        std::memset(outB, 0x33, sizeof(outB));
        SetQuery(ctx, kind);
        gLog.clear();
        const bool ra = original(a, nullptr, wantOut ? outA : nullptr);
        const std::vector<uint32_t> log = gLog;
        gLog.clear();
        const bool rb = ours.Snapshot(wantOut ? reinterpret_cast<Info::Usage *>(outB) : nullptr);
        ++ctx.cases;
        if (ra != rb || log != gLog || std::memcmp(a + 1, words + 1, 20) != 0 || std::memcmp(outA, outB, sizeof(outA)) != 0)
            ctx.Fail("snapshot case %d differs", i);
    }
}

DIFF_TEST(ProcessMemory_Getters, 0x1bc1d2)
{
    Globals globals(ctx);
    Imports imports(ctx);
    struct Getter {
        uint32_t rva;
        uint32_t (Info::*ours)();
        int word;
    };
    const Getter getters[] = {{0x1bc1d2, &Info::WorkingSetBytes, 1},   {0x1bc1e7, &Info::PeakWorkingSetBytes, 2},
                              {0x1bc274, &Info::PagefileBytes, 3},     {0x1bc289, &Info::PeakPagefileBytes, 4},
                              {0x1bc1bd, &Info::PageFaultCount, 5}};
    std::mt19937 r(0x1bc1d2);
    for (int i = 0; i < 2500; ++i) {
        const Getter &g = getters[i % 5];
        auto original = ctx.Original<uint32_t(__fastcall *)(void *)>(g.rva);
        gQueryAnswer = r() % 4 != 0;
        gSeed = r();
        Info ours;
        uint32_t a[6];
        auto *words = reinterpret_cast<uint32_t *>(&ours);
        for (int w = 1; w < 6; ++w) a[w] = words[w] = r() % 2 ? 0 : r();
        SetQuery(ctx, kFake);
        gLog.clear();
        const uint32_t ra = original(a);
        const std::vector<uint32_t> log = gLog;
        gLog.clear();
        const uint32_t rb = (ours.*g.ours)();
        ++ctx.cases;
        if (ra != rb || log != gLog || std::memcmp(a + 1, words + 1, 20) != 0) ctx.Fail("getter %x case %d differs", g.rva, i);
    }
}

DIFF_TEST(ProcessMemory_ScanStandIn, 0x1ba010)
{
    Imports imports(ctx);
    auto original = ctx.Original<rz::ProcessMemoryQuery>(0x1ba010);
    std::mt19937 r(0x1ba010);
    for (int i = 0; i < 3000; ++i) {
        gLow = 0x10000 * (1 + r() % 3);
        gHigh = gLow + 0x1000 * (r() % 40);
        gRegions.clear();
        const size_t count = r() % 12;
        for (size_t n = 0; n < count; ++n) {
            MEMORY_BASIC_INFORMATION m{};
            m.RegionSize = 0x1000 * (1 + r() % 8);
            m.State = r() % 3 ? MEM_COMMIT : MEM_RESERVE;
            m.Type = r() % 3 ? MEM_PRIVATE : MEM_IMAGE;
            gRegions.push_back(m);
        }
        PROCESS_MEMORY_COUNTERS a, b;
        std::memset(&a, 0x77, sizeof(a));
        const DWORD sizes[] = {0, 0x27, 0x28, 0x29, 0x1000};
        a.cb = sizes[r() % 5];
        b = a;
        gNextRegion = 0;
        gLog.clear();
        const BOOL ra = original(nullptr, &a, 0x28);
        const std::vector<uint32_t> log = gLog;
        gNextRegion = 0;
        gLog.clear();
        const BOOL rb = rz::ScanProcessMemory(nullptr, &b, 0x28);
        ++ctx.cases;
        if (ra != rb || log != gLog || std::memcmp(&a, &b, sizeof(a)) != 0) ctx.Fail("scan case %d differs", i);
    }
}

namespace {

struct FakeObject {
    void *const *vt;
};
void *gObjectSlots[8];
FakeObject gFramework{gObjectSlots}, gDisplay{gObjectSlots};
void *gServiceAnswer;

bool __fastcall FakeGetSystemService(FakeObject *, void *, uint32_t id, uint32_t iid, void **out)
{
    gLog.insert(gLog.end(), {7, id, iid, uint32_t(uintptr_t(*out))});
    *out = gServiceAnswer;
    return true;
}
uint32_t __fastcall FakeRelease(FakeObject *self, void *) { return gLog.push_back(self == &gDisplay ? 8u : 9u), 0u; }

} // namespace

DIFF_TEST(RealtimeDebugDisplay_Getters, 0x9c5afa)
{
    gObjectSlots[2] = reinterpret_cast<void *>(&FakeRelease);
    gObjectSlots[5] = reinterpret_cast<void *>(&FakeGetSystemService);
    worldfx::Scope scope;
    auto original = ctx.Original<void *(__cdecl *)()>(0x9c5afa);
    for (int mask = 0; mask < 8; ++mask) {
        FakeObject *const cached = mask & 1 ? &gDisplay : nullptr;
        scope.Set(0x10c9378, mask & 2 ? &gFramework : nullptr);
        gServiceAnswer = mask & 4 ? &gDisplay : nullptr;
        scope.Set(0x10f51a0, cached);
        gLog.clear();
        void *const a = original();
        const std::vector<uint32_t> log = gLog;
        void *const cellA = *ctx.image.At<void *>(0x10f51a0);
        scope.Set(0x10f51a0, cached);
        gLog.clear();
        void *const b = GetCachedRealtimeDebugDisplay();
        ++ctx.cases;
        if (a != b || log != gLog || cellA != *ctx.image.At<void *>(0x10f51a0)) ctx.Fail("getter mask %d differs", mask);
    }
    // 0x9c5954, the holder query.
    auto query = ctx.Original<void **(__fastcall *)(void **)>(0x9c5954);
    for (int mask = 0; mask < 4; ++mask) {
        scope.Set(0x10c9378, mask & 1 ? &gFramework : nullptr);
        gServiceAnswer = mask & 2 ? &gDisplay : nullptr;
        void *a = &gFramework, *b = &gFramework;
        gLog.clear();
        void **const ra = query(&a);
        const std::vector<uint32_t> log = gLog;
        gLog.clear();
        void **const rb = QueryServiceInto<kRealtimeDebugDisplayService, kRealtimeDebugDisplayIid>(&b);
        ++ctx.cases;
        if (ra != &a || rb != &b || a != b || log != gLog) ctx.Fail("holder query mask %d differs", mask);
    }
}
