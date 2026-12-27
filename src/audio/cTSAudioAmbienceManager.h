#pragma once
// cTSAudioAmbienceManager: the ambience sound service (service id 0xabb90bd5, priority 0, interface 0x8bb90bcc).
// 0x2c bytes, /O1 (the module is built for size).
//
// It keeps the ambient sounds it has loaded (a map by instance id, +0x24): each is a framework object of class
// 0x3c1cf59e (cFreshPlayer, interface cIFreshPlayer 0xdc1cf595) loaded from the resource key {0x2026960b, group, instance, high}.
// Its slots 5-16 are thread proxies, as cTSAudioSoundManager's: on the sound renderer's thread (+0x14; the renderer's slot 51
// is its thread id) they run the request's worker at once; on any other thread they build a cTSAudioEvent carrying the arguments
// and hand it over (slots 5-7: the renderer's DispatchEvent, which answers; slots 8-16: the sound manager's PostEvent), and the
// renderer gives the event back to HandleEvent (the +8 face) on its thread, which runs the same worker. The +0xc face
// (cIExternalSoundSystem) forwards to the sound manager.
//
// Faces (RTTI order): +0 cITSAudioAmbienceManager (vtable 0xdaa870, 18 slots), +4 cIGZSystemService (0xdaa8bc), +8
// cIGZSndEventHandler (0xdaa8f4), +0xc cIExternalSoundSystem (0xdaa908, 10 slots).
//
// Standalone shape (docs/standalone-shape.md): the factory 0x22784f (the audio COM director registers it) is hooked to
// Create; the constructor 0x2274a2 is called only by it, and the vtables are referenced only by the constructor and the
// destructor 0x22755d (reached only through the deleting destructor 0x22767e), so every manager carries ours: the slots,
// their adjustor thunks and the workers are ours in effect through those callers.
#include "audio/AudioInterfaces.h"         // cIGZSndEventHandler
#include "audio/cIFresh.h"
#include "audio/cTSAudioResourceManager.h" // AudioRef
#include "gz/cIGZSystemService.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"

#include <cstddef>
#include <cstdint>
#include <map>

class cITSAudioEvent;

// cITSAudioAmbienceManager (iid 0x8bb90bcc). Slots 3 and 4 are also cIGZSystemService's Init / Shutdown (the +4 face's
// slots 8 / 9 are the thunks 0x2278f8 / 0x228448). A sound is named by its instance id and a second word (`high`, the
// resource key's fourth word); the map is keyed by the instance alone.
class cITSAudioAmbienceManager : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x8bb90bcc;
    virtual bool Init() = 0;                                                                   // 3 (0x227887)
    virtual bool Shutdown() = 0;                                                               // 4 (0x2283ff)
    virtual bool LoadSound(uint32_t group, uint32_t instance, uint32_t high) = 0;              // 5 (0x2279f4)
    virtual bool IsSoundLoaded(uint32_t instance, uint32_t high) = 0;                          // 6 (0x227900)
    virtual bool UnloadSound(uint32_t instance, uint32_t high) = 0;                            // 7 (0x2286e6)
    virtual bool Play(uint32_t instance, uint32_t high, bool relative) = 0;                    // 8 (0x227ad8)
    virtual bool StopSound(uint32_t instance, uint32_t high) = 0;                              // 9 (0x228564)
    virtual void SetColumnSlider(uint32_t instance, uint32_t high, float percent) = 0;         // 10 (0x228224)
    virtual void SetRowSlider(uint32_t instance, uint32_t high, float percent) = 0;            // 11 (0x228310)
    virtual void SetVolume(uint32_t instance, uint32_t high, float volume) = 0;                // 12 (0x228066): 1 is full
    virtual void SetGridPoints(uint32_t instance, uint32_t high, const float *points, uint32_t count) = 0; // 13 (0x227f5d)
    virtual void SetDistances(uint32_t instance, uint32_t high, float minimum, float maximum) = 0; // 14 (0x227e4b)
    virtual void SetSoundManagerParam48(uint32_t instance, uint32_t high, float value) = 0;    // 15 (0x227d5c): sound manager 48
    virtual void SetSoundManagerParam49(uint32_t instance, uint32_t high, float value) = 0;    // 16 (0x227c6d): sound manager 49
    virtual ~cITSAudioAmbienceManager() = default;                                             // 17: deleting destructor 0x22767e
};

// One loaded sound (the map's value): the names it was loaded under, the sound object, and the last values slots 15 / 16
// gave it.
struct AmbientSound {
    uint32_t instance = 0;                       // +0
    uint32_t high = 0;                           // +4
    cRZAutoRefCount<fresh::cIFreshPlayer> sound; // +8
    float param48 = 0;                           // +0xc slot 15's value
    float param49 = 0;                           // +0x10 slot 16's value
};
static_assert(sizeof(AmbientSound) == 0x14);
// MSVC 14.40 std::map as in the game: node 0x28 (links, colour / nil bytes, the key at +0x10, the value at +0x14).
using AmbientSoundMap = std::map<uint32_t, AmbientSound>;
static_assert(sizeof(AmbientSoundMap) == 8);

