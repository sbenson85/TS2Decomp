// Differential tests of cTSConfigDeviceSettings' display mode choice (lane 261217u; src/ts/cTSConfigDevice.h), against the
// image:
//   ReadDisplayMode 0xb6f140, ChooseFullscreenMode 0xb6ef30, IsUsableMode 0xb6ee60, SetDeviceMode 0xb6fb30,
//   RecordActiveDisplayMode 0xb70030, PrimaryMonitor 0xb6edd0, GetMonitorSize 0xb6ed40.
// Each side runs its body on a block laid out as the object (no virtual call is made on it); the framework, command line,
// configuration manager, settings, device, its capabilities and mode list, graphic system, pixel formats and canvas are
// logging fakes, and every word of the object and every reference count is compared afterwards. The helpers call each
// other for real.
//
// Stood in on both sides, each logging its arguments: nGZGraphic4::SetDeviceDesktopMode 0x18b440 and
// GetPixelFormatsManagerCached 0x18acd0, each verified on its own; the C runtime's text functions
// (tests/ts_config_fx.h, TextScope); and USER32's GetSystemMetrics, MonitorFromPoint, GetMonitorInfoA and
// EnumDisplaySettingsA, through the import slots.
//
// Narrowings (the game always has them): the framework answers the settings, the graphic system and the canvas, which the
// original uses unchecked (ORIGINAL-BUG in src).
#include "ts_config_fx.h"

#include "gz/GraphicModeSearch.h"
#include "gz/GraphicServices.h"
#include "gz/cDeviceDX.h"
#include "gz/cDeviceEnum.h"
#include "ts/cTSConfigDevice.h"

#include <vector>

#include <windows.h>

