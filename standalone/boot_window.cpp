// boot_window: the game started from our own exe, with its window, on a sandboxed copy of the game's files and an empty user
// folder (docs/subsystems/startup/boot-gate.md). boot_check proves the stages that need neither; this is the start itself:
// our WinMain, RunApp, the framework's loop and the start-up controller's states.
//
//   boot_window -w -nosound -activeUserDataDir:<repo>\local\userdata-N -activeAllUsersDataDir:<repo>\local\game-N\allusers
//
// The arguments are the game's own. Start it with tools/boot_window.ps1, which puts it into the instance and watches the
// player's real folder. The start writes (user data, options, logs), so before anything else the program checks for itself that
// it can only write under local\: see Sandbox. If not, it says why and exits with code 2.
//
// In the environment:
//   TS2_BOOT_STOP=<state>   quit, as the game's own exit does, once the start-up controller has done this state (kStates)
//                           or the game state controller has entered this mode (kModes: NeighborhoodChooser, Neighborhood,
//                           Lot). "Sandbox": end after the checks, before the game's code runs
//   TS2_BOOT_NEIGHBORHOOD=<prefix>  once in NeighborhoodChooser, post kMsgGoToNeighborhood for this neighbourhood (e.g. N001)
//   TS2_BOOT_LOT=<id-or-name>       once in Neighborhood, post kMsgRequestLot (numeric id -> "*<id>", else lot name)
//   TS2_BOOT_CONTROL=1      take commands from ts2control.txt beside the exe, as the host does, and log to ts2host.log there
//                           (boot_control.h; tools/game.ps1 -Unmapped)
//   TS2_UNBUILT=stop        end at the first class asked for that we haven't built (unbuilt_factories.cpp; code 3)
//
// Exit codes: the game's own (0 for a stop at the state asked for); 1 when the game ended before that state; 2 refused; 3 a
// class not built, with TS2_UNBUILT=stop; 4 a crash, which prints what it was (crash_report.cpp). Every state is printed as it
// comes. boot_window_unmapped is the same program linked so that a use of the game's image is such a crash and names its RVA.
#include "app/WinMain.h"
#include "app/WinMainInfra.h"
#include "boot_control.h"
#include "crash_report.h"
#include "game/owned.h"
#include "game/vtable.h"
#include "gz/FrameworkShape.h"
#include "gz/cGZMessageServer2.h"
#include "platform/SteamStub.h"
#include "rz/RZMessageServer.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZCmdLine.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "static_init.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSGameStateController.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ts/cTSNeighborhoodManager.h"
#include "ts/cTSStartupController.h"
#include "unbuilt_factories.h"

#include <windows.h>
#include <audiopolicy.h>
#include <mmdeviceapi.h>
#include <shlobj.h>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwctype>
#include <filesystem>
#include <string>
#include <string_view>

// The globals that only some of the image-free programs reach, so that each defines its own.
TS2_OWNED_STATIC(void *, d9a6f8) = reinterpret_cast<void *>(&steamstub::RunCallbacks);
TS2_OWNED_STATIC(void *, 10cc290){}; // GetCachedSingletonC's cache (StaticGetters2.h)
TS2_OWNED_STATIC(void *, 10f51c8){}; // the language service
TS2_OWNED_STATIC(void *, 10faf74){}; // the skin catalogue
TS2_OWNED_STATIC(void *, 10faf78){}; // the clothes catalogue

