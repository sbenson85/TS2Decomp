// The graphic system's cached manager getters (lane OW): src/gz/GraphicServices.h.
#include "gz/GraphicServices.h"

#include "game/game.h"
#include "game/vtable.h"
#include "gz/cDeviceDX.h" // cIDeviceDX
#include "gz/cDraw2D.h"   // cIDraw2DSystemService
#include "gz/cIGZFrameWork.h"
#include "ifaces/cIGraphicSystemDX.h"
#include "ifaces/cIPixelFormatsManager.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"

namespace nGZGraphic4 {

namespace {

using ifaces::cIGraphicSystemDX;
using ifaces::cIPixelFormatsManager;

constexpr uint32_t kGraphicSystemFirstId = 0x85522803, kGraphicSystemSecondId = 0xa55227bb;

// The service's answer for the graphic system (a held reference; null when the service gave none).
void *QueryGraphicSystem()
{
    void *graphicSystem = nullptr;
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(kGraphicSystemFirstId, kGraphicSystemSecondId, &graphicSystem);
    return graphicSystem;
}

template <void **Cache, void *(cIGraphicSystemDX::*Getter)()> void *CachedGraphicManager()
{
    void **const cache = Cache;
    if (*cache == nullptr) {
        void *graphicSystem = QueryGraphicSystem();
        // ORIGINAL-BUG: the answer is used unchecked, so a service that gave none crashes here.
        *cache = (As<cIGraphicSystemDX>(graphicSystem)->*Getter)();
        ReleaseHeldObject(graphicSystem);
    }
    return *cache;
}

} // namespace

void *__cdecl GetDraw2DCached()
{
    void **const cache = &ts2_rva_10ca8fc;
    if (*cache == nullptr) {
        void *service = nullptr;
        if (cIGZFrameWork *const framework = RZFramework())
            framework->GetSystemService(cDraw2DSystemService::kServiceId, cIDraw2DSystemService::kIid, &service);
        // ORIGINAL-BUG: the answer is used unchecked, so a service that gave none crashes here.
        *cache = static_cast<cIDraw2DSystemService *>(service)->GetDraw2D();
        ReleaseHeldObject(service);
    }
    return *cache;
}

cIDeviceDX *__cdecl GetCurrentDeviceCached()
{
    void **const cache = &ts2_rva_10ca87c;
    if (*cache == nullptr) {
        void *graphicSystem = QueryGraphicSystem();
        *cache = graphicSystem; // stored before the holder lets go, and not kept alive by it
        ReleaseHeldObject(graphicSystem);
    }
    cIGraphicSystemDX *const system = As<cIGraphicSystemDX>(*cache);
    const int32_t index = system->GetCurrentDevice();
    if (index < 0) return nullptr;
    return static_cast<cIDeviceDX *>(system->GetDevice(uint32_t(index)));
}

void *__cdecl GetCurrentDeviceEnum()
{
    cIDeviceDX *const device = GetCurrentDeviceCached();
    return device ? device->GetDeviceEnumConst() : nullptr;
}

bool __cdecl SetCurrentDeviceFlag(uint32_t mask, uint32_t on)
{
    cIDeviceDX *const device = GetCurrentDeviceCached();
    if (device == nullptr) return false;
    const bool hadDevice = device->HasDeviceOrLost();
    const cDeviceSettings settings = device->GetSettings();
    const uint32_t flags = uint8_t(on) != 0 ? settings.mFlags | mask : settings.mFlags & ~mask;
    const bool applied = device->SetFlags(flags);
    if (!applied && !device->SetFlags(settings.mFlags) && hadDevice) device->OnDeviceLost();
    return applied;
}

bool __cdecl SetAntialiasMode(uint32_t multisampleType, uint32_t multisampleQuality)
{
    cIDeviceDX *const device = GetCurrentDeviceCached();
    if (device == nullptr || !device->IsDeviceReady()) return false;
    const cDeviceSettings current = device->GetSettings();
    if (current.mMultisampleType == multisampleType && current.mMultisampleQuality == multisampleQuality) return true;
    cDeviceSettings wanted = current;
    wanted.mMultisampleType = multisampleType;
    wanted.mMultisampleQuality = multisampleQuality;
    const bool applied = device->ApplySettings(&wanted);
    if (!applied && !device->ApplySettings(&current)) device->OnDeviceLost();
    return applied;
}

void *__cdecl GetPixelFormatForColorType(uint32_t colorType)
{
    cIPixelFormatsManager *const formats = As<cIPixelFormatsManager>(GetPixelFormatsManagerCached());
    switch (colorType) {
    case 2: return formats->GetARGB(8, 8, 0, 0, 0);
    case 4: return formats->GetARGB(16, 0, 5, 5, 5);
    case 5: return formats->GetARGB(16, 0, 5, 6, 5);
    case 6: return formats->GetARGB(16, 1, 5, 5, 5);
    case 7: return formats->GetARGB(16, 4, 4, 4, 4);
    case 8: return formats->GetARGB(32, 0, 8, 8, 8);
    case 9: return formats->GetARGB(32, 8, 8, 8, 8);
    default: return nullptr;
    }
}

void *__cdecl GetPixelFormatsManagerCached() { return CachedGraphicManager<&ts2_rva_10ca830, &cIGraphicSystemDX::GetPixelFormatsManager>(); }
void *__cdecl GetImageManipCached() { return CachedGraphicManager<&ts2_rva_10ca990, &cIGraphicSystemDX::GetImageManip>(); }
void *__cdecl GetVertexFormatsManagerCached() { return CachedGraphicManager<&ts2_rva_10caa24, &cIGraphicSystemDX::GetVertexFormatsManager>(); }
void *__cdecl GetVertexDeclarationsManagerCached() { return CachedGraphicManager<&ts2_rva_10caa28, &cIGraphicSystemDX::GetVertexDeclarationsManager>(); }
void *__cdecl GetShaderProgramsManagerCached() { return CachedGraphicManager<&ts2_rva_10caa3c, &cIGraphicSystemDX::GetShaderProgramsManager>(); }

} // namespace nGZGraphic4
