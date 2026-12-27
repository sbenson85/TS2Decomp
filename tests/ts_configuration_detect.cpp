// Differential tests for src/ts/cTSConfigurationManagerDetect.cpp: the machine's and the display device's facts for a
// device record (tsconfig::Device::DetectProcessor 0xcd0600), the working copy it reads the device into
// (tsconfig::DisplayFacts 0xccdd80, 0xcce590, 0xcd03d0) and the question to NVIDIA's control panel library (0xcd1b60).
//
// The device, its enumeration, monitor and pixel format are fakes with scripted answers; what is asked of them is logged
// in order. DetectProcessor's processor questions, the version resource's strings and the program's path are stand-ins on
// both sides (their own tests: tests/report_finish_processor.cpp, tests/report_finish_version.cpp), and the Win32 calls
// (user and computer name, registry, library loading) are fakes at their import slots. The memory numbers come from the
// game's override cells (0x10cb6a8): without them the original reads its stack (ORIGINAL-BUG at cRZVersion::GetMemory).
//
// Narrowed: the enumeration answers 0 or 1 for hardware transform and lighting, as cDeviceEnumDX::Refresh stores it (its
// capability 0). The original would keep another byte as it came, ours makes a bool of it; both ask only whether it is 0.
#define NOMINMAX
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "shape.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "app/ReportFinish.h"
#include "gz/GZCOM.h"
#include "gz/cDeviceEnum.h"
#include "ts/cTSConfigurationManager.h"

#include <windows.h>

#include <cfloat>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <limits>
#include <new>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace {

using tsconfig::Device;
using tsconfig::DisplayFacts;
using Adapters = cTSConfigurationManagerAdapters;

constexpr uint32_t kConstruct = 0xccdd80, kDestroy = 0xcce590, kRead = 0xcd03d0, kAntialiasing = 0xcd1b60, kDetect = 0xcd0600;

std::string gLog;

void Log(const char *format, ...)
{
    char text[512];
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
    if (results[0] == results[1]) return;
    size_t at = 0;
    while (at < results[0].size() && at < results[1].size() && results[0][at] == results[1][at]) ++at;
    const size_t from = at > 80 ? at - 80 : 0;
    ctx.Fail("%s: differ at %zu\n  original: ...%.400s\n  ours:     ...%.400s", what.c_str(), at, results[0].c_str() + from,
             results[1].c_str() + from);
}