namespace {

using namespace configfx;
using D = cTSConfigDeviceSettings;
using nGZGraphic4::cDisplayMode;

constexpr auto kCmdLineSlots = Table<13>({{8, {3, Ret::Int, true, "IsSwitchPresent(text)", "Sab"}},
                                          {10, {3, Ret::Int, true, "IsSwitchPresent(char)", "bab"}},
                                          {12, {2, Ret::Int, true, "GetIndexOfSwitch(char)", "bu"}}});
constexpr drawfx::Iface kCmdLine = MakeIface("cIGZCmdLine", kCmdLineSlots);
constexpr auto kConfigSlots = Table<16>({{15, {3, Ret::Int, true, "GetOptionSetting", "ssa"}}});
constexpr drawfx::Iface kConfig = MakeIface("cITSConfigurationManager", kConfigSlots);
constexpr auto kDeviceSlots = Table<43>({{16, {0, Ret::Int, true, "GetDeviceEnumConst", ""}},
                                         {33, {1, Ret::Int, true, "GetSettings", "a"}},
                                         {42, {0, Ret::Int, true, "GetDisplayMonitor", ""}}});
constexpr drawfx::Iface kDevice = MakeIface("cIDeviceDX", kDeviceSlots);
constexpr auto kEnumSlots = Table<8>({{6, {1, Ret::Int, true, "GetAdapterDisplayMode", "a"}},
                                      {7, {2, Ret::Int, true, "GetDisplayModes", "aa"}}});
constexpr drawfx::Iface kEnum = MakeIface("cIDeviceEnum", kEnumSlots);
constexpr auto kIteratorSlots = Table<7>({{4, {1, Ret::Int, true, "IsEqual", "a"}},
                                          {5, {1, Ret::Int, true, "Get", "a"}},
                                          {6, {0, Ret::Int, true, "Next", ""}}});
constexpr drawfx::Iface kIterator = MakeIface("cIDisplayModeIterator", kIteratorSlots);
constexpr auto kSystemSlots = Table<25>({{16, {0, Ret::Int, true, "GetPixelFormatsManager", ""}},
                                         {23, {0, Ret::Int, true, "GetDeviceCount", ""}},
                                         {24, {1, Ret::Int, true, "GetDevice", "u"}}});
constexpr drawfx::Iface kSystem = MakeIface("cIGraphicSystemDX", kSystemSlots);
constexpr auto kFormatsSlots = Table<12>({{6, {5, Ret::Int, true, "GetARGB", "uuuuu"}},
                                          {11, {4, Ret::Int, true, "GetDepthStencil", "uuuu"}}});
constexpr drawfx::Iface kFormats = MakeIface("cIPixelFormatsManager", kFormatsSlots);
constexpr auto kCanvasSlots = Table<21>({{18, {2, Ret::Int, true, "SetSize", "uu"}},
                                         {20, {1, Ret::Int, true, "PlaceOnMonitor", "u"}}});
constexpr drawfx::Iface kCanvas = MakeIface("cICanvasW32", kCanvasSlots);
constexpr auto kTextSlots = Table<6>({{5, {0, Ret::Int, true, "ToChar", ""}}});
constexpr drawfx::Iface kText = MakeIface("cIGZString", kTextSlots);

struct World {
    Fake framework, settings, commandLine, config, device, otherDevice, deviceEnum, cursor, begin, end, system, formats;
    Fake color, depth, canvas, lastMode;
    std::map<std::string, uint32_t> options;     // the configuration manager's, by property
    std::map<std::string, std::string> switches; // the command line's with a parameter, by name
    std::vector<cDisplayMode> modes;             // the display's
    cDisplayMode desktop;
    nGZGraphic4::cDeviceSettings deviceSettings;
    uint32_t deviceCount, deviceIndex, changedCount;
    uint32_t monitorWidth, monitorHeight;
    std::string lastModeText;
    bool modeSet;
};
World w;

uint32_t IsTextSwitchPresent(Fake &, const uint32_t *a)
{
    const auto found = w.switches.find(static_cast<cIGZString *>(At(a[0]))->ToChar());
    if (found == w.switches.end()) return 0xffffff00u;
    static_cast<cIGZString *>(At(a[1]))->FromChar(found->second.c_str());
    return 1;
}
uint32_t IsCharSwitchPresent(Fake &, const uint32_t *a)
{
    const auto found = w.switches.find(std::string(1, char(a[0])));
    if (found == w.switches.end()) return 0xffffff00u;
    static_cast<cIGZString *>(At(a[1]))->FromChar(found->second.c_str());
    return 1;
}
uint32_t GetIndexOfSwitch(Fake &, const uint32_t *a)
{
    return w.switches.count(std::string("has ") + char(a[0])) ? uint32_t(a[0] == 'f' ? 0 : 3) : uint32_t(-1);
}
uint32_t GetOptionSetting(Fake &, const uint32_t *a)
{
    NoteValue("default", a[2]);
    const auto found = w.options.find(static_cast<const char *>(At(a[1])));
    if (found == w.options.end()) return 0xffffff00u;
    std::memcpy(static_cast<uint8_t *>(At(a[2])) + 4, &found->second, 4);
    return 1;
}
uint32_t GetSettings(Fake &, const uint32_t *a)
{
    std::memcpy(At(a[0]), &w.deviceSettings, sizeof(w.deviceSettings));
    return a[0];
}
uint32_t GetAdapterDisplayMode(Fake &, const uint32_t *a)
{
    std::memcpy(At(a[0]), &w.desktop, sizeof(w.desktop));
    return a[0];
}
uint32_t GetDisplayModes(Fake &, const uint32_t *a)
{
    const Fake *const range[3] = {&w.cursor, &w.begin, &w.end};
    ++w.cursor.refs, ++w.begin.refs, ++w.end.refs;
    std::memcpy(At(a[0]), range, sizeof(range));
    return a[0];
}
uint32_t IsEqual(Fake &self, const uint32_t *a) { return At(a[0]) == &w.end && self.value[0] >= w.modes.size(); }
uint32_t GetMode(Fake &self, const uint32_t *a)
{
    std::memcpy(At(a[0]), &w.modes.at(self.value[0]), sizeof(cDisplayMode));
    return a[0];
}
uint32_t NextMode(Fake &self, const uint32_t *) { return ++self.value[0]; }
// The count is asked for before each device: it drops to changedCount after the first, as when one is unplugged.
uint32_t GetDeviceCount(Fake &self, const uint32_t *) { return self.value[0]++ == 0 ? w.deviceCount : w.changedCount; }
uint32_t GetDevice(Fake &, const uint32_t *a) { return uint32_t(uintptr_t(a[0] == w.deviceIndex ? &w.device : &w.otherDevice)); }
uint32_t TextOf(Fake &, const uint32_t *) { return uint32_t(uintptr_t(w.lastModeText.c_str())); }

bool __cdecl StandSetDesktopMode(int32_t device, nGZGraphic4::cIPixelFormat *color, nGZGraphic4::cIPixelFormat *depth,
                                 uint32_t backBuffers, uint32_t multisample, uint32_t quality, uint32_t flags)
{
    drawfx::Note("set desktop mode", {uint32_t(device), drawfx::Ptr(color), drawfx::Ptr(depth), backBuffers, multisample, quality, flags});
    return w.modeSet;
}
void *__cdecl StandFormats() { return &w.formats; }

HMONITOR const kPrimary = reinterpret_cast<HMONITOR>(uintptr_t(0x10001));
int WINAPI StandSystemMetrics(int index)
{
    drawfx::Note("system metrics", uint32_t(index));
    return index == SM_CXSCREEN ? 1600 : index == SM_CYSCREEN ? 900 : 1;
}
HMONITOR WINAPI StandMonitorFromPoint(POINT point, DWORD flags)
{
    drawfx::Note("monitor from point", {uint32_t(point.x), uint32_t(point.y), uint32_t(flags)});
    return kPrimary;
}
uint32_t NonZero(const void *data, size_t size) // how many bytes of `data` are not zero
{
    uint32_t count = 0;
    for (size_t i = 0; i < size; ++i) count += static_cast<const uint8_t *>(data)[i] != 0;
    return count;
}
BOOL WINAPI StandMonitorInfo(HMONITOR monitor, MONITORINFO *info)
{
    drawfx::Note("monitor info", {uint32_t(uintptr_t(monitor)), uint32_t(info->cbSize), NonZero(info, sizeof(MONITORINFOEXA))});
    std::memcpy(reinterpret_cast<MONITORINFOEXA *>(info)->szDevice, "display 2", 10);
    return TRUE;
}
BOOL WINAPI StandDisplaySettings(const char *device, DWORD which, DEVMODEA *mode)
{
    sgfx::NoteText("display settings of", device);
    drawfx::Note("display settings", {uint32_t(which), uint32_t(mode->dmSize), NonZero(mode, sizeof(*mode))});
    mode->dmPelsWidth = w.monitorWidth;
    mode->dmPelsHeight = w.monitorHeight;
    return TRUE;
}

void Build(uint32_t, drawfx::Cells &)
{
    MakeFramework(w.framework, 800);
    w.framework.Returns(21, &w.commandLine);
    MakeSettings(w.settings, 801);
    w.commandLine.Reset<kCmdLine>(802);
    w.commandLine.On(8, &IsTextSwitchPresent);
    w.commandLine.On(10, &IsCharSwitchPresent);
    w.commandLine.On(12, &GetIndexOfSwitch);
    w.config.Reset<kConfig>(803);
    w.config.On(15, &GetOptionSetting);
    w.device.Reset<kDevice>(804);
    w.device.On(33, &GetSettings);
    w.device.Returns(16, &w.deviceEnum);
    w.device.Returns(42, 0x20002u);
    w.otherDevice.Reset<kDevice>(805);
    w.deviceEnum.Reset<kEnum>(806);
    w.deviceEnum.On(6, &GetAdapterDisplayMode);
    w.deviceEnum.On(7, &GetDisplayModes);
    w.cursor.Reset<kIterator>(807);
    w.cursor.On(4, &IsEqual);
    w.cursor.On(5, &GetMode);
    w.cursor.On(6, &NextMode);
    w.begin.Reset<kIterator>(808);
    w.end.Reset<kIterator>(809);
    w.system.Reset<kSystem>(810);
    w.system.Returns(16, &w.formats);
    w.system.On(23, &GetDeviceCount);
    w.system.On(24, &GetDevice);
    w.formats.Reset<kFormats>(811);
    w.formats.Returns(6, &w.color);
    w.formats.Returns(11, &w.depth);
    w.color.Reset<kUnknown>(812);
    w.depth.Reset<kUnknown>(813);
    w.canvas.Reset<kCanvas>(814);
    w.lastMode.Reset<kText>(815);
    w.lastMode.On(5, &TextOf);
    gServices[{0x85522803, 0xa55227bb}] = &w.system;
    gServices[{0xfb6372ee, 0x5b637209}] = &w.canvas;
    w.options.clear();
    w.switches.clear();
    w.modes.clear();
    w.deviceSettings = {};
    w.deviceCount = w.changedCount = 1;
    w.deviceIndex = 0;
}

struct Scope : GameScope, TextScope {
    shape::StandIn setMode{0x18b440, &nGZGraphic4::SetDeviceDesktopMode, &StandSetDesktopMode};
    shape::StandIn formats{0x18acd0, &nGZGraphic4::GetPixelFormatsManagerCached, &StandFormats};
    ImportPatch metrics{0xd9a4a4, reinterpret_cast<const void *>(&StandSystemMetrics)};
    ImportPatch monitor{0xd9a4dc, reinterpret_cast<const void *>(&StandMonitorFromPoint)};
    ImportPatch info{0xd9a4e0, reinterpret_cast<const void *>(&StandMonitorInfo)};
    ImportPatch display{0xd9a564, reinterpret_cast<const void *>(&StandDisplaySettings)};
    Scope() : GameScope(w.framework) {}
};

// The object's block: the configuration manager, then the four sizes.
struct Settings {
    alignas(D) uint8_t block[D::kSize];

