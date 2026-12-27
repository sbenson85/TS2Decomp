#pragma once
// nTSSG::cLocomotable (lane 261127y): a cAnimatable that walks (class 0xfd4f2ec7 of the TSSG COM director). It adds two
// walk records (the live one and the one SaveWalk keeps), the kind StopWalk last set, and a fourth interface,
// cILocomotable (sg/cILocomotable.h). cPerson derives from it.
//
//   class cLocomotable : public cAnimatable,                                 +0 (cAnimatable's faces, data to +0x1a3)
//                        public virtual cILocomotable,
//                        cLocomotable's data                                 +0x1a4..+0x34f
//   then the virtual bases, each after a vtordisp: the aggregate +0x354, cIObject +0x35c (its vbptr +0x360),
//   cIAnimatable +0x368 (its vbptr +0x36c), cILocomotable +0x374 (its vbptr +0x378); 0x37c.
//
// Our compiler gives the game's layout from this declaration (static_asserts in the .cpp; tests/sg_locomotable_class.cpp
// checks the faces, the vbtables and every slot against the image's). The constructor 0x27d550, the destructor
// 0x27d9a0, the walk record's destructor 0x27dab0, the deleting destructor 0x27dbc0 and the creator 0x284990 are ours,
// so every cLocomotable the game makes is ours with our vtables. cPerson (still the game's) constructs and destroys its
// cLocomotable part through the same hooks (most-derived flag 0, its own vbtables planted first) and keeps its own
// vtables, whose entries reach the game's bodies (hooked to the adapters below where a body is cLocomotable's own).
//
// Depth: the class, its data, its construction and the small bodies are members; the bodies earlier lanes verified
// stay static functions taking `this` as the game hands it (the object, the cIObject face +0x35c or the cILocomotable
// face +0x374; sg/LocomotableFollow.h, LocomotableMotion.h, LocomotableSegments.h, LocomotableBeginFollow.h,
// LocomotableWalkStyle.h, LocomotableWalkStyleChange.h) and the members hand them that pointer. No body of the class is
// the game's any more (lane 261128a wrote the last four: the stream pair, ObjectRemoved and UpdateLayerTags).
#include "sg/LocomotableFollow.h"
#include "sg/cAnimatable.h"
#include "sg/cILocomotable.h"

#include <cstddef>
#include <cstdint>

namespace nTSSG {

#pragma warning(push)
#pragma warning(disable : 4250)
class cLocomotable : public cAnimatable, public virtual cILocomotable {
public:
    static constexpr uint32_t kClassId = 0xfd4f2ec7; // the director's class id; QueryInterface answers it with +0
    static constexpr size_t kSize = 0x37c;
    static constexpr uint32_t kVersion = 4;
    static constexpr uint32_t kAggregateFace = 0x354;   // the aggregate (the vbtable's second entry)
    static constexpr uint32_t kObjectFace = 0x35c;      // cIObject (the third)
    static constexpr uint32_t kAnimatableFace = 0x368;  // cIAnimatable (the fourth)
    static constexpr uint32_t kLocomotableFace = 0x374; // cILocomotable (the fifth)
    static constexpr uint32_t kNoTick = 0x80000100u;    // the walk ticks' "unset"
    static constexpr uint16_t kWalkStylePrimitive = 0x72; // RunPrimitive's opcode for ChangeWalkStyle

    // A walk record (LocoWalkState, 0xd4 bytes): its smart-pointer words start empty; Reset gives it the rest.
    struct WalkRecord : LocoWalkState {
        WalkRecord(); // +4..+0x20 cleared (the game's inlined smart-pointer constructors)
        // 0x27dab0: the step list released plainly (its slot 2), then the request and the path references from
        // +0x1c down to +4 through their virtual base; nothing nulled.
        __declspec(noinline) ~WalkRecord();
        // The constructor's reset (inlined twice in 0x27d550): kind 0, the references dropped (+4, +0xc, +0x10, +8,
        // +0x14, +0x18, +0x1c, each nulled before its release), a new step list from the director (class 0xbb426c5d,
        // iid 0xfb426c63) in place of the old one, then the values.
        void Reset();
        // The step list cleared and released (the destructor and Detach); nulled before its release.
        void DropStepEvents();
    };

    // 0x27d550 (ret 4: the most-derived flag): cAnimatable's part, the two records reset, mSavedKind 0. Not inlined:
    // the factory and the deleting destructor reach the hooked body, as the game's do.
    __declspec(noinline) cLocomotable();
    // 0x27d9a0: the step lists of the live walk then the saved one dropped, then the records (saved, live) and
    // cAnimatable's part.
    __declspec(noinline) ~cLocomotable() override;

