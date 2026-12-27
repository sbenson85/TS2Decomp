// golden_ui: regression tests of the engine's user interface classes (docs/post-vanilla.md, Phase 1): the window tree and
// its geometry, hit-testing, focus, capture and messages, UI scripts, the controls, and the helpers that cut texts and
// tile pixels.
//
//   golden_ui        every test on synthetic inputs; needs no game, and shows nothing on the screen
//
// The exit code is 0 when every test passes, 1 when one fails, 2 for wrong arguments. Every run writes the same.
// Built from our sources with no game image: the build (tools/noimage.py --check) keeps the exe only when no live code
// reaches an image address.
#include "ui/runtime.h"

#include "game/import_slots.h"
#include "game/owned.h"
#include "gz/cGZBuffer.h"
#include "gz/cGZGraphicSystem.h"
#include "ifaces/cIGZGraphicSystem.h"

#include <windows.h>

#include <cstdio>
#include <exception>
#include <string>
#include <vector>

// The original's static objects that only this program's code reaches (standalone/owned_statics.cpp has the common ones),
// and the import cells of its services, filled with the functions the original's loader puts there.
TS2_OWNED_STATIC(ifaces::cIGZGraphicSystem *, 10f51a4){};
TS2_OWNED_STATIC(void *, 10f51b4){};
TS2_OWNED_STATIC(void *, 10f51c8){}; // the language service
TS2_OWNED_STATIC(void *, 10faf68){};
TS2_OWNED_STATIC(rz::cRZFastFixedAllocator2<0x54>, 105f82c){}; // cGZBuffer's pool
TS2_OWNED_STATIC(void *, d9a0a8) = reinterpret_cast<void *>(::DeleteObject);
TS2_OWNED_STATIC(void *, d9a144) = reinterpret_cast<void *>(::Sleep);
TS2_OWNED_STATIC(void *, d9a4a4) = reinterpret_cast<void *>(::GetSystemMetrics);
TS2_OWNED_STATIC(void *, d9a514) = reinterpret_cast<void *>(::ReleaseDC);
TS2_OWNED_STATIC(void *, d9a518) = reinterpret_cast<void *>(::GetDC);
TS2_OWNED_STATIC(void *, d9a548) = reinterpret_cast<void *>(::GetAsyncKeyState);
TS2_OWNED_STATIC(void *, d9a570) = reinterpret_cast<void *>(::PostMessageA);
TS2_OWNED_STATIC(void *, d9a578) = reinterpret_cast<void *>(::PeekMessageA);
TS2_OWNED_STATIC(void *, d9a57c) = reinterpret_cast<void *>(::DispatchMessageA);
TS2_OWNED_STATIC(void *, d9a580) = reinterpret_cast<void *>(::TranslateMessage);
TS2_OWNED_STATIC(void *, d9a5a4) = reinterpret_cast<void *>(::GetKeyState);
TS2_OWNED_STATIC(void *, d9a5e0) = reinterpret_cast<void *>(::ClientToScreen);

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
    if (const size_t leaked = ui::CleanUp()) test.Fail("leaked " + std::to_string(leaked) + " windows");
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
    std::printf("golden_ui: %zu of %zu tests passed (%zu checks)\n", tests - failed, tests, checks);
    return failed == 0 ? 0 : 1;
}

} // namespace
} // namespace golden

int main(int argc, char **)
{
    if (argc != 1) {
        std::fprintf(stderr, "usage: golden_ui\n");
        return 2;
    }

    std::string error;
    int exitCode = 1;
    if (golden::ui::Start(&error)) {
        exitCode = golden::RunAll({golden::WindowTests(), golden::ManagerTests(), golden::ScriptTests(),
                                   golden::ButtonTests(), golden::RangeTests(), golden::ListTests(),
                                   golden::TextEditTests(), golden::GridTests(), golden::TextAndPixelTests()});
    } else {
        std::printf("golden_ui: %s\n", error.c_str());
    }
    golden::ui::Stop();
    return exitCode;
}
