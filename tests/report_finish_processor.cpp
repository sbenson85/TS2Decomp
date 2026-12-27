// Differential tests for src/app/ReportFinishProcessor.*: the CPUID questions and the clock-speed measurement behind
// cRZVersion's processor getters (0x1ca1e0, 0x1c9fa0, 0x1c9e60, 0x1c9eb0, 0x1ca0c0, 0x1c9fe0, 0x1ca130, 0x1ca210,
// 0x1cb3b0, 0x1cb270, 0x1cb640).
//
// ReportFinish_ProcessorHost asks the processor the test runs on. The others run on a scripted one
// (tests/processor_script.h: CPUID and RDTSC answered by the test on both sides), with the Win32 calls (performance
// counter, thread priority, Sleep) faked at their import slots and logged in order.
//
// Narrowed:
// - A performance counter read that fails still stores a count: the original, and ours, then use whatever the variable
//   held. Windows XP and later never fail it.
// - MeasureWithBitScans is not run with a counter slower than 10 Hz or a run shorter than a microsecond: both sides divide
//   by zero there.
// - The bits of CPUID leaf 1's ebx that name the core the thread happens to run on are left out on the host's processor.
#define NOMINMAX
#include "app/ReportFinishProcessor.h"
#include "code_patch.h"
#include "difftest.h"
#include "processor_script.h"
#include "shape.h"

#include <windows.h>

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace appbase;
using processor::ClockSpeed;

constexpr uint32_t kHasCpuid = 0x1ca1e0, kDivision = 0x1c9fa0, kAlignment = 0x1c9e60, kFamilyCpuid = 0x1c9eb0,
                   kFamily = 0x1ca0c0, kFeatures = 0x1c9fe0, kSignature = 0x1ca130, kVendor = 0x1ca210,
                   kTimeStamp = 0x1cb3b0, kBitScans = 0x1cb270, kMeasure = 0x1cb640;
constexpr uint32_t kIatSleep = 0xd9a144, kIatGetCurrentThread = 0xd9a190, kIatSetThreadPriority = 0xd9a198,
                   kIatGetThreadPriority = 0xd9a19c, kIatQpc = 0xd9a24c, kIatQpf = 0xd9a250;

using WordFn = uint16_t(__cdecl *)();
using FeaturesFn = uint32_t(__cdecl *)();
using SignatureFn = uint32_t(__cdecl *)(uint32_t *);
using VendorFn = uint16_t(__cdecl *)(char *, uint32_t);
// The struct results come back through a hidden pointer, which is also returned.
using MeasureFn = ClockSpeed *(__cdecl *)(ClockSpeed *);
using MeasureArgFn = ClockSpeed *(__cdecl *)(ClockSpeed *, uint32_t);

std::string gLog;

void Log(const char *format, ...)
{
    char text[256];
    va_list args;
    va_start(args, format);
    std::vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    gLog += text;
    gLog += '|';
}

void ExpectSame(difftest::Context &ctx, const std::string &what, const std::string (&results)[2])
{
    ++ctx.cases;
    if (results[0] != results[1])
        ctx.Fail("%s\n  original: %.600s\n  ours:     %.600s", what.c_str(), results[0].c_str(), results[1].c_str());
}

std::string Text(const ClockSpeed &s)
{
    char text[96];
    std::snprintf(text, sizeof(text), "{%u, %u, %u, %u}", s.cycles, s.ticks, s.rawMegahertz, s.normalizedMegahertz);
    return text;
}

std::string Hex(const void *data, size_t size)
{
    std::string out;
    char text[4];
    for (size_t i = 0; i < size; ++i) {
        std::snprintf(text, sizeof(text), "%02x", static_cast<const uint8_t *>(data)[i]);
        out += text;
    }
    return out;
}