    // 0x284990 (cdecl, the director's factory): a new object, uncounted, as its cIObject face.
    static cIObject *__cdecl Create();

    // ---- primary table (+0) ----
    uint8_t ReadFromStream(ifaces::cIGZIStream *stream) override; // 3 0x286530
    uint8_t WriteToStream(ifaces::cIGZOStream *stream) override;  // 4 0x287820

    // ---- primary table, slots 44-69 (the order of cLocomotableOwnVirtuals; what each does: sg/cILocomotable.h) ----
    virtual int32_t FollowOneStep(LocoWalkState *walk, uint32_t stepArg, uint32_t flag);             // 44 0x2839f0
    virtual uint8_t Advance(LocoWalkState *walk, int32_t command, const char *unused, uint32_t stepArg); // 45 0x282730
    virtual uint8_t IsWalking(LocoWalkState *walk);                                                   // 46 0x285c20
    virtual uint8_t IsFollowing(LocoWalkState *walk);                                                 // 47 0x285c90
    virtual uint8_t CanPlace(const nGZSceneGraph::cRigidTransform *transform, int32_t level, uint32_t unused,
                             uint32_t checkPerson);                                                   // 48 0x2869a0
    virtual void EndStep(LocoWalkState *walk, uint32_t flag, void **targets);                         // 49 0x285d60
    virtual int32_t EndPose(uint32_t pose, float blend, uint32_t ik, uint32_t skipIfInstant, void *targets); // 50
    virtual float TurnNotches(float heading, const float *offset, int32_t *notches);                  // 51 0x2813a0
    virtual void MakeWalkRequest(LocoWalkState *walk, void *queue);                                   // 52 0x281aa0
    virtual void StopWalk(int32_t mode);                                                              // 53 0x285a60
    virtual void SaveWalk();                                                                          // 54 0x2814e0
    virtual void FinishWalk();                                                                        // 55 0x286e10
    virtual uint8_t LoadWalkStyles(uint8_t allCategories);                                            // 56 0x27ec20
    virtual uint8_t ChangeWalkStyle(void *sim, const uint8_t *operands);                              // 57 0x288120
    virtual void TakeSegmentFrom08(int32_t tick);                                                     // 58 0x280c30
    virtual void TakeSegmentFrom14(int32_t tick);                                                     // 59 0x27f600
    virtual void TakeSegmentFrom18(int32_t tick);                                                     // 60 0x27f4d0
    // 61 (0x285c50): the walk is not moving along its path: kinds 1, 2, 3 and 6 answer false, every other kind true.
    virtual uint8_t NotAdvancing(LocoWalkState *walk);
    // 62 (0x285740). Named apart from cILocomotable's PositionAt (face slot 6), which has the same parameters: under
    // one name this declaration would override that slot instead of opening a new one.
    virtual float *ObjectPositionAt(float *out, int32_t time);
    virtual float *DirectionAt(float *out, LocoWalkState *walk, int32_t time);                        // 63 0x285080
    virtual double DistanceAt(int32_t time);                                                          // 64 0x282430
    virtual uint8_t PointsMeet(const float *a, const float *b, float radius, float *t);               // 65 0x283830
    virtual uint8_t FirstCollision(int32_t time0, int32_t time1, int16_t *outId, int32_t *outTick,
                                   int16_t ignoreId);                                                 // 66 0x282c20
    virtual uint8_t DistanceToObject(int32_t time, int16_t objectId, float *out);                     // 67 0x282a30
    virtual void FollowAnimationTick(uint8_t quick);                                                  // 68 0x2811a0
    virtual void MakeStepEvents();                                                                    // 69 0x281870

    // ---- cIGZUnknown: AddRef and Release stay cObject's (the game's slots are jumps to the same bodies) ----
    // 0x2876e0 (`this` = the persist face): cILocomotable and the object answered (counted through the aggregate),
    // else cAnimatable's.
    bool QueryInterface(uint32_t iid, void **out) override;

    // ---- persist face (+0xc) ----
    cPersistTypeInfo GetTypeInfo() override; // 4 (0x288000): {"cLocomotable", the class id, version 4}

    // ---- cIEdithObjectAggregate (+0x354) ----
    void Detach() override;                                                 // 6 0x2873b0
    uint8_t ObjectRemoved(uint32_t object) override;                       // 7 0x287050: ObjectRemoved
    void UpdateRequests(uint32_t word) override;                           // 14 0x287300: UpdateRequests
    uint8_t RunPrimitive(void *elem, void *node, int32_t *result) override; // 15 0x287460

    // ---- cIObject (+0x35c) ----
    bool IsKindOf(uint32_t iid) override;  // 25 0x287f60
    void ResetOptions() override;          // 77 0x285940
    void UpdateLayerTags() override;       // 83 0x287cc0
    void ShiftTimes(uint32_t delta) override; // 88 0x27f3f0: ShiftTimes

