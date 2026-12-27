// nTSSG::cCameraBuild as a whole class (lane 261124o). Layout, faces and hook decisions: src/sg/cCameraBuild.h.
#include "sg/cCameraBuild.h"

#include "game/vtable.h"
#include "gz/cIGZMessage2Standard.h"
#include "rz/StaticGetters2.h" // GetCachedSingletonB
#include "sg/cCameraLive.h"    // MapWheelToZoomEvents
#include "sg/cITSCameraControllerManager.h"
#include "ui/cTSMainToolbar.h"
#include "world/WorldService.h" // CachedWorldDB

#include <cstring>
#include <new>

// 0x35a1b0's hook target: our constructor's code (see the generic controller's note on /alternatename).
#pragma comment(linker, "/alternatename:_L261124o_nTSSG_cCameraBuild_Constructor=??0cCameraBuild@nTSSG@@QAE@XZ")

using nTSSG::cCameraBuild;
using Sims1 = cTSCameraSmoothSims1Controller;
using nGZCompGeom::Vec3;

static_assert(sizeof(cCameraBuild) == cCameraBuild::kSize, "cCameraBuild size (the Sims 1 controller's 0x47c)");

// ---- construction ----

// 0x35a1b0: the Sims 1 controller's constructor, then the class's tables (the compiler's).
cCameraBuild::cCameraBuild() = default;

// 0x35a510: a new object (the library's operator new; null when it fails), answered as the behaviour face (reached
// through the settings face, as the original).
nGZEvent::cIAbstractBehavior *__cdecl cCameraBuild::Create()
{
    cCameraBuild *const object = new (std::nothrow) cCameraBuild;
    if (!object) return nullptr;
    return static_cast<nGZEvent::cIAbstractBehavior *>(static_cast<cITSCameraSmoothSims1Controller *>(object));
}

// ---- own slots ----

// 0x35a850: x and y kept a unit inside the world database's bounds (each axis the low bound first; a NaN coordinate or
// bound leaves the coordinate as it is), z as given, then the Sims 1 controller's SetTargetPoint.
void cCameraBuild::SetTargetPoint(const Vec3 *point)
{
    Vec3 p = *point;
    const float loX = worldsvc::CachedWorldDB()->GetMinXF() + kWorldMargin;
    const float hiX = worldsvc::CachedWorldDB()->GetMaxXF() - kWorldMargin;
    if (loX > p.x) p.x = loX;
    if (p.x > hiX) p.x = hiX;
    const float loY = worldsvc::CachedWorldDB()->GetMinYF() + kWorldMargin;
    const float hiY = worldsvc::CachedWorldDB()->GetMaxYF() - kWorldMargin;
    if (loY > p.y) p.y = loY;
    if (p.y > hiY) p.y = hiY;
    Sims1::SetTargetPoint(&p);
}

// ---- cIGZMessageTarget2 ----

// 0x35a420: the two rotation messages are passed as each other while the lot view's level view is off (the type put
// back after; the Sims 1 controller's answer returned). 0x0ca8d3f3 activates the camera man. Then (and for every other
// message) the Sims 1 controller's DoMessage.
bool cCameraBuild::DoMessage(void *data)
{
    auto *const message = static_cast<cIGZMessage2Standard *>(data);
    const uint32_t type = message->GetType();
    const auto swapped = [&](uint32_t as) -> int {
        auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
        if (!toolbar || toolbar->RotatesCameraSims1Way()) return -1;
        message->SetType(as);
        const bool answer = Sims1::DoMessage(data);
        message->SetType(type);
        return answer ? 1 : 0;
    };
    switch (type) {
    case kMessageRotateLeft:
        if (const int answer = swapped(kMessageRotateRight); answer >= 0) return answer != 0;
        break;
    case kMessageRotateRight:
        if (const int answer = swapped(kMessageRotateLeft); answer >= 0) return answer != 0;
        break;
    case kMessageHandOver:
        // ORIGINAL-BUG: the manager is used without a null check (it is set before any message arrives).
        static_cast<cITSCameraControllerManager *>(mManager.p)->ActivateController("CameraMan");
        break;
    default:
        break;
    }
    return Sims1::DoMessage(data);
}

// ---- cITSCameraGenericController ----

// 0x35a600: the Sims 1 controller's Init (false stops here), then the hand-over message added.
bool cCameraBuild::Init()
{
    if (!Sims1::Init()) return false;
    AddMessageId(kMessageHandOver);
    return true;
}

// 0x35a6f0: the Sims 1 controller's; when enabled, every value at its target, the heading valid, the nearest zoom level
// and the follow motion stopped (generic slot 6); then, when the manager's active controller is a Sims 1 controller named
// "Live", its state copied (own slot 8).
void cCameraBuild::EnableMessages(bool enable, void *context)
{
    Sims1::EnableMessages(enable, context);
    if (!enable) return;
    SnapToTargets();
    mHeadingValid = true;
    SetZoomLevel(0);
    UnidentifiedSlot6(1);
    auto *const manager = static_cast<cITSCameraControllerManager *>(mManager.p);
    if (!manager || !manager->GetPreviousController()) return;
    cITSCameraSmoothSims1Controller *other = nullptr;
    cITSCameraGenericController *const previous = manager->GetPreviousController();
    if (previous->QueryInterface(cITSCameraSmoothSims1Controller::kIid, reinterpret_cast<void **>(&other))) {
        const char *const name = other->GetName();
        if (name && !_stricmp(name, "Live")) CopyStateFrom(reinterpret_cast<cTSCameraGenericController *>(other));
    }
    if (other) other->Release();
}

// 0x358a50 (shared_vf_358a46): the live camera's wheel bindings.
void cCameraBuild::RegisterBindings(cITSCameraBindingTable *table) { nTSSG::MapWheelToZoomEvents(table); }

// ---- the hooks' entry points ----

using A = cCameraBuildAdapters;

void __fastcall A::SetTargetPoint(Self *self, void *, const Vec3 *point)
{
    [[msvc::forceinline_calls]] self->nTSSG::cCameraBuild::SetTargetPoint(point);
}

bool __fastcall A::DoMessage2(void *face, void *, void *message)
{
    [[msvc::forceinline_calls]] return At(face, Self::kMessage2Offset)->nTSSG::cCameraBuild::DoMessage(message);
}

bool __fastcall A::Init(void *face, void *)
{
    [[msvc::forceinline_calls]] return At(face, Self::kGenericOffset)->nTSSG::cCameraBuild::Init();
}

void __fastcall A::EnableMessages(void *face, void *, bool enable, void *context)
{
    [[msvc::forceinline_calls]] At(face, Self::kGenericOffset)->nTSSG::cCameraBuild::EnableMessages(enable, context);
}
