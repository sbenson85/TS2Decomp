#pragma once
// nTSSG::cVideoBroadcastSoundEmitterProxy (lane 261123i, the VB cluster's first half): the sound a video-broadcast
// channel hands its video player (0x3bdcc0: new 0x20, this constructor, kept counted in the channel's +0x7c, passed to the
// player's slot 6). It stands for a target sound (+0x10): the player asks it whether it plays and how far it is; the
// rest of cIGZSnd it answers with fixed values (the bodies the image folds across sound classes). The channel writes
// the target (SetTarget 0x404e30, from cVideoBroadcastChannel::ApplyEmitter 0x3bdc10: the first receiver's sound
// emitter, or null); its data source (+0x14) is set and read through the holder face.
//
// Layout (0x20 bytes, RTTI face order):
//   +0x00 cIGZSnd (the image's vtable 0xdc22f8, 38 slots: 0-36 the interface, 37 the deleting destructor)
//   +0x04 cIGZSndDataSourceHolder (0xdc2394, 5 slots)
//   +0x08 cIGZSndGetElapsedTime (0xdc23ac, 4 slots)
//   +0x0c the count (interlocked, RZAtomicAdd)
//   +0x10 the target sound (counted)
//   +0x14 the data source (counted)
//   +0x18 the lock (a cRZCriticalSection; held by every body that reads +0x10 or +0x14)
// Built /O2 (tools/flagprofile.py: speed), so the bodies are in cVideoBroadcastSoundEmitterProxy.cpp.
#include "gz/cIGZSnd.h"
#include "rz/cRZCriticalSection.h"
#include "ts/cTSFamilyRelationshipArray.h" // cRZAutoRefCount

#include <cstddef>
#include <cstdint>

namespace nTSSG {

class cVideoBroadcastSoundEmitterProxy : public cIGZSnd, public cIGZSndDataSourceHolder, public cIGZSndGetElapsedTime {
public:
    static constexpr uint32_t kSize = 0x20;
    static constexpr uint32_t kVTable = 0xdc22f8;            // the image's cIGZSnd face table
    static constexpr uint32_t kHolderVTable = 0xdc2394;      // the holder face's
    static constexpr uint32_t kElapsedVTable = 0xdc23ac;     // the elapsed-time face's
    static constexpr uint32_t kPan = 0x200;                  // GetPan: the centre
    static constexpr uint32_t kVolume = 0x400;               // GetVolume: full

    // 0x404a00: count 0, no target, no source, the lock made.
    cVideoBroadcastSoundEmitterProxy();
    // 0x404a80: the lock destroyed, then the source released, then the target (the members in reverse order).
    // Slot 37, 0x404b00: the deleting destructor (sized delete 0x20 with flag 1).
    virtual ~cVideoBroadcastSoundEmitterProxy();
    cVideoBroadcastSoundEmitterProxy(const cVideoBroadcastSoundEmitterProxy &) = delete;
    cVideoBroadcastSoundEmitterProxy &operator=(const cVideoBroadcastSoundEmitterProxy &) = delete;

    // ---- cIGZUnknown (this = the object; the other faces' slots are our compiler's adjustor thunks) ----
    // 0x404ce0: 1 and cIGZSnd's iid give the object, the holder's iid +4, the elapsed-time face's +8, each counted
    // (slot 1) before it is written; any other false, nothing written.
    bool QueryInterface(uint32_t riid, void **out) override;
    uint32_t AddRef() override;  // 0x404b20: the interlocked count's new value
    uint32_t Release() override; // 0x404d60: the new value; at 0 deleted (slot 37 with 1) and 0

