// golden_network_rz: regression tests (docs/post-vanilla.md, Phase 1) of HTTP, URL and cookie text, messages and message
// servers, strings and text conversion, and dates, timers, the registry, the command line and the UI script parser.
//
//   golden_network_rz      every test, on synthetic inputs; needs no game, network or Windows registry
//
// The exit code is 0 when every test passes, 1 when one fails, 2 for wrong arguments. Every run writes the same and
// leaves no file behind. The C runtime's time zone is set to UTC, so that no date depends on the machine's.
// Built from our sources with no game image: the build (tools/noimage.py --check) keeps the exe only when no live code
// reaches an image address.
#include "network_rz/areas.h"

#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <exception>

namespace golden {
namespace {

void Run(const TestCase &testCase, Test &test)
{
    try {
        testCase.run(test);
    } catch (const std::exception &error) {
        test.Fail(std::string("threw: ") + error.what());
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
    std::printf("golden_network_rz: %zu of %zu tests passed (%zu checks)\n", tests - failed, tests, checks);
    return failed == 0 ? 0 : 1;
}

} // namespace
} // namespace golden

int main(int argc, char **)
{
    if (argc != 1) {
        std::fprintf(stderr, "usage: golden_network_rz\n");
        return 2;
    }
    _putenv_s("TZ", "UTC0");
    _tzset();
    return golden::RunAll({golden::HttpTests(), golden::MessageTests(), golden::StringTests(), golden::SystemTests()});
}
