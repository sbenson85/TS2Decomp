#pragma once
#include "gz/cIGZUnknown.h"
#include "ts/CountedRef.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// nGZSceneDBAnim::cActiveAnim (lane 261121a, row AN-6a; real C++ inheritance since lane 261122e): the base of the active
// animations (cActiveAnimAttribute, Camera, Event, Skeletal, Loco, IK; docs/subsystems/animation.md, "A6/A7 split"). An
// active animation drives a set of channels (cChannelUber, src/sg/AnimChannels.h) and owns an event key list. The base is
// abstract (face slots 0 and 10 are each derived class's own). RVAs are 1.18.0.187.
//
// The class is `cActiveAnim : public virtual cIActiveAnim`, cIActiveAnim : public virtual cIGZUnknown (the RTTI's bases),
// and MSVC 14.40 lays it out as the game's compiler did (tests/anim_active_life.cpp checks every word the constructor and
// the destructor write):
//   +0x00 the primary vtable (0xe67e74 in the image): the virtuals cActiveAnim introduces (the deleting destructor, then
//         the event key list's forwards)
//   +0x04 vbptr: word 1 the cIGZUnknown, word 2 the cIActiveAnim, relative to +4 (set by the most-derived constructor)
//   +0x08 .. +0x33 the members (below)
//   +0x34 vtordisp of the cIGZUnknown, +0x38 the cIGZUnknown (0xe67e9c), +0x3c vtordisp of the face, +0x40 the
//   cIActiveAnim face (0xe67eac), +0x44 the face's own vbptr: in a derived class they follow its members.
// The overrides of the virtual bases' slots run with `this` the base's static place (object + 0x38, + 0x40) behind the
// compiler's vtordisp thunks (`sub ecx, [ecx - 4]; jmp`), as the image's bodies do: hooks reach them through
// cActiveAnimAdapters (the static distance, docs/standalone-shape.md "Virtual bases and vtordisp").
namespace nGZSceneDBAnim {

class cIChoreoHandler; // sg/cChoreoHandler.h: the animation list an animation is in

// The active animation interface (RTTI nGZSceneDBAnim::cIActiveAnim, iid 0x5b008a36), in its slot order. It has its own
// vbptr (+4) to its virtual base cIGZUnknown, so QueryInterface/AddRef/Release are not in its vtable.
class cIActiveAnim : public virtual cIGZUnknown {
public:
    virtual uint32_t Advance(int32_t now) = 0;                 // slot 0 (ret 4): each class's own
    virtual void AddTime(int32_t delta) = 0;                   // slot 1
    virtual void SetOwner(void *owner) = 0;                    // slot 2: the choreography request
    virtual void SetHold(uint32_t count) = 0;                  // slot 3
    virtual void SetOwnerList(cIChoreoHandler *list) = 0;      // slot 4
    virtual cIGZUnknown *ChannelAt(uint32_t index) = 0;        // slot 5
    virtual cIGZUnknown *ChannelAtConst(uint32_t index) = 0;   // slot 6
    virtual void AddChannel(cIGZUnknown *channel) = 0;         // slot 7
    virtual void InsertChannelFront(cIGZUnknown *channel) = 0; // slot 8
    virtual void RemoveChannelAt(int32_t index) = 0;           // slot 9
    virtual void Update() = 0;                                 // slot 10 (ret 0): each class's own
    virtual void ClearChannels(uint8_t release) = 0;           // slot 11
    virtual void *Owner() = 0;                                 // slot 12
    virtual cIChoreoHandler *OwnerList() = 0;                  // slot 13
    virtual uint32_t IsActive() = 0;                           // slot 14
    virtual int32_t FindChannel(cIGZUnknown *channel) = 0;     // slot 15
    virtual int32_t ChannelCount() = 0;                        // slot 16
    virtual uint32_t UpdateOrder() = 0;                        // slot 17
    // slot 18: the held animations (a std::vector<fx::CountedRef<cIActiveAnim>>, cActiveAnim::HeldVector)
    virtual std::vector<fx::CountedRef<cIActiveAnim>> *HeldAnims() = 0;
};

class cActiveAnim : public virtual cIActiveAnim {
public:
    static constexpr uint32_t kSize = 0x48;
    // The face's and the unknown's places in the base layout (the static distances of the adapters and of the
    // subclasses' calls).
    static constexpr int32_t kFace = 0x40, kUnknown = 0x38;

