// The simulation's cheats (src/ts/SimCheats.h): the slots of the seventeen commands, their two number helpers (0x419ad0,
// 0x419b40), the trace log's switches (0x526b30, 0x526b90) and the deleting destructors.
//
// Method: a command is made with the game's vtable for the original's side and is ours for the other. It gets its words from
// a real argument list (nGZCommandParser::cArguments, ours on both sides), parsed from the line a player would type.
// Everything it reaches is a recording fake (drawfx, and SimObject for slots past drawfx's): the parser, the globals, the
// simulator, the toolbar, the sim system, the families, the lot's Sims with their objects, the neighbourhood and the message
// server. Real on both sides: the messages (read when the server gets them, and held so that the sender's reference shows),
// the strings, the settings' value, and the file DumpLotState writes (read back and compared byte for byte). Stood in for on
// both sides, each with a test of its own: the application's options (0x1d0c00), the version resource (0x1c9b6d), the
// string tables (0x1d0df0) and the two dumps of cTSObject (0x527a30, 0x527bf0).
//
// Compared: every call with its arguments, all references at the end, the trace log, the file and what is thrown. Ours must
// also free all it takes.
//
// Not compared: the high half of the global's value that 0x417702 gives the simulator (the parameter is an int16), and
// that 0x41861c looks for the toolbar before anything needs it (ours only where 0x418733 does; it shows only when there
// is none).
//
// Narrowings: 0x417180, 0x417190, 0x4171a0, 0x4171b0, 0x4171c0, 0x4171d0, 0x4171e0, 0x4171f0, 0x417200, 0x417210,
// 0x417220, 0x417230, 0x417240, 0x417250, 0x417260 and 0x417270 (the descriptions; each only loads its text, as
// 0x417230 with its ret at 0x417235): that there is one, that the help is it and whether it starts with the '*' that
// keeps a command out of the console's list, not its words. Ours are other sentences (DEVIATION(prose)). 0x417170 is
// syntax alone and is compared.
#define NOMINMAX
#include "code_patch.h"
#include "command_parser.h" // RunGuarded
#include "difftest.h"
#include "fake_iface.h"
#include "free_recorder.h"
#include "fuzz_helpers.h"
#include "ts_services_fixture.h" // AllocatorScope
#include "vt_pairs.h"

#include "app/AppInit.h"
#include "app/ReportFinish.h"
#include "gz/cArguments.h"
#include "gz/cGZAny.h"
#include "gz/cIGZOStream.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "simantics/SimTraceLog.h"
#include "ts/SimCheats.h"
#include "ts/cTSObject.h"
#include "ts/cTSString.h"

#include <cstring>
#include <fstream>
#include <iterator>
#include <limits>
#include <random>
#include <string>
#include <vector>

#define CHEATS(X)                                                                                                      \
    X(cMoneyCheat, 0xdc30fc)                                                                                           \
    X(cFixedMoneyCheat, 0xdc31ac)                                                                                      \
    X(cFamilyFundsCheat, 0xdc3200)                                                                                     \
    X(cSetHourCheat, 0xdc32d8)                                                                                         \
    X(cModifyNeighborhoodTerrainCheat, 0xdc3334)                                                                       \
    X(cAllMenusCheat, 0xdc3420)                                                                                        \
    X(cDebugSocialCheat, 0xdc34b4)                                                                                     \
    X(cDumpHappyCheat, 0xdc3550)                                                                                       \
    X(cDumpLotStateCheat, 0xdc3648)                                                                                    \
    X(cSimCheckTreeLoggingFullCheat, 0xdc35fc)                                                                         \
    X(cMaxMotivesCheat, 0xdc3750)                                                                                      \
    X(cMotiveDecayCheat, 0xdc37c8)                                                                                     \
    X(cLockAspirationCheat, 0xdc3858)                                                                                  \
    X(cPlumbBobToggle, 0xdc3a60)                                                                                       \
    X(cForceTwins, 0xdc39d8)                                                                                           \
    X(cAddNeighborToFamily, 0xdc395c)                                                                                  \
    X(cDumpObjectInstancesCheat, 0xdc38ec)

#define DECLARE(Class, Rva) extern "C" const OwnedVTable ts2_##Class##_vftable;
CHEATS(DECLARE)
#undef DECLARE
#pragma comment(linker, "/alternatename:_ts2_cMoneyCheat_vftable=??_7cMoneyCheat@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cFixedMoneyCheat_vftable=??_7cFixedMoneyCheat@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cFamilyFundsCheat_vftable=??_7cFamilyFundsCheat@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cSetHourCheat_vftable=??_7cSetHourCheat@@6B@")
#pragma comment(linker,                                                                                                \
                "/alternatename:_ts2_cModifyNeighborhoodTerrainCheat_vftable=??_7cModifyNeighborhoodTerrainCheat@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cAllMenusCheat_vftable=??_7cAllMenusCheat@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cDebugSocialCheat_vftable=??_7cDebugSocialCheat@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cDumpHappyCheat_vftable=??_7cDumpHappyCheat@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cDumpLotStateCheat_vftable=??_7cDumpLotStateCheat@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cSimCheckTreeLoggingFullCheat_vftable=??_7cSimCheckTreeLoggingFullCheat@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cMaxMotivesCheat_vftable=??_7cMaxMotivesCheat@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cMotiveDecayCheat_vftable=??_7cMotiveDecayCheat@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cLockAspirationCheat_vftable=??_7cLockAspirationCheat@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cPlumbBobToggle_vftable=??_7cPlumbBobToggle@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cForceTwins_vftable=??_7cForceTwins@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cAddNeighborToFamily_vftable=??_7cAddNeighborToFamily@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cDumpObjectInstancesCheat_vftable=??_7cDumpObjectInstancesCheat@@6B@")

