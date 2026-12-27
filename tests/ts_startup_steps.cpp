// The start-up's state machine, cTSStartupController::StepStateMachine 0xc3fd0a (tests of the class itself:
// ts_startup_controller.cpp; of state 8's copy of the shipped data: ts_startup_shipped_data.cpp), and the application service's
// getter 0xc3cd8b. Every state is run by itself, over fakes of the systems it creates or tells, with each answer that steers
// it: the calls and their arguments in order, the state each message is sent in, the result, the state left behind and the
// blocks and references kept are compared.
//
// Stood in on both sides, each logging its arguments: StartDevice (0xb6f5e0), the content steps (0xc3faaf, 0xc3fa67, 0xc3f885,
// 0xc3e374, 0xc3ea24, 0xc3f189), RegisterGameCheats (0xcaf5f0) and RunStartupCheats (0xcaef10). The getters of the cached
// services are the real ones, over fakes in their cells.
//
// Narrowings (also in 0xc3fd0a's status row):
//   - State 7 without a content log writer (0xc3fe83 on) is run on our side only: the original calls through the null pointer
//     when the log couldn't be opened, ours skips the entries (DEVIATION(ub-fix)).
//   - The framework's CommandLine (slot 21), a getter, is not logged: the original asks it once for all of state 8, even when no
//     shipped data is to be copied (0xc40088), ours for each switch it looks up.
//   - The upper bytes of MessagePost's `urgent` (0xc41ef5, 0xc41f45) and of SetOwner's two uint16 (0xc41e5e) are not compared: the
//     callees read the low byte and the low halves.
#include "code_patch.h"
#include "difftest.h"
#include "ts_services_fixture.h"

#include "app/WinMain.h"
#include "gz/GraphicsError.h"
#include "rz/ServiceGetters.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "rz/cRZVariant.h"
#include "ts/TSCheatCommon.h"
#include "ts/cTSStartupController.h"
#include "ts/cTSStartupControllerInternal.h"

#include <cstring>
#include <new>
#include <string>

namespace {

using Ctrl = cTSStartupController;
using svcfx::Blob;
using svcfx::Ev;
using svcfx::F;
using svcfx::Obj;
using svcfx::P;

enum : unsigned {
    kFramework,
    kGlobals,
    kMessageServer,
    kPersist,
    kManager,       // the persist system's resource manager
    kService,       // what a service cell or the framework's service query gives: one of them is used per state
    kMade,          // what GetClassObject and the other queries make
    kMadeSecond,    // the second object of a state that makes two
    kModuleObject,  // the object module's cIEdithObjectModuleAggregate face
    kEdithModule,
    kConfigChange,
    kConfigManager,
    kCommandLine,
    kApplication,
    kParser,
    kCatalog,
    kTipsObject,
    kLogWriter,
    kSegment,
    kRecord,
    kStream,
};

constexpr uint32_t kStateMachine = 0xc3fd0a;
constexpr uint32_t kFrameworkCell = 0x10c9378, kCheatCell = 0x10faf68, kEffectsCell = 0x10faf84, kSceneCell = 0x10cc458,
                   kTipsCell = 0x10faf8c;
constexpr uint32_t kAttraction = 0x6fa08aab, kInventory = 0x0aba73af, kObjectModuleClass = 0x3a5896f3;

// What the fakes answer.
struct Answers {
    bool deviceStarts, windowed, staging, tipsObject, tips, managerResource, inventoryClass, segment, record, stream;
    uint32_t dataVersion; // of the application
} gAnswers;
bool gServicesUp;
Ctrl *gController;

void EvText(const char *text)
{
    const size_t length = std::strlen(text);
    Ev(uint32_t(length));
    for (size_t i = 0; i < length; ++i) Ev(uint8_t(text[i]));
}

uint32_t Give(uint32_t where, void *object)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(where)), &object, sizeof object);
    return 1;
}
uint32_t GiveCounted(uint32_t where, unsigned fake)
{
    ++F(fake).refs;
    return Give(where, &F(fake));
}

