#pragma once
#include "rz/cRZString.h"
#include "sg/cAnimResourceConst.h"
#include "sg/cSGResource.h"
#include "ts/CountedRef.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class cIGZString;
class cIGZUnknown;
struct cPersistTypeInfo;
namespace ifaces {
class cIAnimTarget;
class cIGZPersistReader;
class cIGZPersistWriter;
} // namespace ifaces

// nGZSceneDBAnim::cAnimResource (row AN-5b; lanes 261120b and earlier; real C++ inheritance since lane 261122q): an
// animation resource as the game builds it for editing (the loaded, read-only form is cAnimResourceConst). The RTTI's
// bases: cSGResource, then virtual cIAnimResource (itself on virtual cISGResource). RVAs are 1.18.0.187.
//
// Layout (0xd4 bytes, from operator new in Create; the compiler's, checked below):
//   +0x00 primary vtable (the image's 0xe65e8c, 13 slots: 0 QueryInterface 0xa0f810, 12 the deleting destructor
//         0xa0f170); +0x04..+0x1b cGZPersistResource's fields; +0x1c vbptr (the image's vbtable 0xe66024 {-0x1c, 0xa8,
//         0xb0}: word 1 the virtual base cISGResource at +0xc4, word 2 the face at +0xcc)
//   +0x20..+0x2b cSGResource's fields (cSGResource's virtual-base bodies take object + 0x30 as their `this`, the static
//         distance; the word there is this class's own field)
//   +0x2c..+0xbc the class's fields (below)
//   +0xc0 vtordisp of the virtual base; +0xc4 the virtual base cISGResource (the image's vtable 0xe65ec4, 25 slots: 3
//         Read, 4 GetTypeInfo, 5 Write, 18 / 19 the records; the rest cSGResource's behind `sub ecx,[ecx-4]; sub
//         ecx,0x94` thunks)
//   +0xc8 vtordisp of the face; +0xcc the cIAnimResource face (the image's vtable 0xe65f2c, 62 slots: every one a
//         vtordisp thunk `sub ecx,[ecx-4]; jmp body`; the class's own bodies follow their thunks in one db function and
//         are hooked at their own starts); +0xd0 the face's own vbptr (the image's vbtable 0xe66030 {0, -0xc})
//
// Every slot is the class's own code (lane 261124q finished the last of them); the image's face bodies the class does
// not share are hooked or in effect through the constructor's hook (db/status/cAnimResource.jsonl).
namespace nGZSceneDBAnim {

class cIEventChannel; // sg/cEventChannel.h

// C4250: cSGResource's overrides of the virtual base's slots are inherited "via dominance", which is the intent.
#pragma warning(push)
#pragma warning(disable : 4250)
class cAnimResource : public nGZSceneGraph::cSGResource, public virtual cIAnimResource {
public:
    static constexpr uint32_t kSize = 0xd4;
    // The image's tables (the tests' VTFACES mapping and the hand-built objects' words).
    static constexpr uint32_t kVTable = 0xe65e8c;
    static constexpr uint32_t kSecondaryVTable = 0xe65ec4;
    static constexpr uint32_t kFaceVTable = 0xe65f2c;
    static constexpr uint32_t kVbTable = 0xe66024;
    static constexpr uint32_t kFaceVbTable = 0xe66030;
    static constexpr uint32_t kTypeId = 0xfb00791d;
    static constexpr uint32_t kVersion = 0x1d;
    static constexpr uint32_t kIid = 0x7b007916;             // cIAnimResourceConst: the face (cIAnimResource's not answered)
    static constexpr uint32_t kSerializableIid = 0x5b0aaa74; // cIGZPersistSerializable2: the virtual base
    // The virtual bases' static places (the adapters' distances).
    static constexpr int32_t kSecondaryOffset = 0xc4, kFaceOffset = 0xcc;
    static constexpr const char *kRecord18 = "_anim"; // the virtual base's slot 18 (the game's text is in its image)
    static constexpr const char *kRecord19 = "5an";   // slot 19

    using TargetRef = fx::CountedRef<cIGZUnknown>;
    using TargetVector = std::vector<TargetRef>;

    // 0xa0f440 (cdecl): a new object (its block freed, sized, if the constructor throws), handed out as the virtual base
    // reached through the face's own vbptr.
    static void *__cdecl Create();

    // 0xa0ee00 (ret 4: the most-derived flag): cSGResource's part, the compiler's vtables, vbptrs and vtordisps, then the
    // fields: the strings empty, +0xa0 1.0, +0xa4 -1.0, +0xbc 1, the rest 0.
    cAnimResource();
    // 0xa0efd0: the held object cleared and released; +0x34 cleared; the targets removed one at a time from the front
    // (RemoveTarget) while there are any; the vector freed; the strings (event text, then name); the +0x38 object
    // released; the held object released again if one is back; then cSGResource's destructor. Primary slot 12 is the
    // deleting destructor 0xa0f170.
    ~cAnimResource() override;
    cAnimResource(const cAnimResource &) = delete;
    cAnimResource &operator=(const cAnimResource &) = delete;

