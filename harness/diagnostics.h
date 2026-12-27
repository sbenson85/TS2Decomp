#pragma once
// What a passing run doesn't say: two counts for judging the suite itself. Neither ever fails a test.
//
// Crash matches. Many tests guard each side with SEH and call it a match when both crash. That is right where the original
// does crash on the input, and worthless where the fixture is what broke both. The runner counts the hardware faults of each
// test by the side whose code they happened in, and prints how many passing tests had one on each side; TS2_FAILURE_NOTES=1
// names them. An upper bound: a fault a fixture provokes on purpose in the test's own code counts as ours.
//
// The image's data (--check-image-dirty 1, or TS2_IMAGE_DIRTY=1). The runner fails a test that leaves one of main.cpp's
// kWatchedGlobals changed; the rest of the image's writable sections nobody looks at, so what one test leaves there the next
// starts with. This says which tests leave what: a line per test, and the places most tests write at the end. Nothing is put
// back (a run with it takes the same course as one without), and much of it is harmless: the image's CRT keeps its state
// there too.
#include "image.h"

#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace diagnostics {

struct ByteRange {
    uintptr_t begin = 0, end = 0;
    bool Holds(uintptr_t address) const { return address >= begin && address < end; }
};

// ---- Crash matches ----

struct CrashTally {
    ByteRange image, own;
    volatile LONG original = 0, ours = 0; // hardware faults of the test that runs
    unsigned matches = 0, passing = 0;
};
inline CrashTally gCrashes;

inline bool IsHardwareFault(DWORD code)
{
    switch (code) {
    case EXCEPTION_ACCESS_VIOLATION:
    case EXCEPTION_IN_PAGE_ERROR:
    case EXCEPTION_ILLEGAL_INSTRUCTION:
    case EXCEPTION_PRIV_INSTRUCTION:
    case EXCEPTION_INT_DIVIDE_BY_ZERO:
    case EXCEPTION_INT_OVERFLOW:
    case EXCEPTION_ARRAY_BOUNDS_EXCEEDED:
    case EXCEPTION_DATATYPE_MISALIGNMENT:
    case EXCEPTION_STACK_OVERFLOW: return true;
    default: return false;
    }
}

// Sees every exception before the test's own handler does, on whatever stack is left: it only counts.
inline LONG CALLBACK CountFault(EXCEPTION_POINTERS *info)
{
    if (!IsHardwareFault(info->ExceptionRecord->ExceptionCode)) return EXCEPTION_CONTINUE_SEARCH;
    const auto count = [](uintptr_t address) {
        if (gCrashes.image.Holds(address)) return InterlockedIncrement(&gCrashes.original), true;
        if (gCrashes.own.Holds(address)) return InterlockedIncrement(&gCrashes.ours), true;
        return false;
    };
    if (count(reinterpret_cast<uintptr_t>(info->ExceptionRecord->ExceptionAddress))) return EXCEPTION_CONTINUE_SEARCH;
    // In a system DLL, or through a bad function pointer: the innermost caller of either side, from the stack.
    const auto *const tib = reinterpret_cast<const NT_TIB *>(NtCurrentTeb());
    const auto base = reinterpret_cast<uintptr_t>(tib->StackBase), limit = reinterpret_cast<uintptr_t>(tib->StackLimit);
    uintptr_t at = info->ContextRecord->Esp & ~uintptr_t(3);
    if (at < limit) return EXCEPTION_CONTINUE_SEARCH;
    for (int words = 0; words < 256 && at + 4 <= base; ++words, at += 4)
        if (count(*reinterpret_cast<const uintptr_t *>(at))) break;
    return EXCEPTION_CONTINUE_SEARCH;
}

template <class Visit> void ForEachSection(uintptr_t module, Visit visit)
{
    const auto *const nt = reinterpret_cast<const IMAGE_NT_HEADERS32 *>(module + reinterpret_cast<const IMAGE_DOS_HEADER *>(module)->e_lfanew);
    const IMAGE_SECTION_HEADER *const sections = IMAGE_FIRST_SECTION(nt);
    for (unsigned i = 0; i < nt->FileHeader.NumberOfSections; ++i) {
        const uintptr_t begin = module + sections[i].VirtualAddress;
        visit(ByteRange{begin, begin + sections[i].Misc.VirtualSize}, sections[i].Characteristics);
    }
}

