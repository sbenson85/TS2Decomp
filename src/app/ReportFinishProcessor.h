#pragma once
// What the processor says about itself: the CPUID questions and the clock-speed measurement behind cRZVersion's
// processor getters (src/app/ReportFinish.h). Group ReportFinish. RVAs are 1.18.0.187.
//
// This is the shape of Intel's old processor-identification sample: every question first checks that CPUID exists, and a
// processor without it (nothing the game can run on) is told apart by the way it treats its flags. Families are Intel's:
// 3 a 386, 4 a 486, 5 a Pentium, 6 a Pentium II or later.
#include <cstdint>

namespace appbase::processor {

// ProcessorFamily's mark on a processor whose vendor is not Intel.
constexpr uint16_t kNotIntel = 0x8000;
// ProcessorFeatures' bits the game asks about (CPUID leaf 1, edx).
constexpr uint32_t kFeatureFpu = 1u << 0, kFeatureTimeStampCounter = 1u << 4, kFeatureMmx = 1u << 23;

// One measurement of the processor's clock.
struct ClockSpeed {
    uint32_t cycles;              // +0x0 clock cycles during the measurement
    uint32_t ticks;               // +0x4 how long it took: performance counter ticks, or microseconds (BitScanClock)
    uint32_t rawMegahertz;        // +0x8
    uint32_t normalizedMegahertz; // +0xc rounded; what the game uses
};
static_assert(sizeof(ClockSpeed) == 0x10);

// Our own calls between these stay calls (each is hooked at its RVA and stood in for by tests).
// 0x1ca1e0 (__cdecl): 1 when the ID flag (bit 21 of EFLAGS) can be changed, which is how CPUID announces itself; else 0.
__declspec(noinline) uint16_t __cdecl HasCpuid();
// 0x1c9fa0 (__cdecl): 1 when a division leaves the zero flag alone, as Cyrix processors do; 0 when it clears it.
__declspec(noinline) uint16_t __cdecl DivisionKeepsZeroFlag();
// 0x1c9e60 (__cdecl): 3 (a 386) when the alignment-check flag (bit 18 of EFLAGS) cannot be changed, else 0xffff.
__declspec(noinline) uint16_t __cdecl FamilyFromAlignmentFlag();
// 0x1c9eb0 (__cdecl): the family CPUID reports. Notes a vendor other than Intel.
__declspec(noinline) uint16_t __cdecl FamilyFromCpuid();
// 0x1ca0c0 (__cdecl): the family, with kNotIntel once any question has met another vendor.
__declspec(noinline) uint16_t __cdecl ProcessorFamily();
// 0x1c9fe0 (__cdecl): the feature bits, 0 without CPUID. Notes a vendor other than Intel.
__declspec(noinline) uint32_t __cdecl ProcessorFeatures();
// 0x1ca130 (__cdecl): CPUID leaf 1 as eax, ebx, ecx, edx into `registers`, which is left alone without CPUID. Returns
// registers[0].
__declspec(noinline) uint32_t __cdecl ProcessorSignature(uint32_t registers[4]);
// 0x1ca210 (__cdecl): the vendor text ("GenuineIntel") copied into `vendor` as strncpy copies, or "Unknown" without
// CPUID. Whether there was CPUID.
__declspec(noinline) uint16_t __cdecl ProcessorVendor(char *vendor, uint32_t size);

// 0x1cb3b0 (__cdecl, the result through the hidden pointer): the clock from the time-stamp counter: three runs of a
// twentieth of a second at the highest thread priority, the middle one by speed. Zeros without a performance counter.
__declspec(noinline) ClockSpeed __cdecl MeasureWithTimeStampCounter();
// 0x1cb270 (__cdecl, hidden pointer): the clock from the quickest of ten runs of 4000 bit scans, which take `cycles`
// clocks together. Zeros without a performance counter.
__declspec(noinline) ClockSpeed __cdecl MeasureWithBitScans(uint32_t cycles);
// 0x1cb640 (__cdecl, hidden pointer): the clock by the time-stamp counter where there is one, else by bit scans, else
// zeros. A positive `cyclesPerBitScan` (at most 150) forces the bit scans with that cost instead of the family's.
__declspec(noinline) ClockSpeed __cdecl MeasureClockSpeed(int32_t cyclesPerBitScan);

} // namespace appbase::processor
