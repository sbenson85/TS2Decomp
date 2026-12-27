#pragma once
// fakes: cIGZFrameWork, cIBaseParser, cITSGlobals, cITSGameStateController, cITSMainToolbar, cITSUIServiceManager,
// cITSUINotificationService, cIGZMessageServer2, cIGZPropertySetString
// Shared by the tests of the user interface's cheats (tests/ui_toolbar_cheats*.cpp; src/ui/ToolbarCheats.h).
//
// A command is made by our class and carries the game's vtable for the original's side. Its command line is real on both
// sides (nGZCommandParser::cArguments, parsed from a text), and so are strings, messages, containers and the getters of the
// services, which find the fakes in their cells or ask the framework's fake. The parser's fake reads a word the way the
// real one reads a plain number or switch.
//
// Compared: every call with its arguments, a message or a setting by its contents, a notification by its text; what is
// thrown (its class and what it can be caught as), and that an error text of the game's always becomes the same one of
// ours; all references at the end.
// Not compared: how often the framework is asked for a service (0x7713c8 asks anew through 0x20dbd8 for one it
// does not use, ours uses the cell), when a service is counted (the balance is compared), and how often a getter without
// arguments is asked (kGetters; an original asks again for what it checked before, as 0x771551 does after 0x771531). What the getters answer shows in the calls that follow.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "code_patch.h"
#include "command_parser.h" // RunGuarded
#include "difftest.h"
#include "fake_iface.h"
#include "fuzz_helpers.h"
#include "test_helpers.h"        // AtexitRedirect
#include "ts_services_fixture.h" // AllocatorScope
#include "vt_pairs.h"

#include "app/AppServices2.h"
#include "gz/cArguments.h"
#include "gz/cGZAny.h"
#include "gz/cIGZMessage2Standard.h"
#include "rz/cRZStd.h"
#include "ts/cTSString.h"
#include "ui/ToolbarCheats.h"

#include <cstdarg>
#include <cstdlib>
#include <cstring>
#include <map>
#include <random>
#include <string>
#include <vector>

#define TOOLBAR_CHEATS(X)                                                                                              \
    X(cQuitCheat, 0xdfa598)                                                                                            \
    X(cCreateNeighborhoodCheat, 0xdf9b2c)                                                                              \
    X(cDeleteNeighborhoodCheat, 0xdf9dac)                                                                              \
    X(cInstallNeighborhoodCheat, 0xdf9ed0)                                                                             \
    X(cChangeNeighborhoodTypeCheat, 0xdf9ff4)                                                                          \
    X(cChangeLotZoningCheat, 0xdfa308)                                                                                 \
    X(cDeleteAllCharactersCheat, 0xdfa838)                                                                             \
    X(cLoadLotCheat, 0xdfa4d0)                                                                                         \
    X(cSimDNACheat, 0xdfa8f4)                                                                                          \
    X(cSimOutfitCheat, 0xdfa9dc)                                                                                       \
    X(cAgingCheat, 0xdfa74c)                                                                                           \
    X(cDisablePuppyKittenAgingCheat, 0xdfa7ac)                                                                         \
    X(cBloomCheat, 0xdfadd4)                                                                                           \
    X(cVignetteCheat, 0xdfaea8)                                                                                        \
    X(cFilmGrainCheat, 0xdfafa8)                                                                                       \
    X(cLetterboxCheat, 0xdfb048)                                                                                       \
    X(cShowHeadlinesCheat, 0xdfa648)                                                                                   \
    X(cUnlockCareerRewardsCheat, 0xdfa6cc)                                                                             \
    X(cIntegrationVersionCheat, 0xdfb124)                                                                              \
    X(cTextDebuggingCheat, 0xdfb204)                                                                                   \
    X(cBugJarTimeDecayCheat, 0xdfb274)                                                                                 \
    X(cInstallAllVacationNeighborhoodCheat, 0xdfb2f4)                                                                  \
    X(cDumpNPCCountCheat, 0xdfb3b4)                                                                                    \
    X(cChangeLotClassificationCheat, 0xdfa14c)                                                                         \
    X(cPrintLotClassCheat, 0xdfa1f8)                                                                                   \
    X(cClearLotClassValueCheat, 0xdfa294)                                                                              \
    X(cToggleQuarterTile, 0xdf9aa8)

