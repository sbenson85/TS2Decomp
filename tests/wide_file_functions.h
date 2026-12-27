#pragma once
// The game's six cells of wide file functions (0x10cb5e0..0x10cb5f4), which it fills when it starts. A test whose file code
// runs in the sandbox puts the sandbox's functions there: for its scope only. Left behind, they send a later test's empty or
// made-up path to the sandbox's CreateFileW, which stops it (audio_hit_ini failed in that way, by the order of the tests).
#include "difftest.h"
#include "game/game.h"

#include <cstddef>
#include <cstdint>
#include <iterator>

namespace testhelp {

// Holds the cells and gives them back what they had, however the scope is left.
class ScopedWideFileFunctions {
public:
    explicit ScopedWideFileFunctions(bool wide = true)
    {
        for (size_t i = 0; i < std::size(kNames); ++i) saved_[i] = Cells()[i];
        Set(wide);
    }
    ~ScopedWideFileFunctions()
    {
        for (size_t i = 0; i < std::size(kNames); ++i) Cells()[i] = saved_[i];
    }
    ScopedWideFileFunctions(const ScopedWideFileFunctions &) = delete;
    ScopedWideFileFunctions &operator=(const ScopedWideFileFunctions &) = delete;

    // The sandbox's wide functions, or none (the game then takes its ANSI path).
    void Set(bool wide)
    {
        for (size_t i = 0; i < std::size(kNames); ++i) Cells()[i] = wide ? difftest::SandboxFunction(kNames[i]) : nullptr;
    }

private:
    static constexpr const char *kNames[] = {"CreateFileW",    "CopyFileW",   "MoveFileExW",
                                             "FindFirstFileW", "DeleteFileW", "GetFileAttributesW"};
    static void **Cells() { return GameAddress<void *>(0x10cb5e0); }

    void *saved_[std::size(kNames)];
};

} // namespace testhelp
