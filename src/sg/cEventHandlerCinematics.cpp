#include "sg/cEventHandlerCinematics.h"

#include "game/original.h"
#include "game/vtable.h"
#include "ifaces/cITSSGSystem.h"
#include "rz/ServiceGetters.h" // CachedServiceGetter
#include "sg/SGLocalString.h"
#include "sg/EffectKeys.h"       // HandleEffectKey
#include "sg/SGNodeInterfaces.h" // cIExtension, cIObjectGraphNode
#include "sg/cChoreoHandler.h"   // ChoreoFace
#include "sg/cEventKey.h"        // cIEventKey
#include "sg/cEventKeyList.h"    // cIEventKeyList
#include "sg/cIChoreoQueue.h"
#include "sg/cIChoreoRequest.h"
#include "sg/cObject.h"

#include <cstdint>
#include <cstring>

// The compiler's constructor is the hook target for 0x2bae90 (it takes the most-derived flag, as the image's does).
#pragma comment(linker, "/alternatename:_TS_cEventHandlerCinematics_Constructor=??0cEventHandlerCinematics@nTSSG@@QAE@XZ")

namespace nTSSG {

using nGZSceneDBAnim::AsChoreoFace;
using nGZSceneDBAnim::cEventHandler;
using nGZSceneDBAnim::cIChoreoQueue;
using nGZSceneDBAnim::cIChoreoRequest;
using nGZSceneDBAnim::cIEventKey;
using nGZSceneDBAnim::cIEventKeyList;
using nGZSceneGraph::cIExtension;

namespace {
constexpr uint32_t kViewerRefNodeIid = 0x5ca76db6; // cIViewerRefNode (sg/cViewerRefNodeImpl.h): the camera's node
constexpr uint32_t kObjectVIid = 0x5d4f2bc3;       // cIObjectV (sg/cObject.h): its vbptr word 2 the cIObject
// The clip time left under which the three names are skipped (0xdb44a4).
constexpr float kNearEnd = 35.0f;

void *SceneGraphSystem() { return CachedServiceGetter<ts2_rva_10cc458, 0x9a353ce8, 0xfa353cdb>(); }
} // namespace

// 0x2bafd0.
cIGZUnknown *__cdecl cEventHandlerCinematics::Create()
{
    cEventHandlerCinematics *const handler = new cEventHandlerCinematics;
    return static_cast<cIGZUnknown *>(static_cast<cEventHandler *>(handler));
}

// 0x2bb040.
uint32_t __cdecl cEventHandlerCinematics::ClassId() { return kClassId; }

// 0x2bae90.
cEventHandlerCinematics::cEventHandlerCinematics() = default;

// 0x2baf60.
cEventHandlerCinematics::~cEventHandlerCinematics() = default;

// 0x2bb4d0. The new reference is counted through the cIGZUnknown face (dispatched), as the image's. Every other iid
// goes to cEventHandler's, so cICustomEventHandler2's iid is not answered.
// ORIGINAL-BUG: a cinematics handler does not answer cICustomEventHandler2 (0x09d1060f), an interface it has.
bool cEventHandlerCinematics::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid != cIEventHandlerCinematics::kIid) return cEventHandler::QueryInterface(iid, out);
    *out = static_cast<cIEventHandlerCinematics *>(this);
    static_cast<cIGZUnknown *>(static_cast<cEventHandler *>(this))->AddRef();
    return true;
}