namespace cheatfx {

using drawfx::Fake;
using drawfx::Note;
using drawfx::Ptr;
using drawfx::Ret;
using Rng = std::mt19937;

template <class Cheat> struct GameTable;
#define TABLE(Class, Rva)                                                                                              \
    template <> struct GameTable<Class> {                                                                              \
        static constexpr uint32_t kRva = Rva;                                                                          \
    };
TOOLBAR_CHEATS(TABLE)
#undef TABLE

// ---- the services every cheat may reach ----

FAKE_IFACE(kFramework, 6, {5, "GetSystemService", "uua", Ret::Byte});
FAKE_IFACE(kParser, 34, {30, "EvalBool", "s", Ret::Byte}, {31, "EvalFloat", "s", Ret::Float}, {32, "EvalInt", "s"},
           {33, "EvalUint", "s"});
FAKE_IFACE(kGlobals, 58, {3, "GetSimulator", ""}, {6, "GetNeighborhood", ""}, {8, "GetNeighborhoodManager", ""},
           {9, "GetFamilyManager", ""}, {10, "GetNeighborManager", ""}, {15, "GetUIBridge", ""}, {16, "GetCatalog", ""},
           {22, "GetConfigurationChangeManager", ""}, {23, "GetGameStateController", ""}, {24, "GetObjectDefTable", ""},
           {26, "GetObjectTable", ""}, {27, "GetGeneticsManager", ""}, {32, "TextDebuggingEnabled", "", Ret::Byte},
           {57, "SetTextDebuggingEnabled", "b"});
FAKE_IFACE(kGameState, 32, {5, "GetModeId", ""}, {6, "GetNeighborhoodInfo", ""}, {10, "GetCurrentLotInfo", ""},
           {19, "IsCasLot", "", Ret::Byte}, {24, "HasPendingSaveTransition", "", Ret::Byte},
           {31, "AddUnidentifiedItem", "a"});
FAKE_IFACE(kToolbar, 83, {45, "GetGameTitle", ""}, {82, "ShowDialog", "SSuua"});
FAKE_IFACE(kUIServices, 5, {3, "GetService0", ""}, {4, "GetService3", ""});
FAKE_IFACE(kNotifications, 11, {3, "CreateTextNotification", "uSau"}, {10, "SetNotificationsVisible", "b"});
FAKE_IFACE(kServer, 5, {4, "MessagePost", "W0b", Ret::Byte});
FAKE_IFACE(kSettings, 5, {3, "SetProperty", "W0W0", Ret::Byte});

inline constexpr std::pair<const drawfx::Iface *, unsigned> kGetters[] = {
    {&kGlobals, 3},   {&kGlobals, 6},   {&kGlobals, 8},     {&kGlobals, 9},     {&kGlobals, 10},   {&kGlobals, 15},
    {&kGlobals, 16},  {&kGlobals, 22},  {&kGlobals, 23},    {&kGlobals, 24},    {&kGlobals, 26},   {&kGlobals, 27},
    {&kGlobals, 32},  {&kGameState, 5}, {&kGameState, 6},   {&kGameState, 10},  {&kGameState, 19}, {&kGameState, 24},
    {&kToolbar, 45},  {&kUIServices, 3}, {&kUIServices, 4}};

constexpr uint32_t kFrameworkCell = 0x10c9378, kToolbarCell = 0x10cc28c, kSimulationCell = 0x10cc290,
                   kGlobalsCell = 0x10cc288, kUIServicesCell = 0x10cc2a0, kResourcesCell = 0x10cc2d8,
                   kServerCell = 0x10f519c;
constexpr uint32_t kNeighborhoodMode = 0xabea28c7, kChooserMode = 0xebf16ba7, kLotMode = 0x0bea28c2;

struct World {
    Fake framework, parser, globals, gameState, toolbar, uiServices, notifications, server, settings;
    std::map<uint32_t, Fake *> services; // the framework's, by the interface's id
    std::vector<std::pair<const drawfx::Iface *, unsigned>> unread; // slots a test does not compare, whose answers nobody uses
    cRZString title;
};
inline World &W()
{
    static World world;
    return world;
}

inline void NoteText(const char *label, const char *text)
{
    difftest::NotCounted bookkeeping;
    drawfx::Call call;
    call.note = label;
    call.words.push_back(text != nullptr);
    if (text) call.text = text;
    drawfx::gLog.push_back(std::move(call));
}
template <class T> T *At(uint32_t word) { return reinterpret_cast<T *>(uintptr_t(word)); }

// ---- what is stood in for on both sides ----

inline void *__cdecl GameNew(size_t size) { return ::operator new(size); }
inline void __cdecl GameDelete(void *block, size_t) { ::operator delete(block); }
inline int __cdecl GameStricmp(const char *a, const char *b) { return _stricmp(a, b); } // the image's runtime is not up here

// A string table's text: which one it is.
inline cTSString *__fastcall StandTableText(cTSString *self, void *, uint16_t table, uint16_t entry, uint32_t group, uint32_t type)
{
    Note("a table's text", {table, entry, group, type});
    char text[40];
    std::snprintf(text, sizeof text, "text %x %x", table, entry);
    self->mString.Construct(text);
    return self;
}
inline int32_t __cdecl StandReport(cRZStd *self, const char *group, int32_t level, const char *format, ...)
{
    char text[1024];
    va_list args;
    va_start(args, format);
    std::vsnprintf(text, sizeof text, format, args);
    va_end(args);
    NoteText("log group", group);
    NoteText("log file", self->mFile);
    NoteText("log text", text);
    Note("log", {self->mLine, self->mFlags & 0xff, uint32_t(level)});
    return 0;
}

struct Stands {
    testhelp::AtexitRedirect atexit;
    svcfx::AllocatorScope allocator;
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
    shape::CodePatch gameStricmp{0x845799u, shape::CodeOf(&GameStricmp)};
    shape::StandIn tableText{0x1d0e90,
                             static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint32_t)>(&cTSString::Construct),
                             &StandTableText};
    shape::StandIn report{0x1bfb92, shape::OurVirtualBody<cRZStd>(&cRZStd::Report), &StandReport};
    explicit Stands(difftest::Context &ctx) : atexit(ctx) {}
};