class Slots {
public:
    explicit Slots(difftest::Context &c) : ctx(c) {}
    ~Slots()
    {
        for (auto it = saved.rbegin(); it != saved.rend(); ++it) *ctx.image.At<void *>(it->first) = it->second;
    }
    template <class F> void Set(uint32_t rva, F *fake)
    {
        void **slot = ctx.image.At<void *>(rva);
        saved.emplace_back(rva, *slot);
        *slot = reinterpret_cast<void *>(fake);
    }

private:
    difftest::Context &ctx;
    std::vector<std::pair<uint32_t, void *>> saved;
};

// Hands the processor's instructions in both sides' functions to the script: the image's eleven functions lie together
// (0x1c9e60 to 0x1cb80f, with the sort between them), and so do ours.
void TakeBothSides(difftest::Context &ctx, ScriptedProcessor &script)
{
    if (!script.Take(ctx.image.At<uint8_t>(kAlignment), 0x1cb7f1 - kAlignment)) ctx.Fail("no scripted instruction in the image");
    const void *const ours[] = {shape::CodeOf(&processor::HasCpuid), shape::CodeOf(&processor::DivisionKeepsZeroFlag),
                                shape::CodeOf(&processor::FamilyFromAlignmentFlag), shape::CodeOf(&processor::FamilyFromCpuid),
                                shape::CodeOf(&processor::ProcessorFamily), shape::CodeOf(&processor::ProcessorFeatures),
                                shape::CodeOf(&processor::ProcessorSignature), shape::CodeOf(&processor::ProcessorVendor),
                                shape::CodeOf(&processor::MeasureWithTimeStampCounter), shape::CodeOf(&processor::MeasureWithBitScans),
                                shape::CodeOf(&processor::MeasureClockSpeed)};
    auto *const first = static_cast<uint8_t *>(const_cast<void *>(*std::min_element(std::begin(ours), std::end(ours))));
    auto *const last = static_cast<uint8_t *>(const_cast<void *>(*std::max_element(std::begin(ours), std::end(ours))));
    // A little before and after: the helpers of the same file, and the last function's body.
    if (!script.Take(first - 0x200, size_t(last - first) + 0x800)) ctx.Fail("no scripted instruction in ours");
}

} // namespace

DIFF_TEST(ReportFinish_ProcessorHost, kHasCpuid)
{
    auto report = [&](int side) {
        char text[256];
        uint32_t registers[4] = {};
        char vendor[0x20];
        std::memset(vendor, 0x5d, sizeof(vendor));
        uint32_t cpuid, division, alignment, family, features, signature, told;
        if (side == 0) {
            cpuid = ctx.Original<WordFn>(kHasCpuid)();
            division = ctx.Original<WordFn>(kDivision)();
            alignment = ctx.Original<WordFn>(kAlignment)();
            family = ctx.Original<WordFn>(kFamily)();
            features = ctx.Original<FeaturesFn>(kFeatures)();
            signature = ctx.Original<SignatureFn>(kSignature)(registers);
            told = ctx.Original<VendorFn>(kVendor)(vendor, sizeof(vendor));
        } else {
            cpuid = processor::HasCpuid();
            division = processor::DivisionKeepsZeroFlag();
            alignment = processor::FamilyFromAlignmentFlag();
            family = processor::ProcessorFamily();
            features = processor::ProcessorFeatures();
            signature = processor::ProcessorSignature(registers);
            told = processor::ProcessorVendor(vendor, sizeof(vendor));
        }
        registers[1] &= 0x00ffffff; // the initial APIC id: which core this is
        std::snprintf(text, sizeof(text), "cpuid %u division %u alignment %x family %x features %x signature %x told %u ", cpuid,
                      division, alignment, family, features, signature, told);
        return text + Hex(registers, sizeof(registers)) + " " + Hex(vendor, sizeof(vendor));
    };
    for (int run = 0; run < 8; ++run) {
        const std::string results[2] = {report(0), report(1)};
        ExpectSame(ctx, "this processor", results);
        if (results[1].rfind("cpuid 1 ", 0) != 0) ctx.Fail("no CPUID on this processor? %s", results[1].c_str());
    }
}

