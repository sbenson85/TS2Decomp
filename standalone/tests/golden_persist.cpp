// golden_persist: regression tests of what the engine keeps in files and reads from text (docs/post-vanilla.md, Phase 1):
// packages, directories of loose files, property sets, change records, paths and numbers, files, and the script
// interpreter's C interface.
//
//   golden_persist      every test, on synthetic inputs; needs no game
//
// The exit code is 0 when every test passes, 1 when one fails, 2 for wrong arguments. Every run writes the same. Files are
// made in folders of the tests' own below the system's temporary folder, which are removed again.
// Built from our sources with no game image: the build (tools/noimage.py --check) keeps the exe only when no live code
// reaches an image address.
#include "persist/fixtures.h"

#include <windows.h>

#include <algorithm>
#include <cstdio>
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

} // namespace golden

namespace golden::persist {

namespace {

std::string FolderPrefix() { return "golden_persist_" + std::to_string(GetCurrentProcessId()) + "_"; }

} // namespace

Bytes RepeatedText(size_t count)
{
    const std::string line = "a line that comes again and again; ";
    Bytes bytes(count);
    for (size_t i = 0; i < count; ++i) bytes[i] = static_cast<uint8_t>(line[i % line.size()]);
    return bytes;
}

TemporaryFolder::TemporaryFolder()
{
    static unsigned count = 0;
    mPath = std::filesystem::temp_directory_path() / (FolderPrefix() + std::to_string(count++));
    std::filesystem::remove_all(mPath);
    std::filesystem::create_directories(mPath);
}

TemporaryFolder::~TemporaryFolder()
{
    std::error_code ignored;
    std::filesystem::remove_all(mPath, ignored);
}

std::string TemporaryFolder::Files() const
{
    std::vector<std::string> names;
    for (const auto &entry : std::filesystem::directory_iterator(mPath)) names.push_back(entry.path().filename().string());
    std::sort(names.begin(), names.end());
    std::string all;
    for (const std::string &name : names) all += (all.empty() ? "" : " ") + name;
    return all;
}

uint32_t TemporaryFolder::FileSize(const char *name) const
{
    std::error_code ignored;
    return static_cast<uint32_t>(std::filesystem::file_size(mPath / name, ignored));
}

Bytes TemporaryFolder::Read(const char *name) const
{
    std::ifstream file(mPath / name, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

void TemporaryFolder::Write(const char *name, const Bytes &bytes) const
{
    std::ofstream(mPath / name, std::ios::binary)
        .write(reinterpret_cast<const char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
}

} // namespace golden::persist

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

// The folders of this process that are still there.
size_t FoldersLeft()
{
    size_t left = 0;
    const std::string prefix = persist::FolderPrefix();
    for (const auto &entry : std::filesystem::directory_iterator(std::filesystem::temp_directory_path()))
        left += entry.path().filename().string().starts_with(prefix);
    return left;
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
    const size_t left = FoldersLeft();
    if (left != 0) std::printf("golden_persist: %zu temporary folders are left\n", left);
    std::printf("golden_persist: %zu of %zu tests passed (%zu checks)\n", tests - failed, tests, checks);
    return failed == 0 && left == 0 ? 0 : 1;
}

} // namespace
} // namespace golden

int main(int argc, char **)
{
    if (argc != 1) {
        std::fprintf(stderr, "usage: golden_persist\n");
        return 2;
    }
    return golden::RunAll({golden::PackageTests(), golden::RecordTests(), golden::SegmentTests(), golden::PropertyTests(),
                           golden::ParsingTests(), golden::FileTests(), golden::ScriptInterfaceTests()});
}
