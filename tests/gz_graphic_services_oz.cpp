// Differential tests for the current device getter 0x18ae40 and the pixel format for a colour type 0x18a7f0 (lane OZ,
// src/gz/GraphicServices.cpp). Fakes as in gz_graphic_services.cpp: a framework service whose slot 5 answers a fake graphic
// system (slot 2 Release, slot 21 current device index, slot 24 device by index; the answer is read by callers from eax),
// and a fake formats manager whose slot 6 (GetARGB) records its five arguments. Compared: return value, the cache global,
// every call with its arguments. A missing service or graphic system crashes the original (used unchecked), not run.
#include "difftest.h"

#include "gz/GraphicServices.h"

#include <windows.h>

#include <cstring>
#include <vector>

namespace {

struct Call {
    int slot;
    const void *self;
    uint32_t a, b, c, d, e;
};
std::vector<Call> gCalls;
int32_t gCurrentIndex = 0;

struct FakeObject {
    void *vtable;
    uint32_t pad;
};
void *gServiceTable[8];
void *gSystemTable[32];
void *gFormatsTable[16];
FakeObject gService{}, gSystem{}, gFormats{}, gCachedSystem{};

uint32_t __fastcall RecordRelease(void *self, void *)
{
    gCalls.push_back({2, self, 0, 0, 0, 0, 0});
    return 0;
}
uint32_t __fastcall RecordQuery(void *self, void *, uint32_t a, uint32_t b, void **out)
{
    gCalls.push_back({5, self, a, b, 0, 0, 0});
    *out = &gSystem;
    return 0;
}
int32_t __fastcall AnswerIndex(void *self, void *)
{
    gCalls.push_back({21, self, 0, 0, 0, 0, 0});
    return gCurrentIndex;
}
void *__fastcall AnswerDevice(void *self, void *, uint32_t index)
{
    gCalls.push_back({24, self, index, 0, 0, 0, 0});
    return reinterpret_cast<void *>(0x5000000u + index * 0x10u); // distinct per index, never dereferenced
}
void *__fastcall AnswerFormat(void *self, void *, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e)
{
    gCalls.push_back({6, self, a, b, c, d, e});
    return reinterpret_cast<void *>(0x6000000u + a * 0x1000u + b * 0x100u + c * 0x10u + d + e * 0x10000u);
}

void SetupFakes()
{
    std::memset(gServiceTable, 0, sizeof(gServiceTable));
    std::memset(gSystemTable, 0, sizeof(gSystemTable));
    std::memset(gFormatsTable, 0, sizeof(gFormatsTable));
    gServiceTable[5] = reinterpret_cast<void *>(&RecordQuery);
    gSystemTable[2] = reinterpret_cast<void *>(&RecordRelease);
    gSystemTable[21] = reinterpret_cast<void *>(&AnswerIndex);
    gSystemTable[24] = reinterpret_cast<void *>(&AnswerDevice);
    gFormatsTable[6] = reinterpret_cast<void *>(&AnswerFormat);
    gService.vtable = gServiceTable;
    gSystem.vtable = gSystemTable;
    gCachedSystem.vtable = gSystemTable;
    gFormats.vtable = gFormatsTable;
}

bool SameCalls(const std::vector<Call> &a, const std::vector<Call> &b)
{
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i)
        if (std::memcmp(&a[i], &b[i], sizeof(Call)) != 0) return false;
    return true;
}

using DeviceGetter = void *(__cdecl *)();
DeviceGetter gOrig, gOurs;
void CallOriginal() { gOrig(); }
void CallOurs() { gOurs(); }
unsigned long EscapedCode(void (*fn)())
{
    __try {
        fn();
        return 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return GetExceptionCode();
    }
}
uint32_t __fastcall RaisingRelease(void *, void *)
{
    RaiseException(0xE0001234, 0, 0, nullptr);
    return 0;
}
uint32_t __fastcall ThrowingRelease(void *, void *) { throw 42; }

} // namespace