// The division's zero flag on a processor that leaves it alone (Cyrix's old ones), and on one that clears it.
DIFF_TEST(ReportFinish_ProcessorDivision, kDivision)
{
    ScriptedProcessor script;
    if (!script.TakeDivision(ctx.image.At<uint8_t>(kDivision), 61)) ctx.Fail("no division in the image's function");
    if (!script.TakeDivision(shape::CodeOf(&processor::DivisionKeepsZeroFlag), 0x80)) ctx.Fail("no division in ours");
    for (const bool keeps : {true, false}) {
        script.divisionKeepsZeroFlag = keeps;
        const std::string results[2] = {std::to_string(ctx.Original<WordFn>(kDivision)()),
                                        std::to_string(processor::DivisionKeepsZeroFlag())};
        ExpectSame(ctx, keeps ? "the flag kept" : "the flag cleared", results);
        if (results[1] != (keeps ? "1" : "0")) ctx.Fail("ours answers %s", results[1].c_str());
    }
}

namespace {

struct Identity {
    char vendor[13] = "GenuineIntel";
    uint32_t leaf1[4] = {};
    bool hasCpuid = true, divisionKeepsFlag = false, is386 = false;
} gIdentity;

// The high halves are junk: the callers read ax.
uint32_t __cdecl StandHasCpuid() { return 0xabcd0000u | (gIdentity.hasCpuid ? 1 : 0); }
uint32_t __cdecl StandDivision() { return 0x12340000u | (gIdentity.divisionKeepsFlag ? 1 : 0); }
uint32_t __cdecl StandAlignment() { return 0x56780000u | (gIdentity.is386 ? 3 : 0xffff); }

ScriptedProcessor::Registers AnswerCpuid(uint32_t leaf)
{
    Log("cpuid %u", leaf);
    if (leaf == 1) return {gIdentity.leaf1[0], gIdentity.leaf1[1], gIdentity.leaf1[2], gIdentity.leaf1[3]};
    ScriptedProcessor::Registers r{1, 0, 0, 0};
    std::memcpy(&r.ebx, gIdentity.vendor, 4);
    std::memcpy(&r.edx, gIdentity.vendor + 4, 4);
    std::memcpy(&r.ecx, gIdentity.vendor + 8, 4);
    return r;
}

} // namespace

// The questions on a scripted processor, a few in a row: a vendor other than Intel stays noted for the later ones, until
// ProcessorFamily finds no CPUID and writes the note anew.
DIFF_TEST(ReportFinish_ProcessorIdentify, kFamily)
{
    const shape::StandIn cpuid(kHasCpuid, &processor::HasCpuid, &StandHasCpuid);
    const shape::StandIn division(kDivision, &processor::DivisionKeepsZeroFlag, &StandDivision);
    const shape::StandIn alignment(kAlignment, &processor::FamilyFromAlignmentFlag, &StandAlignment);
    ScriptedProcessor script;
    script.cpuid = &AnswerCpuid;
    TakeBothSides(ctx, script);
    std::mt19937 rng(0x1ca0c0);
    unsigned intel = 0, others = 0;
    for (int run = 0; run < 3000; ++run) {
        const uint32_t seed = rng();
        std::string results[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 local(seed);
            gLog.clear();
            gIdentity = Identity();
            gIdentity.hasCpuid = false; // clears the note
            if (side == 0) ctx.Original<WordFn>(kFamily)();
            else processor::ProcessorFamily();
            for (int question = 0; question < 4; ++question) {
                gIdentity = Identity();
                gIdentity.hasCpuid = local() % 5 != 0;
                gIdentity.divisionKeepsFlag = local() % 2;
                gIdentity.is386 = local() % 2;
                for (uint32_t &word : gIdentity.leaf1) word = local();
                if (local() % 4 == 0) std::memcpy(gIdentity.vendor, "AuthenticAMD", 12);
                else if (local() % 4 == 0) gIdentity.vendor[local() % 12] ^= 1 << local() % 7; // one letter off
                uint32_t registers[4] = {0x11, 0x22, 0x33, 0x44};
                char vendor[0x120];
                std::memset(vendor, 0x5d, sizeof(vendor));
                static constexpr uint32_t kSizes[] = {0x100, 13, 12, 8, 7, 1, 0};
                const uint32_t size = kSizes[local() % 7];
                switch (local() % 5) {
                case 0: Log("family %x", side == 0 ? ctx.Original<WordFn>(kFamily)() : processor::ProcessorFamily()); break;
                case 1: Log("features %x", side == 0 ? ctx.Original<FeaturesFn>(kFeatures)() : processor::ProcessorFeatures()); break;
                case 2: Log("cpuid family %x", side == 0 ? ctx.Original<WordFn>(kFamilyCpuid)() : processor::FamilyFromCpuid()); break;
                case 3:
                    Log("signature %x", side == 0 ? ctx.Original<SignatureFn>(kSignature)(registers) : processor::ProcessorSignature(registers));
                    gLog += Hex(registers, sizeof(registers)) + "|";
                    break;
                default:
                    Log("vendor %x", side == 0 ? ctx.Original<VendorFn>(kVendor)(vendor, size) : processor::ProcessorVendor(vendor, size));
                    gLog += Hex(vendor, sizeof(vendor)) + "|";
                    break;
                }
            }
            // The note, read back by a processor of Intel's.
            gIdentity = Identity();
            gIdentity.leaf1[0] = 0x673;
            const uint32_t last = side == 0 ? ctx.Original<WordFn>(kFamily)() : processor::ProcessorFamily();
            Log("last %x", last);
            ++(last & processor::kNotIntel ? others : intel);
            results[side] = gLog;
        }
        ExpectSame(ctx, "identify run " + std::to_string(run), results);
    }
    if (intel < 200 || others < 200) ctx.Fail("too few of a kind: %u Intel, %u others", intel, others);
}

