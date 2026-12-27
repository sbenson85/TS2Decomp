#include "ts/cTSConfigDevice.h"

#include "game/import_slots.h"
#include "gz/GraphicModeSearch.h"
#include "gz/GraphicServices.h"
#include "gz/cCanvasW32.h"
#include "gz/cDeviceDX.h"
#include "gz/cDeviceEnum.h"
#include "gz/cGZAny.h"
#include "gz/cGZPropertySet.h"
#include "gz/cGraphicSystemDX.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIPixelFormatsManager.h"
#include "rz/RZAutoRef.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZCmdLine.h"
#include "rz/cRZString.h"

#include <cstdio>
#include <optional>

#include <windows.h>

#pragma warning(disable : 4996) // sscanf, as the game calls it

namespace {

// GetSystemMetrics has a slot of ours (game/import_slots.h); the other three are found by their import address.
constexpr IatSlot kIatGetSystemMetrics = &ts2_rva_d9a4a4;
constexpr IatSlot kIatMonitorFromPoint = &ts2_rva_d9a4dc;
constexpr IatSlot kIatGetMonitorInfoA = &ts2_rva_d9a4e0;
constexpr IatSlot kIatEnumDisplaySettingsA = &ts2_rva_d9a564;

constexpr uint32_t kGraphicSystemClassId = 0x85522803u;
constexpr uint32_t kGraphicSystemIid = 0xa55227bbu;
constexpr uint32_t kSettingsClassId = 0x0ac1887eu;
constexpr uint32_t kSettingsIid = 0x4bb0d269u;
constexpr uint32_t kCanvasClassId = 0xfb6372eeu;
constexpr uint32_t kCanvasIid = 0x5b637209u;

constexpr char kClipToActiveMonitor[] = "clipToActiveMonitor"; // 0xe89680
constexpr int32_t kMinWindowWidth = 1280;                      // 0x500
constexpr int32_t kMinWindowHeight = 720;                      // 0x2d0

constexpr char kActiveDisplayMode[] = "activeDeviceDisplayMode"; // "<width>x<height>x<bits>x<refresh rate>"
constexpr char kScreenModeOption[] = "ScreenModeResolution";     // the configuration manager's option for the sizes
constexpr uint32_t kMinWidth = kMinWindowWidth;
constexpr uint32_t kMinHeight = kMinWindowHeight;
constexpr uint32_t kDefaultMaxWidth = 16000;
constexpr uint32_t kDefaultMaxHeight = 12000;
constexpr uint32_t kMinRefreshRate = 30;
constexpr uint32_t kMaxRefreshRate = 100;

std::optional<nGZEvent::cEventAttributeMap> gConfigDeviceSettingsRegistry;

void AcquireGraphicSystem(RZAutoRef &out)
{
    out.mObject = nullptr;
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(kGraphicSystemClassId, kGraphicSystemIid, &out.mObject);
}

void AcquireSettings(ScopedRef &out)
{
    out.mObject = nullptr;
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(kSettingsClassId, kSettingsIid, &out.mObject);
}

void AcquireCanvas(RZAutoRef &out)
{
    out.mObject = nullptr;
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(kCanvasClassId, kCanvasIid, &out.mObject);
}

// The graphic system, held for a scope.
// ORIGINAL-BUG: StartDevice (0xb6f5e0) uses it without a null check.
struct GraphicSystemRef : RZAutoRef {
    GraphicSystemRef() { AcquireGraphicSystem(*this); }
    GraphicSystemRef(const GraphicSystemRef &) = delete;
    GraphicSystemRef &operator=(const GraphicSystemRef &) = delete;
    ~GraphicSystemRef() { ReleaseObject(); }
};

// The settings service, held for a scope.
struct SettingsRef : ScopedRef {
    SettingsRef() { AcquireSettings(*this); }
    SettingsRef(const SettingsRef &) = delete;
    SettingsRef &operator=(const SettingsRef &) = delete;
    ~SettingsRef() { ReleaseObject(); }
};

// The setting `name` into `value`, which keeps what it has when there is no such setting.
// ORIGINAL-BUG: the settings service is not null-checked.
template <class Value> bool ReadSetting(const ScopedRef &settings, const char *name, Value &value)
{
    GZServiceString key(name);
    return static_cast<cIGZPropertySetString *>(settings.mObject)->GetPropertyValue(&key, &value);
}

// The largest size the configuration allows.
struct SizeLimits {
    uint32_t mMaxWidth;
    uint32_t mMaxHeight;

