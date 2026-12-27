// cTSCameraAnimatedController as a whole class (lane 261127g). Layout, faces and hook decisions:
// src/sg/cTSCameraAnimatedController.h.
#include "sg/cTSCameraAnimatedController.h"

#include "game/vtable.h"         // RawSlot
#include "gz/cGZAny.h"           // gz::AnyBoolean
#include "gz/cIGZPropertySet.h"  // GZServiceString
#include "rz/Singleton_20ddfb.h" // RZFramework, ScopedRef

#include <cstddef>
#include <cstdint>
#include <new>
#include "ifaces/cIGZFrameWork.h"

// 0xcc1fa0's and 0xcc20e0's hook targets: our constructor's and destructor's code (see the generic controller's note on
// /alternatename).
#pragma comment(linker, "/alternatename:_L261127g_cTSCameraAnimatedController_Constructor=??0cTSCameraAnimatedController@@QAE@XZ")
#pragma comment(linker, "/alternatename:_L261127g_cTSCameraAnimatedController_Destructor=??1cTSCameraAnimatedController@@UAE@XZ")

using Animated = cTSCameraAnimatedController;
static_assert(sizeof(Animated) == Animated::kSize, "cTSCameraAnimatedController size (the deleting destructor frees 0x84)");

namespace {
constexpr uint32_t kSettingsId = 0x0ac1887e; // the settings service (the framework's slot 5)
constexpr uint32_t kSettingsIid = 0x4bb0d269;
constexpr const char *kEnablePostProcessing = "enablePostProcessing";
} // namespace

// 0xcc1fa0: the generic controller's constructor; nothing of its own.
cTSCameraAnimatedController::cTSCameraAnimatedController() = default;

// 0xcc20e0: no members of its own; the generic controller's part (0xb46130) and, in the deleting destructor 0xcc2150,
// the template's (0xb460e0).
cTSCameraAnimatedController::~cTSCameraAnimatedController() = default;

// 0xcc2180: a new object (the library's operator new; null when it fails), answered as the behaviour face.
nGZEvent::cIAbstractBehavior *__cdecl cTSCameraAnimatedController::Create()
{
    cTSCameraAnimatedController *const object = new (std::nothrow) cTSCameraAnimatedController;
    if (!object) return nullptr;
    return static_cast<nGZEvent::cIAbstractBehavior *>(static_cast<cITSCameraGenericController *>(object));
}

// ---- cIGZUnknown ----

// 0xcc2220 (ret 8): a null out answers false; the interface (kIid) counted through the behaviour face's AddRef;
// everything else is the generic controller's.
bool cTSCameraAnimatedController::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid != cITSCameraAnimatedController::kIid) return cTSCameraGenericController::QueryInterface(iid, out);
    *out = static_cast<cITSCameraAnimatedController *>(this);
    static_cast<nGZEvent::cIAbstractBehavior *>(static_cast<cITSCameraGenericController *>(this))->AddRef();
    return true;
}

// ---- cITSCameraGenericController ----

// 0xcc2280 (ret 8; the context unused): the settings service's enablePostProcessing set to `enable` (a boolean any,
// its raw byte).
void cTSCameraAnimatedController::EnableMessages(bool enable, void *)
{
    ScopedRef settings{nullptr};
    if (cIGZFrameWork *const services = RZFramework()) services->GetSystemService(kSettingsId, kSettingsIid, &settings.mObject); // receiver: cIGZFrameWork
    GZServiceString key(kEnablePostProcessing);
    gz::AnyBoolean value(static_cast<uint8_t>(enable));
    // ORIGINAL-BUG: no null check: without a framework or a settings service the call goes through a null pointer.
    static_cast<cIGZPropertySetString *>(settings.mObject)->SetProperty(&key, static_cast<cIGZAny *>(&value)); // receiver: the property manager's set (SetProperty 0xc299e2, ret 8)
    settings.ReleaseObject();
}

// 0xcc2380 (a jump to the generic Update 0xb4dbb0, the slot's thunk 0xcc2372 before it): the generic controller's frame.
// Not hooked: the jump is no function of its own, and the generic Update it reaches is ours (hooked).
void cTSCameraAnimatedController::Update(uint32_t ms, nGZSceneGraph::cIViewerRefNode *viewer)
{
    cTSCameraGenericController::Update(ms, viewer);
}

// ---- the hooks' entry points ----

using A = cTSCameraAnimatedControllerAdapters;

void *__fastcall A::Delete(void *face, void *, uint32_t flags)
{
    Self *const self = At(face, Self::kTemplateOffset);
    [[msvc::forceinline_calls]] self->cTSCameraAnimatedController::~cTSCameraAnimatedController();
    if (flags & 1) ::operator delete(self, sizeof(Self)); // sized, 0x84, as the original
    return self; // the object's start, as the original leaves in eax
}

bool __fastcall A::QueryInterface(void *face, void *, uint32_t iid, void **out)
{
    [[msvc::forceinline_calls]] return FromBehavior(face)->cTSCameraAnimatedController::QueryInterface(iid, out);
}

void __fastcall A::EnableMessages(void *face, void *, bool enable, void *context)
{
    [[msvc::forceinline_calls]] FromGeneric(face)->cTSCameraAnimatedController::EnableMessages(enable, context);
}