// The object module: its aggregate face, a virtual base, is the fake kModuleObject.
struct FakeObjectModule {
    void **table;
    const int32_t *bases;

    static void __fastcall Register(FakeObjectModule *, void *) { Ev(0x52454749); }
} gObjectModule;
void *gObjectModuleTable[10];
int32_t gObjectModuleBases[2];

uint32_t GetClassObject(Obj *, uint32_t *a)
{
    if (a[0] == kObjectModuleClass) {
        ++F(kModuleObject).refs;
        return Give(a[2], &gObjectModule);
    }
    if (a[0] == kInventory && !gAnswers.inventoryClass) return 0;
    return GiveCounted(a[2], a[0] == kAttraction || a[0] == kInventory ? kMadeSecond : kMade);
}
uint32_t GetSystemService(Obj *, uint32_t *a) { return gServicesUp ? GiveCounted(a[2], kService) : 0; }

uint32_t Send(Obj *, uint32_t *a)
{
    svcfx::LogMessage(a[0]);
    Ev(uint32_t(gController->mState));
    Ev(gController->mRequestAnswered);
    return 1;
}
uint32_t Post(Obj *self, uint32_t *a)
{
    Send(self, a);
    Ev(a[1] & 0xff);
    return 1;
}

void *__fastcall CommandLine(void *, void *) { return &F(kCommandLine); }
uint32_t IsSwitchPresent(Obj *, uint32_t *a)
{
    const char *const name = reinterpret_cast<cRZString *>(uintptr_t(a[0]))->ToChar();
    EvText(name);
    return gAnswers.windowed && std::strcmp(name, "w") == 0;
}
uint32_t LogText(Obj *, uint32_t *a)
{
    EvText(reinterpret_cast<const char *>(uintptr_t(a[0])));
    return 1;
}
uint32_t LogTwoTexts(Obj *self, uint32_t *a)
{
    LogText(self, a);
    return LogText(self, a + 1);
}
uint32_t GiveMade(Obj *, uint32_t *a) { return GiveCounted(a[1], kMade); }

void LogKey(uint32_t key)
{
    for (int i = 0; i < 4; ++i) Ev(reinterpret_cast<const uint32_t *>(uintptr_t(key))[i]);
}
uint32_t GroupForPath(Obj *, uint32_t *a)
{
    EvText(reinterpret_cast<cRZString *>(uintptr_t(a[0]))->ToChar());
    return 0x7f123456;
}
uint32_t GetResource(Obj *, uint32_t *a)
{
    LogKey(a[0]);
    return gAnswers.managerResource ? GiveCounted(a[2], kMade) : 0;
}
uint32_t FindSegment(Obj *, uint32_t *a)
{
    LogKey(a[0]);
    return gAnswers.segment ? GiveCounted(a[2], kSegment) : 0;
}
uint32_t OpenRecord(Obj *, uint32_t *a)
{
    LogKey(a[0]);
    return gAnswers.record ? GiveCounted(a[1], kRecord) : 0;
}
uint32_t RecordQuery(Obj *, uint32_t *a) { return gAnswers.stream ? GiveCounted(a[1], kStream) : 0; }
uint32_t ReadVersion(Obj *, uint32_t *a)
{
    auto *const out = reinterpret_cast<uint32_t *>(uintptr_t(a[0]));
    Ev(*out);
    *out = 0x2a;
    return 1;
}
uint32_t TakeMetadata(Obj *, uint32_t *a) // the stream owns it
{
    auto *const version = reinterpret_cast<cRZVariant *>(uintptr_t(a[0]));
    Ev(version->mType);
    Ev(version->mUint32);
    Ev(version->mRefCount);
    ::operator delete(version);
    return 1;
}
uint32_t OpenManager(Obj *, uint32_t *a)
{
    LogKey(a[0]);
    EvText(reinterpret_cast<const char *>(uintptr_t(a[1])));
    return 0;
}
uint32_t SetOwner(Obj *, uint32_t *a)
{
    Ev(a[0] & 0xffff);
    Ev(a[1] & 0xffff);
    return 0;
}