    Settings()
    {
        std::memset(block, 0xcd, sizeof(block));
        drawfx::AddRange(block, sizeof(block), 0x7a000000);
        Fake *const config = &w.config;
        std::memcpy(block + offsetof(D, mConfigManager), &config, sizeof(config));
    }
    D *operator->() { return reinterpret_cast<D *>(block); }
    void NoteResult()
    {
        const D &self = *reinterpret_cast<const D *>(block);
        drawfx::Note("mode", {self.mWidth, self.mHeight, self.mBitsPerPixel, self.mRefreshRate,
                              uint32_t(reinterpret_cast<const void *>(self.mConfigManager.mObject) == &w.config)});
        uint32_t head[2];
        std::memcpy(head, block, sizeof(head));
        drawfx::Note("head", {head[0], head[1]});
        NoteRefs({&w.framework, &w.settings, &w.commandLine, &w.config, &w.device, &w.otherDevice, &w.deviceEnum, &w.cursor,
                  &w.begin, &w.end, &w.system, &w.formats, &w.color, &w.depth, &w.canvas, &w.lastMode});
    }
};

uint32_t Pick(std::mt19937 &rng, std::initializer_list<uint32_t> values) { return values.begin()[rng() % values.size()]; }
uint32_t RandomWidth(std::mt19937 &rng) { return Pick(rng, {1280, 1280, 1920, 1920, 2560, 1279, 1281, 720, 1000, 16000, 16001, 0, 0xffffffffu}); }
uint32_t RandomHeight(std::mt19937 &rng) { return Pick(rng, {720, 720, 1080, 1080, 1440, 719, 721, 1280, 1920, 12000, 12001, 0, 0xffffffffu}); }
uint32_t RandomRate(std::mt19937 &rng) { return Pick(rng, {0, 60, 60, 75, 30, 29, 100, 101, 144, 0xffffffffu}); }

cDisplayMode RandomMode(std::mt19937 &rng)
{
    cDisplayMode mode{};
    if (rng() % 2) {
        static constexpr uint32_t kSizes[3][2] = {{1280, 720}, {1920, 1080}, {2560, 1440}};
        const auto &size = kSizes[rng() % 3];
        mode.mWidth = size[0], mode.mHeight = size[1];
        mode.mRefresh = Pick(rng, {0, 60, 75, 50});
    } else {
        mode.mWidth = RandomWidth(rng), mode.mHeight = RandomHeight(rng), mode.mRefresh = RandomRate(rng);
    }
    return mode;
}
void PlantDisplay(std::mt19937 &rng)
{
    w.desktop = RandomMode(rng);
    w.desktop.mRefresh = Pick(rng, {0, 50, 60, 75, 144});
    for (unsigned count = rng() % 12; count != 0; --count) w.modes.push_back(RandomMode(rng));
    w.monitorWidth = RandomWidth(rng), w.monitorHeight = RandomHeight(rng);
}
void PlantLimits(std::mt19937 &rng)
{
    if (rng() % 3 == 0) w.options["maxResWidth"] = Pick(rng, {1280, 1279, 1920, 2560, 0x80000000u});
    if (rng() % 3 == 0) w.options["maxResHeight"] = Pick(rng, {720, 719, 1080, 1440, 0x80000000u});
}
std::string SizeText(std::mt19937 &rng) { return std::to_string(RandomWidth(rng)) + "x" + std::to_string(RandomHeight(rng)); }

} // namespace