    // ---- cILocomotable (+0x374) ----
    void BeginFollow(uint16_t pose, uint16_t halfBA, uint32_t phaseGuid, float facing, void *routeA, void *routeB,
                     int32_t baseB, int32_t lastB, float heading, float scale, float delay, uint32_t segmentEndTick,
                     float speed, float speed4C, float outBlendAC, float endSpeed, float tailB4, uint16_t halfC0,
                     int16_t leadC2) override;                                 // 0 0x27f720
    int32_t FollowOneStep(uint32_t stepArg, uint32_t flag) override;            // 1 0x284550
    uint8_t Advance(int32_t command, const char *text, uint32_t stepArg) override; // 2 0x2829f0
    void CheckCollisions(int32_t tick, const char *name) override;            // 3 0x280db0
    uint8_t IsWalking() override;                                             // 4 0x285c30
    uint8_t IsFollowing() override;                                           // 5 0x285ce0
    float *PositionAt(float *out, int32_t time) override;                     // 6 0x285430
    float *SavedPositionAt(float *out, int32_t time) override;                // 7 0x2855c0
    float *DirectionAt(float *out, int32_t time) override;                    // 8 0x2853b0
    float *SavedDirectionAt(float *out, int32_t time) override;               // 9 0x2853f0
    uint8_t PathPointAt(float *out, float distance) override;                 // 10 0x284f80
    float WalkLength() override; // 11 0x284f50: the step path's length (cIPath slot 22), 0.0 without a path
    float WalkScale() override;  // 12 (body 0x284f70, folded with other classes): mWalk.mScale
    uint32_t SegmentEndTick() override;  // 13 (body 0x284eb0, folded): mWalk.mSegmentEndTick
    float StartKey() override;   // 14 0x284ec0
    float Speed() override;      // 15 0x284ea0
    float EndPhase() override;   // 16 0x284ee0
    float Speed4C() override;    // 17 0x285070
    float EndFacing() override;  // 18 0x284f40
    int32_t WalkPhase() override; // 19 0x284ef0

    // ---- data (the offsets cLocomotableMembers, sg/LocomotableFollow.h, names; static_asserts in the .cpp) ----
    WalkRecord mWalk;         // +0x1a4 the live walk
    WalkRecord mSaved;        // +0x278 the saved walk (SaveWalk)
    uint32_t mSavedKind;      // +0x34c the kind StopWalk last set (6)

private:
    // The pointers the static bodies take as `this`, at cLocomotable's own offsets (as the game's vtordisp thunks hand
    // them).
    cLocomotableMembers *Members() { return reinterpret_cast<cLocomotableMembers *>(this); }
    cLocomotableOwnVirtuals *Motion() { return reinterpret_cast<cLocomotableOwnVirtuals *>(this); }
    void *LocoObjectFace() { return reinterpret_cast<uint8_t *>(this) + kObjectFace; }
    void *LocoFace() { return reinterpret_cast<uint8_t *>(this) + kLocomotableFace; }
};
#pragma warning(pop)

// The hooks' entry points for the bodies a compiler places differently (thiscall as __fastcall: the object or the face
// in ecx, edx unused). The game's thunks hand each the pointer at cLocomotable's offsets; cPerson's tables reach them
// too.
struct cLocomotableClassAdapters {
    static cIObject *__cdecl Create();                                                  // 0x284990
    static void *__fastcall DeletingDestructor(void *object, void *, uint32_t flags);   // 0x27dbc0 (primary 0)
    static bool __fastcall QueryInterface(void *persist, void *, uint32_t iid, void **out); // 0x2876e0
    static cPersistTypeInfo *__fastcall GetTypeInfo(void *persist, void *, cPersistTypeInfo *out); // 0x288000
    static void __fastcall Detach(void *aggregate, void *);                               // 0x2873b0
    static void __fastcall UpdateRequests(void *aggregate, void *, uint32_t word);        // 0x287300
    static uint8_t __fastcall RunPrimitive(void *aggregate, void *, void *elem, void *node, int32_t *result); // 0x287460
    static bool __fastcall IsKindOf(void *objectFace, void *, uint32_t iid);              // 0x287f60
    static void __fastcall ShiftTimes(void *objectFace, void *, uint32_t delta);          // 0x27f3f0
    static uint8_t __fastcall NotAdvancing(void *object, void *, LocoWalkState *walk);     // 0x285c50
    static float __fastcall WalkLength(void *face, void *);                               // 0x284f50
    static float __fastcall StartKey(void *face, void *);                                 // 0x284ec0
    static float __fastcall Speed(void *face, void *);                                    // 0x284ea0
    static float __fastcall EndPhase(void *face, void *);                                 // 0x284ee0
    static float __fastcall Speed4C(void *face, void *);                                  // 0x285070
    static float __fastcall EndFacing(void *face, void *);                                // 0x284f40
    static uint8_t __fastcall ReadFromStream(void *object, void *, ifaces::cIGZIStream *stream); // 0x286530 (primary 3)
    static uint8_t __fastcall WriteToStream(void *object, void *, ifaces::cIGZOStream *stream);  // 0x287820 (primary 4)
    static uint8_t __fastcall ObjectRemoved(void *aggregate, void *, uint32_t object);           // 0x287050
    static void __fastcall UpdateLayerTags(void *objectFace, void *);                            // 0x287cc0
};

// Thunked slots of nTSSG::cLocomotable's secondary subobjects (the vtables at object +860 and +872). Each slot is a
// 14-byte thunk of the same shape:
//   sub ecx, dword ptr [ecx - 4]   ; this -= the vtordisp stored just before this
//   sub ecx, N                     ; N is the distance from the subobject to the field's owner
//   jmp leaf                       ; a 3 to 4 byte leaf that reads one field at [ecx + disp] and returns it
// Each replacement below does the same adjustment and reads the field itself, so the leaf never runs. The leaves
// are plain field getters (the 4-byte functions in db/functions.jsonl that the candidates tool counts as done),
// so nothing here calls other code. The slot numbers are for the vtable named in each comment: slot N is at byte
// offset 4N of that vtable.
//
// The thunk does not write eax beyond what its leaf does. Byte leaves (mov al, [...]) set only al, and the caller
// reads only al, so the replacement returns uint8_t and leaves the upper bits to the compiler.
class cLocomotableSubobject {
public:
    // Adjusted pointer for a thunk with the given N: this - [this - 4] - N, in wrapping unsigned arithmetic.
    uintptr_t AdjustedBy(uint32_t n) const;

