#include "sg/cCustomEventHandler2.h"
#include "rz/ServiceGetters.h"

#include "audio/cTSAudioEvent.h" // cITSAudioEvent
#include "game/original.h"
#include "game/vtable.h" // As
#include "gz/cIGZCOM.h"
#include "gz/cIGZMessage2Standard.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/cIGZMessageServer2.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cIWorldOutsideSupport.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cITSWeatherInfo.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSTreeSim.h"
#include "rz/RZMessageServer.h" // GetCachedMessageServer
#include "rz/RZAutoRef.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/StaticGetters.h"   // GZCOM
#include "rz/cRZString.h"
#include "sg/SGLocalString.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"    // FindNodeByName, GetNodeTag
#include "sg/AnimatableEvents.h" // AnimRequestFor, QueueAnimEvent
#include "sg/EffectKeys.h"        // EffectManagerOf, HandleEffectKey
#include "sg/cChoreoHandler.h"   // ChoreoFace
#include "sg/cIAnimatable.h"     // cIAnimatable
#include "sg/cEventKey.h"      // cIEventKey
#include "sg/cEventKeyList.h"  // cIEventKeyList
#include "sg/cIChoreoQueue.h"
#include "sg/cIChoreoRequest.h"
#include "sg/cObject.h" // cIObject
#include "simantics/SimGeometry.h"
#include "sg/cIChoreoRequestLookAt.h"
#include "ts/CountedRef.h"
#include "ts/cITSEffectsExtension.h"
#include "ts/cTSGlobals.h" // cITSGlobals
#include "ts/cTSObjectSelector.h"
#include "ts/cTSRoutingObjectAggregate.h"
#include "world/WorldService.h" // CachedWorldDB
#include "world/WorldTileMath.h"
#include "world/cWorldDB.h"     // cIWorldDB

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>
#include "sg/cCameraEffectsSupport.h" // cITSVisualEffectFull

// The compiler's constructor is the hook target for 0x2b7db0 (it takes the most-derived flag, as the image's does).
#pragma comment(linker, "/alternatename:_TS_cCustomEventHandler2_Constructor=??0cCustomEventHandler2@nTSSG@@QAE@XZ")

namespace nTSSG {

using nGZSceneDBAnim::AsChoreoFace;
using nGZSceneDBAnim::cEventHandler;
using nGZSceneDBAnim::cIChoreoQueue;
using nGZSceneDBAnim::cIChoreoRequest;
using nGZSceneDBAnim::cIEventHandler;
using nGZSceneDBAnim::cIEventKey;
using nGZSceneDBAnim::cIEventKeyList;
using nGZSceneGraph::cIExtension;

// 0x2b7f30.
cIGZUnknown *__cdecl cCustomEventHandler2::Create()
{
    cCustomEventHandler2 *const handler = new cCustomEventHandler2;
    return static_cast<cIGZUnknown *>(static_cast<cEventHandler *>(handler));
}

// 0x2b7fa0.
uint32_t __cdecl cCustomEventHandler2::ClassId() { return kClassId; }

// 0x2b7db0.
cCustomEventHandler2::cCustomEventHandler2() = default;

// 0x2b7e60.
cCustomEventHandler2::~cCustomEventHandler2() = default;

// 0x2b9d40. The new reference is counted through the cIGZUnknown face (dispatched), as the image's.
bool cCustomEventHandler2::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid != cICustomEventHandler2::kIid) return cEventHandler::QueryInterface(iid, out);
    *out = static_cast<cICustomEventHandler2 *>(this);
    static_cast<cIGZUnknown *>(static_cast<cEventHandler *>(this))->AddRef();
    return true;
}