    explicit SizeLimits(cITSConfigurationManager *configManager)
    {
        gz::AnyUint32 maxWidth(kDefaultMaxWidth);
        configManager->GetOptionSetting(kScreenModeOption, "maxResWidth", &maxWidth);
        gz::AnyUint32 maxHeight(kDefaultMaxHeight);
        configManager->GetOptionSetting(kScreenModeOption, "maxResHeight", &maxHeight);
        mMaxWidth = maxWidth.mValue;
        mMaxHeight = maxHeight.mValue;
    }

    bool Allow(uint32_t width, uint32_t height) const
    {
        return width >= kMinWidth && width <= mMaxWidth && height >= kMinHeight && height <= mMaxHeight;
    }
};

// Zero leaves the rate to the display.
bool IsUsableRefreshRate(uint32_t rate) { return rate == 0 || (rate >= kMinRefreshRate && rate <= kMaxRefreshRate); }

// The graphic system's index of `device`, -1 when it is not one of its devices.
int32_t FindDeviceIndex(nGZGraphic4::cIGraphicSystemDX *graphicSystem, nGZGraphic4::cIDeviceDX *device)
{
    for (int32_t i = 0; i < static_cast<int32_t>(graphicSystem->GetDeviceCount()); ++i) {
        if (graphicSystem->GetDevice(static_cast<uint32_t>(i)) == device) return i;
    }
    return -1;
}

constexpr int32_t kNoDevice = -1;

// Finds a device that detection could configure and that `settings` can start in a display mode: the command line's
// (-dev<index>) if it works, else the one that was active before, else the first that does. kNoDevice when none does.
int32_t FindUsableDevice(cTSConfigDeviceSettings &settings, cTSConfigurationManager *configManager,
                         nGZGraphic4::cIGraphicSystemDX *graphicSystem)
{
    const auto starts = [&](int32_t index, nGZGraphic4::cIDeviceDX *device, uint32_t chosen) {
        configManager->SetCurrentDevice(index);
        return configManager->IsDeviceConfigured(index) && settings.ConfigureDevice(configManager, device, chosen);
    };
    const auto deviceCount = [&] { return static_cast<int32_t>(graphicSystem->GetDeviceCount()); };

    int32_t wanted = kNoDevice;
    cRZString parameter;
    if (RZFramework()->CommandLine()->IsSwitchPresent(cRZString("dev"), parameter, true) &&
        std::sscanf(parameter.ToChar(), "%u", &wanted) == 1 && wanted >= 0 && wanted < deviceCount() &&
        starts(wanted, graphicSystem->GetDevice(wanted), 1))
        return wanted;

    const int32_t active = configManager->GetActiveDevice();
    if (active != kNoDevice && active != wanted && starts(active, graphicSystem->GetDevice(active), 1)) return active;

    for (int32_t i = 0; i < deviceCount(); ++i) {
        nGZGraphic4::cIDeviceDX *const device = graphicSystem->GetDevice(i);
        if (i != active && i != wanted && starts(i, device, 0)) return i;
    }
    return kNoDevice;
}

} // namespace

nGZEvent::cEventAttributeMap *__cdecl cTSConfigDeviceSettingsRegistry::RegistryFor(
    uint32_t id, const nGZEvent::cEventAttribute *attribute)
{
    if (!gConfigDeviceSettingsRegistry) {
        nGZEvent::cAbstractBehaviorType::RegisterBaseEvents();
        const nGZEvent::cEventAttribute defaults = nGZEvent::behavior_mt::DefaultAttribute();
        gConfigDeviceSettingsRegistry.emplace(*nGZEvent::cAbstractBehaviorType::RegistryFor(0, &defaults));
        (*gConfigDeviceSettingsRegistry)[kDevicesChanged.mId] = kDevicesChanged;
    }
    if (id != 0) (*gConfigDeviceSettingsRegistry)[id] = *attribute;
    return &*gConfigDeviceSettingsRegistry;
}

