// lot_tick: the simulation's first milestone program (docs/roadmap.md; docs/subsystems/simantics.md, "lot_tick").
// Loads a saved lot's world, puts shipped objects and a sim on it, runs the simulation's clock over them and lets the
// sim choose what to do by itself. Prints the digest tests/lot_tick_acceptance.cpp computes for the original.
//
//   lot_tick [<game product folder> <lot-folder> <lot number>] [--answers]
//
// Without a lot it takes lot 16 of the neighbourhood N001 in this checkout's local/ folder. --answers prints every line
// the digest is taken from. The scenario runs twice on the loaded lot, and the two must agree.
//
// Built from our sources with no game image, as lot_route is: CMakeLists.txt's gate (tools/noimage.py --check) keeps the
// exe only when no live code reaches an image address. No window, device or scene graph: the objects have no models.
#include "lot_tick_scenario.h"

#include "app/StaticInitHT.h"
#include "game/import_slots.h"
#include "game/owned.h"
#include "gz/cRZCursor.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZRandom.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <new>
#include <string>
#include <vector>

// The globals only this program's share of the sources reaches (notes/feedback/261222a.md has the image's bytes).
TS2_OWNED_STATIC(void *, d9a114) = reinterpret_cast<void *>(::GetModuleHandleA);
TS2_OWNED_STATIC(void *, d9a124) = reinterpret_cast<void *>(::GetProcAddress);
TS2_OWNED_STATIC(void *, d9a204) = reinterpret_cast<void *>(::GetFileAttributesA);
TS2_OWNED_STATIC(void *, 10cc290){}; // GetCachedSingletonC's cache (StaticGetters2.h)
TS2_OWNED_STATIC(void *, 10f51c8){}; // the language service, as the string sets keep it
TS2_OWNED_STATIC(void *, 10f51b4){}; // the sound renderer
TS2_OWNED_STATIC(ifaces::cIGZGraphicSystem *, 10f51a4){}; // the graphics system
TS2_OWNED_STATIC(void *, 10faf68){}; // the cheat system
TS2_OWNED_STATIC(void *, 10faf74){}; // the skin catalogue
TS2_OWNED_STATIC(void *, 10faf78){}; // the clothes catalogue
TS2_OWNED_STATIC(uint32_t, 10cadd8)[0x11]{}; // the event system's connection manager ...
TS2_OWNED_STATIC(int, 10cae1c){};            // ... and whether it is built
TS2_OWNED_STATIC(rz::cRZFastFixedAllocator2<0x54>, 105f82c){}; // cGZBuffer's pool

