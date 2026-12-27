#include "sg/cEventHandlerReach.h"

#include "ifaces/GscObjectTable.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSTreeSim.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "sg/AnimatableEvents.h" // AnimRequestFor, QueueAnimEvent
#include "sg/SGLocalString.h"
#include "sg/SGNodeInterfaces.h" // cIExtension
#include "sg/SGUtilities.h"      // GetNodeTag
#include "sg/cChoreoHandler.h"   // ChoreoFace
#include "sg/cEventKey.h"        // cIEventKey
#include "sg/cEventKeyList.h"    // cIEventKeyList
#include "sg/cIAnimatable.h"     // cIAnimatable
#include "sg/cIChoreoQueue.h"
#include "sg/cIChoreoRequest.h"
#include "sg/cObject.h" // cIObject

#include <cstdint>
#include <cstdlib>
#include <cstring>

// The compiler's constructor is the hook target for 0x2ba0e0 (it takes the most-derived flag, as the image's does).
#pragma comment(linker, "/alternatename:_TS_cEventHandlerReach_Constructor=??0cEventHandlerReach@nTSSG@@QAE@XZ")

namespace nTSSG {

using nGZSceneDBAnim::AsChoreoFace;
using nGZSceneDBAnim::cEventHandler;
using nGZSceneDBAnim::cIChoreoQueue;
using nGZSceneDBAnim::cIChoreoRequest;
using nGZSceneDBAnim::cIEventKey;
using nGZSceneDBAnim::cIEventKeyList;
using nGZSceneGraph::cIExtension;

namespace {
constexpr int32_t kGrabKind = 0x65, kGrabKind2 = 0x67;
constexpr int32_t kDefaultEventCode = 9999, kEvent7Code = 9997, kNoEventCode = -1;
constexpr int32_t kDefaultPriority = 4, kDefaultEventPriority = 1, kEvent7Priority = 3;
constexpr float kNotStarted = -1.0f; // the controller's GetSyncTime while it waits for its start or end key
constexpr float kProgressScale = 100.0f; // 0xd9fac4: the request's progress as a percentage

struct Target {
    uint32_t word[2];
};

// The tree's record: the event code, the controller's GetStackObjectId, the request's progress (percent) and loop count, and
// whether its state was set.
struct EventRecord {
    uint16_t code, controllerValue, progress, loops, stateWasSet;
};
static_assert(sizeof(EventRecord) == 5 * sizeof(uint16_t));

// Helper calls on the reach handler's simulator world (the event queue (slot 1) and request lookup (slot 18) on the
// cIAnimatable face are in sg/AnimatableEvents.h; the controller is that cIAnimRequest).
struct ReachWorld {
    static ifaces::cTSObject *ObjectFor(ifaces::GscObjectTable *objects, int32_t id)
    {
        return static_cast<ifaces::cTSObject *>(objects->FindObject(id));
    }
    static ifaces::TreeOwner *TreeOwnerOf(ifaces::cTSObject *simObject) { return simObject->GetTreeOwner(); }
    static void RunTree(ifaces::cTSObject *simOwner, ifaces::TreeOwner *treeOwner, uint32_t id, const char *name,
                        EventRecord *record, int32_t tick)
    {
        // cTSObject slot 241 (0x53d460, RunTreeByName) looks up the tree by name and forwards to RunTree (slot 240).
        simOwner->RunTreeByName(treeOwner, id, const_cast<char *>(name), reinterpret_cast<uint16_t *>(record),
                                static_cast<uint32_t>(tick), 0, 1);
        simOwner->GetTreeSim()->ClearResult();
    }
};
} // namespace

// 0x2ba220.
cIGZUnknown *__cdecl cEventHandlerReach::Create()
{
    cEventHandlerReach *const handler = new cEventHandlerReach;
    return static_cast<cIGZUnknown *>(static_cast<cEventHandler *>(handler));
}

// 0x2ba290.
uint32_t __cdecl cEventHandlerReach::ClassId() { return kClassId; }

// 0x2ba0e0.
cEventHandlerReach::cEventHandlerReach() = default;

// 0x2ba1b0.
cEventHandlerReach::~cEventHandlerReach() = default;

// 0x2bae40. The new reference is counted through the cIGZUnknown face (dispatched), as the image's. Every other iid
// goes to cEventHandler's, so cICustomEventHandler2's iid is not answered.
// ORIGINAL-BUG: a reach handler does not answer cICustomEventHandler2 (0x09d1060f), an interface it has.
bool cEventHandlerReach::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid != cIEventHandlerReach::kIid) return cEventHandler::QueryInterface(iid, out);
    *out = static_cast<cIEventHandlerReach *>(this);
    static_cast<cIGZUnknown *>(static_cast<cEventHandler *>(this))->AddRef();
    return true;
}