uint32_t Bits(float value)
{
    uint32_t bits;
    std::memcpy(&bits, &value, sizeof(bits));
    return bits;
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

// ---- the fake display device ----

struct Card {
    nGZGraphic4::cDisplayMode mode = {};
    int32_t bitsPerPixel = 0;
    uint32_t limits[16] = {};
    bool hardwareTnL = false;
    std::string texts[6]; // the description's
    std::string monitorName;
    float aspect = 0;
} gCard;

struct FakeObject {
    void **vptr = slots;
    void *slots[48];
    static void Unexpected()
    {
        std::fprintf(stderr, "ts_configuration_detect: a slot the function never calls was called\n");
        std::abort();
    }
    FakeObject()
    {
        for (void *&slot : slots) slot = reinterpret_cast<void *>(&Unexpected);
    }
    template <class F> void Set(unsigned slot, F *f) { slots[slot] = reinterpret_cast<void *>(f); }
};
FakeObject gDevice, gAdapter, gMonitor, gFormat;

void *__fastcall DeviceEnum(void *, void *) { Log("enum"); return &gAdapter; }
void *__fastcall DeviceMonitor(void *, void *) { Log("monitor"); return &gMonitor; }
nGZGraphic4::cDisplayMode *__fastcall AdapterMode(void *, void *, nGZGraphic4::cDisplayMode *out)
{
    Log("mode");
    *out = gCard.mode;
    return out;
}
void __fastcall AdapterDescription(void *, void *, cIGZString *a, cIGZString *b, cIGZString *c, cIGZString *d, cIGZString *e, cIGZString *f)
{
    Log("description");
    cIGZString *const outs[] = {a, b, c, d, e, f};
    for (int i = 0; i < 6; ++i) outs[i]->FromChar(gCard.texts[i].c_str());
}
uint32_t __fastcall AdapterCap(void *, void *, uint32_t index)
{
    Log("cap %u", index);
    return 0xabcdef00u | (gCard.hardwareTnL ? 1 : 0); // al only
}
uint32_t __fastcall AdapterLimit(void *, void *, uint32_t index)
{
    Log("limit %u", index);
    return index < 16 ? gCard.limits[index] : 0xbad;
}
const char *__fastcall MonitorName(void *, void *) { Log("monitor name"); return gCard.monitorName.c_str(); }
float __fastcall MonitorAspect(void *, void *) { Log("monitor aspect"); return gCard.aspect; }
int32_t __fastcall FormatBits(void *, void *) { Log("format bits"); return gCard.bitsPerPixel; }

void BuildDevice()
{
    gDevice.Set(15, &DeviceEnum);
    gDevice.Set(42, &DeviceMonitor);
    gAdapter.Set(5, &AdapterDescription);
    gAdapter.Set(6, &AdapterMode);
    gAdapter.Set(20, &AdapterCap);
    gAdapter.Set(21, &AdapterLimit);
    gMonitor.Set(3, &MonitorName);
    gMonitor.Set(6, &MonitorAspect);
    gFormat.Set(6, &FormatBits);
}

const std::string kTexts[] = {"", "short", "fifteen letters", "sixteen letters.", "a text long enough to need the heap, whichever way"};
const std::string kDriverVersions[] = {"6.14.10.4421", "1.2", "", "driver", "7.x.3.4", "-1.2.3.-4", " 9 . 8", "1.2.3.4.5", "4.3.2.99999999"};

float PickAspect(std::mt19937 &rng)
{
    const float centres[] = {4.0f / 3.0f, 5.0f / 4.0f, 16.0f / 9.0f};
    const float special[] = {0.0f, std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(), 1.6f, -4.0f / 3.0f};
    const float centre = centres[rng() % 3];
    switch (rng() % 5) {
    case 0: return centre;
    case 1: return special[rng() % 5];
    case 2: return 1.0f + float(rng() % 10000) / 10000.0f;
    default: { // within a few steps of a tolerance's end
        float at = centre + (rng() % 2 ? 0.05f : -0.05f);
        const int steps = int(rng() % 9) - 4;
        for (int i = 0; i < std::abs(steps); ++i) at = std::nextafter(at, steps < 0 ? 0.0f : 10.0f);
        return at;
    }
    }
}

uint32_t PickNumber(std::mt19937 &rng)
{
    switch (rng() % 4) {
    case 0: return rng();
    case 1: return rng() % 8;
    default: return rng() % 4096;
    }
}

void PickCard(std::mt19937 &rng)
{
    gCard = Card();
    gCard.mode.mWidth = PickNumber(rng);
    gCard.mode.mHeight = PickNumber(rng);
    gCard.mode.mAspect = 1.5f;
    gCard.mode.mRefresh = PickNumber(rng);
    gCard.mode.mFormat = reinterpret_cast<nGZGraphic4::cIPixelFormat *>(&gFormat);
    gCard.bitsPerPixel = int32_t(PickNumber(rng));
    for (uint32_t &limit : gCard.limits) limit = PickNumber(rng);
    gCard.hardwareTnL = rng() % 2;
    for (std::string &text : gCard.texts) text = kTexts[rng() % 5];
    if (rng() % 4) gCard.texts[3] = kDriverVersions[rng() % 9];
    gCard.monitorName = kTexts[rng() % 5];
    gCard.aspect = PickAspect(rng);
}

// ---- DisplayFacts ----

cRZString DisplayFacts::*const kFactTexts[] = {
    &DisplayFacts::mGraphicsApi, &DisplayFacts::mGraphicsApiVersion, &DisplayFacts::mMonitorName, &DisplayFacts::mMonitorAspectName,
    &DisplayFacts::mDriverName,  &DisplayFacts::mDriverVersion,      &DisplayFacts::mCardName,    &DisplayFacts::mCardIds};

std::string Describe(const DisplayFacts &facts)
{
    const std::string logged = std::move(gLog);
    gLog.clear();
    Log("screen %u %u %u refresh %08x aspect %08x memory %08x", facts.mScreenWidth, facts.mScreenHeight, facts.mBitsPerPixel,
        Bits(facts.mRefresh), Bits(facts.mMonitorAspect), Bits(facts.mTextureMemory));
    uint8_t tnl;
    std::memcpy(&tnl, &facts.mHardwareTnL, 1);
    Log("tnl %u stages %u vs %u.%u ps %u.%u driver %d.%d.%d.%d", tnl, facts.mTextureStages, facts.mVertexShaderMajor,
        facts.mVertexShaderMinor, facts.mPixelShaderMajor, facts.mPixelShaderMinor, facts.mDriverVersionNumbers[0],
        facts.mDriverVersionNumbers[1], facts.mDriverVersionNumbers[2], facts.mDriverVersionNumbers[3]);
    for (const auto text : kFactTexts) {
        const cRZString &s = facts.*text;
        Log("[%s] refs %u table %d", s.mString.c_str(), s.mRefCount, vtpair::IsTable(s.mVTable, cRZString::kVTable));
    }
    std::string out = logged + " => " + gLog;
    gLog.clear();
    return out;
}

struct FactsMemory {
    alignas(DisplayFacts) uint8_t bytes[sizeof(DisplayFacts)];
    FactsMemory() { std::memset(bytes, 0x5d, sizeof(bytes)); }
    DisplayFacts &Facts() { return *reinterpret_cast<DisplayFacts *>(bytes); }
};

} // namespace

