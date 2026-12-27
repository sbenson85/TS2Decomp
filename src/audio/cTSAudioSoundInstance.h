#pragma once
// cTSAudioSoundInstance (lane 261222zq): one playing (or waiting) sound of the audio system. The sound manager builds one
// per request (class 0x2d8ccccc, through the audio COM director), gives it the 64-bit id of its definition and a sound
// instance id, and steps it every update; the instance creates the engine's sound object (cIGZSnd, with its 3D and effect
// faces), feeds it its data source, and computes its volume, filters and reverb from the listener, the room and the
// manager's curves. Instances in the same place can be grouped: one is the master and holds the others as children, and
// plays at their distance-weighted middle. RVAs are 1.18.0.187; docs/subsystems/audio.md.
//
// 0x1b0 bytes, /O1, two faces: +0 cITSAudioSoundInstance (vtable 0xdab620, 90 slots, iid 0x2d8ccce0) and +4 cRZUnknown
// (0xdab78c, 6 slots: the thunks to the first three, the deleting destructor 0x22f3ce, the base's last two). Its blocks
// come from its own pool (0x10cc5dc, under the lock 0x10cc5e8).
//
// Standalone shape (docs/standalone-shape.md): the factory 0x22fb09 is hooked to Create; the constructor 0x22ee5f is called
// only by it and the vtables are referenced only by the constructor and the destructor 0x22f1f3, so every instance is ours
// and the slots are in effect through it.
#include "audio/cTSAudioSoundManager.h"
#include "audio/cTSAudioSoundPlaylist.h"
#include "compgeom/CompGeom.h" // nGZCompGeom::Vec3
#include "game/owned.h"
#include "gz/PadSlots.h"
#include "gz/cGZPropertySet.h"
#include "gz/cIGZSnd.h"
#include "gz/cIGZSndFaces.h" // cIGZSndEa3d, cIGZSndEaEffects, cIGZSndStreamed
#include "gz/cRZAutoRefCount.h"
#include "rz/RZFastFixedAllocators.h"
#include "rz/cRZCriticalSection.h"
#include "rz/cRZRefCount.h"
#include "sg/cTSCameraSmoothValue.h" // cTSCameraSmoothFloat

#include <bitset>
#include <cstddef>
#include <cstdint>
#include <list>

// ---- the engine sound's other faces (cGZSndEa's; declared as far as the instance calls them) ----

// The sound's place in the world (17 slots).
class cIGZSnd3DPosition : public padslots::PadAfter<cIGZUnknown, 2> {
public:
    virtual bool SetPosition(float x, float y, float z) = 0; // 5
};
class cIGZSnd3DMinDistance : public padslots::PadAfter<cIGZSnd3DPosition, 6> {
public:
    virtual bool SetMinDistance(float distance) = 0; // 12
};
class cIGZSnd3D : public padslots::PadAfter<cIGZSnd3DMinDistance, 1> {
public:
    static constexpr uint32_t kIid = 0x306077d2;
    virtual bool SetMaxDistance(float distance) = 0; // 14
};

// Tells a function object when the sound is done (6 slots).
class cIGZSndCompletionNotification : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xe9d00a9a;
    virtual bool SetCompletionFunction(cIGZSndCompletionFunctionObject *function) = 0; // 3
};

// The sample data a sound plays (17 slots).
struct SndDataFormat {
    uint16_t mFormatTag;  // the wave formats' numbers; gz/cIGZSndFaces.h has the whole structure
    uint16_t mChannels;   // +2
    uint32_t mSampleRate; // +4: all that GetDuration (0x22f45e) reads
};
static_assert(sizeof(SndDataFormat) == 8 && offsetof(SndDataFormat, mSampleRate) == 4);
class cIGZSndSampleCount : public padslots::PadAfter<cIGZUnknown, 6> {
public:
    virtual uint32_t GetSampleCount() = 0; // 9
};
class cIGZSndDataSource : public padslots::PadAfter<cIGZSndSampleCount, 2> {
public:
    virtual const SndDataFormat *GetFormat() = 0; // 12
};

// ---- the sound instance ----

