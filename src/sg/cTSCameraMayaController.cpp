// cTSCameraMayaController as a whole class (lane 261127g). Layout, faces and hook decisions:
// src/sg/cTSCameraMayaController.h.
#include "sg/cTSCameraMayaController.h"

#include "gz/cEventFaces.h"     // NullEventVTable
#include "gz/cInputDeviceMap.h" // cIInputDeviceMap, cMotionKey, cVectorEvent
#include "sg/cIViewerRefNode.h"
#include "sg/cITSCameraControllerManager.h"
#include "sg/cTSCameraSmoothFirstPersonController.h" // fpcamevents::kMouseEvent
#include "sg/cTSCameraSmoothSims1Controller.h"       // s1camevents (the drag events' records)

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <new>
#include <optional>

// 0xcc12b0's and 0xcc13d0's hook targets: our constructor's and destructor's code (see the generic controller's note on
// /alternatename).
#pragma comment(linker, "/alternatename:_L261127g_cTSCameraMayaController_Constructor=??0cTSCameraMayaController@@QAE@XZ")
#pragma comment(linker, "/alternatename:_L261127g_cTSCameraMayaController_Destructor=??1cTSCameraMayaController@@UAE@XZ")

using Maya = cTSCameraMayaController;
static_assert(sizeof(Maya) == Maya::kSize, "cTSCameraMayaController size (the deleting destructor frees 0x118)");
static_assert(offsetof(Maya, mZoomStartX) == 0xdc, "mZoomStartX");
static_assert(offsetof(Maya, mZoomStartY) == 0xe0, "mZoomStartY");
static_assert(offsetof(Maya, mZoomSavedEyeOffset) == 0xe4, "mZoomSavedEyeOffset");

namespace {

// The registry (the original's map is the game global 0x11077f0; the events' flag 0x11077fc).
bool gEventsRegistered = false;
std::optional<nGZEvent::cEventAttributeMap> gMayaRegistry;

// The records the holder stores in the mouse registry, in its order (the image's copies at 0x1088334..0x108858c; the
// last, MouseEvent, kept 4 words as the mouse camera's own).
const nGZEvent::cEventAttribute *const kHeldEvents[] = {
    &s1camevents::kStartRotMovement,     &s1camevents::kContinueRotMovement,  &s1camevents::kStartTransMovement,
    &s1camevents::kContinueTransMovement, &s1camevents::kStartZoomMovement,   &s1camevents::kContinueZoomMovement,
    &fpcamevents::kMouseEvent,
};

} // namespace

// ---- the registry ----

void cTSCameraMayaControllerRegistry::RegisterHeldEvents()
{
    cTSCameraGenericControllerAdapters::RegisterEvents(nullptr, nullptr);
    for (const nGZEvent::cEventAttribute *record : kHeldEvents)
        cTSCameraMouseControllerRegistry::RegistryFor(record->mId, record);
}

// 0xcc1070: once (the flag set first, so RegistryFor's own call skips it), the holder's work, then Reset.
void __cdecl cTSCameraMayaControllerRegistry::RegisterEvents()
{
    if (gEventsRegistered) return;
    gEventsRegistered = true;
    RegisterHeldEvents();
    RegistryFor(kReset.mId, &kReset);
}

// 0xcc1e00: RegisterEvents, the map a copy of the mouse registry as it then stands, then a non-zero `id` stores
// `*attribute`.
nGZEvent::cEventAttributeMap *__cdecl cTSCameraMayaControllerRegistry::RegistryFor(uint32_t id,
                                                                                 const nGZEvent::cEventAttribute *attribute)
{
    RegisterEvents();
    if (!gMayaRegistry) gMayaRegistry.emplace(*cTSCameraMouseControllerRegistry::Registry());
    if (id != 0) (*gMayaRegistry)[id] = *attribute;
    return &*gMayaRegistry;
}

nGZEvent::cEventAttributeMap *cTSCameraMayaControllerRegistry::Registry()
{
    const nGZEvent::cEventAttribute defaults = nGZEvent::behavior_mt::DefaultAttribute();
    return RegistryFor(0, &defaults);
}

void cTSCameraMayaControllerRegistry::ResetRegistryForTest()
{
    gEventsRegistered = false;
    gMayaRegistry.reset();
    cTSCameraMouseControllerRegistry::ResetRegistryForTest();
}

