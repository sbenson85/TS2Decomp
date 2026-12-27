// nTSSG::cTSSGSystem: playing the cinematic (slot 28, lane JD). See src/sg/cTSSGSystem.h.
#include "sg/cTSSGSystem.h"
#include "rz/ServiceGetters.h"
#include "sg/cTSSGSystemRefs.h"

#include "game/game.h"
#include "game/original.h"
#include "game/vtable.h"
#include "audio/cTSAudioEvent.h"
#include "gz/cGZSndSys.h"
#include "ts/cTSConfigurationManager.h"
#include "ui/cTSMainToolbar.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cITSPerson.h"
#include "sg/cIViewerRefNode.h"
#include "sg/cAnimResourceConst.h"
#include "sg/cCinematicScene.h"
#include "sg/cITSCameraControllerManager.h"
#include "sg/cTSCameraGenericController.h"
#include "sg/cObject.h"
#include "sg/cSceneManager.h"
#include "sg/cWallManager.h"
#include "world/cWorldDB.h"
#include "sg/cIAnimRequest.h"
#include "sg/cActiveAnimLookAt.h"
#include "sg/cIChoreoRequestLookAt.h"
#include "sg/cIChoreoQueue.h"
#include "sg/cEventKeyList.h"
#include "sg/cIChoreoRequest.h"
#include "sg/cICustomAnimTimer2.h"
#include "gz/cFileParser.h"
#include "gz/cIGZCOM.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZIniFile.h"
#include "rz/cRZStopwatch.h"
#include "rz/cRZString.h"
#include "sg/AnimTrackRecords.h"
#include "sg/SGLocalString.h"
#include "sg/SGUtilities.h"
#include "world/WorldService.h"

#include <array>
#include <bit>
#include <cstdint>
#include <utility>