DIFF_TEST(GraphicServices_CurrentDevice, 0x18ae40)
{
    constexpr uint32_t kCache = 0x10ca87c;
    SetupFakes();
    gOrig = ctx.Original<DeviceGetter>(0x18ae40);
    gOurs = reinterpret_cast<DeviceGetter>(&nGZGraphic4::GetCurrentDeviceCached);
    void *cacheStates[] = {nullptr, &gCachedSystem};
    const int32_t indices[] = {-1, -2, int32_t(0x80000000), 0, 1, 5, 0x7fffffff};
    for (void *cachedIn : cacheStates)
        for (int32_t index : indices) {
            gCurrentIndex = index;
            *ctx.image.At<void *>(0x10c9378) = &gService;
            *ctx.image.At<void *>(kCache) = cachedIn;
            gCalls.clear();
            void *a = gOrig();
            void *cacheA = *ctx.image.At<void *>(kCache);
            const std::vector<Call> callsA = gCalls;
            *ctx.image.At<void *>(kCache) = cachedIn;
            gCalls.clear();
            void *b = gOurs();
            void *cacheB = *ctx.image.At<void *>(kCache);
            ++ctx.cases;
            if (a != b || cacheA != cacheB || !SameCalls(callsA, gCalls))
                ctx.Fail("current device cache=%p index=%d: original %p (cache %p, %zu calls), ours %p (cache %p, %zu calls)", cachedIn,
                         index, a, cacheA, callsA.size(), b, cacheB, gCalls.size());
        }
    // The release of the held graphic system raising (cache empty): the same exception escapes and the cache holds the system.
    uint32_t (__fastcall *releases[])(void *, void *) = {&RaisingRelease, &ThrowingRelease};
    for (auto release : releases) {
        gSystemTable[2] = reinterpret_cast<void *>(release);
        gCurrentIndex = 3;
        *ctx.image.At<void *>(kCache) = nullptr;
        const unsigned long ea = EscapedCode(&CallOriginal);
        void *cacheA = *ctx.image.At<void *>(kCache);
        *ctx.image.At<void *>(kCache) = nullptr;
        const unsigned long eb = EscapedCode(&CallOurs);
        void *cacheB = *ctx.image.At<void *>(kCache);
        ++ctx.cases;
        if (ea != eb || cacheA != cacheB)
            ctx.Fail("current device release raising: original escaped 0x%08lx cache %p, ours 0x%08lx cache %p", ea, cacheA, eb, cacheB);
    }
    *ctx.image.At<void *>(kCache) = nullptr;
    *ctx.image.At<void *>(0x10c9378) = nullptr;
}

DIFF_TEST(GraphicServices_PixelFormatForColorType, 0x18a7f0)
{
    constexpr uint32_t kCache = 0x10ca830;
    using Fn = void *(__cdecl *)(uint32_t);
    SetupFakes();
    const Fn orig = ctx.Original<Fn>(0x18a7f0);
    const Fn ours = &nGZGraphic4::GetPixelFormatForColorType;
    *ctx.image.At<void *>(kCache) = &gFormats;
    const uint32_t types[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 0x80000000u, 0xfffffffeu, 0xffffffffu};
    for (uint32_t type : types) {
        gCalls.clear();
        void *a = orig(type);
        const std::vector<Call> callsA = gCalls;
        gCalls.clear();
        void *b = ours(type);
        ++ctx.cases;
        if (a != b || !SameCalls(callsA, gCalls))
            ctx.Fail("pixel format type %u: original %p (%zu calls), ours %p (%zu calls)", type, a, callsA.size(), b, gCalls.size());
    }
    *ctx.image.At<void *>(kCache) = nullptr;
}

// ---- the current device's flag setter 0x18af30 (lane 261128g) ---------------------------------------------------------
// The cached graphic system (cell 0x10ca87c) answers index gCurrentIndex (negative: no device) and, for any index, the fake
// device below. Device slots (each `ret` checked in the image: 0x167ce0 ret 4, 0x169690 ret, 0x16a590 ret 4, 0x16a800 ret):
// 21 SetFlags(flags) answering the next planted answer, 24 OnDeviceLost(), 33 GetSettings (hidden return, 0x2c bytes, the
// flags at +0x28), 34 HasDeviceOrLost. Answers carry high bytes (only the low byte counts). Compared: the return's low
// byte and every call with its arguments.
namespace {
FakeObject gDevice{};
void *gDeviceTable[40];
uint32_t gSetFlagsAnswers[2];
int gSetFlagsCalls = 0;
uint32_t gHadDevice = 0;
uint32_t gSettings[11];
void *__fastcall AnswerFlagDevice(void *self, void *, uint32_t index)
{
    gCalls.push_back({24, self, index, 0, 0, 0, 0});
    return &gDevice;
}
uint32_t __fastcall DeviceSetFlags(void *self, void *, uint32_t flags)
{
    gCalls.push_back({1021, self, flags, 0, 0, 0, 0});
    return gSetFlagsAnswers[gSetFlagsCalls++ & 1];
}
void __fastcall DeviceLost(void *self, void *) { gCalls.push_back({1024, self, 0, 0, 0, 0, 0}); }
void *__fastcall DeviceSettings(void *self, void *, uint32_t *out)
{
    gCalls.push_back({1033, self, 0, 0, 0, 0, 0});
    std::memcpy(out, gSettings, sizeof(gSettings));
    return out;
}
uint32_t __fastcall DeviceHad(void *self, void *)
{
    gCalls.push_back({1034, self, 0, 0, 0, 0, 0});
    return gHadDevice;
}
} // namespace

