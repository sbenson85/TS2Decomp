#pragma once
// cTSConfigDeviceSettings (0x1c bytes, game vtable 0xe8962c, 17 slots) and its concrete subclass cTSConfigDevice
// (0x1c bytes, game vtable 0xe99b6c, 17 slots; embedded in cTSStartupController): configures the graphics device and
// window from the configuration manager's settings during start-up, and listens for DevicesChanged (0x1bf6e8a1) to
// re-run configuration detection.
//
// Standalone shape (docs/standalone-shape.md, lane 261217q): real polymorphic C++ classes deriving from
// nGZEvent::cAbstractBehaviorTypeST<cITSConfigDeviceSettings, cTSConfigDeviceSettingsTraits>; compiler emits the
// vtables. The only construction site in the game is cTSStartupController::cTSStartupController (0xc3d078, hooked),
// so every cTSConfigDevice carries our vtable and all slots and helpers are in effect through callers.
// RVAs are 1.18.0.187.
#include "gz/cAbstractBehaviorTypeST.h"
#include "gz/cGZEventReflector.h"
#include "ts/TSBehaviorCopies.h"
#include "ts/cTSConfigurationManager.h"

#include <cstddef>
#include <cstdint>

namespace nGZGraphic4 {
class cIDeviceDX;
class cIPixelFormat;
struct cDisplayMode;
} // namespace nGZGraphic4

struct HMONITOR__; // <windows.h>'s HMONITOR

// cITSConfigDeviceSettings: no slots beyond nGZEvent::cIAbstractBehavior (slots 0-14); the deleting destructor from
// cAbstractBehaviorTypeST lands at slot 15.
class cITSConfigDeviceSettings : public nGZEvent::cIAbstractBehavior {};

// The cITSConfigDeviceSettings event attribute registry (0xb6f910, holder 0xb6e5a0): base events plus DevicesChanged
// (0x1bf6e8a1).
struct cTSConfigDeviceSettingsRegistry {
    static constexpr nGZEvent::cEventAttribute kDevicesChanged = {0x1bf6e8a1u, "DevicesChanged", 1u, 0x7b256782u, 2u, 4u};

    __declspec(noinline) static nGZEvent::cEventAttributeMap *__cdecl RegistryFor(
        uint32_t id, const nGZEvent::cEventAttribute *attribute); // 0xb6f910 + 0xb6e5a0
    static nGZEvent::cEventAttributeMap *Registry();
    static void ResetRegistryForTest();
};

struct cTSConfigDeviceSettingsTraits {
    static nGZEvent::cIConnectionManager *&EventManagerCell() { return ts2_rva_10fc5fc; }
    static nGZEvent::cEventAttributeMap *Registry() { return cTSConfigDeviceSettingsRegistry::Registry(); }
};

