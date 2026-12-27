#pragma once
// nTSSG::cIAnimRequest (iid 0x9d0ce60) and the event callback it can carry (lane 261124q, row SDB-2). Implemented by
// nTSSG::cAnimRequest (sg/cAnimRequest.h), the COM director's class 0x9d0ce69: the description of one animation to play
// (its name, flags, times, blend values, transform and the choreography request it belongs to) that a caller fills in and
// hands on, and that a stream reads and writes. The slot names come from what the callers (the cAnimatable playback,
// carry, reach and look-at code, the event handlers and LocomotableFollow) put in and read back. Four stay named for
// their kind and offset because no caller shows what they mean: slot 12 / 41 (+0x64, a bool some play paths set from
// an opcode flag and the play path stops a track by), 14 / 43 (+0x6c, a float only the stream reads and writes), and
// 16 / 45 and 17 / 46 (+0x74 / +0x75, bools set from the play opcode's negated flag bits 7 and 6; bit 6's also asks
// for the action event's time and a blend over).
#include "compgeom/CompGeom.h" // Vec3
#include "gz/cIGZUnknown.h"
#include "misc/Quaternion.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"

#include <cstdint>

namespace nGZSceneDBAnim {
class cIAnimResource;
class cIChoreoRequest;
}

namespace nTSSG {

// cIAnimEventCB (iid 0x6c9eaf21; class nTSSG::cAnimEventCB 0x6c9eaf29, vtable 0xdb3edc, 0x10 bytes): an animation event's
// callback, kept by a request (slot 11) and streamed with it. A plain cIGZUnknown (no virtual base). Implemented by
// nTSSG::cAnimEventCB (sg/cAnimEventCB.h).
class cIAnimEventCB : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x6c9eaf21;
    static constexpr uint32_t kClassId = 0x6c9eaf29;

    virtual void SetEventId(int16_t id) = 0;                      // 3 (folded 0x2b7070): word +4
    virtual void SetFlags(uint32_t flags) = 0;                    // 4 (folded 0x14a260): +8
    virtual bool Fire() = 0;                                      // 5, 0x2b6fc0: with flag bit 0, marks object placement dirty
    virtual bool Write(ifaces::cIGZOStream *stream) = 0;          // 6, 0x2b7030: u32 class id, u32 1, s32 id, u32 flags
    virtual bool Read(ifaces::cIGZIStream *stream) = 0;           // 7, 0x2b6f70: u32, u32, s32 id, u32 flags
};

// A request's placement: a position and a rotation, 28 bytes, copied whole.
struct AnimRequestTransform {
    nGZCompGeom::Vec3 position;
    math::Quaternion rotation;
};
static_assert(sizeof(AnimRequestTransform) == 28, "AnimRequestTransform: 7 words");