namespace {

constexpr uint32_t kEffectOwnerIid = 0x4512dd13;  // what the node's owner gives the effect manager for
constexpr uint32_t kSceneNodeClass = 0xbc66baec;    // the sim's routing aggregate (cTSObject::FindModelInterface)

// The event keys' values (cIEventKey slot 12).
enum KeyValue : uint32_t {
    kControllerKey = 2,
    kDefaultEventKey = 3,
    kLookKey = 4,
    kStateEventKey = 6,
    kEvent7Key = 7,
    kEffectKey = 8,
    kIgnoredKeyFirst = 0x3e9, // to 0x3ec
    kNamedEventKey = 0x3ed,
    kIgnoredKey2First = 0x3ee, // to 0x3f4
    kSoundKey = 0x3f6,
    kNodeIndexKey = 0x3f7,
    kNoEventKey = 0xffffffff,
};

constexpr int32_t kNoLookTarget = 0x7fffff00;

constexpr int32_t kDefaultEventCode = 9999, kStateEventCode = 9998, kEvent7Code = 9997, kNoEventCode = -1;
constexpr int32_t kDefaultPriority = 4, kDefaultEventPriority = 1, kEvent7Priority = 3;
// The look states: 0x26b0 and 0x26b2 mark the record; from 0x26b1 (signed 16-bit) a second, default event follows.
constexpr uint16_t kLookMarkedState = 0x26b0, kLookMarkedState2 = 0x26b2;
constexpr int16_t kLookSecondEventState = 0x26b1;
constexpr int32_t kEffectStartMode = 3;
constexpr float kNotStarted = -1.0f;     // the controller's GetSyncTime while it waits for its start or end key
constexpr float kProgressScale = 100.0f; // 0xd9fac4: the request's progress as a percentage

struct Target {
    uint32_t word[2];
};

// The tree's record: the event code (or look state), the controller's GetStackObjectId, then for events the request's
// progress (percent), loop count and whether its state was set; for looks the progress (0 without a target), the
// look target (0xffff without one) and whether the state is a marked one.
struct EventRecord {
    uint16_t code, controllerValue, progress, loops, flag;
};

void RunTree(ifaces::cTSObject *simOwner, ifaces::TreeOwner *treeOwner, uint32_t id, uint32_t treeId, EventRecord *record, int32_t tick)
{
    simOwner->RunTree(treeOwner, id, treeId, &record->code, static_cast<uint32_t>(tick), 0, 1);
    reinterpret_cast<ifaces::cTSTreeSim *>(simOwner->GetTreeSim())->ClearResult();
}

// The object node's tag (its cIObject's), or empty.
void ReadTag(cIObject *node, SGLocalString *tag)
{
    if (nGZSceneGraph::GetNodeTag(node))
        tag->value.mString.assign(nGZSceneGraph::GetNodeTag(node));
}

// The object's target is the controller's while `run` runs, then put back.
template <class Run> void WithControllerTarget(cIAnimatable *animatable, cIAnimRequest *controller, Run run)
{
    Target saved;
    std::memcpy(&saved, animatable->EventPair(), sizeof(saved));
    SGLocalString savedName(animatable->LastAnimationName());
    Target target;
    controller->GetAnimationKey(target.word);
    animatable->SetLastAnimation(target.word, controller->GetAnimName());
    run();
    animatable->SetLastAnimation(saved.word, savedName.Text());
}

} // namespace