class cITSAudioSoundInstance : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x2d8ccce0;
    using Vec3 = nGZCompGeom::Vec3;
    using ChildList = std::list<cITSAudioSoundInstance *>; // not counted

    virtual void SetSoundManager(cITSAudioSoundManager *manager) = 0; // 3; eax-ignored: 0x21d312 drops it
    virtual bool Init() = 0;                                                      // 4
    virtual bool Shutdown() = 0;                                                  // 5
    virtual void SetSoundIdLow(uint32_t id) = 0;                                  // 6
    virtual void SetSoundIdHigh(uint32_t id) = 0;                                 // 7
    virtual void SetInstanceId(uint32_t id) = 0;                                  // 8
    virtual void SetMinDistance(float distance) = 0;                              // 9
    virtual void SetMaxDistance(float distance) = 0;                              // 10
    virtual void SetStartTime(uint32_t time) = 0;                                 // 11
    virtual void SetEndTime(uint32_t time) = 0;                                   // 12
    virtual void SetCategory(uint32_t category) = 0;                              // 13
    virtual void SetUserData(uint32_t data) = 0;                                  // 14
    virtual void SetExtent(float extent) = 0;                                     // 15
    virtual void SetUint32Property(uint32_t key, uint32_t value, bool quiet) = 0; // 16
    virtual void SetFloatProperty(uint32_t key, float value, bool quiet) = 0;     // 17
    virtual void SetPosition(const Vec3 *position) = 0;                           // 18
    virtual void SetDirection(const Vec3 *direction) = 0;                         // 19
    virtual void SetVolume(float volume, float fadeSeconds) = 0;                  // 20
    virtual void FadeVolumeTo(float volume, uint32_t milliseconds) = 0;           // 21
    virtual void FadeVolume(float from, float to, uint32_t milliseconds) = 0;     // 22
    virtual void SetLowPassLevel(float level) = 0;                                // 23
    virtual void SetHighPassLevel(float level) = 0;                               // 24
    virtual void SetRoom(uint32_t room, uint32_t level) = 0;                      // 25
    virtual void SetOnListenerLevel(bool onLevel) = 0;                            // 26
    virtual void SetPlaylist(cITSAudioSoundPlaylist *playlist) = 0; // 27; eax-ignored: 0x21b345 and 0x2209ca drop it
    virtual void SetDataSource(cIGZSndDataSource *source) = 0;                    // 28
    virtual void SetPitch(uint32_t pitch) = 0;                                    // 29
    virtual uint32_t GetSoundIdLow() = 0;                                         // 30
    virtual uint32_t GetSoundIdHigh() = 0;                                        // 31
    virtual uint32_t GetInstanceId() = 0;                                         // 32
    virtual uint32_t GetUserData() = 0;                                           // 33
    virtual uint32_t GetStartTime() = 0;                                          // 34
    virtual uint32_t GetEndTime() = 0;                                            // 35
    virtual uint32_t GetCategory() = 0;                                           // 36
    virtual float GetExtent() = 0;                                                // 37
    virtual uint32_t GetPlayingSoundIdLow() = 0;                                  // 38
    virtual uint32_t GetPlayingSoundIdHigh() = 0;                                 // 39
    virtual float GetMinDistance() = 0;                                           // 40
    virtual float GetMaxDistance() = 0;                                           // 41
    virtual uint32_t GetUint32Property(uint32_t key) = 0;                         // 42
    virtual float GetFloatProperty(uint32_t key) = 0;                             // 43
    virtual bool HasProperty(uint32_t key) = 0;                                   // 44
    virtual void GetPosition(Vec3 *out) = 0;                                      // 45
    virtual void GetDirection(Vec3 *out) = 0;                                     // 46
    virtual float GetVolume() = 0;                                                // 47
    virtual float GetCategoryVolume() = 0;                                        // 48
    virtual bool IsOnListenerLevel() = 0;                                         // 49
    virtual bool IsOutside() = 0;                                                 // 50
    virtual Vec3 GetOwnPosition() = 0;                                            // 51
    virtual Vec3 GetOwnDirection() = 0;                                           // 52
    virtual float GetLowPass() = 0;                                               // 53
    virtual float GetHighPass() = 0;                                              // 54
    virtual float GetDryLevel() = 0;                                              // 55
    virtual float GetWetLevel() = 0;                                              // 56
    virtual bool HasFlag(uint32_t flag) = 0;                                      // 57
    virtual void SetFlag(uint32_t flag) = 0;                                      // 58
    virtual void ClearFlag(uint32_t flag) = 0;                                    // 59
    virtual bool Play() = 0;                                                      // 60
    virtual bool Stop(bool now) = 0;                                              // 61
    virtual bool IsPlaying() = 0;                                                 // 62
    virtual uint32_t Pause(uint32_t reason, float fadeSeconds) = 0;               // 63
    virtual uint32_t Resume(uint32_t reason, float fadeSeconds) = 0;              // 64
    virtual bool IsPaused(uint32_t reason) = 0;                                   // 65
    virtual bool IsOutOfRange() = 0;                                              // 66
    virtual bool IsSilencedByGameSpeed() = 0;                                     // 67
    virtual bool SetDefinition(cIGZUnknown *definition) = 0;                      // 68
    virtual bool CreateSound(uint32_t classId) = 0;                               // 69
    virtual bool HasChildren() = 0;                                               // 70
    virtual cITSAudioSoundInstance *GetMaster() = 0;                              // 71
    virtual void SetMaster(cITSAudioSoundInstance *master) = 0;                   // 72
    virtual bool AddChild(cITSAudioSoundInstance *child) = 0;                     // 73
    virtual bool RemoveChild(cITSAudioSoundInstance *child) = 0;                  // 74
    virtual void HandOverToFirstChild() = 0;                                      // 75
    virtual void StopChildren(bool now) = 0;                                      // 76
    virtual void TakeOver(cITSAudioSoundInstance *from) = 0;                      // 77
    virtual ChildList *GetChildren() = 0;                                         // 78
    virtual cIGZSnd *GetSound() = 0;                                              // 79
    virtual cIGZPropertySetUint32 *GetDefinition() = 0;                           // 80
    virtual cIGZPropertySetUint32 *GetOwnProperties() = 0;                        // 81
    virtual cIGZSnd *GetSoundEmitter() = 0;                                       // 82
    virtual void Update(uint32_t elapsed) = 0;                                    // 83
    virtual bool SetCompletionNotify(bool notify) = 0;                            // 84
    virtual uint32_t GetTimeLeft() = 0;                                           // 85
    virtual float GetDuration() = 0;                                              // 86
    virtual void UpdatePriority(uint32_t unused) = 0;                             // 87
    virtual uint32_t GetPriority() = 0;                                           // 88
    virtual void PostStopEvent(bool now) = 0;                                     // 89
};

