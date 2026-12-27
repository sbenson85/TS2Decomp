#include "gz/GraphicHelpers.h"

#include "game/vtable.h" // As
#include "gz/GraphicModeSearch.h" // the desktop display mode
#include "gz/GraphicServices.h"
#include "gz/cCanvasW32.h"
#include "gz/cDeviceDX.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGraphicSystemDX.h"
#include "rz/ServiceGetters.h"

using ifaces::cIGraphicSystemDX;

namespace nGZGraphic4 {

namespace {

constexpr uint32_t kGraphicSystemId = 0x85522803, kGraphicSystemIid = 0xa55227bb;
constexpr uint32_t kWindowServiceId = 0xfb6372ee, kWindowBehaviorIid = 0x5b637209;

// cICanvasW32Behavior::Show's flags
constexpr int32_t kShowBase = 2;
constexpr int32_t kShowCaption = 8;

} // namespace

bool __cdecl ToggleWindowCaption()
{
    cIDeviceDX *device = GetCurrentDeviceCached();
    if (!device || !device->IsDeviceReady()) return false;

    cRZAutoRefCount<cIGZUnknown> heldGraphicSystem;
    QueryServiceInto<kGraphicSystemId, kGraphicSystemIid>(heldGraphicSystem.AsPPVoid());
    auto *const graphicSystem = As<cIGraphicSystemDX>(heldGraphicSystem.Get());
    const int32_t oldIndex = graphicSystem->GetCurrentDevice();

    device->SetCreationBlocked(true); // the window changes its size, which must not reset the device yet
    cRZAutoRefCount<cICanvasW32Behavior> window;
    QueryServiceInto<kWindowServiceId, kWindowBehaviorIid>(window.AsPPVoid());
    if (window->IsCaptionless())
        window->Show(kShowBase | kShowCaption, true);
    else
        window->Show(kShowBase, false);
    device->SetCreationBlocked(false);

    const cDeviceSettings current = device->GetSettings();
    cDeviceSettings wanted = current;
    const int32_t newIndex = graphicSystem->FindWindowDevice();
    if (newIndex >= 0 && newIndex != oldIndex) {
        graphicSystem->SetCurrentDevice(newIndex);
        device = GetCurrentDeviceCached();
        wanted = device->GetSettings();
    }
    wanted.mMode = ts2_rva_10ca868;
    const bool applied = device->ApplySettings(&wanted);
    // ORIGINAL-BUG: after a move to another monitor's device, the settings put back are the old device's.
    if (!applied && !device->ApplySettings(&current)) device->OnDeviceLost();
    return applied;
}

} // namespace nGZGraphic4