DIFF_TEST(GraphicServices_SetCurrentDeviceFlag, 0x18af30)
{
    constexpr uint32_t kCache = 0x10ca87c;
    using Fn = uint32_t(__cdecl *)(uint32_t, uint32_t);
    SetupFakes();
    gSystemTable[24] = reinterpret_cast<void *>(&AnswerFlagDevice);
    std::memset(gDeviceTable, 0, sizeof(gDeviceTable));
    gDeviceTable[21] = reinterpret_cast<void *>(&DeviceSetFlags);
    gDeviceTable[24] = reinterpret_cast<void *>(&DeviceLost);
    gDeviceTable[33] = reinterpret_cast<void *>(&DeviceSettings);
    gDeviceTable[34] = reinterpret_cast<void *>(&DeviceHad);
    gDevice.vtable = gDeviceTable;
    const Fn orig = ctx.Original<Fn>(0x18af30);
    *ctx.image.At<void *>(kCache) = &gCachedSystem;
    const uint32_t masks[] = {0, 1, 2, 4, 8, 0x40, 0x41, 0x80000000u, 0xffffffffu};
    const uint32_t ons[] = {0, 1, 0x80, 0x100, 0xffffff00u, 0x12345601u};
    const uint32_t flagsIn[] = {0, 0x45, 0xffffffffu, 0x80000002u};
    const uint32_t answers[] = {0, 1, 0x100, 0xffffff01u};
    uint32_t seed = 0x18af30;
    for (int32_t index : {-1, 0, 2})
        for (uint32_t mask : masks)
            for (uint32_t on : ons)
                for (uint32_t flags : flagsIn) {
                    if (index < 0 && flags != 0) continue;
                    for (int combo = 0; combo < 4 * 4 * 2; ++combo) {
                        // A cheap pseudo-random fill for the settings' other words.
                        for (uint32_t &word : gSettings) word = seed = seed * 1664525u + 1013904223u;
                        gSettings[10] = flags;
                        gSetFlagsAnswers[0] = answers[combo % 4];
                        gSetFlagsAnswers[1] = answers[(combo / 4) % 4];
                        gHadDevice = combo / 16 ? 0xffffff00u : (combo % 3 ? 1u : 0x80u);
                        gCurrentIndex = index;
                        gCalls.clear();
                        gSetFlagsCalls = 0;
                        const uint32_t a = orig(mask, on) & 0xff;
                        const std::vector<Call> callsA = gCalls;
                        gCalls.clear();
                        gSetFlagsCalls = 0;
                        const uint32_t b = nGZGraphic4::SetCurrentDeviceFlag(mask, on) ? 1u : 0u;
                        ++ctx.cases;
                        if (a != b || !SameCalls(callsA, gCalls)) {
                            size_t k = 0;
                            while (k < callsA.size() && k < gCalls.size() &&
                                   std::memcmp(&callsA[k], &gCalls[k], sizeof(Call)) == 0)
                                ++k;
                            const Call none{};
                            const Call &ca = k < callsA.size() ? callsA[k] : none, &cb = k < gCalls.size() ? gCalls[k] : none;
                            ctx.Fail("device flag index=%d mask=%08x on=%08x flags=%08x combo %d: original %u (%u calls), ours %u "
                                     "(%u calls); call %u: slot %d a %08x / slot %d a %08x",
                                     index, mask, on, flags, combo, unsigned(a), unsigned(callsA.size()), unsigned(b), unsigned(gCalls.size()),
                                     unsigned(k), ca.slot, ca.a, cb.slot, cb.a);
                            break;
                        }
                    }
                }
    *ctx.image.At<void *>(kCache) = nullptr;
    *ctx.image.At<void *>(0x10c9378) = nullptr;
}

