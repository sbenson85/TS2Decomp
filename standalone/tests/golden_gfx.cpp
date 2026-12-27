// golden_gfx: regression tests of the engine's graphics code that runs without a graphics device (docs/post-vanilla.md,
// Phase 1): rotations, effect transforms and curves, noise and camera smoothing; the sun's height map, lighting scripts
// and light settings; pixel formats, conversions, mip levels and compressed blocks; the software buffer with its shapes
// and regions; and the command line, command parser and typed option parser.
//
//   golden_gfx       every test on synthetic inputs; needs no game, no Direct3D device and no window
//
// The exit code is 0 when every test passes, 1 when one fails, 2 for wrong arguments. Every run writes the same.
// Built from our sources with no game image: the build (tools/noimage.py --check) keeps the exe only when no live code
// reaches an image address.
#include "tests/gfx/support.h"

#include "game/owned.h"
#include "gz/LightingColor.h"
#include "gz/LightingCommands.h"
#include "gz/cGZGraphicSystem.h"
#include "ifaces/cIGZGraphicSystem.h"
#include "std/StdInstances.h"

#include <cstdio>
#include <exception>
#include <string>
#include <vector>

// The original's static objects that only this program's code reaches (standalone/owned_statics.cpp has the common ones).
TS2_OWNED_STATIC(ifaces::cIGZGraphicSystem *, 10f51a4){};      // no graphics system: buffers live in memory only
TS2_OWNED_STATIC(rz::cRZFastFixedAllocator2<0x54>, 105f82c){}; // cGZBuffer's pool
// The lighting script's white and black, its light and modifier names, and its commands' help texts (own texts).
TS2_OWNED_STATIC(LightingColor, 1079104){{1.0f, 1.0f, 1.0f}};
TS2_OWNED_STATIC(LightingColor, 10fb040){};
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10fb00c){};
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10fb018){};
TS2_OWNED_STATIC(const char, e84440)[] = "lighting switches";
TS2_OWNED_STATIC(const char, e84460)[] = "-debugPortals, -edith, -optimize";
TS2_OWNED_STATIC(const char, e8456c)[] = "colour of rooms without light";
TS2_OWNED_STATIC(const char, e84598)[] = "colour [scale] -threshold";
TS2_OWNED_STATIC(const char, e8481c)[] = "colour, near, far";
TS2_OWNED_STATIC(const char, e8487c)[] = "id -strength -tint";
TS2_OWNED_STATIC(const char, e84900)[] = "time in, time out";

namespace golden {
namespace {

// The two name tables, which the original's start-up code fills. A NameValueTable sorts the names as a lookup needs them.
void FillNames(nGZCommandParser::EnumTable &names, const NameValueEntry *entries)
{
    NameValueTable sorted;
    sorted.Construct(entries);
    for (const NameValueTable::Entry &entry : sorted.mEntries)
        names.entries.push_back({entry.first, static_cast<int32_t>(entry.second)});
}
void FillLightingNames()
{
    static const NameValueEntry kLights[] = {{"sun", 0},      {"sky", 1},      {"fill1", 2},    {"fill2", 3},
                                             {"simFill1", 4}, {"simFill2", 5}, {"simFill3", 6}, {nullptr, 0}};
    static const NameValueEntry kModifiers[] = {
        {"insidePortals", 0},       {"outsidePortals", 1}, {"insidePortalSpills", 2},
        {"outsidePortalSpills", 3}, {"insideObjects", 4},  {"outsideObjects", 5},     {nullptr, 0}};
    FillNames(ts2_rva_10fb00c, kLights);
    FillNames(ts2_rva_10fb018, kModifiers);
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
    std::printf("golden_gfx: %zu of %zu tests passed (%zu checks)\n", tests - failed, tests, checks);
    return failed == 0 ? 0 : 1;
}

} // namespace
} // namespace golden

int main(int argc, char **)
{
    if (argc != 1) {
        std::fprintf(stderr, "usage: golden_gfx\n");
        return 2;
    }
    golden::FillLightingNames();
    return golden::RunAll({golden::GraphicsMathTests(), golden::LightingTests(), golden::PixelTests(),
                           golden::CanvasTests(), golden::ParserTests()});
}
