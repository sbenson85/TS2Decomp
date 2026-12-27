// cTSAudioMusicManager's work (lane 261224b; src/audio/cTSAudioMusicManager.h): the stations and their playlists, the
// states, starting and stopping, and the game's messages. The original keeps one source file for the class.
#include "audio/cTSAudioMusicManager.h"

#include "audio/cTSAudioEvent.h"
#include "audio/cTSAudioResourceManager.h"
#include "audio/cTSAudioSoundInstanceServices.h" // AcquireAudioResourceManager
#include "game/vtable.h"                         // As
#include "gz/cGZAny.h"
#include "gz/cHitTrackPlayerServices.h" // ScopedService
#include "gz/cIGZPropertySet.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cITSGameStateController.h"
#include "ts/cITSGlobals.h"
#include "ifaces/cTSObject.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/StaticGetters.h"    // GZCOM
#include "rz/StaticGetters2.h"   // GetGameStateController
#include "rz/StringKeyParser.h"
#include "rz/cRZIniFile.h" // rzini::SplitOff
#include "rz/cRZLock.h"
#include "ts/cTSPersistSystem.h"
#include "world/WorldTileMath.h" // worldmath::FixedToPosition

#include <algorithm>
#include <cmath>
#include <cstring>

namespace {

constexpr char kFile[] = R"(C:\dev\sims2remaster\DL\TS\TSAudioD\source\TSAudioMusicManager.cpp)";

template <class... Args> void Log(uint32_t line, uint32_t level, const char *format, Args... args)
{
    music::Report(kFile, ts2_rva_ff5f18, line, level, format, args...);
}

// The types of the interface's music, and its quality.
constexpr char kNeighborhoodMusic[] = "NHood", kBuildMusic[] = "Build", kBuyMusic[] = "Buy", kCreateASimMusic[] = "CAS";
constexpr char kFullQuality[] = "exp", kCheapQuality[] = "cheap";

constexpr float kPi = 3.14159274f;

// What a sound event of an object tells of it.
enum : uint32_t { kEventPositionKey = 0xabcb73f3, kEventRoomKey = 0x0c683d79, kEventLevelKey = 0x0c683d7d };

constexpr uint32_t kStringIid = 0x089b7dc8; // cIGZString

// A sound's filter levels: all of it, or a cheap stereo's.
constexpr uint32_t kNoLowPass = 0xffff, kCheapLowPass = 0x2134, kNoHighPass = 0, kCheapHighPass = 0xdac;

bool IsBuildModeOnly() { return As<ifaces::cITSGameStateController>(GetGameStateController())->IsBuildModeOnly(); }

bool SameWord(const cRZString &text, const char *word) { return _stricmp(text.ToChar(), word) == 0; }

cRZString LowerCased(cRZString text)
{
    rzstring::LowerCase(text);
    return text;
}

// The audio resource manager, held.
using AudioResourcesRef = ScopedService<cITSAudioResourceManager, &AcquireAudioResourceManager>;

using MultiPlaylistRef = cRZAutoRefCount<cITSAudioSoundMultiPlaylist>;
MultiPlaylistRef NewMultiPlaylist()
{
    MultiPlaylistRef playlist;
    GZCOM()->GetClassObject(cITSAudioSoundMultiPlaylist::kClassId, cITSAudioSoundMultiPlaylist::kIid, playlist.AsPPVoid());
    return playlist;
}

// Files a new playlist under a name's word, unless the name has one already.
void FilePlaylist(MusicPlaylistMap &playlists, uint32_t word, cITSAudioSoundMultiPlaylist *playlist)
{
    if (playlists.find(word) != playlists.end()) return;
    playlist->ClearFlags(cITSAudioSoundPlaylist::kLoop);
    playlist->Init();
    playlists[word].Assign(playlist);
}

bool Contains(const music::NameList &names, const cRZString &name)
{
    return std::any_of(names.begin(), names.end(), [&name](const cRZAutoRefCount<cIGZString> &other) {
        return other->CompareTo(name, true) == 0;
    });
}
void Append(music::NameList &names, const cRZString &name)
{
    names.push_back(cRZAutoRefCount<cIGZString>(new cRZString(name)));
}

// Fades the sound out over six seconds, then stops it, and lets it go.
void FadeOut(cRZAutoRefCount<cIGZSnd> &sound)
{
    constexpr uint32_t kFromNow = 0xffffffff, kMilliseconds = 6000;
    if (sound) sound->FadeTo(sound->GetVolume(), kFromNow, kMilliseconds, 1);
    sound.Assign(nullptr);
}

} // namespace

