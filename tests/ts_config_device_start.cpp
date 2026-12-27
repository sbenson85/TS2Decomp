// Differential test of cTSConfigDeviceSettings::StartDevice 0xb6f5e0 (lane 261222zf; src/ts/cTSConfigDevice.h): which
// display device the game starts on.
//
// Each side runs on a block laid out as the object, whose vtable holds a stand-in for ConfigureDevice (slot 16) alone. The
// framework, command line, graphic system, devices and configuration managers are logging fakes; which devices work is
// drawn per case, as are the active one, the -dev switch and the number of devices, which may change while it looks. The
// image's sscanf is the toolchain's (tests/ts_config_fx.h, TextScope).
//
// Narrowings: the graphic system is always there (ORIGINAL-BUG in src: used unchecked) and so is the configuration manager
// (Startup passes the one it made); GetActiveDevice is a getter, not noted: the original also asks it, and drops the answer,
// after the command line's device worked.
#include "ts_config_fx.h"

#include "ts/cTSConfigDevice.h"

namespace {

using namespace configfx;
using D = cTSConfigDeviceSettings;

constexpr int kDevices = 5;

constexpr auto kCmdLineSlots = Table<9>({{8, {3, Ret::Int, true, "IsSwitchPresent(text)", "Sab"}}});
constexpr drawfx::Iface kCmdLine = MakeIface("cIGZCmdLine", kCmdLineSlots);
constexpr auto kSystemSlots = Table<25>({{8, {3, Ret::Int, true, "Connect", "uau"}},
                                         {23, {0, Ret::Int, true, "GetDeviceCount", ""}},
                                         {24, {1, Ret::Int, true, "GetDevice", "u"}}});
constexpr drawfx::Iface kSystem = MakeIface("cIGraphicSystemDX", kSystemSlots);

struct World {
    Fake framework, commandLine, system, devices[kDevices];
    const char *parameter; // of -dev; null: not given
    int32_t deviceCount, laterCount;
    int32_t active;
    uint32_t configured, starts; // the devices that detection could configure, and that start: a bit each
};
World w;

bool Has(uint32_t set, int32_t index) { return (set >> (index & 31)) & 1; }

struct FakeConfig : cITSConfigurationManager {
    const char *name;
    int32_t refs = 1;
    explicit FakeConfig(const char *name) : name(name) {}
    void Say(const char *what, int32_t value = 0)
    {
        sgfx::NoteText("configuration manager", name);
        drawfx::Note(what, uint32_t(value));
    }
    bool QueryInterface(uint32_t, void **) override { std::abort(); }
    uint32_t AddRef() override { Say("AddRef"); return ++refs; }
    uint32_t Release() override { Say("Release"); return --refs; }
    uint8_t Init() override { std::abort(); }
    uint8_t Shutdown() override { std::abort(); }
    void DetectAndConfigure() override { Say("DetectAndConfigure"); }
    uint8_t IsDeviceConfigured(int32_t index) override { Say("IsDeviceConfigured", index); return Has(w.configured, index); }
    uint8_t GetUploadTarget(cIGZString *, cIGZString *, cIGZString *) override { std::abort(); }
    void SelectDevice(int32_t index) override { Say("SelectDevice", index); }
    void RestoreDevice(int32_t) override { std::abort(); }
    int32_t GetActiveDevice() override { return w.active; }
    void SetActiveDevice(void *) override { std::abort(); }
    void SetCurrentDevice(int32_t index) override { Say("SetCurrentDevice", index); }
    void SetOptionValue(const char *, uint32_t) override { std::abort(); }
    void GetOptionValue(const char *, uint32_t *) override { std::abort(); }
    uint8_t GetOptionSetting(const char *, const char *, void *) override { std::abort(); }
    void GetSavedOptionValue(const char *, uint32_t *) override { std::abort(); }
    void SetListener(cIGZUnknown *) override { std::abort(); }
    void NotifyListener(const char *, const cIGZAny *) override { std::abort(); }
};

uint32_t IsSwitchPresent(Fake &, const uint32_t *a)
{
    if (!w.parameter) return 0xffffff00u;
    static_cast<cIGZString *>(At(a[1]))->FromChar(w.parameter);
    return 1;
}
uint32_t GetDeviceCount(Fake &self, const uint32_t *) { return uint32_t(self.value[0]++ == 0 ? w.deviceCount : w.laterCount); }
uint32_t GetDevice(Fake &, const uint32_t *a) { return uint32_t(uintptr_t(a[0] < kDevices ? &w.devices[a[0]] : nullptr)); }

uint8_t __fastcall StandConfigureDevice(void *, void *, cITSConfigurationManager *configManager, void *device, uint32_t chosen)
{
    static_cast<FakeConfig *>(configManager)->Say("ConfigureDevice", int32_t(chosen));
    const auto index = static_cast<Fake *>(device) - w.devices;
    drawfx::Note("device", uint32_t(index));
    return Has(w.starts, int32_t(index));
}

void Build(uint32_t, drawfx::Cells &)
{
    MakeFramework(w.framework, 800);
    w.framework.Returns(21, &w.commandLine);
    w.commandLine.Reset<kCmdLine>(802);
    w.commandLine.On(8, &IsSwitchPresent);
    w.system.Reset<kSystem>(810);
    w.system.On(23, &GetDeviceCount);
    w.system.On(24, &GetDevice);
    for (int i = 0; i < kDevices; ++i) w.devices[i].Reset<kUnknown>(820 + i);
    gServices[{0x85522803, 0xa55227bb}] = &w.system;
}

struct Scope : GameScope, TextScope {
    Scope() : GameScope(w.framework) {}
};

} // namespace