// 0x2bb050.
void cEventHandlerCinematics::HandleEvents(int32_t now, int32_t, float clipTime, float, float clipEnd, bool,
                                           cIEventKeyList *keys, int32_t firstKey, cIChoreoRequest *request)
{
    // ORIGINAL-BUG: a request with no node faults in the image (the queue's cIExtension is read at offset 4 of null)
    // (0x2bb050). The request's node is its choreography queue; it is held through its cIExtension for the call.
    cIChoreoQueue *const queue = static_cast<cIChoreoQueue *>(request->Node());
    cIExtension *const extension = queue;
    if (queue) extension->AddRef();

    // On the camera's node: the cinematic controller, counted through its vbptr. On an object: its sound source.
    cIGZUnknown *viewer = nullptr;
    void *controller = nullptr;
    cIGZUnknown *soundSource = nullptr;
    if (extension->GetOwner()->QueryInterface(kViewerRefNodeIid, reinterpret_cast<void **>(&viewer))) {
        void *const held = As<ifaces::cITSSGSystem>(SceneGraphSystem())->CinematicController();
        if (held) {
            AsChoreoFace(held)->AddRef();
            controller = held;
        }
    } else {
        void *object = nullptr;
        if (extension->GetOwner()->QueryInterface(kObjectVIid, &object)) {
            cIGZUnknown *const source =
                reinterpret_cast<cIGZUnknown *>(static_cast<cIObject *>(AsChoreoFace(object)->Base(2))->GetOwner());
            if (source) {
                source->AddRef();
                soundSource = source;
            }
        }
        if (object) AsChoreoFace(object)->Release();
    }

    // Asked and not used.
    request->Progress();
    request->LoopCount();

    const int32_t count = static_cast<int32_t>(keys->Count());
    for (int32_t i = firstKey; i < count; ++i) {
        cIEventKey *const key = static_cast<cIEventKey *>(keys->GetAt(static_cast<uint32_t>(i)));
        const int32_t value = key->GetValue();
        if (value == kEffectKey) {
            // NaN left takes the direct call, as the image's comparison does.
            if (kNearEnd > clipEnd - clipTime) {
                SGLocalString name;
                key->GetProperty("effectName", &name.value);
                if (_stricmp(name.Text(), "crossFadeSnapShort") == 0 ||
                    _stricmp(name.Text(), "crossFadeSnapStandard") == 0 ||
                    _stricmp(name.Text(), "crossFadeSnapLong") == 0)
                    continue;
            }
            HandleEffectKey(key, request, now);
        } else if (value == kSoundKey) {
            SGLocalString name;
            key->GetProperty("sound_name", &name.value);
            PlayKeySound(soundSource, &name.value);
        }
    }

    if (viewer) viewer->Release();
    if (controller) AsChoreoFace(controller)->Release();
    if (soundSource) soundSource->Release();
    extension->Release();
}

// ---- the adapters ----

namespace {
uint8_t *Bytes(void *p) { return static_cast<uint8_t *>(p); }
cEventHandlerCinematics *FromUnknown(void *unknown)
{
    return reinterpret_cast<cEventHandlerCinematics *>(Bytes(unknown) - cEventHandler::kUnknown);
}
cEventHandlerCinematics *FromFace(void *face)
{
    return reinterpret_cast<cEventHandlerCinematics *>(Bytes(face) - cEventHandler::kFace);
}
} // namespace

using A = cEventHandlerCinematicsAdapters;

// 0x2baf60.
void __fastcall A::Destruct(cEventHandlerCinematics *self, void *)
{
    [[msvc::forceinline_calls]] self->cEventHandlerCinematics::~cEventHandlerCinematics();
}
// 0x2bafb0.
cEventHandlerCinematics *__fastcall A::DeletingDestructor(cEventHandlerCinematics *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cEventHandlerCinematics::~cEventHandlerCinematics();
    if (flags & 1) ::operator delete(self, cEventHandlerCinematics::kSize);
    return self;
}
// 0x2bb4d0.
bool __fastcall A::QueryInterface(void *unknown, void *, uint32_t iid, void **out)
{
    [[msvc::forceinline_calls]] return FromUnknown(unknown)->cEventHandlerCinematics::QueryInterface(iid, out);
}
// 0x2bb050.
void __fastcall A::HandleEvents(void *face, void *, int32_t now, int32_t elapsed, float clipTime, float delta,
                                float clipEnd, bool reverse, cIEventKeyList *keys, int32_t firstKey,
                                cIChoreoRequest *request)
{
    [[msvc::forceinline_calls]] FromFace(face)->cEventHandlerCinematics::HandleEvents(
        now, elapsed, clipTime, delta, clipEnd, reverse, keys, firstKey, request);
}

} // namespace nTSSG