// ---- the measurements ----

namespace {

struct Clock {
    std::mt19937 rng;
    int64_t count = 0, frequency = 0;
    uint64_t stamp = 0;
    uint32_t least = 0, spread = 1; // the ticks between two counter reads: least + [0, spread)
    uint32_t cyclesPerTick = 1;
    bool hasFrequency = true, throws = false;
    int failingRead = -1; // this counter read answers failure
    int reads = 0;
    int priority = 0;
} gClock;

BOOL WINAPI FakeQpc(int64_t *out)
{
    const uint32_t ticks = gClock.least + gClock.rng() % gClock.spread;
    gClock.count += ticks;
    gClock.stamp += uint64_t(ticks) * gClock.cyclesPerTick + gClock.rng() % 7;
    *out = gClock.count;
    return gClock.reads++ != gClock.failingRead;
}
BOOL WINAPI FakeQpf(int64_t *out)
{
    Log("frequency");
    if (gClock.throws) throw 1;
    *out = gClock.frequency;
    return gClock.hasFrequency;
}
HANDLE WINAPI FakeGetCurrentThread() { return reinterpret_cast<HANDLE>(uintptr_t(0x7e57)); }
int WINAPI FakeGetThreadPriority(HANDLE thread)
{
    Log("get priority %x", unsigned(reinterpret_cast<uintptr_t>(thread)));
    return gClock.priority++;
}
BOOL WINAPI FakeSetThreadPriority(HANDLE thread, int priority)
{
    Log("set priority %x %d after %d reads", unsigned(reinterpret_cast<uintptr_t>(thread)), priority, gClock.reads);
    return TRUE;
}
void WINAPI FakeSleep(DWORD milliseconds) { Log("sleep %lu", static_cast<unsigned long>(milliseconds)); }

void FakeClock(Slots &slots)
{
    slots.Set(kIatQpc, &FakeQpc);
    slots.Set(kIatQpf, &FakeQpf);
    slots.Set(kIatGetCurrentThread, &FakeGetCurrentThread);
    slots.Set(kIatGetThreadPriority, &FakeGetThreadPriority);
    slots.Set(kIatSetThreadPriority, &FakeSetThreadPriority);
    slots.Set(kIatSleep, &FakeSleep);
}

} // namespace

