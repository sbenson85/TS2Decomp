#include "ts/cTSConfigurationChangeManager.h"

#include "gz/GraphicServices.h"
#include "gz/cDeviceDX.h"
#include "gz/cDeviceEnum.h"
#include "gz/cGZAny.h"
#include "gz/cGZPropertySet.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFrameWork.h"
#include "rz/RZAutoRef.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/cRZString.h"

#include <new>
#include <optional>

namespace {

constexpr uint32_t kGraphicSystemClassId = 0x85522803u;
constexpr uint32_t kGraphicSystemIid = 0xa55227bbu;
constexpr uint32_t kSettingsClassId = 0x0ac1887eu;
constexpr uint32_t kSettingsIid = 0x4bb0d269u;
// cIDeviceEnum::HasProcessingCap: hardware vertex processing, fixed-function and shader.
constexpr uint32_t kCapHardwareProcessing = 0;
constexpr uint32_t kCapHardwareShaders = 2;
// A software device (kFlagSoftwareDevice of gz/cDeviceEnumDX.cpp); FormatStatus (0xcd6640) says "S" when set, "H"
// when not.
constexpr uint32_t kFlagSoftwareDevice = 0x10;

std::optional<nGZEvent::cEventAttributeMap> gConfigurationChangeManagerRegistry;

void AcquireGraphicSystem(RZAutoRef &out)
{
    out.mObject = nullptr;
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(kGraphicSystemClassId, kGraphicSystemIid, &out.mObject);
}

// The setting `name` into `value`, which keeps what it has when there is no such setting.
// ORIGINAL-BUG: the settings service is not null-checked.
template <class Value> void ReadSetting(const ScopedRef &settings, const char *name, Value &value)
{
    GZServiceString key(name);
    static_cast<cIGZPropertySetString *>(settings.mObject)->GetPropertyValue(&key, &value);
}

bool HasHardwareProcessing(nGZGraphic4::cIDeviceDX *device)
{
    return static_cast<nGZGraphic4::cIDeviceEnum *>(device->GetDeviceEnumConst())
               ->HasProcessingCap(kCapHardwareProcessing) ||
           static_cast<nGZGraphic4::cIDeviceEnum *>(device->GetDeviceEnumConst())
               ->HasProcessingCap(kCapHardwareShaders);
}

} // namespace

nGZEvent::cEventAttributeMap *__cdecl cTSConfigurationChangeManagerRegistry::RegistryFor(
    uint32_t id, const nGZEvent::cEventAttribute *attribute)
{
    if (!gConfigurationChangeManagerRegistry) {
        nGZEvent::cAbstractBehaviorType::RegisterBaseEvents();
        const nGZEvent::cEventAttribute defaults = nGZEvent::behavior_mt::DefaultAttribute();
        gConfigurationChangeManagerRegistry.emplace(*nGZEvent::cAbstractBehaviorType::RegistryFor(0, &defaults));
        (*gConfigurationChangeManagerRegistry)[kCurrentDeviceEvent.mId] = kCurrentDeviceEvent;
    }
    if (id != 0) (*gConfigurationChangeManagerRegistry)[id] = *attribute;
    return &*gConfigurationChangeManagerRegistry;
}

nGZEvent::cEventAttributeMap *cTSConfigurationChangeManagerRegistry::Registry()
{
    const nGZEvent::cEventAttribute defaults = nGZEvent::behavior_mt::DefaultAttribute();
    return RegistryFor(0, &defaults);
}

void cTSConfigurationChangeManagerRegistry::ResetRegistryForTest() { gConfigurationChangeManagerRegistry.reset(); }

cTSVideoMemoryStats::cTSVideoMemoryStats() : mDesktopMode{0u, 0u, 0.0f, 0u, nullptr} {}

void cTSVideoMemoryStats::QueryDevice()
{
    mDevice = static_cast<nGZGraphic4::cIDeviceDX *>(nGZGraphic4::GetCurrentDeviceCached());
    auto *const deviceEnum = static_cast<nGZGraphic4::cIDeviceEnum *>(mDevice->GetDeviceEnumConst());
    mAvailableMemory = static_cast<uint64_t>(deviceEnum->GetLimit(0));
    auto *const deviceEnum2 = static_cast<nGZGraphic4::cIDeviceEnum *>(mDevice->GetDeviceEnumConst());
    const nGZGraphic4::cDisplayMode mode = deviceEnum2->GetAdapterDisplayMode();
    mDesktopMode = {mode.mWidth, mode.mHeight, mode.mAspect, mode.mRefresh, mode.mFormat};
    nGZGraphic4::GetDeviceTargetSize(&mTargetSize);
    if (mTargetSize.mFormat == nullptr) {
        mBytesPerPixel = 4;
    } else {
        mBytesPerPixel = mTargetSize.mFormat->GetBitsPerPixel() / 8;
    }
}