// 0x2b83c0.
void cCustomEventHandler2::HandleEvents(int32_t now, int32_t elapsed, float clipTime, float delta, float clipEnd,
                                        bool reverse, cIEventKeyList *keys, int32_t firstKey, cIChoreoRequest *request)
{
    // The request's node is held through its cIExtension for the call. A node with no owner does nothing; an owner
    // that is not an object faults in the image (the answer is not checked).
    cIChoreoQueue *const queue = static_cast<cIChoreoQueue *>(request->Node());
    cIExtension *const extension = queue;
    if (!queue) return;
    extension->AddRef();
    if (!extension->GetOwner()) {
        extension->Release();
        return;
    }
    // ORIGINAL-BUG: the QueryInterface answer is not checked; an owner without cIAnimatable faults below.
    void *rawObject = nullptr;
    extension->GetOwner()->QueryInterface(cIAnimatable::kIid, &rawObject);
    auto *const object = static_cast<cIAnimatable *>(rawObject);
    ifaces::cTSObject *const simOwner = object->GetOwner();
    cIAnimRequest *const controller = object->AnimRequestFor(request);
    if (controller) static_cast<cIGZUnknown *>(controller)->AddRef();

    uint32_t controllerValue = 0, definitionId = 0;
    if (controller && controller->GetStatus() >= 0) {
        controllerValue = static_cast<uint16_t>(controller->GetStackObjectId());
        definitionId = static_cast<uint32_t>(controller->GetBehaviorGuid());
    }
    const int32_t progress = static_cast<int32_t>(static_cast<int64_t>(request->Progress() * kProgressScale));
    const int32_t loops = request->LoopCount();
    // The tree owner of the controller's object definition (looked up for id 0 too).
    ifaces::TreeOwner *treeOwner = nullptr;
    ifaces::GscObjectDefTable *const definitions = TSGlobals()->GetObjectDefTable();
    if (void *const definition = definitions->FindRecord(definitionId))
        treeOwner = As<ifaces::TreeOwner>(static_cast<::cITSObjectSelector *>(definition)->GetBehavior());

    const uint32_t count = keys->Count();
    for (int32_t i = firstKey; i < static_cast<int32_t>(count); ++i) {
        cIEventKey *const key = static_cast<cIEventKey *>(keys->GetAt(static_cast<uint32_t>(i)));
        switch (static_cast<uint32_t>(key->GetValue())) {
        case kControllerKey: {
            if (!controller) break;
            if (!(controller->GetSyncTime() == kNotStarted) || request->Repeats()) break;
            SGLocalString action;
            key->GetProperty("action", action.value.AsInterface());
            // Playing backwards the controller starts at its "begin" key, else at its "end" key (NaN rate: "end").
            const char *const wanted = 0.0f > request->Rate() ? "begin" : "end";
            if (_stricmp(action.Text(), wanted) != 0) break;
            const int32_t offset = KeyOffset(elapsed, clipTime, delta, clipEnd, reverse, key->GetTime());
            controller->SetSyncTick(offset + now);
            if (controller->IsFlagKind()) {
                object->SetUnidentified144(request->EndTickEstimate(false));
                object->SetLastSyncTick(static_cast<uint32_t>(controller->GetSyncTick()));
            }
            break;
        }
        case kDefaultEventKey:
        case kStateEventKey:
        case kEvent7Key:
        case kNamedEventKey:
        case kNoEventKey: {
            if (!controller || !simOwner) break;
            int32_t code = 0, priority = kDefaultPriority;
            switch (static_cast<uint32_t>(key->GetValue())) { // read again
            case kEvent7Key:
                code = kEvent7Code;
                priority = kEvent7Priority;
                break;
            case kDefaultEventKey:
                code = kDefaultEventCode;
                priority = kDefaultEventPriority;
                break;
            case kStateEventKey:
                code = kStateEventCode;
                priority = kDefaultPriority;
                break;
            case kNamedEventKey: {
                SGLocalString event;
                key->GetProperty("event", event.value.AsInterface());
                code = atoi(event.Text());
                break;
            }
            case kNoEventKey:
                code = kNoEventCode;
                priority = kDefaultPriority;
                break;
            default: // the key's value changed since it was read: cEventHandler's walk, then an event with code 0
                cEventHandler::HandleEvents(now, elapsed, clipTime, delta, clipEnd, reverse, keys, firstKey, request);
                break;
            }
            const int32_t offset = KeyOffset(elapsed, clipTime, delta, clipEnd, reverse, key->GetTime());

            SGLocalString tag;
            ReadTag(object, &tag);
            const bool forward = request->Rate() >= 0.0f; // NaN: false
            const bool mirrored = request->IsMirrored();
            QueueAnimEvent(object, controller, request, tag.Text(), offset + now, priority, forward, mirrored,
                           request->IsTopLevel(), static_cast<uint16_t>(code), kStateFromRequest);

            // A default or event-7 key tells the controller's listener, then stops the controller.
            if (key->GetValue() == static_cast<int32_t>(kDefaultEventKey) ||
                key->GetValue() == static_cast<int32_t>(kEvent7Key)) {
                if (controller->GetEventCallback()) {
                    controller->GetEventCallback()->Fire();
                    controller->SetEventCallback(nullptr);
                }
            }

            EventRecord record;
            record.code = static_cast<uint16_t>(code);
            record.controllerValue = static_cast<uint16_t>(controllerValue);
            record.progress = static_cast<uint16_t>(progress);
            record.loops = static_cast<uint16_t>(loops);
            record.flag = request->StateWasSet() ? 1 : 0;
            if (treeOwner && static_cast<uint16_t>(controller->GetEventTree()) != 0) {
                WithControllerTarget(object, controller, [&] {
                    RunTree(simOwner, treeOwner, controllerValue, static_cast<uint16_t>(controller->GetEventTree()), &record,
                            offset);
                });
            }
            break;
        }
        case kLookKey: {
            if (!controller || !simOwner) break;
            // ORIGINAL-BUG: the request's look face is asked without a null check; a request without it faults below.
            void *rawLook = nullptr;
            AsChoreoFace(request)->Unknown()->QueryInterface(nGZSceneDBAnim::cIChoreoRequestLookAt::kIid, &rawLook);
            auto *const look = static_cast<nGZSceneDBAnim::cIChoreoRequestLookAt *>(rawLook);
            SGLocalString stateText;
            key->GetProperty("look_state", stateText.value.AsInterface());
            const uint16_t state = static_cast<uint16_t>(atoi(stateText.Text()));
            EventRecord record;
            record.code = state;
            record.controllerValue = static_cast<uint16_t>(controllerValue);
            if (static_cast<int32_t>(look->LookHoldTimeLeft()) == kNoLookTarget) {
                record.progress = 0;
                record.loops = 0xffff;
            } else {
                record.progress = static_cast<uint16_t>(progress);
                record.loops = static_cast<uint16_t>(look->LookHoldTimeLeft());
            }
            record.flag = (state == kLookMarkedState || state == kLookMarkedState2) ? 1 : 0;

            SGLocalString tag;
            ReadTag(object, &tag);
            // The state's event, then from kLookSecondEventState a default one, both a delta from now.
            for (int32_t pass = 0; pass < 2; ++pass) {
                int32_t priority = kDefaultPriority;
                uint32_t code = state;
                if (pass == 1) {
                    if (static_cast<int16_t>(state) < kLookSecondEventState) break;
                    priority = kDefaultEventPriority;
                    code = kDefaultEventCode;
                }
                QueueAnimEvent(object, controller, request, tag.Text(), static_cast<int32_t>(delta) + now, priority,
                               true, false, true, code, static_cast<uint32_t>(record.flag == 1));
            }
            if (treeOwner) {
                WithControllerTarget(object, controller, [&] {
                    if (static_cast<uint16_t>(controller->GetEventTree()) == 0) return;
                    // ORIGINAL-BUG: the tree's tick is the delta truncated to 16 bits, not a tick offset (0x2b8982).
                    RunTree(simOwner, treeOwner, controllerValue, static_cast<uint16_t>(controller->GetEventTree()), &record,
                            static_cast<uint16_t>(static_cast<int32_t>(delta)));
                    if (static_cast<int16_t>(state) >= kLookSecondEventState) {
                        record.code = kDefaultEventCode;
                        RunTree(simOwner, treeOwner, controllerValue, static_cast<uint16_t>(controller->GetEventTree()), &record,
                                static_cast<uint16_t>(static_cast<int32_t>(delta)));
                    }
                });
            }
            if (look) AsChoreoFace(look)->Release();
            break;
        }
        case kEffectKey: {
            HandleEffectKey(key, request, now);
            // ORIGINAL-BUG: the request's node and its owner are dereferenced without null checks.
            void *effects = nullptr;
            cIExtension *const node = static_cast<cIChoreoQueue *>(request->Node());
            if (node->GetOwner()->QueryInterface(kEffectOwnerIid, &effects)) {
                nGZSceneGraph::cITSEffectsExtension *const manager =
                    EffectManagerOf(static_cast<nGZSceneGraph::cICompositionTreeNode *>(effects));
                SGLocalString effectName, boneName;
                key->GetProperty("effectName", effectName.value.AsInterface());
                key->GetProperty("boneName", boneName.value.AsInterface());
                if (void *const effect = manager->FindEffect(effectName.Text(), boneName.Text(), 0))
                    static_cast<cITSVisualEffectFull *>(effect)->SetResource(kEffectStartMode,
                                                                             reinterpret_cast<cIGZUnknown *>(simOwner));
            }
            if (effects) static_cast<cIGZUnknown *>(effects)->Release();
            break;
        }
        case kSoundKey: {
            SGLocalString name;
            key->GetProperty("sound_name", name.value.AsInterface());
            PlayKeySound(reinterpret_cast<cIGZUnknown *>(simOwner), &name.value);
            SoundKeyFollowUp(simOwner, &name.value, request, now);
            break;
        }
        case kNodeIndexKey: {
            SGLocalString indexText;
            key->GetProperty("nodeindex", indexText.value.AsInterface());
            const int32_t index = atoi(indexText.Text());
            if (index < 0) break;
            void *sceneNode = nullptr;
            if (simOwner && simOwner->FindModelInterface(kSceneNodeClass, cITSRoutingObjectAggregate::kIid, &sceneNode))
                static_cast<cITSRoutingObjectAggregate *>(sceneNode)->RunPortalTreeAhead(
                    index, KeyOffset(elapsed, clipTime, delta, clipEnd, reverse, key->GetTime()));
            if (sceneNode) AsChoreoFace(sceneNode)->Release();
            break;
        }
        case kIgnoredKeyFirst:
        case kIgnoredKeyFirst + 1:
        case kIgnoredKeyFirst + 2:
        case kIgnoredKeyFirst + 3:
        case kIgnoredKey2First:
        case kIgnoredKey2First + 1:
        case kIgnoredKey2First + 2:
        case kIgnoredKey2First + 3:
        case kIgnoredKey2First + 4:
        case kIgnoredKey2First + 5:
        case kIgnoredKey2First + 6:
            break;
        default:
            cEventHandler::HandleEvents(now, elapsed, clipTime, delta, clipEnd, reverse, keys, firstKey, request);
            break;
        }
    }

    if (controller) static_cast<cIGZUnknown *>(controller)->Release();
    if (object) AsChoreoFace(object)->Release();
    extension->Release();
}