// The pool and the lock its operator new and delete hold around it; both built in game by XC static initialisers
// (app/StaticInitAllocators.cpp, app/StaticInitObjects.cpp).
TS2_OWNED_STATIC(rz::cRZFastAllocator<rz::pooled::cTSAudioSoundInstance>, 10cc5dc);
TS2_OWNED_STATIC(cRZCriticalSection, 10cc5e8);

class cTSAudioSoundInstance : public cITSAudioSoundInstance, public cRZUnknown {
public:
    static constexpr uint32_t kSize = 0x1b0;
    static constexpr uint32_t kPool = 0x10cc5dc;     // ts2_rva_10cc5dc's RVA, for tests
    static constexpr uint32_t kPoolLock = 0x10cc5e8; // ts2_rva_10cc5e8's RVA, for tests

    // mFlags' bits. The filter flags say which of the manager's curves the update evaluates.
    enum Flag : uint32_t {
        kVolumeSet = 0,
        kPositioned = 1,
        kFacingFilter = 2,
        kPrimaryDistanceFilter = 3,
        kSecondaryDistanceFilter = 4,
        kLowPassFilter = 5,
        kHighPassFilter = 6,
        kGroupMode = 8,
        kLooping = 9,
        kIs3D = 10,
        kDroppable = 11, // a short sound of an effect, voice or ambience: not started while its category is silent or paused
        kRoomSet = 12,
        kStarted = 13,
        kFlagCount = 14,
    };
    // Who asked for a pause; each reason has its own count.
    enum PauseReason : uint32_t {
        kPausedOutOfRange = 3,
        kPausedByGameSpeed = 4,
        kPauseReasonCount = 5,
        kPausedForAnyReason = 0xffffffff,
    };

    cTSAudioSoundInstance();                    // 0x22ee5f
    ~cTSAudioSoundInstance() noexcept override; // 0x22f1f3; +4 slot 3, the deleting destructor 0x22f3ce (thunk 0x22f3c6)
    cTSAudioSoundInstance(const cTSAudioSoundInstance &) = delete;
    cTSAudioSoundInstance &operator=(const cTSAudioSoundInstance &) = delete;