namespace {

namespace fs = std::filesystem;

constexpr int kStoppedEarly = 1, kRefused = 2, kCrashed = 4;

std::string Utf8(const wchar_t *text)
{
    const int size = WideCharToMultiByte(CP_UTF8, 0, text, -1, nullptr, 0, nullptr, nullptr);
    std::string out(size, '\0');
    WideCharToMultiByte(CP_UTF8, 0, text, -1, out.data(), size, nullptr, nullptr);
    return out.c_str(); // without the terminator it counted
}

// ---------------------------------------------------------------------------------------------
// The sandbox. local\ is the checkout's folder of game copies: local\game-N holds an instance's files, local\userdata-N its user
// data. Paths are compared as the file system resolves them, so a link that leads out of local\ is seen as what it is.

bool SameName(const fs::path &a, const fs::path &b) { return _wcsicmp(a.c_str(), b.c_str()) == 0; }

// Whether `path` is `folder` or inside it.
bool IsInside(const fs::path &path, const fs::path &folder)
{
    const auto [end, rest] = std::mismatch(folder.begin(), folder.end(), path.begin(), path.end(), SameName);
    return end == folder.end();
}

// "<prefix><number>", such as game-3.
bool IsNumbered(const std::wstring &name, std::wstring_view prefix)
{
    return name.size() > prefix.size() && _wcsnicmp(name.c_str(), prefix.data(), prefix.size()) == 0 &&
           std::all_of(name.begin() + prefix.size(), name.end(), [](wchar_t c) { return std::iswdigit(c) != 0; });
}

class Sandbox {
public:
    // Every check, each failure on a line of its own. True when all pass.
    bool Check(const cRZCmdLine &commandLine)
    {
        FindLocal();
        for (const char *name : {"activeUserDataDir", "activeAllUsersDataDir"}) CheckRequired(commandLine, name);
        for (int32_t i = 1; i < commandLine.ArgC(); ++i) CheckArgument(commandLine.ArgV(i));
        return mAllowed;
    }

private:
    void Refuse(const char *format, const auto &...values)
    {
        std::fprintf(stderr, "boot_window: refused: ");
        std::fprintf(stderr, format, values...);
        std::fprintf(stderr, "\n");
        mAllowed = false;
    }

    // The exe has to be <local>\game-N\EP9\TSBin\<exe>: the game finds its files from there, and local\ is found from it.
    void FindLocal()
    {
        wchar_t file[MAX_PATH] = {};
        const DWORD length = GetModuleFileNameW(nullptr, file, MAX_PATH);
        std::error_code error;
        const fs::path exe = length < MAX_PATH ? fs::weakly_canonical(file, error) : fs::path();
        const fs::path bin = exe.parent_path(), game = bin.parent_path().parent_path(), local = game.parent_path();
        if (error || !SameName(bin.filename(), L"TSBin") || !SameName(bin.parent_path().filename(), L"EP9") ||
            !IsNumbered(game.filename(), L"game-") || !SameName(local.filename(), L"local")) {
            Refuse("the program is not in local\\game-N\\EP9\\TSBin of an instance (tools/instances.ps1): %ls", file);
            return;
        }
        mLocal = local;
    }

    void CheckRequired(const cRZCmdLine &commandLine, const char *name)
    {
        cRZString value;
        if (!commandLine.IsSwitchPresent(*cRZString(name).AsInterface(), *value.AsInterface(), true))
            Refuse("-%s:<folder> is missing: the game would use the player's own", name);
    }

    // Any switch that names a folder, by its name's end: the two above and, for instance, logDir.
    // cRZCmdLine accepts '-', '/' and '\' as switch prefixes (kSwitchPrefixes in cRZCmdLine.size.cpp).
    void CheckArgument(const char *argument)
    {
        if (*argument != '-' && *argument != '/' && *argument != '\\') return;
        const std::string_view text(argument + 1);
        const size_t colon = text.find(':');
        std::string name(text.substr(0, colon));
        std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { return char(std::tolower(c)); });
        if (name == "userdatamode") {
            Refuse("-userDataMode can make the game ignore -activeUserDataDir");
            return;
        }
        if (colon == std::string_view::npos || !name.ends_with("dir")) return;
        std::string folder(text.substr(colon + 1));
        std::erase(folder, '"');
        CheckFolder(name, folder);
    }

    void CheckFolder(const std::string &name, const std::string &folder)
    {
        std::error_code error;
        const fs::path given = fs::u8path(folder); // the game takes its command line as UTF-8 text
        const fs::path resolved = fs::weakly_canonical(given, error);
        if (error || !given.is_absolute()) {
            Refuse("-%s: not a full path: %s", name.c_str(), folder.c_str());
            return;
        }
        if (IsPlayers(resolved)) Refuse("-%s: in the player's own Documents\\EA Games: %s", name.c_str(), folder.c_str());
        if (mLocal.empty()) return; // refused already
        // Not local\ itself, nor its other folders: the backup of the player's data is one of them.
        const fs::path inLocal = IsInside(resolved, mLocal) ? resolved.lexically_relative(mLocal) : fs::path();
        const std::wstring first = inLocal.empty() ? L"" : inLocal.begin()->wstring();
        if (!IsNumbered(first, L"userdata-") && !IsNumbered(first, L"game-"))
            Refuse("-%s: not in a userdata-N or game-N folder of %ls: %s", name.c_str(), mLocal.c_str(), folder.c_str());
    }