// ---- the states ----

void cTSAudioMusicManager::AddState(State *state)
{
    if (!state) return;
    mStates.push_back(StateRef(state));
    DoSetState(state->GetId(), false);
}

bool cTSAudioMusicManager::FindState(uint32_t id, StateRef *out)
{
    for (auto it = mStates.begin(); it != mStates.end(); ++it) {
        const StateRef state(*it);
        if (state->GetId() != id) continue;
        out->Assign(state.Get());
        return true;
    }
    return false;
}

void cTSAudioMusicManager::ClearStates()
{
    mCurrentState.Assign(nullptr);
    mPlayingState.Assign(nullptr);
    while (!mStates.empty()) {
        const StateRef state(mStates.front());
        mStates.pop_front();
        state->Shutdown();
    }
}

// The current state, and unless `currentOnly` the playing one: the old one's music pauses, the new one's resumes. State 0 is
// none: what plays is paused.
void cTSAudioMusicManager::DoSetState(uint32_t id, bool currentOnly)
{
    mQueuedState = 0;
    mQueuedType.mString.clear();
    if (id == 0) {
        mCurrentState.Assign(nullptr);
        Log(0x5cd, 6, "Setting current state to %08x\n", 0);
        if (mPlayingState) {
            mPlayingState->PauseAll(0.0f);
            Log(0x5d2, 6, "Pausing playing state %08x.\n", mPlayingState->GetId());
            return;
        }
    }
    StateRef state;
    if (!FindState(id, &state)) {
        Log(0x5da, 2, "Failed to set music state %08x\n", id);
        return;
    }
    if (state.Get() != mCurrentState.Get()) {
        mPreviousStateId = mCurrentState ? mCurrentState->GetId() : 0;
        mCurrentState.Assign(state.Get());
        Log(0x5e3, 6, "Setting current state to %08x\n", id);
    }
    if (currentOnly) return;
    if (state.Get() != mPlayingState.Get() && mPlayingState) {
        mPlayingState->PauseAll(0.0f);
        Log(0x5ef, 6, "Pausing playing state %08x.\n", mPlayingState->GetId());
    }
    mPlayingStateId = state->GetId();
    mPlayingState.Assign(state.Get());
    Log(0x5f5, 6, "Setting playing state to %08x\n", id);
    mPlayingState->ResumeAll(0.0f);
    Log(0x5fa, 6, "Resuming playing state %08x.\n", mPlayingState->GetId());
}

void cTSAudioMusicManager::DoStopAllStates()
{
    for (auto it = mStates.begin(); it != mStates.end(); ++it) {
        const StateRef state(*it);
        state->StopAll();
    }
}

bool cTSAudioMusicManager::IsPlaying() { return mPlayingState && mPlayingState->IsAnyPlaying(); }

// ---- the queue ----

void cTSAudioMusicManager::DoQueueState(uint32_t state, bool stopFirst)
{
    mQueuedState = state;
    mQueuedStopFirst = stopFirst;
}

void cTSAudioMusicManager::DoQueueMusic(uint32_t objectId, const char *type)
{
    mQueuedObjectId = objectId;
    mQueuedType.mString = type;
    if (!IsPlaying()) StartQueued();
}

void cTSAudioMusicManager::StartQueued()
{
    const cRZString type(mQueuedType); // setting the state empties the queue
    if (const uint32_t state = mQueuedState) {
        SetState(state, false, false);
        if (mQueuedStopFirst) StopPlayingState();
    }
    if (type.IsEmpty()) return;
    DoStart(mQueuedObjectId, 0, 0, type, cRZString(kFullQuality));
    mQueuedObjectId = 0;
    mQueuedType.mString.clear();
}