namespace {

using nGZSceneDBAnim::cICinematicScene;
using nGZSceneDBAnim::cIAnimResource;
using nTSSG::cTSSGCinematicActor;
using nTSSG::cTSSGSystem;
using nTSSG::SGLocalString;
using nTSSG::SGVirtualRef;


using nTSSG::VirtualBase;

// A reference released through its virtual base (table at +kVbptr, entry 1, slot 2) when it goes.
template <uint32_t kVbptr> struct BaseRef {
    void *object = nullptr;
    BaseRef() = default;
    BaseRef(const BaseRef &) = delete;
    BaseRef &operator=(const BaseRef &) = delete;
    ~BaseRef()
    {
        if (object) static_cast<cIGZUnknown *>(VirtualBase(object, kVbptr, 1))->Release();
    }
};

// An interface reference released (slot 2) when it goes.
struct Held {
    void *object = nullptr;
    Held() = default;
    Held(const Held &) = delete;
    Held &operator=(const Held &) = delete;
    ~Held()
    {
        if (object) static_cast<cIGZUnknown *>(object)->Release();
    }
};

// Game text: mViewService's animated entry, the delimiter of an actor's animation list, the empty text, the camera track's
// name, the tag both kinds of track are recorded with, the hiding property and the three cleanup names.
constexpr char kAnimatedEntry[] = "Animated";
constexpr char kListDelimiter[] = ",";
constexpr char kEmptyText[] = "";
constexpr char kCameraTrack[] = "cinecam";
constexpr char kTrackTag[] = "cin";
constexpr char kHidingProperty[] = "ObjectHiding";
constexpr const char *kCleanUpNames[] = {"Cinematic1", "Cinematic2", "Cinematic3"};
constexpr uint32_t kCleanUpKind = 4;
constexpr uint32_t kLayerSkipFlag = 0xf;
// Interfaces and framework classes.
constexpr uint32_t kAnimatedIid = 0xad374e09;
constexpr uint32_t kChannelsIid = 0x5a69d3d5;
constexpr uint32_t kEventsClass = 0x4d5d50f0;
constexpr uint32_t kEventsIid = 0x2d5d50eb;
constexpr uint32_t kControllerClass = 0x09d0ce69;
constexpr uint32_t kControllerIid = 0x09d0ce60;
// The start message to the sound probe.
constexpr uint32_t kMessageClass = 0xcbc79579;
constexpr uint32_t kMessageIid = 0x0bc7957d;
constexpr uint32_t kMessageId = 0x8dcc55e7;
constexpr uint32_t kMessageKey = 0xadcc5609;
// The actor's channel owner: the kind left alone, the kind it is set to; the channels set and the one non-zero value.
constexpr uint32_t kKeptKind = 0x26b1;
constexpr uint32_t kSetKind = 0x26b2;
constexpr uint32_t kChannels[] = {0x29, 0x2a, 0x2b, 0x2c};
constexpr uint32_t kChannelValue = 0x26ac;
// The blend and attach parameters (float bits: 1, 233.33, 0.001).
constexpr uint32_t kOne = 0x3f800000;
constexpr uint32_t kBlendRate = 0x43695555;
constexpr uint32_t kBlendEpsilon = 0x3a83126f;
constexpr uint32_t kCinematicPanelMode = 10;
constexpr uint32_t kHidingMode = 3;
constexpr uint32_t kNormalMode = 1;
// The error codes written to *error.
enum : int32_t { kActorGone = 0x89, kNoCamera = 0x99 };
void *SoundProbe() { return GetCachedSoundProbe(); }
// 0xae4ef0: the blend of `animation` into *out.
float FloatBits(uint32_t bits) { return std::bit_cast<float>(bits); }
void MakeBlend(void **out, void *animation)
{
    nGZSceneGraph::MakeAnimationBlend(out, animation, FloatBits(kOne), 1, 0.0f, FloatBits(kOne), 1,
                                      FloatBits(kBlendRate), FloatBits(kBlendRate), FloatBits(kBlendEpsilon),
                                      FloatBits(kOne), FloatBits(kBlendEpsilon));
}
// 0xae1f50: `animation` attached to `target` (in `scene` at `placement`, from `start`) into *out.
void Attach(void **out, void *target, void *scene, const void *placement, void *animation, uint32_t now, uint32_t start,
            void *blend, uint8_t tag, void *events)
{
    nGZSceneGraph::AttachAnimation(out, target, scene, placement, animation, int32_t(now), int32_t(start), 0.0f,
                                   FloatBits(kOne), 5, 2, 0.0f, blend, tag, 1, FloatBits(kOne), 0.0f, nullptr, nullptr,
                                   events, 0, 1);
}
// The flag bits of an actor entry name the cleanups its object gets.
void CleanUp(nGZSceneGraph::cICompositionTreeNode &node, uint32_t flags)
{
    for (uint32_t i = 0; i < 3; ++i)
        if (flags & (1u << i))
            nGZSceneGraph::SetLayersByFlag(&node, kCleanUpKind, kCleanUpNames[i], nullptr, kLayerSkipFlag);
}

// Floats within 32 units in the last place (the original's integer compare of their ordered bits).
int32_t Ordered(uint32_t bits)
{
    const uint32_t sign = bits >> 31;
    return int32_t((((0u - sign) >> 1) ^ bits) + sign);
}
bool Close(uint32_t a, uint32_t b)
{
    const int32_t d = int32_t(uint32_t(Ordered(a)) - uint32_t(Ordered(b)));
    return (d >> 5) == (d >> 31);
}
// A placement (position, then rotation, or the same rotation negated) that already matches the target.
bool SamePlacement(const float (&actual)[7], const float (&expected)[7])
{
    const auto current = std::bit_cast<std::array<uint32_t, 7>>(actual);
    const auto target = std::bit_cast<std::array<uint32_t, 7>>(expected);
    for (int i = 0; i < 3; ++i)
        if (!Close(current[i], target[i])) return false;
    bool same = true;
    for (int i = 3; i < 7 && same; ++i) same = Close(current[i], target[i]);
    if (same) return true;
    for (int i = 3; i < 7; ++i)
        if (!Close(current[i], target[i] ^ 0x80000000u)) return false;
    return true;
}

// The cue moves on by the animation's length (st0), rounded through a float and truncated.
int32_t Advance(int32_t cue, double length) { return int32_t(float(length + double(float(cue)))); }

int32_t Level(int16_t level) { return level > 0 ? level - 1 : level; }

// The events object of the framework (a reference at +0 of its virtual-base table) and its face (entry 2).
void *EventsFace(void *events) { return events ? VirtualBase(events, 0, 2) : nullptr; }

} // namespace