namespace {

using drawfx::Fake;
using drawfx::Note;
using drawfx::P;
using drawfx::Ptr;
using drawfx::Ret;

const vtpair::Entry kVtPairs[] = {
#define PAIR(Class, Rva) {#Class, Rva, []() -> const void * { return &ts2_##Class##_vftable; }},
    CHEATS(PAIR)
#undef PAIR
};
REGISTER_VT_PAIRS(kVtPairs);

template <class Cheat> struct GameTable;
#define TABLE(Class, Rva)                                                                                              \
    template <> struct GameTable<Class> {                                                                              \
        static constexpr uint32_t kRva = Rva;                                                                          \
    };
CHEATS(TABLE)
#undef TABLE

FAKE_IFACE(kParser, 34, {30, "EvalBool", "s", Ret::Byte}, {33, "EvalUint", "s"});
FAKE_IFACE(kGlobals, 32, {3, "GetSimulator", ""}, {9, "GetFamilyManager", ""}, {10, "GetNeighborManager", ""},
           {24, "GetObjectDefTable", ""}, {26, "GetObjectTable", ""}, {31, "TestingCheatsEnabled", "", Ret::Byte});
FAKE_IFACE(kSimulator, 42, {15, "GetGlobal", "u"}, {16, "SetGlobal", "ub"}, {18, "GetSimulationTicks", ""},
           {29, "GetFamilyFunds", ""}, {30, "SetActiveFamilyFunds", "u"}, {41, "SetDateTime", "uuuuuu"});
FAKE_IFACE(kToolbar, 5, {4, "MarkModified", ""});
FAKE_IFACE(kServer, 5, {3, "MessageSend", "a", Ret::Byte}, {4, "MessagePost", "ab", Ret::Byte});
FAKE_IFACE(kSimSystem, 55, {54, "SetFlag45", "b"});
FAKE_IFACE(kFamilies, 20, {11, "GetFamily", "u"}, {19, "GetFamilyIds", "a"});
FAKE_IFACE(kFamily, 57, {37, "GetName", ""}, {53, "GetFunds", ""}, {54, "SetFunds", "u"}, {56, "SetField70", "u"});
FAKE_IFACE(kNothing, 3);
FAKE_IFACE(kObjectTable, 46, {31, "GetObjectList", ""}, {39, "GetSelectedPerson", ""}, {42, "FindObjectWithGuid", "u"},
           {45, "GetPersonsVector", ""});
FAKE_IFACE(kPerson, 25, {8, "GetSimObject", ""}, {11, "SetPersonData", "uuu"}, {14, "SetMotive", "uf"},
           {24, "DumpScoredInteractions", ""});
FAKE_IFACE(kSelector, 50, {7, "GetName", "a", Ret::Byte}, {49, "CopyCatalogName", "a", Ret::Byte});
FAKE_IFACE(kNeighbors, 14, {13, "IgnoreRequest", "a"});
FAKE_IFACE(kGameState, 7, {6, "GetNeighborhoodInfo", ""});
FAKE_IFACE(kNeighborhood, 9, {8, "GetFilePrefix", ""});
FAKE_IFACE(kFramework, 6, {5, "GetSystemService", "uua", Ret::Byte});
FAKE_IFACE(kSettings, 4, {3, "SetProperty", "aa", Ret::Byte});

constexpr uint32_t kFrameworkCell = 0x10c9378, kGlobalsCell = 0x10cc288, kToolbarCell = 0x10cc28c,
                   kSimSystemCell = 0x10cc290, kGameStateCell = 0x10cc2a8, kServerCell = 0x10f519c, kTraceLog = 0x10149e8;
constexpr uint32_t kSettingsService = 0x0ac1887e;
constexpr unsigned kMaxFamilies = 5, kMaxPersons = 5;

// ---- the world ----

// An object of the lot: slots 239 and 241 are past what drawfx has.
struct SimObject {
    void **vt;
    uint32_t index;
};

struct World {
    Fake parser, globals, simulator, toolbar, server, simSystem, families, definitions, objects, neighbors, gameState,
        neighborhood, framework, settings, behavior;
    Fake family[kMaxFamilies], person[kMaxPersons], selector[kMaxPersons];
    SimObject object[kMaxPersons];
    nGZCommandParser::cArguments *arguments;
    std::string familyName[kMaxFamilies], catalogName[kMaxPersons], objectName[kMaxPersons];
    std::vector<cRZString *> familyStrings;
    cRZString *prefix;
    bool familyThere[kMaxFamilies];
    std::vector<int16_t> familyIds;
    std::vector<Fake *> persons;
    int16_t simulatorGlobals[0x40];
    std::string folder;
    cRZMessage2Standard *held;
};
World gW;

void NoteText(const char *label, const std::string &text)
{
    difftest::NotCounted bookkeeping;
    drawfx::Call call;
    call.note = label;
    call.words.push_back(uint32_t(text.size()));
    call.text = text;
    drawfx::gLog.push_back(std::move(call));
}

template <class T> T *At(uint32_t argument) { return reinterpret_cast<T *>(uintptr_t(argument)); }

[[noreturn]] void __fastcall UnexpectedSlot(SimObject *, void *)
{
    std::fprintf(stderr, "ts_sim_cheats: a slot of the lot's object that no cheat is known to call\n");
    std::abort();
}
uint32_t __fastcall ObjectId(SimObject *self, void *)
{
    Note("GetObjectId", self->index);
    return 0xabcd8000u + self->index; // the result is a word: what is above it is anything
}
Fake *__fastcall ObjectInfo(SimObject *self, void *)
{
    Note("GetObjectInfo", self->index);
    return &gW.selector[self->index];
}
Fake *__fastcall TreeOwner(SimObject *self, void *)
{
    Note("GetTreeOwner", self->index);
    return &gW.behavior;
}
void __fastcall ReportAnimError(SimObject *self, void *, const char *message, uint32_t flag)
{
    Note("ReportAnimError", {self->index, flag & 0xff});
    NoteText("its text", message);
}
uint32_t __fastcall RunTreeByName(SimObject *self, void *, void *owner, uint32_t subject, const char *name, void *args,
                                  uint32_t result, uint32_t flag, uint32_t keepTemps)
{
    Note("RunTreeByName", {self->index, Ptr(owner), subject, Ptr(args), result, flag, keepTemps & 0xff});
    NoteText("its tree", name);
    return 1;
}

void **ObjectTable()
{
    static void *table[242];
    if (!table[0]) {
        for (void *&slot : table) slot = reinterpret_cast<void *>(&UnexpectedSlot);
        table[47] = reinterpret_cast<void *>(&ObjectId);
        table[61] = reinterpret_cast<void *>(&ObjectInfo);
        table[89] = reinterpret_cast<void *>(&TreeOwner);
        table[239] = reinterpret_cast<void *>(&ReportAnimError);
        table[241] = reinterpret_cast<void *>(&RunTreeByName);
    }
    return table;
}

// What the server is given: read now, and held to see the sender let go of it.
uint32_t TakeMessage(Fake &, const uint32_t *a)
{
    auto *const message = At<cRZMessage2Standard>(a[0]);
    Note("message", {message->mType, message->mFlags, message->mData[0], message->mRefCount, uint32_t(message->mString != nullptr)});
    if (message->mString) NoteText("its text", message->mString->ToChar());
    message->AddRef();
    gW.held = message;
    return 1;
}

template <std::string (World::*Names)[kMaxPersons]> uint32_t GiveName(Fake &self, const uint32_t *a)
{
    At<cIGZString>(a[0])->Append((gW.*Names)[self.value[0]].c_str());
    return 1;
}

// ---- what is stood in for on both sides ----

void *__cdecl GameNew(size_t size) { return ::operator new(size); }
void __cdecl GameDelete(void *block, size_t) { ::operator delete(block); }
// The image's runtime is not initialised here. A char above 127 reaches its isdigit as a negative number: no digit.
int __cdecl GameAtoi(const char *text) { return std::atoi(text); }
int __cdecl GameIsdigit(int c) { return c >= '0' && c <= '9'; }

bool __cdecl StandOptionText(uint32_t id, cIGZString *out, uint32_t a, uint32_t b, int32_t mask)
{
    Note("GetAppOptionText", {id, a, b, uint32_t(mask)});
    out->Append(gW.folder.c_str());
    return true;
}
uint8_t __fastcall StandFileVersion(void *, void *, cRZString *out)
{
    Note("GetFileVersion", 0u);
    static_cast<cIGZString *>(out)->Append("1.18.0.187 of the test");
    return 1;
}
cTSString *__fastcall StandLoadString(cTSString *self, void *, uint32_t table, uint32_t entry, uint32_t group, uint32_t flags,
                                      uint32_t type)
{
    Note("cTSString", {table & 0xffff, entry & 0xffff, group, flags & 0xff, type});
    self->ConstructEmpty();
    self->mString.mString = "a global with a rather long name, #" + std::to_string(entry & 0xffff);
    return self;
}
void __cdecl StandDumpLotObjects(cIGZOStream *stream, uint32_t verbose)
{
    Note("DumpLotObjects", verbose & 0xff);
    stream->SetRZCharStr(verbose & 0xff ? "<the objects in full>" : "<the objects>");
}
void __cdecl StandDumpCurrentCheats(cIGZOStream *stream)
{
    Note("DumpCurrentCheats", 0u);
    stream->SetRZCharStr("<the cheats>");
}

struct Stands {
    svcfx::AllocatorScope allocator;
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
    shape::CodePatch gameAtoi{0x830972u, shape::CodeOf(&GameAtoi)};
    shape::CodePatch gameIsdigit{0x8314c0u, shape::CodeOf(&GameIsdigit)};
    shape::StandIn options{0x1d0c00, &appinit::GetAppOptionText, &StandOptionText};
    shape::StandIn version{0x1c9b6d, &appbase::cRZVersion::GetFileVersion, &StandFileVersion};
    shape::StandIn strings{0x1d0df0,
                           static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint8_t, uint32_t)>(
                               &cTSString::Construct),
                           &StandLoadString};
    shape::StandIn lotObjects{0x527a30, &cTSObject::DumpLotObjects, &StandDumpLotObjects};
    shape::StandIn cheats{0x527bf0, &cTSObject::DumpCurrentCheats, &StandDumpCurrentCheats};
};