    using Ref = fx::CountedRef<cIGZUnknown>;
    using RefVector = std::vector<Ref>;
    // A held animation: a cIActiveAnim face, counted through its virtual base (the face's vbptr at +4, word 1: the
    // cIGZUnknown), as the image's range destroy 0x245790 releases it.
    using HeldRef = fx::CountedRef<cIActiveAnim>;
    using HeldVector = std::vector<HeldRef>;

    // 0xa288f0 (__thiscall, ret 4: MSVC's constructor of a class with virtual bases takes the most-derived flag): every
    // member zero, then the event key list from the framework (GetClassObject). Abstract, so only ever a base part. The
    // unwind destroys +0x24, releases +0x20 and destroys the channels (the members' own destructors).
    cActiveAnim();
    // 0xa289f0: ClearChannels(false) (called directly), the owner list and the owner cleared, the event key list cleared
    // (its slot 11) and released, then the members. noexcept(false): a throw leaves the members as they are (below).
    virtual ~cActiveAnim() noexcept(false); // primary slot 0 (the deleting destructor 0xa28ac0)

    // Primary slots 1-8: the event key list's face slots on the same arguments (tail jumps; the list is not checked).
    virtual uint32_t EventKeysPushBack(cIGZUnknown *key);            // slot 1, 0xa28b00: list slot 8
    virtual void EventKeysRemoveAt(uint32_t index);                  // slot 2, 0xa28e00: list slot 9
    virtual void EventKeysEraseFrom(uint32_t index);                 // slot 3, 0xa28e10: list slot 10
    virtual void EventKeysClear();                                   // slot 4, 0xa28df0: list slot 11
    virtual cIGZUnknown *EventKeyList();                             // slot 5 (shared_vf_15e550): +0x20
    virtual void *EventKeysGetAt(uint32_t index);                    // slot 6, 0xa28c50: list slot 7
    virtual int32_t EventKeysFind(cIGZUnknown *key, uint32_t start); // slot 7, 0xa28c60: list slot 12
    virtual uint32_t EventKeysCount();                               // slot 8, 0xa28cc0: list slot 13

    // 0xa28cd0 (ret 4): from `start`, the index of the first element of the owner list (other than this animation's
    // face itself) whose slot-18 vector holds this face; -1 when there is none, no list, or start is out of range.
    int32_t FindOwnerIndexFrom(int32_t start);

    // cIGZUnknown (this = object + 0x38).
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0xa28d90 (thunk 0xa28d79)
    uint32_t AddRef() override;                              // shared 0x9e14d0
    uint32_t Release() override;                             // shared 0x9e16b0: the deleting destructor at 0

    // cIActiveAnim (this = object + 0x40); slots 0 and 10 stay pure.
    void AddTime(int32_t delta) override;                     // 1, shared 0x300a0: nothing
    void SetOwner(void *owner) override;                      // 2, shared 0x9d97d0
    void SetHold(uint32_t count) override;                    // 3, shared 0x9d8f10
    void SetOwnerList(cIChoreoHandler *list) override;        // 4, shared 0x9f3220
    cIGZUnknown *ChannelAt(uint32_t index) override;          // 5, shared 0x2b73d0
    cIGZUnknown *ChannelAtConst(uint32_t index) override;     // 6, the same body
    void AddChannel(cIGZUnknown *channel) override;           // 7, 0xa28b10
    void InsertChannelFront(cIGZUnknown *channel) override;   // 8, 0xa28bc0
    void RemoveChannelAt(int32_t index) override;             // 9, 0xa28e20
    void ClearChannels(uint8_t release) override;             // 11, 0xa28ef0
    void *Owner() override;                                   // 12, shared 0x262980
    cIChoreoHandler *OwnerList() override;                    // 13, shared 0x9d9280
    uint32_t IsActive() override;                             // 14, 0xa28cb0
    int32_t FindChannel(cIGZUnknown *channel) override;       // 15, 0xa28c70
    int32_t ChannelCount() override;                          // 16, shared 0x2b7530
    uint32_t UpdateOrder() override;                          // 17, shared 0x6c6b0: 0
    HeldVector *HeldAnims() override;                         // 18, shared 0xa28af0