    static bool IsPlayers(const fs::path &path)
    {
        bool inside = false;
        for (const KNOWNFOLDERID &id : {FOLDERID_Documents, FOLDERID_PublicDocuments}) {
            wchar_t *documents = nullptr;
            std::error_code error;
            if (SUCCEEDED(SHGetKnownFolderPath(id, KF_FLAG_DONT_VERIFY, nullptr, &documents)))
                inside |= IsInside(path, fs::weakly_canonical(fs::path(documents) / L"EA Games", error));
            CoTaskMemFree(documents);
        }
        return inside;
    }

    fs::path mLocal; // empty: not found
    bool mAllowed = true;
};

// ---------------------------------------------------------------------------------------------
// The start-up controller's states, watched from the framework's tick. The controller does at most one state per tick (each
// posts the message for the next, which the message server sends the tick after), so looking once per tick misses none.

struct StateName {
    int32_t state;
    const char *name;
};
constexpr StateName kStates[] = {
    {cTSStartupController::kStateBegin, "Begin"},
    {cTSStartupController::kStateOpenWindow, "OpenWindow"},
    {cTSStartupController::kStateInstallStagedContent, "InstallStagedContent"},
    {cTSStartupController::kStateStartInterface, "StartInterface"},
    {cTSStartupController::kStateSendRequest, "SendRequest"},
    {cTSStartupController::kStateAwaitAnswer, "AwaitAnswer"},
    {cTSStartupController::kStateInstallUserData, "InstallUserData"},
    {cTSStartupController::kStateOpenContent, "OpenContent"},
    {cTSStartupController::kStateReadShaderOptions, "ReadShaderOptions"},
    {cTSStartupController::kStateCreateSceneManagers, "CreateSceneManagers"},
    {cTSStartupController::kStateStartServices, "StartServices"},
    {cTSStartupController::kStateLoadLotCatalog, "LoadLotCatalog"},
    {cTSStartupController::kStateLoadObjectTypes, "LoadObjectTypes"},
    {cTSStartupController::kStateLoadObjectDefinitions, "LoadObjectDefinitions"},
    {cTSStartupController::kStateLoadCatalog, "LoadCatalog"},
    {cTSStartupController::kStateLoadEffects, "LoadEffects"},
    {cTSStartupController::kStateCreateObjectModule, "CreateObjectModule"},
    {cTSStartupController::kStateCreateScoreManagers, "CreateScoreManagers"},
    {cTSStartupController::kStateCreateSimulator, "CreateSimulator"},
    {cTSStartupController::kStateCreateCameraEffects, "CreateCameraEffects"},
    {cTSStartupController::kStateCreateSceneObjects, "CreateSceneObjects"},
    {cTSStartupController::kStateSetUpLights, "SetUpLights"},
    {cTSStartupController::kStateAnnounceSceneReady, "AnnounceSceneReady"},
    {cTSStartupController::kStateCreateRouteManager, "CreateRouteManager"},
    {cTSStartupController::kStateCreateLot, "CreateLot"},
    {cTSStartupController::kStateLoadNeighborhoods, "LoadNeighborhoods"},
    {cTSStartupController::kStatePreloadAnimations, "PreloadAnimations"},
    {cTSStartupController::kStateLoadNeighborhoodAnimation, "LoadNeighborhoodAnimation"},
    {cTSStartupController::kStateCreateWantSimulator, "CreateWantSimulator"},
    {cTSStartupController::kStateCreateMemorySimulator, "CreateMemorySimulator"},
    {cTSStartupController::kStateFinished, "Finished"},
};

