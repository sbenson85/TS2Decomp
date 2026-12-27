#pragma once
// A sampling profiler for the host (TS2HOST_PROFILE, host/profile.cpp; tools/profile.py reads its file; docs/coverage.md
// "Where the time goes"). A diagnostic: off unless armed, and nothing of it runs in a run that doesn't arm it.
//
// A sampler thread wakes every interval and, for each sampled thread in turn: SuspendThread, GetThreadContext, a copy of
// at most kStackWords words of its stack from Esp (ReadProcessMemory on our own process, clamped to the stack's base:
// it can't fault), ResumeThread. Between the suspend and the resume it calls only system calls and touches only memory
// allocated beforehand: no heap, no CRT, no lock the suspended thread could hold (the heap's, the loader's, a stdio
// FILE's). After the resume the copy becomes a call stack (DeriveStack) and is counted in a fixed table of distinct
// stacks per phase and thread. Phases start at Mark (the host's `mark` control command). The file is rewritten every
// flush interval (a killed run keeps its data up to the last one) and once more at Finish.
//
// Win32 (x86) only, like the host. Tests: tests/host_profile.cpp.
#define NOMINMAX
#include <windows.h>

#include <cstdint>
#include <string>

namespace profiler {

constexpr uint32_t kMaxDepth = 24;     // frames kept per sample, the leaf included
constexpr uint32_t kStackWords = 256;  // words of stack copied per sample (1 KB)

// How a frame was found. The leaf is the instruction pointer. kChain: the return address of an Ebp frame (the chain of
// saved frame pointers, while each stays inside the copy and above the last). kGap: a word between two chain frames
// (or between Esp and the first) that points just after a call instruction: a function without a frame pointer called
// there, or a stale return address. kScan: the same test past the point where the chain broke (no frame pointer, or
// one that leaves the stack or goes down).
enum Method : uint8_t { kLeaf = 0, kChain = 1, kGap = 2, kScan = 3 };

// An executable address range [lo, hi). `direct`: its bytes can be read in place (the image and the host, which never
// unload); otherwise they are read with ReadProcessMemory (a DLL can unload between the module snapshot and the read).
struct Range {
    uintptr_t lo, hi;
    bool direct;
};

// Executable ranges, sorted by lo and not overlapping.
struct CodeMap {
    const Range *ranges = nullptr;
    uint32_t count = 0;
    const Range *Find(uintptr_t address) const;
};

// `ret` lies in code and the bytes just before it encode a call: call rel32 (whose target is in code too), or call
// through a register or a memory operand (the ff /2 forms).
bool IsReturnAddress(uint32_t ret, const CodeMap &code);

struct Frame {
    uint32_t address;
    uint8_t method; // Method
};

// The call stack in a copy of `count` stack words taken at `esp`, the leaf (`eip`) first; at most `max` frames.
uint32_t DeriveStack(uint32_t eip, uint32_t esp, uint32_t ebp, const uint32_t *words, uint32_t count, const CodeMap &code,
                     Frame *out, uint32_t max);

// Which threads are sampled. Main: the main thread only. Game: the main thread and those whose start routine is in
// the image. All: every thread but those started in the host (the control worker, the writers, the sampler).
// Listed: exactly `only` (tests).
enum class Pick { Main, Game, All, Listed };

struct Config {
    uintptr_t imageBase = 0;
    uint32_t imageSize = 0;
    uintptr_t hostBase = 0; // the module whose code is "ours" (H<offset>); its start routines are never sampled
    uint32_t hostSize = 0;
    uint32_t hostStamp = 0; // its PE TimeDateStamp: the report refuses a map of another link
    uint32_t intervalUs = 2000;
    uint32_t flushMs = 10000;
    Pick pick = Pick::Game;
    DWORD mainThread = 0;
    const DWORD *only = nullptr;
    uint32_t onlyCount = 0;
    std::wstring path; // the profile file
};

// Starts the sampler thread (nullptr) or says why not. One profile at a time; Finish ends it, and Start may run again.
const char *Start(const Config &config);

// A phase mark: samples from now on go to a new phase named `name` (spaces become '_'; at most 255 marks).
void Mark(const char *name);

// Stops the sampler, waits for it (2 s at most) and writes the file a last time. Safe to call more than once and when
// nothing runs.
void Finish();

struct Stats {
    uint64_t ticks = 0, samples = 0, failed = 0, dropped = 0, writes = 0;
    uint64_t suspendUs = 0; // total time threads were held suspended
};
Stats Read();

} // namespace profiler