namespace {

constexpr uint32_t kSoundFlagsAttribute = 0x22;
constexpr uint16_t kNoSoundsFlag = 0x2, kNoVoiceFlag = 0x10;
constexpr uint32_t kAudioEventClass = 0xcbc79579;  // the director's audio event class
constexpr uint32_t kPlayEvent = 0xcbc78960;        // the event id
constexpr uint32_t kSoundMessageType = 0xcc1533b9; // the message the event is sent as
constexpr uint32_t kPersonIid = 0x5a69d3d5;        // cITSPerson
constexpr uint32_t kSkeletonClass = 0xfa1c39f7, kSkeletonIid = 0xfa1c39ed; // the object's model node (slot 12)
// The event's keys.
enum : uint32_t {
    kNameKey = 0x2bcb73fc, kRoomKey = 0x0c683d79, kLevelKey = 0x0c683d7d, kObjectIdKey = 0xabd5d0a2,
    kPersonData3aKey = 0xabd5ce41, kPersonData41Key = 0x8bd5ce44, kPersonData58Key = 0x2bd5ce4d,
    kPositionKey = 0xabcb73f3, kDirectionKey = 0xcbcb73f8,
};
// The person data fields read (cITSPerson slot 10, flag 1); kGroundedField says the height is kept at or above 0.
constexpr uint32_t kPersonField3a = 0x3a, kPersonField41 = 0x41, kPersonField58 = 0x58, kGroundedField = 0x40;

struct Vector3 {
    float x, y, z;
};

// The skeleton's reference, released through its virtual base when the scope ends.
struct SkeletonRef {
    RZAutoRef mRef{nullptr};
    SkeletonRef() = default;
    SkeletonRef(const SkeletonRef &) = delete;
    ~SkeletonRef() noexcept { mRef.ReleaseVirtualBase(); }
};

void *SoundProbe() { return GetCachedSoundProbe(); }

} // namespace