nGZEvent::cEventAttributeMap *cTSConfigDeviceSettingsRegistry::Registry()
{
    const nGZEvent::cEventAttribute defaults = nGZEvent::behavior_mt::DefaultAttribute();
    return RegistryFor(0, &defaults);
}

void cTSConfigDeviceSettingsRegistry::ResetRegistryForTest() { gConfigDeviceSettingsRegistry.reset(); }

cTSConfigDeviceSettings::cTSConfigDeviceSettings() = default;

cTSConfigDeviceSettings::~cTSConfigDeviceSettings()
{
    RZAutoRef graphicSystem{nullptr};
    AcquireGraphicSystem(graphicSystem);
    if (graphicSystem.mObject != nullptr && mConfigManager.mObject != nullptr) {
        static_cast<nGZEvent::cIAbstractBehavior *>(graphicSystem.mObject)
            ->Disconnect(kDevicesChangedEvent, this, kDevicesChangedEvent);
    }
    if (cITSConfigurationManager *const old = mConfigManager.mObject) {
        mConfigManager.mObject = nullptr;
        old->Release();
    }
    graphicSystem.ReleaseObject();
}

void cTSConfigDeviceSettings::OnEvent(uint32_t type, uint32_t arg1, void *data, cIGZUnknown *arg3)
{
    Behavior::OnEvent(type, arg1, data, arg3);
    if (type == kDevicesChangedEvent && mConfigManager.mObject != nullptr) {
        mConfigManager.mObject->DetectAndConfigure();
    }
}

bool cTSConfigDeviceSettings::StartDevice(cTSConfigurationManager *configManager)
{
    if (mConfigManager.mObject != configManager) {
        configManager->AddRef();
        cITSConfigurationManager *const old = mConfigManager.mObject;
        mConfigManager.mObject = configManager;
        if (old) old->Release();
    }
    configManager->DetectAndConfigure();

    const GraphicSystemRef graphicSystem;
    auto *const system = static_cast<nGZGraphic4::cIGraphicSystemDX *>(graphicSystem.mObject);
    system->Connect(kDevicesChangedEvent, this, kDevicesChangedEvent);

    const int32_t index = FindUsableDevice(*this, configManager, system);
    if (index == kNoDevice) return false;
    configManager->SelectDevice(index);
    return true;
}

HMONITOR__ *cTSConfigDeviceSettings::PrimaryMonitor()
{
    return ImportSlot<decltype(&::MonitorFromPoint), kIatMonitorFromPoint>()(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY);
}

void __cdecl cTSConfigDeviceSettings::GetMonitorSize(HMONITOR__ *monitor, uint32_t *width, uint32_t *height)
{
    MONITORINFOEXA info{};
    info.cbSize = sizeof(info);
    ImportSlot<decltype(&::GetMonitorInfoA), kIatGetMonitorInfoA>()(monitor, &info);

    DEVMODEA mode{};
    mode.dmSize = sizeof(mode);
    ImportSlot<decltype(&::EnumDisplaySettingsA), kIatEnumDisplaySettingsA>()(info.szDevice,
                                                                              ENUM_CURRENT_SETTINGS, &mode);
    *width = mode.dmPelsWidth;
    *height = mode.dmPelsHeight;
}

bool cTSConfigDeviceSettings::IsUsableMode(const nGZGraphic4::cDisplayMode &mode) const
{
    const SizeLimits limits(mConfigManager.mObject);
    return limits.Allow(mode.mWidth, mode.mHeight) && mode.mHeight < mode.mWidth && IsUsableRefreshRate(mode.mRefresh);
}