DIFF_TEST(TS_ConfigDevice_GetMonitorSize, 0xb6ed40)
{
    Scope scope;
    sgfx::CheckSides(ctx, "monitor size", 20, &Build, [](bool original, std::mt19937 &rng) {
        w.monitorWidth = rng(), w.monitorHeight = rng();
        uint32_t width = 1, height = 2;
        HMONITOR__ *const monitor = reinterpret_cast<HMONITOR__ *>(uintptr_t(rng()));
        (original ? GameAddress<decltype(D::GetMonitorSize)>(0xb6ed40) : &D::GetMonitorSize)(monitor, &width, &height);
        drawfx::Note("size", {width, height});
    });
}

DIFF_TEST(TS_ConfigDevice_PrimaryMonitor, 0xb6edd0)
{
    Scope scope;
    sgfx::CheckSides(ctx, "primary monitor", 1, &Build, [](bool original, std::mt19937 &) {
        HMONITOR__ *const monitor = (original ? GameAddress<decltype(D::PrimaryMonitor)>(0xb6edd0) : &D::PrimaryMonitor)();
        drawfx::Note("monitor", uint32_t(uintptr_t(monitor)));
    });
}

DIFF_TEST(TS_ConfigDevice_IsUsableMode, 0xb6ee60)
{
    Scope scope;
    sgfx::CheckSides(ctx, "usable mode", 2000, &Build, [](bool original, std::mt19937 &rng) {
        PlantLimits(rng);
        Settings self;
        const cDisplayMode mode = RandomMode(rng);
        const bool usable = original ? reinterpret_cast<bool(__thiscall *)(void *, const cDisplayMode *)>(
                                           GameAddress<void>(0xb6ee60))(self.block, &mode)
                                     : self->IsUsableMode(mode);
        drawfx::Note("usable", usable);
        self.NoteResult();
    });
}

