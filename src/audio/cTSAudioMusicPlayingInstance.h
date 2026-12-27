#pragma once
// cTSAudioMusicPlayingInstance (lane 261224b): one piece of music playing: a playlist handed to the sound manager as a sound
// instance, for the interface (no object) or for a stereo or radio in the lot, which has a place, a room and a level. The
// music states own them. RVAs are 1.18.0.187; docs/subsystems/audio.md.
//
// 0xac bytes, /O1, two faces: +0 cRZUnknown (vtable 0xdac9dc) and +8 cIGZSndEventHandler (0xdac9f8), told by the sound
// renderer when its sound ends. Standalone shape: the constructor 0x238d24 is called only by cTSAudioMusicManager::StartMusic
// and the vtables are referenced only by it and the destructor, so every instance is ours.
#include "audio/AudioInterfaces.h" // cIGZSndEventHandler
#include "audio/cTSAudioSoundPlaylist.h"
#include "compgeom/CompGeom.h" // nGZCompGeom::Vec3
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZRefCount.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>

class cTSAudioMusicPlayingInstance : public cRZUnknown, public cIGZSndEventHandler {
public:
    static constexpr uint32_t kVTable = 0xdac9dc;        // +0
    static constexpr uint32_t kHandlerVTable = 0xdac9f8; // +8
    static constexpr uint32_t kHandlerIid = 0xbb523bb2;  // cIGZSndEventHandler
    using Vec3 = nGZCompGeom::Vec3;

    cTSAudioMusicPlayingInstance(uint64_t soundId, uint32_t objectId); // 0x238d24
    ~cTSAudioMusicPlayingInstance() noexcept override;                // 0x238e00; deleting 0x238e60

    bool QueryInterface(uint32_t riid, void **out) override; // 0x239105; +8 thunk 0x239130
    uint32_t AddRef() override;                              // folded cRZUnknown's
    uint32_t Release() override;
    bool HandleEvent(cIGZUnknown *event) override; // 0x238e82: always false

    bool Init();     // 0x238ec4: the settings read, this told of the renderer's events; true
    bool Shutdown(); // 0x239b65: true

    bool Play();                 // 0x238fa9: false when it plays already or there is nothing to play
    void Stop(bool now);         // 0x239bae
    void Restart();              // 0x239555: from the playlist's next sound; stays paused when it is
    void Pause(float seconds);   // 0x238f17: fading out over the time given, 0 for the settings' time
    void Resume(float seconds);  // 0x2395d0
    void Update(uint32_t ticks); // 0x239c38: starts the next sound early, to fade across
    bool IsPlaying() const { return mPlaying && !mPaused; } // 0x238eef

    void SetPlaylist(cITSAudioSoundPlaylist *playlist) { mPlaylist.Assign(playlist); } // folded 0x239787
    void SetName(const cRZString &name) { mName.mString = name.mString; }              // 0x23978f
    void SetPlaced(bool placed) { mPlaced = placed; }                                  // 0x23974d
    void SetCategory(uint32_t category) { mCategory = category; }                      // folded 0x239850
    void SetRoom(uint32_t room) { mRoom = room; }                                      // folded 0x239840
    void SetLevel(int32_t level) { mLevel = level; }                                   // folded 0x239740
    void SetPosition(const Vec3 &position);                                            // 0x2397a2
    void SetDirection(const Vec3 &direction);                                          // 0x239677
    void SetVolume(float volume);                                                      // 0x23985a
    void SetLowPass(uint32_t level);                                                   // 0x239757
    void SetHighPass(uint32_t level);                                                  // 0x239707

    uint32_t GetObjectId() const { return mObjectId; }     // folded 0x147800
    uint32_t GetInstanceId() const { return mInstanceId; } // folded 0x1674c0
    uint32_t GetRoom() const { return mRoom; }             // folded 0x239670
    int32_t GetLevel() const { return mLevel; }            // folded 0x238f10
    const Vec3 &GetPosition() const { return mPosition; }  // folded 0x158f90
    const cRZString &GetName() const { return mName; }     // folded 0x238ec0

    __declspec(noinline) bool LoadSettings();   // 0x239138: false without the settings
    __declspec(noinline) bool PrepareSound();   // 0x2398d5: a new sound instance with the playlist; true

    // The sound manager's categories (its slot 26).
    enum Category : uint32_t { kObjectMusic = 3, kInterfaceMusic = 4 };

    uint32_t mUnused0C = 0;                       // +0x0c: the constructor's zero; no method of the class uses it
    bool mPlaying = false;                        // +0x10
    cRZAutoRefCount<cITSAudioSoundPlaylist> mPlaylist; // +0x14
    // DEVIATION(init): <0x238d24> the original leaves both as the memory was; the music of the interface, which has no place,
    // is compared by its position when a wall speaker looks for the nearest music.
    Vec3 mPosition = {};                          // +0x18
    Vec3 mDirection = {};                         // +0x24
    float mVolume = 1.0f;                         // +0x30
    uint32_t mObjectId;                           // +0x34 0 for the interface's music
    uint32_t mSoundIdLow;                         // +0x38
    uint32_t mSoundIdHigh;                        // +0x3c
    uint32_t mInstanceId = 0;                     // +0x40 the sound manager's
    uint32_t mElapsed = 0;                        // +0x44 of the sound that plays, in ticks
    uint32_t mDuration = 0;                       // +0x48 in milliseconds
    bool mRestarted = false;                      // +0x4c whether the sound follows another one
    bool mPlaced = false;                         // +0x4d whether it plays at mPosition
    uint32_t mLowPass = 0xffff;                   // +0x50
    uint32_t mHighPass = 0;                       // +0x54
    cRZString mName;                              // +0x58 the music's type, for the log
    bool mPaused = false;                         // +0x78
    uint32_t mCategory = kInterfaceMusic;         // +0x7c
    uint32_t mRoom = 0;                           // +0x80
    int32_t mLevel = 0;                           // +0x84
    // The settings (LoadSettings); fades in milliseconds.
    uint32_t mFadeIn = 0;                         // +0x88 read, not used
    uint32_t mCrossfade = 0;                      // +0x8c
    uint32_t mFadeOut = 0;                        // +0x90
    uint32_t mPriority = 0x80;                    // +0x94
    uint32_t mShortFade = 0;                      // +0x98
    float mDefaultVolume = 1.0f;                  // +0x9c read, not used
    float mPauseFade = 0.0f;                      // +0xa0 in seconds
    float mMinDistance = 1.0f;                    // +0xa4
    float mMaxDistance = 64.0f;                   // +0xa8
};
static_assert(sizeof(cTSAudioMusicPlayingInstance) == 0xac, "what its deleting destructor frees");
static_assert(offsetof(cTSAudioMusicPlayingInstance, mPlaylist) == 0x14);
static_assert(offsetof(cTSAudioMusicPlayingInstance, mObjectId) == 0x34);
static_assert(offsetof(cTSAudioMusicPlayingInstance, mInstanceId) == 0x40);
static_assert(offsetof(cTSAudioMusicPlayingInstance, mRestarted) == 0x4c);
static_assert(offsetof(cTSAudioMusicPlayingInstance, mName) == 0x58);
static_assert(offsetof(cTSAudioMusicPlayingInstance, mPaused) == 0x78);
static_assert(offsetof(cTSAudioMusicPlayingInstance, mFadeIn) == 0x88);
static_assert(offsetof(cTSAudioMusicPlayingInstance, mMaxDistance) == 0xa8);
