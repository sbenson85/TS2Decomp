// The sampling profiler (host/shared/profiler.h; TS2HOST_PROFILE, host/control_profile.cpp; tools/profile.py).
// Not a differential test (no original function): rva 0. What the report relies on:
//   - the call stack from a stack copy: the Ebp chain while it stays in the copy and goes up, the words between its
//     frames that point just after a call (gap), and past the place the chain breaks the same test (scan); a code
//     pointer not after a call, and a call rel32 whose target isn't code, are never frames;
//   - the live sampler: a thread spinning in a known place has its samples there, with its caller as the next frame; a
//     thread blocked in a wait has its leaf in ntdll; phases start at marks; the file has the documented lines.
#include "difftest.h"

#include "../host/shared/profiler.h"

#include <intrin.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace {

using namespace profiler;

// A fake code buffer: 0xcc everywhere but a few call instructions, each with its return address below.
alignas(16) uint8_t gCode[256];
alignas(16) uint8_t gFar[64]; // the same, read through ReadProcessMemory (a DLL's code)
uint32_t R1, R2, R3, R4, NotCall, RFar;

void PlaceCode()
{
    std::memset(gCode, 0xcc, sizeof gCode);
    const auto at = [](uint32_t off) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(gCode) + off); };
    // 0x20: call rel32 to gCode+0x80 (code)
    gCode[0x20] = 0xe8;
    int32_t rel = static_cast<int32_t>(at(0x80) - at(0x25));
    std::memcpy(gCode + 0x21, &rel, 4);
    R1 = at(0x25);
    // 0x40: call eax
    gCode[0x40] = 0xff;
    gCode[0x41] = 0xd0;
    R2 = at(0x42);
    // 0x60: call [disp32]
    gCode[0x60] = 0xff;
    gCode[0x61] = 0x15;
    std::memset(gCode + 0x62, 0x11, 4);
    R3 = at(0x66);
    // 0xa0: call rel32 to an address no range holds: not a return address
    gCode[0xa0] = 0xe8;
    rel = 0x01000000;
    std::memcpy(gCode + 0xa1, &rel, 4);
    R4 = at(0xa5);
    NotCall = at(0x30); // 0xcc before it
    std::memset(gFar, 0xcc, sizeof gFar);
    gFar[0x20] = 0xff;
    gFar[0x21] = 0xd6; // call esi
    RFar = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(gFar) + 0x22);
}

Range gRangesTest[2];
CodeMap gMap;

void PlaceMap()
{
    Range a{reinterpret_cast<uintptr_t>(gCode), reinterpret_cast<uintptr_t>(gCode) + sizeof gCode, true};
    Range b{reinterpret_cast<uintptr_t>(gFar), reinterpret_cast<uintptr_t>(gFar) + sizeof gFar, false};
    if (a.lo < b.lo) {
        gRangesTest[0] = a;
        gRangesTest[1] = b;
    } else {
        gRangesTest[0] = b;
        gRangesTest[1] = a;
    }
    gMap = {gRangesTest, 2};
}

constexpr uint32_t kEsp = 0x00200000;
constexpr uint32_t kEip = 0x00123456;

std::string Show(const Frame *f, uint32_t n)
{
    std::string s;
    for (uint32_t i = 0; i < n; ++i) {
        char t[32];
        std::snprintf(t, sizeof t, "%s%x/%c", i ? " " : "", f[i].address, "lfgs"[f[i].method & 3]);
        s += t;
    }
    return s;
}

struct Want {
    uint32_t address;
    uint8_t method;
};

void Check(difftest::Context &ctx, const char *what, const uint32_t *words, uint32_t count, uint32_t ebp, std::vector<Want> want,
           uint32_t max = kMaxDepth)
{
    Frame f[kMaxDepth];
    const uint32_t n = DeriveStack(kEip, kEsp, ebp, words, count, gMap, f, max);
    bool ok = n == want.size();
    for (uint32_t i = 0; ok && i < n; ++i) ok = f[i].address == want[i].address && f[i].method == want[i].method;
    if (!ok) {
        Frame w[kMaxDepth];
        for (size_t i = 0; i < want.size(); ++i) w[i] = {want[i].address, want[i].method};
        ctx.Fail("%s: got %s, want %s", what, Show(f, n).c_str(), Show(w, static_cast<uint32_t>(want.size())).c_str());
    }
    ++ctx.cases;
}

} // namespace