// 0x2ba2a0.
void cEventHandlerReach::HandleEvents(int32_t now, int32_t elapsed, float clipTime, float delta, float clipEnd,
                                      bool reverse, cIEventKeyList *keys, int32_t firstKey, cIChoreoRequest *request)
{
    // The request's node is held through its cIExtension for the call. A request with no node faults in the image
    // (the queue's cIExtension is read at offset 4 of null), as does a node whose owner is not an object (the answer
    // is not checked).
    cIChoreoQueue *const queue = static_cast<cIChoreoQueue *>(request->Node());
    cIExtension *const extension = queue;
    if (queue) extension->AddRef();

    void *object = nullptr;
    extension->GetOwner()->QueryInterface(cIAnimatable::kIid, &object);
    auto *const animatable = static_cast<cIAnimatable *>(object);
    ifaces::cTSObject *const simOwner = static_cast<cIObject *>(AsChoreoFace(object)->Base(2))->GetOwner();
    ifaces::GscObjectTable *const objects = TSGlobals()->GetObjectTable();
    cIAnimRequest *const controller = animatable->AnimRequestFor(request);
    if (controller) static_cast<cIGZUnknown *>(controller)->AddRef();

    // The controller's ids, and the tree owner of the object its events are for.
    uint32_t controllerValue = 0, otherId = 0;
    uint32_t targetId = 0;
    ifaces::TreeOwner *targetOwner = nullptr;
    if (controller && controller->GetStatus() >= 0) {
        controllerValue = static_cast<uint16_t>(controller->GetStackObjectId());
        otherId = static_cast<uint16_t>(controller->GetObjectId());
        targetId = static_cast<uint32_t>(controller->GetContainerId());
        if (simOwner && targetId) {
            if (ifaces::cTSObject *const target = ReachWorld::ObjectFor(objects, static_cast<int32_t>(targetId)))
                targetOwner = ReachWorld::TreeOwnerOf(target);
        }
    }
    const int32_t progress = static_cast<int32_t>(static_cast<int64_t>(request->Progress() * kProgressScale));
    const int32_t loops = request->LoopCount();
    ifaces::TreeOwner *otherOwner = nullptr;
    if (simOwner) {
        if (ifaces::cTSObject *const other = ReachWorld::ObjectFor(objects, static_cast<int16_t>(otherId)))
            otherOwner = ReachWorld::TreeOwnerOf(other);
    }

    const uint32_t count = keys->Count();
    for (int32_t i = firstKey; i < static_cast<int32_t>(count); ++i) {
        cIEventKey *const key = static_cast<cIEventKey *>(keys->GetAt(static_cast<uint32_t>(i)));
        switch (static_cast<uint32_t>(key->GetValue())) {
        case kControllerKey: {
            if (!controller) break;
            if (!(controller->GetSyncTime() == kNotStarted) || request->Repeats()) break;
            SGLocalString action;
            key->GetProperty("action", reinterpret_cast<cIGZString *>(&action.value));
            // Playing backwards the controller starts at its "begin" key, else at its "end" key (NaN rate: "end").
            const char *const wanted = 0.0f > request->Rate() ? "begin" : "end";
            if (_stricmp(action.Text(), wanted) != 0) break;
            const int32_t offset = KeyOffset(elapsed, clipTime, delta, clipEnd, reverse, key->GetTime());
            controller->SetSyncTick(offset + now);
            if (controller->IsFlagKind()) {
                animatable->SetUnidentified144(request->EndTickEstimate(false));
                animatable->SetLastSyncTick(controller->GetSyncTick());
            }
            break;
        }
        case kDefaultEventKey:
        case kEvent7Key:
        case kNamedEventKey:
        case kNoEventKey: {
            if (!controller || !simOwner) break;
            int32_t code = 0, priority = kDefaultPriority;
            switch (static_cast<uint32_t>(key->GetValue())) {
            case kNamedEventKey: {
                SGLocalString event;
                key->GetProperty("event", reinterpret_cast<cIGZString *>(&event.value));
                code = atoi(event.Text());
                break;
            }
            case kDefaultEventKey:
                code = kDefaultEventCode;
                priority = kDefaultEventPriority;
                break;
            case kEvent7Key:
                code = kEvent7Code;
                priority = kEvent7Priority;
                break;
            case kNoEventKey:
                priority = kDefaultPriority;
                code = kNoEventCode;
                break;
            }
            const int32_t offset = KeyOffset(elapsed, clipTime, delta, clipEnd, reverse, key->GetTime());

            SGLocalString tag;
            if (nGZSceneGraph::GetNodeTag(object ? static_cast<cIObject *>(AsChoreoFace(object)->Base(2)) : nullptr))
                tag.value.mString.assign(
                    nGZSceneGraph::GetNodeTag(object ? static_cast<cIObject *>(AsChoreoFace(object)->Base(2)) : nullptr));
            const bool forward = request->Rate() >= 0.0f; // NaN: false
            const bool mirrored = request->IsMirrored();
            const bool topLevel = request->IsTopLevel();
            QueueAnimEvent(animatable, controller, request, tag.Text(), offset + now, priority, forward, mirrored,
                           topLevel, static_cast<uint16_t>(code), kStateFromRequest);

            EventRecord record;
            record.code = static_cast<uint16_t>(code);
            record.controllerValue = static_cast<uint16_t>(controllerValue);
            record.progress = static_cast<uint16_t>(progress);
            record.loops = static_cast<uint16_t>(loops);
            record.stateWasSet = request->StateWasSet() ? 1 : 0;
            if (code == 0) animatable->CarryOutTransfer(controller);

            // The object's target is the controller's while the trees run, then put back.
            const Target saved = *reinterpret_cast<const Target *>(animatable->EventPair());
            SGLocalString savedName(animatable->LastAnimationName());
            Target target;
            controller->GetAnimationKey(target.word);
            animatable->SetLastAnimation(target.word, controller->GetAnimName());
            if (targetOwner)
                ReachWorld::RunTree(simOwner, targetOwner, targetId, "CT - Reach - Events", &record, offset);
            if (code == 0) {
                if (otherOwner) {
                    const bool grab = controller->GetStatus() == kGrabKind ||
                                      controller->GetStatus() == kGrabKind2;
                    ReachWorld::RunTree(simOwner, otherOwner, otherId, grab ? "CT - Grab" : "CT - Put", &record,
                                        offset);
                }
                animatable->RestoreRequest(controller);
            }
            animatable->SetLastAnimation(saved.word, savedName.Text());
            break;
        }
        case kSoundKey: {
            SGLocalString name;
            key->GetProperty("sound_name", reinterpret_cast<cIGZString *>(&name.value));
            PlayKeySound(reinterpret_cast<cIGZUnknown *>(simOwner), &name.value);
            break;
        }
        default:
            break;
        }
    }

    if (controller) static_cast<cIGZUnknown *>(controller)->Release();
    if (object) AsChoreoFace(object)->Release();
    extension->Release();
}