void cTSConfigDeviceSettings::ChooseFullscreenMode(nGZGraphic4::cIDeviceDX *device)
{
    auto *deviceEnum = static_cast<nGZGraphic4::cIDeviceEnum *>(device->GetDeviceEnumConst());
    // Besides the rate asked for, the desktop's will do, unless it is the faster one.
    uint32_t desktopRate = deviceEnum->GetAdapterDisplayMode().mRefresh;
    if (mRefreshRate != 0 && mRefreshRate < desktopRate) desktopRate = 0;

    auto *const formats =
        static_cast<nGZGraphic4::cIPixelFormatsManager *>(nGZGraphic4::GetPixelFormatsManagerCached());
    nGZGraphic4::cIPixelFormat *const format = formats->GetARGB(32, 0, 8, 8, 8);

    std::optional<nGZGraphic4::cDisplayMode> chosen;
    uint32_t smallestModeRate = 0; // of the first 1280x720 mode that has one
    deviceEnum = static_cast<nGZGraphic4::cIDeviceEnum *>(device->GetDeviceEnumConst());
    const nGZGraphic4::cDisplayModeRange modes = deviceEnum->GetDisplayModes(format);
    for (; !modes.mCurrent->IsEqual(modes.mEnd); modes.mCurrent->Next()) {
        const nGZGraphic4::cDisplayMode mode = modes.mCurrent->Get();
        if (!IsUsableMode(mode)) continue;
        if (smallestModeRate == 0 && mode.mWidth == kMinWidth && mode.mHeight == kMinHeight)
            smallestModeRate = mode.mRefresh;
        if (mode.mWidth == mWidth && mode.mHeight == mHeight &&
            (mode.mRefresh == mRefreshRate || mode.mRefresh == 0 || mode.mRefresh == desktopRate))
            chosen = mode;
    }
    if (modes.mEnd) modes.mEnd->Release();
    if (modes.mBegin) modes.mBegin->Release();
    if (modes.mCurrent) modes.mCurrent->Release();

    if (chosen) {
        mWidth = chosen->mWidth;
        mHeight = chosen->mHeight;
        mRefreshRate = chosen->mRefresh;
    } else {
        mWidth = kMinWidth;
        mHeight = kMinHeight;
        mRefreshRate = smallestModeRate;
    }
}

void cTSConfigDeviceSettings::ReadDisplayMode(cTSConfigurationManager *, nGZGraphic4::cIDeviceDX *device, uint32_t,
                                              bool *windowed)
{
    *windowed = false;
    mWidth = kMinWidth;
    mHeight = kMinHeight;
    mBitsPerPixel = 0;
    mRefreshRate = 0;

    const cIGZCmdLine *const commandLine = RZFramework()->CommandLine();
    if (commandLine->GetIndexOfSwitch('f', 0) >= 0) *windowed = false;
    if (commandLine->GetIndexOfSwitch('w', 0) >= 0) *windowed = true;

    // The configuration's default, where zero stands for the primary display's size.
    cITSConfigurationManager *const configuration = mConfigManager.mObject;
    gz::AnyUint32 defaultWidth(0);
    gz::AnyUint32 defaultHeight(0);
    if (configuration->GetOptionSetting(kScreenModeOption, "defaultResWidth", &defaultWidth) &&
        configuration->GetOptionSetting(kScreenModeOption, "defaultResHeight", &defaultHeight)) {
        const auto systemMetrics = ImportSlot<decltype(&::GetSystemMetrics), kIatGetSystemMetrics>();
        mWidth = defaultWidth.mValue != 0 ? defaultWidth.mValue : systemMetrics(SM_CXSCREEN);
        mHeight = defaultHeight.mValue != 0 ? defaultHeight.mValue : systemMetrics(SM_CYSCREEN);
    }
    const SizeLimits limits(configuration);

    // The mode of the last start.
    const SettingsRef settings;
    gz::AnyString lastMode;
    if (ReadSetting(settings, kActiveDisplayMode, lastMode)) {
        uint32_t width, height, bitsPerPixel, refreshRate;
        if (std::sscanf(lastMode.mString->ToChar(), "%ux%ux%ux%u", &width, &height, &bitsPerPixel, &refreshRate) == 4) {
            mWidth = width;
            mHeight = height;
            mBitsPerPixel = bitsPerPixel;
            mRefreshRate = refreshRate;
        }
    }

    // The command line's: -r<width>x<height> and -maxHz<refresh rate>.
    cRZString parameter;
    if (commandLine->IsSwitchPresent('r', parameter, true)) {
        uint32_t width, height;
        if (std::sscanf(parameter.ToChar(), "%ux%u", &width, &height) == 2) {
            mWidth = width;
            mHeight = height;
        }
    }
    if (commandLine->IsSwitchPresent(cRZString("maxHz"), parameter, true)) {
        uint32_t refreshRate;
        if (std::sscanf(parameter.ToChar(), "%u", &refreshRate) == 1) mRefreshRate = refreshRate;
    }

    if (*windowed || !IsUsableRefreshRate(mRefreshRate)) mRefreshRate = 0;
    if (!limits.Allow(mWidth, mHeight)) {
        GetMonitorSize(PrimaryMonitor(), &mWidth, &mHeight);
        if (!limits.Allow(mWidth, mHeight)) {
            mWidth = kMinWidth;
            mHeight = kMinHeight;
        }
    }
    mBitsPerPixel = 32;
    if (!*windowed) ChooseFullscreenMode(device);
}