// ---- the current device's multisample setter 0x18afc0 (lane 261210d) -------------------------------------------------------
// The same cached graphic system and fake device. Device slots: 23 ApplySettings(settings*) (ret 4; logs the multisample
// words, the first and the last of the 0x2c-byte block and a fold of the other seven, answers the next planted answer), 24 OnDeviceLost, 33 GetSettings
// (hidden return; multisample type at +0x20, quality at +0x24), 35 IsDeviceReady. Answers carry high bytes (only the low byte
// counts). Compared: the return's low byte and every call with its arguments.
namespace {
uint32_t gReady = 0;
uint32_t gApplyAnswers[2];
int gApplyCalls = 0;
uint32_t __fastcall DeviceApply(void *self, void *, const uint32_t *settings)
{
    // All eleven words matter: the four of interest are logged as they are, the other seven folded into the last field.
    uint32_t rest = 0;
    for (unsigned i : {1u, 2u, 3u, 4u, 5u, 6u, 7u}) rest = rest * 31u + settings[i];
    gCalls.push_back({1023, self, settings[8], settings[9], settings[0], settings[10], rest});
    return gApplyAnswers[gApplyCalls++ & 1];
}
uint32_t __fastcall DeviceReady(void *self, void *)
{
    gCalls.push_back({1035, self, 0, 0, 0, 0, 0});
    return gReady;
}
} // namespace

DIFF_TEST(GraphicServices_SetAntialiasMode, 0x18afc0)
{
    constexpr uint32_t kCache = 0x10ca87c;
    using Fn = uint32_t(__cdecl *)(uint32_t, uint32_t);
    SetupFakes();
    gSystemTable[24] = reinterpret_cast<void *>(&AnswerFlagDevice);
    std::memset(gDeviceTable, 0, sizeof(gDeviceTable));
    gDeviceTable[23] = reinterpret_cast<void *>(&DeviceApply);
    gDeviceTable[24] = reinterpret_cast<void *>(&DeviceLost);
    gDeviceTable[33] = reinterpret_cast<void *>(&DeviceSettings);
    gDeviceTable[35] = reinterpret_cast<void *>(&DeviceReady);
    gDevice.vtable = gDeviceTable;
    const Fn orig = ctx.Original<Fn>(0x18afc0);
    *ctx.image.At<void *>(kCache) = &gCachedSystem;
    const uint32_t types[] = {0, 2, 4, 0x80000000u, 0xffffffffu};
    const uint32_t qualities[] = {0, 1, 3, 0xffffffffu};
    const uint32_t answers[] = {0, 1, 0x100, 0xffffff01u};
    uint32_t seed = 0x18afc0;
    for (int32_t index : {-1, 0, 2})
        for (uint32_t readyIn : {0u, 1u, 0x80u, 0xffffff00u})
            for (uint32_t curType : types)
                for (uint32_t curQuality : qualities)
                    for (uint32_t wantType : types)
                        for (uint32_t wantQuality : qualities) {
                            if (index < 0 && (readyIn != 1 || curType != 0)) continue;
                            for (int combo = 0; combo < 16; ++combo) {
                                for (uint32_t &word : gSettings) word = seed = seed * 1664525u + 1013904223u;
                                gSettings[8] = curType;
                                gSettings[9] = curQuality;
                                gApplyAnswers[0] = answers[combo % 4];
                                gApplyAnswers[1] = answers[combo / 4];
                                gReady = readyIn;
                                gCurrentIndex = index;
                                gCalls.clear();
                                gApplyCalls = 0;
                                const uint32_t a = orig(wantType, wantQuality) & 0xff;
                                const std::vector<Call> callsA = gCalls;
                                gCalls.clear();
                                gApplyCalls = 0;
                                const uint32_t b = nGZGraphic4::SetAntialiasMode(wantType, wantQuality) ? 1u : 0u;
                                ++ctx.cases;
                                if (a != b || !SameCalls(callsA, gCalls))
                                    ctx.Fail("antialias index=%d ready=%08x cur=(%u,%u) want=(%u,%u) combo %d: original %u (%u calls), ours %u (%u calls)",
                                             index, readyIn, curType, curQuality, wantType, wantQuality, combo, unsigned(a),
                                             unsigned(callsA.size()), unsigned(b), unsigned(gCalls.size()));
                            }
                        }
    *ctx.image.At<void *>(kCache) = nullptr;
    *ctx.image.At<void *>(0x10c9378) = nullptr;
}
