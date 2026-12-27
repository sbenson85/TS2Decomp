// lot_route: the world-lot subsystem's routing program (docs/roadmap.md; docs/subsystems/world-lot.md, "Lane 261216d").
// Loads a saved lot's world from its packages, lets our route manager and path planner build their obstacles and graph
// from it, asks the questions of standalone/lot_route_summary.h and lot_route_plans.h, and prints the summary
// line the acceptance difftest (tests/lot_route_acceptance.cpp) computes for the original.
//
//   lot_route <game product folder> <lot-folder> <lot number>             the summary
//   lot_route <game product folder> <lot-folder> <lot number> --answers   and every answer
//
// <lot-folder> is the saved folder that holds the lot: its package there is Lots\<folder name>_Lot<lot number>.package.
//
// Built from our sources with no game image, as lot_geometry is: CMakeLists.txt's gate (tools/noimage.py --check) keeps
// the exe only when no live code reaches an image address. No window, device or scene graph: routing uses none.
#include "lot_route_plans.h"

#include "game/import_slots.h"
#include "game/owned.h"
#include "gz/cRZCursor.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZRandom.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

// The globals only this program's share of the sources reaches (lot_geometry's are in owned_graphics.cpp).
TS2_OWNED_STATIC(void *, 10f51c8){};          // the language service, as the string sets keep it
TS2_OWNED_STATIC(uint32_t, 10cadd8)[0x11]{};  // the event system's connection manager ...
TS2_OWNED_STATIC(int, 10cae1c){};             // ... and whether it is built
TS2_OWNED_STATIC(ifaces::cIGZGraphicSystem *, 10f51a4){};
TS2_OWNED_STATIC(rz::cRZFastFixedAllocator2<0x54>, 105f82c){}; // cGZBuffer's pool
// GetCachedSingletonC's cache (StaticGetters2.h). cTSRoutePlan.cpp uses what it answers as the cITSSimSystem.
TS2_OWNED_STATIC(void *, 10cc290){};
TS2_OWNED_STATIC(void *, d9a204) = reinterpret_cast<void *>(::GetFileAttributesA);

namespace {

using lotworld::Factory;

bool MakeClass(uint32_t classId, uint32_t iid, void **ppv)
{
    return GetCOMDirector()->GetClassObject(classId, iid, ppv);
}

// The search breaks ties with a random number generator seeded from the clock: a fixed seed gives a repeatable path.
uint32_t FixedClockSeed(int, uint32_t) { return lotroute::kClockSeed; }

int Run(const std::string &game, const std::string &lotFolder, int32_t lotNumber, bool printAnswers)
{
    const lotworld::Parts parts = {&MakeClass, &lotworld::NewWorld};
    lotroute::PlannedObjects objects;
    lotworld::LotWorld lot(game, parts, objects);
    const lotworld::FrameworkGlobals globals(lot.GetFramework());
    gRZRandomClockSeedOverride = &FixedClockSeed;
    lotworld::RegisterClasses(lotworld::ReadingClasses());
    lotworld::RegisterClasses(lotworld::WorldClasses());
    lotworld::RegisterClasses(lotroute::RoutingClasses());
    lotworld::RegisterClasses(lotroute::StandInClasses());

    if (!lot.Start() || !lot.AddService(new lotroute::SimulationRandom, "the simulation system") ||
        !lot.Load(lotworld::SavedLot::In(lotFolder, lotNumber))) {
        std::fprintf(stderr, "lot_route: %s\n", lot.Error());
        return 1;
    }
    cTSRouteManager *const routes = lotroute::StartRouting(lot, parts.makeClass);
    if (!routes || !routes->IsActive()) {
        std::fprintf(stderr, "lot_route: the route manager did not start\n");
        return 1;
    }

    const lotroute::PlacementRules rules = {&ObjectPlacement::PositionBlocked, &ObjectPlacement::Validate};
    lotroute::PlanSuite suite(parts.makeClass, *lot.World(), *routes, objects, rules);
    const std::vector<lotroute::Answer> answers = suite.Run();
    if (printAnswers)
        for (const lotroute::Answer &answer : answers) std::printf("%s\n", answer.Line().c_str());
    std::printf("lot %d: %s\n", lotNumber, suite.ReachedLine().c_str());
    std::printf("lot %d: %s\n", lotNumber, suite.CountsLine().c_str());
    std::printf("lot %d: summary %s\n", lotNumber, lotroute::SummaryLine(answers).c_str());

    lotroute::StopRouting(lot);
    if (lot.Shutdown()) return 0;
    std::fprintf(stderr, "lot_route: a service did not stop\n");
    return 1;
}

} // namespace

int main(int argc, char **argv)
{
    const bool printAnswers = argc == 5 && std::strcmp(argv[4], "--answers") == 0;
    if (argc != 4 && !printAnswers) {
        std::fprintf(stderr, "usage: lot_route <game product folder> <lot-folder> <lot number> [--answers]\n");
        return 2;
    }
    return Run(argv[1], argv[2], std::atoi(argv[3]), printAnswers);
}