DIFF_TEST(ConfigDetect_DisplayFactsConstruct, kConstruct)
{
    std::string results[2];
    for (int side = 0; side < 2; ++side) {
        FactsMemory memory;
        gLog.clear();
        const void *const returned = side == 0 ? ctx.Original<void *(__thiscall *)(void *)>(kConstruct)(memory.bytes)
                                               : Adapters::ConstructDisplayFacts(memory.bytes, nullptr);
        if (returned != memory.bytes) ctx.Fail("side %d does not return the object", side);
        results[side] = Describe(memory.Facts());
        memory.Facts().~DisplayFacts();
    }
    ExpectSame(ctx, "constructed", results);
}

DIFF_TEST(ConfigDetect_DisplayFactsDestroy, kDestroy)
{
    for (unsigned longOnes = 0; longOnes < 256; ++longOnes) { // which of the eight strings are on the heap
        std::string results[2];
        for (int side = 0; side < 2; ++side) {
            FactsMemory memory;
            DisplayFacts *const facts = ::new (memory.bytes) DisplayFacts;
            const char *blocks[8];
            for (unsigned i = 0; i < 8; ++i) {
                cRZString &text = facts->*kFactTexts[i];
                text.mString = longOnes >> i & 1 ? kTexts[4] : kTexts[1];
                blocks[i] = text.mString.data();
            }
            gLog.clear();
            difftest::FreeRecorder frees;
            if (side == 0) ctx.Original<void(__thiscall *)(void *)>(kDestroy)(facts);
            else Adapters::DestroyDisplayFacts(facts, nullptr);
            frees.Stop();
            for (size_t f = 0; f < frees.Count(); ++f) {
                int which = -1;
                for (int i = 0; i < 8; ++i)
                    if (blocks[i] == frees.Pointer(f)) which = i;
                Log("freed %d", which);
            }
            results[side] = gLog;
        }
        ExpectSame(ctx, "destroyed, long strings " + std::to_string(longOnes), results);
    }
}

DIFF_TEST(ConfigDetect_DisplayFactsRead, kRead)
{
    BuildDevice();
    std::mt19937 rng(kRead);
    unsigned named[4] = {};
    for (int run = 0; run < 4000; ++run) {
        PickCard(rng);
        const bool again = rng() % 4 == 0; // over an earlier reading
        std::string results[2];
        for (int side = 0; side < 2; ++side) {
            DisplayFacts facts;
            if (again) {
                facts.mMonitorName.mString = kTexts[4];
                facts.mMonitorAspectName.mString = kTexts[3];
                facts.mDriverVersion.mString = kTexts[1];
                for (int32_t &number : facts.mDriverVersionNumbers) number = 77;
            }
            gLog.clear();
            if (side == 0) ctx.Original<void(__thiscall *)(void *, void *)>(kRead)(&facts, &gDevice);
            else facts.Read(reinterpret_cast<nGZGraphic4::cIDeviceDX *>(&gDevice));
            const std::string &name = facts.mMonitorAspectName.mString;
            if (side == 1) ++named[name == "4:3" ? 0 : name == "5:4" ? 1 : name == "16:9" ? 2 : 3];
            results[side] = Describe(facts);
        }
        ExpectSame(ctx, "read run " + std::to_string(run), results);
    }
    for (const unsigned count : named)
        if (count < 200) ctx.Fail("too few of an aspect: %u %u %u %u", named[0], named[1], named[2], named[3]);
}

// ---- NVIDIA's control panel ----