// 0x2b97b0.
void cCustomEventHandler2::PlayKeySound(cIGZUnknown *object, cRZString *name)
{
    if (!SoundProbe() || !object) return;
    ifaces::cTSObject *const sim = As<ifaces::cTSObject>(object);
    const uint16_t flags = sim->GetAttribute(kSoundFlagsAttribute);
    if (flags & kNoSoundsFlag) return;
    if ((flags & kNoVoiceFlag) && name->StartsWith("vox", 3, true)) return; // 0xda8854

    fx::CountedRef<cITSAudioEvent> event;
    void *rawEvent = nullptr;
    GZCOM()->GetClassObject(kAudioEventClass, cITSAudioEvent::kIid, &rawEvent);
    event.Adopt(static_cast<cITSAudioEvent *>(rawEvent));
    if (!event.Get()) return;
    event->SetEventId(kPlayEvent);
    event->SetText(kNameKey, name->AsInterface());
    event->SetUint32(kRoomKey, uint32_t(int32_t(int16_t(sim->GetOwnerId()))));
    event->SetSint32(kLevelKey, int32_t(sim->GetCategory()) - 1);
    event->SetUint32(kObjectIdKey, uint32_t(int32_t(int16_t(sim->GetObjectId()))));

    Vector3 position, direction;
    fx::CountedRef<cIGZUnknown> person; // its cITSPerson face
    void *rawPerson = nullptr;
    const bool isPerson = sim->QueryInterface(kPersonIid, &rawPerson);
    person.Adopt(static_cast<cIGZUnknown *>(rawPerson));
    if (!isPerson) {
        // A plain object: where it stands, facing its notch (notch n at n * pi / 4).
        const int32_t level = sim->GetCategory();
        float made[3];
        const float *const at = worldmath::FixedToPosition(made, static_cast<const int32_t *>(sim->GetFixedPosition()), level);
        position = {at[0], at[1], at[2]};
        const float angle = float(sim->GetFacingNotch()) * 3.14159265f * 0.25f; // 0xda77d8, 0xda03e0
        direction.x = -float(std::sin(double(angle)));
        direction.y = float(std::cos(double(angle)));
        direction.z = 0.0f;
    } else {
        if (!sim->IsAvailable()) return; // a person that is not (yet) a sim
        ifaces::cITSPerson *const data = As<ifaces::cITSPerson>(person.Get());
        event->SetUint32(kPersonData3aKey, uint32_t(int32_t(int16_t(data->GetPersonData(kPersonField3a, 1)))));
        event->SetUint32(kPersonData41Key, uint32_t(int32_t(int16_t(data->GetPersonData(kPersonField41, 1)))));
        event->SetUint32(kPersonData58Key, uint32_t(int32_t(int16_t(data->GetPersonData(kPersonField58, 1)))));
        // ORIGINAL-BUG: without a model node the position and direction are sent uninitialised (the stack's leftovers);
        // ours sends zeros.
        position = {0.0f, 0.0f, 0.0f};
        direction = {0.0f, 0.0f, 0.0f};
        {
            SkeletonRef skeleton; // its face's cIGZUnknown is a virtual base: released through the vbptr (0x210cfc)
            if (sim->QueryModelInterface(kSkeletonClass, kSkeletonIid, &skeleton.mRef.mObject)) {
                // The root rotation joint's placement turns the up axis (0xffb9b8); without one the skeleton's own turns
                // the forward axis (0xffb9ac).
                Vector3 axis = {0.0f, 0.0f, 1.0f};
                auto *const root = static_cast<nGZSceneGraph::cICompositionTreeNode *>(skeleton.mRef.mObject);
                nGZSceneGraph::cICompositionTreeNode *node = nGZSceneGraph::FindNodeByName("root_rot", root, 0xf);
                if (!node) {
                    node = root;
                    axis = {0.0f, 1.0f, 0.0f};
                }
                const nGZSceneGraph::cRigidTransform placement = node->GetWorldTransform();
                position = {placement.Translation()[0], placement.Translation()[1], placement.Translation()[2]};
                simgeom::RotateByQuaternion(&axis.x, placement.Rotation());
                direction = axis;
            }
            // maxss: a NaN, -0 or negative height gives +0.
            if (data->GetPersonData(kGroundedField, 1) != 0 && !(position.z > 0.0f)) position.z = 0.0f;
        }
    }
    event->SetVector3(kPositionKey, &position.x);
    event->SetVector3(kDirectionKey, &direction.x);
    // ORIGINAL-BUG: the QueryInterface answer is not checked; an event without cIGZMessage2 faults below.
    fx::CountedRef<cIGZMessage2> message;
    void *rawMessage = nullptr;
    event->QueryInterface(cIGZMessage2::kIid, &rawMessage);
    message.Adopt(static_cast<cIGZMessage2 *>(rawMessage));
    message->SetType(kSoundMessageType);
    As<ifaces::cIGZMessageServer2>(GetCachedMessageServer())->MessageSend(message.Get());
}