    // ---- the primary vtable (and the virtual base's slot 0) ----
    // 0xa0f810 (ret 8, al only): false without `out`; the virtual base for cIGZPersistSerializable2, the face for
    // cIAnimResourceConst (AddRef'd through the virtual base); other iids go to cSGResource's.
    bool QueryInterface(uint32_t iid, void **out) override;

    // ---- the virtual base cISGResource (this = object + 0xc4) ----
    void Read(ifaces::cIGZPersistReader *reader) override;  // slot 3, 0xa0f880 (ret 4, EH): ReadAnimation's work
    cPersistTypeInfo GetTypeInfo() override;                 // slot 4, 0xa105f0 (ret 4)
    void Write(ifaces::cIGZPersistWriter *writer) override; // slot 5, 0xa106c0 (ret 4, EH): WriteAnimation's work
    const void *GetRecord18() override;                      // slot 18: "_anim"
    const void *GetRecord19() override;                      // slot 19: "5an"
    // Read's and Write's bodies; each returns the image's eax (the slots return nothing, as the referent interface
    // declares them), which the hooks' adapters pass on.
    uint32_t ReadAnimation(ifaces::cIGZPersistReader *reader);
    uint32_t WriteAnimation(ifaces::cIGZPersistWriter *writer);
    static uint32_t ReleaseOrTerminate(cIGZUnknown *object) noexcept;
    static void ReleaseOnUnwind(void *object) noexcept;

    // ---- the cIAnimResource face (this = object + 0xcc) ----
    // Each slot is the image's vtordisp thunk and the body after it (the RVAs below are the bodies; cAnimResourceSlots.cpp,
    // the counting ones in cAnimResourceLife.cpp). "(shared)": the image folds the body with other classes' (not ours to
    // claim; ours is an override of its own).
    void SetResourceName(const char *name) override;                       // 0, 0xa103f0: the name's characters
    void *SetEventText(const char *text) override;                         // 1, 0xa10410 (ret 4)
    void SetEventProperty(const char *key, const char *value) override;    // 2, 0xa10290 (ret 8)
    void SetWord0AsFloat(float value) override;                            // 3 (shared): +0x7c
    void SetRecordFloat1C(float value) override;                           // 4 (shared): +0x80
    void SetKind(uint32_t kind) override;                                  // 5, 0xa10300 (ret 4): +0x84
    void SetRate(float value) override;                                    // 6 (shared): +0x88
    void SetPhaseFraction(float value) override;                           // 7 (shared): +0x8c
    void SetLength(float value) override;                                  // 8 (shared): +0x90
    void SetRecordFloat2C(float value) override;                           // 9 (shared): +0x94
    void SetTime(float value) override;                                    // 10 (shared): +0x98
    void SetTurnAngle(float value) override;                           // 11, 0xa10440 (ret 4): +0x9c
    void SetRecordFloat38(float value) override;                           // 12 (shared): +0xa0
    void SetRecordFloat3C(float value) override;                           // 13 (shared): +0xa4
    void SetRecordField8Bits8To11(uint32_t value) override;                // 14 (shared): +0xa8
    void SetEventObject(void *object) override;                            // 15, 0xa10200: the event channel
    void *EventChannel() override;                                         // 16 (shared): the event channel
    void *EventChannelConst() override;                                    // 17 (shared)
    void AddTarget(void *target) override;                                 // 18, 0xa0f1a0
    void RemoveTarget(uint32_t index) override;                            // 19, 0xa0fb40 (ret 4)
    ifaces::cIAnimTarget *GetTarget(uint32_t index) override;              // 20 (shared): the target, unchecked
    ifaces::cIAnimTarget *GetTargetConst(uint32_t index) override;         // 21 (shared)
    ifaces::cIAnimTarget *FindTargetByKind(uint32_t kind, int32_t start) override;      // 22, 0xa0f330
    ifaces::cIAnimTarget *FindTargetByKindConst(uint32_t kind, int32_t start) override; // 23, 0xa0f2b0
    ifaces::cIAnimTarget *FindValidTarget(int32_t start) override;         // 24, 0xa10520
    ifaces::cIAnimTarget *FindValidTargetConst(int32_t start) override;    // 25, 0xa104a0
    void SetHeaderFlagBit0(uint8_t value) override;                        // 26 (shared): +0xac
    void SetHeaderFlagBit1(uint8_t value) override;                        // 27, 0xa10330 (ret 4): +0xad
    void PruneChannels() override;                                         // 28, 0xa0fc10: the detail channels
    void SetHeld(void *object) override;                                   // 29, 0xa10350
    void SetPreviousLink(cIAnimResource *value) override;                               // 30, 0xa103a0 (ret 4): +0x34
    void SetFlagBits(uint8_t on, uint8_t second) override;                 // 31, 0xa102c0 (ret 8)
    uint32_t *InstanceAndResource(uint32_t *out) override;                 // 32, 0xa0f270
    const char *NameText() override;                                       // 33, 0xa105a0
    const char *PropertyText() override;                                   // 34, 0xa105c0: the event text
    void GetProperty(const char *key, cIGZString *out) override;           // 35, 0xa0f4d0 (ret 8)
    float Word0AsFloat() override;                                         // 36 (shared)
    float RecordFloat1C() override;                                        // 37 (shared)
    uint32_t Kind() override;                                              // 38 (shared)
    float Rate() override;                                                 // 39, 0xa0f600
    float PhaseFraction() override;                                        // 40 (shared)
    float Length() override;                                               // 41 (shared)
    float RecordFloat2C() override;                                        // 42 (shared)
    float Phase(uint8_t flag) override;                                    // 43, 0xa0f610
    float Time() override;                                                 // 44 (shared)
    float TurnAngle() override;                                        // 45, 0xa105e0
    float RecordFloat38() override;                                        // 46 (shared)
    float RecordFloat3C() override;                                        // 47 (shared)
    uint32_t RecordField8Bits8To11() override;                             // 48 (shared)
    int32_t TargetIndex(const void *target) override;                      // 49, 0xa0f510
    int32_t CountTargetsOfKind(uint32_t kind) override;                    // 50, 0xa0f720
    uint32_t TargetCount() override;                                       // 51 (shared)
    int32_t CountValidTargets() override;                                  // 52, 0xa0f790
    uint8_t HeaderFlagBit0() override;                                     // 53 (shared)
    uint8_t HeaderFlagBit1() override;                                     // 54, 0xa0f5e0
    bool AnyTargetChainMatches(uint32_t value) override;                   // 55, 0xa0f3d0
    uint32_t SizeKB() override;                                            // 56, 0xa10480: 50
    bool HasFlagBits0To1() override;                                       // 57, 0xa0f570 (al only)
    uint8_t FlagBit0() override;                                           // 58, 0xa0f5a0
    uint8_t FlagBit1() override;                                           // 59, 0xa0f5c0
    void *Held() override;                                                 // 60 (shared)
    cIAnimResource *PreviousLink() override;                                            // 61 (shared): +0x34