class cTSAudioAmbienceManager : public cITSAudioAmbienceManager,
                                public cIGZSystemService,
                                public cIGZSndEventHandler,
                                public fresh::cIExternalSoundSystem {
public:
    static constexpr uint32_t kSize = 0x2c;
    static constexpr uint32_t kServiceId = 0xabb90bd5;
    static constexpr uint32_t kHandlerIid = 0xbb523bb2; // cIGZSndEventHandler

    cTSAudioAmbienceManager();                    // 0x2274a2
    ~cTSAudioAmbienceManager() noexcept override; // 0x22755d; deleting 0x22767e
    cTSAudioAmbienceManager(const cTSAudioAmbienceManager &) = delete;
    cTSAudioAmbienceManager &operator=(const cTSAudioAmbienceManager &) = delete;

    static cTSAudioAmbienceManager *__cdecl Create(); // 0x22784f: new 0x2c, the constructor

    // ---- cIGZUnknown (every face) ----
    bool QueryInterface(uint32_t riid, void **out) override; // 0x227bbe; thunks 0x227c1c / 0x227c24 / 0x227c2c
    uint32_t AddRef() override;                              // 0x22769d; thunks 0x2276ab / 0x2276b3 / 0x2276bb
    uint32_t Release() override;                             // 0x227c34; thunks 0x227c55 / 0x227c5d / 0x227c65

    // ---- cITSAudioAmbienceManager / cIGZSystemService ----
    bool Init() override;
    bool Shutdown() override;
    bool LoadSound(uint32_t group, uint32_t instance, uint32_t high) override;
    bool IsSoundLoaded(uint32_t instance, uint32_t high) override;
    bool UnloadSound(uint32_t instance, uint32_t high) override;
    bool Play(uint32_t instance, uint32_t high, bool relative) override;
    bool StopSound(uint32_t instance, uint32_t high) override;
    void SetColumnSlider(uint32_t instance, uint32_t high, float percent) override;
    void SetRowSlider(uint32_t instance, uint32_t high, float percent) override;
    void SetVolume(uint32_t instance, uint32_t high, float volume) override;
    void SetGridPoints(uint32_t instance, uint32_t high, const float *points, uint32_t count) override;
    void SetDistances(uint32_t instance, uint32_t high, float minimum, float maximum) override;
    void SetSoundManagerParam48(uint32_t instance, uint32_t high, float value) override;
    void SetSoundManagerParam49(uint32_t instance, uint32_t high, float value) override;

    // cIGZSystemService (+4): the accessors are folded bodies (0x149d00, 0x20daf0, 0x148ba0, 0x2279f0, 0x2281f0, 0x148260)
    uint32_t GetServiceID() override { return mServiceId; }
    void SetServiceID(uint32_t id) override { mServiceId = id; }
    int32_t GetServicePriority() override { return mPriority; }
    bool IsServiceRunning() override { return mRunning; }
    void SetServiceRunning(bool running) override { mRunning = running; }
    bool OnTick(uint32_t) override { return true; }
    bool OnIdle(uint32_t) override { return true; }
    int32_t GetServiceTickPriority() override { return mPriority; }

    // ---- cIGZSndEventHandler (+8) ----
    bool HandleEvent(cIGZUnknown *event) override; // 0x2276c3

    // ---- cIExternalSoundSystem (+0xc): the sound manager plays the players' cells, each under its address as the id ----
    bool StartSound(void *owner, const char *name, uint64_t id, cFreshCell *cell, bool relative, bool looping,
                    float fadeInTime) override;                                                   // 0x228450
    bool StopSound(void *owner, cFreshCell *cell, float fadeOutTime) override;                    // 0x228633
    bool SetSoundPosition(void *owner, cFreshCell *cell, float x, float y, float z) override;     // 0x2281aa
    bool SetSoundVolume(void *owner, cFreshCell *cell, float volume) override;                    // 0x2281fa
    bool SetSoundPitch(void *owner, cFreshCell *cell, float ratio) override;                      // 0x228186
    bool SetSoundDistances(void *owner, cFreshCell *cell, float minimum, float maximum) override; // 0x228155
    bool IsSoundPlaying(void *owner, cFreshCell *cell) override;                                  // 0x2279cf

    // ---- the workers (non-virtual, __thiscall on the primary face): what the slots run on the renderer's thread ----
    bool FindSound(uint32_t instance, uint32_t high, void **out);                         // 0x22887c
    bool DoLoad(uint32_t group, uint32_t instance, uint32_t high);                        // 0x228bfe
    bool DoIsLoaded(uint32_t instance, uint32_t high);                                    // 0x228bb5
    bool DoUnload(uint32_t instance, uint32_t high);                                      // 0x2290d3
    bool DoPlay(uint32_t instance, uint32_t high, bool relative);                         // 0x228cc0
    bool DoStop(uint32_t instance, uint32_t high);                                        // 0x229039
    void DoSetColumnSlider(uint32_t instance, uint32_t high, float percent);              // 0x228f77
    void DoSetRowSlider(uint32_t instance, uint32_t high, float percent);                 // 0x228fd8
    void DoSetVolume(uint32_t instance, uint32_t high, float volume);                     // 0x228f16
    void DoSetGridPoints(uint32_t instance, uint32_t high, const float *points, uint32_t count); // 0x228e3d
    void DoSetDistances(uint32_t instance, uint32_t high, float minimum, float maximum);  // 0x228dd2
    void DoSetSoundManagerParam48(uint32_t instance, uint32_t high, float value);         // 0x228d86
    void DoSetSoundManagerParam49(uint32_t instance, uint32_t high, float value);         // 0x228d3a
    bool AddSound(uint32_t instance, uint32_t high, fresh::cIFreshPlayer *sound);         // 0x2287b5
    void DoUnloadAll();                                                                   // 0x22909b
    void UnloadAll();                                                                     // 0x22864a

    // The event handlers HandleEvent dispatches to (ret 4: the event, queried for cITSAudioEvent).
    bool OnLoadEvent(cITSAudioEvent *event);                  // 0x2288de (0xabbd0bca)
    bool OnIsLoadedEvent(cITSAudioEvent *event);              // 0x2288b0 (0x2bbd0bd1)
    bool OnUnloadEvent(cITSAudioEvent *event);                // 0x228b87 (0xebbd0bd6)
    bool OnPlayEvent(cITSAudioEvent *event);                  // 0x228919 (0x8bbd0bdc)
    bool OnStopEvent(cITSAudioEvent *event);                  // 0x228b51 (0x8bbd0be1)
    void OnColumnSliderEvent(cITSAudioEvent *event);          // 0x228ad5 (0xcbbd0be6)
    void OnRowSliderEvent(cITSAudioEvent *event);             // 0x228b13 (0x6bbd0bee)
    void OnVolumeEvent(cITSAudioEvent *event);                // 0x2289d8 (0x6bbd0c0b)
    void OnGridPointsEvent(cITSAudioEvent *event);            // 0x228a64 (0xec487275)
    void OnDistancesEvent(cITSAudioEvent *event);             // 0x228a16 (0x4c4887ad)
    void OnSoundManagerParam48Event(cITSAudioEvent *event);   // 0x22899a (0x8c5b5545)
    void OnSoundManagerParam49Event(cITSAudioEvent *event);   // 0x22895c (0xac5b5550)
    void OnUnloadAllEvent(cITSAudioEvent *event);             // 0x228b7f (0x8bc2894d)

    bool OnRendererThread();               // the renderer's GetTimerThreadId against the current thread
    cITSAudioEvent *NewEvent(uint32_t id); // a counted cTSAudioEvent
    void PostEvent(cITSAudioEvent *event); // the sound manager's PostEvent, then released

    cIGZSystemService *Service() { return this; }
    cIGZSndEventHandler *Handler() { return this; }
    fresh::cIExternalSoundSystem *External() { return this; }

    // +0x00 .. +0x0f: the four faces
    volatile int32_t mRefs = 0;       // 0x10
    AudioRef mRenderer;               // 0x14 the sound renderer (service 0x23cecba0, iid 0x106077d2), held from Init to Shutdown
    uint32_t mServiceId = kServiceId; // 0x18
    int32_t mPriority = 0;            // 0x1c (also the tick priority)
    bool mRunning = false;            // 0x20 (stored only by SetServiceRunning; the constructor zeroes it)
    uint8_t mUnidentified21 = 0;      // 0x21 zeroed by the constructor, never read
    uint8_t mUnidentified22[2];       // 0x22 never written
    AmbientSoundMap mSounds;          // 0x24 by instance
};

static_assert(sizeof(cTSAudioAmbienceManager) == cTSAudioAmbienceManager::kSize, "cTSAudioAmbienceManager size");
static_assert(offsetof(cTSAudioAmbienceManager, mRefs) == 0x10, "mRefs");
static_assert(offsetof(cTSAudioAmbienceManager, mRenderer) == 0x14, "mRenderer");
static_assert(offsetof(cTSAudioAmbienceManager, mServiceId) == 0x18, "mServiceId");
static_assert(offsetof(cTSAudioAmbienceManager, mPriority) == 0x1c, "mPriority");
static_assert(offsetof(cTSAudioAmbienceManager, mRunning) == 0x20, "mRunning");
static_assert(offsetof(cTSAudioAmbienceManager, mSounds) == 0x24, "mSounds");

// The hooks' entry points.
struct cTSAudioAmbienceManagerAdapters {
    static cTSAudioAmbienceManager *__fastcall Construct(void *memory, void *edx); // 0x2274a2 (tests; not hooked)
};