// ---- the world of a seed ----

using Rng = std::mt19937;
bool Chance(Rng &rng, unsigned percent) { return rng() % 100 < percent; }
template <size_t N> const char *Pick(Rng &rng, const char *const (&texts)[N]) { return texts[rng() % N]; }

// What a cheat is ready to do without, and whether it asks the framework for the settings (0x4185b0 also asks for a missing
// toolbar before it knows whether it needs one; a service that is not there is not looked for without a framework).
struct Needs {
    bool globals = false, objectTable = false, arguments = false, persons = false, asksForSettings = false;
};

const char *const kFamilyNames[] = {"Goth", "GOTH", "Pleasant", "a household with a long name", "Dreamer", ""};
const char *const kSimNames[] = {"Bella Goth", "bella goth", "Mortimer", "Object - a very long name for a Sim", ""};

int32_t DrawFunds(Rng &rng)
{
    static const int32_t kFunds[] = {0, 5, 1000, 20000, 9999999, 9999998, -9999999, -9999998, -5, 9998999, 9949999};
    return Chance(rng, 70) ? kFunds[rng() % std::size(kFunds)] : int32_t(rng() % 20000000) - 10000000;
}

void Build(drawfx::Cells &cells, uint32_t seed, const Needs &needs)
{
    Rng rng(seed * 7919 + 17);
    const auto chance = [&](unsigned percent) { return Chance(rng, percent); };
    static const uint32_t kHours[] = {0, 1, 12, 22, 23, 24, 100, 0x10001, 0xffffffff};

    gW.held = nullptr;
    gW.parser.Reset<kParser>(1);
    gW.parser.Returns(30, rng() % 2);
    gW.parser.Returns(33, kHours[rng() % std::size(kHours)]);

    gW.simulator.Reset<kSimulator>(2);
    gW.simulator.Returns(18, chance(50) ? rng() % 100000 : 0x80000000u + rng() % 9);
    gW.simulator.Returns(29, uint32_t(DrawFunds(rng)));
    for (int16_t &value : gW.simulatorGlobals) value = int16_t(rng());
    gW.simulator.On(15, [](Fake &, const uint32_t *a) { return 0x5a5a0000u | uint16_t(gW.simulatorGlobals[a[0] % 0x40]); });
    gW.simulator.On(16, [](Fake &, const uint32_t *a) {
        Note("the global's value", a[1] & 0xffff);
        return 0u;
    });

    gW.toolbar.Reset<kToolbar>(3);
    gW.server.Reset<kServer>(4);
    gW.server.On(3, &TakeMessage);
    gW.server.On(4, &TakeMessage);
    gW.simSystem.Reset<kSimSystem>(5);

    gW.families.Reset<kFamilies>(6);
    gW.familyIds.clear();
    for (unsigned i = 0, n = rng() % (2 * kMaxFamilies); i < n; ++i) gW.familyIds.push_back(int16_t(rng() % kMaxFamilies) - 1);
    gW.families.On(19, [](Fake &, const uint32_t *a) {
        *At<std::vector<int16_t, GZServiceAllocator<int16_t>>>(a[0]) = {gW.familyIds.begin(), gW.familyIds.end()};
        return 0u;
    });
    gW.families.On(11, [](Fake &, const uint32_t *a) {
        const uint32_t i = a[0] + 1; // the ids start at -1
        return i < kMaxFamilies && gW.familyThere[i] ? P(&gW.family[i]) : 0u;
    });
    for (unsigned i = 0; i < kMaxFamilies; ++i) {
        gW.familyThere[i] = chance(85);
        gW.familyStrings[i]->mString = Pick(rng, kFamilyNames);
        gW.family[i].Reset<kFamily>(20 + i);
        gW.family[i].Returns(37, gW.familyStrings[i]);
        gW.family[i].Returns(53, uint32_t(DrawFunds(rng)));
        gW.family[i].On(54, [](Fake &, const uint32_t *) {
            if (gW.arguments->Count() == 2) Note("the default gift", 0u);
            return 0u;
        });
    }
    gW.definitions.Reset<kNothing>(7);

    gW.behavior.Reset<kNothing>(8);
    gW.persons.clear();
    for (unsigned i = 0; i < kMaxPersons; ++i) {
        gW.object[i] = {ObjectTable(), i};
        gW.catalogName[i] = Pick(rng, kSimNames);
        gW.objectName[i] = Pick(rng, kSimNames);
        gW.selector[i].Reset<kSelector>(40 + i);
        gW.selector[i].value[0] = i;
        gW.selector[i].On(49, &GiveName<&World::catalogName>);
        gW.selector[i].On(7, &GiveName<&World::objectName>);
        gW.person[i].Reset<kPerson>(30 + i);
        gW.person[i].Returns(8, &gW.object[i]);
    }
    for (unsigned i = 0, n = rng() % (kMaxPersons + 1); i < n; ++i)
        gW.persons.push_back(needs.persons && chance(20) ? nullptr : &gW.person[rng() % kMaxPersons]);
    gW.objects.Reset<kObjectTable>(9);
    gW.objects.Returns(39, chance(80) ? &gW.person[rng() % kMaxPersons] : nullptr);
    gW.objects.Returns(42, chance(80) ? &gW.object[rng() % kMaxPersons] : nullptr);
    gW.objects.Returns(45, &gW.persons);

    gW.neighbors.Reset<kNeighbors>(10);
    gW.neighborhood.Reset<kNeighborhood>(11);
    gW.neighborhood.Returns(8, gW.prefix);
    gW.gameState.Reset<kGameState>(12);
    gW.gameState.Returns(6, chance(60) ? &gW.neighborhood : nullptr);

    gW.settings.Reset<kSettings>(13);
    gW.settings.On(3, [](Fake &, const uint32_t *a) {
        // The key is a std::string by layout, on the allocator service.
        NoteText("the setting", *At<const std::string>(a[0]));
        cIGZAny *const value = At<cIGZAny>(a[1]);
        Note("its value", {uint32_t(std::strcmp(value->GetTypeName(), "AnyBoolean") == 0), At<const uint8_t>(a[1])[4]});
        return 1u;
    });
    gW.framework.Reset<kFramework>(14);
    gW.framework.On(5, [](Fake &, const uint32_t *a) {
        if (a[0] != kSettingsService) return 0u;
        ++gW.settings.refs;
        GiveOut(a[2], gW.settings);
        return 1u;
    });

    gW.globals.Reset<kGlobals>(15);
    gW.globals.Returns(3, needs.globals && chance(6) ? nullptr : &gW.simulator);
    gW.globals.Returns(9, chance(94) ? &gW.families : nullptr);
    gW.globals.Returns(10, &gW.neighbors);
    gW.globals.Returns(24, chance(94) ? &gW.definitions : nullptr);
    gW.globals.Returns(26, needs.objectTable && chance(6) ? nullptr : &gW.objects);
    gW.globals.Returns(31, chance(85) ? 1u : 0u);

    cells.Set(kFrameworkCell, needs.asksForSettings ? &gW.framework : nullptr);
    cells.Set(kGlobalsCell, needs.globals && chance(6) ? nullptr : &gW.globals);
    cells.Set(kToolbarCell, chance(85) ? &gW.toolbar : nullptr);
    cells.Set(kSimSystemCell, chance(85) ? &gW.simSystem : nullptr);
    cells.Set(kGameStateCell, &gW.gameState);
    cells.Set(kServerCell, &gW.server);
    cells.Set(kTraceLog, (rng() % 3) | (rng() % 3) << 8 | (rng() % 3) << 16 | 0x5a000000u);
}

