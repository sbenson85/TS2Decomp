// boot_check: the game's own start, linked with no game image (docs/subsystems/startup.md, "The boot gate").
//
//   boot_check [--check]      the first stages of the start, in the game's order, as far as they work without the image:
//                             no window, no game file read, nothing written. A line per stage; exit code 0 when all passed
//   boot_check --run-winmain  our WinMain, as an exe of ours will call it. Not for running yet: it is a real game start on
//                             the player's own user folder, and it reaches the image, which ends the process
//                             (standalone/noimage_trap.cpp)
//
// The other image-free programs each prove one subsystem among stand-ins. This one has no stand-ins: --run-winmain makes
// the linker keep all that the start can reach (WinMain, RunApp, GZFrameWork_Startup, cTSAppFW, cCTGFramework, the COM
// directors and every class they make), so `tools/noimage.py --gate boot_check` lists the image references between us and
// an exe that starts by itself. tools/noimage_gates.json holds their number, and a rise fails the check. One kind it
// can't count: a class whose factory is still the game's. unbuilt_factories.cpp stands in for those, "unwired_factories" in the same file
// holds their number down, and the directors' stage prints them.
//
// WinMain is called by our CRT's own start here. app/WinMainStart.h is the start of the image's CRT, which this exe doesn't
// have, and the game's static initialisers are the constructors of the statics in owned_statics.cpp, but for the few that
// standalone/static_init.h runs, first thing in both modes.
#include "app/AppCOMDirectors.h"
#include "app/WinMain.h"
#include "app/WinMainInfra.h"
#include "game/owned.h"
#include "gz/Framework.h"
#include "gz/FrameworkShape.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZSystemService.h"
#include "platform/SteamStub.h"
#include "rz/COMDirectors.h"
#include "rz/RZCOMDllDirectorShape.h"
#include "rz/RZMemory.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/cRZCmdLine.h"
#include "rz/cRZString.h"
#include "static_init.h"
#include "unbuilt_factories.h"

#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <map>

// The globals that only some of the image-free programs reach, so that each defines its own.
TS2_OWNED_STATIC(void *, d9a6f8) = reinterpret_cast<void *>(&steamstub::RunCallbacks);
TS2_OWNED_STATIC(void *, 10cc290){}; // GetCachedSingletonC's cache (StaticGetters2.h)
TS2_OWNED_STATIC(void *, 10f51c8){}; // the language service
TS2_OWNED_STATIC(void *, 10faf74){}; // the skin catalogue
TS2_OWNED_STATIC(void *, 10faf78){}; // the clothes catalogue

namespace {

// The checks of the stage that is running. A stage prints its line when it ends, so a crash (crash_report.cpp) or the trap
// comes after the line of the last stage that worked.
class Stage {
public:
    explicit Stage(const char *name) : mName(name) {}
    Stage(const Stage &) = delete;
    Stage &operator=(const Stage &) = delete;
    ~Stage()
    {
        std::printf("%s  %s: %s\n", mPassed ? "pass" : "FAIL", mName, mDetail);
        sAllPassed &= mPassed;
    }

    void Check(bool ok, const char *what)
    {
        if (!ok) std::printf("      failed: %s\n", what);
        mPassed &= ok;
    }
    template <class... Values> void Detail(const char *format, Values... values)
    {
        std::snprintf(mDetail, sizeof mDetail, format, values...);
    }