DIFF_TEST(ReportFinish_ProcessorTimeStampClock, kTimeStamp)
{
    Slots slots(ctx);
    FakeClock(slots);
    ScriptedProcessor script;
    script.timeStamp = [] {
        Log("stamp after %d reads", gClock.reads);
        return gClock.stamp;
    };
    script.cpuid = &AnswerCpuid;
    TakeBothSides(ctx, script);
    std::mt19937 rng(0x1cb3b0);
    unsigned measured = 0, noTime = 0;
    for (int run = 0; run < 3000; ++run) {
        static constexpr int64_t kFrequencies[] = {10000000, 3579545, 1000, 19, 20, 24000000, 0x1ffffffffll};
        Clock start;
        start.rng.seed(rng());
        start.frequency = kFrequencies[rng() % 7];
        start.hasFrequency = rng() % 12 != 0;
        start.count = int64_t(rng()) << (rng() % 24);
        start.stamp = uint64_t(rng()) << (rng() % 24);
        // From a few reads to a few hundred per run; now and then two reads take longer than the run.
        start.spread = uint32_t(std::min<int64_t>(start.frequency / 20 / (1 + rng() % 200) + 2, 0x7fffffff));
        if (rng() % 8 == 0) start.spread = uint32_t(std::min<int64_t>(start.frequency, 0x7fffffff));
        start.cyclesPerTick = rng() % 4 ? 1 + rng() % 400 : 1; // the same speed three times over, too
        if (start.frequency < 1000) start.cyclesPerTick *= 1000000; // a tick or two a run, and still some megahertz
        start.failingRead = rng() % 6 == 0 ? int(rng() % 40) : -1;
        start.priority = int(rng() % 5) - 2;
        std::string results[2];
        for (int side = 0; side < 2; ++side) {
            gClock = start;
            gLog.clear();
            ClockSpeed speed{0x11, 0x22, 0x33, 0x44};
            if (side == 0) {
                if (ctx.Original<MeasureFn>(kTimeStamp)(&speed) != &speed) ctx.Fail("the original returns the result's address");
            } else {
                speed = processor::MeasureWithTimeStampCounter();
            }
            results[side] = Text(speed) + " " + std::to_string(gClock.reads) + " reads: " + gLog;
            if (side == 1) {
                if (speed.normalizedMegahertz) ++measured;
                if (start.hasFrequency && !speed.ticks) ++noTime;
            }
        }
        ExpectSame(ctx, "time-stamp clock run " + std::to_string(run), results);
    }
    if (measured < 1000 || noTime < 5) ctx.Fail("too few of a kind: %u measured, %u without time", measured, noTime);
}

DIFF_TEST(ReportFinish_ProcessorBitScanClock, kBitScans)
{
    Slots slots(ctx);
    FakeClock(slots);
    std::mt19937 rng(0x1cb270);
    unsigned failed = 0;
    for (int run = 0; run < 1500; ++run) {
        Clock start;
        start.rng.seed(rng());
        switch (rng() % 3) {
        case 0: start.frequency = 10 + rng() % 4000; break; // slower than a microsecond: the first rounding shows
        case 1: start.frequency = 3579545; break;
        default: start.frequency = 1000000 + rng() % 30000000; break;
        }
        start.least = uint32_t(start.frequency) / 1000000 + 1; // a microsecond a run
        if (rng() % 10 == 0) start.frequency |= int64_t(1 + rng() % 9) << 32; // only the low half counts
        start.hasFrequency = rng() % 12 != 0;
        start.count = int64_t(rng()) << (rng() % 24);
        start.spread = 1 + rng() % (rng() % 4 ? 2000 : 200000);
        static constexpr uint32_t kCosts[] = {0, 38, 43, 47, 115, 150};
        const uint32_t cycles = rng() % 4 ? kCosts[rng() % 6] * 4000 : rng();
        std::string results[2];
        for (int side = 0; side < 2; ++side) {
            gClock = start;
            gLog.clear();
            ClockSpeed speed{0x11, 0x22, 0x33, 0x44};
            if (side == 0) {
                if (ctx.Original<MeasureArgFn>(kBitScans)(&speed, cycles) != &speed) ctx.Fail("the original returns the result's address");
            } else {
                speed = processor::MeasureWithBitScans(cycles);
            }
            results[side] = Text(speed) + " " + std::to_string(gClock.reads) + " reads: " + gLog;
            failed += side == 1 && gClock.reads == 0;
        }
        ExpectSame(ctx, "bit scan clock run " + std::to_string(run), results);
    }
    if (failed < 50) ctx.Fail("too few runs without a counter: %u", failed);
}