// ---- starting and stopping ----

// Music of the same type that the object already plays goes on to its next sound. True as well when the playlist would not
// play.
bool cTSAudioMusicManager::DoStart(uint32_t objectId, uint32_t room, int32_t level, const cRZString &type,
                                   const cRZString &quality)
{
    if (!mCurrentState) {
        Log(0x4d3, 2,
            "Start called when there is no current music state. instanceId(%08x), roomId(%d) level(%d), musicType(%s) "
            "musicQuality(%s)\n",
            objectId, room, level, type.ToChar(), quality.ToChar());
        return false;
    }
    State::InstanceRef existing;
    if (mCurrentState->FindByObjectId(objectId, &existing)) {
        if (type.CompareTo(existing->GetName(), false) == 0) {
            existing->Restart();
            return true;
        }
        mCurrentState->RemoveByObjectId(objectId);
    }
    PlaylistRef playlist;
    if (!FindPlaylist(type, &playlist)) {
        Log(0x52c, 2, "Failed to find appropriate directory for music type (%s)\n", type.ToChar());
        return false;
    }

    using Instance = cTSAudioMusicPlayingInstance;
    const State::InstanceRef instance(new Instance(music::IdOf(type.ToChar()), objectId));
    if (!instance->Init()) return true;
    const bool placed = objectId != 0;
    instance->SetName(type);
    instance->SetPlaylist(playlist.Get());
    instance->SetPlaced(placed);
    instance->SetCategory(placed ? Instance::kObjectMusic : Instance::kInterfaceMusic);
    instance->SetRoom(room);
    instance->SetLevel(level);
    if (placed) {
        const cRZAutoRefCount<cIGZUnknown> held(
            static_cast<cIGZUnknown *>(TSGlobals()->GetObjectTable()->FindObject(objectId)));
        if (held) {
            auto *const object = As<ifaces::cTSObject>(held.Get());
            Instance::Vec3 position;
            const int32_t objectLevel = object->GetCategory();
            worldmath::FixedToPosition(&position.x, static_cast<const int32_t *>(object->GetFixedPosition()), objectLevel);
            const double angle = static_cast<float>(object->GetFacingNotch()) * kPi * 0.25f; // eight facings
            instance->SetPosition(position);
            instance->SetDirection({-static_cast<float>(std::sin(angle)), static_cast<float>(std::cos(angle)), 0.0f});
        }
    }
    const bool cheap = quality.mString == kCheapQuality;
    instance->SetLowPass(cheap ? kCheapLowPass : kNoLowPass);
    instance->SetHighPass(cheap ? kCheapHighPass : kNoHighPass);
    if (instance->Play()) mCurrentState->Add(objectId, instance.Get());
    return true;
}

bool cTSAudioMusicManager::DoStop(uint32_t objectId)
{
    if (!mCurrentState) return false;
    State::InstanceRef instance;
    if (!mCurrentState->FindByObjectId(objectId, &instance)) return false;
    mCurrentState->RemoveByObjectId(objectId);
    return true;
}

// ---- the sound events of objects ----

// "stereo_<type>[_<quality>]" starts music of the type at the object `value`; "stereo_off" and the like change what plays.
bool cTSAudioMusicManager::StartStream(cITSAudioEvent *event, const cRZString &name, uint32_t value)
{
    if (!mCurrentState || !mPlayingState) return false;
    Log(0x481, 5, "Start %s in state %08x\n", name.ToChar(), mCurrentState->GetId());

    cRZString rest(name), type, quality;
    {
        cRZString stereo;
        rzini::SplitOff(rest, "_", stereo);
    }
    if (rest.Find("_", 0, true) != -1) {
        rzini::SplitOff(rest, "_", type);
        quality.mString = rest.mString;
    } else {
        type.mString = rest.mString;
    }

    if (SameWord(type, "off")) {
        mPlayingState->StopAll();
        return true;
    }
    if (SameWord(type, "volume")) {
        mPlayingState->SetVolume(static_cast<float>(value));
        return true;
    }
    if (SameWord(type, "lopass")) {
        mPlayingState->SetLowPass(value);
        return true;
    }
    if (SameWord(type, "hipass")) {
        mPlayingState->SetHighPass(value);
        return true;
    }
    // A wall speaker plays what the nearest stereo does.
    if (SameWord(type, "wall") && !FindWallSourceType(event, &type)) {
        Log(0x4b6, 6, "Failed to find wall speaker source for music type %s\n", type.ToChar());
        return false;
    }
    const uint32_t room = event->HasUint32(kEventRoomKey) ? event->GetUint32(kEventRoomKey) : 0;
    const int32_t level = event->HasSint32(kEventLevelKey) ? event->GetSint32(kEventLevelKey) : 0;
    return DoStart(value, room, level, type, quality);
}

