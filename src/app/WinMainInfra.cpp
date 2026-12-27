#include "app/WinMainInfra.h"

#include "app/AppInit.h"
#include "app/WinMain.h"
#include "game/import_slots.h"
#include "gz/Framework.h"
#include "gz/FrameworkShape.h"
#include "gz/GZCOM.h"
#include "rz/cRZCmdLine.h"
#include "rz/cRZMemoryReport.h"
#include "rz/cRZString.h"
#include "ts/cTSAppFW.h"

#include <intrin.h>

#include <cstdlib>
#include <exception>
#include <new>

namespace winmaininfra {

// ---- the operating system ----

Os RealOs()
{
    return Os{&::CoInitializeEx,  &::CoInitializeSecurity, &::SetUnhandledExceptionFilter, &::UnhandledExceptionFilter,
              &::GetLastError,    &::SetLastError,         &::FlsGetValue};
}

Os &OsTable()
{
    static Os table = RealOs();
    return table;
}

// ---- 0xc2b206 ----

bool __cdecl StartCrashReporter(const std::string &, const std::wstring &, const std::wstring &)
{
    // Contract: docs/contracts/crash-reporter-start.md. Nothing here starts a crash handler, writes a
    // crash database, collects hardware information or uploads anything.
    Os &os = OsTable();
    HRESULT result = os.CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    if (result >= 0) {
        os.CoInitializeSecurity(nullptr, -1, nullptr, nullptr, RPC_C_AUTHN_LEVEL_DEFAULT, RPC_C_IMP_LEVEL_IMPERSONATE, nullptr, EOAC_NONE, nullptr);
    }
    return false;
}

// ---- 0xc2df67 ----

void __cdecl SendAnalyticsEvent(uint32_t, uint32_t)
{
    // Contract: docs/contracts/analytics.md. No network, no buffer, no state.
}

// ---- 0xcac170 ----

void __cdecl ReportAndReturn()
{
    Os &os = OsTable();
    LPTOP_LEVEL_EXCEPTION_FILTER filter = os.SetUnhandledExceptionFilter(nullptr);
    if (filter) {
        os.SetUnhandledExceptionFilter(filter);
    } else {
        filter = reinterpret_cast<LPTOP_LEVEL_EXCEPTION_FILTER>(os.UnhandledExceptionFilter);
    }
    __try {
        // The deliberate crash: a read then a write of address 0, so that the filter sees an access
        // violation (code 0xC0000005, information 0 = read, address 0) as the application's own
        // exception filter does for any crash.
        char *volatile at = nullptr;
        char value = *at;
        *at = value;
    } __except (filter(GetExceptionInformation())) {
    }
}

// ---- 0xcac1f0 ----

namespace {

void OwnSetTerminate(HandlerFn handler)
{
    std::set_terminate(handler);
}

void OwnSetPurecall(HandlerFn handler)
{
    _set_purecall_handler(handler);
}

constexpr uint32_t kPtdTerminateOffset = 0xc;         // _terminate in the per-thread data

inline void *&ImagePurecallHandlerCell() { return ts2_rva_10dfb80; }
inline DWORD &ImageFlsIndexCell() { return ts2_rva_104f89c; }

void ImageSetPurecall(HandlerFn handler)
{
    _InterlockedExchangePointer(reinterpret_cast<void *volatile *>(&ImagePurecallHandlerCell()), reinterpret_cast<void *>(handler));
}

void ImageSetTerminate(HandlerFn handler)
{
    // The original gets the thread's data with the CRT's own lookup, which keeps the thread's last
    // error across the call. This reads the same slot; a thread without data (the original would
    // create it) is left alone: WinMain's thread has it from the CRT's start-up.
    Os &os = OsTable();
    DWORD savedError = os.GetLastError();
    DWORD index = ImageFlsIndexCell();
    void *data = index == FLS_OUT_OF_INDEXES ? nullptr : os.FlsGetValue(index);
    os.SetLastError(savedError);
    if (data == nullptr || data == INVALID_HANDLE_VALUE) return;
    *reinterpret_cast<HandlerFn *>(static_cast<uint8_t *>(data) + kPtdTerminateOffset) = handler;
}

} // namespace

const CrtSeam kOwnCrt = {&OwnSetTerminate, &OwnSetPurecall};
const CrtSeam kImageCrt = {&ImageSetTerminate, &ImageSetPurecall};

void InstallHandlers(const CrtSeam &crt)
{
    crt.setTerminate(&ReportAndReturn);
    crt.setPurecall(&ReportAndReturn);
}

void __cdecl InstallTerminateAndPurecallHandlers()
{
    InstallHandlers(kImageCrt);
}

// ---- WinMain 0xc2b87c ----

namespace {

// The game's import table, as in app/WinMain.cpp: WinMain reaches Windows and Steam through its slots.
constexpr IatSlot kIatGetTempPathW = &ts2_rva_d9a330, kIatGetCommandLineW = &ts2_rva_d9a398, kIatMessageBoxA = &ts2_rva_d9a568;
constexpr IatSlot kIatSteamContextInit = &ts2_rva_d9a700, kIatSteamShutdown = &ts2_rva_d9a708;

constexpr wchar_t kHandlerName[] = L"crashpad_handler.exe";
constexpr wchar_t kDatabaseName[] = L"TS2Legacy";
constexpr char kMemoryReportSwitch[] = "memoryReport";
constexpr uint32_t kAppServiceId = 0x5afdaae5;
constexpr uint32_t kMaxPathChars = 0x104;

struct SteamUserInterface {
    virtual int32_t GetHSteamUser() = 0;
    virtual bool BLoggedOn() = 0;
    virtual void GetSteamID(uint32_t *out) = 0;
};

inline appinit::SteamContext *SteamUserContext() { return &ts2_rva_1081a7c; }
inline cRZMemoryReport &GlobalMemoryReport()
{
    static_assert(sizeof(winmaininfra::MemoryReportStorageSlot) == sizeof(cRZMemoryReport),
                  "MemoryReportStorageSlot size");
    return *reinterpret_cast<cRZMemoryReport *>(&ts2_rva_10fda2c);
}
inline gz::cCTGFramework &FrameworkStorage() { return ts2_rva_10fdb50.framework; }
inline int32_t &FrameworkGuard() { return ts2_rva_10fdce8; }
inline ts::cTSAppFW &AppStorage() { return ts2_rva_10fdcf0.app; }
inline int32_t &AppGuard() { return ts2_rva_10fdf58; }

void ConstructFramework(void *storage)
{
    ::new (storage) gz::cCTGFramework; // our class, our vtables (lane EX)
}

void ConstructApp(void *storage, uint32_t serviceId, const char *name, void *commandLine)
{
    ::new (storage) ts::cTSAppFW(serviceId, name, static_cast<cIGZCmdLine *>(commandLine)); // our class, our vtables (lane FG)
}

int32_t __cdecl RunTheApp(void *framework, void *app, void *commandLine)
{
    return winmain::RunApp(framework, app, static_cast<cRZCmdLine *>(commandLine));
}

int __cdecl RegisterAtExit(void(__cdecl *function)())
{
    return std::atexit(function);
}

void __cdecl ExitProcessWithAtExit(int code)
{
    std::exit(code);
}

} // namespace

WinMainSeams &Seams()
{
    static WinMainSeams seams = {&StartCrashReporter, &SendAnalyticsEvent, &InstallTerminateAndPurecallHandlers, &ConstructFramework,
                                 &ConstructApp,       &RunTheApp,          &RegisterAtExit,                     &ExitProcessWithAtExit};
    return seams;
}

void __cdecl DestroyFramework()
{
    FrameworkStorage().gz::cCTGFramework::~cCTGFramework();
}

void __cdecl DestroyApp()
{
    AppStorage().ts::cTSAppFW::~cTSAppFW();
}

namespace {

// A function-local static of the original: constructed on first use in storage of the game's, guarded
// by the game's guard word. The compiler's protocol (the thread's epoch, _Init_thread_header and
// _Init_thread_footer in the game's CRT) is not repeated: WinMain runs once, on one thread, so the guard
// only has to say "done" (the original leaves the CRT's epoch number there, nothing reads it).
template <typename Construct> void ConstructOnce(int32_t &guard, Construct construct)
{
    if (guard != 0) return;
    guard = -1;
    construct();
    guard = 1;
}

} // namespace

int __stdcall WinMainBody(void *, void *, char *, int)
{
    WinMainSeams &seams = Seams();

    // Crash reporter: its three arguments (inert since the contract; upload URL omitted from repository).
    std::string uploadUrl;
    wchar_t directory[kMaxPathChars];
    winmain::GetModuleDirectoryW(directory, kMaxPathChars);
    std::wstring handlerPath(directory);
    handlerPath += kHandlerName;
    wchar_t temp[kMaxPathChars] = {};
    ImportSlot<DWORD(__stdcall *)(DWORD, wchar_t *), kIatGetTempPathW>()(kMaxPathChars, temp);
    std::wstring databasePath(temp);
    databasePath += kDatabaseName;
    seams.startCrashReporter(uploadUrl, handlerPath, databasePath);

    if (!(winmain::SteamInit() & 0xff)) {
        ImportSlot<int(__stdcall *)(HWND, const char *, const char *, UINT), kIatMessageBoxA>()(nullptr, ts2_rva_e98adc,
                                                                                                 ts2_rva_e98abc, 0);
        seams.exit(0);
        __debugbreak(); // exit does not return
    }

    // The player's Steam id, for the analytics call. The user interface comes from the Steam context.
    void **context = ImportSlot<void **(__cdecl *)(void *), kIatSteamContextInit>()(SteamUserContext());
    void *user = *context;
    uint32_t steamId[2];
    static_cast<SteamUserInterface *>(user)->GetSteamID(steamId);
    seams.sendAnalytics(steamId[0], steamId[1]);

    seams.installHandlers();
    winmain::DisableImeTextFrameService();

    // The command line as UTF-8 text.
    const wchar_t *wide = ImportSlot<const wchar_t *(__stdcall *)(), kIatGetCommandLineW>()();
    uint32_t length = 0;
    while (wide[length] != 0) ++length;
    cRZString text;
    ConvertBytesToString(wide, length, 0x10, text.AsInterface());
    cRZCmdLine commandLineObject(text.ToChar());
    cRZCmdLine *commandLine = &commandLineObject;

    bool memoryReport;
    {
        cRZString name(kMemoryReportSwitch);
        memoryReport = commandLine->IsSwitchPresent(*name.AsInterface());
    }
    if (!memoryReport) GlobalMemoryReport().mEnabled = 0;

    void *framework = &FrameworkStorage();
    ConstructOnce(FrameworkGuard(), [&] {
        seams.constructFramework(framework);
        seams.registerAtExit(&DestroyFramework);
    });
    void *app = &AppStorage();
    ConstructOnce(AppGuard(), [&] {
        seams.constructApp(app, kAppServiceId, winmain::AppCaptionString().ToChar(), commandLine);
        seams.registerAtExit(&DestroyApp);
    });

    int32_t result = seams.runApp(framework, app, commandLine);
    ImportSlot<void(__cdecl *)(), kIatSteamShutdown>()();
    return result; // the command line is destroyed after the Steam shutdown, as in the original
}

} // namespace winmaininfra
