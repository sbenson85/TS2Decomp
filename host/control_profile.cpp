// The sampling profiler's switch (TS2HOST_PROFILE; host/shared/profiler.h has the sampler, docs/coverage.md "Where the
// time goes" the file and tools/profile.py the report). A diagnostic like host/control.cpp: it changes nothing the game
// computes, and with TS2HOST_PROFILE unset nothing of it runs (the import resolver reads one environment variable).
//   TS2HOST_PROFILE=1          arm it
//   TS2HOST_PROFILE_MS=<ms>    the interval (default 2; fractions allowed, 0.1 to 1000)
//   TS2HOST_PROFILE_THREADS=   main | game (default: the main thread and the threads started in the image) | all (also
//                              the threads DLLs and the system start: the thread pool's, the driver's; never the host's)
//   TS2HOST_PROFILE_DIR=<dir>  where the file goes (default: beside the host; tools/game.ps1 sets local/profile)
#include "control.h"

#include "hook/log.h"
#include "shared/profiler.h"

#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <string>

namespace {

bool Wanted()
{
    wchar_t value[8];
    const DWORD n = GetEnvironmentVariableW(L"TS2HOST_PROFILE", value, 8);
    return n && n < 8 && std::wcscmp(value, L"0") != 0;
}

// The image's ExitProcess: the file a last time first (the game's CRT ends the process through it, past our atexit).
void WINAPI ProfileExitProcess(UINT code)
{
    profiler::Finish();
    ExitProcess(code);
}

void __cdecl FinishAtExit()
{
    profiler::Finish();
}

} // namespace

void *ProfileImport(const char *dll, const char *function)
{
    if (reinterpret_cast<uintptr_t>(function) < 0x10000 || _stricmp(dll, "KERNEL32.dll") != 0 || std::strcmp(function, "ExitProcess") != 0)
        return nullptr;
    return Wanted() ? reinterpret_cast<void *>(&ProfileExitProcess) : nullptr;
}

void StartProfiler(uintptr_t imageBase, uint32_t imageSize, const std::wstring &directory)
{
    if (!Wanted()) return;
    profiler::Config config;
    config.imageBase = imageBase;
    config.imageSize = imageSize;
    const auto self = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    const auto *dos = reinterpret_cast<const IMAGE_DOS_HEADER *>(self);
    const auto *nt = reinterpret_cast<const IMAGE_NT_HEADERS32 *>(self + dos->e_lfanew);
    config.hostBase = self;
    config.hostSize = nt->OptionalHeader.SizeOfImage;
    config.hostStamp = nt->FileHeader.TimeDateStamp;
    config.mainThread = GetCurrentThreadId();
    wchar_t value[MAX_PATH];
    if (GetEnvironmentVariableW(L"TS2HOST_PROFILE_MS", value, MAX_PATH) - 1u < MAX_PATH - 1u) {
        const double ms = std::wcstod(value, nullptr);
        if (ms >= 0.1 && ms <= 1000) config.intervalUs = static_cast<uint32_t>(ms * 1000 + 0.5);
    }
    if (GetEnvironmentVariableW(L"TS2HOST_PROFILE_THREADS", value, MAX_PATH) - 1u < MAX_PATH - 1u) {
        if (_wcsicmp(value, L"main") == 0) config.pick = profiler::Pick::Main;
        else if (_wcsicmp(value, L"all") == 0) config.pick = profiler::Pick::All;
    }
    std::wstring dir = directory;
    if (GetEnvironmentVariableW(L"TS2HOST_PROFILE_DIR", value, MAX_PATH) - 1u < MAX_PATH - 1u) {
        dir = value;
        if (!dir.empty() && dir.back() != L'\\' && dir.back() != L'/') dir += L'\\';
    }
    // One file per run, named by its start time and process id (as the slot trace's).
    SYSTEMTIME st;
    GetLocalTime(&st);
    wchar_t name[64];
    swprintf_s(name, L"ts2profile-%04u%02u%02u-%02u%02u%02u-%lu.txt", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond,
               GetCurrentProcessId());
    config.path = dir + name;
    if (const char *error = profiler::Start(config)) {
        Log("%s", error);
        return;
    }
    std::atexit(&FinishAtExit); // the host's own exit (OwnStart returning from wWinMain)
    static const char *const picks[] = {"main", "game", "all", "listed"};
    Log("profile: armed, every %u us, threads %s, writing %ls", config.intervalUs, picks[static_cast<int>(config.pick)],
        config.path.c_str());
}

void ProfileMark(const char *name)
{
    profiler::Mark(name);
}