namespace {

uint32_t gFamilyAnswer, gFeaturesAnswer;
uint32_t __cdecl StandFamily()
{
    Log("family");
    return 0xbeef0000u | gFamilyAnswer;
}
uint32_t __cdecl StandFeatures()
{
    Log("features");
    return gFeaturesAnswer;
}
ClockSpeed *__cdecl StandTimeStamp(ClockSpeed *out)
{
    Log("time stamps");
    *out = {1, 2, 3, 4};
    return out;
}
ClockSpeed *__cdecl StandBitScans(ClockSpeed *out, uint32_t cycles)
{
    Log("bit scans %u", cycles);
    *out = {cycles, 6, 7, 8};
    return out;
}

} // namespace

DIFF_TEST(ReportFinish_ProcessorMeasure, kMeasure)
{
    Slots slots(ctx);
    FakeClock(slots);
    const shape::StandIn family(kFamily, &processor::ProcessorFamily, &StandFamily);
    const shape::StandIn features(kFeatures, &processor::ProcessorFeatures, &StandFeatures);
    const auto original = ctx.Original<MeasureArgFn>(kMeasure);
    {
        const shape::StandIn timeStamps(kTimeStamp, &processor::MeasureWithTimeStampCounter, &StandTimeStamp);
        const shape::StandIn bitScans(kBitScans, &processor::MeasureWithBitScans, &StandBitScans);
        static constexpr int32_t kForced[] = {0, 1, 2, 149, 150, 151, 0x7fffffff, -1, INT32_MIN};
        for (uint32_t f = 0; f < 18; ++f) {
            for (const uint32_t mark : {0u, 0x8000u}) {
                for (const uint32_t bits : {0u, 0x10u, ~0x10u, ~0u}) {
                    for (const int32_t forced : kForced) {
                        gFamilyAnswer = (f == 16 ? 0x7fffu : f == 17 ? 0x100u : f) | mark;
                        gFeaturesAnswer = bits;
                        std::string results[2];
                        for (int side = 0; side < 2; ++side) {
                            gLog.clear();
                            ClockSpeed speed{0x11, 0x22, 0x33, 0x44};
                            if (side == 0) {
                                if (original(&speed, uint32_t(forced)) != &speed) ctx.Fail("the original returns the result's address");
                            } else {
                                speed = processor::MeasureClockSpeed(forced);
                            }
                            results[side] = Text(speed) + " " + gLog;
                        }
                        ExpectSame(ctx, "measure family " + std::to_string(gFamilyAnswer) + " forced " + std::to_string(forced), results);
                    }
                }
            }
        }
    }
    // A measurement that throws: nothing measured, and the thread at its normal priority again.
    std::string results[2];
    gFamilyAnswer = 6;
    gFeaturesAnswer = 0x10;
    for (int side = 0; side < 2; ++side) {
        gClock = Clock();
        gClock.throws = true;
        gLog.clear();
        ClockSpeed speed{0x11, 0x22, 0x33, 0x44};
        if (side == 0) original(&speed, 0);
        else speed = processor::MeasureClockSpeed(0);
        results[side] = Text(speed) + " " + gLog;
    }
    ExpectSame(ctx, "a measurement that throws", results);
    if (results[1].find("set priority 7e57 0") == std::string::npos) ctx.Fail("no priority set back: %s", results[1].c_str());
}