uint64_t cTSVideoMemoryStats::DesktopSurfaceBytes() const
{
    const uint32_t bytes =
        static_cast<uint32_t>(mBytesPerPixel) * mDesktopMode.mHeight * mDesktopMode.mWidth;
    return static_cast<uint64_t>(bytes);
}

uint64_t cTSVideoMemoryStats::TargetSurfaceBytes(bool doubleSize) const
{
    const uint32_t factor = static_cast<uint32_t>(doubleSize ? 2u : 1u);
    const uint32_t bytes =
        factor * static_cast<uint32_t>(mBytesPerPixel) * mTargetSize.mHeight * mTargetSize.mWidth;
    return static_cast<uint64_t>(bytes);
}

void cTSVideoMemoryStats::ComputeEstimate()
{
    int64_t total = static_cast<int64_t>(TargetSurfaceBytes(true));
    if (mAntialiasing != 0) {
        total += static_cast<int64_t>(TargetSurfaceBytes(true)) * static_cast<int64_t>(mSampleCount);
        total -= static_cast<int64_t>(TargetSurfaceBytes(false));
    }
    total += static_cast<int64_t>(DesktopSurfaceBytes());
    if (mDynamicRenderStrategy2 != 0) {
        total += static_cast<int64_t>(TargetSurfaceBytes(true));
    }
    if (mBackBufferCount > 1) {
        total += static_cast<int64_t>(TargetSurfaceBytes(false)) * static_cast<int64_t>(mBackBufferCount - 1);
    }
    if (mReflections != 0) {
        total += static_cast<int64_t>(TargetSurfaceBytes(true));
    }
    if (mSnapshots != 0) {
        total += static_cast<int64_t>(TargetSurfaceBytes(true));
    }
    mEstimatedUsage = total;
}

void cTSVideoMemoryStats::ReadSettings()
{
    ScopedRef settings{nullptr};
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(kSettingsClassId, kSettingsIid, &settings.mObject);

    gz::AnyUint32 antialiasingQuality(0);
    ReadSetting(settings, "antialiasingQuality", antialiasingQuality);
    mAntialiasingQuality = static_cast<int32_t>(antialiasingQuality.mValue) - 1;
    mAntialiasing = mAntialiasingQuality >= 0;
    mSampleCount = mAntialiasing ? mAntialiasingQuality / 2 * 2 + 2 : 0;

    gz::AnyBoolean waterReflection(0);
    ReadSetting(settings, "nhoodWaterReflection", waterReflection);
    gz::AnyBoolean mirrorReflection(0);
    ReadSetting(settings, "reflectionWithExtraViewer", mirrorReflection);
    mReflections = waterReflection.mValue || mirrorReflection.mValue;

    gz::AnyBoolean snapshots(0);
    ReadSetting(settings, "enableSnapshot", snapshots);
    mSnapshots = snapshots.mValue;

    gz::AnyUint32 renderStrategy(0);
    ReadSetting(settings, "dynamicRenderStrategy", renderStrategy);
    mBackBufferCount = 1;
    mDynamicRenderStrategy1 = renderStrategy.mValue == 1;
    mDynamicRenderStrategy2 = renderStrategy.mValue == 2;

    settings.ReleaseObject();
}

void cTSVideoMemoryStats::FormatStatus(cIGZString *out) const
{
    using nGZGraphic4::cDeviceDX;
    cRZString text;
    cRZString part;
    part.Sprintf("AA:%d,", mAntialiasingQuality + 1);
    text += part.ToChar();
    part.Sprintf("DR:%d,", mDynamicRenderStrategy2 ? 4 : mDynamicRenderStrategy1 ? 2 : 0);
    text += part.ToChar();
    part.Sprintf("RFL:%c,", mReflections ? 'y' : 'n');
    text += part.ToChar();
    part.Sprintf("FAD:%c,", mSnapshots ? 'y' : 'n');
    text += part.ToChar();

    // The device: fullscreen or windowed, kFlagSoftwareDevice, vertex processing in software, mixed or in hardware, the
    // presentation interval, and copied or discarded back buffers.
    const uint32_t flags = mDevice->GetSettings().mFlags;
    const char *processing = "s";
    if (HasHardwareProcessing(mDevice)) processing = (flags & cDeviceDX::kFlagMixedProcessing) ? "m" : "h";
    text += mDevice->IsFullscreen() ? "F" : "W";
    text += (flags & kFlagSoftwareDevice) ? "S" : "H";
    text += processing;
    text += (flags & cDeviceDX::kFlagAskImmediate) ? "V" : "I";
    text += (flags & cDeviceDX::kFlagCopySwap) ? "C" : "D";
    text += ",";

    part.Sprintf("RT:%u/%u", static_cast<uint32_t>(mEstimatedUsage >> 20),
                 static_cast<uint32_t>(mAvailableMemory >> 20));
    text += part.ToChar();
    *out = text;
}

