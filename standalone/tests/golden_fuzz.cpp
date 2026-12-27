// golden_fuzz: malformed, truncated, corrupted and oversized input, and failing streams, through the engine's parsers,
// decoders and serializers (docs/post-vanilla.md, Tier C).
//
//   golden_fuzz      every test, on synthetic inputs from fixed seeds; needs no game
//
// The exit code is 0 when every test passes, 1 when one fails, 2 for wrong arguments. Every run writes the same. A test
// that faults is reported as failed and the next one goes on.
#include "fuzz/fuzz.h"
#include "ui/runtime.h"

#include "game/import_slots.h"
#include "game/owned.h"
#include "gz/cGZBuffer.h"
#include "gz/cGZExpatXmlParser.h"
#include "gz/cGZXmlWriter.h"
#include "rz/RZCOMDllDirectorShape.h"
#include "rz/StaticGetters.h"
#include "gz/cGZGraphicSystem.h"
#include "ifaces/cIGZGraphicSystem.h"

#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <exception>
#include <fstream>
#include <iterator>
#include <system_error>

// The original's static objects and import cells that only the UI scripts' runtime reaches, as golden_ui defines them.
TS2_OWNED_STATIC(ifaces::cIGZGraphicSystem *, 10f51a4){};
TS2_OWNED_STATIC(void *, 10f51b4){};
TS2_OWNED_STATIC(void *, 10f51c8){}; // the language service
TS2_OWNED_STATIC(void *, 10faf68){};
TS2_OWNED_STATIC(rz::cRZFastFixedAllocator2<0x54>, 105f82c){}; // cGZBuffer's pool
TS2_OWNED_STATIC(void *, d9a0a8) = reinterpret_cast<void *>(::DeleteObject);
TS2_OWNED_STATIC(void *, d9a120) = reinterpret_cast<void *>(::FreeLibrary);
TS2_OWNED_STATIC(void *, d9a124) = reinterpret_cast<void *>(::GetProcAddress);
TS2_OWNED_STATIC(void *, d9a128) = reinterpret_cast<void *>(::LoadLibraryA);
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

namespace golden::fuzz {

namespace {

std::string TempPrefix() { return "golden_fuzz_" + std::to_string(GetCurrentProcessId()) + "_"; }

} // namespace

Guarded::Guarded(const Bytes &bytes, bool atStart) : mSize(static_cast<uint32_t>(bytes.size()))
{
    SYSTEM_INFO system;
    GetSystemInfo(&system);
    const size_t page = system.dwPageSize;
    const size_t used = (bytes.size() + page - 1) / page * page;
    constexpr size_t lead = 0x30000;
    mBase = static_cast<uint8_t *>(VirtualAlloc(nullptr, lead + used + page, MEM_RESERVE, PAGE_NOACCESS));
    if (!mBase || (used && !VirtualAlloc(mBase + lead, used, MEM_COMMIT, PAGE_READWRITE))) std::abort();
    mData = mBase + lead + (atStart ? 0 : used - bytes.size());
    if (!bytes.empty()) std::memcpy(mData, bytes.data(), bytes.size());
}

Guarded::~Guarded() { VirtualFree(mBase, 0, MEM_RELEASE); }

TempFile::TempFile(const char *extension)
{
    static unsigned count = 0;
    mPath = std::filesystem::temp_directory_path() / (TempPrefix() + std::to_string(count++) + extension);
    std::filesystem::remove(mPath);
}

TempFile::~TempFile()
{
    std::error_code ignored;
    std::filesystem::remove(mPath, ignored);
}

Bytes TempFile::Read() const
{
    std::ifstream file(mPath, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

void TempFile::Write(const Bytes &bytes) const
{
    std::ofstream(mPath, std::ios::binary | std::ios::trunc)
        .write(reinterpret_cast<const char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
}

size_t TempFilesLeft()
{
    size_t left = 0;
    const std::string prefix = TempPrefix();
    for (const auto &entry : std::filesystem::directory_iterator(std::filesystem::temp_directory_path()))
        left += entry.path().filename().string().starts_with(prefix);
    return left;
}

} // namespace golden::fuzz

namespace golden {
namespace {

void *__cdecl MakeXmlWriter() { return static_cast<cIGZUnknown *>(static_cast<cIGZXmlBufferWriter *>(cGZXmlWriterAdapters::CreateBufferWriter())); }
void *__cdecl MakeXmlParser() { return static_cast<cIGZUnknown *>(cGZExpatXmlParserAdapters::Create()); }

void RegisterXmlClasses()
{
    constexpr uint32_t kXmlWriterClass = 0xed50b6acu;
    GetCOMDirector()->AddCls(kXmlWriterClass, reinterpret_cast<void *>(&MakeXmlWriter));
    GetCOMDirector()->AddCls(cGZExpatXmlParser::kClassId, reinterpret_cast<void *>(&MakeXmlParser));
}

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

// Apart from Run: a function with __try may hold no object that needs unwinding.
unsigned long RunGuarded(const TestCase &testCase, Test &test)
{
    __try {
        Run(testCase, test);
        return 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return GetExceptionCode();
    }
}

int RunAll(const std::vector<Area> &areas)
{
    size_t tests = 0, failed = 0, checks = 0;
    for (const Area &area : areas) {
        std::printf("%s\n", area.name);
        for (const TestCase &testCase : area.tests) {
            Test test;
            if (const unsigned long code = RunGuarded(testCase, test))
                test.Fail("faulted, exception " + std::to_string(code));
            // What a parser writes past its own blocks shows here.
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
    const size_t left = fuzz::TempFilesLeft();
    if (left != 0) std::printf("golden_fuzz: %zu temporary files are left\n", left);
    std::printf("golden_fuzz: %zu of %zu tests passed (%zu checks)\n", tests - failed, tests, checks);
    return failed == 0 && left == 0 ? 0 : 1;
}

} // namespace
} // namespace golden

int main(int argc, char **)
{
    if (argc != 1) {
        std::fprintf(stderr, "usage: golden_fuzz\n");
        return 2;
    }
    // golden_ui's runtime serves the whole run (its registry is the one the engine's COM director keeps), with the XML
    // writer and parser added that property sets ask for.
    std::string error;
    if (!golden::ui::Start(&error)) {
        std::printf("golden_fuzz: the engine's services do not start: %s\n", error.c_str());
        return 1;
    }
    golden::RegisterXmlClasses();
    const int result = golden::RunAll({golden::ScriptFuzz(), golden::CompressionFuzz(), golden::PackageFuzz(),
                                       golden::TextFuzz(), golden::MediaFuzz(), golden::FormatFuzz()});
    golden::ui::Stop();
    return result;
}