namespace {

struct Panel {
    bool library = true, getter = true, setter = true, answers = true;
    long value = 0;
} gPanel;

BOOL __cdecl PanelGetDataInt(long setting, long *value)
{
    Log("get setting %ld (was %ld)", setting, *value);
    if (gPanel.answers) *value = gPanel.value;
    return gPanel.answers;
}
BOOL __cdecl PanelSetDataInt(long, long)
{
    Log("set setting");
    return TRUE;
}
const HMODULE kPanelModule = reinterpret_cast<HMODULE>(uintptr_t(0x4e560000));
HMODULE WINAPI FakeLoadLibraryA(const char *name)
{
    Log("load %s", name);
    return gPanel.library ? kPanelModule : nullptr;
}
void *WINAPI FakeGetProcAddress(HMODULE module, const char *name)
{
    Log("find %s in %d", name, module == kPanelModule);
    if (std::strcmp(name, "NvCplGetDataInt") == 0 && gPanel.getter) return reinterpret_cast<void *>(&PanelGetDataInt);
    if (std::strcmp(name, "NvCplSetDataInt") == 0 && gPanel.setter) return reinterpret_cast<void *>(&PanelSetDataInt);
    return nullptr;
}
BOOL WINAPI FakeFreeLibrary(HMODULE module)
{
    Log("free %d", module == kPanelModule);
    return TRUE;
}

void FakeLibraries(Slots &slots)
{
    slots.Set(0xd9a120, &FakeFreeLibrary);
    slots.Set(0xd9a124, &FakeGetProcAddress);
    slots.Set(0xd9a128, &FakeLoadLibraryA);
}

} // namespace

DIFF_TEST(ConfigDetect_ApplicationControlsAntialiasing, kAntialiasing)
{
    Slots slots(ctx);
    FakeLibraries(slots);
    const auto original = ctx.Original<uint32_t(__cdecl *)()>(kAntialiasing);
    for (int bits = 0; bits < 16; ++bits) {
        for (const long value : {0L, -1L, 1L, 2L, -2L, 0x100L, LONG_MIN}) {
            gPanel = {(bits & 1) != 0, (bits & 2) != 0, (bits & 4) != 0, (bits & 8) != 0, value};
            std::string results[2];
            for (int side = 0; side < 2; ++side) {
                gLog.clear();
                const uint32_t answer = side == 0 ? original() & 0xff : tsconfig::ApplicationControlsAntialiasing();
                results[side] = std::to_string(answer) + "|" + gLog;
            }
            ExpectSame(ctx, "antialiasing " + std::to_string(bits) + " " + std::to_string(value), results);
        }
    }
}

// ---- the whole detection ----