struct ModeName {
    uint32_t mode;
    const char *name;
};
constexpr ModeName kModes[] = {
    {cTSGameStateController::kModeStartup, "Startup"},
    {cTSGameStateController::kModeEnteringChooser, "EnteringChooser"},
    {cTSGameStateController::kModeNeighborhoodChooser, "NeighborhoodChooser"},
    {cTSGameStateController::kModeInstallingTemplate, "InstallingTemplate"},
    {cTSGameStateController::kModeEnteringNeighborhood, "EnteringNeighborhood"},
    {cTSGameStateController::kModeNeighborhood, "Neighborhood"},
    {cTSGameStateController::kModeNeighborhoodInLotTransition, "NeighborhoodInLotTransition"},
    {cTSGameStateController::kModeLeavingNeighborhood, "LeavingNeighborhood"},
    {cTSGameStateController::kModeLoadingLot, "LoadingLot"},
    {cTSGameStateController::kModeLot, "Lot"},
    {cTSGameStateController::kModeLeavingLot, "LeavingLot"},
    {cTSGameStateController::kModeAskingPlayer, "AskingPlayer"},
    {cTSGameStateController::kModeShuttingDown, "ShuttingDown"},
    {cTSGameStateController::kModeShutDown, "ShutDown"},
};

const char *NameOf(int32_t state)
{
    const auto found = std::find_if(std::begin(kStates), std::end(kStates), [=](const StateName &s) { return s.state == state; });
    return found != std::end(kStates) ? found->name : "unknown";
}

const char *NameOfMode(uint32_t mode)
{
    const auto found = std::find_if(std::begin(kModes), std::end(kModes), [=](const ModeName &m) { return m.mode == mode; });
    return found != std::end(kModes) ? found->name : "unknown";
}

constexpr uint32_t kMsgGoToNeighborhood = 0xcbea26d7;
constexpr uint32_t kMsgRequestLot = 0x2bea2063;

BOOL CALLBACK PrintWindow(HWND window, LPARAM)
{
    char className[64] = "";
    RECT size = {};
    GetClassNameA(window, className, sizeof className);
    GetClientRect(window, &size);
    std::printf("  window of class %s, %ldx%ld, %s\n", className, size.right, size.bottom, IsWindowVisible(window) ? "visible" : "hidden");
    return TRUE;
}

class StateProbe {
public:
    // False for a name that is neither a startup state nor a game mode.
    static bool SetStop(const char *name)
    {
        const auto foundState =
            std::find_if(std::begin(kStates), std::end(kStates), [=](const StateName &s) { return !_stricmp(s.name, name); });
        if (foundState != std::end(kStates)) {
            sStop = foundState->state;
            return true;
        }
        const auto foundMode =
            std::find_if(std::begin(kModes), std::end(kModes), [=](const ModeName &m) { return !_stricmp(m.name, name); });
        if (foundMode != std::end(kModes)) {
            sStopMode = foundMode->mode;
            return true;
        }
        return false;
    }

    static void SetNeighborhood(const char *name) { sNeighborhood = name ? name : ""; }
    static void SetLot(const char *lot) { sLot = lot ? lot : ""; }

    // cCTGFramework::sTickObserver: called at the start of each tick, before the services' turns.
    static void OnTick()
    {
        if (bootcontrol::sActive) bootcontrol::OnTick();
        ++sTicks;
        if (sQuitting) return;
        const auto *const gameState = static_cast<const cTSGameStateController *>(
            static_cast<cITSGameStateController *>(GetGameStateController()));
        if (!gameState) return;

        if (const cTSStartupController *const startup = gameState->mStartupController.Get();
            startup && startup->mState != sState) {
            const int32_t done = sState;
            sState = startup->mState;
            std::printf("state 0x%02x %s (tick %u, %.1f s)\n", unsigned(sState), NameOf(sState), sTicks, Elapsed());
            if (sStop != kNone && (done == sStop || (sStop == cTSStartupController::kStateFinished && sState == sStop))) {
                QuitNow(NameOf(sStop), 0);
                return;
            }
        }

        const uint32_t mode = gameState->mModeId;
        if (mode != sMode) {
            sMode = mode;
            sModeEnteredTick = sTicks;
            std::printf("mode 0x%08x %s (tick %u, %.1f s)\n", mode, NameOfMode(mode), sTicks, Elapsed());
        }

        if (!sNeighborhood.empty() && !sPostedNeighborhood && mode == cTSGameStateController::kModeNeighborhoodChooser &&
            sTicks >= sModeEnteredTick + kSettleTicks) {
            sPostedNeighborhood = true;
            if (!sLot.empty()) {
                sPostedLot = true;
                if (!PostEnterNeighborhoodLot(sNeighborhood.c_str(), sLot.c_str())) {
                    QuitNow("neighborhood not found", 1);
                    return;
                }
            } else if (!PostEnterNeighborhood(sNeighborhood.c_str())) {
                QuitNow("neighborhood not found", 1);
                return;
            }
        }

        if (!sLot.empty() && !sPostedLot && mode == cTSGameStateController::kModeNeighborhood &&
            sTicks >= sModeEnteredTick + kSettleTicks) {
            sPostedLot = true;
            PostEnterLot(sLot.c_str());
        }

        if (sStopMode != 0 && mode == sStopMode && sTicks >= sModeEnteredTick + kSettleTicks) {
            QuitNow(NameOfMode(sStopMode), 0);
        }
    }

