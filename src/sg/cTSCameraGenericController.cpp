// cTSCameraGenericController as a whole class (lane 261123h). Layout, faces and hook decisions: src/sg/cTSCameraGenericController.h.
#include "sg/cTSCameraGenericController.h"

#include "compgeom/Rigid.h" // nGZCompGeom::Dot4
#include "gz/cEventFaces.h" // the null event's vtable word
#include "gz/cIGZString.h"
#include "misc/UtilitiesC.h" // MessageIdSet
#include "rz/MiscHelpersB.h" // MessageIdSet
#include "rz/StringKeyParser.h"

#include <cstddef>
#include <cstdint>
#include <optional>

// 0xb4d290's hook target: our constructor's code. C++ cannot take a constructor's address, so a C name stands for it and
// the linker resolves that name to the constructor's decorated one (a wrong decoration fails the link).
#pragma comment(linker, "/alternatename:_L261123h_cTSCameraGenericController_Constructor=??0cTSCameraGenericController@@QAE@XZ")

static_assert(sizeof(cTSCameraGenericController) == cTSCameraGenericController::kSize,
              "cTSCameraGenericController size (the deleting destructor frees 0x80)");
static_assert(offsetof(cTSCameraGenericController, mName) == 0x08, "mName");
static_assert(offsetof(cTSCameraGenericController, mManager) == 0x28, "mManager");
static_assert(offsetof(cTSCameraGenericController, mPosition) == 0x2c, "mPosition");
static_assert(offsetof(cTSCameraGenericController, mOrientation) == 0x38, "mOrientation");
static_assert(offsetof(cTSCameraGenericController, mParams) == 0x48, "mParams");
static_assert(offsetof(cTSCameraGenericController, mMessageIds) == 0x50, "mMessageIds");
static_assert(sizeof(cTSCameraGenericController::ParamMap) == 8, "the parameter map: head and size");
static_assert(sizeof(std::set<uint32_t>) == 8, "the message id set: head and size");

namespace {

// The registry (the original's is the game global 0x10fb3a0 with its leaked holder object 0xb45510 / 0xb45960 beside it).
std::optional<nGZEvent::cEventAttributeMap> gCameraRegistry;

// The twelve records 0xb45960 stores, in its order.
const nGZEvent::cEventAttribute *const kCameraEvents[] = {
    &camevents::kZoomIn,         &camevents::kZoomOut,
    &camevents::kRotateLeft,     &camevents::kRotateRight,
    &camevents::kMoveTo,         &camevents::kMoveToImmediateAndStopMotion,
    &camevents::kMoveToRelative, &camevents::kOrient,
    &camevents::kOrientRelative, &camevents::kStartHeadingRelative,
    &camevents::kContHeadingRelative, &camevents::kViewerUpdated,
};

} // namespace

// ---- the template's registry ----

// 0xb49da0, and the first use of its holder 0xb45510: the base events stored first (the holder's 0xb45960 calls
// RegisterBaseEvents before anything else), the map a copy of the base registry as it then stands, then the camera
// events; a non-zero `id` then stores `*attribute`.
nGZEvent::cEventAttributeMap *__cdecl cTSCameraGenericControllerBehaviorTraits::RegistryFor(uint32_t id,
                                                                                         const nGZEvent::cEventAttribute *attribute)
{
    if (!gCameraRegistry) {
        nGZEvent::cAbstractBehaviorType::RegisterBaseEvents();
        gCameraRegistry.emplace(*nGZEvent::cAbstractBehaviorType::Registry());
        for (const nGZEvent::cEventAttribute *record : kCameraEvents) (*gCameraRegistry)[record->mId] = *record;
    }
    if (id != 0) (*gCameraRegistry)[id] = *attribute;
    return &*gCameraRegistry;
}

void cTSCameraGenericControllerBehaviorTraits::ResetRegistryForTest() { gCameraRegistry.reset(); }

nGZEvent::cEventAttributeMap *cTSCameraGenericControllerBehaviorTraits::Registry()
{
    const nGZEvent::cEventAttribute defaults = nGZEvent::behavior_mt::DefaultAttribute();
    return RegistryFor(0, &defaults);
}

// ---- construction ----

// 0xb4d290: the virtual bases when most-derived (the game's callers never are), the five vtables and three vtordisps
// (the compiler's), an empty name, no manager, the position the static 0x10fb3d8, the identity orientation, an empty
// parameter map (its head from the allocator service) and message id set.
cTSCameraGenericController::cTSCameraGenericController()
    : mPosition(ts2_rva_10fb3d8), mOrientation{0.0f, 0.0f, 0.0f, 1.0f}
{
}

// 0xb4d480's body: the members in reverse (the set, the map, the manager released, the name), then the template's part.
cTSCameraGenericController::~cTSCameraGenericController() = default;