namespace {

struct Machine {
    std::string vendor = "GenuineIntel";
    bool vendorKnown = true;
    uint32_t signature[4] = {};
    uint32_t features = 0, speed = 0;
    bool registryKey = true, registryValue = true;
    uint32_t registrySpeed = 0;
    std::string user, computer, description, fileVersion, systemVersion;
    bool userOk = true, computerOk = true;
} gMachine;

uint32_t __cdecl StandFeatures()
{
    Log("features");
    return gMachine.features;
}
uint32_t __cdecl StandSignature(uint32_t *registers)
{
    Log("signature");
    std::memcpy(registers, gMachine.signature, sizeof(gMachine.signature));
    return gMachine.signature[0];
}
uint32_t __cdecl StandVendor(char *out, uint32_t size)
{
    Log("vendor %u", size);
    std::strcpy(out, gMachine.vendor.c_str());
    return gMachine.vendorKnown;
}
appbase::processor::ClockSpeed *__cdecl StandMeasure(appbase::processor::ClockSpeed *out, int32_t cyclesPerBitScan)
{
    Log("measure %d", cyclesPerBitScan);
    *out = {1, 2, 3, gMachine.speed};
    return out;
}
uint32_t __cdecl StandModulePath(cIGZString *out)
{
    out->FromChar("C:\\Sims2EP9.exe");
    return 14;
}
uint32_t __fastcall StandDescription(void *, void *, cIGZString *out)
{
    Log("description text");
    out->FromChar(gMachine.description.c_str());
    return 1;
}
uint32_t __fastcall StandFileVersion(void *, void *, cIGZString *out)
{
    Log("file version");
    out->FromChar(gMachine.fileVersion.c_str());
    return 1;
}
uint32_t __fastcall StandSystemVersion(void *, void *, cIGZString *out)
{
    Log("system version");
    out->FromChar(gMachine.systemVersion.c_str());
    return 1;
}
BOOL Name(bool ok, const std::string &name, char *buffer, DWORD *length)
{
    if (!ok) return FALSE;
    std::strcpy(buffer, name.c_str());
    *length = DWORD(name.size());
    return TRUE;
}
BOOL WINAPI FakeGetUserNameA(char *buffer, DWORD *length)
{
    Log("user name");
    return Name(gMachine.userOk, gMachine.user, buffer, length);
}
BOOL WINAPI FakeGetComputerNameA(char *buffer, DWORD *length)
{
    Log("computer name");
    return Name(gMachine.computerOk, gMachine.computer, buffer, length);
}
const HKEY kKey = reinterpret_cast<HKEY>(uintptr_t(0x6b6579));
LSTATUS WINAPI FakeRegOpenKeyExA(HKEY parent, const char *path, DWORD options, REGSAM access, HKEY *out)
{
    Log("open %x %s %lx %lx", unsigned(reinterpret_cast<uintptr_t>(parent)), path, options, access);
    if (!gMachine.registryKey) return ERROR_FILE_NOT_FOUND;
    *out = kKey;
    return ERROR_SUCCESS;
}
LSTATUS WINAPI FakeRegQueryValueExA(HKEY key, const char *name, DWORD *reserved, DWORD *type, BYTE *data, DWORD *size)
{
    DWORD before;
    std::memcpy(&before, data, sizeof(before));
    Log("query %d %s %d %d %lu into %lu", key == kKey, name, reserved == nullptr, type == nullptr, *size, before);
    if (!gMachine.registryValue) return ERROR_FILE_NOT_FOUND;
    std::memcpy(data, &gMachine.registrySpeed, sizeof(gMachine.registrySpeed));
    return ERROR_SUCCESS;
}
LSTATUS WINAPI FakeRegCloseKey(HKEY key)
{
    Log("close %d", key == kKey);
    return ERROR_SUCCESS;
}

// Our import of `name` while it lives: cRZVersion::GetLoginName calls GetUserNameA through this program's own table.
struct OwnImport {
    const char *name;
    void *saved;
    OwnImport(const char *import, void *fake) : name(import), saved(difftest::SwapOwnImport(import, fake)) {}
    ~OwnImport() { difftest::SwapOwnImport(name, saved); }
    OwnImport(const OwnImport &) = delete;
    OwnImport &operator=(const OwnImport &) = delete;
};

void PickMachine(std::mt19937 &rng)
{
    gMachine = Machine();
    static const char *const kVendors[] = {"GenuineIntel", "GenuineIntel", "AuthenticAMD", "GenuineIntel ", ""};
    static constexpr uint32_t kBrands[] = {0, 1, 9, 10, 11, 14, 15, 16, 0xff};
    gMachine.vendor = kVendors[rng() % 5];
    gMachine.vendorKnown = rng() % 8 != 0;
    for (uint32_t &word : gMachine.signature) word = rng();
    gMachine.signature[1] = (gMachine.signature[1] & ~0xffu) | kBrands[rng() % 9];
    gMachine.features = rng();
    gMachine.speed = PickNumber(rng);
    gMachine.registryKey = rng() % 5 != 0;
    gMachine.registryValue = rng() % 5 != 0;
    gMachine.registrySpeed = rng() % 3 == 0 ? gMachine.speed + rng() % 3 - 1 : PickNumber(rng);
    for (std::string *text : {&gMachine.user, &gMachine.computer, &gMachine.description, &gMachine.fileVersion, &gMachine.systemVersion})
        *text = kTexts[rng() % 5];
    gMachine.userOk = rng() % 5 != 0;
    gMachine.computerOk = rng() % 5 != 0;
    gPanel = {rng() % 2 != 0, rng() % 4 != 0, true, rng() % 4 != 0, long(rng() % 4) - 1};
}

} // namespace

