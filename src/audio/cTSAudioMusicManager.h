#pragma once
// cTSAudioMusicManager (lanes KI, 261224b): the audio director's music service (factory 0x214c96, service id 0x4bb90be0,
// priority -0x2dc6c0, interface 0xabb90bdb). 0xe4 bytes, /O1 (the module is built for size). docs/subsystems/audio.md.
//
// Music belongs to a state (cTSAudioMusicManagerState): one per music mode, built by Init (neighborhood, Create-a-Sim, live,
// build, buy). The current state takes what is started; the playing state is the one heard (they differ while the lot
// loads). What can be played are the stations: the music categories (a cTSAudioMusicDirectory each, from the "music
// categories" property set and the ini file) and the player's own (cTSAudioCustomPlaylistManager). A type of music names a
// playlist: a station of several categories, or a custom one.
//
// The slots that start and stop music are thread proxies, as in the ambience manager: on the sound system's timer thread they
// do the work at once, else they send a cTSAudioEvent, which the sound system gives back to HandleEvent (the +4 face) on its
// thread.
//
// Faces (RTTI order): +0 cITSAudioMusicManager (vtable 0xda8978, 22 slots), +4 cIGZSndEventHandler (0xda89d4), +8
// cIGZSndUpdateTarget (0xda89e8), +0xc cIGZMessageTarget2 (0xda89fc), +0x10 cRZSystemService / cIGZSystemService
// (0xda8a10), +0x14 cRZUnknownMT (0xda8a48; its slot 3 is the deleting destructor thunk 0x214505).
//
// Standalone shape (docs/standalone-shape.md): the factory 0x214c96 (the audio COM director registers it) is hooked to
// Create; the constructor 0x214020 is called only by it, and the vtables are referenced only by the constructor and the
// destructor 0x21436e (reached only through the deleting destructor 0x2145ae and its +0x14 thunk 0x214505), so every
// manager is ours: the slots, their adjustor thunks and the workers they call are ours in effect through those callers.
#include "audio/AudioInterfaces.h" // cIGZSndEventHandler, cIGZSndUpdateTarget
#include "audio/cTSAudioCustomPlaylistManager.h"
#include "audio/cTSAudioMusicCommon.h"
#include "audio/cTSAudioMusicDirectory.h"
#include "audio/cTSAudioMusicManagerState.h"
#include "audio/cTSAudioSoundPlaylist.h"
#include "gz/cGZSndMgr.h"
#include "gz/cGZSndSys.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZSnd.h"
#include "gz/cIGZUnknown.h"
#include "rz/MessageIdSet.h"
#include "rz/RZSystemServiceBase.h"
#include "rz/cRZCriticalSection.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>
#include <list>
#include <map>

class cITSAudioEvent;

// cITSAudioMusicManager (iid 0xabb90bdb). Slots 3 and 4 are also cIGZSystemService's Init / Shutdown (the +0x10 face's
// slots 8 / 9 are the thunks 0x2151eb / 0x215640). Stations and tracks are named by 64-bit ids (music::IdOf), types of music
// by their names. The object id is the stereo or other object the music comes from, 0 for the interface's.
class cITSAudioMusicManager : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xabb90bdb;
    virtual bool Init() = 0;                                                      // 3 (0x214f1f)
    virtual bool Shutdown() = 0;                                                  // 4 (0x215576)
    virtual void StopPlayingState() = 0;                                          // 5 (0x215856): all its music
    // The music mode; `currentOnly` leaves the playing state alone. `viaManager`: the event goes through the sound manager.
    virtual void SetState(uint32_t state, bool currentOnly, bool viaManager) = 0; // 6 (0x215492)
    virtual void Start(uint32_t objectId, uint32_t room, int32_t level, const cIGZString *type,
                       const cIGZString *quality) = 0;                            // 7 (0x215648): "cheap" sounds thin
    virtual void Stop(uint32_t objectId) = 0;                                     // 8 (0x21578a)
    virtual void StopAllStates() = 0;                                             // 9 (0x2158f8)
    // For when what plays has ended (or at once): the mode, then the music.
    virtual void QueueState(uint32_t state, bool stopFirst) = 0;                  // 10 (0x21536b)
    virtual void QueueMusic(uint32_t objectId, const char *type) = 0;             // 11 (0x215294)
    virtual const music::NameList *GetStationTitles() = 0;                        // 12 (0x214d6e): the categories' titles
    virtual uint64_t FindStationId(const cIGZString *title) = 0;                  // 13 (0x214d75): case-sensitive; else 0
    virtual const music::NameList *GetStationTracks(uint64_t station) = 0;        // 14 (0x214e5e): never null
    virtual uint64_t FindTrackId(uint64_t station, const cIGZString *track) = 0;  // 15 (0x214ded): else 0
    virtual bool GetTrackName(cIGZString *out, uint64_t track) = 0;               // 16 (0x214cd1)
    virtual void SetTrackEnabled(uint64_t station, uint64_t track, bool enabled) = 0; // 17 (0x214c3b)
    virtual bool IsTrackEnabled(uint64_t station, uint64_t track) = 0;            // 18 (0x214ebd): true when unknown
    virtual void Pause(float seconds) = 0;                                        // 19 (0x2151f3): 0 for the settings' fade
    virtual void Resume(float seconds) = 0;                                       // 20 (0x215477)
    virtual cITSAudioCustomPlaylistManager *GetPlaylistManager() = 0;             // 21 (folded 0x142870): uncounted
};