bool __fastcall StandStartDevice(cTSConfigDeviceSettings *self, void *, cTSConfigurationManager *manager)
{
    Ev(0x44455643);
    Ev(self == &gController->mConfigDevice);
    Ev(svcfx::Norm(P(manager)));
    return gAnswers.deviceStarts;
}
bool __cdecl StandStagingDirectory()
{
    Ev(0x53544147);
    return gAnswers.staging;
}
template <uint32_t Rva> void __fastcall StandContentStep(Ctrl *self, void *)
{
    Ev(Rva);
    Ev(self == gController);
}
// The log is a real file, which the state is to close.
void __fastcall StandOpenLog(Ctrl *self, void *)
{
    constexpr uint32_t kWriteAccess = 2, kCreateAlways = 3, kShareRead = 1;

    StandContentStep<0xc3f885>(self, nullptr);
    std::string path;
    for (const wchar_t c : difftest::SandboxPath(L"uContent.xml")) path += static_cast<char>(c);
    self->mLogFile.SetPath(cRZString(path.c_str()));
    Ev(self->mLogFile.Open(kWriteAccess, kCreateAlways, kShareRead));
}
void __cdecl StandGameCheats(nGZCommandParser::cIBaseParser *parser)
{
    Ev(0x43484541);
    Ev(svcfx::Norm(P(parser)));
}
void __cdecl StandStartupCheats() { Ev(0x43484646); }

void *__cdecl GameNew(size_t size) { return ::operator new(size); }
void __cdecl GameDelete(void *block, size_t) { ::operator delete(block); }

// The name of the game, a string of the image that is not constructed here.
struct Caption {
    alignas(cRZString) unsigned char saved[sizeof(cRZString)];
    Caption()
    {
        std::memcpy(saved, &winmain::AppCaptionString(), sizeof saved);
        ::new (&winmain::AppCaptionString()) cRZString("The game's name, longer than a string's buffer");
    }
    ~Caption()
    {
        winmain::AppCaptionString().~cRZString();
        std::memcpy(&winmain::AppCaptionString(), saved, sizeof saved);
    }
};

struct World {
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    Caption caption;
    shape::CodePatch gameNew{0x824632, reinterpret_cast<const void *>(&GameNew)};
    shape::CodePatch gameDelete{0x824624, reinterpret_cast<const void *>(&GameDelete)};
    shape::StandIn device{0xb6f5e0, &cTSConfigDeviceSettings::StartDevice, &StandStartDevice};
    shape::StandIn staging{0xc3faaf, &Ctrl::AddStagingDirectoryOption, &StandStagingDirectory};
    shape::StandIn readLog{0xc3fa67, &Ctrl::ReadContentLog, &StandContentStep<0xc3fa67>};
    shape::StandIn openLog{0xc3f885, &Ctrl::OpenContentLog, &StandOpenLog};
    shape::StandIn objects{0xc3e374, &Ctrl::InstallStagedObjects, &StandContentStep<0xc3e374>};
    shape::StandIn skins{0xc3ea24, &Ctrl::InstallStagedSkins, &StandContentStep<0xc3ea24>};
    shape::StandIn patterns{0xc3f189, &Ctrl::InstallStagedPatterns, &StandContentStep<0xc3f189>};
    shape::StandIn gameCheats{0xcaf5f0, &RegisterGameCheats, &StandGameCheats};
    shape::StandIn cheatFiles{0xcaef10, &RunStartupCheats, &StandStartupCheats};

    World()
    {
        svcfx::gFrameworkIndex = kFramework;
        globals.Set(kFrameworkCell, &F(kFramework));
        globals.Set(svcfx::kPersistCell, &F(kPersist));
        globals.Set(svcfx::kMessageServerCell, &F(kMessageServer));
        globals.Set(kCheatCell, &F(kService));
        globals.Set(kEffectsCell, &F(kService));
        globals.Set(kSceneCell, &F(kService));
        globals.Set(kTipsCell, nullptr);
        // The request's first value is a number: 0.
        svcfx::DeclareMessage(0x6ca3d06e, "d---");
        gObjectModuleTable[0] = reinterpret_cast<void *>(&FakeObjectModule::Register);
        gObjectModule = {gObjectModuleTable, gObjectModuleBases};
        gObjectModuleBases[1] = int32_t(P(&F(kModuleObject)) - (P(&gObjectModule) + 4));
    }
};

