// The machine's and the display device's facts for a device record (src/ts/cTSConfigurationManager.h):
// tsconfig::Device::DetectProcessor and what it asks. RVAs are 1.18.0.187.
#include "ts/cTSConfigurationManager.h"

#include "app/ReportFinish.h"
#include "game/import_slots.h"
#include "gz/cDeviceDX.h"
#include "gz/cDeviceEnum.h"
#include "gz/cDisplayMonitorW32.h"
#include "gz/cIPixelFormat.h"

#include <windows.h>

#include <cmath>
#include <cstdio>
#include <new>

namespace tsconfig {
namespace {

constexpr IatSlot kIatRegOpenKeyExA = &ts2_rva_d9a028;
constexpr IatSlot kIatRegCloseKey = &ts2_rva_d9a02c;
constexpr IatSlot kIatRegQueryValueExA = &ts2_rva_d9a054;
constexpr IatSlot kIatFreeLibrary = &ts2_rva_d9a120;
constexpr IatSlot kIatGetProcAddress = &ts2_rva_d9a124;
constexpr IatSlot kIatLoadLibraryA = &ts2_rva_d9a128;

// The device enumeration's numbers (cIDeviceEnum::GetLimit) and abilities (HasProcessingCap) read here.
enum Limit : uint32_t {
    kLimitTextureMemory = 0, // bytes
    kLimitTextureStages = 2,
    kLimitVertexShaderMajor = 4,
    kLimitVertexShaderMinor = 5,
    kLimitPixelShaderMajor = 8,
    kLimitPixelShaderMinor = 9
};
constexpr uint32_t kCapHardwareTnL = 0;

// The clock speed Windows wrote down for the first processor, in megahertz; 0 when it did not.
uint32_t RegistryProcessorSpeed()
{
    DWORD megahertz = 0;
    HKEY key;
    if (ImportSlot<decltype(&RegOpenKeyExA), kIatRegOpenKeyExA>()(
            HKEY_LOCAL_MACHINE, "HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", 0, KEY_READ, &key) == ERROR_SUCCESS) {
        DWORD size = sizeof(megahertz);
        ImportSlot<decltype(&RegQueryValueExA), kIatRegQueryValueExA>()(key, "~MHz", nullptr, nullptr,
                                                                        reinterpret_cast<BYTE *>(&megahertz), &size);
        ImportSlot<decltype(&RegCloseKey), kIatRegCloseKey>()(key);
    }
    return megahertz;
}

// Whether the processor is an Intel one of the Pentium 4's design, whose clock is fast for the work it does: by the brand
// index, the low byte of CPUID leaf 1's ebx.
bool IsNetBurst(const appbase::cRZVersion &system)
{
    uint32_t signature[4] = {};
    system.GetProcessorSignature(signature);
    const uint32_t brand = signature[1] & 0xff;
    cRZString vendor;
    system.GetProcessorVendor(&vendor);
    return vendor.mString == "GenuineIntel" && brand >= 10 && brand <= 15;
}

const char *AspectName(float aspect)
{
    constexpr float kTolerance = 0.05f;
    if (std::fabs(aspect - 4.0f / 3.0f) <= kTolerance) return "4:3";
    if (std::fabs(aspect - 5.0f / 4.0f) <= kTolerance) return "5:4";
    if (std::fabs(aspect - 16.0f / 9.0f) <= kTolerance) return "16:9";
    return "<<UNRECOGNIZED>>";
}

} // namespace

DisplayFacts::DisplayFacts()
    : mScreenWidth(0), mScreenHeight(0), mBitsPerPixel(0), mRefresh(0.0f), mMonitorAspect(0.0f), mTextureMemory(0.0f),
      mHardwareTnL(false), mTextureStages(0), mVertexShaderMajor(0), mVertexShaderMinor(0), mPixelShaderMajor(0),
      mPixelShaderMinor(0), mDriverVersionNumbers{}
{
}

DisplayFacts::~DisplayFacts() {}

void DisplayFacts::Read(nGZGraphic4::cIDeviceDX *device)
{
    auto *const adapter = static_cast<nGZGraphic4::cIDeviceEnum *>(device->GetDeviceEnum());
    const nGZGraphic4::cDisplayMode mode = adapter->GetAdapterDisplayMode();
    mScreenWidth = mode.mWidth;
    mScreenHeight = mode.mHeight;
    mBitsPerPixel = uint32_t(mode.mFormat->GetBitsPerPixel());
    mRefresh = float(mode.mRefresh);
    mTextureStages = adapter->GetLimit(kLimitTextureStages);
    mHardwareTnL = adapter->HasProcessingCap(kCapHardwareTnL) != 0;
    mVertexShaderMajor = adapter->GetLimit(kLimitVertexShaderMajor);
    mVertexShaderMinor = adapter->GetLimit(kLimitVertexShaderMinor);
    mPixelShaderMajor = adapter->GetLimit(kLimitPixelShaderMajor);
    mPixelShaderMinor = adapter->GetLimit(kLimitPixelShaderMinor);
    mTextureMemory = float(adapter->GetLimit(kLimitTextureMemory)) * (1.0f / (1024.0f * 1024.0f));
    adapter->GetDescription(&mGraphicsApi, &mGraphicsApiVersion, &mDriverName, &mDriverVersion, &mCardName, &mCardIds);
    int32_t *const version = mDriverVersionNumbers;
    std::sscanf(mDriverVersion.ToChar(), "%d.%d.%d.%d", &version[0], &version[1], &version[2], &version[3]);

    const auto monitor = [device] { return static_cast<nGZGraphic4::cDisplayMonitorW32 *>(device->GetDisplayMonitor()); };
    mMonitorName.mString.assign(monitor()->GetDeviceName());
    mMonitorAspect = monitor()->GetAspect();
    mMonitorAspectName.mString.assign(AspectName(mMonitorAspect));
}

bool __cdecl ApplicationControlsAntialiasing()
{
    // The control panel's settings, by number: 4 is the antialiasing in force.
    using GetSettingFn = BOOL(__cdecl *)(long setting, long *value);
    constexpr long kSettingAntialiasing = 4;
    constexpr long kNotForced = 0, kNoAnswer = -1;

    HMODULE const panel = ImportSlot<decltype(&LoadLibraryA), kIatLoadLibraryA>()("NVCPL.dll");
    if (!panel) return true;
    const auto getProcAddress = ImportSlot<decltype(&GetProcAddress), kIatGetProcAddress>();
    const auto getSetting = reinterpret_cast<GetSettingFn>(getProcAddress(panel, "NvCplGetDataInt"));
    getProcAddress(panel, "NvCplSetDataInt"); // looked up by the original too, and not used
    long value = kNotForced;
    if (getSetting) getSetting(kSettingAntialiasing, &value);
    ImportSlot<decltype(&FreeLibrary), kIatFreeLibrary>()(panel);
    return value == kNotForced || value == kNoAnswer;
}

void Device::DetectProcessor(uint32_t index, nGZGraphic4::cIDeviceDX *device)
{
    mMachine.Resize(kMachineStringCount);
    mNumbers.resize(kMachineNumberCount);
    mFlags = 0;
    cRZString *const strings = mMachine.mFirst;
    strings[kBuildType].mString = "ReleaseSRT";

    appbase::cRZVersion system;
    system.GetLoginName(&strings[kUserName], nullptr);
    system.GetDescription(&strings[kAppName]);
    system.GetFileVersion(&strings[kAppVersion]);
    system.GetSystemVersion(&strings[kOsVersion]);
    system.GetProcessorVendor(&strings[kProcessorName]);
    system.GetHostName(&strings[kComputerName], nullptr);

    const uint32_t features = system.GetProcessorFeatures();
    if (features & appbase::processor::kFeatureMmx) mFlags |= kHasMmx;
    if (features & appbase::processor::kFeatureFpu) mFlags |= kHasFpu;

    // The faster of the measured speed and the registry's; 1.4 times that for a processor that does more per clock than a
    // Pentium 4 (the script's thresholds are in the Pentium 4's megahertz).
    mNumbers[kProcessorSpeed] = float(system.GetProcessorSpeed());
    const float registrySpeed = float(RegistryProcessorSpeed());
    if (registrySpeed > mNumbers[kProcessorSpeed]) mNumbers[kProcessorSpeed] = registrySpeed;
    if (IsNetBurst(system))
        strings[kProcessorName].mString += " (NetBurst)";
    else
        mNumbers[kProcessorSpeed] *= 1.4f;

    uint32_t memory, freeMemory;
    system.GetMemory(&memory, &freeMemory);
    mNumbers[kMemory] = float(memory);
    mNumbers[kFreeMemory] = float(freeMemory);

    DisplayFacts display;
    display.Read(device);
    if (display.mHardwareTnL) mFlags |= kHasHardwareTnL;
    if (ApplicationControlsAntialiasing()) mFlags |= kApplicationSetsAntialiasing;
    mNumbers[kScreenWidth] = float(display.mScreenWidth);
    mNumbers[kScreenHeight] = float(display.mScreenHeight);
    mNumbers[kScreenBitsPerPixel] = float(display.mBitsPerPixel);
    mNumbers[kScreenRefresh] = display.mRefresh;
    mNumbers[kDeviceNumber] = float(index);
    mNumbers[kMonitorAspect] = display.mMonitorAspect;
    mNumbers[kTextureMemory] = display.mTextureMemory;
    mNumbers[kTextureStages] = float(display.mTextureStages);
    mNumbers[kVertexShaderMajor] = float(display.mVertexShaderMajor);
    mNumbers[kVertexShaderMinor] = float(display.mVertexShaderMinor);
    mNumbers[kPixelShaderMajor] = float(display.mPixelShaderMajor);
    mNumbers[kPixelShaderMinor] = float(display.mPixelShaderMinor);
    strings[kGraphicsApi].mString = display.mGraphicsApi.mString;
    strings[kGraphicsApiVersion].mString = display.mGraphicsApiVersion.mString;
    strings[kMonitorName].mString = display.mMonitorName.mString;
    strings[kMonitorAspectName].mString = display.mMonitorAspectName.mString;
    strings[kDriverName].mString = display.mDriverName.mString;
    strings[kDriverVersion].mString = display.mDriverVersion.mString;
    strings[kCardName].mString = display.mCardName.mString;
    strings[kCardIds].mString = display.mCardIds.mString;
    mNumbers[kDriverBuild] = float(uint32_t(display.mDriverVersionNumbers[3]));
    strings[kSoundDriverName].mString = "Unknown"; // the sound card is not looked at
    strings[kSoundCardName].mString = "Unknown";
}

} // namespace tsconfig

tsconfig::DisplayFacts *__fastcall cTSConfigurationManagerAdapters::ConstructDisplayFacts(void *memory, void *)
{
    return ::new (memory) tsconfig::DisplayFacts;
}

void __fastcall cTSConfigurationManagerAdapters::DestroyDisplayFacts(tsconfig::DisplayFacts *self, void *) { self->~DisplayFacts(); }