    uint32_t mFlags = 0;               // +0x2c: bits 0-1 (face slots 31, 57)
    void *mHeld = nullptr;             // +0x30: a counted object held through its virtual base (vbptr at its +4)
    cIAnimResource *mPreviousLink = nullptr;              // +0x34: face slot 30 sets it; the destructor clears it
    cIEventChannel *mEventChannel = nullptr; // +0x38: counted, owned by the face (slot 15); Write writes its persist face
    // Built and destroyed by hand, in the image's order.
    union {
        cRZString mName;               // +0x3c: face slot 33 its text
    };
    union {
        cRZString mEventText;          // +0x5c: key/value lines (face slots 1, 2, 35)
    };
    float mLengthTicks = 0.0f;             // +0x7c (slot 36: the length in ticks; 0 for a pose)
    float mHeadingOffset = 0.0f;             // +0x80 (slot 37: added to the rig's or request's angle)
    uint32_t mKind = 0;              // +0x84: the kind (face slot 5; Read remaps old values)
    float mRate = 0.0f;             // +0x88
    float mPhaseFraction = 0.0f;             // +0x8c
    float mLength = 0.0f;             // +0x90 (streamed from version 0x1b)
    float mUnidentified94 = 0.0f;             // +0x94 (streamed from version 0x1c); UNKNOWN: streamed (cAnimResourcePersist.cpp:77) and returned by slot 42 only (cAnimResourceSlots.cpp:156)
    float mTime = 0.0f;             // +0x98
    float mTurnAngle = 0.0f;             // +0x9c (face slot 11)
    float mAuthoredScale = 1.0f;             // +0xa0 (slot 46: the body scale the animation was made at)
    float mGrowthSide = -1.0f;            // +0xa4 (slot 47: the side the IK base bone's scaled component grows on)
    uint32_t mRecordBits8To11 = 0;              // +0xa8
    uint8_t mHeaderFlagBit0 = 0;               // +0xac
    uint8_t mHeaderFlagBit1 = 0;               // +0xad (face slot 27)
    union {
        TargetVector mTargets;         // +0xb0: the targets (cIAnimTarget faces; face slots 18-21, 51)
    };
    uint8_t mPrunePending = 1;         // +0xbc: set until PruneChannels (face slot 28) has run once
};
#pragma warning(pop)
static_assert(sizeof(cAnimResource::TargetVector) == 0xc, "vector: three pointers");
static_assert(offsetof(cAnimResource, mFlags) == 0x2c && offsetof(cAnimResource, mHeld) == 0x30 &&
                  offsetof(cAnimResource, mEventChannel) == 0x38 && offsetof(cAnimResource, mName) == 0x3c &&
                  offsetof(cAnimResource, mEventText) == 0x5c && offsetof(cAnimResource, mLengthTicks) == 0x7c &&
                  offsetof(cAnimResource, mKind) == 0x84 && offsetof(cAnimResource, mTurnAngle) == 0x9c &&
                  offsetof(cAnimResource, mRecordBits8To11) == 0xa8 && offsetof(cAnimResource, mHeaderFlagBit1) == 0xad &&
                  offsetof(cAnimResource, mTargets) == 0xb0 && offsetof(cAnimResource, mPrunePending) == 0xbc &&
                  sizeof(cAnimResource) == cAnimResource::kSize,
              "cAnimResource layout");

// The RVA hooks' entry points (src/hook/tables/cAnimResource.cpp): each the class's member, called qualified, `this`
// from the static distance of the face the image's body takes (the virtual base at +0xc4, the face at +0xcc).
struct cAnimResourceAdapters {
    static void __fastcall Destruct(cAnimResource *self, void *);                                    // 0xa0efd0
    static cAnimResource *__fastcall DeletingDestructor(cAnimResource *self, void *, uint32_t flags); // 0xa0f170
    static bool __fastcall QueryInterface(cAnimResource *self, void *, uint32_t iid, void **out);    // 0xa0f810