    // Whether the game ended where it was asked to (or was not asked).
    static bool StoppedAsAsked() { return (sStop == kNone && sStopMode == 0) || (sQuitting && sQuitCode == 0); }

private:
    static double Elapsed() { return GetTickCount64() / 1000.0 - sStart; }

    static void QuitNow(const char *reason, int32_t code)
    {
        sQuitting = true;
        sQuitCode = code;
        std::printf("stop: %s (code %d)\n", reason, code);
        EnumThreadWindows(GetCurrentThreadId(), &PrintWindow, 0);
        unbuilt::PrintRequested();
        if (code == 0) {
            auto *const gameState = static_cast<cTSGameStateController *>(
                static_cast<cITSGameStateController *>(GetGameStateController()));
            if (gameState && gameState->GetModeId() == cTSGameStateController::kModeLot) {
                gameState->Quit(0);
                return;
            }
        }
        RZFramework()->Quit(code);
    }

    static cITSNeighborhoodInfo *LookupNeighborhood(const char *prefix)
    {
        cITSGlobals *const globals = TSGlobals();
        auto *const neighborhoods = globals ? As<cITSNeighborhoodManager>(globals->GetNeighborhoodManager()) : nullptr;
        if (!neighborhoods) {
            std::fprintf(stderr, "boot_window: NeighborhoodManager is null\n");
            return nullptr;
        }
        auto *const info = static_cast<cITSNeighborhoodInfo *>(neighborhoods->GetByName(prefix));
        if (!info) {
            std::fprintf(stderr, "boot_window: neighbourhood '%s' not found; available:", prefix);
            for (void *p = neighborhoods->First(); p; p = neighborhoods->Next()) {
                auto *const entry = static_cast<cITSNeighborhoodInfo *>(p);
                if (const cIGZString *const name = entry->GetFilePrefix()) std::fprintf(stderr, " %s", name->ToChar());
            }
            std::fprintf(stderr, "\n");
        }
        return info;
    }

    static std::string FormatLotSpec(const char *lotSpec)
    {
        const bool allDigits = *lotSpec != '\0' && std::all_of(lotSpec, lotSpec + std::strlen(lotSpec),
                                                               [](unsigned char c) { return std::isdigit(c) != 0; });
        return allDigits ? ("*" + std::string(lotSpec)) : std::string(lotSpec);
    }

    static bool PostEnterNeighborhood(const char *prefix)
    {
        cITSNeighborhoodInfo *const info = LookupNeighborhood(prefix);
        if (!info) return false;
        const cRZAutoRefCount<cRZMessage2Standard> msg(new cRZMessage2Standard);
        msg->SetType(kMsgGoToNeighborhood);
        msg->SetData1(0);
        msg->SetIGZUnknown(info);
        static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessagePost(msg.Get(), false);
        std::printf("action: posted kMsgGoToNeighborhood '%s' (tick %u, %.1f s)\n", prefix, sTicks, Elapsed());
        return true;
    }

