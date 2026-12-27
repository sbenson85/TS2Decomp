// golden_sim_careers_social: regression tests of the simulation behind careers and school (ages, career objects,
// influence and reward points), skills and learned behaviours, the aspiration meter, relationship levels, and the
// records these are saved in.
//
//   golden_sim_careers_social      every test, on synthetic inputs; needs no game
//
// What the game keeps in its content rather than in its code (career level tables, shift times, pay, chance cards,
// relationship decay, gossip, chemistry scores) is not covered: the engine has no code of its own for it.
// The exit code is 0 when every test passes, 1 when one fails, 2 for wrong arguments. Every run writes the same.
// Built from our sources with no game image: the build (tools/noimage.py --check) keeps the exe only when no live code
// reaches an image address.
#include "sim_careers_social/areas.h"

#include "game/owned.h"

#include <cstdio>
#include <exception>

// Statics of the engine that this program's code reaches and standalone/owned_statics.cpp does not have.
TS2_OWNED_STATIC(void *, 10cc290){}; // the sim service's cache
TS2_OWNED_STATIC(void *, 10f51c8){}; // the language service's, for the classes that name things

namespace golden {
namespace {

// What a test threw: the engine's own errors are plain numbers (SimAntics throws a short).
void Run(const TestCase &testCase, Test &test)
{
    try {
        testCase.run(test);
    } catch (const std::exception &error) {
        test.Fail(std::string("threw: ") + error.what());
    } catch (int16_t code) {
        test.Fail("threw the engine's error " + std::to_string(code));
    } catch (...) {
        test.Fail("threw something that is no std::exception");
    }
}

int RunAll(const std::vector<Area> &areas)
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
    std::printf("golden_sim_careers_social: %zu of %zu tests passed (%zu checks)\n", tests - failed, tests, checks);
    return failed == 0 ? 0 : 1;
}

} // namespace
} // namespace golden

int main(int argc, char **)
{
    if (argc != 1) {
        std::fprintf(stderr, "usage: golden_sim_careers_social\n");
        return 2;
    }
    return golden::RunAll({golden::CareerTests(), golden::SkillTests(), golden::AspirationTests(),
                           golden::RelationshipTests(), golden::RecordTests()});
}