// ---- the common world ----

inline bool Chance(Rng &rng, unsigned percent) { return rng() % 100 < percent; }
template <class T, size_t N> const T &Pick(Rng &rng, const T (&from)[N]) { return from[rng() % N]; }

inline void Build(drawfx::Cells &cells)
{
    World &w = W();
    w.services.clear();
    w.unread.clear();
    w.framework.Reset<kFramework>(1);
    w.framework.On(5, [](Fake &, const uint32_t *a) {
        const auto found = W().services.find(a[1]);
        if (found == W().services.end() || !found->second) return 0u;
        ++found->second->refs;
        GiveOut(a[2], *found->second);
        return 1u;
    });
    w.parser.Reset<kParser>(2);
    w.parser.On(30, [](Fake &, const uint32_t *a) {
        const char *const text = At<const char>(a[0]);
        return uint32_t(std::strcmp(text, "on") == 0 || std::strcmp(text, "true") == 0 || std::atoi(text) != 0);
    });
    w.parser.On(31, [](Fake &, const uint32_t *a) { return std::bit_cast<uint32_t>(float(std::atof(At<const char>(a[0])))); });
    w.parser.On(32, [](Fake &, const uint32_t *a) { return uint32_t(std::strtol(At<const char>(a[0]), nullptr, 0)); });
    w.parser.On(33, [](Fake &, const uint32_t *a) { return uint32_t(std::strtoul(At<const char>(a[0]), nullptr, 0)); });

    w.globals.Reset<kGlobals>(3);
    w.gameState.Reset<kGameState>(4);
    w.globals.Returns(23, &w.gameState);
    w.toolbar.Reset<kToolbar>(5);
    w.title = "The game";
    w.toolbar.Returns(45, &w.title);
    w.uiServices.Reset<kUIServices>(6);
    w.notifications.Reset<kNotifications>(7);
    w.uiServices.Returns(3, &w.notifications);
    w.settings.Reset<kSettings>(9);
    w.settings.On(3, [](Fake &, const uint32_t *a) {
        const auto *const key = At<const as2::RawString>(a[0]);
        NoteText("the setting", key->mCapacity > 15 ? key->mPtr : key->mBuf);
        Note("its value", {vtpair::WordAt(At<void>(a[1])), At<const gz::AnyBoolean>(a[1])->mValue});
        return 1u;
    });
    w.server.Reset<kServer>(8);
    w.server.On(4, [](Fake &, const uint32_t *a) {
        auto *const sent = At<cIGZMessage2Standard>(a[0]);
        Note("sent", {sent->GetType(), uint32_t(sent->HasData1()), sent->HasData1() ? sent->GetData1() : 0u,
                      uint32_t(sent->HasData2()), sent->HasData2() ? sent->GetData2() : 0u, Ptr(sent->GetIGZUnknown())});
        cRZAutoRefCount<cIGZString> text;
        sent->GetString(cRZString::kGZIID_cIGZString, text.AsPPVoid());
        NoteText("its text", text ? text->ToChar() : nullptr);
        return 1u;
    });

    w.services[0x4bb0d269] = &w.settings;
    w.services[0x7a3e566d] = &w.globals;
    w.services[0xebd09b07] = &w.uiServices;
    cells.Set(kFrameworkCell, &w.framework);
    cells.Set(kGlobalsCell, &w.globals);
    cells.Set(kToolbarCell, &w.toolbar);
    cells.Set(kUIServicesCell, &w.uiServices);
    cells.Set(kServerCell, &w.server);
}

