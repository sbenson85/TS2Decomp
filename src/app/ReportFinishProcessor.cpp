#include "app/ReportFinishProcessor.h"

#include "game/import_slots.h"

#define NOMINMAX
#include <windows.h>
#include <intrin.h>

#include <algorithm>
#include <cstring>

namespace appbase::processor {
namespace {

constexpr IatSlot kIatSleep = &ts2_rva_d9a144;
constexpr IatSlot kIatGetCurrentThread = &ts2_rva_d9a190;
constexpr IatSlot kIatSetThreadPriority = &ts2_rva_d9a198;
constexpr IatSlot kIatGetThreadPriority = &ts2_rva_d9a19c;
constexpr IatSlot kIatQueryPerformanceCounter = &ts2_rva_d9a24c;
constexpr IatSlot kIatQueryPerformanceFrequency = &ts2_rva_d9a250;

constexpr uintptr_t kZeroFlag = 1u << 6, kAlignmentCheckFlag = 1u << 18, kIdFlag = 1u << 21;
constexpr size_t kVendorLength = 12;
constexpr char kIntelVendor[] = "GenuineIntel";

// Set for good by the first question that meets a vendor other than Intel (the original's 0x10cb6b8, which nothing but
// the functions here reads).
bool sNotIntel = false;

// CPUID's registers, in the order __cpuid stores them.
struct CpuidRegisters {
    int eax, ebx, ecx, edx;
};

CpuidRegisters Cpuid(int leaf)
{
    int registers[4];
    __cpuid(registers, leaf);
    return {registers[0], registers[1], registers[2], registers[3]};
}

// The vendor text of leaf 0: ebx, edx, ecx, four characters each.
struct Vendor {
    char text[kVendorLength + 1] = {};
    Vendor()
    {
        const CpuidRegisters leaf0 = Cpuid(0);
        std::memcpy(text, &leaf0.ebx, 4);
        std::memcpy(text + 4, &leaf0.edx, 4);
        std::memcpy(text + 8, &leaf0.ecx, 4);
    }
};

void NoteVendor()
{
    if (std::memcmp(Vendor().text, kIntelVendor, kVendorLength) != 0) sNotIntel = true;
}

HANDLE CurrentThread() { return ImportSlot<HANDLE(WINAPI *)(), kIatGetCurrentThread>()(); }
void SetPriority(int priority)
{
    ImportSlot<BOOL(WINAPI *)(HANDLE, int), kIatSetThreadPriority>()(CurrentThread(), priority);
}
bool ReadCounter(int64_t *count)
{
    return ImportSlot<BOOL(WINAPI *)(int64_t *), kIatQueryPerformanceCounter>()(count) != 0;
}
bool ReadFrequency(int64_t *frequency)
{
    return ImportSlot<BOOL(WINAPI *)(int64_t *), kIatQueryPerformanceFrequency>()(frequency) != 0;
}

} // namespace

uint16_t __cdecl HasCpuid()
{
    const uintptr_t flags = __readeflags();
    __writeeflags(flags ^ kIdFlag);
    return __readeflags() != flags;
}

uint16_t __cdecl DivisionKeepsZeroFlag()
{
    volatile uint32_t divisor = 2; // read at run time, so that the division is made
    unsigned int remainder;
    __writeeflags(__readeflags() | kZeroFlag);
    volatile uint32_t quotient = _udiv64(0x5555, divisor, &remainder);
    const uintptr_t flags = __readeflags();
    static_cast<void>(quotient);
    return (flags & kZeroFlag) != 0;
}

uint16_t __cdecl FamilyFromAlignmentFlag()
{
    const uintptr_t flags = __readeflags();
    __writeeflags(flags ^ kAlignmentCheckFlag);
    const uintptr_t changed = __readeflags();
    __writeeflags(flags);
    return changed == flags ? 3 : 0xffff;
}

uint16_t __cdecl FamilyFromCpuid()
{
    NoteVendor();
    // ORIGINAL-BUG: 0x1c9f62 means to ask for leaf 1 only when leaf 0 says there is one, but tests the comparison loop's
    // counter, so leaf 1 is always asked for (as in ProcessorFeatures, 0x1ca093).
    return static_cast<uint16_t>((Cpuid(1).eax >> 8) & 0xf);
}

uint16_t __cdecl ProcessorFamily()
{
    uint16_t family;
    if (HasCpuid()) {
        family = FamilyFromCpuid();
    } else {
        sNotIntel = DivisionKeepsZeroFlag() != 0;
        family = FamilyFromAlignmentFlag();
        if (family != 3) family = 4;
    }
    return sNotIntel ? family | kNotIntel : family;
}

uint32_t __cdecl ProcessorFeatures()
{
    if (!HasCpuid()) return 0;
    NoteVendor();
    return static_cast<uint32_t>(Cpuid(1).edx);
}

uint32_t __cdecl ProcessorSignature(uint32_t registers[4])
{
    if (HasCpuid()) {
        const CpuidRegisters leaf1 = Cpuid(1);
        registers[0] = static_cast<uint32_t>(leaf1.eax);
        registers[1] = static_cast<uint32_t>(leaf1.ebx);
        registers[2] = static_cast<uint32_t>(leaf1.ecx);
        registers[3] = static_cast<uint32_t>(leaf1.edx);
    }
    return registers[0];
}

uint16_t __cdecl ProcessorVendor(char *vendor, uint32_t size)
{
    if (!HasCpuid()) {
        std::strncpy(vendor, "Unknown", size);
        return 0;
    }
    std::strncpy(vendor, Vendor().text, size);
    return 1;
}

ClockSpeed __cdecl MeasureWithTimeStampCounter()
{
    constexpr int kRuns = 3;
    constexpr int kRunsPerSecond = 20;
    ClockSpeed runs[kRuns] = {};
    int64_t frequency;
    if (ReadFrequency(&frequency)) {
        for (ClockSpeed &run : runs) {
            const int priority = ImportSlot<int(WINAPI *)(HANDLE), kIatGetThreadPriority>()(CurrentThread());
            SetPriority(THREAD_PRIORITY_TIME_CRITICAL);
            ImportSlot<void(WINAPI *)(DWORD), kIatSleep>()(0); // starts on a fresh time slice

            int64_t before, start, now;
            ReadCounter(&before);
            ReadCounter(&start);
            const int64_t end = start + frequency / kRunsPerSecond;
            const uint64_t firstCycle = __rdtsc();
            while (ReadCounter(&now) && now < end) {
            }
            const int64_t cycles = static_cast<int64_t>(__rdtsc() - firstCycle);
            SetPriority(priority);

            // Reading the counter takes time too: half of what two reads in a row took is not counted.
            const int64_t overhead = (start - before) >> 1;
            const int64_t elapsed = now - start;
            const int64_t ticks = elapsed < overhead ? 0 : elapsed - overhead;
            run.cycles = static_cast<uint32_t>(cycles);
            run.ticks = static_cast<uint32_t>(ticks);
            if (ticks != 0) {
                const double megahertz =
                    static_cast<double>(cycles) * static_cast<double>(frequency) / (static_cast<double>(ticks) * 1000000.0);
                run.rawMegahertz = static_cast<uint32_t>(static_cast<int64_t>(megahertz));
                run.normalizedMegahertz = run.rawMegahertz;
            }
        }
        std::sort(runs, runs + kRuns, [](const ClockSpeed &a, const ClockSpeed &b) {
            return a.normalizedMegahertz < b.normalizedMegahertz;
        });
    }
    return runs[kRuns / 2];
}

ClockSpeed __cdecl MeasureWithBitScans(uint32_t cycles)
{
    constexpr int kRuns = 10;
    constexpr int kScansPerRun = 4000;
    int64_t frequency;
    if (!ReadFrequency(&frequency)) return {};
    // Only the top bit is set: the longest scan. Volatile, so that every scan is made.
    volatile unsigned long scanned = 0x80000000u, found = 0;
    uint32_t quickest = 0xffffffff;
    for (int run = 0; run < kRuns; ++run) {
        int64_t start, end;
        ReadCounter(&start);
        for (int scan = 0; scan < kScansPerRun; ++scan) {
            unsigned long index;
            _BitScanForward(&index, scanned);
            found = index;
        }
        ReadCounter(&end);
        quickest = std::min(quickest, static_cast<uint32_t>(end) - static_cast<uint32_t>(start));
    }
    static_cast<void>(found);

    // All in 32 bits, as the original: the low half of the frequency, and a product that wraps past 42949 ticks. A
    // counter slower than 10 Hz or a run shorter than a microsecond would divide by zero (no processor this is for).
    const uint32_t ticksPerSecond = static_cast<uint32_t>(frequency);
    uint32_t microseconds = quickest * 100000 / (ticksPerSecond / 10);
    // ORIGINAL-BUG: 0x1cb329 means to round up, but looks at the remainder of the result, not of the division above.
    if (microseconds % ticksPerSecond > ticksPerSecond / 2) ++microseconds;

    ClockSpeed speed;
    speed.cycles = cycles;
    speed.ticks = microseconds;
    speed.rawMegahertz = cycles / microseconds;
    speed.normalizedMegahertz = speed.rawMegahertz;
    if (cycles % microseconds > microseconds / 2) ++speed.normalizedMegahertz;
    return speed;
}

ClockSpeed __cdecl MeasureClockSpeed(int32_t cyclesPerBitScan)
{
    // How many clocks one bit scan of 0x80000000 takes, by family; the last stands for every later family.
    static constexpr uint32_t kCyclesPerBitScan[] = {0, 0, 0, 115, 47, 43, 38, 38, 38, 38, 38, 38};
    constexpr uint32_t kFamilies = sizeof(kCyclesPerBitScan) / sizeof(kCyclesPerBitScan[0]);
    constexpr int32_t kMostCyclesPerBitScan = 150;
    constexpr uint32_t kScansPerRun = 4000;
    try {
        const uint16_t identity = ProcessorFamily();
        const uint32_t features = ProcessorFeatures();
        const bool notIntel = (identity & kNotIntel) != 0;
        const uint32_t family = std::min<uint32_t>(identity & ~kNotIntel & 0xffff, kFamilies - 1);
        const bool forced = cyclesPerBitScan > 0;
        const uint32_t cyclesPerScan = forced ? static_cast<uint32_t>(std::min(cyclesPerBitScan, kMostCyclesPerBitScan))
                                              : kCyclesPerBitScan[family];
        if ((features & kFeatureTimeStampCounter) && !forced) return MeasureWithTimeStampCounter();
        if (family >= 3 || notIntel) return MeasureWithBitScans(cyclesPerScan * kScansPerRun);
    } catch (...) {
        SetPriority(THREAD_PRIORITY_NORMAL); // a measurement cut short leaves it raised
    }
    return {};
}

} // namespace appbase::processor
