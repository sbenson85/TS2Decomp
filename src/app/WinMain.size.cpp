#include "app/WinMain.h"

#include "app/ReportWrite.h"
#include "game/import_slots.h"
#include "game/vtable.h"
#include "gz/Framework.h"
#include "gz/FrameworkShape.h"
#include "gz/FrameworkStartup.h"
#include "gz/cCanvasW32.h"
#include "rz/RZFrameworkHelpers.h"
#include "rz/RZTextConvert.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZString.h"

#define NOMINMAX
#include <windows.h>
#include "ifaces/cGZFramework.h"
#include "ifaces/cIGZSystemService.h"

namespace winmain {
namespace {

// The game's import table: the original calls these through its IAT slots, so does this code.
constexpr IatSlot kIatGetModuleFileNameW = &ts2_rva_d9a328;
constexpr IatSlot kIatSteamInit = &ts2_rva_d9a70c;
constexpr IatSlot kIatGetModuleHandleA = &ts2_rva_d9a114;
constexpr IatSlot kIatLoadLibraryA = &ts2_rva_d9a128;
constexpr IatSlot kIatGetProcAddress = &ts2_rva_d9a124;
constexpr IatSlot kIatMessageBoxA = &ts2_rva_d9a568;
constexpr IatSlot kIatGetCurrentProcess = &ts2_rva_d9a1b8;
constexpr IatSlot kIatTerminateProcess = &ts2_rva_d9a1c0;

constexpr char kSteamInterfaces[] =
    "SteamUtils010\0"
    "SteamNetworkingUtils004\0"
    "STEAMAPPS_INTERFACE_VERSION008\0"
    "SteamController008\0"
    "SteamFriends017\0"
    "SteamMatchGameSearch001\0"
    "STEAMHTMLSURFACE_INTERFACE_VERSION_005\0"
    "STEAMHTTP_INTERFACE_VERSION003\0"
    "SteamInput006\0"
    "STEAMINVENTORY_INTERFACE_V003\0"
    "SteamMatchMakingServers002\0"
    "SteamMatchMaking009\0"
    "STEAMMUSICREMOTE_INTERFACE_VERSION001\0"
    "STEAMMUSIC_INTERFACE_VERSION001\0"
    "SteamNetworkingMessages002\0"
    "SteamNetworkingSockets012\0"
    "SteamNetworking006\0"
    "STEAMPARENTALSETTINGS_INTERFACE_VERSION001\0"
    "SteamParties002\0"
    "STEAMREMOTEPLAY_INTERFACE_VERSION002\0"
    "STEAMREMOTESTORAGE_INTERFACE_VERSION016\0"
    "STEAMSCREENSHOTS_INTERFACE_VERSION003\0"
    "STEAMUGC_INTERFACE_VERSION020\0"
    "STEAMUSERSTATS_INTERFACE_VERSION012\0"
    "SteamUser023\0"
    "STEAMVIDEO_INTERFACE_V007\0";
constexpr char kImmName[] = "imm32";
constexpr char kImmFunction[] = "ImmDisableTextFrameService";
constexpr char kZeroWidthSpace[] = "\xe2\x80\x8b"; // U+200B in UTF-8

inline const cRZString &MessageCaption() { return ts2_rva_10fda54; }
inline const cRZString &ErrorFormat() { return ts2_rva_10fda74; }
inline const cRZString &MessageCode1() { return ts2_rva_10fda94; }
inline const cRZString &MessageCode2() { return ts2_rva_10fdab4; }
inline const cRZString &MessageCode0() { return ts2_rva_10fdad4; }
inline const cRZString &MessageOther() { return ts2_rva_10fdaf4; }


// Releases the cIGZApp face RunFramework holds, on every way out.
struct FaceRelease {
    void *mFace = nullptr;
    ~FaceRelease()
    {
        if (mFace) As<ifaces::cIGZSystemService>(mFace)->Release();
    }
};

// Cuts every occurrence of `separator` (3 bytes) out of `text`, searching on from the cut.
void CutAll(cRZString &text, const cRZString &separator)
{
    int32_t at = text.Find(*separator.AsInterface(), 0, true);
    while (at != -1) {
        text.Erase(static_cast<uint32_t>(at), 3);
        at = text.Find(*separator.AsInterface(), static_cast<uint32_t>(at), true);
    }
}

} // namespace

// ---- 0xc27b04 ----

uint32_t __cdecl GetModuleDirectoryW(wchar_t *buffer, uint32_t size)
{
    uint32_t length = ImportSlot<DWORD(__stdcall *)(HMODULE, wchar_t *, DWORD), kIatGetModuleFileNameW>()(nullptr, buffer, size);
    if (length == 0 || length >= size) {
        buffer[0] = 0;
        return 0;
    }
    wchar_t *at = buffer + (length - 1);
    for (;;) {
        if (*at == L'/' || *at == L'\\') return length;
        *at = 0;
        --at;
        if (--length == 0) return 0;
    }
}

// ---- 0xc2a358 ----

uint32_t __cdecl SteamInit()
{
    int32_t result = ImportSlot<int32_t(__cdecl *)(const char *, void *), kIatSteamInit>()(kSteamInterfaces, nullptr);
    // neg eax; sbb al, al; inc al: only al is rewritten, the rest of eax is the negated result.
    return (0u - static_cast<uint32_t>(result) & ~0xFFu) | (result == 0 ? 1u : 0u);
}

// ---- 0xc2a3a4 ----

uint32_t __cdecl DisableImeTextFrameService()
{
    HMODULE module = ImportSlot<HMODULE(__stdcall *)(const char *), kIatGetModuleHandleA>()(kImmName);
    if (!module) {
        module = ImportSlot<HMODULE(__stdcall *)(const char *), kIatLoadLibraryA>()(kImmName);
        if (!module) return 0;
    }
    auto function = ImportSlot<void *(__stdcall *)(HMODULE, const char *), kIatGetProcAddress>()(module, kImmFunction);
    if (!function) return 0;
    return reinterpret_cast<uint32_t(__stdcall *)(int32_t)>(function)(-1);
}

// ---- 0x1446fc / 0x14470b ----

uint32_t __cdecl SetGlobalApp(void *app)
{
    GlobalApplication() = static_cast<cIGZApp *>(app);
    return As<ifaces::cIGZSystemService>(app)->AddRef();
}

uint32_t __cdecl SetGlobalFramework(void *framework)
{
    GlobalFrameworkFace() = framework;
    GlobalFrameworkSecondRef() = framework;
    As<ifaces::cGZFramework>(framework)->AddRef();
    void *again = GlobalFrameworkSecondRef();
    return As<ifaces::cGZFramework>(again)->AddRef();
}

// ---- 0x1bbb09 ----

uint8_t __fastcall WinMainAdapters::ExceptionHandlingEnabled(const appbase::ExceptionReporterObject *self, void *)
{
    return self->mEnabled;
}

// ---- 0xc2ccb6 ----

RZAutoRef *__fastcall WinMainAdapters::AcquireWindowOwner(RZAutoRef *holder, void *)
{
    holder->mObject = nullptr;
    cIGZFrameWork *service = RZFramework();
    if (service) {
        service->GetSystemService(0xfb6372ee, 0xbb6377fa, &holder->mObject);
    }
    return holder;
}

// ---- 0xc2da5a ----

namespace {

// What ShowFatalMessage and AskYesNo share: both texts copied, every U+200B cut out of each, both converted to the
// system code page, MessageBoxA with `flags` owned by the window service's slot 40, the service released. The box's
// answer.
int ShowMessageBox(const char *text, const char *caption, UINT flags)
{
    cRZString message(text);
    cRZString title(caption);

    // The separator is a function-local static in each original (ShowFatalMessage: guard 0x10fe01c, cRZString at
    // 0x10fdffc; AskYesNo: guard 0x10fe040, cRZString at 0x10fe020; both destroyed at exit, both the same text); here
    // one is built on first use and left alone.
    static cRZString *const separator = [] {
        auto *s = static_cast<cRZString *>(::operator new(sizeof(cRZString)));
        s->Construct(kZeroWidthSpace);
        return s;
    }();

    CutAll(message, *separator);
    CutAll(title, *separator);
    RZText::ConvertStringToString(*message.AsInterface(), *message.AsInterface(), -1);
    RZText::ConvertStringToString(*title.AsInterface(), *title.AsInterface(), -1);

    RZAutoRef owner;
    AcquireWindowOwner(&owner, nullptr);
    HWND hwnd = owner.mObject ? static_cast<nGZGraphic4::cICanvasW32Behavior *>(owner.mObject)->GetHwnd() : nullptr;
    const int answer = ImportSlot<int(__stdcall *)(HWND, const char *, const char *, UINT), kIatMessageBoxA>()(
        hwnd, message.mString.c_str(), title.mString.c_str(), flags);
    owner.ReleaseObject();
    return answer;
}

} // namespace

void __cdecl ShowFatalMessage(const char *text, const char *caption)
{
    ShowMessageBox(text, caption, MB_OK | MB_ICONERROR | MB_TOPMOST);
}

// ---- 0xc2dbf1 ----

bool __cdecl AskYesNo(const char *text, const char *caption)
{
    return ShowMessageBox(text, caption, MB_YESNO | MB_ICONERROR | MB_TOPMOST) == IDYES;
}

// ---- 0xc2d0a8 ----

void __cdecl RunFramework(void *framework, void *app, cRZCmdLine *commandLine)
{
    SetGlobalFramework(framework);
    FaceRelease face;
    if (static_cast<cIGZUnknown *>(app)->QueryInterface(0x66, &face.mFace)) SetGlobalApp(face.mFace);
    GlobalAppForMessageHook() = app;
    if (fw_startup::GZFrameWork_Startup(commandLine, 0)) GZFrameWork_Run();
    GZFrameWork_Shutdown();
}

// ---- 0xc2d121 ----

namespace {
// What both handlers end with: g_ExitCode = -1, then TerminateProcess(GetCurrentProcess(), -1).
void EndProcess()
{
    GlobalExitCode() = -1;
    HANDLE self = ImportSlot<HANDLE(__stdcall *)(), kIatGetCurrentProcess>()();
    ImportSlot<BOOL(__stdcall *)(HANDLE, UINT), kIatTerminateProcess>()(self, static_cast<UINT>(-1));
}
} // namespace

void __cdecl RunFrameworkGuarded(void *framework, void *app, cRZCmdLine *commandLine)
{
    try {
        RunFramework(framework, app, commandLine);
    } catch (const nGZGraphic4::cError &error) {
        const char *caption = MessageCaption().ToChar();
        const cRZString *message = nullptr;
        switch (error.mCode) {
        case 0: message = &MessageCode0(); break;
        case 1: message = &MessageCode1(); break;
        case 2: message = &MessageCode2(); break;
        default: message = &MessageOther(); break;
        }
        ShowFatalMessage(message->ToChar(), caption);
        EndProcess();
    } catch (const nRZGraphic4::cD3DException &error) {
        cRZString text;
        uint32_t value = error.GetError();
        text.Sprintf(ErrorFormat().ToChar(), value);
        ShowFatalMessage(text.ToChar(), MessageCaption().ToChar());
        EndProcess();
    }
}

// ---- 0xc2d23b ----

RunAppReportFn sRunAppReportOverride = nullptr;

namespace {
constexpr IatSlot kIatExitProcess = &ts2_rva_d9a2d8;
constexpr uint32_t kReporterInApp = 0x98; // 0x418be0 returns app + 0x98

// The __except filter (0xc2d29e). Only the first exception reports; one raised while the reporter
// runs (the filter then runs again for it) goes straight to the handler. Always selects it.
int RunAppFilter(int *seen, void *app, EXCEPTION_POINTERS *info)
{
    int previous = (*seen)++;
    if (previous == 0) {
        void *reporter = static_cast<uint8_t *>(app) + kReporterInApp;
        if (sRunAppReportOverride) sRunAppReportOverride(reporter, nullptr, info);
        else static_cast<appbase::ExceptionReporterObject *>(reporter)->Report(info);
    }
    return EXCEPTION_EXECUTE_HANDLER;
}
} // namespace

// Built /GS- like the original, so this __try is an SEH3 frame (__SEH_prolog, _except_handler3: the same library code
// the original uses). That fixes the crash path's unwind: _global_unwind2 passes RtlUnwind no exception record, so the
// /EHs frames below run no destructors before ExitProcess. An SEH4 frame (/GS) would pass the record and run them
// (tests/winmain_run_app.cpp tells the two apart).
int32_t __cdecl RunApp(void *framework, void *app, cRZCmdLine *commandLine)
{
    const auto *reporter = reinterpret_cast<const appbase::ExceptionReporterObject *>(static_cast<const uint8_t *>(app) + kReporterInApp);
    if (!ExceptionHandlingEnabled(reporter, nullptr)) {
        RunFramework(framework, app, commandLine);
    } else {
        int seen = 0;
        __try {
            RunFrameworkGuarded(framework, app, commandLine);
        } __except (RunAppFilter(&seen, app, GetExceptionInformation())) {
            ImportSlot<void(__stdcall *)(UINT), kIatExitProcess>()(0);
            __debugbreak();
        }
    }
    return GlobalExitCode();
}

} // namespace winmain