bool cTSAudioMusicManager::StopStream(cITSAudioEvent *, const cRZString &name, uint32_t value)
{
    Log(0x4ca, 5, "Stop %s\n", name.ToChar());
    return DoStop(value);
}

// The nearest music in the event's room, else on its level, else anywhere.
bool cTSAudioMusicManager::FindWallSourceType(cITSAudioEvent *event, cRZString *type)
{
    if (!event) return false;
    State::Vec3 place = {}; // DEVIATION(init): <0x215f00> the original's is the frame's garbage when the event has none
    event->GetVector3(kEventPositionKey, &place.x);
    // DEVIATION(ub-fix): <0x215f00> the state hands the instance out uncounted, and the original releases it all the same:
    // the music would be destroyed while it plays.
    cTSAudioMusicPlayingInstance *source = nullptr;
    if (!mCurrentState->FindClosestInRoom(place, event->GetUint32(kEventRoomKey), &source) &&
        !mCurrentState->FindClosestOnLevel(place, event->GetSint32(kEventLevelKey), &source) &&
        !mCurrentState->FindClosest(place, &source))
        return false;
    type->mString = source->GetName().mString;
    return true;
}

// ---- the game's messages ----

// A lot loads (0xb3), with the intro sound, and is there (0x4c8e7905): the live mode's music.
bool cTSAudioMusicManager::OnLotLoad(cIGZMessage2Standard *message)
{
    switch (message->GetType()) {
    case 0xb3:
        if (!IsBuildModeOnly()) mLoadingLot = true;
        return false;
    case 0x4c8e7905:
        if (!mLoadingLot) return true;
        FadeOut(mIntroSound);
        mLoadingLot = false;
        StopPlayingState();
        SetState(kLiveState, false, false);
        return true;
    default: return false;
    }
}

bool cTSAudioMusicManager::OnNeighborhoodLoad(cIGZMessage2Standard *message)
{
    if (message->GetType() != 0xb6) return true;
    FadeOut(mIntroSound);
    StopAllStates();
    SetState(kNeighborhoodState, false, false);
    const cRZString quality(kFullQuality), type(kNeighborhoodMusic);
    Start(0, 0, 0, &type, &quality);
    return true;
}

bool cTSAudioMusicManager::OnLotChange(cIGZMessage2Standard *message)
{
    const uint32_t kind = message->GetType();
    if (kind == 0xb4) {
        // The way to a lot: the neighborhood's music goes on while the live mode's is the one to be filled.
        if (!GetGameStateController() || IsBuildModeOnly()) return true;
        StopAllStates();
        SetState(kNeighborhoodState, false, true);
        {
            const cRZString quality(kFullQuality), type(kNeighborhoodMusic);
            Start(0, 0, 0, &type, &quality);
        }
        SetState(kLiveState, true, true);
    } else if (kind == 0x2bea2063) {
        cRZAutoRefCount<cIGZString> lot;
        message->GetString(kStringIid, lot.AsPPVoid());
        if (lot && (lot->IsEqual("CAS!", 0xffffffffu, false) || lot->IsEqual("YACAS!", 0xffffffffu, false))) {
            SetState(kCreateASimState, false, false);
            if (!IsPlaying()) {
                const cRZString quality(kFullQuality), type(kCreateASimMusic);
                Start(0, 0, 0, &type, &quality);
            }
        } else {
            SetState(kLiveState, true, false);
        }
    }
    return true;
}