// 0x2b7ed0. A NaN delta is not 0 (the time is divided by it); a NaN difference is not wrapped.
int32_t cCustomEventHandler2::KeyOffset(int32_t elapsed, float clipTime, float delta, float clipEnd, bool reverse,
                                        float keyTime) const
{
    float ticks = 0.0f;
    if (delta != 0.0f) {
        float toKey = reverse ? keyTime - clipTime : clipTime - keyTime;
        if (toKey < 0.0f) toKey += clipEnd;
        ticks = toKey / delta;
    }
    return static_cast<int32_t>(-(static_cast<float>(elapsed) * ticks));
}

// ---- the sound key's footstep effects (lane 261126d) ----

// 0x2b7d50.
fx::CountedRef<cIGZUnknown> __cdecl QueryCounted(cIGZUnknown *source, uint32_t iid, int32_t /*unused*/)
{
    fx::CountedRef<cIGZUnknown> answer;
    void *raw = nullptr;
    source->QueryInterface(iid, &raw);
    answer.Adopt(static_cast<cIGZUnknown *>(raw));
    return answer;
}

// 0x2b8210.
FootstepKind __cdecl FootstepKindOf(const cRZString *name)
{
    static constexpr const char *kWalkSounds[] = {
        "foot_step",  // 0xdb421c
        "foot_shuffle", // 0xdb4228
        "foot_stomp", // 0xdb4238
        "foot_slide", // 0xdb4244
        "foot_drag",  // 0xdb4250
        "foot_creak", // 0xdb425c
        "foot_crawl", // 0xdb4268
        "foot_turn",  // 0xdb4274
    };
    for (const char *sound : kWalkSounds)
        if (name->mString == sound) return kWalkFootstep;
    if (name->mString == "foot_run") return kRunFootstep; // 0xdb4280
    return kNoFootstep;
}

namespace {

// cITSPerson::GetAgeCategory's values.
enum AgeCategory : uint32_t {
    kAdult = 0, kChild = 1, kToddler = 2, kTeen = 3, kElder = 4, kLargeDogAdult = 5, kLargeDogElder = 6,
    kSmallDogAdult = 7, kSmallDogElder = 8, kBaby = 13, kYoungAdult = 14,
};
// cITSWeatherInfo::GetPrecipitationKind's values.
enum Precipitation : int32_t { kSnow = 1, kRain = 2 };

// The effect name's part for the age category, or null for none (cats, puppies and kittens).
const char *AgeName(uint32_t category)
{
    switch (category) {
    case kAdult:
    case kYoungAdult: return "Adult"; // 0xdb42a4
    case kChild: return "Child";
    case kToddler: return "Toddler";
    case kTeen: return "Teen";
    case kElder: return "Elder";
    case kLargeDogAdult:
    case kLargeDogElder: return "LargeDog";
    case kSmallDogAdult:
    case kSmallDogElder: return "SmallDog";
    case kBaby: return "Baby";
    default: return nullptr;
    }
}

} // namespace

