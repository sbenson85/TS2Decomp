// golden_cas_sg: golden values of Create-a-Sim's data, the scene graph's resources and the image codecs, on inputs made
// here (docs/post-vanilla.md, Phase 1). Our own sources only: no game image, no game install, no window or graphics
// device.
//
//   golden_cas_sg    every test; exit code 0 when all pass, 1 when one fails
//
//  1. cas_sg/cas_suite.h       genes and what children get of them, star signs, skin entries, the catalogue and its
//  filters
//  2. cas_sg/resource_suite.h  materials, textures, resource nodes, shapes and geometry nodes written and read back
//  3. cas_sg/image_suite.h     PNG, BMP, TGA and FSH, pixel conversions, compressed blocks and mip levels
//
// cas_sg/engine.h has the little the engine's classes ask of the program around them.
#include "cas_sg/engine.h"

#include "cas_sg/cas_suite.h"
#include "cas_sg/image_suite.h"
#include "cas_sg/resource_suite.h"

#include "game/owned.h"
#include "rz/cRZRandom.h"

#include <cstdio>
#include <exception>
#include <string>
#include <vector>

// The globals only this program's share of the sources reaches; the graphics library's are
// standalone/owned_graphics.cpp's.
TS2_OWNED_STATIC(void *, 10f51c8){}; // the language service, as the string sets keep it
TS2_OWNED_STATIC(void *, 10cc290){}; // GetCachedSingletonC's cache: the simulation system
TS2_OWNED_STATIC(void *, 10faf74){}; // the skin catalogue, as the genetics keep it

namespace {

bool MakeClass(uint32_t classId, uint32_t iid, void **ppv)
{
    return GetCOMDirector()->GetClassObject(classId, iid, ppv);
}

// The generators the genetics draw from are seeded from the clock: fixed here.
uint32_t FixedClockSeed(int, uint32_t) { return 20261227; }

// What a test threw: the engine's own errors are plain numbers or texts.
void Run(const golden::TestCase &testCase, golden::Test &test)
{
    try {
        testCase.run(test);
    } catch (const std::exception &error) {
        test.Fail(std::string("threw: ") + error.what());
    } catch (const char *text) {
        test.Fail(std::string("threw the engine's error ") + text);
    } catch (...) {
        test.Fail("threw something that is no std::exception");
    }
}

int RunAll(const std::vector<golden::Area> &areas)
{
    size_t tests = 0, failed = 0, checks = 0;
    for (const golden::Area &area : areas) {
        std::printf("%s\n", area.name);
        for (const golden::TestCase &testCase : area.tests) {
            golden::Test test;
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
    std::printf("golden_cas_sg: %zu of %zu tests passed (%zu checks)\n", tests - failed, tests, checks);
    return failed == 0 ? 0 : 1;
}

} // namespace

int main(int argc, char **)
{
    if (argc != 1) {
        std::fprintf(stderr, "usage: golden_cas_sg\n");
        return 2;
    }
    gRZRandomClockSeedOverride = &FixedClockSeed;
    const lotworld::ClassMaker makeClass = &MakeClass;
    golden::Engine engine(makeClass);
    lotworld::RegisterClasses(golden::ResourceClasses());
    if (!engine.Start()) {
        std::fprintf(stderr, "golden_cas_sg: the engine's services did not start\n");
        return 1;
    }
    return RunAll({golden::CasTests(), golden::ResourceTests(), golden::ImageTests()});
}