// ---- the adapters ----

namespace {
uint8_t *Bytes(void *p) { return static_cast<uint8_t *>(p); }
cEventHandlerReach *FromUnknown(void *unknown)
{
    return reinterpret_cast<cEventHandlerReach *>(Bytes(unknown) - cEventHandler::kUnknown);
}
cEventHandlerReach *FromFace(void *face) { return reinterpret_cast<cEventHandlerReach *>(Bytes(face) - cEventHandler::kFace); }
} // namespace

using A = cEventHandlerReachAdapters;

// 0x2ba1b0.
void __fastcall A::Destruct(cEventHandlerReach *self, void *)
{
    [[msvc::forceinline_calls]] self->cEventHandlerReach::~cEventHandlerReach();
}
// 0x2ba200.
cEventHandlerReach *__fastcall A::DeletingDestructor(cEventHandlerReach *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cEventHandlerReach::~cEventHandlerReach();
    if (flags & 1) ::operator delete(self, cEventHandlerReach::kSize);
    return self;
}
// 0x2bae40.
bool __fastcall A::QueryInterface(void *unknown, void *, uint32_t iid, void **out)
{
    [[msvc::forceinline_calls]] return FromUnknown(unknown)->cEventHandlerReach::QueryInterface(iid, out);
}
// 0x2ba2a0.
void __fastcall A::HandleEvents(void *face, void *, int32_t now, int32_t elapsed, float clipTime, float delta,
                                float clipEnd, bool reverse, cIEventKeyList *keys, int32_t firstKey,
                                cIChoreoRequest *request)
{
    [[msvc::forceinline_calls]] FromFace(face)->cEventHandlerReach::HandleEvents(now, elapsed, clipTime, delta, clipEnd,
                                                                               reverse, keys, firstKey, request);
}

} // namespace nTSSG