bool __cdecl cTSConfigDeviceSettings::SetDeviceMode(nGZGraphic4::cIDeviceDX *device,
                                                    const nGZGraphic4::cDisplayMode *mode, nGZGraphic4::cIPixelFormat *,
                                                    bool)
{
    using nGZGraphic4::cDeviceDX;
    const SettingsRef settings;

    gz::AnyBoolean verticalSync(1);
    ReadSetting(settings, "deviceVsynch", verticalSync);
    gz::AnyUint32 antialiasingSupport(1);
    gz::AnyUint32 antialiasingQuality(0);
    ReadSetting(settings, "antialiasingSupport", antialiasingSupport);
    bool antialiasing = false;
    if (antialiasingSupport.mValue == 1) {
        ReadSetting(settings, "antialiasingQuality", antialiasingQuality);
        antialiasing = antialiasingQuality.mValue != 0;
    }
    gz::AnyUint32 renderStrategy(0);
    ReadSetting(settings, "dynamicRenderStrategy", renderStrategy);
    const bool copySwap = renderStrategy.mValue == 1;

    const nGZGraphic4::cDeviceSettings current = device->GetSettings();
    uint32_t flags = current.mFlags & ~(cDeviceDX::kFlagCopySwap | cDeviceDX::kFlagAskImmediate);
    if (copySwap) flags |= cDeviceDX::kFlagCopySwap;
    // The flag gives every vblank, or immediate presentation on a display with device feature 3 (cDeviceDX.h).
    if (verticalSync.mValue) flags |= cDeviceDX::kFlagAskImmediate;
    flags |= cDeviceDX::kFlagMixedProcessing;
    gz::AnyBoolean clipToActiveMonitor(0);
    ReadSetting(settings, kClipToActiveMonitor, clipToActiveMonitor);
    if (!clipToActiveMonitor.mValue) flags |= cDeviceDX::kFlagNoDeviceClip;

    // ORIGINAL-BUG: neither the graphic system nor the canvas is null-checked.
    RZAutoRef graphicSystem{nullptr};
    AcquireGraphicSystem(graphicSystem);
    const int32_t index =
        FindDeviceIndex(static_cast<nGZGraphic4::cIGraphicSystemDX *>(graphicSystem.mObject), device);
    bool ok = false;
    if (index >= 0) {
        auto *formats = static_cast<nGZGraphic4::cIPixelFormatsManager *>(nGZGraphic4::GetPixelFormatsManagerCached());
        nGZGraphic4::cIPixelFormat *const colorFormat = formats->GetARGB(32, 0, 8, 8, 8);
        formats = static_cast<nGZGraphic4::cIPixelFormatsManager *>(nGZGraphic4::GetPixelFormatsManagerCached());
        nGZGraphic4::cIPixelFormat *const depthFormat = formats->GetDepthStencil(32, 24, 8, 0);

        RZAutoRef canvas{nullptr};
        AcquireCanvas(canvas);
        auto *const window = static_cast<nGZGraphic4::cICanvasW32Behavior *>(canvas.mObject);
        window->SetSize(static_cast<int32_t>(mode->mWidth), static_cast<int32_t>(mode->mHeight));
        window->PlaceOnMonitor(static_cast<nGZGraphic4::cICanvasMonitor *>(device->GetDisplayMonitor()));

        // (The game would prefer its 0x107be14 to the settings' count were it above 1; nothing ever sets it.)
        const uint32_t backBufferCount = copySwap ? 1 : current.mBackBufferCount;
        // The settings count the qualities from 1.
        const uint32_t quality = antialiasing ? antialiasingQuality.mValue - 1 : 0;
        ok = nGZGraphic4::SetDeviceDesktopMode(index, colorFormat, depthFormat, backBufferCount, antialiasing, quality,
                                               flags);
        canvas.ReleaseObject();
    }
    graphicSystem.ReleaseObject();
    return ok;
}