    RefVector &Channels() { return mChannels.vector; }
    HeldVector &Held() { return mHeld.vector; }

    // The members. The two vectors sit in unions so that the destructor destroys them itself, in the image's order and
    // only when its body did not throw (MSVC 14.40 would destroy members while a destructor's exception unwinds; the
    // image's frame does not). tests/anim_active_event_life.cpp (Destruct, DeletingDestructor) exercises
    // these unions and their explicit vector destroys through cActiveAnimEvent.
    template <class V> union Manual {
        Manual() : vector() {}
        ~Manual() {}
        V vector;
    };
    uint32_t mRefCount = 0;      // +0x08
    cIChoreoHandler *mOwnerList = nullptr; // +0x0c the animation list (its Count and AtConst)
    void *mOwner = nullptr;      // +0x10 the choreography request (face slots 2 set, 12 get)
    Manual<RefVector> mChannels; // +0x14 counted cChannelUber
    cIGZUnknown *mEventKeys = nullptr; // +0x20 the event key list (cIEventKeyList face, 0xbb427bfe), counted
    Manual<HeldVector> mHeld;    // +0x24 counted cIActiveAnim faces (face slot 18)
    uint32_t mHold = 0;          // +0x30 (face slot 3 sets it; IsActive answers it without an owner)

private:
    // AddChannel and InsertChannelFront: the channel counted (the by-value parameter's copy) while the vector takes its
    // own counted copy, released, then told its animation (the face). A throw from the vector releases the copy.
    template <class Store> void AddCounted(cIGZUnknown *channel, Store store);
};
static_assert(sizeof(cActiveAnim) == cActiveAnim::kSize && sizeof(cActiveAnim::RefVector) == 0xc &&
                  offsetof(cActiveAnim, mRefCount) == 0x08 && offsetof(cActiveAnim, mChannels) == 0x14 &&
                  offsetof(cActiveAnim, mEventKeys) == 0x20 && offsetof(cActiveAnim, mHeld) == 0x24 &&
                  offsetof(cActiveAnim, mHold) == 0x30,
              "cActiveAnim layout");

// The hook entries' targets: the image's entry points (direct calls from game code and from the image's subclasses,
// and the bodies behind the image's vtordisp thunks), each the class's member called qualified (no dispatch).
struct cActiveAnimAdapters {
    static void __fastcall Destruct(cActiveAnim *self, void *);
    static cActiveAnim *__fastcall DeletingDestructor(cActiveAnim *self, void *, uint32_t flags);
    static int32_t __fastcall FindOwnerIndexFrom(cActiveAnim *self, void *, int32_t start);
    static uint32_t __fastcall EventKeysPushBack(cActiveAnim *self, void *, cIGZUnknown *key);
    static void __fastcall EventKeysRemoveAt(cActiveAnim *self, void *, uint32_t index);
    static void __fastcall EventKeysEraseFrom(cActiveAnim *self, void *, uint32_t index);
    static void __fastcall EventKeysClear(cActiveAnim *self, void *);
    static void *__fastcall EventKeysGetAt(cActiveAnim *self, void *, uint32_t index);
    static int32_t __fastcall EventKeysFind(cActiveAnim *self, void *, cIGZUnknown *key, uint32_t start);
    static uint32_t __fastcall EventKeysCount(cActiveAnim *self, void *);
    // The face's bodies (face = object + 0x40) and the unknown's (unknown = object + 0x38).
    static void __fastcall AddChannel(void *face, void *, cIGZUnknown *channel);
    static void __fastcall InsertChannelFront(void *face, void *, cIGZUnknown *channel);
    static void __fastcall RemoveChannelAt(void *face, void *, int32_t index);
    static void __fastcall ClearChannels(void *face, void *, uint32_t release);
    static uint32_t __fastcall IsActive(void *face, void *);
    static int32_t __fastcall FindChannel(void *face, void *, cIGZUnknown *channel);
    static bool __fastcall QueryInterface(void *unknown, void *, uint32_t riid, void **ppv);
};

// The compiler's constructor (`??0cActiveAnim@nGZSceneDBAnim@@QAE@XZ`, thiscall with the most-derived flag, ret 4), named
// for the linker (docs/standalone-shape.md, lane OE): the hook on 0xa288f0.
extern "C" const uint8_t AN_cActiveAnim_Constructor;

} // namespace nGZSceneDBAnim