// What is typed: a line before it (it leaves its letters in the arguments' buffer) and the command itself.
struct Lines {
    std::string before, command;
};
using Typed = Lines (*)(Rng &);

template <class Cheat> Cheat *Make() { return new Cheat; }
template <> cFixedMoneyCheat *Make<cFixedMoneyCheat>() { return new cFixedMoneyCheat(50000, "motherLode"); }

// Runs the command's slot 4 (`rva`) on both sides. `wanted`: the notes and slots' names that have to occur.
template <class Cheat>
void Execute(difftest::Context &ctx, uint32_t rva, uint32_t cases, Typed typed, const Needs &needs,
             std::initializer_list<const char *> wanted, bool wantsThrow = false)
{
    const Stands stands;
    std::vector<uint64_t> happened(wanted.size());
    uint64_t threw = 0;
    const uint32_t *const table = GameAddress<uint32_t>(GameTable<Cheat>::kRva);
    if (table[4] != P(GameAddress<void>(rva))) return ctx.Fail("%x is not the game's slot 4", rva);

    const auto side = [&](uint32_t seed, bool isOurs, cptest::Outcome &outcome, long long &leaked) {
        drawfx::Cells cells;
        Rng rng(seed * 104729 + 3);
        const Lines lines = typed(rng);
        nGZCommandParser::cArguments arguments;
        if (!lines.before.empty()) arguments.Parse(lines.before.c_str(), 1, 0);
        arguments.Parse(lines.command.c_str(), 1, 0);
        gW.arguments = &arguments;
        nGZCommandParser::cIArguments *const given = needs.arguments && Chance(rng, 5) ? nullptr : &arguments;
        auto log = drawfx::Side(
            [&] { Build(cells, seed, needs); },
            [&] {
                difftest::AllocationCounter counter;
                Cheat *const cheat = Make<Cheat>();
                cheat->SetContext(reinterpret_cast<nGZCommandParser::cIBaseParser *>(&gW.parser), nullptr);
                if (isOurs) {
                    nGZCommandParser::cICommand *const command = cheat;
                    outcome = cptest::RunGuarded([&] { command->Execute(given); });
                } else {
                    const uint32_t own = *reinterpret_cast<uint32_t *>(cheat), game = P(table);
                    std::memcpy(static_cast<void *>(cheat), &game, sizeof game);
                    outcome = cptest::RunGuarded([&] { ctx.Original<void(__thiscall *)(void *, void *)>(rva)(cheat, given); });
                    std::memcpy(static_cast<void *>(cheat), &own, sizeof own);
                }
                delete cheat;
                if (gW.held) {
                    Note("references to the message", gW.held->mRefCount);
                    gW.held->Release();
                }
                leaked = counter.Blocks();
                for (const Fake *f : drawfx::gFakes) Note("refs", {f->id, uint32_t(f->refs)});
                const SimTraceLog &trace = *GameAddress<SimTraceLog>(kTraceLog);
                Note("the trace log", {trace.mEnabled, trace.mActive, trace.mShowNodeText, trace.mUnidentified03});
            });
        gW.arguments = nullptr;
        return log;
    };
    for (const uint32_t seed : fuzz::Seeds(cases)) {
        cptest::Outcome outcomes[2];
        long long leaked[2] = {};
        const auto theirs = side(seed, false, outcomes[0], leaked[0]);
        const auto replaced = side(seed, true, outcomes[1], leaked[1]);
        for (const drawfx::Call &call : theirs.first) {
            const char *const name = call.iface ? call.iface->slots[call.slot].name : call.note;
            for (size_t i = 0; i < wanted.size(); ++i) happened[i] += std::strcmp(name, wanted.begin()[i]) == 0;
        }
        threw += outcomes[0].threw;
        if (!theirs.second.empty()) ctx.Fail("seed %u: original side: %s", seed, theirs.second[0].c_str());
        if (outcomes[0].threw != outcomes[1].threw || outcomes[0].detail != outcomes[1].detail)
            return ctx.Fail("seed %u: thrown: original %s, ours %s", seed, outcomes[0].detail.c_str(), outcomes[1].detail.c_str());
        if (!drawfx::Same(ctx, theirs.first, replaced.first, "Execute", seed, replaced.second)) return;
        if (!outcomes[1].threw && leaked[1] != 0) return ctx.Fail("seed %u: ours leaves %lld blocks", seed, leaked[1]);
    }
    for (size_t i = 0; i < wanted.size(); ++i) fuzz::RequireOccurred(ctx, wanted.begin()[i], happened[i]);
    if (wantsThrow) fuzz::RequireOccurred(ctx, "an error thrown", threw);
}