void ConfigureFakes(int32_t state)
{
    svcfx::ResetAll();
    svcfx::AddRange(&gObjectModule, sizeof gObjectModule, 0x0b000000);

    F(kFramework).Set(3, "ddp", 0, &GetClassObject);
    F(kFramework).Set(5, "ddp", 0, &GetSystemService);
    F(kFramework).table[21] = reinterpret_cast<void *>(&CommandLine); // not logged
    F(kFramework).Set(37, "", &F(kApplication));
    F(kCommandLine).Set(9, "p", 0, &IsSwitchPresent);
    F(kApplication).Set(0, "dp", 0, &GiveMade);
    F(kMessageServer).Set(3, "x", 0, &Send);  // logged by its contents
    F(kMessageServer).Set(4, "xx", 0, &Post); // the same, and the second one's low byte

    F(kGlobals).Set(16, "", &F(kCatalog));
    F(kGlobals).Set(22, "", &F(kConfigChange));
    for (unsigned slot = 34; slot <= 55; ++slot) F(kGlobals).Set(slot, "p");
    F(kConfigChange).Set(17, "", &F(kConfigManager));
    F(kConfigChange).Set(18, "");
    F(kCatalog).Set(3, "");
    F(kCatalog).Set(5, "");

    Obj &persist = F(kPersist);
    persist.Set(3, "", &F(kManager));
    persist.Set(5, "pdpdd", 0, &GetResource);
    persist.Set(11, "p", 0, &GroupForPath);
    persist.Set(34, "pdp", 0, &FindSegment);
    persist.Set(41, "");
    persist.Set(43, "d", 1);
    persist.Set(67, "");
    persist.Set(68, "");
    F(kManager).Set(39, "ppd", 0, &OpenRecord);
    F(kRecord).Set(0, "dp", 0, &RecordQuery);
    F(kRecord).Set(6, "", 1);
    F(kStream).Set(9, "p", 0, &ReadVersion);
    F(kStream).Set(19, "x", 0, &TakeMetadata); // logged by its contents

    F(kLogWriter).Set(4, "x", 0, &LogText);    // names and texts of either side: logged as texts
    F(kLogWriter).Set(5, "x", 0, &LogText);
    F(kLogWriter).Set(8, "xx", 0, &LogTwoTexts);
    F(kEdithModule).Set(11, "dp", 1);
    F(kTipsObject).Set(66, "", 0x7f0aef56);
    F(kMadeSecond).Set(3, "", 1);
    F(kMadeSecond).Set(4, "p", 1);
    F(kMadeSecond).Set(6, "xx", 0, &SetOwner); // the low halves
    F(kMadeSecond).Set(45, "d");

    // The services and the objects a state makes, by the state that uses them.
    Obj &service = F(kService), &made = F(kMade);
    switch (state) {
    case Ctrl::kStateOpenWindow:
        service.Set(15, "dd");
        service.Set(17, "x", 0, &LogText);
        break;
    case Ctrl::kStateAwaitAnswer: service.Set(3, "", &F(kParser)); break;
    case Ctrl::kStateInstallUserData: service.Set(4, "", gAnswers.dataVersion); break;
    case Ctrl::kStateOpenContent: made.Set(9, "x", 0, &LogText); break;
    case Ctrl::kStateLoadObjectDefinitions:
        made.Set(4, "");
        made.Set(14, "d", gAnswers.tipsObject ? &F(kTipsObject) : nullptr);
        service.Set(11, "d");
        break;
    case Ctrl::kStateLoadEffects: service.Set(9, ""); break;
    case Ctrl::kStateCreateObjectModule:
    case Ctrl::kStateLoadLotCatalog:
    case Ctrl::kStateCreateWantSimulator:
    case Ctrl::kStateCreateMemorySimulator: made.Set(3, "", 1); break;
    case Ctrl::kStateCreateScoreManagers: made.Set(4, ""); break;
    case Ctrl::kStateCreateSimulator:
    case Ctrl::kStateCreateLot: made.Set(6, "", 1); break;
    case Ctrl::kStateCreateCameraEffects: made.Set(15, "", 1); break;
    case Ctrl::kStateCreateSceneObjects: service.Set(15, "p"); break;
    case Ctrl::kStatePreloadAnimations: service.Set(21, ""); break;
    case Ctrl::kStateLoadNeighborhoods:
        made.Set(3, "");
        made.Set(16, "px", 0, &OpenManager); // a name of either side: logged as a text
        break;
    default: break;
    }
}

