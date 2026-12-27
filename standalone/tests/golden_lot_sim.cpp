// golden_lot_sim: regression tests of the deeper gameplay simulation (docs/post-vanilla.md, Phase 1): motives and how
// interactions score against them, interactions and their order, wants, fears and memories, weather, businesses,
// shopping and badge tokens and attraction, over many ticks and across save records.
//
//   golden_lot_sim      every test, on synthetic inputs; needs no game
//
// The exit code is 0 when every test passes, 1 when one fails, 2 for wrong arguments. Every run writes the same.
// Built from our sources with no game image: the build (tools/noimage.py --check) keeps the exe only when no live code
// reaches an image address.
#include "lot_sim/areas.h"

#include <cstdio>
#include <exception>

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
    std::printf("golden_lot_sim: %zu of %zu tests passed (%zu checks)\n", tests - failed, tests, checks);
    return failed == 0 ? 0 : 1;
}

} // namespace
} // namespace golden

int main(int argc, char **)
{
    if (argc != 1) {
        std::fprintf(stderr, "usage: golden_lot_sim\n");
        return 2;
    }
    return golden::RunAll({golden::AutonomyTests(), golden::InteractionTests(), golden::WantTests(),
                           golden::WeatherTests(), golden::BusinessTests(), golden::SocialTests()});
}