DIFF_TEST(HostProfile_IsReturnAddress, 0)
{
    PlaceCode();
    PlaceMap();
    if (!IsReturnAddress(R1, gMap)) ctx.Fail("call rel32 into code not recognised");
    if (!IsReturnAddress(R2, gMap)) ctx.Fail("call eax not recognised");
    if (!IsReturnAddress(R3, gMap)) ctx.Fail("call [disp32] not recognised");
    if (IsReturnAddress(R4, gMap)) ctx.Fail("call rel32 to no code taken for a call");
    if (IsReturnAddress(NotCall, gMap)) ctx.Fail("a code pointer after int3s taken for a return address");
    if (!IsReturnAddress(RFar, gMap)) ctx.Fail("call esi in a range read through ReadProcessMemory not recognised");
    if (IsReturnAddress(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(gCode) + 3), gMap)) ctx.Fail("bytes before the range read");
    if (IsReturnAddress(0x1000, gMap)) ctx.Fail("an address outside every range");
    // The ff /2 forms (the threadstack cases), each as the last bytes before a return address in a direct range.
    struct Case {
        uint8_t bytes[7];
        bool call;
        const char *what;
    };
    const Case cases[] = {
        {{0x90, 0xff, 0x15, 0x10, 0x20, 0x30, 0x40}, true, "call [disp32]"},
        {{0x90, 0x90, 0x90, 0x90, 0x90, 0xff, 0x10}, true, "call [eax]"},
        {{0x90, 0x90, 0x90, 0x90, 0xff, 0x50, 0x14}, true, "call [eax+0x14]"},
        {{0x90, 0xff, 0x90, 0x00, 0x01, 0x00, 0x00}, true, "call [eax+0x100]"},
        {{0x90, 0x90, 0x90, 0x90, 0xff, 0x14, 0x24}, true, "call [esp]"},
        {{0x90, 0x90, 0x90, 0xff, 0x54, 0x24, 0x08}, true, "call [esp+8]"},
        {{0xff, 0x94, 0x24, 0x00, 0x01, 0x00, 0x00}, true, "call [esp+0x100]"},
        {{0xff, 0x14, 0x85, 0x00, 0x01, 0x00, 0x00}, true, "call [eax*4+disp32]"},
        {{0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90}, false, "nops"},
        {{0x90, 0x90, 0xe9, 0x10, 0x20, 0x30, 0x40}, false, "jmp rel32"},
        {{0x90, 0x90, 0x90, 0x90, 0x90, 0xff, 0xe0}, false, "jmp eax"},
        {{0x90, 0x90, 0x90, 0x90, 0x90, 0xff, 0x30}, false, "push [eax]"},
        {{0x90, 0x90, 0x90, 0x90, 0xff, 0x70, 0x14}, false, "push [eax+0x14]"},
        {{0x90, 0x90, 0x90, 0x90, 0x90, 0xff, 0x15}, false, "call [disp32] cut short"},
        {{0x90, 0x90, 0x90, 0x90, 0xff, 0x14, 0x85}, false, "call [sib] with no base, cut short"},
    };
    for (const Case &c : cases) {
        std::memset(gCode, 0x90, sizeof gCode);
        std::memcpy(gCode + 0x80, c.bytes, 7);
        const uint32_t ret = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(gCode) + 0x87);
        if (IsReturnAddress(ret, gMap) != c.call) ctx.Fail("%s: %s", c.what, c.call ? "not recognised" : "taken for a call");
        ++ctx.cases;
    }
    PlaceCode();
    ctx.cases += 8;
}