    static cTSAudioSoundInstance *__cdecl Create();        // 0x22fb09
    static void *operator new(size_t size);                // 0x22f2ea: 0x1b0 bytes from the pool under its lock
    static void operator delete(void *block, size_t size); // 0x22f357

    // cIGZUnknown (both faces; the +4 one's thunks 0x230745 / 0x22f40c / 0x2307b5)
    bool QueryInterface(uint32_t riid, void **out) override; // 0x230721
    uint32_t AddRef() override;                              // 0x22f3fe
    uint32_t Release() override;                             // 0x23078f

    // cITSAudioSoundInstance ("folded": the body is shared with other classes' accessors)
    void SetSoundManager(cITSAudioSoundManager *manager) override; // 0x230b9f; eax-ignored: 0x21d312 drops it
    bool Init() override;                                                         // 0x22fcf9
    bool Shutdown() override;                                                     // 0x231513
    void SetSoundIdLow(uint32_t id) override { mSoundIdLow = id; }                // folded 0x1fc130
    void SetSoundIdHigh(uint32_t id) override { mSoundIdHigh = id; }              // folded 0x230ec0
    void SetInstanceId(uint32_t id) override { mInstanceId = id; }                // folded 0x230b70
    void SetMinDistance(float distance) override;                                 // 0x230bd7
    void SetMaxDistance(float distance) override;                                 // 0x230bb4
    void SetStartTime(uint32_t time) override { mStartTime = time; }              // folded 0x230ed0
    void SetEndTime(uint32_t time) override { mEndTime = time; }                  // folded 0x230b00
    void SetCategory(uint32_t category) override { mCategory = category; }        // 0x230b2b
    void SetUserData(uint32_t data) override { mUserData = data; }                // 0x230ea4
    void SetExtent(float extent) override;                                        // 0x230d59
    void SetUint32Property(uint32_t key, uint32_t value, bool quiet) override;    // 0x230c6d
    void SetFloatProperty(uint32_t key, float value, bool quiet) override;        // 0x230c2a
    void SetPosition(const Vec3 *position) override;                              // 0x230bfa
    void SetDirection(const Vec3 *direction) override;                            // 0x230a62
    void SetVolume(float volume, float fadeSeconds) override;                     // 0x230f2d
    void FadeVolumeTo(float volume, uint32_t milliseconds) override;              // 0x22fa77
    void FadeVolume(float from, float to, uint32_t milliseconds) override;        // 0x22faaf
    void SetLowPassLevel(float level) override;                                   // 0x230b7a
    void SetHighPassLevel(float level) override;                                  // 0x230b38
    void SetRoom(uint32_t room, uint32_t level) override;                         // 0x230e45
    void SetOnListenerLevel(bool onLevel) override;                               // 0x230edd
    void SetPlaylist(cITSAudioSoundPlaylist *playlist) override; // 0x230b5d; eax-ignored: as slot 27
    void SetDataSource(cIGZSndDataSource *source) override;                       // 0x2309f1
    void SetPitch(uint32_t pitch) override;                                       // 0x230e81
    uint32_t GetSoundIdLow() override { return mSoundIdLow; }                     // folded 0x1dff70
    uint32_t GetSoundIdHigh() override { return mSoundIdHigh; }                   // folded 0x229b60
    uint32_t GetInstanceId() override { return mInstanceId; }                     // folded 0x230120
    uint32_t GetUserData() override { return mUserData; }                         // folded 0x2309ea
    uint32_t GetStartTime() override { return mStartTime; }                       // folded 0x231570
    uint32_t GetEndTime() override { return mEndTime; }                           // folded 0x22fa70
    uint32_t GetCategory() override { return mCategory; }                         // folded 0x2112e7
    float GetExtent() override { return mExtent; }                                // 0x2309a7
    uint32_t GetPlayingSoundIdLow() override;                                     // 0x2309cc
    uint32_t GetPlayingSoundIdHigh() override;                                    // 0x2309ae
    float GetMinDistance() override { return mMinDistance; }                      // 0x230141
    float GetMaxDistance() override { return mMaxDistance; }                      // folded 0x23013a
    uint32_t GetUint32Property(uint32_t key) override;                            // 0x2306bd
    float GetFloatProperty(uint32_t key) override;                                // 0x23064d
    bool HasProperty(uint32_t key) override;                                      // 0x22fcb4
    void GetPosition(Vec3 *out) override;                                         // 0x22fc66
    void GetDirection(Vec3 *out) override;                                        // 0x22fb44
    float GetVolume() override { return mVolume; }                                // folded 0x22fcb0
    float GetCategoryVolume() override;                                           // 0x22fc4b
    bool IsOnListenerLevel() override { return mOnListenerLevel; }                // 0x232dca
    bool IsOutside() override;                                                    // 0x230148
    Vec3 GetOwnPosition() override { return mPosition; }                          // 0x230775
    Vec3 GetOwnDirection() override { return mDirection; }                        // 0x23074d
    float GetLowPass() override { return mLowPass; }                              // 0x23076e
    float GetHighPass() override { return mHighPass; }                            // 0x230767
    float GetDryLevel() override { return mDryLevel.mCurrent; }                   // 0x230760
    float GetWetLevel() override { return mWetLevel.mCurrent; }                   // 0x230788
    bool HasFlag(uint32_t flag) override { return mFlags.test(flag); }            // 0x22fb01
    void SetFlag(uint32_t flag) override { mFlags.set(flag); }                    // 0x230b0d
    void ClearFlag(uint32_t flag) override { mFlags.reset(flag); }                // 0x22f456
    bool Play() override;                                                         // 0x230282
    bool Stop(bool now) override;                                                 // 0x231577
    bool IsPlaying() override;                                                    // 0x230124
    uint32_t Pause(uint32_t reason, float fadeSeconds) override;                  // 0x230154
    uint32_t Resume(uint32_t reason, float fadeSeconds) override;                 // 0x23089f
    bool IsPaused(uint32_t reason) override;                                      // 0x230265
    bool IsOutOfRange() override;                                                 // 0x231371
    bool IsSilencedByGameSpeed() override;                                        // 0x2314d1
    bool SetDefinition(cIGZUnknown *definition) override;                         // 0x22f5fa
    bool CreateSound(uint32_t classId) override;                                  // 0x22f765
    bool HasChildren() override { return !mChildren.empty(); }                    // 0x22fcee
    cITSAudioSoundInstance *GetMaster() override { return mMaster; }              // folded 0x230133
    void SetMaster(cITSAudioSoundInstance *master) override { mMaster = master; } // 0x230ba7
    bool AddChild(cITSAudioSoundInstance *child) override;                        // 0x22f414
    bool RemoveChild(cITSAudioSoundInstance *child) override;                     // 0x2307bd
    void HandOverToFirstChild() override;                                         // 0x2316bb
    void StopChildren(bool now) override;                                         // 0x2315f8
    void TakeOver(cITSAudioSoundInstance *from) override;                         // 0x22f520
    ChildList *GetChildren() override { return &mChildren; }                      // 0x231566
    cIGZSnd *GetSound() override { return mSound.Get(); }                         // folded 0x1694c0
    cIGZPropertySetUint32 *GetDefinition() override { return mDefinition.Get(); }       // folded 0x145520
    cIGZPropertySetUint32 *GetOwnProperties() override { return mOwnProperties.Get(); } // folded 0x169f60
    cIGZSnd *GetSoundEmitter() override { return mSound.Get(); }                  // folded 0x1694c0
    void Update(uint32_t elapsed) override;                                       // 0x231744
    bool SetCompletionNotify(bool notify) override;                               // 0x22f941
    uint32_t GetTimeLeft() override;                                              // 0x23167b
    float GetDuration() override;                                                 // 0x22f45e
    void UpdatePriority(uint32_t unused) override;                                // 0x232d28
    uint32_t GetPriority() override { return mPriority; }                         // folded 0x22fca0
    void PostStopEvent(bool now) override;                                        // 0x230800

private:
    friend struct cTSAudioSoundInstanceLayout;