// ---- own slots ----

// 0x411b70 (ret 4): the 12 bytes copied.
void cTSCameraGenericController::SetPosition(const nGZCompGeom::Vec3 *position) { mPosition = *position; }

// 0xb4dad0 (ret 4): the new orientation, or its negation when it points away from the current one (the same rotation,
// the hemisphere kept for interpolation); a NaN dot product takes the negation.
void cTSCameraGenericController::SetOrientation(const math::Quaternion *orientation)
{
    const math::Quaternion current = mOrientation;
    const math::Quaternion wanted = *orientation;
    if (0.0f <= nGZCompGeom::Dot4(&wanted.x, &current.x)) {
        mOrientation = *orientation;
        return;
    }
    mOrientation = {-wanted.x, -wanted.y, -wanted.z, -wanted.w};
}

// 0xb4d570 (8 bytes): the id into the set; true when it was not there.
bool cTSCameraGenericController::AddMessageId(uint32_t id) { return mMessageIds.insert(id).second; }

// ---- cIGZUnknown ----

// 0xb4d880 (ret 8): a null out answers false; the generic interface's iid gives the generic face (counted through the
// behaviour face's AddRef); everything else is the template's (0xa3bde0).
bool cTSCameraGenericController::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid == cITSCameraGenericController::kIid) {
        nGZEvent::cIAbstractBehavior *const behavior = this;
        *out = static_cast<cITSCameraGenericController *>(this);
        behavior->AddRef();
        return true;
    }
    return BehaviorQueryInterface(iid, out);
}

// ---- cIAbstractBehavior ----

// 0xb4d5a0 (ret 8, the record by value): the event's record from the registry, else the class's missing record
// 0x107a300 (the template's own body 0xb46c10 is the same with 0x1079b20).
nGZEvent::cEventAttribute cTSCameraGenericController::GetEventAttribute(uint32_t event)
{
    using Traits = cTSCameraGenericControllerBehaviorTraits;
    const auto found = Traits::Registry()->find(event);
    if (found != Traits::Registry()->end()) return found->second;
    return ts2_rva_107a300;
}

// 0xa3bde0 (ret 8): 1 and the behaviour type answer the behaviour face, counted; 0xfb859324 answers it uncounted.
bool cTSCameraGenericController::BehaviorQueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    nGZEvent::cIAbstractBehavior *const behavior = this;
    if (iid == 1 || iid == kIidBehavior) {
        *out = behavior;
        behavior->AddRef();
        return true;
    }
    if (iid == kIidBehaviorUncounted) {
        *out = behavior;
        return true;
    }
    return false;
}

bool cTSCameraGenericController::DoMessage(void *) { return true; }

// ---- cITSCameraGenericController ----

bool cTSCameraGenericController::Init() { return true; }

// 0xb4db50: every message id unregistered from the message target face (the ids stay in the set).
bool cTSCameraGenericController::Shutdown()
{
    mMessageIds.RemoveNotifications(static_cast<cIGZMessageTarget2 *>(this),
                                                                         nullptr);
    return true;
}

// 0xb4da80 (ret 4): the new manager counted and stored, then the old one released (nothing when it is the same).
void cTSCameraGenericController::SetManager(cIGZUnknown *manager)
{
    cIGZUnknown *const old = mManager.p;
    if (manager == old) return;
    if (manager) manager->AddRef();
    mManager.p = manager;
    if (old) old->Release();
}

// 0xb4dac0 (9 bytes, ret 4).
void cTSCameraGenericController::SetName(const char *name) { mName.s.AsInterface()->FromChar(name); }

// 0xb4d9d0 (ret 4): the source's parameter map copied over ours (not when it is ours).
void cTSCameraGenericController::CopyParams(const void *source)
{
    const ParamMap *const params =
        reinterpret_cast<const ParamMap *>(static_cast<const uint8_t *>(source) + kSourceParamsOffset);
    if (params != &mParams) mParams = *params;
}

// 0xb4d950 (two stack arguments: it reuses both slots for the walker's, which returns with ret 8): every message id
// registered with (on) or unregistered from (off) the message target face. `context` is unused here.
void cTSCameraGenericController::EnableMessages(bool enable, void *)
{
    if (enable) {
        mMessageIds.AddNotifications(static_cast<cIGZMessageTarget2 *>(this), nullptr);
        return;
    }
    mMessageIds.RemoveNotifications(static_cast<cIGZMessageTarget2 *>(this),
                                                                         nullptr);
}

void cTSCameraGenericController::UnidentifiedSlot6(uint32_t) {}

// 0xb4d910: the position back to the static 0x10fb3d8, the orientation to the identity.
void cTSCameraGenericController::Reset()
{
    mPosition = ts2_rva_10fb3d8;
    mOrientation = {0.0f, 0.0f, 0.0f, 1.0f};
}