struct Case {
    int32_t state;
    uint32_t flags = 0;
    Answers answers = {};
    bool answered = false;    // the request
    int installedVersions = 0;
    bool logWriter = true;
};

// Runs one step; the log of what it did.
Blob Run(difftest::Context &ctx, svcfx::Globals &globals, int side, const Case &test)
{
    gAnswers = test.answers;
    ConfigureFakes(test.state);
    globals.Set(kTipsCell, test.answers.tips ? &F(kService) : nullptr);
    gServicesUp = false; // nothing for the constructor to connect to
    alignas(Ctrl) unsigned char storage[sizeof(Ctrl)] = {};
    Ctrl *const c = gController = ::new (storage) Ctrl;
    svcfx::AddRange(c, sizeof(Ctrl), 0x0a000000);
    c->mGlobals = reinterpret_cast<cITSGlobals *>(&F(kGlobals));
    c->mState = test.state;
    c->mRequestAnswered = test.answered;
    if (test.state == Ctrl::kStateCreateSceneObjects) c->mEdithObjectModule = reinterpret_cast<cIGZUnknown *>(&F(kEdithModule));
    if (test.logWriter) c->mLogWriter = reinterpret_cast<cIGZXmlWriter *>(&F(kLogWriter));
    static const char *const kNames[] = {"b.package", "a package with a name on the heap.package", "c.package"};
    for (int i = 0; i < test.installedVersions; ++i) c->mInstalledVersions[cRZString(kNames[i])] = i == 0 ? "1.5" : "";
    gServicesUp = test.state != Ctrl::kStateLoadObjectDefinitions;
    svcfx::gEv.clear();

    Blob log;
    difftest::AllocationCounter heap;
    try {
        const bool more = side == 0 ? ctx.Original<bool(__thiscall *)(void *, uint32_t)>(kStateMachine)(c, test.flags)
                                    : c->StepStateMachine(test.flags);
        heap.Stop();
        log.push_back(more);
    } catch (const nGZGraphic4::cError &error) {
        heap.Stop();
        log.push_back(0xe0000000u + uint32_t(error.mCode));
    }
    log.push_back(uint32_t(heap.Blocks()));
    log.push_back(uint32_t(c->mState));
    log.push_back(c->mRequestAnswered);
    log.push_back(svcfx::Norm(P(c->mEdithObjectModule.Get())));
    log.push_back(uint32_t(c->mInstalledVersions.size()));
    log.push_back(c->mLogFile.IsOpen());
    log.insert(log.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    svcfx::CaptureFakes(log);
    gServicesUp = false;
    c->~Ctrl();
    return log;
}

void Compare(difftest::Context &ctx, World &world, const Case &test, uint32_t variant)
{
    const Blob original = Run(ctx, world.globals, 0, test), ours = Run(ctx, world.globals, 1, test);
    char what[64];
    std::snprintf(what, sizeof what, "state %#x, flags %#x", unsigned(test.state), test.flags);
    svcfx::Same(ctx, original, ours, what, variant);
}

} // namespace

// Every state in its plain run, and the numbers that are no state.
DIFF_TEST(StartupSteps_EveryState, 0xc3fd0a)
{
    World world;
    for (int32_t state = 0; state <= 0x22; ++state) {
        for (const uint32_t flags : {0u, 0x8000u, 0xffff7fffu, 0xffffffffu}) {
            Case test = {state, flags};
            test.answers.deviceStarts = true;
            test.answers.dataVersion = 1; // no shipped data to copy
            Compare(ctx, world, test, 0);
        }
    }
    for (const int32_t state : {-1, 0x100, INT32_MIN}) Compare(ctx, world, {state}, 0);
}