    uint64_t GetSoundId() { return static_cast<uint64_t>(GetSoundIdHigh()) << 32 | GetSoundIdLow(); }
    const char *GetSoundName();        // the manager's name for the definition
    const char *GetPlayingSoundName(); // and for the sound that plays (a hit list's pick)
    float GetVolumeFactor(uint32_t key);
    void ReadDefinition();
    void QuerySoundFaces();
    void ApplyDistances();
    bool StartSound(uint32_t failureLine);
    void LogPlaying(uint32_t line);

    float ComputeVolume();                        // 0x22fb76
    bool CreateDefaultSound();                    // 0x23110e
    bool PrepareDataSource();                     // 0x230fc3
    void SetGroupMode(bool on);                   // 0x230db4
    float GetDistanceAttenuation(float distance); // inlined in 0x231744 (twice) and 0x232715
    // 0x232715 (ret 0x10: the original also passes the listener's secondary point, second, and does not use it)
    void BlendGroup(const Vec3 &primary, const Vec3 &cameraPosition, const Vec3 &cameraForward);

    // The update's steps, in order (all inlined in 0x231744).
    void MeasureDistances();
    void MeasureFacing();
    void StepListenerLevel(uint32_t elapsed);
    void EvaluateFilters();
    void StepReverb(uint32_t elapsed);
    void StepStartDelay(uint32_t elapsed);
    void UpdatePlaying();
    void PlaceSound();
    void ApplyFilters();
    void ApplyReverb();
    void ApplyGameSpeed();
    void UpdatePauses();
    float GetFadeOutSeconds();
    void StepPauseFade(uint32_t elapsed);

