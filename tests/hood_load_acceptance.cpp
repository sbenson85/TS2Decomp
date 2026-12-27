// The neighbourhood subsystem against the original (lane 261216t; docs/subsystems/neighbourhood.md, "Lane 261216t"):
// shipped neighbourhoods loaded twice in one process by standalone/hood_load_world.h, first with the original's
// classes, then with ours, and asked every question of standalone/hood_load_summary.h. hood_load.exe asks the same
// without the game's image.
//
// N001, N002 and N003 are the base game's; G001 (EP5), F001 (EP7) and E001 (EP8) add weather and the later records.
//
// The original side: every class of hoodload::HoodClasses(), by the game's own factories. Our side: the same from src/.
//
// Compared: every answer, word for word (floats by their bits), in order; the first that differ are named. The
// original's summary line is printed as `hood-load-expected <hood>: <line>`, the line hood_load prints for it.
//
// The same code on both sides, so not compared here: the events, messages, settings, the persist system and the classes
// of hoodload::SharedClasses(), and the stand-ins of standalone/hood_load_standins.h.
//
// Reach: both sides run under the census (tests/reach_census.h). kAllowedOriginal, code under test that still calls the
// original, is empty; kFixtureReach lists what else our side enters. A function not listed fails the test, and so does a
// listed one no longer entered. The original side in turn must enter kOriginalReach, the image's own loaders.
//
// Without the game copy the tests say so and compare nothing. Nothing of it is written.
#include "code_patch.h"
#include "difftest.h"
#include "gmdc_package_fx.h"
#include "reach_census.h"
#include "sgfx.h"
#include "side_run_fx.h"
#include "test_helpers.h"
#include "ts_services_fixture.h"

#include "../standalone/hood_load_summary.h"