// ---- running both sides ----

struct Thrown {
    std::string kind, text; // the class with what it can be caught as; the message
};
inline Thrown Split(const std::string &detail)
{
    const size_t types = detail.rfind("' types "), text = detail.find(" text '");
    if (types == std::string::npos || text == std::string::npos) return {detail, ""};
    return {detail.substr(0, 15) + detail.substr(types), detail.substr(text + 7, types - text - 7)};
}

// Takes out what is not compared: the framework's calls, the counting of its services, the getters.
inline void Reduce(drawfx::Log &log)
{
    std::vector<uint32_t> services;
    for (const auto &[iid, service] : W().services)
        if (service) services.push_back(service->id);
    // By name: each file of the test has tables of its own, and the inline functions here use one file's.
    const auto isListed = [](const drawfx::Call &call, const auto &list) {
        return std::any_of(std::begin(list), std::end(list), [&](const std::pair<const drawfx::Iface *, unsigned> &slot) {
            return slot.second == call.slot && std::strcmp(slot.first->name, call.iface->name) == 0;
        });
    };
    std::erase_if(static_cast<std::vector<drawfx::Call> &>(log), [&](const drawfx::Call &call) {
        if (!call.iface) return false;
        if (call.object == W().framework.id || isListed(call, kGetters) || isListed(call, W().unread)) return true;
        return (call.slot == 1 || call.slot == 2) && std::find(services.begin(), services.end(), call.object) != services.end();
    });
}