DIFF_TEST(StartupSteps_Window, 0xc3fd0a)
{
    World world;
    for (uint32_t variant = 0; variant < 4; ++variant) {
        Case test = {Ctrl::kStateOpenWindow};
        test.answers.deviceStarts = (variant & 1) != 0;
        test.answers.windowed = (variant & 2) != 0;
        Compare(ctx, world, test, variant);
    }
}

DIFF_TEST(StartupSteps_StagedContent, 0xc3fd0a)
{
    World world;
    for (uint32_t variant = 0; variant < 8; ++variant) {
        Case test = {Ctrl::kStateInstallStagedContent};
        test.answers.staging = (variant & 1) != 0;
        test.installedVersions = int(variant / 2);
        Compare(ctx, world, test, variant);
    }
    // Without a log only the entries are missing.
    Case test = {Ctrl::kStateInstallStagedContent};
    test.answers.staging = true;
    test.installedVersions = 2;
    test.logWriter = false;
    const Blob ours = Run(ctx, world.globals, 1, test);
    ++ctx.cases;
    if (ours[0] != 1 || ours[2] != uint32_t(Ctrl::kStateSendRequest) || ours[6] != 0) {
        ctx.Fail("no content log: %u, state %u, file open %u", ours[0], ours[2], ours[6]);
    }
}

DIFF_TEST(StartupSteps_Request, 0xc3fd0a)
{
    World world;
    for (const int32_t state : {Ctrl::kStateSendRequest, Ctrl::kStateAwaitAnswer}) {
        for (const bool answered : {false, true}) {
            Case test = {state};
            test.answered = answered;
            Compare(ctx, world, test, answered);
        }
    }
}

DIFF_TEST(StartupSteps_GameTips, 0xc3fd0a)
{
    World world;
    for (uint32_t variant = 0; variant < 4; ++variant) {
        Case test = {Ctrl::kStateLoadObjectDefinitions};
        test.answers.tipsObject = (variant & 1) != 0;
        test.answers.tips = (variant & 2) != 0;
        Compare(ctx, world, test, variant);
    }
}

DIFF_TEST(StartupSteps_Neighborhoods, 0xc3fd0a)
{
    World world;
    for (uint32_t variant = 0; variant < 32; ++variant) {
        Case test = {Ctrl::kStateLoadNeighborhoods};
        test.answers.managerResource = (variant & 1) != 0;
        test.answers.inventoryClass = (variant & 2) != 0;
        test.answers.segment = (variant & 4) != 0;
        test.answers.record = (variant & 8) != 0;
        test.answers.stream = (variant & 16) != 0;
        Compare(ctx, world, test, variant);
    }
}

DIFF_TEST(StartupSteps_ApplicationService, 0xc3cd8b)
{
    svcfx::Globals globals;
    svcfx::gFrameworkIndex = kFramework;
    for (const bool framework : {false, true}) {
        for (const bool up : {false, true}) {
            Blob sides[2];
            for (int side = 0; side < 2; ++side) {
                svcfx::ResetAll();
                F(kFramework).Set(5, "ddp", 0, &GetSystemService);
                globals.Set(kFrameworkCell, framework ? &F(kFramework) : nullptr);
                gServicesUp = up;
                void *held = &F(kGlobals);
                void **const answer =
                    side == 0 ? ctx.Original<void **(__thiscall *)(void **)>(0xc3cd8b)(&held)
                              : QueryServiceInto<startup::kApplicationService, startup::kApplicationIid>(&held);
                Blob &b = sides[side];
                b = {uint32_t(answer == &held), svcfx::Norm(P(held))};
                b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
                svcfx::CaptureFakes(b);
            }
            svcfx::Same(ctx, sides[0], sides[1], "the application service", framework * 2u + up);
        }
    }
}