void cTSConfigDeviceSettings::RecordActiveDisplayMode(nGZGraphic4::cIDeviceDX *)
{
    const SettingsRef settings;
    cRZString text;
    text.Sprintf("%ux%ux%ux%u", mWidth, mHeight, mBitsPerPixel, mRefreshRate);
    GZServiceString key(kActiveDisplayMode);
    gz::AnyString value(text);
    static_cast<cIGZPropertySetString *>(settings.mObject)->SetProperty(&key, &value);
}

bool cTSConfigDeviceSettings::ApplyFullscreenMode(nGZGraphic4::cIDeviceDX *device)
{
    auto *const deviceEnum = static_cast<nGZGraphic4::cIDeviceEnum *>(device->GetDeviceEnumConst());
    // Original 0xb6fed0 invokes GetAdapterDisplayMode() and discards the returned mode; preserved for side effects.
    (void)deviceEnum->GetAdapterDisplayMode();
    auto *const formats =
        static_cast<nGZGraphic4::cIPixelFormatsManager *>(nGZGraphic4::GetPixelFormatsManagerCached());
    nGZGraphic4::cIPixelFormat *const format = formats->GetARGB(32, 0, 8, 8, 8);
    const nGZGraphic4::cDisplayMode mode{mWidth, mHeight, 0.0f, mRefreshRate, format};
    if (!SetDeviceMode(device, &mode, format, true)) return false;
    RecordActiveDisplayMode(device);
    return true;
}

bool cTSConfigDeviceSettings::ApplyWindowedMode(nGZGraphic4::cIDeviceDX *device)
{
    RZAutoRef graphicSystem{nullptr};
    AcquireGraphicSystem(graphicSystem);
    auto *const formats =
        static_cast<nGZGraphic4::cIPixelFormatsManager *>(nGZGraphic4::GetPixelFormatsManagerCached());
    nGZGraphic4::cIPixelFormat *const format = formats->GetARGB(32, 0, 8, 8, 8);
    // ORIGINAL-BUG: the graphic system is not null-checked (0xb6ff60).
    auto *const sysFormats = static_cast<nGZGraphic4::cIPixelFormatsManager *>(
        static_cast<nGZGraphic4::cIGraphicSystemDX *>(graphicSystem.mObject)->GetPixelFormatsManager());
    const nGZGraphic4::cDisplayMode mode{mWidth, mHeight, 0.0f, mRefreshRate, sysFormats->GetUnknownFormat()};
    const bool ok = SetDeviceMode(device, &mode, format, false);
    if (ok) RecordActiveDisplayMode(device);
    graphicSystem.ReleaseObject();
    return ok;
}

bool cTSConfigDevice::ConfigureDevice(cTSConfigurationManager *configManager, nGZGraphic4::cIDeviceDX *device,
                                      uint32_t arg3)
{
    bool windowed = false;
    ReadDisplayMode(configManager, device, arg3, &windowed);

    ScopedRef settings{nullptr};
    AcquireSettings(settings);

    gz::AnyBoolean clipToActiveMonitor(0);
    ReadSetting(settings, kClipToActiveMonitor, clipToActiveMonitor);
    const uint32_t powerFlags = (clipToActiveMonitor.mValue ? 0u : 0x20u) | 7u;

    RZAutoRef canvas{nullptr};
    AcquireCanvas(canvas);
    auto *const window = static_cast<nGZGraphic4::cICanvasW32Behavior *>(canvas.mObject);
    window->SetPowerFlags(powerFlags);
    window->SetMinSize(kMinWindowWidth, kMinWindowHeight);
    window->SetSize(static_cast<int32_t>(mWidth), static_cast<int32_t>(mHeight));
    window->PlaceOnMonitor(static_cast<nGZGraphic4::cICanvasMonitor *>(device->GetDisplayMonitor()));

    const bool ok = windowed ? ApplyWindowedMode(device) : ApplyFullscreenMode(device);

    canvas.ReleaseObject();
    settings.ReleaseObject();
    return ok;
}