    static bool PostEnterNeighborhoodLot(const char *prefix, const char *lotSpec)
    {
        cITSNeighborhoodInfo *const info = LookupNeighborhood(prefix);
        if (!info) return false;
        const std::string spec = std::string(prefix) + ";" + FormatLotSpec(lotSpec);
        const cRZAutoRefCount<cRZMessage2Standard> msg(new cRZMessage2Standard);
        msg->SetType(kMsgRequestLot);
        msg->SetData1(0x3000);
        msg->SetData2(static_cast<uint32_t>(-1));
        msg->SetIGZUnknown(info);
        const cRZAutoRefCount<cIGZString> text((new cRZString(spec.c_str()))->AsInterface());
        msg->SetString(text.Get());
        static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessagePost(msg.Get(), false);
        std::printf("action: posted kMsgRequestLot '%s' (tick %u, %.1f s)\n", spec.c_str(), sTicks, Elapsed());
        return true;
    }

    static void PostEnterLot(const char *lotSpec)
    {
        const std::string spec = FormatLotSpec(lotSpec);
        const cRZAutoRefCount<cRZMessage2Standard> msg(new cRZMessage2Standard);
        msg->SetType(kMsgRequestLot);
        msg->SetData1(0x3000);
        msg->SetData2(static_cast<uint32_t>(-1));
        const cRZAutoRefCount<cIGZString> text((new cRZString(spec.c_str()))->AsInterface());
        msg->SetString(text.Get());
        static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessagePost(msg.Get(), false);
        std::printf("action: posted kMsgRequestLot '%s' (tick %u, %.1f s)\n", spec.c_str(), sTicks, Elapsed());
    }

    static constexpr int32_t kNone = -1;
    static constexpr unsigned kSettleTicks = 5;
    static inline int32_t sStop = kNone, sState = kNone, sQuitCode = 0;
    static inline uint32_t sStopMode = 0, sMode = 0;
    static inline unsigned sTicks = 0, sModeEnteredTick = 0;
    static inline bool sQuitting = false, sPostedNeighborhood = false, sPostedLot = false;
    static inline std::string sNeighborhood, sLot;
    static inline const double sStart = GetTickCount64() / 1000.0;
};

// RunApp catches every exception, reports it into the game's log folder and ends the process with code 0. This program
// reports it here instead.
uint32_t __fastcall ReportCrash(void *, void *, void *exceptionPointers)
{
    crashreport::Print(static_cast<const EXCEPTION_POINTERS *>(exceptionPointers));
    unbuilt::PrintRequested();
    bootcontrol::RecordExit(kCrashed);
    TerminateProcess(GetCurrentProcess(), kCrashed);
    return 0;
}

// Quiet mode (TS2REIMPL_QUIET=1, tools/boot_window.ps1 -Quiet): keep any window off-screen, return focus to the
// user's window, and mute this process's WASAPI audio session (so -Sound tests run the full live audio mixer silently),
// matching src/hook/quiet.cpp. Also intercept MessageBoxA so a fatal/error box logs to stderr and never blocks.
extern "C" void *ts2_rva_d9a568; // MessageBoxA import slot (standalone/owned_statics.cpp)

int WINAPI QuietMessageBoxA(HWND, LPCSTR text, LPCSTR caption, UINT type)
{
    std::fprintf(stderr, "boot_window: quiet MessageBoxA (flags=0x%x) [%s]: %s\n", type, caption ? caption : "",
                 text ? text : "");
    unbuilt::PrintRequested();
    return (type & MB_TYPEMASK) == MB_YESNO ? IDYES : IDOK;
}

HWND gQuietUserWindow = nullptr;

bool MuteSession(bool mute = true)
{
    IMMDeviceEnumerator *enumerator = nullptr;
    IMMDevice *device = nullptr;
    IAudioSessionManager *manager = nullptr;
    ISimpleAudioVolume *volume = nullptr;
    const bool ok =
        SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator),
                                   reinterpret_cast<void **>(&enumerator))) &&
        SUCCEEDED(enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &device)) &&
        SUCCEEDED(device->Activate(__uuidof(IAudioSessionManager), CLSCTX_ALL, nullptr,
                                   reinterpret_cast<void **>(&manager))) &&
        SUCCEEDED(manager->GetSimpleAudioVolume(nullptr, FALSE, &volume)) &&
        SUCCEEDED(volume->SetMute(mute ? TRUE : FALSE, nullptr));
    if (volume) volume->Release();
    if (manager) manager->Release();
    if (device) device->Release();
    if (enumerator) enumerator->Release();
    return ok;
}

