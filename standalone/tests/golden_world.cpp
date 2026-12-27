// golden_world: golden values of the world's geometry, lots, routing and animation, on inputs made here
// (docs/post-vanilla.md, Phase 1). Our own sources only: no game image, no game install, no window or device.
//
//   golden_world                        every check; exit code 0 when all pass, 1 when one fails
//   golden_world --break-expectations   every expected value changed first: each check must fail (exit code 1), which
//                                       shows that none passes whatever it is given
//
//  1. world/math_suite.h        transforms, boxes, convex shapes, triangle sets, and the world's tile maths
//  2. world/lot_suite.h         a two-storey house built through the world database: terrain, rooms, floors, roofs
//  3. world/route_suite.h       routes through that house: doors, stairs, obstacles, and goals that cannot be reached
//  4. world/scenegraph_suite.h  an animation and a mesh written to a stream, read back, evaluated and blended
//
// Where a value can be worked out by hand it is written plainly. The rest record what our verified code answered when
// the suite was written: they say that a result changed, not which of the two is right.
#include "world/math_suite.h"

#include "world/lot_suite.h"
#include "world/route_suite.h"
#include "world/scenegraph_suite.h"

#include "game/import_slots.h"
#include "game/owned.h"
#include "gz/cEventFaces.h"
#include "gz/cRZCursor.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZRandom.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

// The globals only this program's share of the sources reaches (as lot_route.cpp's).
TS2_OWNED_STATIC(void *, 10f51c8){};          // the language service, as the string sets keep it
TS2_OWNED_STATIC(uint32_t, 10cadd8)[0x11]{};  // the event system's connection manager ...
TS2_OWNED_STATIC(int, 10cae1c){};             // ... and whether it is built
TS2_OWNED_STATIC(ifaces::cIGZGraphicSystem *, 10f51a4){};
TS2_OWNED_STATIC(rz::cRZFastFixedAllocator2<0x54>, 105f82c){}; // cGZBuffer's pool
TS2_OWNED_STATIC(void *, 10cc290){};          // GetCachedSingletonC's cache: the simulation system
TS2_OWNED_STATIC(void *, d9a204) = reinterpret_cast<void *>(::GetFileAttributesA);

// The empty event's vtable (gz/cEventFaces.h): our own face's, named in an array so that it is emitted in this program.
#pragma comment(linker, "/alternatename:_ts2_rva_d9ca78=??_7cNullEvent@rzface@@6B@")
extern "C" const void *const ts2_golden_event_vtables[] = {nGZEvent::OwnNullEventVTable()};

namespace {

bool MakeClass(uint32_t classId, uint32_t iid, void **ppv)
{
    return GetCOMDirector()->GetClassObject(classId, iid, ppv);
}

// The route search and the roof tiles draw random numbers from generators seeded from the clock: fixed here.
uint32_t FixedClockSeed(int, uint32_t) { return lotroute::kClockSeed; }

bool RunSuites(golden::Report &report)
{
    golden::MathSuite(report).Run();

    const lotworld::ClassMaker makeClass = &MakeClass;
    lotroute::RoutedObjects objects;
    golden::SyntheticLot lot(makeClass, objects);
    const lotworld::FrameworkGlobals globals(lot.GetFramework());
    gRZRandomClockSeedOverride = &FixedClockSeed;
    lotworld::RegisterClasses(lotworld::WorldClasses());
    lotworld::RegisterClasses(lotroute::RoutingClasses());
    lotworld::RegisterClasses(golden::SceneGraphClasses());
    if (!lot.Start() || !lot.AddService(new lotroute::SimulationRandom)) {
        std::fprintf(stderr, "golden_world: the lot's services did not start\n");
        return false;
    }
    golden::LotSuite(report, lot).Run();
    golden::RoutingSuite(report, lot, objects, makeClass).Run();
    golden::SceneGraphSuite(report).Run();
    if (lot.Shutdown()) return true;
    std::fprintf(stderr, "golden_world: a service did not stop\n");
    return false;
}

} // namespace

int main(int argc, char **argv)
{
    const bool breakExpectations = argc == 2 && std::strcmp(argv[1], "--break-expectations") == 0;
    if (argc != 1 && !breakExpectations) {
        std::fprintf(stderr, "usage: golden_world [--break-expectations]\n");
        return 2;
    }
    golden::Report report(breakExpectations);
    const bool finished = RunSuites(report);
    std::printf("golden_world: %u checks, %u failed\n", unsigned(report.Checks()), unsigned(report.Failures()));
    return finished && report.Failures() == 0 ? 0 : 1;
}
