// golden_fuzz_rcol: malformed, truncated and corrupted input and failing streams through the scene graph's resource
// readers, the image codecs, the serial records, the package file and the Lua loader (docs/post-vanilla.md, Tier C).
//
//   golden_fuzz_rcol      every test, on inputs made here from fixed seeds; needs no game
//
// The exit code is 0 when every test passes, 1 when one fails, 2 for wrong arguments. Every run writes the same. A test
// that faults is reported as failed and the next one goes on.
#include "cas_sg/engine.h"
#include "world/scenegraph_suite.h" // SceneGraphClasses

#include "fuzz_rcol/areas.h"

#include "game/owned.h"
#include "sg/cBoneDataExtension.h"
#include "sg/cDataListExtension.h"
#include "sg/cDataListItem.h"
#include "sg/cTagExtension.h"
#include "sg/cTransformNode.h"

#include <cstdio>
#include <exception>
#include <string>
#include <vector>

// The globals only this program's share of the sources reaches, as golden_cas_sg defines them.
TS2_OWNED_STATIC(void *, 10f51c8){}; // the language service
TS2_OWNED_STATIC(void *, 10cc290){}; // the simulation system's cache
TS2_OWNED_STATIC(void *, 10faf74){}; // the skin catalogue

namespace {

bool MakeClass(uint32_t classId, uint32_t iid, void **ppv) { return GetCOMDirector()->GetClassObject(classId, iid, ppv); }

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

// Apart from Run: a function with __try may hold no object that needs unwinding.
unsigned long RunGuarded(const golden::TestCase &testCase, golden::Test &test)
{
    __try {
        Run(testCase, test);
        return 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return GetExceptionCode();
    }
}

int RunAll(const std::vector<golden::Area> &areas)
{
    size_t tests = 0, failed = 0, checks = 0;
    for (const golden::Area &area : areas) {
        std::printf("%s\n", area.name);
        for (const golden::TestCase &testCase : area.tests) {
            golden::Test test;
            if (const unsigned long code = RunGuarded(testCase, test))
                test.Fail("faulted, exception " + std::to_string(code));
            // What a reader writes past its own blocks shows here.
            if (!HeapValidate(GetProcessHeap(), 0, nullptr)) test.Fail("the heap is damaged");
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
    std::printf("golden_fuzz_rcol: %zu of %zu tests passed (%zu checks)\n", tests - failed, tests, checks);
    return failed == 0 ? 0 : 1;
}

// The classes the resource readers make by their class id.
std::vector<lotworld::ClassEntry> Classes()
{
    using lotworld::Factory;
    using namespace nGZSceneGraph;
    std::vector<lotworld::ClassEntry> classes = golden::SceneGraphClasses();
    constexpr uint32_t kTransformNode = 0x65246462;
    classes.push_back({kTransformNode, reinterpret_cast<Factory>(&cTransformNode::Create)});
    classes.push_back({cDataListExtension::kClassId, reinterpret_cast<Factory>(&cDataListExtension::Create)});
    classes.push_back({cDataListItem::kClassId, reinterpret_cast<Factory>(&cDataListItem::Create)});
    classes.push_back({cTagExtension::kClassId, reinterpret_cast<Factory>(&cTagExtension::Create)});
    classes.push_back({cBoneDataExtension::kClassId, reinterpret_cast<Factory>(&cBoneDataExtension::Create)});
    return classes;
}

} // namespace

int main(int argc, char **)
{
    if (argc != 1) {
        std::fprintf(stderr, "usage: golden_fuzz_rcol\n");
        return 2;
    }
    const lotworld::ClassMaker makeClass = &MakeClass;
    golden::Engine engine(makeClass);
    lotworld::RegisterClasses(Classes());
    if (!engine.Start()) {
        std::fprintf(stderr, "golden_fuzz_rcol: the engine's services did not start\n");
        return 1;
    }
    return RunAll({golden::ResourceFuzz(), golden::ImageFuzz(), golden::StreamFuzz(), golden::PackageStreamFuzz(),
                   golden::LuaChunkFuzz()});
}