// cIAnimRequest: on the virtual cIGZUnknown (its vbptr after its vtable), 59 slots.
class cIAnimRequest : public virtual cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x9d0ce60;

    virtual bool Read(ifaces::cIGZIStream *stream) = 0;                     // 0
    virtual bool Write(ifaces::cIGZOStream *stream) = 0;                    // 1
    virtual void SetFlags(uint32_t flags) = 0;                              // 2
    virtual void SetAnimName(const char *name) = 0;                         // 3
    virtual void SetTag(const char *tag) = 0;                               // 4 ("???" until set)
    virtual void SetRequestKind(int32_t kind) = 0;                          // 5: 7 a look-at, 8 a reach, ...
    virtual void SetAnimType(int32_t type) = 0;                             // 6: the anim spec's type (ParseAnimSpec)
    virtual void SetChoreoRequest(nGZSceneDBAnim::cIChoreoRequest *request) = 0; // 7: also takes its animation
    virtual void SetStackObjectId(int16_t id) = 0;                          // 8: the tree frame's stack object
    virtual void SetBehaviorGuid(int32_t guid) = 0;                         // 9: the running tree's owner
    virtual void SetEventTree(int16_t tree) = 0;                            // 10: the tree events run (0 none)
    virtual void SetEventCallback(cIAnimEventCB *callback) = 0;             // 11
    virtual void SetInterruptible(bool value) = 0;                                 // 12: stopped when the sim object asks
    virtual void SetSpeedFactor(float factor) = 0;                          // 13: the speed it was last given
    virtual void SetUnidentified6C(float value) = 0;                               // 14 (opaque)
    virtual void SetSyncTime(float time) = 0;                               // 15: -1 until synced or placed
    virtual void SetBlendIn(bool value) = 0;                                 // 16: blended into
    virtual void SetBlendOut(bool value) = 0;                                 // 17: blended out of (MakeBlend)
    virtual void SetSyncTick(int32_t tick) = 0;                             // 18: 0x7fffff00 while unset
    virtual void SetTargetId(int32_t id) = 0;                               // 19: target object (0 none, -1 camera)
    virtual void SetTransform(const AnimRequestTransform *transform) = 0;   // 20
    virtual void SetTargetSlot(int32_t slot) = 0;                           // 21: target slot / look-at point word
    virtual void SetSameFamilyOnly(bool only) = 0;                          // 22: a look-at target of the owner's family
    virtual void SetStatus(int32_t status) = 0;                             // 23: carry state; negative failed
    virtual void SetObjectId(int32_t id) = 0;                               // 24: the object carried or reached for
    virtual void SetAnimSpec(const char *spec) = 0;                         // 25: the spec a restore parses
    virtual void SetAnchor(int32_t objectId, uint32_t tagCrc) = 0;          // 26: -1 the object itself
    virtual void SetContainerId(int32_t id) = 0;                            // 27
    virtual uint32_t GetFlags() = 0;                                        // 28
    virtual const char *GetAnimName() = 0;                                  // 29
    virtual const char *GetTag() = 0;                                       // 30
    virtual int32_t GetRequestKind() = 0;                                   // 31
    virtual int32_t GetAnimType() = 0;                                      // 32
    virtual nGZSceneDBAnim::cIChoreoRequest *GetChoreoRequest() = 0;        // 33
    virtual nGZSceneDBAnim::cIAnimResource *GetAnimation() = 0;             // 34
    virtual uint32_t *GetAnimationKey(uint32_t *out) = 0;                   // 35: the animation's instance and resource
    virtual int16_t GetStackObjectId() = 0;                                 // 36
    virtual int32_t GetBehaviorGuid() = 0;                                  // 37
    virtual int16_t GetEventTree() = 0;                                     // 38
    virtual cIAnimEventCB *GetEventCallback() = 0;                          // 39
    virtual bool IsFlagKind() = 0;                                          // 40: top 3 flag bits 010 or 101
    virtual bool GetInterruptible() = 0;                                           // 41
    virtual float GetSpeedFactor() = 0;                                     // 42
    virtual float GetUnidentified6C() = 0;                                         // 43
    virtual float GetSyncTime() = 0;                                        // 44
    virtual bool GetBlendIn() = 0;                                           // 45
    virtual bool GetBlendOut() = 0;                                           // 46
    virtual int32_t GetSyncTick() = 0;                                      // 47
    virtual int32_t GetTargetId() = 0;                                      // 48
    virtual const AnimRequestTransform *GetTransform() = 0;                 // 49
    virtual int32_t GetTargetSlot() = 0;                                    // 50
    virtual bool GetSameFamilyOnly() = 0;                                   // 51
    virtual int32_t GetStatus() = 0;                                        // 52
    virtual int32_t GetObjectId() = 0;                                      // 53
    virtual const char *GetAnimSpec() = 0;                                  // 54
    virtual int32_t GetAnchor(uint32_t *tagCrc) = 0;                        // 55: the object id; the tag through tagCrc
    virtual int32_t GetContainerId() = 0;                                   // 56
    // 57 / 58: the tree stack frame that made the request (node index, tree id, word 0x1a; AnimatablePlaybackCommon.h).
    virtual void SetTreeFrame(int32_t nodeIndex, int32_t treeId, int32_t onObjectId) = 0;
    virtual void GetTreeFrame(int32_t *nodeIndex, int32_t *treeId, int32_t *onObjectId) = 0;
};

} // namespace nTSSG