void cTSCameraGenericController::PlaceOnScene(nGZSceneGraph::cICompositionTreeNode *) {}

// 0xb4dbb0 (ret 8): while anyone listens, the listeners hear ViewerUpdated (with a null event).
void cTSCameraGenericController::Update(uint32_t, nGZSceneGraph::cIViewerRefNode *)
{
    nGZEvent::cIAbstractBehavior *const behavior = this;
    if (static_cast<uint8_t>(behavior->IsActive())) {
        const void *nullEvent = nGZEvent::NullEventVTable();
        behavior->NotifyListeners(kViewerUpdated, 0, &nullEvent);
    }
}

bool cTSCameraGenericController::SaveState(ifaces::cIGZOStream *) { return true; }
bool cTSCameraGenericController::LoadState(ifaces::cIGZIStream *) { return true; }

// 0x9e9520 (9 bytes).
const char *cTSCameraGenericController::GetName() { return mName.s.AsInterface()->ToChar(); }

// 0xb4d6b0 (ret 4; `this` unused): the two bindings every controller has.
void cTSCameraGenericController::RegisterBindings(cITSCameraBindingTable *table)
{
    table->AddBinding({0, 1, 0, 1.0f, 9}, kBindingId1);
    table->AddBinding({0, 2, 0, 1.0f, 0x12}, kBindingId2);
}

nGZCompGeom::Vec3 cTSCameraGenericController::GetPosition() { return mPosition; }           // 0xb4db90
math::Quaternion cTSCameraGenericController::GetOrientation() { return mOrientation; }      // 0xb4d850

// 0xb4d7e0 (ret 4): the name's crc32 (lowercased) is a key.
bool cTSCameraGenericController::HasParam(const char *name)
{
    return mParams.find(StringKeyParser::Crc32(name, 1)) != mParams.end();
}

// 0xb4d760 (ret 8): the value under the name's crc32, written when found and `value` is not null.
bool cTSCameraGenericController::GetParam(const char *name, uint32_t *value)
{
    const auto found = mParams.find(StringKeyParser::Crc32(name, 1));
    if (found == mParams.end()) return false;
    if (value) *value = found->second;
    return true;
}

float cTSCameraGenericController::FieldOfView() { return 0.0f; }

// ---- the hooks' entry points ----

void *__fastcall cTSCameraGenericControllerAdapters::Delete(void *face, void *, uint32_t flags)
{
    Self *const self = reinterpret_cast<Self *>(static_cast<uint8_t *>(face) - Self::kTemplateOffset);
    [[msvc::forceinline_calls]] self->cTSCameraGenericController::~cTSCameraGenericController();
    if (flags & 1) ::operator delete(self, sizeof(Self)); // sized, 0x80, as the original
    return self; // the object's start (face - 0x74), as the original leaves in eax
}

void __fastcall cTSCameraGenericControllerAdapters::SetOrientation(Self *self, void *, const math::Quaternion *orientation)
{
    [[msvc::forceinline_calls]] self->cTSCameraGenericController::SetOrientation(orientation);
}

bool __fastcall cTSCameraGenericControllerAdapters::AddMessageId(Self *self, void *, uint32_t id)
{
    [[msvc::forceinline_calls]] return self->cTSCameraGenericController::AddMessageId(id);
}

bool __fastcall cTSCameraGenericControllerAdapters::QueryInterface(void *face, void *, uint32_t iid, void **out)
{
    [[msvc::forceinline_calls]] return FromBehavior(face)->cTSCameraGenericController::QueryInterface(iid, out);
}

nGZEvent::cEventAttribute *__fastcall cTSCameraGenericControllerAdapters::GetEventAttribute(void *face, void *,
                                                                                         nGZEvent::cEventAttribute *out,
                                                                                         uint32_t event)
{
    [[msvc::forceinline_calls]] *out = FromBehavior(face)->cTSCameraGenericController::GetEventAttribute(event);
    return out;
}

uint32_t __fastcall cTSCameraGenericControllerAdapters::Release(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromTemplateBody(face)->Behavior::Release();
}

void __fastcall cTSCameraGenericControllerAdapters::OnEvent(void *face, void *, uint32_t type, uint32_t arg1, void *data,
                                                           cIGZUnknown *arg3)
{
    [[msvc::forceinline_calls]] FromTemplateBody(face)->Behavior::OnEvent(type, arg1, data, arg3);
}

void __fastcall cTSCameraGenericControllerAdapters::NotifyListeners(void *face, void *, uint32_t type, uint32_t arg1,
                                                                   void *data)
{
    [[msvc::forceinline_calls]] FromTemplateBody(face)->Behavior::NotifyListeners(type, arg1, data);
}