    // +8 is cRZUnknown's count (stepped atomically here).
    std::bitset<kFlagCount> mFlags;                         // +0x0c
    uint32_t mPauseCount = 0;                               // +0x10: every reason's together
    int8_t mPauseCounts[kPauseReasonCount] = {};            // +0x14
    AudioRamp mVolumeFade = {1.0f, 1.0f, 0.0f};             // +0x1c
    AudioRamp mPauseFade = {1.0f, 1.0f, 0.0f};              // +0x28
    cRZAutoRefCount<cITSAudioSoundManager> mManager;        // +0x34
    cRZAutoRefCount<cIGZSnd> mSound;                        // +0x38
    cRZAutoRefCount<cIGZSnd3D> mSound3D;                    // +0x3c: the sound's faces, for a 3D sound
    cRZAutoRefCount<cIGZSndEa3d> mSoundExtent;              // +0x40
    cRZAutoRefCount<cIGZSndEaEffects> mSoundEffects;        // +0x44
    cRZAutoRefCount<cIGZPropertySetUint32> mDefinition;     // +0x48
    cRZAutoRefCount<cIGZPropertySetUint32> mOwnProperties;  // +0x4c: looked in before the definition
    cRZAutoRefCount<cITSAudioSoundPlaylist> mPlaylist; // +0x50
    cRZAutoRefCount<cIGZSndDataSource> mDataSource;         // +0x54
    uint32_t mSoundIdLow = 0;                               // +0x58
    // DEVIATION(init): 0x22ee5f leaves +0x5c, +0xa8, +0xdc, +0xe0 and +0xfc as the pool block was (+0xa8 is read by
    // UpdatePriority 0x232d28 before the first Update sets it).
    uint32_t mSoundIdHigh = 0;                              // +0x5c
    uint32_t mInstanceId = 0;                               // +0x60
    uint32_t mPriority = 0xffffffff;                        // +0x64
    float mVolume = 0.0f;                                   // +0x68
    float mDefinitionVolume = 1.0f;                         // +0x6c
    Vec3 mPosition{};                                       // +0x70
    Vec3 mDirection{};                                      // +0x7c
    uint32_t mStartTime = 0;                                // +0x88
    uint32_t mEndTime = 0;                                  // +0x8c
    float mMinDistance = 2.0f;                              // +0x90
    float mMaxDistance = 64.0f;                             // +0x94
    uint32_t mPauseFadeLeft = 0;                            // +0x98: milliseconds until the sound itself pauses
    uint32_t mStartDelay = 0;                               // +0x9c: milliseconds until the sound starts
    float mPauseVolume = 0.0f;                              // +0xa0: always 0; Pause and Resume log it ("pausevol")
    float mGroupAttenuation = 1.0f;                         // +0xa4
    float mDistanceAttenuation = 0.0f;                      // +0xa8: from the primary point (the priority's)
    float mListenerAttenuation = 1.0f;                      // +0xac: from the secondary point (the volume's)
    float mPrimaryDistance = 0.0f;                          // +0xb0
    float mSecondaryDistance = 0.0f;                        // +0xb4
    float mFacing = 1.0f;                                   // +0xb8: 1 turned towards the camera, 0 away from it
    Vec3 mGroupPosition{};                                  // +0xbc: what BlendGroup makes of the group
    Vec3 mGroupDirection{};                                 // +0xc8
    float mGroupLowPass = 65535.0f;                         // +0xd4
    float mGroupHighPass = 0.0f;                            // +0xd8
    float mGroupDryLevel = 0.0f;                            // +0xdc
    float mGroupWetLevel = 0.0f;                            // +0xe0
    float mLowPass = 65535.0f;                              // +0xe4
    float mUnusedE8 = 65535.0f;                             // +0xe8, as +0xf4: the constructor's; no method uses it
    float mAppliedLowPass = 65535.0f;                       // +0xec
    float mHighPass = 0.0f;                                 // +0xf0
    float mUnusedF4 = 0.0f;                                 // +0xf4
    float mAppliedHighPass = 0.0f;                          // +0xf8
    float mExtent = 0.0f;                                   // +0xfc
    uint32_t mBasePriority = 100;                           // +0x100
    ChildList mChildren;                                    // +0x104
    cITSAudioSoundInstance *mMaster = nullptr;              // +0x10c: not counted
    float mExtentBeforeGroup = 1.0f;                        // +0x110
    uint32_t mCategory = 0;                                 // +0x114
    uint32_t mUserData = 0;                                 // +0x118: sent back in the load failure's message
    float mLowPassLevel = 1.0f;                             // +0x11c: the curves' arguments, 0 .. 1
    float mHighPassLevel = 0.0f;                            // +0x120
    uint32_t mRoom = 0;                                     // +0x124
    float mRoomScale = 1.0f;                                // +0x128: the ambience system's for the room
    uint32_t mRoomLevel = 0;                                // +0x12c: only stored
    cTSCameraSmoothFloat mLevelLowPass;                     // +0x130: for a sound off the listener's level
    cTSCameraSmoothFloat mLevelVolume;                      // +0x14c
    cTSCameraSmoothFloat mDryLevel;                         // +0x168
    cTSCameraSmoothFloat mWetLevel;                         // +0x184
    float mAppliedDryLevel = 1.0f;                          // +0x1a0
    float mAppliedWetLevel = 0.0f;                          // +0x1a4
    bool mOnListenerLevel = true;                           // +0x1a8
    float mGameSpeedVolume = 1.0f;                          // +0x1ac
};
static_assert(sizeof(cTSAudioSoundInstance) == cTSAudioSoundInstance::kSize);