// The strings the fakes hand out, alive for a test (their memory is the test's, not the cheat's).
struct Strings {
    cRZString prefix{"N001"}, names[kMaxFamilies];
    Strings()
    {
        gW.prefix = &prefix;
        gW.familyStrings.clear();
        for (cRZString &name : names) gW.familyStrings.push_back(&name);
    }
    ~Strings() { gW.familyStrings.clear(), gW.prefix = nullptr; }
};

const char *const kValues[] = {"0", "5", "1000", "+1000", "-1000", "9999999", "10000000", "99999999", "123456789012", "+5",
                               "-5", "+9999999", "-9999999", "+10000000", "-10000000", "+123456789012", "+", "\"-\"", "\"\"",
                               "12a", "a12", "+1-2", "-1+2", "--5", "5+", "0000005", "00000005", "+0", "-0", "1\xb2", "\" 5\""};

Lines OnOff(Rng &rng, const char *name)
{
    static const char *const kArguments[] = {" on", " off", " true", " 0", " on off", " \"\"", ""};
    return {"", name + std::string(Pick(rng, kArguments))};
}

} // namespace

// ---- the commands ----

DIFF_TEST(SimCheats_Money, 0x4185b0)
{
    const Strings strings;
    Execute<cMoneyCheat>(
        ctx, 0x4185b0, 1500, [](Rng &rng) { return Lines{"", Chance(rng, 5) ? "money" : std::string("money ") + Pick(rng, kValues)}; },
        {.globals = true}, {"SetActiveFamilyFunds", "GetFamilyFunds", "MarkModified", "MessagePost"});
}

DIFF_TEST(SimCheats_FixedMoney, 0x4181a0)
{
    const Strings strings;
    Execute<cFixedMoneyCheat>(
        ctx, 0x4181a0, 400, [](Rng &) { return Lines{"", "motherLode"}; }, {.globals = true},
        {"SetActiveFamilyFunds", "MarkModified", "MessagePost"});
}

DIFF_TEST(SimCheats_FamilyFunds, 0x417f00)
{
    const Strings strings;
    Execute<cFamilyFundsCheat>(
        ctx, 0x417f00, 4000,
        [](Rng &rng) {
            const std::string line = "familyFunds \"" + std::string(Pick(rng, kFamilyNames)) + "\"";
            const std::string whole = line + " " + Pick(rng, kValues);
            // Without a value: what the line before left behind the name.
            if (Chance(rng, 15)) return Lines{Chance(rng, 80) ? whole : "", line};
            return Lines{"", Chance(rng, 3) ? "familyFunds" : whole};
        },
        {.globals = true}, {"GetFamily", "SetFunds", "SetField70", "the default gift"});
}