// A category or a custom station (the +0x98 list's value, 0x48 bytes; copied by 0x2141ea, destroyed by 0x2144b9).
struct MusicStation {
    uint64_t id;
    cRZString name;  // the category's, in lower case
    cRZString title; // what the player sees
};
static_assert(sizeof(MusicStation) == 0x48, "MusicStation");

using MusicStationList = std::list<MusicStation, GZServiceAllocator<MusicStation>>;
// Playlists by the word of their name (music::WordOf).
using MusicPlaylistMap = std::map<uint32_t, cRZAutoRefCount<cITSAudioSoundMultiPlaylist>>;

class cTSAudioMusicManager : public cITSAudioMusicManager,
                             public cIGZSndEventHandler,
                             public cIGZSndUpdateTarget,
                             public cIGZMessageTarget2,
                             public rz::cRZSystemService {
public:
    static constexpr uint32_t kSize = 0xe4;
    static constexpr uint32_t kServiceId = 0x4bb90be0;
    static constexpr int32_t kPriority = int32_t(0xffd23940);
    static constexpr uint32_t kHandlerIid = 0xbb523bb2; // cIGZSndEventHandler
    using State = cTSAudioMusicManagerState;
    using StateRef = cRZAutoRefCount<State>;
    using DirectoryRef = cRZAutoRefCount<cTSAudioMusicDirectory>;
    using PlaylistRef = cRZAutoRefCount<cITSAudioSoundMultiPlaylist>;

    // The music modes.
    enum StateId : uint32_t {
        kNeighborhoodState = 0xec313961,
        kCreateASimState = 0xec313964,
        kLiveState = 0xec313967,
        kBuildState = 0xec31396a,
        kBuyState = 0x0d8a50ad,
    };

    cTSAudioMusicManager();                    // 0x214020
    ~cTSAudioMusicManager() noexcept override; // 0x21436e; deleting 0x2145ae (+0x14 thunk 0x214505)
    cTSAudioMusicManager(const cTSAudioMusicManager &) = delete;
    cTSAudioMusicManager &operator=(const cTSAudioMusicManager &) = delete;

    static cTSAudioMusicManager *__cdecl Create(); // 0x214c96: new 0xe4, the constructor

    // ---- cIGZUnknown (every face) ----
    bool QueryInterface(uint32_t riid, void **out) override; // 0x21520e; thunks 0x21526c / 0x215274 / 0x21528c / 0x21527c / 0x215284
    uint32_t AddRef() override;                              // folded 0x18fd70; thunks 0x2145d0 / 0x2145d8 / 0x2145f0 / 0x2145e0 / 0x2145e8
    uint32_t Release() override;                             // 0x215437; thunks 0x21544f / 0x215457 / 0x21546f / 0x21545f / 0x215467

    // ---- cITSAudioMusicManager / cIGZSystemService ----
    bool Init() override;
    bool Shutdown() override;
    void StopPlayingState() override;
    void SetState(uint32_t state, bool currentOnly, bool viaManager) override;
    void Start(uint32_t objectId, uint32_t room, int32_t level, const cIGZString *type, const cIGZString *quality) override;
    void Stop(uint32_t objectId) override;
    void StopAllStates() override;
    void QueueState(uint32_t state, bool stopFirst) override;
    void QueueMusic(uint32_t objectId, const char *type) override;
    const music::NameList *GetStationTitles() override { return &mStationTitles; }
    uint64_t FindStationId(const cIGZString *title) override;
    const music::NameList *GetStationTracks(uint64_t station) override;
    uint64_t FindTrackId(uint64_t station, const cIGZString *track) override;
    bool GetTrackName(cIGZString *out, uint64_t track) override;
    void SetTrackEnabled(uint64_t station, uint64_t track, bool enabled) override;
    bool IsTrackEnabled(uint64_t station, uint64_t track) override;
    void Pause(float seconds) override;
    void Resume(float seconds) override;
    cITSAudioCustomPlaylistManager *GetPlaylistManager() override { return mPlaylistManager.Get(); }

    // ---- cIGZSndEventHandler (+4), cIGZSndUpdateTarget (+8), cIGZMessageTarget2 (+0xc) ----
    bool HandleEvent(cIGZUnknown *event) override; // 0x2145f8
    void Update(uint32_t ticks) override;          // 0x215998
    bool DoMessage(void *message) override;        // 0x214b85

    // ---- the workers (cTSAudioMusicManagerWorkers.size.cpp), on the sound system's timer thread ----
    bool OnTimerThread();
    __declspec(noinline) void DoSetState(uint32_t state, bool currentOnly);    // 0x2175cb
    __declspec(noinline) bool DoStart(uint32_t objectId, uint32_t room, int32_t level, const cRZString &type,
                                      const cRZString &quality);               // 0x217845
    __declspec(noinline) bool DoStop(uint32_t objectId);                       // 0x217be2
    __declspec(noinline) void DoStopAllStates();                               // 0x217c55
    __declspec(noinline) void DoQueueState(uint32_t state, bool stopFirst);    // 0x217490
    __declspec(noinline) void DoQueueMusic(uint32_t objectId, const char *type); // 0x21745e
    __declspec(noinline) void StartQueued();                                   // 0x21738b
    __declspec(noinline) bool IsPlaying();                                     // 0x217365: anything in the playing state
    __declspec(noinline) uint32_t NameToWord(const char *name);                // 0x21737b
    __declspec(noinline) bool WordToName(uint32_t word, cRZString *out);       // 0x2168f9: among the directories
    // A sound event named "stereo_<type>[_<quality>]" from a stereo or another object.
    __declspec(noinline) bool StartStream(cITSAudioEvent *event, const cRZString &name, uint32_t value); // 0x2163d2
    __declspec(noinline) bool StopStream(cITSAudioEvent *event, const cRZString &name, uint32_t value);  // 0x2166ba
    __declspec(noinline) bool FindWallSourceType(cITSAudioEvent *event, cRZString *type); // 0x215f00

    // The messages (DoMessage's result).
    __declspec(noinline) bool OnLotLoad(cIGZMessage2Standard *message);         // 0x216270
    __declspec(noinline) bool OnNeighborhoodLoad(cIGZMessage2Standard *message); // 0x2162fd
    __declspec(noinline) bool OnLotChange(cIGZMessage2Standard *message);       // 0x21670f
    __declspec(noinline) bool OnModeEnter(cIGZMessage2Standard *message);       // 0x215ff8

    // The states, the stations and their playlists.
    __declspec(noinline) void AddState(State *state);                       // 0x2159c2: and makes it the current one
    __declspec(noinline) bool FindState(uint32_t id, StateRef *out);        // 0x215e74
    __declspec(noinline) void ClearStates();                                // 0x21753e
    __declspec(noinline) bool SetupStations();                              // 0x216d55
    __declspec(noinline) bool SetupCustomStations();                        // 0x216a18
    __declspec(noinline) void ClearStationNames();                          // 0x215a59
    __declspec(noinline) bool AddDirectory(const cRZString &type);          // 0x215b2d
    __declspec(noinline) bool FindDirectory(const cRZString &type, DirectoryRef *out);      // 0x215c91: added when new
    __declspec(noinline) bool FindStationDirectory(uint64_t station, DirectoryRef *out);    // 0x215c55
    __declspec(noinline) bool FindPlaylist(const cRZString &type, PlaylistRef *out);        // 0x215dd5
    __declspec(noinline) void ClearDirectories();                           // 0x2174a7

    cIGZSndEventHandler *Handler() { return this; }
    cIGZSndUpdateTarget *UpdateTarget() { return this; }
    cIGZMessageTarget2 *MessageTarget() { return this; }
    cIGZSystemService *Service() { return this; }

    // +0x00 .. +0x0f: the four interface faces; +0x10 .. +0x2b: cRZSystemService
    uint32_t mRefs = 0;                       // 0x2c (AddRef / Release, not interlocked)
    bool mInitialized = false;                // 0x30
    cRZAutoRefCount<cIGZSndSys> mSoundSystem; // 0x34 Init to Shutdown
    cRZAutoRefCount<cIGZSndMgr> mSoundLibrary; // 0x38 Init to Shutdown; only held
    MessageIdSet mMessageIds;                 // 0x3c
    std::list<DirectoryRef> mDirectories;     // 0x44 the music categories'
    cRZCriticalSection mLock;                 // 0x4c the directories'
    std::list<StateRef> mStates;              // 0x54
    StateRef mCurrentState;                   // 0x5c
    StateRef mPlayingState;                   // 0x60
    uint32_t mPlayingStateId = 0;             // 0x64
    uint32_t mPreviousStateId = 0;            // 0x68 stored, not read
    uint8_t mUnidentified6C[0x10];            // 0x6c never written
    cRZAutoRefCount<cIGZSnd> mIntroSound;     // 0x7c what another part of the game plays until the lot has loaded
    music::NameList mNoTracks;                // 0x80 the tracks of a station that is not there
    music::NameList mStationTitles;           // 0x88
    music::NameList mCustomStationNames;      // 0x90
    MusicStationList mStations;               // 0x98
    bool mLoadingLot = false;                 // 0xa0
    uint32_t mQueuedState = 0;                // 0xa4
    uint32_t mQueuedObjectId = 0;             // 0xa8
    cRZString mQueuedType;                    // 0xac
    bool mQueuedStopFirst = false;            // 0xcc
    bool mStartQueued = false;                // 0xcd the next Update runs StartQueued
    MusicPlaylistMap mStationPlaylists;       // 0xd0
    MusicPlaylistMap mCustomPlaylists;        // 0xd8
    cRZAutoRefCount<cITSAudioCustomPlaylistManager> mPlaylistManager; // 0xe0 Init to Shutdown
};