// Buy and build mode's music follows the song that plays, but comes at once in place of the live mode's.
bool cTSAudioMusicManager::OnModeEnter(cIGZMessage2Standard *message)
{
    enum Mode : uint32_t { kLive = 2, kBuy = 3, kBuild = 4, kNeighborhood = 5, kNone = 6, kNeighborhood8 = 8, kNeighborhood9 = 9 };
    const auto startNow = [this](StateId state, const char *music) {
        SetState(state, false, false);
        StopPlayingState();
        const cRZString quality(kFullQuality), type(music);
        Start(0, 0, 0, &type, &quality);
    };
    const auto enter = [this, &startNow](StateId state, const char *music) {
        if (mPlayingStateId == kLiveState) return startNow(state, music);
        QueueState(state, true);
        QueueMusic(0, music);
    };

    const uint32_t mode = message->GetData1();
    switch (mode) {
    case kLive:
        if (!IsBuildModeOnly()) SetState(kLiveState, false, false);
        break;
    case kBuy: enter(kBuyState, kBuyMusic); break;
    case kBuild: enter(kBuildState, kBuildMusic); break;
    case kNeighborhood: startNow(kNeighborhoodState, kNeighborhoodMusic); break;
    case kNone: SetState(0, false, false); break;
    case kNeighborhood8:
    case kNeighborhood9: Log(0x3d3, 5, "Switching music mode to neighborhood.\n"); break;
    default: Log(0x3d7, 5, "Unknown mode %d.\n", mode); break;
    }
    return true;
}

// ---- the stations ----

uint32_t cTSAudioMusicManager::NameToWord(const char *name) { return music::WordOf(name); }

bool cTSAudioMusicManager::WordToName(uint32_t word, cRZString *out)
{
    cRZLock lock(&mLock);
    for (auto it = mDirectories.begin(); it != mDirectories.end(); ++it) {
        const DirectoryRef directory(*it);
        const cRZString type(directory->mType);
        if (NameToWord(type.ToChar()) != word) continue;
        out->mString = type.mString;
        return true;
    }
    return false;
}

// The stations the game comes with: a property set of station names, each with its categories (separated by commas), to
// which the ini file's are added.
bool cTSAudioMusicManager::SetupStations()
{
    auto *const persist = CachedService<cITSPersistSystem, ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();
    if (!persist) return false;
    const uint64_t setId = music::IdOf("musicCategories");
    const uint32_t key[4] = {music::kSettingsType, music::kSettingsGroup, music::LowWord(setId), music::HighWord(setId)};
    cRZAutoRefCount<cIGZPropertySetString> stations;
    if (!static_cast<uint8_t>(persist->GetResource(key, music::kSettingsIid, stations.AsPPVoid(), 0, 0))) {
        Log(0x643, 2, "Failed to load music categories property set resource.\n");
        return false;
    }

    GZServiceString name;
    void *value;
    const AudioResourcesRef resources;
    auto *const iniStations = static_cast<cIGZPropertySetString *>(resources->GetPropertySet());
    for (bool more = iniStations->GetFirst(&name, &value); more; more = iniStations->GetNext(&name, &value)) {
        gz::AnyString categories(name.c_str()); // the station is its own only category
        stations->SetProperty(&name, &categories);
        Log(0x654, 5, "Adding station (%s) from ini file.\n", name.c_str());
    }

    for (bool more = stations->GetFirst(&name, &value); more; more = stations->GetNext(&name, &value)) {
        const cRZString station = LowerCased(cRZString(name.c_str()));
        cRZString categories = LowerCased(cRZString(*static_cast<const gz::AnyString *>(value)->mString));
        const MultiPlaylistRef playlist = NewMultiPlaylist();
        if (!playlist) {
            Log(0x66c, 2, "Failed to instantiate cTSAudioSoundMultiPlaylist.\n");
            return false;
        }
        cRZString category;
        while (categories.SplitAt(',', category) || !category.IsEmpty()) {
            cRZString title;
            title.Sprintf("??%s??", category.ToChar()); // without a text of its own
            const uint64_t id = music::IdOf(category.ToChar());
            FindTrackTitle(&title, id);
            if (Contains(mStationTitles, title)) {
                Log(0x683, 2, "Music category (%s) listed twice in category property set.\n", title.ToChar());
            } else {
                mStations.push_back({id, category, title});
                Append(mStationTitles, title);
                if (!AddDirectory(category))
                    Log(0x696, 2, "Failed to create create directory for playlist %s\n", category.ToChar());
            }
            DirectoryRef directory;
            if (FindDirectory(category, &directory)) playlist->AddPlaylist(directory->mHitList.Get());
        }
        FilePlaylist(mStationPlaylists, NameToWord(station.ToChar()), playlist.Get());
    }
    return true;
}

