// golden_anim_effects: regression tests of the engine's animation and particle effect code on inputs made here
// (docs/post-vanilla.md, Phase 1). Our own sources only: no game image, no game install, no window or device.
//
//   golden_anim_effects       every test; the exit code is 0 when all pass, 1 when one fails, 2 for wrong arguments
//
// Every run writes the same. The build (tools/noimage.py --check) keeps the exe only when no live code reaches an image
// address.
#include "tests/anim_effects/support.h"

#include "sg/cStringPool.h" // used by the header below

#include "world/synthetic_lot.h" // golden::Framework: the resource manager and the string pool's service

#include "gz/cIGZExceptionBase.h"

#include <cstdio>
#include <exception>
#include <string>
#include <vector>

namespace golden {
namespace {

int RunAll(const std::vector<Area> &areas)
{
    size_t tests = 0, failed = 0, checks = 0;
    for (const Area &area : areas) {
        std::printf("%s\n", area.name);
        for (const TestCase &testCase : area.tests) {
            Test test;
            try {
                testCase.run(test);
            } catch (const std::exception &error) {
                test.Fail(std::string("threw: ") + error.what());
            } catch (const cIGZExceptionBase &error) {
                test.Fail(std::string("threw an engine error: ") + error.GetText());
            } catch (...) {
                test.Fail("threw something that is no std::exception");
            }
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
    std::printf("golden_anim_effects: %zu of %zu tests passed (%zu checks)\n", tests - failed, tests, checks);
    return failed == 0 ? 0 : 1;
}

// The engine's classes are made through its COM director, which asks the framework for the registry.
bool MakeClass(uint32_t classId, uint32_t iid, void **ppv)
{
    return GetCOMDirector()->GetClassObject(classId, iid, ppv);
}

} // namespace
} // namespace golden

int main(int argc, char **)
{
    if (argc != 1) {
        std::fprintf(stderr, "usage: golden_anim_effects\n");
        return 2;
    }
    golden::Framework framework(&golden::MakeClass);
    const lotworld::FrameworkGlobals globals(framework);
    golden::RegisterAnimationClasses();
    return golden::RunAll({golden::AnimationTests(), golden::BlendingTests(), golden::TimerAndEventTests(),
                           golden::EffectDescriptionTests(), golden::ParticleTests()});
}