static_assert(sizeof(cTSAudioMusicManager) == cTSAudioMusicManager::kSize, "cTSAudioMusicManager size");
static_assert(offsetof(cTSAudioMusicManager, mRefs) == 0x2c);
static_assert(offsetof(cTSAudioMusicManager, mSoundSystem) == 0x34);
static_assert(offsetof(cTSAudioMusicManager, mMessageIds) == 0x3c);
static_assert(offsetof(cTSAudioMusicManager, mDirectories) == 0x44);
static_assert(offsetof(cTSAudioMusicManager, mLock) == 0x4c);
static_assert(offsetof(cTSAudioMusicManager, mStates) == 0x54);
static_assert(offsetof(cTSAudioMusicManager, mCurrentState) == 0x5c);
static_assert(offsetof(cTSAudioMusicManager, mPlayingStateId) == 0x64);
static_assert(offsetof(cTSAudioMusicManager, mIntroSound) == 0x7c);
static_assert(offsetof(cTSAudioMusicManager, mStationTitles) == 0x88);
static_assert(offsetof(cTSAudioMusicManager, mStations) == 0x98);
static_assert(offsetof(cTSAudioMusicManager, mLoadingLot) == 0xa0);
static_assert(offsetof(cTSAudioMusicManager, mQueuedState) == 0xa4);
static_assert(offsetof(cTSAudioMusicManager, mQueuedType) == 0xac);
static_assert(offsetof(cTSAudioMusicManager, mStartQueued) == 0xcd);
static_assert(offsetof(cTSAudioMusicManager, mStationPlaylists) == 0xd0);
static_assert(offsetof(cTSAudioMusicManager, mPlaylistManager) == 0xe0);

// The hooks' entry points.
struct cTSAudioMusicManagerAdapters {
    static cTSAudioMusicManager *__fastcall Construct(void *memory, void *edx); // 0x214020 (tests; not hooked)
};