// The player's stations; their playlists are made again from the start whenever a type of music is not one of the game's.
// ORIGINAL-BUG: <0x216a18> the names are not, so every such call reports the stations it knows as listed twice.
bool cTSAudioMusicManager::SetupCustomStations()
{
    if (!mPlaylistManager) return true;
    mCustomPlaylists.clear();
    const cITSAudioCustomPlaylistManager::PlaylistVector &customs = *mPlaylistManager->GetPlaylists();
    for (auto it = customs.begin(); it != customs.end(); ++it) {
        const CustomPlaylist &custom = **it;
        const cRZString name = LowerCased(cRZString(*custom.name.Get()));
        const MultiPlaylistRef playlist = NewMultiPlaylist();
        if (!playlist) {
            Log(0x6c3, 2, "Failed to instantiate cTSAudioSoundMultiPlaylist.\n");
            return false;
        }
        const uint64_t id = music::IdOf(name.ToChar());
        if (Contains(mCustomStationNames, name)) {
            Log(0x6d0, 2, "Music category (%s) listed twice in category property set.\n", name.ToChar());
        } else {
            mStations.push_back({id, name, name});
            Append(mCustomStationNames, name);
        }
        playlist->AddPlaylist(custom.playlist.Get());
        FilePlaylist(mCustomPlaylists, NameToWord(name.ToChar()), playlist.Get());
    }
    return true;
}

void cTSAudioMusicManager::ClearStationNames()
{
    mStationTitles.clear();
    mCustomStationNames.clear();
}

bool cTSAudioMusicManager::AddDirectory(const cRZString &type)
{
    const DirectoryRef directory(new cTSAudioMusicDirectory(type));
    if (!directory->Init()) {
        Log(0x551, 2, "Failed to initialize music directory for type : %s\n", type.ToChar());
        return false;
    }
    cRZLock lock(&mLock);
    mDirectories.push_back(directory);
    Log(0x558, 5, "Added new music directory for type : %s\n", type.ToChar());
    return true;
}

bool cTSAudioMusicManager::FindDirectory(const cRZString &type, DirectoryRef *out)
{
    const auto find = [this, &type, out] {
        for (auto it = mDirectories.begin(); it != mDirectories.end(); ++it) {
            const DirectoryRef directory(*it);
            if (type.CompareTo(directory->mType, false) != 0) continue;
            out->Assign(directory.Get());
            return true;
        }
        return false;
    };
    cRZLock lock(&mLock);
    return find() || (AddDirectory(type) && find());
}

bool cTSAudioMusicManager::FindStationDirectory(uint64_t station, DirectoryRef *out)
{
    for (const MusicStation &known : mStations)
        if (known.id == station) return FindDirectory(known.name, out);
    return false;
}

bool cTSAudioMusicManager::FindPlaylist(const cRZString &type, PlaylistRef *out)
{
    const uint32_t word = NameToWord(type.ToChar());
    auto found = mStationPlaylists.find(word);
    if (found == mStationPlaylists.end()) {
        SetupCustomStations();
        found = mCustomPlaylists.find(word);
        if (found == mCustomPlaylists.end()) return false;
    }
    const PlaylistRef playlist(found->second);
    if (out) out->Assign(playlist.Get());
    return true;
}

void cTSAudioMusicManager::ClearDirectories()
{
    cRZLock lock(&mLock);
    while (!mDirectories.empty()) {
        const DirectoryRef directory(mDirectories.front());
        mDirectories.pop_front();
        directory->Shutdown();
    }
}
