// golden_sim: regression tests of the simulation's model (docs/post-vanilla.md, Phase 1): behavior trees run by the
// SimAntics interpreter over many ticks, family ties and households, inventories, lots, motives and data tables.
//
//   golden_sim      every test, on synthetic inputs; needs no game
//
// The exit code is 0 when every test passes, 1 when one fails, 2 for wrong arguments. Every run writes the same.
// Built from our sources with no game image: the build (tools/noimage.py --check) keeps the exe only when no live code
// reaches an image address.
#include "sim/areas.h"

#include <windows.h>

#include <cstdio>
#include <exception>
#include <system_error>

namespace golden {

std::string Hex(uint32_t value)
{
    char text[16];
    std::snprintf(text, sizeof text, "0x%08x", static_cast<unsigned>(value));
    return text;
}

TemporaryFile::TemporaryFile(const char *extension)
{
    static unsigned count = 0;
    const std::string name =
        "golden_sim_" + std::to_string(GetCurrentProcessId()) + "_" + std::to_string(count++) + extension;
    mPath = std::filesystem::temp_directory_path() / name;
}

TemporaryFile::~TemporaryFile()
{
    std::error_code ignored;
    std::filesystem::remove(mPath, ignored);
}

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
    std::printf("golden_sim: %zu of %zu tests passed (%zu checks)\n", tests - failed, tests, checks);
    return failed == 0 ? 0 : 1;
}

} // namespace

} // namespace golden

int main(int argc, char **)
{
    if (argc != 1) {
        std::fprintf(stderr, "usage: golden_sim\n");
        return 2;
    }
    return golden::RunAll({golden::ExecutionTests(), golden::TreeTests(), golden::FamilyTests(),
                           golden::InventoryTests(), golden::LotTests(), golden::PersonTests()});
}