    static bool AllPassed() { return sAllPassed; }

private:
    const char *mName;
    char mDetail[160] = "";
    bool mPassed = true;
    static inline bool sAllPassed = true;
};

gz::cCTGFramework &TheFramework() { return ts2_rva_10fdb50.framework; }

// The static initialisers that no constructor of ours stands for, and a look at what each built.
void InitialiseStatics()
{
    Stage stage("static initialisers");
    const unsigned run = standalone::InitialiseStatics();
    stage.Check(run == standalone::BuiltHereCount(), "each ran");
    stage.Check(standalone::InitialiseStatics() == 0, "once only");
    auto *const lastSet = reinterpret_cast<cITSMotiveCurveSet *>(std::end(ts2_rva_10da808) - sizeof(staticinit::MotiveCurveSet));
    stage.Check(lastSet->GetCurveCount() == staticinit::MotiveCurveSet::kCurves, "the last curve set has its curves");
    auto *const thread = reinterpret_cast<cIGZCallbackThread *>(ts2_rva_10f59e8);
    cIGZCallbackThread *face = nullptr;
    stage.Check(thread->QueryInterface(cRZCallbackThread::kIid, reinterpret_cast<void **>(&face)) && face == thread,
                "the default callback thread answers");
    stage.Check(comdir::GetDirector(comdir::kDir_MadCow)->GetDirectorID() ==
                    comdir::kDirectorSpecs[comdir::kDir_MadCow].id, "the MadCow director is built");
    stage.Detail("%u run here, of the %u the host runs in the image's storage", run,
                 unsigned(std::size(standalone::kStaticInitAudit)));
}

void CheckAllocator()
{
    Stage stage("allocator");
    void *block = RZMemory::Malloc(100);
    stage.Check(block != nullptr, "Malloc");
    std::memset(block, 0x5a, 100);
    block = RZMemory::Realloc(block, 100000);
    stage.Check(block && static_cast<uint8_t *>(block)[99] == 0x5a, "Realloc keeps the contents");
    RZMemory::Free(block);
    stage.Detail("the general allocator (0x10cb098) gives, grows and takes back a block");
}

// What WinMain does before RunApp, but for the application: its constructor runs without the image too, but it takes the
// game's own single-instance mutex, which a game starting meanwhile would see (docs/subsystems/startup.md).
void BuildFramework(const cRZCmdLine &commandLine)
{
    Stage stage("framework");
    winmaininfra::WinMainSeams &seams = winmaininfra::Seams();
    seams.constructFramework(&ts2_rva_10fdb50);
    seams.registerAtExit(&winmaininfra::DestroyFramework);
    winmain::SetGlobalFramework(&TheFramework());
    stage.Check(RZFramework() == static_cast<cIGZFrameWork *>(&TheFramework()), "it is the global framework");

    TheFramework().SetCommandLine(commandLine);
    gz::cGZFramework::CommitCommandLine(&TheFramework().mCmdLine);
    const cRZString noSound("nosound"), memoryReport("memoryReport");
    cIGZCmdLine *const kept = RZFramework()->CommandLine();
    stage.Check(kept->IsSwitchPresent(*noSound.AsInterface()), "the command line has its switch");
    stage.Check(!kept->IsSwitchPresent(*memoryReport.AsInterface()), "and no other");
    stage.Detail("cCTGFramework built in place, global, with the command line");
}

// GZFrameWork_Startup's first steps.
cIGZCOM *StartCOM()
{
    Stage stage("COM");
    auto *const com = static_cast<cIGZCOM *>(TheFramework().GetCOMObject());
    stage.Check(com->RealInit(), "RealInit");
    com->SetServiceRunning(true);
    cIGZSystemService *service = nullptr;
    stage.Check(com->QueryInterface(cIGZSystemService::kIID, reinterpret_cast<void **>(&service)), "cGZCOM is a service");
    stage.Check(TheFramework().AddSystemService(service), "added to the framework");
    service->Release();
    stage.Check(GZCOM() == com, "the root director has it");
    stage.Check(GetCOMDirector()->GetDirectorID() == rz::cGZCOMDirector::kId, "the root director's id");
    stage.Detail("cGZCOM started and registered, root director built");
    return com;
}

struct FactoryCount {
    unsigned ours = 0, theGames = 0;
};

// Whether `director` has the class with our factory, or with the one that stands for a class we haven't built.
bool HasFactory(const rz::cRZCOMDllDirector &director, uint32_t clsid, void *ours, uint32_t gameRva, FactoryCount &count)
{
    ++(ours ? count.ours : count.theGames);
    const auto found = director.mClasses.find(clsid);
    return found != director.mClasses.end() && found->second.factory == (ours ? ours : comdir::UnbuiltFactory(gameRva));
}

// All 41 directors and the audio director, under the root as cTSAppFW::AddCOMDirectorsHere puts them.
void BuildDirectors()
{
    Stage stage("directors");
    FactoryCount total;
    char unfinished[1024] = "";
    size_t length = 0;
    const auto add = [&](const char *name, const FactoryCount &count) {
        total.ours += count.ours;
        total.theGames += count.theGames;
        if (count.theGames)
            length += std::snprintf(unfinished + length, sizeof unfinished - length, " %s %u/%u", name, count.theGames,
                                    count.ours + count.theGames);
    };

    for (unsigned index = 0; index < comdir::kDirectorCount; ++index) {
        const comdir::DirectorSpec &spec = comdir::kDirectorSpecs[index];
        rz::cRZCOMDllDirector *const director = comdir::GetDirector(index);
        stage.Check(director->GetDirectorID() == spec.id, spec.name);
        FactoryCount count;
        for (const comdir::Step *step = comdir::kSteps + spec.firstStep, *end = step + spec.stepCount; step != end; ++step)
            if (step->op == comdir::kAddCls || step->op == comdir::kAddClsDirect || step->op == comdir::kAddClsIfSimProbe)
                stage.Check(HasFactory(*director, step->a, step->Factory(), step->b, count), spec.name);
        add(spec.name, count);
    }
    comdir::AudioDirector *const audio = comdir::GetAudioDirector();
    stage.Check(audio->GetDirectorID() == comdir::AudioDirector::kId, "the audio director's id");
    FactoryCount count;
    for (unsigned i = 0; i < comdir::kAudioClassCount; ++i)
        stage.Check(HasFactory(*audio, comdir::kAudioClasses[i].clsid, comdir::kAudioClasses[i].Factory(),
                               comdir::kAudioClasses[i].factoryRva, count), "audio");
    add("cTSAudioCOMDirector", count);

    GetCOMDirector()->AddDirector(comdir::GetDirector(comdir::kDir_TSAppFW));
    GetCOMDirector()->AddDirector(audio);
    std::printf("      class factories still the game's:%s\n", unfinished);
    stage.Detail("%u built; class factories: %u ours, %u still the game's", comdir::kDirectorCount + 1, total.ours,
                 total.theGames);
}

// A class that is still the game's (standalone/unbuilt_factories.cpp): asked for, it is reported and refused, as a class no
// director knows. One of each kind of factory, while there is one.
void AskForUnbuiltClasses()
{
    Stage stage("classes not built");
    const unsigned before = unbuilt::RequestedCount();
    unsigned asked = 0;
    for (const comdir::Op kind : {comdir::kAddCls, comdir::kAddClsDirect}) {
        const comdir::DirectorSpec &last = comdir::kDirectorSpecs[comdir::kDirectorCount - 1];
        const comdir::Step *const end = comdir::kSteps + last.firstStep + last.stepCount;
        const comdir::Step *const open =
            std::find_if(comdir::kSteps, end, [&](const comdir::Step &step) { return step.op == kind && !step.Factory(); });
        if (open == end) continue;
        ++asked;
        void *object = nullptr;
        stage.Check(!GetCOMDirector()->GetClassObject(open->a, 1, &object) && !object, "it gives no object");
    }
    stage.Check(unbuilt::RequestedCount() == before + asked, "each is reported");
    stage.Detail("%u asked for, reported and refused", asked);
}

struct ExpectedService {
    uint32_t id;
    int32_t priority; // the framework starts and ticks the services in this order
    const char *name;
};

// Whether `service` is the one expected; says what it is instead.
void CheckService(Stage &stage, const ExpectedService &expected, cIGZSystemService *service)
{
    char what[128];
    if (service)
        std::snprintf(what, sizeof what, "%s: 0x%08x, priority %d", expected.name, service->GetServiceID(),
                      service->GetServicePriority());
    else
        std::snprintf(what, sizeof what, "%s: missing", expected.name);
    stage.Check(service && service->GetServiceID() == expected.id && service->GetServicePriority() == expected.priority, what);
}

// The framework's services by id. Two of one id would be one here, but AddSystemService refuses the second.
std::map<uint32_t, cIGZSystemService *> RegisteredServices()
{
    std::map<uint32_t, cIGZSystemService *> services;
    for (const auto &[priority, entry] : TheFramework().mServices)
        services.emplace(entry.mId, entry.mService.Get<cIGZSystemService>());
    return services;
}

// The services cTSAppFW's director makes itself when it starts, through the whole chain of directors.
void CreateApplicationServices(cIGZCOM *com)
{
    Stage stage("class objects");
    constexpr struct {
        uint32_t clsid;
        ExpectedService service;
    } kClasses[] = {
        {0xa3024279, {0x441e5070, -3000000, "cRZLanguageManager"}},
        {0x04063236, {0x64063387, 5000000, "cGZMessageServer"}},
        {0x252294e9, {0x04fa845b, 5000000, "cGZMessageServer2"}},
        {0x8c6965a7, {0xac6965bc, -3000000, "cTSMaterialCatalog"}},
        {0x51814215, {0x5181421b, 0, "cTSGameTipService"}},
        {0x7181c501, {0x51817c0d, 0, "cTSTradeableRewardsService"}},
    };
    for (const auto &[clsid, expected] : kClasses) {
        cIGZSystemService *service = nullptr;
        // the answer is in the low byte (cIGZCOM.h)
        const bool made = static_cast<uint8_t>(com->GetClassObject(clsid, cIGZSystemService::kIID, &service)) != 0;
        CheckService(stage, expected, made ? service : nullptr);
        if (service) service->Release();
    }
    stage.Detail("%u of the application's services made through GZCOM()->GetClassObject", unsigned(std::size(kClasses)));
}

// What the directors of StartDirectors register, by id. The ids and priorities are the running game's (its list of
// services at the main menu, tools/services.py), not read back from this program: a director that starts but loses a
// service, or registers one more, fails here.
constexpr ExpectedService kStartedServices[] = {
    {0x04fa845b, 5000000, "cGZMessageServer2"},
    {0x056b906e, 1750001, "cTSPersistSystem"},
    {0x0c4f252f, -3000000, "cTSBinCatalog"},
    {0x0dc7057a, -1000000, "cTSContentRegistry"},
    {0x1af85bfb, 499998, "cGZSndMgr"},
    {0x1b2ce671, 499999, "cHitMan"},
    {0x20673960, 900000, "cGZFontSys"},
    {0x23cecba0, 500000, "cGZSndSys"},
    {0x2a4915ea, 4000000, "cTSCheatSystem"},
    {0x4bcf1bb0, -3000000, "cTSSkinCatalog"},
    {0x4cf22ab5, -3000000, "cTSCASSystem"},
    {0x5a356e15, -3000000, "cGZUIScriptService"},
    {0x5b1e896f, 5000001, "cEventSystemService"},
    {0x85522803, 1500000, "cGraphicSystemDX"},
    {0x89027355, 1499999, "cDraw2DSystemService"},
    {0x8af76dc8, -999999, "cTSCommonSystem"},
    {0x8bfc2f67, 0, "cTSWebService"},
    {0x8c8cc5ed, -3000000, "cTSPatternCatalog"},
    {0x9a353ce8, -1000000, "cTSSGSystem"},
    {0xa3460deb, 1499998, "cGZCanvas"},
    {0xa417445e, 1250000, "cGZWinMgrW32"},
    {0xac59cfaf, -1000000, "cTSCustomContentSupport"},
    {0xbafeed76, 199999, "cSceneDBAnimSystem"},
    {0xc2c2eb0f, 0, "cGZWinCtrlMgr"},
    {0xc416025c, 1499998, "cGZGraphicSystem"},
    {0xdae3783f, -1000000, "cTSSimSystem"},
    {0xe5074b6b, 200000, "cSceneGraphSystem"},
    {0xe99b3207, 0, "cGZSndEaRenderer"},
    {0xeb2ea3cb, 1500000, "cGZDrawSystem"},
    {0xeb7d6513, -3000000, "cTSCASBodyPartSystem"},
    {0xfb6372ee, 1500002, "cCanvasW32"},
    {0xfbc9cd04, 499998, "cHitDebugInfo"},
};
static_assert(std::is_sorted(std::begin(kStartedServices), std::end(kStartedServices),
                             [](const ExpectedService &a, const ExpectedService &b) { return a.id < b.id; }));

// The directors that start without the image, in the game's order. TSUI and TSAppFW itself don't yet;
// the ones TSUI starts are here by themselves. Draw2D starts Font and Draw, TSSG starts SceneGraph and SceneDBAnim.
// ResMan is not started by StartEngineDirectors: TSPersist registers cTSPersistSystem as service 0x056b906e (prio 1750001).
void StartDirectors(cIGZCOM *com)
{
    using namespace comdir;
    Stage stage("director start");
    constexpr DirectorIndex kStarted[] = {
        kDir_RZMessage, kDir_Event,    kDir_CompGeom, kDir_Graphics,  kDir_Draw2D, kDir_TSSG,
        kDir_Win,       kDir_Script,   kDir_UIScript, kDir_XmlUtils,  kDir_TSPersist, kDir_TSCommon, kDir_TSSim,
        kDir_PathPlan,  kDir_Expat,    kDir_TSWeb,    kDir_TSCAS,     kDir_Lua5,   kDir_MadCow,   kDir_Sound,
        kDir_HitMan,    kDir_SndEa,    kDir_Freshness, kDir_HitMp3};
    const auto before = RegisteredServices();
    for (DirectorIndex index : kStarted) stage.Check(GetDirector(index)->OnStart(com), kDirectorSpecs[index].name);
    appcom::AddAudioDirector(); // with -nosound the audio director itself is not started

    auto registered = RegisteredServices();
    std::erase_if(registered, [&](const auto &service) { return before.contains(service.first); });
    for (const ExpectedService &expected : kStartedServices) {
        const auto found = registered.find(expected.id);
        CheckService(stage, expected, found != registered.end() ? found->second : nullptr);
        registered.erase(expected.id);
    }
    for (const auto &[id, service] : registered) {
        char what[64];
        std::snprintf(what, sizeof what, "unexpected service 0x%08x, priority %d", id, service->GetServicePriority());
        stage.Check(false, what);
    }
    stage.Detail("%u directors started; the %u services they register are there, and no other",
                 unsigned(std::size(kStarted)), unsigned(std::size(kStartedServices)));
}

BOOL CALLBACK CountWindow(HWND, LPARAM count)
{
    ++*reinterpret_cast<unsigned *>(count);
    return TRUE;
}

void CheckHeadless()
{
    Stage stage("headless");
    unsigned windows = 0;
    EnumThreadWindows(GetCurrentThreadId(), &CountWindow, reinterpret_cast<LPARAM>(&windows));
    stage.Check(windows == 0, "no window was made");
    stage.Detail("%u windows", windows);
}

// The end of GZFrameWork_Shutdown. The steps before it, which shut services down, are for services that were initialised.
void Shutdown()
{
    Stage stage("shutdown");
    TheFramework().ClearServiceContainers();
    TheFramework().ClearHooks();
    TheFramework().ShutdownCOMObject();
    stage.Check(TheFramework().mServices.empty(), "no service left");
    ReleaseFrameworkGlobals();
    stage.Check(RZFramework() == nullptr, "no global framework");
    stage.Detail("services and hooks released, COM stopped");
}

int Check()
{
    InitialiseStatics();
    CheckAllocator();
    BuildFramework(cRZCmdLine("boot_check -nosound"));
    cIGZCOM *const com = StartCOM();
    BuildDirectors();
    AskForUnbuiltClasses();
    CreateApplicationServices(com);
    StartDirectors(com);
    CheckHeadless();
    Shutdown();
    std::printf("boot_check: %s\n", Stage::AllPassed() ? "all stages passed" : "FAILED");
    return Stage::AllPassed() ? 0 : 1; // then the exit handlers destroy the directors and the framework, as the game's do
}

int RunWinMain()
{
    standalone::InitialiseStatics();
    // The handlers go to our own CRT: the default is the image's, which only a hosted game has.
    winmaininfra::Seams().installHandlers = [] { winmaininfra::InstallHandlers(winmaininfra::kOwnCrt); };
    return winmaininfra::WinMainBody(GetModuleHandleA(nullptr), nullptr, GetCommandLineA(), SW_SHOWDEFAULT);
}

} // namespace

int main(int argc, char **argv)
{
    std::setvbuf(stdout, nullptr, _IONBF, 0); // the trap ends the process without a flush
    const char *const mode = argc > 1 ? argv[1] : "--check";
    if (argc <= 2 && !std::strcmp(mode, "--check")) return Check();
    if (argc <= 2 && !std::strcmp(mode, "--run-winmain")) return RunWinMain();
    std::fprintf(stderr, "usage: boot_check [--check | --run-winmain]\n");
    return 2;
}