    // ---- cIGZSnd ----
    bool Init() override;                                               // 3 (folded: true)
    bool Shutdown() override;                                           // 4, 0x404ec0
    bool UnidentifiedSlot5(uint32_t a, uint32_t b, uint32_t c, uint32_t d) override; // 5 (folded: true)
    bool Play(uint32_t volume, uint32_t mode, uint32_t c) override;     // 6 (folded: true)
    bool IsPlaying() override;                                          // 7, 0x404c60
    bool Stop() override;                                               // 8 (folded: true)
    bool Finish() override;                                             // 9 (folded: true)
    bool UnidentifiedSlot10() override;                                             // 10 (folded: true)
    uint32_t UnidentifiedSlot11() override;                                         // 11 (folded: 0)
    uint32_t GetId() override;                                          // 12 (folded: 0)
    void SetId(uint32_t id) override;                                   // 13 (folded: nothing)
    bool Load() override;                                               // 14 (folded: true)
    bool Unload() override;                                             // 15 (folded: true)
    bool IsLoaded() override;                                           // 16 (folded: true)
    bool Pause(uint32_t a) override;                                    // 17 (folded: true)
    bool Resume() override;                                             // 18 (folded: true)
    bool IsPaused() override;                                           // 19 (folded: true)
    uint32_t GetVolume() override;                                      // 20, 0x404c50
    bool SetVolume(uint32_t volume) override;                           // 21 (folded: true)
    bool FadeTo(uint32_t volume, uint32_t ms, uint32_t c, uint32_t d) override; // 22 (folded: true)
    bool IsFading() override;                                           // 23 (folded: true)
    uint32_t GetPan() override;                                         // 24, 0x404c40
    bool SetPan(uint32_t pan) override;                                 // 25 (folded: true)
    uint32_t UnidentifiedSlot26() override;                                         // 26 (folded: 0)
    bool SetPitch(uint32_t pitch) override;                             // 27 (folded: true)
    uint32_t UnidentifiedSlot28() override;                                         // 28 (folded: 0)
    bool UnidentifiedSlot29(uint32_t a, uint32_t b) override;                       // 29 (folded: true)
    bool UnidentifiedSlot30(uint32_t a, uint32_t b) override;                       // 30 (folded: true)
    uint32_t UnidentifiedSlot31() override;                                         // 31 (folded: 0)
    void UnidentifiedSlot32(uint32_t a) override;                                   // 32 (folded: nothing)
    bool UnidentifiedSlot33(uint32_t a) override;                                   // 33 (folded: true)
    bool UnidentifiedSlot34(int32_t *out) override;                                 // 34 (folded: true, nothing written)
    bool UnidentifiedSlot35(const char *name, uint32_t b, uint32_t c) override;     // 35 (folded: true)
    bool UnidentifiedSlot36(cIGZString *file, uint32_t b) override;                       // 36 (folded: true)

    // ---- cIGZSndDataSourceHolder (this = object + 4) ----
    // 0x404da0: under the lock, the source counted, stored, the old one released (nothing for the same one); true.
    bool SetDataSource(cIGZUnknown *source, uint32_t unused) override;
    // 0x404b40: under the lock, the source as it is (not counted).
    cIGZUnknown *GetDataSource() override;

    // ---- cIGZSndGetElapsedTime (this = object + 8) ----
    // 0x404b90: under the lock, the target's elapsed-time face (asked for by QueryInterface, released after) answers;
    // false with no target or no such face.
    bool GetElapsedTime(uint32_t *elapsed) override;

    // 0x404e30 (non-virtual, ret 4): under the lock, the target counted, stored, the old one released (nothing for the
    // same one).
    void SetTarget(cIGZSnd *target);

    // A cRZCriticalSection made and destroyed with its owner.

    int32_t mRefCount = 0;                     // +0x0c
    cRZAutoRefCount<cIGZSnd> mTarget;          // +0x10 (SetTarget)
    cRZAutoRefCount<cIGZUnknown> mDataSource;  // +0x14
    cRZCriticalSection mLock;                           // +0x18 its slots 1 / 2 lock and unlock
};
static_assert(offsetof(cVideoBroadcastSoundEmitterProxy, mRefCount) == 0xc &&
                  offsetof(cVideoBroadcastSoundEmitterProxy, mTarget) == 0x10 &&
                  offsetof(cVideoBroadcastSoundEmitterProxy, mDataSource) == 0x14 &&
                  offsetof(cVideoBroadcastSoundEmitterProxy, mLock) == 0x18 &&
                  sizeof(cVideoBroadcastSoundEmitterProxy) == cVideoBroadcastSoundEmitterProxy::kSize,
              "cVideoBroadcastSoundEmitterProxy layout");

// The RVA hooks' entry points (src/hook/tables/VideoBroadcast.cpp): each the class's member, called qualified, `this`
// from the place the image's body takes (the object, the holder face +4, the elapsed-time face +8).
struct cVideoBroadcastSoundEmitterProxyAdapters {
    using X = cVideoBroadcastSoundEmitterProxy;
    static X *__fastcall Construct(void *memory, void *);                                     // 0x404a00
    static void __fastcall Destruct(X *self, void *);                                         // 0x404a80
    static X *__fastcall DeletingDestructor(X *self, void *, uint32_t flags);                 // 0x404b00
    static bool __fastcall QueryInterface(X *self, void *, uint32_t riid, void **out);        // 0x404ce0
    static uint32_t __fastcall AddRef(X *self, void *);                                       // 0x404b20
    static uint32_t __fastcall Release(X *self, void *);                                      // 0x404d60
    static bool __fastcall Shutdown(X *self, void *);                                         // 0x404ec0
    static bool __fastcall IsPlaying(X *self, void *);                                        // 0x404c60
    static uint32_t __fastcall GetVolume(X *self, void *);                                    // 0x404c50
    static uint32_t __fastcall GetPan(X *self, void *);                                       // 0x404c40
    static bool __fastcall SetDataSource(void *holder, void *, cIGZUnknown *source, uint32_t unused); // 0x404da0
    static cIGZUnknown *__fastcall GetDataSource(void *holder, void *);                       // 0x404b40
    static bool __fastcall GetElapsedTime(void *face, void *, uint32_t *elapsed);             // 0x404b90
    static void __fastcall SetTarget(X *self, void *, cIGZSnd *target);                       // 0x404e30
};

} // namespace nTSSG