// ---- construction ----

// 0xcc12b0: the virtual bases when most-derived, the mouse camera, then the five vtables and three vtordisps (the
// compiler's). The zoom drag's state stays as the allocation left it.
cTSCameraMayaController::cTSCameraMayaController() {}

// 0xcc13d0: no members to destroy; the mouse camera (0xcbfad0) and, in the deleting destructor 0xcc1480, the template's
// part (0xb460e0).
cTSCameraMayaController::~cTSCameraMayaController() = default;

// 0xcc1b30: a new object (the library's operator new; null when it fails), answered as the behaviour face.
nGZEvent::cIAbstractBehavior *__cdecl cTSCameraMayaController::Create()
{
    cTSCameraMayaController *const object = new (std::nothrow) cTSCameraMayaController;
    if (!object) return nullptr;
    return static_cast<nGZEvent::cIAbstractBehavior *>(static_cast<cITSCameraGenericController *>(object));
}

// ---- cIAbstractBehavior ----

// 0xcc1bf0 (ret 0xc):
//  - Reset: with a manager whose viewer (GetViewer, asked twice) is set, the scene framed on it (Mouse's FrameNode,
//    qualified). Answered true either way.
//  - StartZoomMovement: the eye offset and the pointer saved (this class's own copies; the mouse camera's drag state is
//    left alone).
//  - ContinueZoomMovement: the pointer's movement since the start over 400 pixels on each axis; the eye offset back to
//    the saved one, its y less 4 times the larger movement (x only when strictly larger in size, so a tie or a NaN takes
//    y).
//  - Anything else: the mouse camera's OnQuery (qualified).
bool cTSCameraMayaController::OnQuery(uint32_t type, uint32_t arg1, void *data)
{
    const auto *const pointer = static_cast<const nGZEvent::cVectorEvent *>(data);
    const auto movement = [](int32_t now, int32_t start) {
        const int32_t pixels = static_cast<int32_t>(static_cast<uint32_t>(now) - static_cast<uint32_t>(start));
        return static_cast<float>(static_cast<double>(pixels) / kPixelsPerHalfTurn);
    };
    switch (type) {
    case kReset: {
        auto *const manager = static_cast<cITSCameraControllerManager *>(mManager.p);
        if (manager && manager->GetViewer()) cTSCameraMouseController::FrameNode(manager->GetViewer());
        return true;
    }
    case kStartZoomMovement:
        mZoomSavedEyeOffset = mEyeOffset;
        mZoomStartX = pointer->mX;
        mZoomStartY = pointer->mY;
        return true;
    case kContinueZoomMovement: {
        const float dx = movement(pointer->mX, mZoomStartX);
        const float dy = movement(pointer->mY, mZoomStartY);
        mEyeOffset = mZoomSavedEyeOffset;
        const float larger = std::fabs(dx) > std::fabs(dy) ? dx : dy;
        mEyeOffset.y = static_cast<float>(static_cast<double>(mEyeOffset.y) - static_cast<double>(larger) * kDragDistanceScale);
        return true;
    }
    default: return cTSCameraMouseController::OnQuery(type, arg1, data);
    }
}

// 0xcc1d70: the Maya registry's size.
uint32_t cTSCameraMayaController::GetEventCount()
{
    return static_cast<uint32_t>(cTSCameraMayaControllerRegistry::Registry()->size());
}

// 0xcc14c0 (ret 4, the range by value): every id of the Maya registry, in order (the end iterator made first).
nGZEvent::cAttributeIDRange cTSCameraMayaController::GetEventIds()
{
    using Registry = cTSCameraMayaControllerRegistry;
    nGZEvent::behavior_mt::EventIdList *const ids = new nGZEvent::behavior_mt::EventIdList;
    ids->AddRef();
    for (auto it = Registry::Registry()->begin(); it != Registry::Registry()->end(); ++it) ids->mIds.push_back(it->first);
    nGZEvent::cIAttributeIDIterator *const last = nGZEvent::behavior_mt::NewIdIterator(ids, ids->mIds.data() + ids->mIds.size());
    nGZEvent::cIAttributeIDIterator *const first = nGZEvent::behavior_mt::NewIdIterator(ids, ids->mIds.data());
    const nGZEvent::cAttributeIDRange range = nGZEvent::MakeIteratorRange(first, last);
    ids->Release();
    return range;
}