DIFF_TEST(TS_ConfigDevice_StartDevice, 0xb6f5e0)
{
    Scope scope;
    sgfx::CheckSides(ctx, "start device", 4000, &Build, [](bool original, std::mt19937 &rng) {
        static constexpr const char *kParameters[] = {"0", "1", "2", "3", "4", "4294967295", "-1", "", "x", " 2x"};
        w.parameter = rng() % 3 ? kParameters[rng() % 10] : nullptr;
        w.deviceCount = int32_t(rng() % (kDevices + 1));
        w.laterCount = rng() % 5 ? w.deviceCount : int32_t(rng() % (kDevices + 1));
        w.active = int32_t(rng() % (kDevices + 1)) - 1;
        w.configured = rng() % 3 ? rng() | rng() : rng();
        w.starts = rng() % 4 ? rng() & rng() : rng();

        void *vtable[17] = {};
        vtable[16] = reinterpret_cast<void *>(&StandConfigureDevice);
        FakeConfig config("the new one"), other("the old one");
        FakeConfig *const held = rng() % 3 == 0 ? &config : rng() % 2 ? &other : nullptr;
        alignas(D) uint8_t block[D::kSize];
        std::memset(block, 0xcd, sizeof(block));
        void *const table = vtable;
        cITSConfigurationManager *const heldFace = held;
        std::memcpy(block, &table, sizeof(table));
        std::memcpy(block + offsetof(D, mConfigManager), &heldFace, sizeof(heldFace));
        drawfx::AddRange(block, sizeof(block), 0x7a000000);

        cITSConfigurationManager *const face = &config;
        const bool started = original ? reinterpret_cast<bool(__thiscall *)(void *, void *)>(GameAddress<void>(0xb6f5e0))(block, face)
                                      : reinterpret_cast<D *>(block)->StartDevice(static_cast<cTSConfigurationManager *>(face));
        drawfx::Note("started", started);
        uint32_t words[D::kSize / 4];
        std::memcpy(words, block, sizeof(words));
        drawfx::Note("object", {uint32_t(words[0] == uint32_t(uintptr_t(table))), words[1],
                                uint32_t(words[2] == uint32_t(uintptr_t(face))), words[3], words[4], words[5], words[6]});
        drawfx::Note("counts", {uint32_t(config.refs), uint32_t(other.refs)});
        NoteRefs({&w.framework, &w.commandLine, &w.system});
    });
}