inline void StartCountingCrashes(const OriginalImage &image)
{
    const auto code = [](uintptr_t module) {
        ByteRange all;
        ForEachSection(module, [&all](ByteRange section, DWORD flags) {
            if (!(flags & IMAGE_SCN_MEM_EXECUTE)) return;
            if (!all.begin) all.begin = section.begin;
            all.end = section.end;
        });
        return all;
    };
    gCrashes.image = code(image.Base());
    gCrashes.own = code(reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr)));
    AddVectoredExceptionHandler(0, &CountFault);
}

inline void BeginCrashCount() { gCrashes.original = gCrashes.ours = 0; }

// After a test. Says so in `note` when it passed with a crash on each side.
inline bool EndCrashCount(bool passed, std::string &note)
{
    if (!passed) return false;
    ++gCrashes.passing;
    if (!gCrashes.original || !gCrashes.ours) return false;
    ++gCrashes.matches;
    note = "passed with crashes on both sides (" + std::to_string(gCrashes.original) + " in the original, " +
           std::to_string(gCrashes.ours) + " in ours)";
    return true;
}

// The summary line; harness/shards.h reads the shards' and prints their sum.
constexpr const char *kCrashLine = "crash matches: %u of %u passing tests had a crash on both sides\n";
inline bool ParseCrashLine(const std::string &line, unsigned &matches, unsigned &passing)
{
    return std::sscanf(line.c_str(), "crash matches: %u of %u passing", &matches, &passing) == 2;
}

// ---- The image's writable data ----

class ImageDirt {
public:
    // Before the first test: the image's data as the runner leaves it.
    void Start(const OriginalImage &image)
    {
        mBase = image.Base();
        ForEachSection(mBase, [this](ByteRange section, DWORD flags) {
            if (!(flags & IMAGE_SCN_MEM_WRITE) || (flags & IMAGE_SCN_MEM_EXECUTE)) return;
            const auto *const live = reinterpret_cast<const uint8_t *>(section.begin);
            mSections.push_back({live, std::vector<uint8_t>(live, live + (section.end - section.begin))});
        });
    }

    // After each test, once the watched globals are back: prints what it left changed, which then counts as seen.
    void Check(const char *test)
    {
        size_t bytes = 0, places = 0;
        std::string where;
        for (Section &section : mSections)
            for (size_t page = 0; page < section.seen.size(); page += kPage) {
                const size_t size = (std::min)(kPage, section.seen.size() - page);
                uint8_t *const seen = section.seen.data() + page;
                const uint8_t *const live = section.live + page;
                if (std::memcmp(live, seen, size) == 0) continue;
                for (size_t at = 0; at < size; at += sizeof(uint32_t)) {
                    const size_t word = (std::min)(sizeof(uint32_t), size - at);
                    if (std::memcmp(live + at, seen + at, word) == 0) continue;
                    bytes += word;
                    const uint32_t rva = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(live + at) - mBase);
                    ++mTestsByWord[rva];
                    if (++places <= kNamed) {
                        char text[16];
                        std::snprintf(text, sizeof(text), " 0x%x", rva);
                        where += text;
                    }
                }
                std::memcpy(seen, live, size);
            }
        ++mTests;
        if (!places) return;
        ++mDirtyTests;
        std::printf("  image: %s left %zu bytes of the game's data changed, at%s%s\n", test, bytes, where.c_str(), places > kNamed ? " ..." : "");
    }

    void PrintSummary() const
    {
        std::printf("image: %u of %u tests left the game's data changed, %zu words in all\n", mDirtyTests, mTests, mTestsByWord.size());
        std::vector<std::pair<uint32_t, unsigned>> most(mTestsByWord.begin(), mTestsByWord.end());
        std::stable_sort(most.begin(), most.end(), [](const auto &a, const auto &b) { return a.second > b.second; });
        for (size_t i = 0; i < most.size() && i < 15; ++i) std::printf("image: 0x%x by %u tests\n", most[i].first, most[i].second);
    }

private:
    static constexpr size_t kPage = 0x1000, kNamed = 8;
    struct Section {
        const uint8_t *live;
        std::vector<uint8_t> seen;
    };
    uintptr_t mBase = 0;
    std::vector<Section> mSections;
    std::map<uint32_t, unsigned> mTestsByWord; // RVA of a word -> the tests that left it changed
    unsigned mTests = 0, mDirtyTests = 0;
};

} // namespace diagnostics