// 0x2b7fb0.
cRZString __cdecl FootstepEffectName(ifaces::cITSPerson *person, int32_t precipitation, FootstepKind footstep,
                                     bool rightFoot)
{
    std::string name = "EP5_";
    // cITSPerson slot 38 (db name IsHuman): true for a human (its species word 0).
    const bool human = person->IsHuman() != 0;
    if (human) {
        if (footstep == kWalkFootstep) name.append("walk"); // 0xdb1d08
        else if (footstep == kRunFootstep) name.append("run"); // 0xdb1d10
        else return cRZString();
    } else {
        name.append("route"); // 0xdb428c
    }
    if (precipitation == kSnow) name.append("Snow"); // 0xdb4294
    else if (precipitation == kRain) name.append("Rain"); // 0xdb429c
    else return cRZString();
    const char *const age = AgeName(person->GetAgeCategory());
    if (!age) return cRZString();
    name.append(age);
    if (human) name.append(rightFoot ? "Right" : "Left"); // 0xdb42ec, 0xdb42f4
    return cRZString(name.data(), static_cast<uint32_t>(name.size()));
}

// 0x2b9ba0.
bool __cdecl RightFootAhead(ifaces::cTSObject *sim)
{
    SkeletonRef skeleton; // released through its virtual base, whatever the answer
    if (!sim->QueryModelInterface(kSkeletonClass, kSkeletonIid, &skeleton.mRef.mObject)) return false;
    auto *const root = nGZSceneGraph::FindNodeByName(
        "root_rot", static_cast<nGZSceneGraph::cICompositionTreeNode *>(skeleton.mRef.mObject), 0xf);
    if (!root) return false;
    // Both feet are looked for before either is checked.
    nGZSceneGraph::cICompositionTreeNode *const right = nGZSceneGraph::FindNodeByName("r_foot", root, 0xf);
    nGZSceneGraph::cICompositionTreeNode *const left = nGZSceneGraph::FindNodeByName("l_foot", root, 0xf);
    if (!right || !left) return false;
    const nGZSceneGraph::cRigidTransform rootPlacement = root->GetWorldTransform();
    const nGZSceneGraph::cRigidTransform rightPlacement = right->GetWorldTransform();
    const nGZSceneGraph::cRigidTransform leftPlacement = left->GetWorldTransform();
    float apart[3];
    for (int i = 0; i < 3; ++i) apart[i] = rightPlacement.Translation()[i] - leftPlacement.Translation()[i];
    // The root's rotation undone: its conjugate.
    const float *const turn = rootPlacement.Rotation();
    const float undo[4] = {-turn[0], -turn[1], -turn[2], turn[3]};
    simgeom::RotateByQuaternion(apart, undo);
    return apart[2] > 0.0f;
}

namespace {

constexpr uint32_t kPersonSpeciesField = 0xba; // person data: 0 human, 1 large dog, 2 small dog, 3 cat
enum Species : int16_t { kHuman = 0, kLargeDog = 1, kSmallDog = 2, kCat = 3 };
constexpr uint16_t kNoFootstepEffectFlags = 0x5; // attribute 0x22 bits 0 and 2
constexpr uint32_t kMinPrecipitationIntensity = 2;
constexpr int32_t kSnowyGround = 2;              // cIWorldOutsideSupport::GetWeatherStateAt for snow footsteps
constexpr int32_t kEffectKeyValue = 8;           // the effect key (HandleEvents' kEffectKey)
constexpr uint32_t kEventKeyIid = 0x5b42776d;    // cIEventKey

} // namespace

// The effect key SoundKeyFollowUp sends: a function-local static (counted, released at exit), made on first use.
fx::CountedRef<cIEventKey> &FootstepEffectKey()
{
    static fx::CountedRef<cIEventKey> key;
    return key;
}