    // The virtual base's bodies (this = object + 0xc4).
    static uint32_t __fastcall Read(void *secondary, void *, ifaces::cIGZPersistReader *reader);       // 0xa0f880
    static cPersistTypeInfo *__fastcall GetTypeInfo(void *secondary, void *, cPersistTypeInfo *out);   // 0xa105f0
    static uint32_t __fastcall Write(void *secondary, void *, ifaces::cIGZPersistWriter *writer);      // 0xa106c0
    // `sub ecx,[ecx-4]; sub ecx,0x94; jmp body` thunks into cSGResource's virtual-base bodies (this = its part + 0x30;
    // cAnimResource.size.cpp).
    static void *__fastcall VirtualBaseIfObject(void *secondary, void *);              // 0xa10195 -> 0xa3c750
    static void *__fastcall GetOwner(void *secondary, void *);                         // 0xa0f3ae -> 0xa3c3c0
    static void *__fastcall GetVirtualBase(void *secondary, void *, void *arg);        // 0xa10187 -> 0xa3c720
    static int32_t __fastcall CompareIdentity(void *secondary, void *, void *other);   // 0xa0f554 -> 0xa3c3d0
    static bool __fastcall SetResource(void *secondary, void *, void *resource);       // 0xa103ce -> 0xa3cdd0
    static void __fastcall SetFlag(void *secondary, void *, uint32_t value);           // 0xa101e0 -> 0xa3c870
    static void *__fastcall CopyKeyTo(void *secondary, void *, void *out);             // 0xa101a3 -> 0xa3c770
    static uint8_t __fastcall GetFlag(void *secondary, void *);                        // 0xa0f57b -> 0xa3c4a0
    static uint32_t __fastcall ForwardKey(void *secondary, void *);                    // 0xa0fb19 -> 0xa3c6d0

    // The face's bodies (this = object + 0xcc).
    static void *__fastcall SetEventText(void *face, void *, const char *text);
    static void __fastcall SetEventProperty(void *face, void *, const char *key, const char *value);
    static void __fastcall SetKind(void *face, void *, uint32_t kind);
    static void __fastcall SetTurnAngle(void *face, void *, float value);
    static void __fastcall RemoveTarget(void *face, void *, uint32_t index);
    static void __fastcall SetHeaderFlagBit1(void *face, void *, uint8_t value);
    static void __fastcall SetPreviousLink(void *face, void *, cIAnimResource *value);
    static void __fastcall SetFlagBits(void *face, void *, uint8_t on, uint8_t second);
    static const char *__fastcall NameText(void *face, void *);
    static void __fastcall GetProperty(void *face, void *, const char *key, cIGZString *out);
    static int32_t __fastcall CountValidTargets(void *face, void *);
    static bool __fastcall HasFlagBits0To1(void *face, void *);
};

// The constructor's hook: our compiler's constructor (thiscall, the most-derived flag on the stack, ret 4), which C++
// cannot name: a C name the linker resolves to the decorated one (/alternatename in cAnimResourceLife.cpp).
extern "C" const uint8_t AN_cAnimResource_Constructor;

} // namespace nGZSceneDBAnim
