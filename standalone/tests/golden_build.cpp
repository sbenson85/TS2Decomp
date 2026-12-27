// golden_build: regression tests of building a lot (docs/post-vanilla.md, Phase 1): the outlines the wall and deck
// tools draw; which walls, fences, gates, floors and slopes the rules allow, and why not; the rooms that walls,
// diagonals and openings make; flights of stairs; decks, foundations and pools; roofs and the auto roof's plan; undo
// records and what they cost; and a lot with all of it saved and loaded again.
//
//   golden_build     every test, on lots built here; needs no game, no Direct3D device and no window
//
// The exit code is 0 when every test passes, 1 when one fails, 2 for wrong arguments. Every run writes the same.
// Built from our sources with no game image: the build (tools/noimage.py --check) keeps the exe only when no live code
// reaches an image address.
#include "tests/build_lot/lot.h"

#include "game/import_slots.h"
#include "game/owned.h"
#include "gz/cEventFaces.h"
#include "gz/cIGZExceptionBase.h"
#include "gz/cRZCursor.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZRandom.h"
#include "ts/cTSUserToolUndoableCurvedPool.h"
#include "ts/cTSUserToolUndoableDeckFoundation.h"
#include "ts/cTSUserToolUndoableFloorElevation.h"
#include "ts/cTSUserToolUndoableFloorPattern.h"
#include "ts/cTSUserToolUndoableFloorVisibility.h"
#include "ts/cTSUserToolUndoableObject.h"
#include "ts/cTSUserToolUndoablePool.h"
#include "ts/cTSUserToolUndoableRoof.h"
#include "ts/cTSUserToolUndoableWall.h"

#include <cstdio>
#include <exception>
#include <string>
#include <vector>

// The original's static objects that only this program's code reaches (standalone/owned_statics.cpp has the common
// ones).
TS2_OWNED_STATIC(void *, 10f51c8){};          // the language service, as the string sets keep it
TS2_OWNED_STATIC(uint32_t, 10cadd8)[0x11]{};  // the event system's connection manager ...
TS2_OWNED_STATIC(int, 10cae1c){};             // ... and whether it is built
TS2_OWNED_STATIC(ifaces::cIGZGraphicSystem *, 10f51a4){};
TS2_OWNED_STATIC(rz::cRZFastFixedAllocator2<0x54>, 105f82c){}; // cGZBuffer's pool
TS2_OWNED_STATIC(void *, 10cc290){};                           // GetCachedSingletonC's cache: the simulation system
TS2_OWNED_STATIC(void *, 10f51b4){};                           // the sound renderer: none, so undoing is silent
TS2_OWNED_STATIC(void *, d9a204) = reinterpret_cast<void *>(::GetFileAttributesA);

// The empty event's vtable (gz/cEventFaces.h): our own face's, named in an array so that it is emitted in this program.
#pragma comment(linker, "/alternatename:_ts2_rva_d9ca78=??_7cNullEvent@rzface@@6B@")
extern "C" const void *const ts2_golden_event_vtables[] = {nGZEvent::OwnNullEventVTable()};

namespace golden {
namespace {

bool MakeClass(uint32_t classId, uint32_t iid, void **ppv)
{
    return GetCOMDirector()->GetClassObject(classId, iid, ppv);
}

// Random numbers (which way round a plain roof tile lies) come from generators seeded from the clock: fixed here.
uint32_t FixedClockSeed(int, uint32_t) { return 0x2f6e2b1; }

template <class Record> lotworld::ClassEntry EntryOf()
{
    return {Record::kClassId, reinterpret_cast<lotworld::Factory>(&Record::Create)};
}

std::vector<lotworld::ClassEntry> UndoRecordClasses()
{
    return {EntryOf<cTSUserToolUndoableWall>(),         EntryOf<cTSUserToolUndoableFloorElevation>(),
            EntryOf<cTSUserToolUndoableFloorPattern>(), EntryOf<cTSUserToolUndoableFloorVisibility>(),
            EntryOf<cTSUserToolUndoableDeckFoundation>(), EntryOf<cTSUserToolUndoableRoof>(),
            EntryOf<cTSUserToolUndoablePool>(),         EntryOf<cTSUserToolUndoableCurvedPool>(),
            EntryOf<cTSUserToolUndoableObject>()};
}

void Run(const TestCase &testCase, Test &test)
{
    try {
        testCase.run(test);
    } catch (const std::exception &error) {
        test.Fail(std::string("threw: ") + error.what());
    } catch (const cIGZExceptionBase &error) {
        test.Fail(std::string("threw an engine error: ") + error.GetText());
    } catch (...) {
        test.Fail("threw something that is no std::exception");
    }
}

bool RunAll(const std::vector<Area> &areas)
{
    size_t tests = 0, failed = 0, checks = 0;
    for (const Area &area : areas) {
        std::printf("%s\n", area.name);
        for (const TestCase &testCase : area.tests) {
            Test test;
            Run(testCase, test);
            // A test that compares nothing has not tested anything.
            if (test.Checks() == 0) test.Fail("made no check");
            const bool passed = test.Failures().empty();
            std::printf("  [%s] %s (%zu checks)\n", passed ? "PASS" : "FAIL", testCase.name, test.Checks());
            for (const std::string &failure : test.Failures()) std::printf("         %s\n", failure.c_str());
            std::fflush(stdout);
            ++tests;
            failed += !passed;
            checks += test.Checks();
        }
    }
    std::printf("golden_build: %zu of %zu tests passed (%zu checks)\n", tests - failed, tests, checks);
    return failed == 0;
}

int Main()
{
    const lotworld::ClassMaker makeClass = &MakeClass;
    lotstandins::ObjectTable objects; // no lot here has an object
    build::Lot lot(makeClass, objects);
    const lotworld::FrameworkGlobals globals(lot.GetFramework());
    gRZRandomClockSeedOverride = &FixedClockSeed;
    lotworld::RegisterClasses(lotworld::WorldClasses());
    lotworld::RegisterClasses(UndoRecordClasses());
    if (!lot.Start()) {
        std::fprintf(stderr, "golden_build: the lot's services did not start\n");
        return 1;
    }
    build::SetProgramsLot(&lot);
    const bool passed = RunAll({ShapeTests(), WallRuleTests(), FloorRuleTests(), RoomTests(), StairsTests(),
                                DeckAndPoolTests(), RoofTests(), UndoTests(), SavingTests()});
    if (!lot.Shutdown()) {
        std::fprintf(stderr, "golden_build: a service did not stop\n");
        return 1;
    }
    return passed ? 0 : 1;
}

} // namespace
} // namespace golden

int main(int argc, char **)
{
    if (argc != 1) {
        std::fprintf(stderr, "usage: golden_build\n");
        return 2;
    }
    return golden::Main();
}