void cTSVideoMemoryStats::PrintStatus(cIGZString *out)
{
    QueryDevice();
    ReadSettings();
    ComputeEstimate();
    FormatStatus(out);
}

cTSConfigurationChangeManager *__cdecl cTSConfigurationChangeManager::Create()
{
    return new (std::nothrow) cTSConfigurationChangeManager();
}

cTSConfigurationChangeManager::cTSConfigurationChangeManager() = default;

cTSConfigurationChangeManager::~cTSConfigurationChangeManager() = default;

bool cTSConfigurationChangeManager::QueryInterface(uint32_t riid, void **out)
{
    if (riid != kIid) return Behavior::QueryInterface(riid, out);
    *out = this;
    AddRef();
    return true;
}

void cTSConfigurationChangeManager::OnEvent(uint32_t type, uint32_t arg1, void *data, cIGZUnknown *arg3)
{
    Behavior::OnEvent(type, arg1, data, arg3);
    if (type == kCurrentDeviceEvent && static_cast<const CurrentDeviceEvent *>(data)->mReason == 1) {
        mTargets.mObject->Invalidate();
    }
}

bool cTSConfigurationChangeManager::Init()
{
    cTSConfigTargets *const created = new (std::nothrow) cTSConfigTargets();
    if (created != mTargets.mObject) {
        if (created != nullptr) created->AddRef();
        cTSConfigTargets *const old = mTargets.mObject;
        mTargets.mObject = created;
        if (old != nullptr) old->Release();
    }

    cIGZCOM *const com = GZCOM();
    if (cITSConfigurationManager *const old = mConfigManager.mObject) {
        mConfigManager.mObject = nullptr;
        old->Release();
    }
    void *configObj = nullptr;
    com->GetClassObject(cTSConfigurationManager::kClassId, cTSConfigurationManager::kInterfaceId, &configObj);
    mConfigManager.mObject = static_cast<cITSConfigurationManager *>(configObj);
    const bool configOk = mConfigManager.mObject->Init() != 0;

    RZAutoRef graphicSystem{nullptr};
    AcquireGraphicSystem(graphicSystem);
    static_cast<nGZEvent::cIAbstractBehavior *>(graphicSystem.mObject)
        ->Connect(kCurrentDeviceEvent, this, kCurrentDeviceEvent);

    const bool ok = configOk && mTargets.mObject->Init();
    graphicSystem.ReleaseObject();
    return ok;
}

bool cTSConfigurationChangeManager::Shutdown()
{
    RZAutoRef graphicSystem{nullptr};
    AcquireGraphicSystem(graphicSystem);
    static_cast<nGZEvent::cIAbstractBehavior *>(graphicSystem.mObject)
        ->Disconnect(kCurrentDeviceEvent, this, kCurrentDeviceEvent);

    const bool configOk = mConfigManager.mObject->Shutdown() != 0;
    const bool ok = configOk && mTargets.mObject->Shutdown();

    if (cTSConfigTargets *const old = mTargets.mObject) {
        mTargets.mObject = nullptr;
        old->Release();
    }
    graphicSystem.ReleaseObject();
    return ok;
}

cITSConfigurationManager *cTSConfigurationChangeManager::GetConfigurationManager() { return mConfigManager.mObject; }

void cTSConfigurationChangeManager::StartWatching() { mTargets.mObject->StartWatching(); }

void cTSConfigurationChangeManager::SetViewer(nGZSceneGraph::cIViewerRefNode *viewer)
{
    mTargets.mObject->SetViewer(viewer);
}

void *cTSConfigurationChangeManager::GetRenderStrategy() { return mTargets.mObject->mRenderStrategy.p; }

void cTSConfigurationChangeManager::SetBloomParams(float a, float b, float c, float d)
{
    mTargets.mObject->SetBloomParams(a, b, c, d);
}

void cTSConfigurationChangeManager::SetVignetteParams(float a, float b, float c)
{
    mTargets.mObject->SetVignetteParams(a, b, c);
}

void cTSConfigurationChangeManager::SetFilmGrainParam(float a)
{
    mTargets.mObject->SetFilmGrainParam(a);
}

void cTSConfigurationChangeManager::SetLetterboxParam(float a)
{
    mTargets.mObject->SetLetterboxParam(a);
}

bool cTSConfigurationChangeManager::UnidentifiedConfigStub(uint32_t, uint32_t, uint32_t) { return false; }

void cTSConfigurationChangeManager::PrintStatus(cIGZString *out) { mMemoryStats.PrintStatus(out); }