// 0xcc1740 (ret 8, the record by value): the event's record from the Maya registry, else the class's missing record
// 0x10881a0.
nGZEvent::cEventAttribute cTSCameraMayaController::GetEventAttribute(uint32_t event)
{
    using Registry = cTSCameraMayaControllerRegistry;
    const auto found = Registry::Registry()->find(event);
    if (found != Registry::Registry()->end()) return found->second;
    return ts2_rva_10881a0;
}

// ---- cITSCameraGenericController ----

// 0xcc1870 (ret 4): Maya's mouse in the input device map it is given (neither the generic nor the mouse camera's
// bindings are added). With modifier set 4 (Alt): motion mode 0 (the left button) turns, mode 1 (the middle) and mode 5
// zoom, mode 2 pans; the wheel (mode 4, no modifiers) zooms half a unit per notch. Each in its two phases, start then
// continue; the motion code is mode + (phase + modifiers * 4) * 9. Then the F key (pressed, a cNullEvent) is Reset.
void cTSCameraMayaController::RegisterBindings(cITSCameraBindingTable *table)
{
    // The generic interface declares the argument as cITSCameraBindingTable; it is the event system's input device map.
    auto *const map = reinterpret_cast<nGZEvent::cIInputDeviceMap *>(table);
    const auto bind = [map](uint32_t mode, uint32_t modifiers, float scale, uint32_t start, uint32_t next) {
        map->MapMotionKey(nGZEvent::cMotionKey{mode, 1, modifiers, scale, mode + (1 + modifiers * 4) * 9}, start);
        map->MapMotionKey(nGZEvent::cMotionKey{mode, 2, modifiers, scale, mode + (2 + modifiers * 4) * 9}, next);
    };
    bind(0, 4, 1.0f, kStartRotMovement, kContinueRotMovement);
    bind(1, 4, 1.0f, kStartZoomMovement, kContinueZoomMovement);
    bind(5, 4, 1.0f, kStartZoomMovement, kContinueZoomMovement);
    bind(4, 0, 0.5f, kStartZoomMovement, kContinueZoomMovement);
    bind(2, 4, 1.0f, kStartTransMovement, kContinueTransMovement);
    const void *nullEvent = nGZEvent::NullEventVTable(); // a cNullEvent: only its vtable
    map->MapButton(kResetKey, 0, 2, kReset, reinterpret_cast<const nGZEvent::cIEventHeader *>(&nullEvent));
}

// ---- the hooks' entry points ----

using A = cTSCameraMayaControllerAdapters;

void *__fastcall A::Delete(void *face, void *, uint32_t flags)
{
    Self *const self = At(face, Self::kTemplateOffset);
    [[msvc::forceinline_calls]] self->cTSCameraMayaController::~cTSCameraMayaController();
    if (flags & 1) ::operator delete(self, sizeof(Self)); // sized, 0x118, as the original
    return self; // the object's start, as the original leaves in eax
}

void *__fastcall A::HolderConstruct(void *holder, void *)
{
    cTSCameraMayaControllerRegistry::RegisterHeldEvents();
    return holder;
}

bool __fastcall A::OnQuery(void *face, void *, uint32_t type, uint32_t arg1, void *data)
{
    [[msvc::forceinline_calls]] return FromBehavior(face)->cTSCameraMayaController::OnQuery(type, arg1, data);
}

uint32_t __fastcall A::GetEventCount(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromBehavior(face)->cTSCameraMayaController::GetEventCount();
}

nGZEvent::cAttributeIDRange *__fastcall A::GetEventIds(void *face, void *, nGZEvent::cAttributeIDRange *out)
{
    [[msvc::forceinline_calls]] *out = FromBehavior(face)->cTSCameraMayaController::GetEventIds();
    return out;
}

nGZEvent::cEventAttribute *__fastcall A::GetEventAttribute(void *face, void *, nGZEvent::cEventAttribute *out, uint32_t event)
{
    [[msvc::forceinline_calls]] *out = FromBehavior(face)->cTSCameraMayaController::GetEventAttribute(event);
    return out;
}

void __fastcall A::RegisterBindings(void *face, void *, cITSCameraBindingTable *table)
{
    [[msvc::forceinline_calls]] FromGeneric(face)->cTSCameraMayaController::RegisterBindings(table);
}
