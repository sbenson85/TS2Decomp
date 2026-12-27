// golden_core: regression tests of the engine's core classes (docs/post-vanilla.md, Phase 1): strings, .ini and XML
// files, compression and packages, random numbers and variants, Lua, and the SimAntics interpreter.
//
//   golden_core                     every test on synthetic inputs; needs no game
//   golden_core --game-dir <dir>    also tests that read an installed game; <dir> holds TSData, or Base/TSData
//
// The exit code is 0 when every test passes, 1 when one fails, 2 for wrong arguments. Every run writes the same.
// Built from our sources with no game image: the build (tools/noimage.py --check) keeps the exe only when no live code
// reaches an image address.
#include "core/harness.h"

#include <windows.h>

#include <cstdio>
#include <cstring>
#include <exception>
#include <fstream>
#include <iterator>
#include <system_error>

namespace golden {

uint32_t Crc32(const void *data, size_t size)
{
    const auto *bytes = static_cast<const uint8_t *>(data);
    uint32_t crc = 0xffffffffu;
    for (size_t i = 0; i < size; ++i) {
        crc ^= bytes[i];
        for (int bit = 0; bit < 8; ++bit) crc = (crc >> 1) ^ ((crc & 1) ? 0xedb88320u : 0u);
    }
    return ~crc;
}

std::string Hex(uint32_t value)
{
    char text[16];
    std::snprintf(text, sizeof text, "0x%08x", static_cast<unsigned>(value));
    return text;
}

std::vector<uint8_t> NoiseBytes(uint32_t seed, size_t count)
{
    std::vector<uint8_t> bytes(count);
    uint32_t state = seed;
    for (uint8_t &byte : bytes) {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        byte = static_cast<uint8_t>(state >> 24);
    }
    return bytes;
}

TemporaryFile::TemporaryFile(const char *extension)
{
    static unsigned count = 0;
    const std::string name =
        "golden_core_" + std::to_string(GetCurrentProcessId()) + "_" + std::to_string(count++) + extension;
    mPath = std::filesystem::temp_directory_path() / name;
}

TemporaryFile::~TemporaryFile()
{
    std::error_code ignored;
    std::filesystem::remove(mPath, ignored);
}

std::vector<uint8_t> TemporaryFile::Read() const
{
    std::ifstream file(mPath, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

void TemporaryFile::Write(const std::string &text) const
{
    std::ofstream(mPath, std::ios::binary) << text;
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
    std::printf("golden_core: %zu of %zu tests passed (%zu checks)\n", tests - failed, tests, checks);
    return failed == 0 ? 0 : 1;
}

} // namespace

} // namespace golden

int main(int argc, char **argv)
{
    const bool withGame = argc == 3 && std::strcmp(argv[1], "--game-dir") == 0;
    if (argc != 1 && !withGame) {
        std::fprintf(stderr, "usage: golden_core [--game-dir <folder that holds TSData>]\n");
        return 2;
    }

    std::vector<golden::Area> areas = {golden::TextTests(), golden::StorageTests(), golden::ValueTests(),
                                       golden::LuaTests(), golden::SimAnticsTests()};
    if (withGame) areas.push_back(golden::GameFilesTests(argv[2]));
    return golden::RunAll(areas);
}