namespace nTSSG {

// One actor with an animated face: its channels set (unless already of the kept kind), its placement matched to the
// camera holder's when the cinematic asks, then each animation of its list attached and recorded one after another.
void cTSSGSystem::PlayActor(void *object, void *animated, uint32_t index, uint32_t now)
{
    if (auto *owner = As<nGZSceneDBAnim::cIActiveAnimLookAt>(nGZSceneGraph::ChannelOwnerOf(animated))) {
        auto *channel = owner->Target();
        if (channel && channel->LookState() != kKeptKind) {
            owner->SetState(channel, kSetKind, now, 0, 0);
            Held channels;
            if (As<nTSSG::cIObject>(object)->GetOwner()->QueryInterface(kChannelsIid, &channels.object)) {
                for (uint32_t field : kChannels)
                    As<ifaces::cITSPerson>(channels.object)->SetPersonData(field, field == 0x2b ? kChannelValue : 0u, 1u);
            }
        }
    }
    if (!*As<cICinematicScene>(mCinematic)->GetAutoAnimList(index)) return;
    if (As<cICinematicScene>(mCinematic)->IsAutoOrigin(index)) {
        auto *holder = As<nTSSG::cIObject>(mCinematicSelection)->GetOwner();
        holder->GetName();
        float pose[3];
        holder->GetDefinitionKey(pose);
        As<nTSSG::cIObject>(object)->GetOwner()->SetPosition(pose, 0, 1);
        int32_t level = holder->GetFacingNotch();
        As<nTSSG::cIObject>(object)->GetOwner()->SetFacing(&level, 1);
        const auto target = As<nTSSG::cIObject>(mCinematicSelection)->GetWorldTransform();
        auto current = As<nTSSG::cIObject>(object)->GetWorldTransform();
        if (!SamePlacement(current.mValues, target.mValues)) {
            As<nTSSG::cIObject>(object)->SetTransform(&target);
            As<nTSSG::cIObject>(object)->GetWorldTransform();
        }
        As<nGZSceneDBAnim::cIChoreoQueue>(animated)->RefreshNodes();
    }

    int32_t offset = 0;
    SGLocalString list(As<cICinematicScene>(mCinematic)->GetAutoAnimList(index));
    const char *delimiter = kListDelimiter;
    while (!list.value.mString.empty()) {
        SGLocalString token;
        if (list.value.Find(delimiter, 0, true) != -1) {
            cRZString piece;
            reinterpret_cast<cRZIniStringHelpers *>(&list.value)->SplitOff(&piece, delimiter);
            token.value.mString.assign(piece.mString.data(), piece.mString.size());
        } else {
            token.value.mString.assign(list.value.mString.data(), list.value.mString.size());
            list.value.mString.assign(kEmptyText);
        }
        reinterpret_cast<cRZIniStringHelpers *>(&token.value)->TrimBoth();
        if (token.value.mString.empty()) continue;
        BaseRef<4> animation;
        if (!FindAnimation(token.Text(), &animation.object, 0u)) continue;
        BaseRef<4> blend;
        MakeBlend(&blend.object, animation.object);
        BaseRef<0> events;
        GZCOM()->GetClassObject(kEventsClass, kEventsIid, &events.object);
        BaseRef<4> attached;
        const uint32_t from = uint32_t(offset) + now;
        Attach(&attached.object, animated, nullptr, nullptr, animation.object, now, from, blend.object,
               mCinematicMirrored, EventsFace(events.object));
        As<nGZSceneDBAnim::cIChoreoQueue>(animated)->Update(now, 0, true, false, 0);
        void *nameObject = As<cIAnimResource>(animation.object)->EventChannelConst();
        const uint32_t nameId = nameObject ? As<nGZSceneDBAnim::cIEventKeyList>(As<cIAnimResource>(animation.object)->EventChannelConst())->Count() : 0;
        SGLocalString name;
        if (nGZSceneGraph::GetNodeTag(As<cIObject>(object))) name.value.mString.assign(nGZSceneGraph::GetNodeTag(As<cIObject>(object)));
        const int32_t kind = int16_t(As<nTSSG::cIObject>(object)->GetOwner()->GetObjectId());
        const uint8_t b2 = As<cIAnimResource>(animation.object)->AnyTargetChainMatches(2u);
        const uint8_t b1 = As<cIAnimResource>(animation.object)->AnyTargetChainMatches(1u);
        const uint8_t b0 = As<cIAnimResource>(animation.object)->AnyTargetChainMatches(0u);
        const uint8_t b53 = As<cIAnimResource>(animation.object)->HeaderFlagBit0();
        const uint32_t d9 = As<cIAnimResource>(animation.object)->CountTargetsOfKind(9u);
        const uint32_t d7 = As<cIAnimResource>(animation.object)->CountTargetsOfKind(7u);
        const uint32_t d8 = As<cIAnimResource>(animation.object)->CountTargetsOfKind(8u);
        const uint32_t d52 = As<cIAnimResource>(animation.object)->CountValidTargets();
        auto *model = As<nTSSG::cIObject>(object)->GetOwner();
        const char *label = As<cIAnimResource>(animation.object)->GetName();
        nTSSG::RecordAnimationTrack(label, name.Text(), 0, model, from, 0,
                                    attached.object != nullptr, 1, mCinematicMirrored, kTrackTag,
                                    2, 0, 0, 0, 1, d52, d8, d7, d9, b53, b0, b1, b2, nameId, 0, 0, -1, 0, 0, uint32_t(kind));
        offset = Advance(offset, As<cIAnimResource>(animation.object)->Word0AsFloat());
    }
}

uint8_t cTSSGSystem::PlayCinematic(int32_t start, int32_t *error)
{
    *error = -1;
    for (cTSSGCinematicActor *it = mCinematicActors.data(), *end = it + mCinematicActors.size(); it != end; ++it) {
        if (it->mObject.mObject && !As<cIObject>(it->mObject.mObject)->GetOwner()) {
            EndCinematic(1);
            *error = kActorGone;
            return 0;
        }
    }

    // The camera: the scene manager's animated face, when the cinematic is held and mViewService's animated entry answers.
    BaseRef<4> camera;
    const uint32_t now = As<cICustomAnimTimer2>(mAnimTimer.mObject)->GetTicks();
    const auto placement = As<cIObject>(mCinematicSelection)->GetWorldTransform();
    if (mCinematicHeld && mViewService.mObject) {
        const int32_t index = As<cITSCameraControllerManager>(mViewService.mObject)->FindController(kAnimatedEntry);
        if (index != -1) {
            auto *entry = As<cITSCameraControllerManager>(mViewService.mObject)->GetController(index);
            void *animated = nullptr;
            if (entry->QueryInterface(kAnimatedIid, &animated) &&
                As<cISceneManager>(mSceneManager.mObject)->GetViewer()) {
                if (void *face = nGZSceneGraph::AnimatedFaceOf(As<cISceneManager>(mSceneManager.mObject)->GetViewer())) {
                    As<cIGZUnknown>(VirtualBase(face, 4, 1))->AddRef();
                    camera.object = face;
                }
            }
            if (animated) As<cIGZUnknown>(VirtualBase(animated, 0, 1))->Release();
        }
    }
    mCinematicHeld = 0;
    if (!camera.object) {
        EndCinematic(1);
        if (*error == -1) *error = kNoCamera;
        return 0;
    }

    // The actors (an index per entry, empty ones too) and the extras.
    uint32_t index = 0;
    for (cTSSGCinematicActor *it = mCinematicActors.data(), *end = it + mCinematicActors.size(); it != end;
         ++it, ++index) {
        void *object = it->mObject.mObject;
        if (!object) continue;
        if (*As<cICinematicScene>(mCinematic)->GetAutoModel(index)) As<nTSSG::cIObject>(object)->LoadModel(As<cICinematicScene>(mCinematic)->GetAutoModel(index), 1u);
        if (void *animated = nGZSceneGraph::AnimatedFaceOf(As<cIObject>(object))) PlayActor(object, animated, index, now);
        CleanUp(*As<cIObject>(object), it->mValue);
    }
    for (cTSSGCinematicActor *it = mCinematicExtras.data(), *end = it + mCinematicExtras.size(); it != end; ++it) {
        void *object = it->mObject.mObject;
        As<nTSSG::cIObject>(object)->ResetState(true);
        CleanUp(*As<cIObject>(object), it->mValue);
    }

    mCinematicRestore = As<cICustomAnimTimer2>(mAnimTimer.mObject)->GetMaxDelta();
    As<cICustomAnimTimer2>(mAnimTimer.mObject)->SetMaxDelta(1);
    auto *watch = &ts2_rva_10cc848;
    nGZCommandParser::ResetStopwatch(watch);
    watch->Start();
    if (void *probe = SoundProbe()) {
        Held message;
        GZCOM()->GetClassObject(kMessageClass, kMessageIid, &message.object);
        if (message.object) {
            As<cITSAudioEvent>(message.object)->SetEventId(kMessageId);
            As<cITSAudioEvent>(message.object)->SetUint32(kMessageKey, 1u);
            As<cIGZSndSys>(probe)->QueueEvent(As<cITSAudioEvent>(message.object));
        }
    }
    mPrerenderFramesLeft = 0;

    // The view settings saved and set for the cinematic (render option 8 keeps them), the hiding property, the walls.
    if (auto *settings = As<cITSMainToolbar>(GetCachedSingletonB())) {
        mCinematicSaved[0] = settings->Level();
        uint32_t level = uint32_t(Level(As<cIObject>(mCinematicSelection)->GetOwner()->GetCategory()));
        if (mObjectHiding) level = worldsvc::GetWorldDB()->GetMaxLevel();
        if (!mRenderOptions[8]) settings->SetLevel(level);
        mCinematicSaved[1] = settings->View();
        if (!mRenderOptions[8]) settings->SetView(mObjectHiding ? kHidingMode : kNormalMode);
        if (mObjectHiding) {
            if (auto *properties = As<cITSConfigurationManager>(TSGlobals()->GetConfigurationManager())) {
                properties->GetOptionValue(kHidingProperty, &mObjectHidingValue);
                properties->SetOptionValue(kHidingProperty, 1u);
            }
        }
        mCinematicSaved[2] = settings->PanelMode();
        if (!mRenderOptions[8]) {
            settings->SetPanelMode(kCinematicPanelMode, 1u);
            if (mWallManager.mObject) {
                As<cIWallManager>(mWallManager.mObject)->ClearCutawayPoints();
                for (cTSSGCinematicActor *it = mCinematicActors.data(), *end = it + mCinematicActors.size(); it != end;
                     ++it) {
                    void *object = it->mObject.mObject;
                    if (!object) continue;
                    const auto where = As<cIObject>(object)->GetWorldTransform();
                    const int32_t floor = Level(As<nTSSG::cIObject>(object)->GetOwner()->GetCategory());
                    const nTSWorld::WorldPoint spot{where.mValues[0], where.mValues[1], floor};
                    As<cIWallManager>(mWallManager.mObject)->AddCutawayPoint(&spot);
                }
                As<cIWallManager>(mWallManager.mObject)->SetUseCutawayPoints(true);
            }
        }
    }

    // The camera tracks: each part in turn from `start` (the original does not bound the parts by the vector); the
    // last one's track gets the new controller.
    const uint32_t parts = As<cICinematicScene>(mCinematic)->GetUnidentified2c();
    const SGVirtualRef *part = mCinematicRefs.data();
    int32_t cue = start;
    for (uint32_t k = 1; k <= parts; ++k, ++part) {
        BaseRef<4> blend;
        MakeBlend(&blend.object, part->mObject);
        BaseRef<0> events;
        GZCOM()->GetClassObject(kEventsClass, kEventsIid, &events.object);
        BaseRef<4> attached;
        void *eventsFace = EventsFace(events.object);
        const uint32_t from = uint32_t(cue) + now;
        Attach(&attached.object, camera.object, As<cISceneManager>(mSceneManager.mObject)->GetScene(), &placement, part->mObject, now,
               from, blend.object, mCinematicMirrored, eventsFace);
        void *nameObject = As<cIAnimResource>(part->mObject)->EventChannelConst();
        const uint32_t nameId = nameObject ? As<nGZSceneDBAnim::cIEventKeyList>(As<cIAnimResource>(part->mObject)->EventChannelConst())->Count() : 0;
        const uint8_t b53 = As<cIAnimResource>(part->mObject)->HeaderFlagBit0();
        const uint32_t d52 = As<cIAnimResource>(part->mObject)->CountValidTargets();
        const char *label = As<cIAnimResource>(part->mObject)->GetName();
        RecordAnimationTrack(label, kCameraTrack, 0, nullptr, from, 0,
                             attached.object != nullptr, 1, mCinematicMirrored, kTrackTag,
                             2, 0, 0, 0, 1, d52, 0, 0, 0, b53, 0, 0, 0, nameId, 0, 0, -1, 0, 0, 0);
        cue = Advance(cue, As<cIAnimResource>(part->mObject)->Word0AsFloat());
        if (k == parts) {
            cIGZCOM *framework = GZCOM();
            if (void *old = mCinematicController.mObject) {
                mCinematicController.mObject = nullptr;
                As<cIGZUnknown>(VirtualBase(old, 4, 1))->Release();
            }
            framework->GetClassObject(kControllerClass, kControllerIid, &mCinematicController.mObject);
            auto *controller = As<cIAnimRequest>(mCinematicController.mObject);
            controller->SetAnimName(As<cIAnimResource>(part->mObject)->GetName());
            As<cIAnimRequest>(mCinematicController.mObject)->SetTag(kTrackTag);
            As<cIAnimRequest>(mCinematicController.mObject)->SetChoreoRequest(
                attached.object ? As<nGZSceneDBAnim::cIChoreoRequest>(VirtualBase(attached.object, 4, 2)) : nullptr);
            As<cIAnimRequest>(mCinematicController.mObject)->SetStackObjectId(0);
            As<cIAnimRequest>(mCinematicController.mObject)->SetBehaviorGuid(0);
            As<cIAnimRequest>(mCinematicController.mObject)->SetEventTree(0);
            As<cIAnimRequest>(mCinematicController.mObject)->SetInterruptible(false);
        }
    }
    As<nGZSceneDBAnim::cIChoreoQueue>(camera.object)->Update(now, 0, true, false, 0);
    return 1;
}

} // namespace nTSSG