namespace {

bool MakeClass(uint32_t classId, uint32_t iid, void **ppv)
{
    return GetCOMDirector()->GetClassObject(classId, iid, ppv);
}

lottick::Kit OurKit()
{
    lottick::Kit kit;
    kit.parts = {&MakeClass, &lotworld::NewWorld};
    kit.makeObject = [](cITSObjectSelector *s, ObjectRegistry *r) { return new cTSObject(s, r); };
    kit.makePerson = [](cITSObjectSelector *s, ObjectRegistry *r) { return new cTSPerson(s, r); };
    kit.makeRoomGraph = [](ifaces::ObjectModule *m) { return new cEdithObjectRoomConnectivityGraph(m); };
    kit.deleteRoomGraph = [](cEdithObjectRoomConnectivityGraph *graph) { delete graph; };
    kit.loadObject = [](cTSObjectFolder *folder, uint32_t group, uint16_t instance, void **out) {
        return folder->LoadObject(group, instance, out, false, nullptr);
    };
    kit.findBestAction = [](PrimPersonObject *p, void *frame, const PrimParamView *param) { return p->Prim03(frame, param); };
    return kit;
}

uint32_t FixedClockSeed(int, uint32_t) { return lotroute::kClockSeed; }

void RegisterEveryClass()
{
    lotworld::RegisterClasses(lotworld::ReadingClasses());
    lotworld::RegisterClasses(lotworld::WorldClasses());
    lotworld::RegisterClasses(lotroute::RoutingClasses());
    lotworld::RegisterClasses(lottick::SimulationClasses());
    lotworld::RegisterClasses(lottick::StandInClasses());
}

struct Result {
    std::string summary;
    std::vector<std::string> lines;
};

// Loads the lot and runs the scenario on it, once for each result.
bool Run(const std::string &game, const std::string &lotFolder, int32_t lotNumber, Result (&results)[2])
{
    const lottick::Kit kit = OurKit();
    lotroute::PlannedObjects objects;
    lotworld::LotWorld lot(game, kit.parts, objects);
    const lotworld::FrameworkGlobals globals(lot.GetFramework());
    RegisterEveryClass();
    const auto fail = [](const char *why) {
        std::fprintf(stderr, "lot_tick: %s\n", why);
        return false;
    };
    auto *const simulation = new lottick::Simulation(kit.parts.makeClass);
    if (!lot.Start() || !lot.AddService(simulation, "the simulation system") ||
        !lot.Load(lotworld::SavedLot::In(lotFolder, lotNumber)))
        return fail(lot.Error());
    auto &persist = *static_cast<cTSPersistSystem *>(nTSWorld::PersistSystem());
    if (!lotworld::AddPackage(persist, game + "\\TSData\\Res\\Objects\\objects.package"))
        return fail("the shipped objects' package did not open");
    cTSRouteManager *const routes = lotroute::StartRouting(lot, kit.parts.makeClass);
    if (!routes || !routes->IsActive()) return fail("the routing did not start");

    lottick::Scenario scenario(lot, kit);
    if (!scenario.Start()) return fail(scenario.Error());
    for (Result &result : results) {
        simulation->Seed();
        if (!scenario.Run()) return fail(scenario.Error());
        result = {scenario.SummaryLine(), scenario.Lines()};
    }
    scenario.Stop();
    lotroute::StopRouting(lot);
    return lot.Shutdown() || fail("a service did not stop");
}

// This checkout's local/ folder, or the main checkout's when this one is a worktree of it.
std::filesystem::path LocalFolder()
{
    std::error_code ignored;
    for (std::filesystem::path folder = std::filesystem::current_path(ignored);; folder = folder.parent_path()) {
        if (std::filesystem::is_directory(folder / "local" / "game", ignored)) return folder / "local";
        std::ifstream git(folder / ".git"); // a worktree's names <main>/.git/worktrees/<name>
        std::string word;
        if (git >> word && word == "gitdir:" && std::getline(git >> std::ws, word))
            return std::filesystem::path(word).parent_path().parent_path().parent_path() / "local";
        if (folder == folder.parent_path()) return "local";
    }
}

} // namespace

int main(int argc, char **argv)
{
    std::vector<std::string> arguments(argv + 1, argv + argc);
    const bool printAnswers = !arguments.empty() && arguments.back() == "--answers";
    if (printAnswers) arguments.pop_back();
    if (arguments.empty()) {
        const std::filesystem::path local = LocalFolder();
        arguments = {(local / "game" / "EP9").string(), (local / "userdata-baseline" / "Neighborhoods" / "N001").string(), "16"};
    }
    if (arguments.size() != 3) {
        std::fprintf(stderr, "usage: lot_tick [<game product folder> <lot-folder> <lot number>] [--answers]\n");
        return 2;
    }

    // The needs' curves, which the game's start-up builds.
    static_assert(sizeof(ts2_rva_10da808) % sizeof(staticinit::MotiveCurveSet) == 0, "MotiveCurveSet array size");
    for (uint8_t *set = ts2_rva_10da808; set != std::end(ts2_rva_10da808); set += sizeof(staticinit::MotiveCurveSet))
        new (set) staticinit::MotiveCurveSet;
    gRZRandomClockSeedOverride = &FixedClockSeed;

    const int32_t lot = std::atoi(arguments[2].c_str());
    Result results[2];
    if (!Run(arguments[0], arguments[1], lot, results)) return 1;
    const auto &[first, second] = results;
    if (printAnswers)
        for (const std::string &line : first.lines) std::printf("%s\n", line.c_str());
    const bool same = first.lines == second.lines;
    std::printf("lot %d: %s\n", lot, first.summary.c_str());
    std::printf("deterministic_repeat=%s\n", same ? "MATCH" : "MISMATCH");
    return same ? 0 : 1;
}
