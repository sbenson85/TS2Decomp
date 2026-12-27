// Differential tests of cTSVideoMemoryStats (lane 261217u; src/ts/cTSConfigurationChangeManager.h), against the image:
//   ReadSettings 0xcd63e0: the settings asked for (name, type, default; tests/ts_config_fx.h) and every byte it sets;
//   FormatStatus 0xcd6640: the text assigned and the device's calls, for seeded members, device flags and capabilities.
//
// Stood in on both sides: cRZString::Sprintf (tests/ts_config_fx.h, TextScope).
// Narrowing: the framework always answers the settings (used unchecked: ORIGINAL-BUG in src).
#include "ts_config_fx.h"

#include "gz/cDeviceDX.h"
#include "ts/cTSConfigurationChangeManager.h"

namespace {

using namespace configfx;
using Stats = cTSVideoMemoryStats;

constexpr auto kDeviceSlots = Table<38>({{16, {0, Ret::Int, true, "GetDeviceEnumConst", ""}},
                                         {33, {1, Ret::Int, true, "GetSettings", "a"}},
                                         {37, {0, Ret::Int, true, "IsFullscreen", ""}}});
constexpr drawfx::Iface kDevice = MakeIface("cIDeviceDX", kDeviceSlots);
constexpr auto kEnumSlots = Table<21>({{20, {1, Ret::Int, true, "HasProcessingCap", "u"}}});
constexpr drawfx::Iface kEnum = MakeIface("cIDeviceEnum", kEnumSlots);
constexpr auto kStringSlots = Table<17>({{16, {1, Ret::Int, true, "operator=", "S"}}});
constexpr drawfx::Iface kString = MakeIface("cIGZString", kStringSlots);

struct World {
    Fake framework, settings, device, deviceEnum, out;
    uint32_t deviceFlags = 0;
};
World w;

uint32_t GetSettings(Fake &, const uint32_t *a)
{
    nGZGraphic4::cDeviceSettings settings{};
    settings.mFlags = w.deviceFlags;
    std::memcpy(At(a[0]), &settings, sizeof(settings));
    return a[0];
}
uint32_t HasProcessingCap(Fake &self, const uint32_t *a) { return a[0] < 8 ? self.value[a[0]] : 0; }

void Build(uint32_t, drawfx::Cells &)
{
    MakeFramework(w.framework, 800);
    MakeSettings(w.settings, 801);
    w.device.Reset<kDevice>(802);
    w.device.On(33, &GetSettings);
    w.device.Returns(16, &w.deviceEnum);
    w.deviceEnum.Reset<kEnum>(803);
    w.deviceEnum.On(20, &HasProcessingCap);
    w.out.Reset<kString>(804);
}

void NoteStats(const Stats &stats)
{
    uint32_t words[Stats::kSize / 4];
    std::memcpy(words, &stats, sizeof(words));
    for (unsigned i = 1; i < Stats::kSize / 4; ++i) drawfx::Note("word", {i, words[i]}); // (0 is the device)
    NoteRefs({&w.framework, &w.settings, &w.device, &w.deviceEnum, &w.out});
}

} // namespace

DIFF_TEST(TS_VideoMemoryStats_ReadSettings, 0xcd63e0)
{
    GameScope scope(w.framework);
    sgfx::CheckSides(ctx, "read settings", 600, &Build, [](bool original, std::mt19937 &rng) {
        Stats stats;
        std::memset(static_cast<void *>(&stats), 0xcd, sizeof(stats));
        PlantSetting(rng, "antialiasingQuality", {0, 1, 2, 3, 4, 5, 8, 9, 0x80000000u, 0x80000001u, 0xffffffffu});
        PlantSetting(rng, "nhoodWaterReflection", {0, 0, 1, 2});
        PlantSetting(rng, "reflectionWithExtraViewer", {0, 0, 1, 0x80});
        PlantSetting(rng, "enableSnapshot", {0, 1, 3});
        PlantSetting(rng, "dynamicRenderStrategy", {0, 1, 2, 3, 0x101, 0x102});
        if (original) reinterpret_cast<void(__thiscall *)(void *)>(GameAddress<void>(0xcd63e0))(&stats);
        else stats.ReadSettings();
        NoteStats(stats);
    });
}

DIFF_TEST(TS_VideoMemoryStats_FormatStatus, 0xcd6640)
{
    GameScope scope(w.framework);
    TextScope text;
    sgfx::CheckSides(ctx, "format status", 600, &Build, [](bool original, std::mt19937 &rng) {
        Stats stats;
        std::memset(static_cast<void *>(&stats), 0xcd, sizeof(stats));
        stats.mDevice = reinterpret_cast<nGZGraphic4::cIDeviceDX *>(&w.device);
        stats.mAntialiasingQuality = int32_t(rng() % 12) - 1;
        for (uint8_t *flag : {&stats.mDynamicRenderStrategy1, &stats.mDynamicRenderStrategy2, &stats.mReflections, &stats.mSnapshots})
            *flag = uint8_t(rng() % 3);
        stats.mAvailableMemory = uint64_t(rng()) | uint64_t(rng() % 4 ? 0 : rng()) << 32;
        stats.mEstimatedUsage = int64_t(uint64_t(rng()) | uint64_t(rng() % 4 ? 0 : rng()) << 32);
        w.deviceFlags = rng();
        for (uint32_t &cap : w.deviceEnum.value) cap = rng() % 2 ? 0x100 : 0x101; // the low byte answers
        w.device.Returns(37, rng() % 2 ? 0x100u : 0x1u);
        if (original) reinterpret_cast<void(__thiscall *)(void *, void *)>(GameAddress<void>(0xcd6640))(&stats, &w.out);
        else stats.FormatStatus(reinterpret_cast<cIGZString *>(&w.out));
        NoteStats(stats);
    });
}