// Runs `original` and `ours` in the worlds of `cases` seeds: `build(cells, rng)` finishes the common world. Each of `wanted`,
// a note or a slot's name, has to occur in the original's log; "thrown" is an error.
template <class Build, class Original, class Ours>
void Compare(difftest::Context &ctx, const char *name, uint32_t cases, std::initializer_list<const char *> wanted, Build build,
             Original original, Ours ours)
{
    const Stands stands(ctx);
    std::map<std::string, uint64_t> happened;
    std::map<std::string, std::string> sentences;
    const auto side = [&](uint32_t seed, bool isOurs, cptest::Outcome &outcome) {
        drawfx::Cells cells;
        auto log = drawfx::Side(
            [&] {
                Rng rng(seed * 7919 + 11);
                cheatfx::Build(cells);
                build(cells, rng);
            },
            [&] {
                outcome = isOurs ? cptest::RunGuarded(ours) : cptest::RunGuarded(original);
                for (const Fake *f : drawfx::gFakes) Note("refs", {f->id, uint32_t(f->refs)});
            });
        for (const drawfx::Call &call : log.first)
            if (!isOurs && std::strcmp(call.note, "refs") != 0)
                ++happened[call.iface ? call.iface->slots[call.slot].name : call.note];
        Reduce(log.first);
        return log;
    };
    for (const uint32_t seed : fuzz::Seeds(cases)) {
        cptest::Outcome outcomes[2];
        const auto theirs = side(seed, false, outcomes[0]);
        const auto replaced = side(seed, true, outcomes[1]);
        ++ctx.cases;
        happened["thrown"] += outcomes[0].threw;
        if (!theirs.second.empty()) return ctx.Fail("%s seed %u: original side: %s", name, seed, theirs.second[0].c_str());
        const Thrown a = Split(outcomes[0].detail), b = Split(outcomes[1].detail);
        const std::string &sentence = sentences.emplace(a.text, b.text).first->second;
        if (outcomes[0].threw != outcomes[1].threw || a.kind != b.kind || a.text.empty() != b.text.empty() || sentence != b.text)
            return ctx.Fail("%s seed %u: thrown: original %s, ours %s (before: %s)", name, seed, outcomes[0].detail.c_str(),
                            outcomes[1].detail.c_str(), sentence.c_str());
        if (!drawfx::Same(ctx, theirs.first, replaced.first, name, seed, replaced.second)) return;
    }
    for (const char *const what : wanted) fuzz::RequireOccurred(ctx, what, happened[what]);
}

// Calls `execute` with the words of each of the lines.
template <class Fn> void ForEachLine(const std::string &lines, Fn execute)
{
    for (size_t at = 0; at <= lines.size();) {
        const size_t end = std::min(lines.find('\n', at), lines.size());
        nGZCommandParser::cArguments arguments;
        arguments.Parse(lines.substr(at, end - at).c_str(), 1, 0);
        execute(&arguments);
        at = end + 1;
    }
}

// A command's slot 4 on the lines `build(cells, rng)` returns, one after the other on the same command.
template <class Cheat, class Build>
void Execute(difftest::Context &ctx, uint32_t rva, uint32_t cases, std::initializer_list<const char *> wanted, Build build)
{
    std::string line;
    Compare(
        ctx, "Execute", cases, wanted, [&](drawfx::Cells &cells, Rng &rng) { line = build(cells, rng); },
        [&] {
            Cheat cheat;
            cheat.SetContext(reinterpret_cast<nGZCommandParser::cIBaseParser *>(&W().parser), nullptr);
            const uint32_t table = drawfx::P(GameAddress<void>(GameTable<Cheat>::kRva));
            std::memcpy(static_cast<void *>(&cheat), &table, sizeof table);
            const auto execute = ctx.Original<void(__thiscall *)(void *, void *)>(rva);
            ForEachLine(line, [&](nGZCommandParser::cIArguments *arguments) { execute(&cheat, arguments); });
        },
        [&] {
            Cheat cheat;
            cheat.SetContext(reinterpret_cast<nGZCommandParser::cIBaseParser *>(&W().parser), nullptr);
            nGZCommandParser::cICommand *const face = &cheat;
            ForEachLine(line, [&](nGZCommandParser::cIArguments *arguments) { face->Execute(arguments); });
        });
}

} // namespace cheatfx