BOOL CALLBACK MoveOwnWindowOffScreen(HWND hwnd, LPARAM)
{
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid != GetCurrentProcessId() || !IsWindowVisible(hwnd) || GetWindow(hwnd, GW_OWNER)) return TRUE;
    RECT r{};
    if (GetWindowRect(hwnd, &r)) {
        const int right = GetSystemMetrics(SM_XVIRTUALSCREEN) + GetSystemMetrics(SM_CXVIRTUALSCREEN);
        if (r.left < right) {
            SetWindowPos(hwnd, HWND_BOTTOM, right + 64, GetSystemMetrics(SM_YVIRTUALSCREEN), 0, 0,
                         SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
        }
    }
    if (GetForegroundWindow() == hwnd && gQuietUserWindow && IsWindow(gQuietUserWindow))
        SetForegroundWindow(gQuietUserWindow);
    return TRUE;
}

DWORD WINAPI QuietWorker(LPVOID)
{
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    for (int tick = 0;; ++tick) {
        EnumWindows(&MoveOwnWindowOffScreen, 0);
        if (tick % 20 == 0) MuteSession(true);
        Sleep(tick < 600 ? 50 : 500);
    }
}

bool StartQuietIfRequested()
{
    const char *const quiet = std::getenv("TS2REIMPL_QUIET");
    if (!quiet || !*quiet) return false;
    ts2_rva_d9a568 = reinterpret_cast<void *>(&QuietMessageBoxA);
    gQuietUserWindow = GetForegroundWindow();
    if (SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) {
        MuteSession(true);
        CoUninitialize();
    }
    if (HANDLE t = CreateThread(nullptr, 0, &QuietWorker, nullptr, 0, nullptr)) CloseHandle(t);
    return true;
}

} // namespace

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0); // the trap ends the process without a flush
    const cRZCmdLine commandLine(Utf8(GetCommandLineW()).c_str()); // as WinMain reads it
    if (!Sandbox().Check(commandLine)) return kRefused;
    bootcontrol::StartIfRequested(); // the first write
    if (const char *const stop = std::getenv("TS2_BOOT_STOP")) {
        if (!_stricmp(stop, "Sandbox")) {
            std::printf("boot_window: the sandbox checks pass\n");
            bootcontrol::RecordExit(0);
            return 0;
        }
        if (!StateProbe::SetStop(stop)) {
            std::fprintf(stderr, "boot_window: refused: TS2_BOOT_STOP=%s is no state or mode. The states:", stop);
            for (const StateName &state : kStates) std::fprintf(stderr, " %s", state.name);
            std::fprintf(stderr, " | modes:");
            for (const ModeName &mode : kModes) std::fprintf(stderr, " %s", mode.name);
            std::fprintf(stderr, "\n");
            return kRefused;
        }
    }
    if (const char *const hood = std::getenv("TS2_BOOT_NEIGHBORHOOD"); hood && *hood) StateProbe::SetNeighborhood(hood);
    if (const char *const lot = std::getenv("TS2_BOOT_LOT"); lot && *lot) StateProbe::SetLot(lot);

    const bool quiet = StartQuietIfRequested();
    standalone::InitialiseStatics();
    winmaininfra::WinMainSeams &seams = winmaininfra::Seams();
    // The handlers go to our own CRT: the default is the image's, which only a hosted game has.
    seams.installHandlers = [] { winmaininfra::InstallHandlers(winmaininfra::kOwnCrt); };
    winmain::sRunAppReportOverride = &ReportCrash;
    static const auto runApp = seams.runApp;
    seams.runApp = [](void *framework, void *app, void *appCommandLine) {
        gz::cCTGFramework::sTickObserver = &StateProbe::OnTick;
        const int32_t code = runApp(framework, app, appCommandLine);
        gz::cCTGFramework::sTickObserver = nullptr;
        return code;
    };
    const int showCmd = quiet ? SW_SHOWNOACTIVATE : SW_SHOWDEFAULT;
    int code = winmaininfra::WinMainBody(GetModuleHandleA(nullptr), nullptr, GetCommandLineA(), showCmd);
    std::printf("boot_window: the game ended with code %d\n", code);
    if (code == 0 && !StateProbe::StoppedAsAsked()) {
        std::printf("boot_window: before the state asked for\n");
        code = kStoppedEarly;
    }
    bootcontrol::RecordExit(code);
    return code;
}