DIFF_TEST(ConfigDetect_DetectProcessor, kDetect)
{
    svcfx::AllocatorScope allocator;
    BuildDevice();
    gLog.reserve(1 << 16);
    Slots slots(ctx);
    FakeLibraries(slots);
    slots.Set(0xd9a000, &FakeGetUserNameA);
    const OwnImport userName("GetUserNameA", reinterpret_cast<void *>(&FakeGetUserNameA));
    slots.Set(0xd9a270, &FakeGetComputerNameA);
    slots.Set(0xd9a028, &FakeRegOpenKeyExA);
    slots.Set(0xd9a02c, &FakeRegCloseKey);
    slots.Set(0xd9a054, &FakeRegQueryValueExA);
    using appbase::cRZVersion;
    namespace processor = appbase::processor;
    const shape::StandIn features(0x1c9fe0, &processor::ProcessorFeatures, &StandFeatures);
    const shape::StandIn signature(0x1ca130, &processor::ProcessorSignature, &StandSignature);
    const shape::StandIn vendor(0x1ca210, &processor::ProcessorVendor, &StandVendor);
    const shape::StandIn measure(0x1cb640, &processor::MeasureClockSpeed, &StandMeasure);
    const shape::StandIn modulePath(0x1b139f, &GetModulePath, &StandModulePath);
    const shape::StandIn description(0x1c9ad1, &cRZVersion::GetDescription, &StandDescription);
    const shape::StandIn fileVersion(0x1c9b6d, &cRZVersion::GetFileVersion, &StandFileVersion);
    const shape::StandIn systemVersion(0x1c9c6b, &cRZVersion::GetSystemVersion, &StandSystemVersion);
    struct Memory {
        uint32_t *total = GameAddress<uint32_t>(0x10cb6a8), *available = GameAddress<uint32_t>(0x10cb6ac);
        uint32_t savedTotal = *total, savedAvailable = *available;
        ~Memory()
        {
            *total = savedTotal;
            *available = savedAvailable;
        }
    } memory;
    std::mt19937 rng(kDetect);
    unsigned netBurst = 0;
    for (int run = 0; run < 3000; ++run) {
        PickMachine(rng);
        PickCard(rng);
        *memory.total = 1 + PickNumber(rng) / 2;
        *memory.available = PickNumber(rng);
        const uint32_t index = PickNumber(rng);
        static constexpr uint32_t kCounts[] = {0, 5, 16, 17, 20};
        const uint32_t strings = kCounts[rng() % 5], numbers = kCounts[rng() % 5];
        const uint32_t spare = rng() % 2 ? 24 : 0;
        std::string results[2];
        for (int side = 0; side < 2; ++side) {
            alignas(Device) uint8_t bytes[sizeof(Device)];
            std::memset(bytes, 0x5d, sizeof(bytes));
            Device *const record = ::new (bytes) Device;
            record->mFlags = 0xffffffff;
            record->mMachine.Resize(spare ? spare : strings);
            record->mMachine.Resize(strings);
            for (uint32_t i = 0; i < strings; ++i) record->mMachine.mFirst[i].mString = kTexts[(run + i) % 5];
            record->mNumbers.reserve(spare);
            record->mNumbers.assign(numbers, 9.5f);
            uint8_t before[sizeof(Device)];
            std::memcpy(before, bytes, sizeof(before));
            gLog.clear();
            difftest::AllocationCounter counter;
            if (side == 0) ctx.Original<void(__thiscall *)(void *, uint32_t, void *)>(kDetect)(record, index, &gDevice);
            else record->DetectProcessor(index, reinterpret_cast<nGZGraphic4::cIDeviceDX *>(&gDevice));
            counter.Stop();
            Log("net blocks %lld", counter.Blocks());
            constexpr size_t kAfter = offsetof(Device, mOptionIndex); // the flags, strings and numbers come before it
            Log("flags %x others kept %d %d", record->mFlags, std::memcmp(bytes, before, offsetof(Device, mFlags)) == 0,
                std::memcmp(&bytes[kAfter], &before[kAfter], sizeof(before) - kAfter) == 0);
            Log("strings %d of %d", record->mMachine.Count(), int(record->mMachine.mEnd - record->mMachine.mFirst));
            for (int i = 0; i < record->mMachine.Count(); ++i) Log("[%s]", record->mMachine.mFirst[i].mString.c_str());
            Log("numbers %u of %u", unsigned(record->mNumbers.size()), unsigned(record->mNumbers.capacity()));
            for (const float number : record->mNumbers) Log("%08x", Bits(number));
            results[side] = gLog;
            record->~Device();
        }
        if (results[1].find("(NetBurst)") != std::string::npos) ++netBurst;
        ExpectSame(ctx, "detect run " + std::to_string(run), results);
    }
    if (netBurst < 100) ctx.Fail("too few Pentium 4s: %u", netBurst);
}
