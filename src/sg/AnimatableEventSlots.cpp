// nTSSG::cAnimatable's event slots (lane 261127f): cIAnimatable 1 (QueueEvent), 29 (FindActionEvent) and 30
// (DumpChannels), and cIObject 84 (SyncPlacement), which sends the object its "ForceToEdithLocation" event. See
// sg/cIAnimatable.h and sg/cAnimatableFaces.h.
#include "sg/cAnimatableFaces.h"

#include "game/vtable.h"
#include "gz/cRZAutoRefCount.h"
#include "sg/AnimTrackRecords.h"
#include "sg/AnimatablePlaybackCommon.h"
#include "sg/SGUtilities.h"
#include "sg/SgSystemService.h"
#include "sg/cAnimResourceConst.h"
#include "sg/cEventChannel.h"
#include "sg/cIChoreoQueue.h"
#include "sg/cICustomChoreoQueue.h"
#include "sg/cObjectPlacement.h"

#include "ifaces/cTSObject.h"
#include "ifaces/cITSSGSystem.h"
#include "sg/cICustomAnimTimer2.h"

namespace nTSSG {
namespace animatable_faces {
namespace {

using nGZSceneDBAnim::cIEventChannel;
using nGZSceneDBAnim::cIEventKey;

// The "action" events' key and texts (the image's 0xdb0a08, 0xdb0a10, 0xdb0a18), and the key's value type.
constexpr const char *kActionKey = "action";
constexpr const char *kBegin = "begin";
constexpr const char *kEnd = "end";
constexpr uint32_t kTextValue = 2;
constexpr int32_t kNotFound = -1;

constexpr const char *kForceToEdithLocation = "ForceToEdithLocation"; // 0xdb1284

// QueueEvent's 30 words as it takes them: RecordAnimationTrack (0x26cbe0, __cdecl) is handed each word unchanged,
// where its own declaration narrows most of them to bytes (MSVC would rebuild those words from their low bytes).
using RecordWords = void(__cdecl *)(const char *, const char *, void *, ifaces::cTSObject *, int32_t, int32_t,
                                    uint32_t, uint32_t, uint32_t, const char *, int32_t, uint32_t, uint32_t, uint32_t,
                                    uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t,
                                    uint32_t, uint32_t, uint32_t, uint32_t, int32_t, int32_t, int32_t, int32_t);

// The state service's clock: its animation timer's ticks (as MakeRequest's TimeBase).
int32_t StateClockTicks()
{
    void *const timer = static_cast<ifaces::cITSSGSystem *>(GetCachedStateService())->GetAnimTimer();
    return static_cast<nTSSG::cICustomAnimTimer2 *>(timer)->GetTicks();
}

} // namespace

// 0x26cae0 (cIAnimatable 1)
void __fastcall cAnimatableAdapters::QueueEvent(void *face, void *, const char *animation, const char *tag, void *sim,
                                                ifaces::cTSObject *owner, int32_t tick, int32_t priority,
                                                uint32_t found, uint32_t forward, uint32_t side, const char *type,
                                                int32_t flag, uint32_t fadeIn, uint32_t fadeOut,
                                                    uint32_t interruptible,
                                                uint32_t ownTrackType, uint32_t validTargets,
                                                    uint32_t targetsKind8, uint32_t targetsKind7,
                                                uint32_t targetsKind9, uint32_t headerBit0,
                                                    uint32_t chain0, uint32_t chain1,
                                                uint32_t chain2, uint32_t word, uint32_t code,
                                                    uint32_t stateWasSet,
                                                int32_t recordIndex, int32_t x, int32_t y, int32_t z)
{
    cAnimatableMembers *const self = cAnimatableMembers::FromFace(face, cAnimatableMembers::kAnimatableFace);
    // The listener's class is not established (see kEventListener); its slot 3 takes the name (ret 4 not checked:
    // no body known).
    if (void *const listener = self->EventListener(); listener && priority == 0) {
        cRZString name(animation);
        static_cast<nGZSceneDBAnim::cIAnimEventListener *>(listener)->UnidentifiedSlot3(name.AsInterface());
    }
    reinterpret_cast<RecordWords>(&RecordAnimationTrack)(
        animation, tag, sim, owner, tick, priority, found, forward, side, type, flag, fadeIn, fadeOut,
            interruptible, ownTrackType,
        validTargets, targetsKind8, targetsKind7, targetsKind9,
            headerBit0, chain0, chain1, chain2, word, code,
            stateWasSet, recordIndex, x, y, z);
}

// 0x26fdd0 (cIAnimatable 29)
cIEventKey *__fastcall cAnimatableAdapters::FindActionEvent(void *, void *, nGZSceneDBAnim::cIAnimResource *animation,
                                                            float position, float speed, uint8_t atStart)
{
    if (!animation) return nullptr;
    const float length = animation->Word0AsFloat();
    cIEventChannel *const channel = static_cast<cIEventChannel *>(animation->EventChannel());
    if (!channel) return nullptr;

    int32_t start;
    const char *text;
    bool reverse;
    if (speed >= 0.0f) {
        start = int32_t(channel->FirstAtOrAfter(length * position, 0));
        text = atStart ? kBegin : kEnd;
        reverse = false;
    } else {
        start = int32_t(channel->FirstAfter((1.0f - position) * length, 0) - 1u);
        if (start < 0) return nullptr;
        text = atStart ? kEnd : kBegin;
        reverse = true;
    }
    const int32_t index = channel->FindValueText(kTextValue, kActionKey, text, start, reverse);
    if (index == kNotFound) return nullptr;
    return reinterpret_cast<cIEventKey *>(channel->KeyAt(uint32_t(index)));
}

// 0x26faf0 (cIAnimatable 30)
void __fastcall cAnimatableAdapters::DumpChannels(void *face, void *, uint32_t)
{
    cAnimatableMembers *const self = cAnimatableMembers::FromFace(face, cAnimatableMembers::kAnimatableFace);
    StateClockTicks(); // read and dropped (the dump's timestamp, compiled out)
    cRZAutoRefCount<cICustomChoreoQueue> queue;
    self->Object()->FindExtension(cICustomChoreoQueue::kIid, queue.AsPPVoid(), nullptr);
    nGZSceneGraph::DumpAnimationChannels(static_cast<nGZSceneDBAnim::cIChoreoQueue *>(queue.Get()));
}

// 0x270570 (cIObject 84)
void __fastcall cAnimatableAdapters::SyncPlacement(void *face, void *, uint8_t apply)
{
    cAnimatableMembers *const self = cAnimatableMembers::FromFace(face, cAnimatableMembers::kObjectFace);
    self->Object()->GetOwner()->GetName(); // asked for and dropped (a debug name)
    cObjectPlacementBodies::SyncPlacement(self->CObjectFace(), nullptr, apply);
    self->Primary()->SendEvent(kForceToEdithLocation);
}

} // namespace animatable_faces
} // namespace nTSSG
