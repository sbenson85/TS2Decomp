// TS2Decomp: the game as a player starts it, from our own exe and with no game image. It is what boot_window.cpp starts, without
// that program's developer restrictions: no sandbox, no environment controls, no console. The user data is where the game puts it
// (Documents\EA Games\The Sims 2 Legacy), or wherever -activeUserDataDir: says. Copy it into <game>\EP9\TSBin, beside ijl15.dll,
// and run it with the game's own switches (tools/snapshot/BUILDING.md).
//
// A crash writes a report to TS2Decomp-crash.log (beside the exe, else in the temporary folder) and says so in a message box.
// Exit codes: the game's own; 4 after a crash.
#include "app/WinMain.h"
#include "app/WinMainInfra.h"
#include "crash_report.h"
#include "game/owned.h"
#include "platform/SteamStub.h"
#include "static_init.h"
#include "unbuilt_factories.h"

#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>

// The globals that only some of the image-free programs reach, so that each defines its own.
TS2_OWNED_STATIC(void *, d9a6f8) = reinterpret_cast<void *>(&steamstub::RunCallbacks);
TS2_OWNED_STATIC(void *, 10cc290){}; // GetCachedSingletonC's cache (StaticGetters2.h)
TS2_OWNED_STATIC(void *, 10f51c8){}; // the language service
TS2_OWNED_STATIC(void *, 10faf74){}; // the skin catalogue
TS2_OWNED_STATIC(void *, 10faf78){}; // the clothes catalogue

namespace {

constexpr int kCrashed = 4;
constexpr wchar_t kLogName[] = L"TS2Decomp-crash.log";

// Points stderr, which a windowed program has nowhere to go, at a new file in `folder`. `folder` ends with a backslash.
bool OpenLogIn(const std::wstring &folder, std::wstring &path)
{
    path = folder + kLogName;
    FILE *file = nullptr;
    return _wfreopen_s(&file, path.c_str(), L"w", stderr) == 0;
}

// Where the report went, or nothing when no file could be made.
std::wstring OpenCrashLog()
{
    std::wstring path;
    wchar_t buffer[MAX_PATH + 1] = {};
    const DWORD length = GetModuleFileNameW(nullptr, buffer, MAX_PATH);
    if (length != 0 && length < MAX_PATH) {
        const std::wstring exe(buffer, length);
        if (OpenLogIn(exe.substr(0, exe.find_last_of(L'\\') + 1), path)) return path;
    }
    const DWORD tempLength = GetTempPathW(MAX_PATH + 1, buffer); // ends with a backslash
    if (tempLength != 0 && tempLength <= MAX_PATH && OpenLogIn(std::wstring(buffer, tempLength), path)) return path;
    return {};
}

[[noreturn]] void ReportAndExit(const EXCEPTION_POINTERS *exception)
{
    // One report. Another thread that crashes meanwhile waits for the end, so as not to cut the report short; a crash of the
    // reporting thread, while it reports, only ends.
    static LONG reportingThread = 0;
    const LONG thread = static_cast<LONG>(GetCurrentThreadId());
    const LONG first = InterlockedCompareExchange(&reportingThread, thread, 0);
    if (first != 0 && first != thread) Sleep(INFINITE);
    if (first == 0) {
        const std::wstring log = OpenCrashLog();
        crashreport::Print(exception);
        unbuilt::PrintRequested();
        std::fflush(stderr);
        std::wstring text = L"TS2Decomp has crashed and has to close.";
        if (!log.empty()) text += L"\n\nA report was written to:\n" + log;
        MessageBoxW(nullptr, text.c_str(), L"TS2Decomp", MB_OK | MB_ICONERROR | MB_TASKMODAL | MB_SETFOREGROUND);
    }
    TerminateProcess(GetCurrentProcess(), kCrashed);
    std::abort(); // not reached
}

// RunApp catches every exception, reports it into the game's log folder and ends the process with code 0. This program
// reports it here instead.
uint32_t __fastcall ReportCrash(void *, void *, void *exceptionPointers)
{
    ReportAndExit(static_cast<const EXCEPTION_POINTERS *>(exceptionPointers));
}

// The exceptions RunApp doesn't see: other threads', and those outside the framework's loop.
LONG WINAPI ReportUnhandled(EXCEPTION_POINTERS *exception)
{
    ReportAndExit(exception);
}

} // namespace

int WINAPI WinMain(HINSTANCE instance, HINSTANCE previous, LPSTR commandLine, int showCommand)
{
    SetUnhandledExceptionFilter(&ReportUnhandled); // in place of the console programs' (crash_report.cpp)
    _putenv_s("TS2_UNBUILT", "");                  // unbuilt_factories.cpp's developer stop: not a player's
    standalone::InitialiseStatics();
    // The handlers go to our own CRT: the default is the image's, which only a hosted game has.
    winmaininfra::Seams().installHandlers = [] { winmaininfra::InstallHandlers(winmaininfra::kOwnCrt); };
    winmain::sRunAppReportOverride = &ReportCrash;
    return winmaininfra::WinMainBody(instance, previous, commandLine, showCommand);
}
