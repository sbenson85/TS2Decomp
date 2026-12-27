#include "ts/TSBehaviorCopies.h"

#include "gz/cAbstractBehaviorTypeMT.h" // behavior_mt::DefaultAttribute
#include "sg/SGEventRecords.h"                  // sgevents::kCurrentDeviceRenderSceneEvent
#include "sg/cTSCameraGenericController.h"          // camevents::kViewerUpdated
#include "sg/cTSCameraSmoothFirstPersonController.h" // fpcamevents::kCanvasEvent
#include "ts/cTSConfigDevice.h"                     // cTSConfigDeviceSettingsRegistry
#include "ts/cTSConfigurationChangeManager.h"       // cTSConfigurationChangeManagerRegistry

#include <optional>

namespace nTS::behavior_copies {

namespace {
std::optional<Map> gCameraControllerManagerRegistry;
} // namespace

// Lane 261125e. The camera controller manager's registry, built on first use: the original's holder 0xcc2390 (once byte
// 0x110785c) registers the base events (0x1464f0), then ViewerUpdated (record 0x1088d9c, its last word already 0xc) and
// CanvasEvent (record 0x1088db4, its last word made 4) through this function, whose map (0x110784c) that first call makes
// as a copy of the base registry (0x1480d0). (The holder's object, the static 0x1107860, is read by nothing.)
Map *__cdecl CameraControllerManagerRegistryFor(uint32_t id, const Attribute *attribute)
{
    if (!gCameraControllerManagerRegistry) {
        nGZEvent::cAbstractBehaviorType::RegisterBaseEvents();
        const Attribute defaults = nGZEvent::behavior_mt::DefaultAttribute();
        gCameraControllerManagerRegistry.emplace(*nGZEvent::cAbstractBehaviorType::RegistryFor(0, &defaults));
        Attribute viewer = camevents::kViewerUpdated;
        viewer.mDataSize = 0xc;
        (*gCameraControllerManagerRegistry)[viewer.mId] = viewer;
        Attribute canvas = fpcamevents::kCanvasEvent;
        canvas.mDataSize = 4;
        (*gCameraControllerManagerRegistry)[canvas.mId] = canvas;
    }
    if (id != 0) (*gCameraControllerManagerRegistry)[id] = *attribute;
    return &*gCameraControllerManagerRegistry;
}

void ResetCameraControllerManagerRegistryForTest() { gCameraControllerManagerRegistry.reset(); }

Map *__cdecl ConfigurationChangeManagerRegistryFor(uint32_t id, const Attribute *attribute)
{
    return cTSConfigurationChangeManagerRegistry::RegistryFor(id, attribute);
}

Map *__cdecl SmoothFirstPersonRegistryFor(uint32_t id, const Attribute *attribute)
{
    return cTSCameraSmoothFirstPersonControllerRegistry::RegistryFor(id, attribute);
}

Map *__cdecl ConfigDeviceSettingsRegistryFor(uint32_t id, const Attribute *attribute)
{
    return cTSConfigDeviceSettingsRegistry::RegistryFor(id, attribute);
}

namespace {
std::optional<Map> gMainToolbarRegistry;
std::optional<Map> gScreenGrabberRegistry;

// The main toolbar sink's own events (records 0x101e70c..0x101e7b4 and 0x101e620; the registry stores each with its last
// word 4, as the helpers around 0x618e47 do).
constexpr nGZEvent::cEventAttribute kMainToolbarEvents[] = {
    {0x293f04e6, "SetGameMode", 1, 0xa93f0cd0, 1, 4},
    {0x493f050f, "SetGameSpeed", 1, 0xbb22dd03, 1, 4},
    {0x2bccec1a, "PauseGame", 1, 0x7b256782, 1, 4},
    {0xc9592d24, "SelectNextSim", 1, 0x7b256782, 1, 4},
    {0x69790fee, "FlipCatalogPage", 1, 0xbb22dd03, 1, 4},
    {0x2985e85d, "CanvasEvent", 1, 0x7b637514, 2, 4},
    {0xe987650c, "ChangeFloorViewed", 1, 0xbb22dd03, 1, 4},
    {0x29876643, "ToggleBoolOption", 1, 0x7b22dd0f, 1, 4},
    {0x3b6decd1, "CanvasSizeMoveEvent", 1, 0xfb6dec65, 2, 4},
};
} // namespace

// Lane 261218zb. The main toolbar sink's registry (the /O1 copy's getter 0x61fea4 and the function 0x62039d it asks with
// id 0): built on first use like the /O2 copies'. The original's holder 0x6183d4 (once byte 0x10dc5ac) registers the base
// events (0x1464f0's two), then the sink's nine events through 0x62039d, whose map (0x10dc59c) the first call makes as a
// copy of the base registry (0x1480d0). (The holder's object, the static 0x10dc5b0, is read by nothing.)
Map *__cdecl MainToolbarRegistry()
{
    if (!gMainToolbarRegistry) {
        nGZEvent::cAbstractBehaviorType::RegisterBaseEvents();
        const Attribute defaults = nGZEvent::behavior_mt::DefaultAttribute();
        gMainToolbarRegistry.emplace(*nGZEvent::cAbstractBehaviorType::RegistryFor(0, &defaults));
        for (const Attribute &event : kMainToolbarEvents) (*gMainToolbarRegistry)[event.mId] = event;
    }
    return &*gMainToolbarRegistry;
}

// The screen grabber's registry (0x60e453 / 0x60e617, holder 0x60d9ac, map 0x10dc424): the base events and the render
// scene event with its last word 4.
Map *__cdecl ScreenGrabberRegistry()
{
    if (!gScreenGrabberRegistry) {
        nGZEvent::cAbstractBehaviorType::RegisterBaseEvents();
        const Attribute defaults = nGZEvent::behavior_mt::DefaultAttribute();
        gScreenGrabberRegistry.emplace(*nGZEvent::cAbstractBehaviorType::RegistryFor(0, &defaults));
        Attribute scene = sgevents::kCurrentDeviceRenderSceneEvent;
        scene.mDataSize = 4;
        (*gScreenGrabberRegistry)[scene.mId] = scene;
    }
    return &*gScreenGrabberRegistry;
}

void ResetMainToolbarRegistryForTest() { gMainToolbarRegistry.reset(); }
void ResetScreenGrabberRegistryForTest() { gScreenGrabberRegistry.reset(); }

} // namespace nTS::behavior_copies