DIFF_TEST(SimCheats_SetHour, 0x418950)
{
    const Strings strings;
    Execute<cSetHourCheat>(
        ctx, 0x418950, 400, [](Rng &rng) { return Lines{"", Chance(rng, 90) ? "setHour 12" : "setHour"}; }, {.globals = true},
        {"EvalUint", "SetDateTime"});
}

DIFF_TEST(SimCheats_ModifyNeighborhoodTerrain, 0x4184c0)
{
    const Strings strings;
    Execute<cModifyNeighborhoodTerrainCheat>(
        ctx, 0x4184c0, 200, [](Rng &rng) { return OnOff(rng, "modifyNeighborhoodTerrain"); }, {}, {"EvalBool", "MessageSend"});
}

DIFF_TEST(SimCheats_AllMenus, 0x417630)
{
    const Strings strings;
    Execute<cAllMenusCheat>(ctx, 0x417630, 200, [](Rng &rng) { return OnOff(rng, "allMenus"); }, {}, {"SetFlag45"});
}

DIFF_TEST(SimCheats_DebugSocial, 0x417690)
{
    const Strings strings;
    Execute<cDebugSocialCheat>(
        ctx, 0x417690, 400, [](Rng &rng) { return OnOff(rng, "debugSocial"); }, {.globals = true}, {"GetGlobal", "SetGlobal"});
}

DIFF_TEST(SimCheats_DumpHappy, 0x417710)
{
    const Strings strings;
    Execute<cDumpHappyCheat>(
        ctx, 0x417710, 1000,
        [](Rng &rng) {
            return Lines{"", Chance(rng, 90) ? "dumpHappy \"" + std::string(Pick(rng, kSimNames)) + "\"" : "dumpHappy"};
        },
        {}, {"CopyCatalogName", "GetName", "DumpScoredInteractions"});
}

DIFF_TEST(SimCheats_SimCheckTreeFullLogging, 0x4189c0)
{
    const Strings strings;
    Execute<cSimCheckTreeLoggingFullCheat>(
        ctx, 0x4189c0, 600, [](Rng &rng) { return OnOff(rng, "simCheckTreeFullLogging"); }, {}, {"EvalBool"});
}

DIFF_TEST(SimCheats_MaxMotives, 0x418440)
{
    const Strings strings;
    Execute<cMaxMotivesCheat>(
        ctx, 0x418440, 200, [](Rng &) { return Lines{"", "maxMotives"}; }, {.persons = true}, {"SetMotive"});
}

DIFF_TEST(SimCheats_MotiveDecay, 0x418800)
{
    const Strings strings;
    Execute<cMotiveDecayCheat>(
        ctx, 0x418800, 400, [](Rng &rng) { return OnOff(rng, "motiveDecay"); },
        {.objectTable = true, .arguments = true, .persons = true}, {"SetPersonData"});
}

DIFF_TEST(SimCheats_LockAspiration, 0x418340)
{
    const Strings strings;
    Execute<cLockAspirationCheat>(
        ctx, 0x418340, 400, [](Rng &rng) { return OnOff(rng, "lockAspiration"); },
        {.objectTable = true, .arguments = true, .persons = true}, {"SetPersonData"});
}

DIFF_TEST(SimCheats_PlumbBobToggle, 0x418910)
{
    const Strings strings;
    Execute<cPlumbBobToggle>(
        ctx, 0x418910, 200, [](Rng &) { return Lines{"", "PlumbBobToggle"}; }, {}, {"FindObjectWithGuid", "ReportAnimError"});
}

DIFF_TEST(SimCheats_ForceTwins, 0x4182d0)
{
    const Strings strings;
    Execute<cForceTwins>(
        ctx, 0x4182d0, 200, [](Rng &) { return Lines{"", "forcetwins"}; }, {}, {"GetSelectedPerson", "RunTreeByName"});
}

DIFF_TEST(SimCheats_AddNeighborToFamily, 0x417560)
{
    const Strings strings;
    Execute<cAddNeighborToFamily>(
        ctx, 0x417560, 300, [](Rng &rng) { return OnOff(rng, "addNeighborToFamilyCheat"); }, {.asksForSettings = true},
        {"SetProperty"}, true);
}

DIFF_TEST(SimCheats_DumpObjectInstances, 0x417ee0)
{
    const Strings strings;
    Execute<cDumpObjectInstancesCheat>(
        ctx, 0x417ee0, 20, [](Rng &) { return Lines{"", "dumpObjectInstances"}; }, {}, {"GetObjectList"});
}

// ---- DumpLotState ----