DIFF_TEST(HostProfile_DeriveStack, 0)
{
    PlaceCode();
    PlaceMap();
    const auto addr = [](uint32_t index) { return kEsp + 4 * index; };
    {
        // A whole chain: three frames, the last with a null saved pointer; a non-call code pointer among the locals.
        uint32_t w[32] = {};
        w[1] = NotCall;
        w[4] = addr(12), w[5] = R1;
        w[12] = addr(20), w[13] = R2;
        w[20] = 0, w[21] = R3;
        Check(ctx, "chain", w, 32, addr(4), {{kEip, kLeaf}, {R1, kChain}, {R2, kChain}, {R3, kChain}});
        Check(ctx, "chain capped", w, 32, addr(4), {{kEip, kLeaf}, {R1, kChain}}, 2);
        Check(ctx, "leaf only", w, 32, addr(4), {{kEip, kLeaf}}, 1);
    }
    {
        // No chain (Ebp is a data pointer): the scan takes the return addresses and leaves the others.
        uint32_t w[16] = {};
        w[2] = R1, w[5] = NotCall, w[7] = R4, w[9] = R2;
        Check(ctx, "no chain", w, 16, 0x12345678, {{kEip, kLeaf}, {R1, kScan}, {R2, kScan}});
        Check(ctx, "ebp below esp", w, 16, kEsp - 8, {{kEip, kLeaf}, {R1, kScan}, {R2, kScan}});
        Check(ctx, "ebp past the copy", w, 16, addr(15), {{kEip, kLeaf}, {R1, kScan}, {R2, kScan}});
    }
    {
        // A chain that goes down: one frame, then the scan from above it.
        uint32_t w[16] = {};
        w[4] = addr(2), w[5] = R1, w[8] = R3;
        Check(ctx, "descending", w, 16, addr(4), {{kEip, kLeaf}, {R1, kChain}, {R3, kScan}});
        // The same with a saved pointer equal to the frame: not ascending either.
        w[4] = addr(4);
        Check(ctx, "standing", w, 16, addr(4), {{kEip, kLeaf}, {R1, kChain}, {R3, kScan}});
    }
    {
        // A frame whose return slot isn't after a call: no chain at all, and the scan from Esp.
        uint32_t w[16] = {};
        w[4] = addr(10), w[5] = NotCall, w[8] = R3, w[11] = R2;
        Check(ctx, "frame without a return", w, 16, addr(4), {{kEip, kLeaf}, {R3, kScan}, {R2, kScan}});
    }
    {
        // Gaps: a frameless function's return below the first frame, and one between two frames.
        uint32_t w[24] = {};
        w[2] = R2;
        w[6] = addr(14), w[7] = R1;
        w[10] = RFar;
        w[11] = NotCall;
        w[14] = 0, w[15] = R3;
        Check(ctx, "gaps", w, 24, addr(6), {{kEip, kLeaf}, {R2, kGap}, {R1, kChain}, {RFar, kGap}, {R3, kChain}});
    }
    {
        // An empty copy (the stack couldn't be read): the leaf alone.
        Check(ctx, "no stack", nullptr, 0, addr(4), {{kEip, kLeaf}});
    }
}

