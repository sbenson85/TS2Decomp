#pragma once
// cTSAudioMusicManagerState (lane 261224b): what plays while the game is in one music mode (neighborhood, live, buy, build,
// Create-a-Sim). The music manager builds one per mode and pauses the old mode's music when it changes. RVAs are
// 1.18.0.187; docs/subsystems/audio.md.
//
// 0x1c bytes, /O1, one vtable (0xdacc64, 4 slots). Every method takes the state's lock. Standalone shape: the constructor
// 0x239c97 is called only by cTSAudioMusicManager::Init and the vtable is referenced only by it and the destructor, so every
// state is ours.
#include "audio/cTSAudioMusicPlayingInstance.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZCriticalSection.h"

#include <cstddef>
#include <cstdint>
#include <list>

class cTSAudioMusicManagerState : public cIGZUnknown {
public:
    static constexpr uint32_t kVTable = 0xdacc64;
    using Instance = cTSAudioMusicPlayingInstance;
    using InstanceRef = cRZAutoRefCount<Instance>;
    using Vec3 = Instance::Vec3;

    explicit cTSAudioMusicManagerState(uint32_t id) : mId(id) {} // 0x239c97

    // Folded bodies (0x237da7: cIGZUnknown only; 0x148fb0; 0x2386b0).
    bool QueryInterface(uint32_t riid, void **out) override;
    uint32_t AddRef() override { return ++mRefCount; }
    uint32_t Release() override;
    virtual ~cTSAudioMusicManagerState() noexcept(false); // 0x239cdd; slot 3 the deleting 0x239cf7

    uint32_t GetId() const { return mId; } // folded

    void Add(uint32_t objectId, Instance *instance);        // 0x239d16: the object id is not used
    void RemoveByObjectId(uint32_t objectId);               // 0x23a394: stopped; the first one
    bool FindByObjectId(uint32_t objectId, InstanceRef *out);     // 0x23a166: false for 0
    bool FindByInstanceId(uint32_t instanceId, InstanceRef *out); // 0x23a0db: false for 0

    // The nearest music to a place (in its room, on its level, anywhere), handed out uncounted; false (null) when none.
    bool FindClosestInRoom(const Vec3 &place, uint32_t room, Instance **out);  // 0x239d8d
    bool FindClosestOnLevel(const Vec3 &place, int32_t level, Instance **out); // 0x239eab
    bool FindClosest(const Vec3 &place, Instance **out);                       // 0x239fc9

    bool IsAnyPlaying();               // 0x23a1f1
    void PauseAll(float seconds);      // 0x23a25e
    void ResumeAll(float seconds);     // 0x23a457
    void StopAll();                    // 0x23a2f4: and forgets them
    void UpdateAll(uint32_t ticks);    // 0x23a6a7
    void SetVolume(float volume);      // 0x23a609
    void SetLowPass(uint32_t level);   // 0x23a57b
    void SetHighPass(uint32_t level);  // 0x23a4ed
    bool Shutdown();                   // 0x23a69f: StopAll; true

    uint32_t mRefCount = 0;            // +0x04
    uint32_t mId;                      // +0x08 the music mode
    std::list<InstanceRef> mInstances; // +0x0c
    cRZCriticalSection mLock;          // +0x14

private:
    template <class Accept> bool FindClosestIf(const Vec3 &place, Instance **out, Accept accept);
    template <class Visit> void ForEach(Visit visit); // under the lock, each instance held
};
static_assert(sizeof(cTSAudioMusicManagerState) == 0x1c, "what its deleting destructor frees");
static_assert(offsetof(cTSAudioMusicManagerState, mId) == 0x08);
static_assert(offsetof(cTSAudioMusicManagerState, mInstances) == 0x0c);
static_assert(offsetof(cTSAudioMusicManagerState, mLock) == 0x14);