DIFF_TEST(TS_ConfigDevice_ChooseFullscreenMode, 0xb6ef30)
{
    Scope scope;
    sgfx::CheckSides(ctx, "fullscreen mode", 2000, &Build, [](bool original, std::mt19937 &rng) {
        PlantLimits(rng);
        PlantDisplay(rng);
        Settings self;
        const cDisplayMode wanted = RandomMode(rng);
        self->mWidth = wanted.mWidth, self->mHeight = wanted.mHeight, self->mRefreshRate = wanted.mRefresh;
        auto *const device = reinterpret_cast<nGZGraphic4::cIDeviceDX *>(&w.device);
        if (original) reinterpret_cast<void(__thiscall *)(void *, void *)>(GameAddress<void>(0xb6ef30))(self.block, device);
        else self->ChooseFullscreenMode(device);
        self.NoteResult();
    });
}

DIFF_TEST(TS_ConfigDevice_ReadDisplayMode, 0xb6f140)
{
    Scope scope;
    sgfx::CheckSides(ctx, "display mode", 3000, &Build, [](bool original, std::mt19937 &rng) {
        PlantLimits(rng);
        PlantDisplay(rng);
        if (Chance(rng, 3)) w.switches["has f"];
        if (Chance(rng, 2)) w.switches["has w"];
        if (rng() % 4) w.options["defaultResWidth"] = Pick(rng, {0, 1280, 1920, 100});
        if (rng() % 4) w.options["defaultResHeight"] = Pick(rng, {0, 720, 1080, 100});
        if (rng() % 2) {
            gSettings["activeDeviceDisplayMode"] = uint32_t(uintptr_t(&w.lastMode));
            w.lastModeText = SizeText(rng) + "x" + std::to_string(Pick(rng, {16, 32}));
            if (rng() % 5) w.lastModeText += "x" + std::to_string(RandomRate(rng));
        }
        if (Chance(rng, 3)) w.switches["r"] = Chance(rng, 5) ? std::string("1920") : SizeText(rng);
        if (Chance(rng, 3)) w.switches["maxHz"] = Chance(rng, 5) ? std::string("fast") : std::to_string(RandomRate(rng));

        Settings self;
        auto *const device = reinterpret_cast<nGZGraphic4::cIDeviceDX *>(&w.device);
        bool windowed = true;
        if (original)
            reinterpret_cast<void(__thiscall *)(void *, void *, void *, uint32_t, bool *)>(GameAddress<void>(0xb6f140))(
                self.block, nullptr, device, 7, &windowed);
        else self->ReadDisplayMode(nullptr, device, 7, &windowed);
        drawfx::Note("windowed", windowed);
        self.NoteResult();
    });
}