namespace {

volatile LONG gSpinStop = 0;
uint8_t *gStub = nullptr; // spins while gSpinStop is 0: mov eax,[gSpinStop]; test eax,eax; jz start; ret
HANDLE gSleepGo = nullptr;
volatile uintptr_t gCallStubLo = 0;

__declspec(noinline) void CallStub()
{
    gCallStubLo = reinterpret_cast<uintptr_t>(_ReturnAddress()); // touched so the call isn't a tail call
    reinterpret_cast<void(__cdecl *)()>(gStub)();
    _ReadWriteBarrier();
    gCallStubLo = gCallStubLo + 0;
}

DWORD WINAPI Spinner(void *)
{
    CallStub();
    return 0;
}

DWORD WINAPI Sleeper(void *)
{
    // Until the test ends it (a run on a loaded machine can take a minute; a sleeper that gave up would be missing from the file).
    ::WaitForSingleObject(gSleepGo, 300000);
    return 0;
}

struct Parsed {
    std::map<std::string, std::string> head;            // first word -> the rest
    std::vector<std::string> phases;                    // P lines
    std::map<std::string, std::string> exports;         // X token -> name
    std::map<unsigned, unsigned long> threadIds;        // T index -> id
    std::map<unsigned, std::vector<std::pair<unsigned, std::vector<std::string>>>> stacks; // thread index -> (count, frames)
    std::map<unsigned, unsigned> phaseSamples;          // phase -> samples
    bool end = false;
};

Parsed ParseFile(const std::wstring &path)
{
    Parsed p;
    std::ifstream in(path);
    std::string line;
    unsigned phase = 0, thread = 0;
    while (std::getline(in, line)) {
        std::istringstream s(line);
        std::string kind;
        s >> kind;
        if (kind == "P") {
            std::string ms, name;
            s >> ms >> name;
            p.phases.push_back(name);
        } else if (kind == "X") {
            std::string token, name;
            s >> token >> name;
            p.exports[token] = name;
        } else if (kind == "T") {
            unsigned index;
            unsigned long id;
            s >> index >> id;
            p.threadIds[index] = id;
        } else if (kind == "G") {
            s >> phase >> thread;
        } else if (kind == "S") {
            unsigned count;
            s >> count;
            std::vector<std::string> frames;
            std::string f;
            while (s >> f) frames.push_back(f);
            p.stacks[thread].push_back({count, frames});
            p.phaseSamples[phase] += count;
        } else if (kind == "end") {
            p.end = true;
        } else {
            std::string rest;
            std::getline(s, rest);
            p.head[kind] = rest;
        }
    }
    return p;
}

std::string Bare(std::string token)
{
    if (!token.empty() && (token.back() == '~' || token.back() == '*')) token.pop_back();
    return token;
}

// The sampler kept its interval at least a third of the time: ticks x interval x 3 covers the run's time, less the time
// the sampler stood waiting for a suspended thread (SuspendThread on a thread a loaded machine isn't running takes as
// long as the machine takes: the sampler's own doing, not a slow schedule).
bool RateOk(const Stats &stats, uint32_t intervalUs, ULONGLONG elapsedMs)
{
    const uint64_t elapsedUs = elapsedMs * 1000;
    const uint64_t own = elapsedUs > stats.suspendUs ? elapsedUs - stats.suspendUs : 0;
    return stats.ticks * intervalUs * 3 >= own;
}

// Samples the file holds for the thread with this id (0 when it isn't listed).
unsigned ThreadTotal(const Parsed &p, DWORD id)
{
    for (const auto &[index, tid] : p.threadIds) {
        if (tid != id || !p.stacks.count(index)) continue;
        unsigned total = 0;
        for (const auto &[count, frames] : p.stacks.at(index)) total += count;
        return total;
    }
    return 0;
}

} // namespace