// 0x2b9d90.
void cCustomEventHandler2::SoundKeyFollowUp(ifaces::cTSObject *sim, cRZString *name, cIChoreoRequest *request, int32_t now)
{
    if (!sim) return;
    const FootstepKind footstep = FootstepKindOf(name);
    if (footstep == kNoFootstep) return;
    const fx::CountedRef<cIGZUnknown> personRef = QueryCounted(reinterpret_cast<cIGZUnknown *>(sim), kPersonIid);
    if (!personRef.Get()) return;
    ifaces::cITSPerson *const person = As<ifaces::cITSPerson>(personRef.Get());
    if (person->GetSimObject()->GetAttribute(kSoundFlagsAttribute) & kNoFootstepEffectFlags) return;

    bool human = false;
    switch (static_cast<int16_t>(person->GetPersonData(kPersonSpeciesField, 1))) {
    case kHuman: human = true; break;
    case kLargeDog:
    case kSmallDog:
        if (person->IsYoungPet()) return;
        break;
    case kCat: return;
    default: break; // other species go on, as pets
    }

    void *const weather = TSGlobals()->GetWeatherInfo(); // slot 33: the weather
    if (!weather) return;
    auto *const info = As<ifaces::cITSWeatherInfo>(weather);
    if (static_cast<int32_t>(info->GetPrecipitationIntensity()) < static_cast<int32_t>(kMinPrecipitationIntensity)) return;
    const int32_t precipitation = static_cast<int32_t>(info->GetPrecipitationKind());
    if (precipitation != kSnow && !(precipitation == kRain && human)) return;

    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    if (!world) return;
    auto *const outside = As<ifaces::cIWorldOutsideSupport>(world->GetOutsideSupport());
    if (!outside) return;
    float position[3];
    // cTSObject slot 42 (db name GetDefinitionKey): the sim's world position into the buffer.
    float *const at = static_cast<float *>(sim->GetDefinitionKey(position));
    if (precipitation == kRain) {
        if (!outside->IsOutsideAt(at)) return;
    } else if (outside->GetWeatherStateAt(at) != kSnowyGround) {
        return;
    }

    const bool rightFoot = human && RightFootAhead(sim);
    const cRZString effectName = FootstepEffectName(person, precipitation, footstep, rightFoot);
    if (effectName.mString.size() != 0) {
        fx::CountedRef<cIEventKey> &key = FootstepEffectKey();
        if (!key.Get()) {
            cIGZCOM *const com = GZCOM();
            key.Reset();
            com->GetClassObject(nGZSceneDBAnim::cEventKey::kTypeId, kEventKeyIid,
                                reinterpret_cast<void **>(key.Address()));
            // ORIGINAL-BUG: a director without the event key class leaves the key null and these calls fault.
            key->SetValue(kEffectKeyValue);
            key->SetProperty("op", "softStart"); // 0xdb420c, 0xdb4210
        }
        key->SetProperty("effectName", effectName.ToChar()); // 0xdb41f4
        const char *bone;
        if (human) bone = person->IsToddler() ? "neck" : rightFoot ? "r_foot" : "l_foot"; // 0xdb4120, 0xdb4130, 0xdb4128
        else bone = "neck0";                                                               // 0xdb4180
        key->SetProperty("boneName", bone); // 0xdb4200
        HandleEffectKey(key.Get(), request, now);
    }
}

// ---- the adapters ----

namespace {
uint8_t *Bytes(void *p) { return static_cast<uint8_t *>(p); }
cCustomEventHandler2 *FromUnknown(void *unknown)
{
    return reinterpret_cast<cCustomEventHandler2 *>(Bytes(unknown) - cEventHandler::kUnknown);
}
cCustomEventHandler2 *FromFace(void *face)
{
    return reinterpret_cast<cCustomEventHandler2 *>(Bytes(face) - cEventHandler::kFace);
}
} // namespace

using A = cCustomEventHandler2Adapters;

// 0x2b7e60.
void __fastcall A::Destruct(cCustomEventHandler2 *self, void *)
{
    [[msvc::forceinline_calls]] self->cCustomEventHandler2::~cCustomEventHandler2();
}
// 0x2b7eb0.
cCustomEventHandler2 *__fastcall A::DeletingDestructor(cCustomEventHandler2 *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cCustomEventHandler2::~cCustomEventHandler2();
    if (flags & 1) ::operator delete(self, cCustomEventHandler2::kSize);
    return self;
}
// 0x2b9d40.
bool __fastcall A::QueryInterface(void *unknown, void *, uint32_t iid, void **out)
{
    [[msvc::forceinline_calls]] return FromUnknown(unknown)->cCustomEventHandler2::QueryInterface(iid, out);
}
// 0x2b97b0.
void __fastcall A::PlayKeySound(cCustomEventHandler2 *self, void *, cIGZUnknown *object, cRZString *name)
{
    [[msvc::forceinline_calls]] self->PlayKeySound(object, name);
}
// 0x2b7ed0.
int32_t __fastcall A::KeyOffset(const cCustomEventHandler2 *self, void *, int32_t elapsed, float clipTime, float delta,
                                float clipEnd, bool reverse, float keyTime)
{
    [[msvc::forceinline_calls]] return self->KeyOffset(elapsed, clipTime, delta, clipEnd, reverse, keyTime);
}
// 0x2b83c0 (this = the cIEventHandler face).
void __fastcall A::HandleEvents(void *face, void *, int32_t now, int32_t elapsed, float clipTime, float delta,
                                float clipEnd, bool reverse, cIEventKeyList *keys, int32_t firstKey,
                                cIChoreoRequest *request)
{
    [[msvc::forceinline_calls]] FromFace(face)->cCustomEventHandler2::HandleEvents(now, elapsed, clipTime, delta,
                                                                                   clipEnd, reverse, keys, firstKey,
                                                                                   request);
}
// 0x2b9d90.
void __fastcall A::SoundKeyFollowUp(cCustomEventHandler2 *self, void *, void *sim, cRZString *name,
                                    cIChoreoRequest *request, int32_t now)
{
    [[msvc::forceinline_calls]] self->SoundKeyFollowUp(static_cast<ifaces::cTSObject *>(sim), name, request, now);
}

} // namespace nTSSG