namespace {

// The image's stdio, and its classic locale (as tests/rz_file_streams.cpp).
constexpr uint32_t kStreamTableCell = 0x10dfcb4, kInitializeStdio = 0x838d0d, kInitLocks = 0x821884,
                   kInitLocksCount = 0x104f49c, kClassicLocale = 0x10df6cc;
void PrepareOriginalStdio(difftest::Context &ctx)
{
    if (*ctx.image.At<int32_t>(kInitLocksCount) == -1) {
        uint32_t unused = 0;
        ctx.Original<void *(__thiscall *)(void *)>(kInitLocks)(&unused);
    }
    if (!*ctx.image.At<void *>(kStreamTableCell)) ctx.Original<int(__cdecl *)()>(kInitializeStdio)();
}

DWORD WINAPI StandModuleFileName(void *, wchar_t *out, DWORD)
{
    constexpr wchar_t kPath[] = L"C:\\Test\\Sims2EP9.exe";
    std::memcpy(out, kPath, sizeof kPath);
    return DWORD(std::size(kPath) - 1);
}

std::string TakeFile(const std::string &path)
{
    std::ifstream in(path, std::ios::binary);
    if (!in) return {};
    std::string contents{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    in.close();
    DeleteFileA(path.c_str());
    return contents;
}

} // namespace

// The file is read back when the command is done; without its folder there is none, and nothing is asked for it.
DIFF_TEST(SimCheats_DumpLotState, 0x417a00)
{
    const Strings strings;
    PrepareOriginalStdio(ctx);
    drawfx::Cells cells;
    cells.Set(kClassicLocale, *ctx.image.At<uint32_t>(kClassicLocale)); // kept
    cells.Set(kClassicLocale + 4, *ctx.image.At<uint32_t>(kClassicLocale + 4));
    // The module's path (0x10caeb5 found, 0x10caeb8 the function) and the system's code page.
    cells.Set(0x10caeb4, (*ctx.image.At<uint32_t>(0x10caeb4) & 0xffff00ff) | 0x100);
    cells.Set(0x10caeb8, reinterpret_cast<const void *>(&StandModuleFileName));
    cells.Set(0xff23a4, 1252u);

    std::string sandbox;
    for (const wchar_t c : difftest::SandboxDir()) sandbox += char(c);
    uint64_t written = 0;
    const Stands stands;
    const auto side = [&](uint32_t seed, bool isOurs, std::string &file) {
        drawfx::Cells world;
        nGZCommandParser::cArguments arguments;
        arguments.Parse("DumpLotState", 1, 0);
        gW.arguments = &arguments;
        gW.folder = sandbox + (seed % 5 == 0 ? "missing\\" : "");
        auto log = drawfx::Side(
            [&] { Build(world, seed, {}); },
            [&] {
                cDumpLotStateCheat cheat;
                nGZCommandParser::cICommand *const command = &cheat;
                if (isOurs) {
                    command->Execute(&arguments);
                } else {
                    const uint32_t own = *reinterpret_cast<uint32_t *>(&cheat), game = P(GameAddress<void>(0xdc3648));
                    std::memcpy(static_cast<void *>(&cheat), &game, sizeof game);
                    ctx.Original<void(__thiscall *)(void *, void *)>(0x417a00)(&cheat, &arguments);
                    std::memcpy(static_cast<void *>(&cheat), &own, sizeof own);
                }
                for (const Fake *f : drawfx::gFakes) Note("refs", {f->id, uint32_t(f->refs)});
                const bool named = gW.gameState.ret[6] != 0;
                file = TakeFile(gW.folder + "LotState_" + (named ? "N001" : "NbhdUnknown") + "_t" +
                                std::to_string(int32_t(gW.simulator.ret[18])) + ".txt");
            });
        gW.arguments = nullptr;
        return log;
    };
    for (const uint32_t seed : fuzz::Seeds(60)) {
        std::string files[2];
        const auto theirs = side(seed, false, files[0]);
        const auto ours = side(seed, true, files[1]);
        written += !files[0].empty();
        if (!theirs.second.empty()) ctx.Fail("seed %u: original side: %s", seed, theirs.second[0].c_str());
        if (!drawfx::Same(ctx, theirs.first, ours.first, "Execute", seed, ours.second)) return;
        if (files[0] != files[1]) {
            size_t at = 0;
            while (at < files[0].size() && at < files[1].size() && files[0][at] == files[1][at]) ++at;
            return ctx.Fail("seed %u: the files differ at %zu: original '%s', ours '%s'", seed, at,
                            files[0].substr(at, 40).c_str(), files[1].substr(at, 40).c_str());
        }
    }
    fuzz::RequireOccurred(ctx, "a file written", written);
}

// ---- the helpers ----

namespace {

std::string DrawNumber(Rng &rng)
{
    static const char kSigns[] = "+-", kOdd[] = "+- a.\xb2\xff/:";
    std::string text;
    if (Chance(rng, 60)) text += kSigns[rng() % 2];
    for (unsigned n = rng() % 12; n; --n) text += char('0' + rng() % 10);
    if (Chance(rng, 25)) text.insert(rng() % (text.size() + 1), 1, kOdd[rng() % (std::size(kOdd) - 1)]);
    return text;
}

// Runs a helper on null, the texts of the money tests and random ones.
template <class Result, class Ours> void Numbers(difftest::Context &ctx, uint32_t rva, Ours ours)
{
    const shape::CodePatch gameIsdigit{0x8314c0u, shape::CodeOf(&GameIsdigit)};
    const auto original = ctx.Original<Result(__cdecl *)(const char *)>(rva);
    uint64_t zero = 0, other = 0;
    const auto compare = [&](const char *text) {
        ++ctx.cases;
        const int theirs = original(text), result = ours(text);
        if (theirs != result) ctx.Fail("'%s': original %d, ours %d", text ? text : "(null)", theirs, result);
        ++(theirs ? other : zero);
    };
    compare(nullptr);
    for (const char *const text : kValues) compare(text);
    for (const uint32_t seed : fuzz::Seeds(4000)) {
        Rng rng(seed);
        compare(DrawNumber(rng).c_str());
    }
    fuzz::RequireOccurred(ctx, "a 0", zero);
    fuzz::RequireOccurred(ctx, "another answer", other);
}

} // namespace

DIFF_TEST(SimCheats_IsWholeNumber, 0x419ad0) { Numbers<bool>(ctx, 0x419ad0, &simcheats::IsWholeNumber); }
DIFF_TEST(SimCheats_FundsOverflow, 0x419b40) { Numbers<int16_t>(ctx, 0x419b40, &simcheats::FundsOverflow); }

namespace {

void TraceSwitch(difftest::Context &ctx, uint32_t rva, void (*ours)(SimTraceLog *))
{
    for (const uint32_t seed : fuzz::Seeds(100)) {
        Rng rng(seed);
        SimTraceLog logs[2];
        uint8_t bytes[sizeof(SimTraceLog)];
        for (uint8_t &byte : bytes) byte = uint8_t(rng());
        std::memcpy(&logs[0], bytes, sizeof bytes);
        std::memcpy(&logs[1], bytes, sizeof bytes);
        ctx.Original<void(__thiscall *)(SimTraceLog *)>(rva)(&logs[0]);
        ours(&logs[1]);
        ++ctx.cases;
        if (std::memcmp(&logs[0], &logs[1], sizeof logs[0]) != 0) return ctx.Fail("seed %u: the logs differ", seed);
    }
}

} // namespace

DIFF_TEST(SimCheats_StartTraceLog, 0x526b30) { TraceSwitch(ctx, 0x526b30, &simcheats::StartTraceLog); }
DIFF_TEST(SimCheats_StopTraceLog, 0x526b90) { TraceSwitch(ctx, 0x526b90, &simcheats::StopTraceLog); }

// ---- the texts ----

namespace {

using Text = const char *(__thiscall *)(void *);

// A description beside the game's: there is one, and both or none are kept out of the console's list.
void CompareDescription(difftest::Context &ctx, const char *name, const char *original, const char *ours, bool sameText)
{
    if (!original || !original[0] || !ours || !ours[0]) return ctx.Fail("%s: a side has no description", name);
    if ((original[0] == '*') != (ours[0] == '*')) ctx.Fail("%s: only one side is hidden", name);
    if (sameText && std::strcmp(original, ours) != 0) ctx.Fail("%s: original %s, ours %s", name, original, ours);
}

// The names, and the descriptions with the help that gives them. `sameText`: the description is not prose.
template <class Cheat> void Texts(difftest::Context &ctx, uint32_t nameRva, uint32_t descriptionRva, bool sameText = false)
{
    const uint32_t *const table = GameAddress<uint32_t>(GameTable<Cheat>::kRva);
    if (table[5] != P(GameAddress<void>(nameRva)) || table[10] != P(GameAddress<void>(descriptionRva)))
        return ctx.Fail("%x: other slots in the game's vtable", nameRva);
    Cheat *const cheat = Make<Cheat>();
    cheat->AddRef();
    nGZCommandParser::cICommand *const command = cheat;
    ++ctx.cases;
    const char *const name = ctx.Original<Text>(nameRva)(cheat);
    if (std::strcmp(name, command->GetName()) != 0) ctx.Fail("name: original %s, ours %s", name, command->GetName());
    CompareDescription(ctx, name, ctx.Original<Text>(descriptionRva)(cheat), cheat->GetDescription(), sameText);
    if (command->GetHelp(0) != cheat->GetDescription()) ctx.Fail("%s: the help is not the description", name);
    if (command->Release() != 0) ctx.Fail("%s: the last reference did not delete the command", name);
}

} // namespace

DIFF_TEST(SimCheats_Texts, 0x419f40)
{
    Texts<cMoneyCheat>(ctx, 0x419f40, 0x417230);
    Texts<cFixedMoneyCheat>(ctx, 0x149cf0, 0x4171e0);
    Texts<cFamilyFundsCheat>(ctx, 0x419ef0, 0x4171d0);
    Texts<cSetHourCheat>(ctx, 0x419f70, 0x417260);
    Texts<cModifyNeighborhoodTerrainCheat>(ctx, 0x419f30, 0x417220);
    Texts<cAllMenusCheat>(ctx, 0x419ea0, 0x417180);
    Texts<cDebugSocialCheat>(ctx, 0x419eb0, 0x417190);
    Texts<cDumpHappyCheat>(ctx, 0x419ec0, 0x4171a0);
    Texts<cDumpLotStateCheat>(ctx, 0x419ed0, 0x4171b0);
    Texts<cSimCheckTreeLoggingFullCheat>(ctx, 0x419f80, 0x417270);
    Texts<cMaxMotivesCheat>(ctx, 0x419f20, 0x417210);
    Texts<cMotiveDecayCheat>(ctx, 0x419f50, 0x417240);
    Texts<cLockAspirationCheat>(ctx, 0x419f10, 0x417200);
    Texts<cPlumbBobToggle>(ctx, 0x419f60, 0x417250);
    Texts<cAddNeighborToFamily>(ctx, 0x419e90, 0x417170, true);
    Texts<cDumpObjectInstancesCheat>(ctx, 0x419ee0, 0x4171c0);
}

// The one whose description is in a slot of its own, so that the console finds none.
DIFF_TEST(SimCheats_ForceTwinsTexts, 0x4171f0)
{
    const uint32_t *const table = GameAddress<uint32_t>(0xdc39d8);
    if (table[5] != P(GameAddress<void>(0x419f00)) || table[12] != P(GameAddress<void>(0x4171f0)))
        return ctx.Fail("other slots in the game's vtable");
    cForceTwins cheat;
    nGZCommandParser::cICommand *const command = &cheat;
    ctx.cases += 3;
    const char *const name = ctx.Original<Text>(0x419f00)(&cheat);
    if (std::strcmp(name, command->GetName()) != 0) ctx.Fail("name: original %s, ours %s", name, command->GetName());
    const auto described = reinterpret_cast<Text>(uintptr_t(table[10]));
    if (described(&cheat) || cheat.GetDescription() || command->GetHelp(0)) ctx.Fail("a side has a description");
    const auto own = reinterpret_cast<Text>(shape::VTableAt(&cheat, 0)[12]);
    CompareDescription(ctx, name, ctx.Original<Text>(0x4171f0)(&cheat), own(&cheat), false);
}

// ---- the deleting destructors ----

DIFF_TEST(SimCheats_DeletingDestructor, 0x417000)
{
    using Destroy = void *(__thiscall *)(void *, uint32_t);
    shape::DeleteRecorder deletes;
    const auto run = [&](nGZCommandParser::cICommand *command, bool ours, uint32_t rva, uint32_t flags, uint32_t size) {
        const Destroy destroy = ours ? reinterpret_cast<Destroy>(shape::VTableAt(command, 0)[9]) : ctx.Original<Destroy>(rva);
        ++ctx.cases;
        deletes.Begin();
        void *const returned = destroy(command, flags);
        deletes.End();
        const char *const side = ours ? "ours" : "original";
        const int expected = flags & 1;
        if (returned != command) ctx.Fail("%s, flags %x: not the command", side, flags);
        if (deletes.Count() != expected) ctx.Fail("%s, flags %x: %d deletes", side, flags, deletes.Count());
        if (expected && !deletes.Is(0, command, size)) ctx.Fail("%s: another delete than of %x bytes", side, size);
        deletes.Release();
        if (!expected) ::operator delete(static_cast<void *>(command));
    };
    for (const uint32_t flags : {0u, 1u, 0xffffff00u}) {
        for (const bool ours : {false, true}) {
            run(Make<cFixedMoneyCheat>(), ours, 0x417000, flags, 0x14);
            run(Make<cMoneyCheat>(), ours, 0x3a0650, flags, 0xc);
        }
    }
}