    uint32_t Vf860_55();  // thunk 0x280d35, N 0x2e0: mov eax, [ecx - 0x50]   (vtable 860)
    uint32_t Vf872_25();  // thunk 0x28270c, N 0x1ac: mov eax, [ecx - 0x74]   (vtable 872)
    uint32_t Vf872_24();  // thunk 0x282a1c, N 0x1ac: mov eax, [ecx - 0x78]   (vtable 872)
    uint32_t Vf860_20();  // thunk 0x2837ec, N 0x2e0: mov eax, [ecx - 0x6c]   (vtable 860)
    float Vf860_126();    // thunk 0x2837fa, N 0x218: fld dword [ecx - 0x4c] (st0; vtable 860)
    float Vf872_26();     // thunk 0x283808, N 0x1ac: fld dword [ecx - 0x70] (st0; vtable 872)
    uint32_t Vf860_39();  // thunk 0x2839d3, N 0x2e0: mov eax, [ecx - 0x58]   (vtable 860)
    uint8_t Vf860_134();  // thunk 0x28651d, N 0x218: mov al, [ecx - 0x2d]    (vtable 860)
    uint32_t Vf860_49();  // thunk 0x286fd9, N 0x2e0: mov eax, [ecx - 0x54]   (vtable 860)
    uint32_t Vf860_37();  // thunk 0x286fe7, N 0x2e0: mov eax, [ecx - 0x5c]   (vtable 860)
    uint32_t Vf860_33();  // thunk 0x2874e8, N 0x2e0: mov eax, [ecx - 0x64]   (vtable 860)
    uint32_t Vf860_68();  // thunk 0x2874f6, N 0x2e0: mov eax, [ecx - 0x30]   (vtable 860)
    uint32_t Vf860_76();  // thunk 0x287504, N 0x2e0: mov eax, [ecx - 0x2c]   (vtable 860)
    uint32_t Vf860_35();  // thunk 0x287683, N 0x2e0: mov eax, [ecx - 0x60]   (vtable 860)
    void *Vf872_27();     // thunk 0x287691, N 0x1ac: lea eax, [ecx - 0x6c]   (vtable 872): the adjusted pointer
};

} // namespace nTSSG

// The constructor and destructors as our compiler emits them (thiscall; the constructor takes the most-derived flag
// and returns `this`, ret 4, as the game's does). The /alternatename names are in cLocomotable.cpp.
extern "C" const uint8_t cLocomotable_Constructor;
extern "C" const uint8_t cLocomotable_Destructor;
extern "C" const uint8_t cLocomotable_WalkRecordDestructor;
extern "C" const int cLocomotable_Anchor;
#pragma comment(linker, "/include:_cLocomotable_Anchor")