bool __fastcall cTSCameraGenericControllerAdapters::AskListeners(void *face, void *, uint32_t type, uint32_t arg1, void *data)
{
    [[msvc::forceinline_calls]] return FromTemplateBody(face)->Behavior::AskListeners(type, arg1, data);
}

void __fastcall cTSCameraGenericControllerAdapters::Connect(void *face, void *, uint32_t event, cIGZUnknown *target,
                                                           uint32_t targetEvent)
{
    [[msvc::forceinline_calls]] FromTemplateBody(face)->Behavior::Connect(event, target, targetEvent);
}

void __fastcall cTSCameraGenericControllerAdapters::Disconnect(void *face, void *, uint32_t event, cIGZUnknown *target,
                                                              uint32_t targetEvent)
{
    [[msvc::forceinline_calls]] FromTemplateBody(face)->Behavior::Disconnect(event, target, targetEvent);
}

uint32_t __fastcall cTSCameraGenericControllerAdapters::GetEventCount(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromTemplateBody(face)->Behavior::GetEventCount();
}

nGZEvent::cAttributeIDRange *__fastcall cTSCameraGenericControllerAdapters::GetEventIds(void *face, void *,
                                                                                      nGZEvent::cAttributeIDRange *out)
{
    [[msvc::forceinline_calls]] *out = FromTemplateBody(face)->Behavior::GetEventIds();
    return out;
}

nGZEvent::cIConnectionManager *__cdecl cTSCameraGenericControllerAdapters::GetEventManager()
{
    return Behavior::GetEventManager();
}

void *__fastcall cTSCameraGenericControllerAdapters::RegisterEvents(void *self, void *)
{
    nGZEvent::cAbstractBehaviorType::RegisterBaseEvents();
    for (const nGZEvent::cEventAttribute *record : kCameraEvents)
        cTSCameraGenericControllerBehaviorTraits::RegistryFor(record->mId, record);
    return self;
}

bool __fastcall cTSCameraGenericControllerAdapters::Shutdown(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromGeneric(face)->cTSCameraGenericController::Shutdown();
}

void __fastcall cTSCameraGenericControllerAdapters::SetManager(void *face, void *, cIGZUnknown *manager)
{
    [[msvc::forceinline_calls]] FromGeneric(face)->cTSCameraGenericController::SetManager(manager);
}

void __fastcall cTSCameraGenericControllerAdapters::SetName(void *face, void *, const char *name)
{
    [[msvc::forceinline_calls]] FromGeneric(face)->cTSCameraGenericController::SetName(name);
}

void __fastcall cTSCameraGenericControllerAdapters::CopyParams(void *face, void *, const void *source)
{
    [[msvc::forceinline_calls]] FromGeneric(face)->cTSCameraGenericController::CopyParams(source);
}

void __fastcall cTSCameraGenericControllerAdapters::EnableMessages(void *face, void *, bool enable, void *context)
{
    [[msvc::forceinline_calls]] FromGeneric(face)->cTSCameraGenericController::EnableMessages(enable, context);
}

void __fastcall cTSCameraGenericControllerAdapters::Reset(void *face, void *)
{
    [[msvc::forceinline_calls]] FromGeneric(face)->cTSCameraGenericController::Reset();
}

void __fastcall cTSCameraGenericControllerAdapters::Update(void *face, void *, uint32_t ms,
                                                           nGZSceneGraph::cIViewerRefNode *viewer)
{
    [[msvc::forceinline_calls]] FromGeneric(face)->cTSCameraGenericController::Update(ms, viewer);
}

void __fastcall cTSCameraGenericControllerAdapters::RegisterBindings(void *face, void *, cITSCameraBindingTable *table)
{
    [[msvc::forceinline_calls]] FromGeneric(face)->cTSCameraGenericController::RegisterBindings(table);
}

nGZCompGeom::Vec3 *__fastcall cTSCameraGenericControllerAdapters::GetPosition(void *face, void *, nGZCompGeom::Vec3 *out)
{
    [[msvc::forceinline_calls]] *out = FromGeneric(face)->cTSCameraGenericController::GetPosition();
    return out;
}

math::Quaternion *__fastcall cTSCameraGenericControllerAdapters::GetOrientation(void *face, void *, math::Quaternion *out)
{
    [[msvc::forceinline_calls]] *out = FromGeneric(face)->cTSCameraGenericController::GetOrientation();
    return out;
}

bool __fastcall cTSCameraGenericControllerAdapters::HasParam(void *face, void *, const char *name)
{
    [[msvc::forceinline_calls]] return FromGeneric(face)->cTSCameraGenericController::HasParam(name);
}

bool __fastcall cTSCameraGenericControllerAdapters::GetParam(void *face, void *, const char *name, uint32_t *value)
{
    [[msvc::forceinline_calls]] return FromGeneric(face)->cTSCameraGenericController::GetParam(name, value);
}