// The layout's checks (the members are private).
struct cTSAudioSoundInstanceLayout {
    using T = cTSAudioSoundInstance;
    static_assert(offsetof(T, mFlags) == 0x0c && offsetof(T, mPauseCounts) == 0x14 && offsetof(T, mVolumeFade) == 0x1c);
    static_assert(offsetof(T, mManager) == 0x34 && offsetof(T, mSound) == 0x38 && offsetof(T, mDataSource) == 0x54);
    static_assert(offsetof(T, mSoundIdLow) == 0x58 && offsetof(T, mPosition) == 0x70 && offsetof(T, mStartTime) == 0x88);
    static_assert(offsetof(T, mStartDelay) == 0x9c && offsetof(T, mGroupAttenuation) == 0xa4 && offsetof(T, mFacing) == 0xb8);
    static_assert(offsetof(T, mGroupPosition) == 0xbc && offsetof(T, mGroupLowPass) == 0xd4 && offsetof(T, mLowPass) == 0xe4);
    static_assert(offsetof(T, mHighPass) == 0xf0 && offsetof(T, mExtent) == 0xfc && offsetof(T, mBasePriority) == 0x100);
    static_assert(offsetof(T, mChildren) == 0x104 && offsetof(T, mMaster) == 0x10c && offsetof(T, mCategory) == 0x114);
    static_assert(offsetof(T, mRoom) == 0x124 && offsetof(T, mLevelLowPass) == 0x130 && offsetof(T, mLevelVolume) == 0x14c);
    static_assert(offsetof(T, mDryLevel) == 0x168 && offsetof(T, mWetLevel) == 0x184 && offsetof(T, mAppliedDryLevel) == 0x1a0);
    static_assert(offsetof(T, mOnListenerLevel) == 0x1a8 && offsetof(T, mGameSpeedVolume) == 0x1ac);
};