DIFF_TEST(TS_ConfigDevice_SetDeviceMode, 0xb6fb30)
{
    Scope scope;
    sgfx::CheckSides(ctx, "set device mode", 2000, &Build, [](bool original, std::mt19937 &rng) {
        PlantSetting(rng, "deviceVsynch", {0, 1, 2});
        PlantSetting(rng, "antialiasingSupport", {0, 1, 1, 1, 2});
        PlantSetting(rng, "antialiasingQuality", {0, 1, 2, 5, 0xffffffffu});
        PlantSetting(rng, "dynamicRenderStrategy", {0, 1, 2});
        PlantSetting(rng, "clipToActiveMonitor", {0, 1, 2});
        w.deviceSettings.mBackBufferCount = rng() % 4;
        w.deviceSettings.mMultisampleType = rng() % 17;
        w.deviceSettings.mMultisampleQuality = rng() % 4;
        w.deviceSettings.mFlags = rng();
        w.deviceCount = Pick(rng, {0, 1, 2, 3, 3, 3, 0x80000000u});
        w.changedCount = rng() % 5 ? w.deviceCount : 1;
        w.deviceIndex = rng() % 4;
        w.modeSet = rng() % 2 != 0;
        Settings self;
        const cDisplayMode mode = RandomMode(rng);
        const auto run = original ? GameAddress<decltype(D::SetDeviceMode)>(0xb6fb30) : &D::SetDeviceMode;
        const bool done = run(reinterpret_cast<nGZGraphic4::cIDeviceDX *>(&w.device), &mode, nullptr, rng() % 2 != 0);
        drawfx::Note("done", done);
        self.NoteResult();
    });
}

DIFF_TEST(TS_ConfigDevice_RecordActiveDisplayMode, 0xb70030)
{
    Scope scope;
    sgfx::CheckSides(ctx, "record mode", 60, &Build, [](bool original, std::mt19937 &rng) {
        Settings self;
        self->mWidth = rng(), self->mHeight = rng() % 4000, self->mBitsPerPixel = rng() % 64, self->mRefreshRate = RandomRate(rng);
        if (original) reinterpret_cast<void(__thiscall *)(void *, void *)>(GameAddress<void>(0xb70030))(self.block, nullptr);
        else self->RecordActiveDisplayMode(nullptr);
        self.NoteResult();
    });
}