class cTSConfigDeviceSettings
    : public nGZEvent::cAbstractBehaviorTypeST<cITSConfigDeviceSettings, cTSConfigDeviceSettingsTraits> {
    using Behavior = nGZEvent::cAbstractBehaviorTypeST<cITSConfigDeviceSettings, cTSConfigDeviceSettingsTraits>;

public:
    static constexpr size_t kSize = 0x1c;
    static constexpr uint32_t kDevicesChangedEvent = 0x1bf6e8a1u;

    cTSConfigDeviceSettings();           // 0xb6e6b0
    ~cTSConfigDeviceSettings() override; // 0xb6e720 (deleting dtor 0xb6e7f0, slot 15)
    cTSConfigDeviceSettings(const cTSConfigDeviceSettings &) = delete;
    cTSConfigDeviceSettings &operator=(const cTSConfigDeviceSettings &) = delete;

    // cIAbstractBehavior slot 3 (0xb6ee20): base OnEvent, then on DevicesChanged calls DetectAndConfigure on mConfigManager.
    void OnEvent(uint32_t type, uint32_t arg1, void *data, cIGZUnknown *arg3) override;

    // Slot 16 (_purecall in cTSConfigDeviceSettings, 0xc3fbf2 in cTSConfigDevice).
    virtual bool ConfigureDevice(cTSConfigurationManager *configManager, nGZGraphic4::cIDeviceDX *device,
                                 uint32_t arg3) = 0;

    // 0xb6f5e0: start-up's display device. Keeps `configManager` (counted), has it detect the devices, listens for
    // DevicesChanged and brings up a device (ConfigureDevice): the command line's (-dev<index>), else the one active
    // before, else the first that works; the configuration manager then applies that device's settings. False when no
    // device works.
    bool StartDevice(cTSConfigurationManager *configManager);

    // 0xb6f140: chooses the size, refresh rate and windowed or fullscreen (`windowed`) to start with: the configuration
    // manager's default, then the mode used last time, then the command line's, kept within the allowed limits. In
    // fullscreen ChooseFullscreenMode then settles on a mode the display has. The first and third arguments are unused.
    void ReadDisplayMode(cTSConfigurationManager *configManager, nGZGraphic4::cIDeviceDX *device, uint32_t arg3,
                         bool *windowed);
    // 0xb6ef30: the display's mode of the chosen size (and rate, if it has one); 1280x720 when there is none.
    void ChooseFullscreenMode(nGZGraphic4::cIDeviceDX *device);
    // 0xb6ee60: whether `mode` is within the size limits, wider than it is high, and at a refresh rate we accept.
    bool IsUsableMode(const nGZGraphic4::cDisplayMode &mode) const;

    bool ApplyFullscreenMode(nGZGraphic4::cIDeviceDX *device); // 0xb6fed0
    bool ApplyWindowedMode(nGZGraphic4::cIDeviceDX *device);   // 0xb6ff60
    // 0xb6fb30: sizes the window for `mode` and makes `device` current in the desktop's mode, with the settings' vertical
    // sync, antialiasing and swap method. False when the graphic system does not know the device or the device refuses.
    // The last two arguments are unused.
    static bool __cdecl SetDeviceMode(nGZGraphic4::cIDeviceDX *device, const nGZGraphic4::cDisplayMode *mode,
                                      nGZGraphic4::cIPixelFormat *format, bool fullscreen);
    // 0xb70030: keeps the mode in the settings ("activeDeviceDisplayMode") for the next start. The argument is unused.
    void RecordActiveDisplayMode(nGZGraphic4::cIDeviceDX *device);

    static HMONITOR__ *PrimaryMonitor();                                                    // 0xb6edd0
    static void __cdecl GetMonitorSize(HMONITOR__ *monitor, uint32_t *width, uint32_t *height); // 0xb6ed40: its current mode

    tsconfig::CountedMember<cITSConfigurationManager> mConfigManager; // +0x08
    uint32_t mWidth = 0;                                              // +0x0c
    uint32_t mHeight = 0;                                             // +0x10
    uint32_t mBitsPerPixel = 0;                                       // +0x14
    uint32_t mRefreshRate = 0;                                        // +0x18
};
static_assert(offsetof(cTSConfigDeviceSettings, mConfigManager) == 0x08, "cTSConfigDeviceSettings +0x08");
static_assert(offsetof(cTSConfigDeviceSettings, mWidth) == 0x0c, "cTSConfigDeviceSettings +0x0c");
static_assert(offsetof(cTSConfigDeviceSettings, mHeight) == 0x10, "cTSConfigDeviceSettings +0x10");
static_assert(offsetof(cTSConfigDeviceSettings, mBitsPerPixel) == 0x14, "cTSConfigDeviceSettings +0x14");
static_assert(offsetof(cTSConfigDeviceSettings, mRefreshRate) == 0x18, "cTSConfigDeviceSettings +0x18");
static_assert(sizeof(cTSConfigDeviceSettings) == cTSConfigDeviceSettings::kSize, "cTSConfigDeviceSettings size");

class cTSConfigDevice : public cTSConfigDeviceSettings {
public:
    static constexpr uint32_t kVTable = 0xe99b6c;
    static const void *OwnVTable();

    cTSConfigDevice() = default;
    ~cTSConfigDevice() override = default; // slot 15 (0xc3d2d5)
    cTSConfigDevice(const cTSConfigDevice &) = delete;
    cTSConfigDevice &operator=(const cTSConfigDevice &) = delete;

    // Slot 16 (0xc3fbf2): reads display mode, configures canvas window flags/size/monitor, applies fullscreen or windowed mode.
    bool ConfigureDevice(cTSConfigurationManager *configManager, nGZGraphic4::cIDeviceDX *device,
                         uint32_t arg3) override;
};
static_assert(sizeof(cTSConfigDevice) == cTSConfigDeviceSettings::kSize, "cTSConfigDevice size");

extern "C" const uint8_t ts2_cTSConfigDevice_vftable;
#pragma comment(linker, "/alternatename:_ts2_cTSConfigDevice_vftable=??_7cTSConfigDevice@@6B@")
inline const void *cTSConfigDevice::OwnVTable() { return &ts2_cTSConfigDevice_vftable; }