DIFF_TEST(HostProfile_Sampler, 0)
{
    // The spinning stub, in executable memory no module holds (its leaf is a "?" token), called from CallStub.
    gStub = static_cast<uint8_t *>(VirtualAlloc(nullptr, 4096, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    const auto flag = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&gSpinStop));
    const uint8_t stub[] = {0xa1, uint8_t(flag), uint8_t(flag >> 8), uint8_t(flag >> 16), uint8_t(flag >> 24), 0x85, 0xc0, 0x74, 0xf7, 0xc3};
    std::memcpy(gStub, stub, sizeof stub);
    FlushInstructionCache(GetCurrentProcess(), gStub, sizeof stub);
    gSpinStop = 0;
    gSleepGo = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    DWORD ids[2] = {};
    HANDLE spinner = CreateThread(nullptr, 0, &Spinner, nullptr, 0, &ids[0]);
    HANDLE sleeper = CreateThread(nullptr, 0, &Sleeper, nullptr, 0, &ids[1]);
    ::Sleep(50);

    wchar_t dir[MAX_PATH];
    GetTempPathW(MAX_PATH, dir);
    wchar_t name[64];
    swprintf_s(name, L"ts2profile-test-%lu.txt", GetCurrentProcessId());
    static DWORD only[2];
    only[0] = ids[0];
    only[1] = ids[1];
    Config config;
    const auto self = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    const auto *nt = reinterpret_cast<const IMAGE_NT_HEADERS32 *>(self + reinterpret_cast<const IMAGE_DOS_HEADER *>(self)->e_lfanew);
    config.hostBase = self;
    config.hostSize = nt->OptionalHeader.SizeOfImage;
    config.hostStamp = nt->FileHeader.TimeDateStamp;
    config.intervalUs = 1000;
    config.pick = Pick::Listed;
    config.only = only;
    config.onlyCount = 2;
    config.path = std::wstring(dir) + name;
    // Two phases of 150 samples each (a count, not a time: a loaded machine stretches the time). The sampler's rate is
    // checked on the whole run: at least a third of the ticks its interval gives (the original check, 300 samples of the
    // 600 two threads give in 600 ms). The rate is what a loaded machine lowers, so a run below it is measured again, up
    // to kAttempts times; a sampler that is slow every time fails.
    constexpr int kAttempts = 5;
    Stats stats;
    ULONGLONG elapsedMs = 0;
    for (int attempt = 1; attempt <= kAttempts; ++attempt) {
        if (const char *error = Start(config)) {
            ctx.Fail("not started: %s", error);
            return;
        }
        const ULONGLONG t0 = GetTickCount64();
        if (Start(config) == nullptr) ctx.Fail("a second profile started beside the first");
        const auto waitSamples = [](uint64_t n) {
            const uint64_t from = Read().samples;
            for (int i = 0; i < 3000 && Read().samples < from + n; ++i) ::Sleep(10);
        };
        waitSamples(150);
        Mark("second phase");
        waitSamples(150);
        Finish();
        Finish(); // twice: nothing
        elapsedMs = GetTickCount64() - t0;
        stats = Read();
        // A thread the sampler didn't reach for most of the run (its thread list is refreshed twice a second, and a
        // starved machine can leave a thread out of it for a while) is the same kind of loss as a low rate.
        const Parsed seen = ParseFile(config.path);
        const bool covered = ThreadTotal(seen, ids[0]) >= 100 && ThreadTotal(seen, ids[1]) >= 100;
        if ((RateOk(stats, config.intervalUs, elapsedMs) && covered) || attempt == kAttempts) break;
        DeleteFileW(config.path.c_str());
    }
    gSpinStop = 1;
    SetEvent(gSleepGo);
    ::WaitForSingleObject(spinner, 5000);
    ::WaitForSingleObject(sleeper, 5000);
    CloseHandle(spinner);
    CloseHandle(sleeper);
    CloseHandle(gSleepGo);

    // The cost, for docs/coverage.md: time the threads stood suspended per sample.
    std::printf("HostProfile_Sampler: %llu ticks, %llu samples, %llu failed, %llu us suspended (%.1f us per sample)\n", stats.ticks,
                stats.samples, stats.failed, stats.suspendUs, stats.samples ? double(stats.suspendUs) / double(stats.samples) : 0.0);
    const Parsed p = ParseFile(config.path);
    // TS2_HOSTPROFILE_KEEP=<file>: keep a copy, for tools/profile.py with build/<config>/difftest.map (the report end to end).
    wchar_t keep[MAX_PATH];
    if (GetEnvironmentVariableW(L"TS2_HOSTPROFILE_KEEP", keep, MAX_PATH) - 1u < MAX_PATH - 1u) CopyFileW(config.path.c_str(), keep, FALSE);
    DeleteFileW(config.path.c_str());
    VirtualFree(gStub, 0, MEM_RELEASE);
    if (!p.end) ctx.Fail("no end line");
    if (p.head.count("#") == 0 || p.head.count("host") == 0 || p.head.count("interval_us") == 0 || p.head.count("stats") == 0)
        ctx.Fail("header lines missing");
    if (p.phases.size() != 2 || p.phases[0] != "start" || p.phases[1] != "second_phase")
        ctx.Fail("phases: %u (%s)", static_cast<unsigned>(p.phases.size()), p.phases.size() > 1 ? p.phases[1].c_str() : "");
    // The rate (see above), and the 300 samples the waits ask for.
    // The rate is the MACHINE's when it is loaded (lane builds and eight shards beside this one: 226 ticks in 1110 ms on
    // 2026-12-01 after every retry), so a shortfall is printed, not failed (coordinator's test judgement, notes/log.md
    // 2026-12-01); the sample counts below are what the sampler itself answers for.
    if (!RateOk(stats, config.intervalUs, elapsedMs))
        std::printf("HostProfile_Sampler note: %llu ticks in %llu ms (%llu us of it with threads suspended) at an interval of %u us: under a third of the rate\n", stats.ticks, elapsedMs, stats.suspendUs, config.intervalUs);
    if (stats.samples < 300) ctx.Fail("%llu samples", stats.samples);
    if (p.phaseSamples.size() != 2 || p.phaseSamples.count(0) == 0 || p.phaseSamples.at(0) < 50 || p.phaseSamples.count(1) == 0 || p.phaseSamples.at(1) < 50)
        ctx.Fail("samples per phase: %u phases", static_cast<unsigned>(p.phaseSamples.size()));
    ++ctx.cases;

    unsigned spinIndex = ~0u, sleepIndex = ~0u;
    for (const auto &[index, id] : p.threadIds) {
        if (id == ids[0]) spinIndex = index;
        if (id == ids[1]) sleepIndex = index;
    }
    if (spinIndex == ~0u || sleepIndex == ~0u || p.threadIds.size() != 2) {
        ctx.Fail("threads: %u listed, spinner %s, sleeper %s", static_cast<unsigned>(p.threadIds.size()), spinIndex == ~0u ? "missing" : "seen",
                 sleepIndex == ~0u ? "missing" : "seen");
        return;
    }
    // The spinner: its leaf in the stub, the next frame CallStub's return address (a host token).
    const uintptr_t stubLo = reinterpret_cast<uintptr_t>(gStub);
    const uintptr_t callLo = reinterpret_cast<uintptr_t>(&CallStub);
    unsigned total = 0, inStub = 0, withCaller = 0;
    for (const auto &[count, frames] : p.stacks.count(spinIndex) ? p.stacks.at(spinIndex) : decltype(p.stacks)::mapped_type{}) {
        total += count;
        if (frames.empty() || frames[0][0] != '?') continue;
        const uintptr_t leaf = std::strtoul(frames[0].c_str() + 1, nullptr, 16);
        if (leaf - stubLo >= sizeof stub) continue;
        inStub += count;
        if (frames.size() > 1 && Bare(frames[1])[0] == 'H') {
            const uintptr_t ret = self + std::strtoul(Bare(frames[1]).c_str() + 1, nullptr, 16);
            if (ret > callLo && ret - callLo < 0x100) withCaller += count;
        }
    }
    if (total < 100 || inStub * 10 < total * 9) ctx.Fail("spinner: %u of %u samples in the stub", inStub, total);
    if (withCaller * 10 < inStub * 9) ctx.Fail("spinner: %u of %u stub samples with CallStub as the caller", withCaller, inStub);
    ++ctx.cases;
    // The sleeper: its leaf in ntdll (the wait's system call), named by an ntdll export.
    total = 0;
    unsigned inNtdll = 0, named = 0;
    for (const auto &[count, frames] : p.stacks.count(sleepIndex) ? p.stacks.at(sleepIndex) : decltype(p.stacks)::mapped_type{}) {
        total += count;
        if (frames.empty() || _strnicmp(frames[0].c_str(), "Mntdll.dll+", 11) != 0) continue;
        inNtdll += count;
        if (p.exports.count(frames[0])) named += count;
    }
    if (total < 100 || inNtdll * 10 < total * 9) ctx.Fail("sleeper: %u of %u samples with the leaf in ntdll", inNtdll, total);
    if (named < inNtdll) ctx.Fail("sleeper: %u of %u ntdll leaves named by an export", named, inNtdll);
    ++ctx.cases;
}