#include "gz/cIGZCOMDirector.h"
#include "rz/COMDirectors.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace hoodloading {
namespace {

using CreateFn = bool(__cdecl *)(uint32_t, void **);

difftest::Context *gCtx = nullptr;
bool gOriginal = false;

// ---- the classes ----
// The original side's classes are the game's, by its directors' tables.
struct GameClass {
    uint32_t rva;
    bool direct; // a class-object function (iid, out) in place of a factory
};
std::map<uint32_t, GameClass> gGameClasses;
void MakeGameClasses()
{
    if (!gGameClasses.empty()) return;
    for (const comdir::DirectorSpec &d : comdir::kDirectorSpecs)
        for (uint16_t i = 0; i < d.stepCount; ++i) {
            const comdir::Step &s = comdir::kSteps[d.firstStep + i];
            if (s.op == comdir::kAddCls || s.op == comdir::kAddClsIfSimProbe || s.op == comdir::kAddClsDirect)
                gGameClasses.emplace(s.a, GameClass{s.b, s.op == comdir::kAddClsDirect});
        }
}

const lotworld::ClassEntry *Find(const std::vector<lotworld::ClassEntry> &classes, uint32_t classId)
{
    const auto entry = std::ranges::find(classes, classId, &lotworld::ClassEntry::classId);
    return entry == classes.end() ? nullptr : &*entry;
}

std::set<uint32_t> gMissing[2]; // asked for and refused, by side
std::set<uint32_t> gMade[2];    // made, by side

// Classes neither side has (hood_load_world.h says what is left out).
bool DoneWithout(uint32_t classId)
{
    constexpr uint32_t kLeftOut[] = {0x2c310f46, 0x3053cf74};
    return lotworld::DoneWithout(classId) || std::ranges::find(kLeftOut, classId) != std::end(kLeftOut);
}

// The inventories are read past by a stand-in on both sides: the original's keep tokens our stand-in does not.
bool IsStandIn(uint32_t classId) { return classId == hoodload::Inventory::kClassId; }

bool MakeClass(uint32_t classId, uint32_t iid, void **out)
{
    static const std::vector<lotworld::ClassEntry> kShared = hoodload::SharedClasses();
    const int side = gOriginal ? 0 : 1;
    *out = nullptr;
    const lotworld::ClassEntry *const own = Find(hoodload::HoodClasses(), classId);
    const lotworld::ClassEntry *const shared = own ? nullptr : Find(kShared, classId);
    if (!own && !shared) {
        gMissing[side].insert(classId);
        return false;
    }
    gMade[side].insert(classId);
    cIGZUnknown *object = nullptr;
    if (gOriginal && own && !IsStandIn(classId)) {
        const auto game = gGameClasses.find(classId);
        if (game == gGameClasses.end()) {
            drawfx::gErrors.push_back("the game's directors have no class " + std::to_string(classId));
            return false;
        }
        if (game->second.direct) return gCtx->Original<CreateFn>(game->second.rva)(iid, out);
        object = static_cast<cIGZUnknown *>(gCtx->Original<lotworld::Factory>(game->second.rva)());
    } else {
        object = static_cast<cIGZUnknown *>((own ? own : shared)->factory());
    }
    if (object->QueryInterface(iid, out)) return true;
    object->AddRef();
    object->Release();
    return false;
}

// The registry behind GZCOM() and the directors' getter, on both sides: the run's framework's.
cIGZCOM *gCom = nullptr;
void *__cdecl RunGZCOM() { return gCom; }

// ---- the runs ----

struct SideResult {
    std::vector<hoodload::Answer> answers;
    census::Hits hits;
    winmainstart::XcRunCounts initialisers;
};

void Error(const std::string &text) { drawfx::gErrors.push_back(text); }

// The steps of hood_load.exe's Run, with the side's classes.
void RunHood(const std::string &game, const std::string &folder, SideResult &result)
{
    hoodload::HoodWorld hood(game, folder, &MakeClass);
    const lotworld::FrameworkGlobals globals(hood.GetFramework());
    gCom = hood.GetFramework().GetCOMObject();
    if (!hood.Start() || !hood.Load()) return Error(hood.Error());
    result.answers = hoodload::HoodSuite(hood).Run();
    if (!hood.Shutdown()) Error("a service did not stop");
}

// ---- reach ----
// Every game function our side enters in the image must be one of these; an entry no longer entered is stale and fails.

// Functions of the game still to be written: none, and it stays so.
constexpr std::array<uint32_t, 0> kAllowedOriginal = {};
// Entered by the fixture, not by the code under test.
struct FixtureReach {
    uint32_t rva;
    const char *why;
};
constexpr const char kMemory[] = "the harness's allocators lead our blocks to the image's memory layer";
constexpr FixtureReach kFixtureReach[] = {
    {0x1be4c7, kMemory}, {0x1be3b0, kMemory}, {0x1be654, kMemory}, {0x1be3a1, kMemory},
};
// Replaced by a jump to the test's own code, on both sides (RunGZCOM, the fixed clocks, the loader's thread).
const std::vector<uint32_t> kStandIns = {0x1ae18d, 0x83a46e, 0x82fbf6, siderun::loaderthread::kBegin,
                                         siderun::loaderthread::kEnd};

// The original side has to run the image's own classes, or the test compares our code with itself: the factories of the
// neighbourhood, its manager, families, people, lots, terrain and occupants.
constexpr uint32_t kOriginalReach[] = {0x473b80, 0x4a3f20, 0x4b5440, 0x49e180, 0x4bc570, 0x4b73c0, 0x4af120, 0x4a91f0};

void CheckReach(const census::Db &db, const census::Hits &original, const census::Hits &hits)
{
    for (const uint32_t rva : kOriginalReach)
        if (!original.count(rva)) gCtx->Fail("the original side did not enter 0x%x (%s)", rva, db.NameOf(rva));
    std::vector<uint32_t> reached(hits.begin(), hits.end());
    std::sort(reached.begin(), reached.end());
    const auto listed = [](uint32_t rva) {
        return std::ranges::find(kAllowedOriginal, rva) != kAllowedOriginal.end() ||
               std::ranges::find(kFixtureReach, rva, &FixtureReach::rva) != std::end(kFixtureReach);
    };
    for (const uint32_t rva : reached)
        if (!listed(rva))
            gCtx->Fail("our side entered original 0x%x (%s, %u B%s), not listed", rva, db.NameOf(rva), db.SizeOf(rva),
                       db.hooked.count(rva) ? ", hooked in game" : "");
    for (const FixtureReach &f : kFixtureReach)
        if (!hits.count(f.rva)) gCtx->Fail("the fixture reach lists 0x%x, no longer reached (remove it)", f.rva);
    std::printf("  the original side entered %zu original function(s), ours %zu (%zu listed)\n", original.size(),
                reached.size(), std::size(kFixtureReach));
}

// ---- the answers ----

// A suite that finds nothing compares nothing: the original must have answered questions of every section.
void CheckAnswers(const std::string &title, const std::vector<hoodload::Answer> &original,
                  const std::vector<hoodload::Answer> &ours)
{
    unsigned counts[hoodload::kSections] = {};
    for (const hoodload::Answer &answer : original) ++counts[answer.section];
    for (int s = 0; s < hoodload::kSections; ++s)
        if (!counts[s]) gCtx->Fail("%s: no question of section %c", title.c_str(), hoodload::kSectionNames[s]);

    size_t differing = 0;
    const size_t both = (std::min)(original.size(), ours.size());
    for (size_t i = 0; i < both; ++i) {
        ++gCtx->cases;
        if (original[i].section == ours[i].section && original[i].question == ours[i].question &&
            original[i].words == ours[i].words)
            continue;
        if (++differing <= 5)
            gCtx->Fail("%s: answer %zu differs:\n    original %.300s\n    ours     %.300s", title.c_str(), i,
                       original[i].Line().c_str(), ours[i].Line().c_str());
    }
    if (differing > 5) gCtx->Fail("%s: %zu answers differ", title.c_str(), differing);
    if (original.size() != ours.size())
        gCtx->Fail("%s: %zu answers of the original's, %zu of ours", title.c_str(), original.size(), ours.size());
}

// `product`: the folder of the product that brings the neighbourhood `code`.
void CompareHood(difftest::Context &ctx, const char *product, const char *code)
{
    const std::string title = code;
    const std::wstring wide = gmdcfx::GameDir(); // ...\local\game
    char narrow[MAX_PATH * 2] = {};
    WideCharToMultiByte(CP_ACP, 0, wide.c_str(), -1, narrow, sizeof narrow, nullptr, nullptr);
    const std::string game = std::string(narrow) + "\\" + product;
    const std::string folder = game + "\\TSData\\Res\\UserData\\Neighborhoods\\" + code;
    const std::string package = hoodload::HoodFolder(folder).Package();
    if (wide.empty() || GetFileAttributesA(package.c_str()) == INVALID_FILE_ATTRIBUTES) {
        std::printf("  hood load: no %s: skipped\n", package.c_str());
        return;
    }
    gCtx = siderun::gImage = &ctx;
    for (int side = 0; side < 2; ++side) {
        gMissing[side].clear();
        gMade[side].clear();
    }
    const census::Db &db = census::Load();
    MakeGameClasses();
    svcfx::AllocatorScope allocator;
    testhelp::AtexitRedirect atexit(ctx);
    const staticinit::RegisterAtExit savedAtExit = staticinit::BoundAtExit();
    staticinit::BindAtExit(&siderun::NoAtExit);
    shape::StandIn com{0x1ae18d, &GZCOM, &RunGZCOM};
    d3d9world::Win32Passthrough win32;
    siderun::MachineImports machine;
    shape::CodePatch clock{0x83a46e, reinterpret_cast<void *>(&siderun::FixedClock)}; // the image's C runtime
    shape::CodePatch time{0x82fbf6, reinterpret_cast<void *>(&siderun::FixedTime)};
    const auto savedSeed = std::exchange(gRZRandomClockSeedOverride, &siderun::FixedClockSeed);
    siderun::ImageState imageState;
    SideResult results[2];
    std::pair<drawfx::Log, std::vector<std::string>> streams[2];
    for (int side = 0; side < 2; ++side) {
        siderun::BlockPoolScope blockPools; // a side's own: pools the original made would carry its tables into our run
        std::snprintf(sgfx::gSideMark, sizeof(sgfx::gSideMark), "%s: %s", code, side ? "ours" : "original");
        streams[side] = drawfx::Side(
            [&] {
                gOriginal = side == 0;
                imageState.Restore();
                siderun::gTicks = 0;
                results[side].initialisers = siderun::RunStaticInitialisers(side == 0);
            },
            [&] {
                const siderun::FloatMode floatMode;
                siderun::RunConnections connections;
                const siderun::loaderthread::Scope thread;
                census::Armed armed(db, uintptr_t(GameAddress<void>(0)), results[side].hits, kStandIns);
                RunHood(game, folder, results[side]);
            });
        gCom = nullptr;
        for (const std::string &e : streams[side].second) std::printf("    error: %s\n", e.c_str());
    }
    imageState.Restore();
    gRZRandomClockSeedOverride = savedSeed;
    staticinit::BindAtExit(savedAtExit);

    std::printf("  %s: %zu answers\n", code, results[0].answers.size());
    std::printf("  hood-load-expected %s: %s\n", code, hoodload::SummaryLine(results[0].answers).c_str());
    std::printf("  hood-load-ours     %s: %s\n", code, hoodload::SummaryLine(results[1].answers).c_str());
    std::vector<std::string> errors = streams[0].second;
    errors.insert(errors.end(), streams[1].second.begin(), streams[1].second.end());
    drawfx::Same(ctx, streams[0].first, streams[1].first, code, 0, errors); // the loader's thread, the errors
    CheckAnswers(title, results[0].answers, results[1].answers);
    for (const uint32_t classId : gMissing[0])
        if (!DoneWithout(classId)) ctx.Fail("%s: no class 0x%x", code, classId);
    if (gMissing[0] != gMissing[1] || gMade[0] != gMade[1]) ctx.Fail("%s: the sides asked for different classes", code);
    if (results[1].initialisers.image) ctx.Fail("our side ran one of the image's static initialisers");
    if (db.loaded)
        CheckReach(db, results[0].hits, results[1].hits);
    else
        ctx.Fail("no reach census: %s", db.where.c_str());
    census::Print(code, census::Measure(db, results[0].hits, results[1].hits), db, 0);
}

} // namespace

DIFF_TEST(HoodLoad_N001, 0x473b80) { CompareHood(ctx, "Base", "N001"); }
DIFF_TEST(HoodLoad_N002, 0x473b80) { CompareHood(ctx, "Base", "N002"); }
DIFF_TEST(HoodLoad_N003, 0x473b80) { CompareHood(ctx, "Base", "N003"); }
DIFF_TEST(HoodLoad_G001, 0x473b80) { CompareHood(ctx, "EP5", "G001"); }
DIFF_TEST(HoodLoad_E001, 0x473b80) { CompareHood(ctx, "EP8", "E001"); }
DIFF_TEST(HoodLoad_F001, 0x473b80) { CompareHood(ctx, "EP7", "F001"); }

} // namespace hoodloading
