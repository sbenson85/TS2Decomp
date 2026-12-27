// cTSAudioMusicManager (lanes KI, 261224b; src/audio/cTSAudioMusicManager.h): the service, its slots, and what the sound
// system and the message server send it. The work is in cTSAudioMusicManagerWorkers.size.cpp.
#include "audio/cTSAudioMusicManager.h"

#include "audio/cTSAudioEvent.h"
#include "audio/cTSAudioSoundManager.h" // cITSAudioSoundManager
#include "game/vtable.h"                // As
#include "gz/cHitTrackPlayerServices.h" // the sound services
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZSndEventStd.h"
#include "ifaces/cIGZFrameWork.h"
#include "ifaces/cIGZMessage2Standard.h"
#include "ifaces/cIGZSystemService.h"
#include "misc/UtilitiesC.h"     // GetCachedServiceObjectC (the sound manager)
#include "rz/Singleton_20ddfb.h" // RZFramework
#include "rz/StringKeyParser.h"  // rzstring::LowerCase
#include "rz/cRZCmdLine.h"       // cIGZCmdLine
#include "rz/nGZLog.h"           // StoreCurrentThreadId
#include "ts/cTSPersistSystem.h" // the cached framework

#include <new>

namespace {

constexpr char kFile[] = R"(C:\dev\sims2remaster\DL\TS\TSAudioD\source\TSAudioMusicManager.cpp)";

// The framework service cached at 0x10f5194 (0x211051: filled from RZFramework the first time).
ifaces::cIGZFrameWork *CachedFramework()
{
    void *&framework = ts2_rva_10f5194;
    if (!framework) framework = RZFramework();
    return As<ifaces::cIGZFrameWork>(framework);
}

cITSAudioSoundManager *SoundManager() { return static_cast<cITSAudioSoundManager *>(GetCachedServiceObjectC()); }

// The event ids (one per proxy and handler case) and the keys of their values.
enum : uint32_t {
    kStopPlayingStateEvent = 0x6bbf8a5a,
    kSetStateEvent = 0xcc313a42,
    kStartEvent = 0x4c322bef,
    kStopEvent = 0x6c322bf4,
    kStopAllStatesEvent = 0xac33830d,
    kQueueStateEvent = 0x6ea4b702,
    kQueueMusicEvent = 0x6ea4b706,
    kSoundFinishedEvent = 0x0bb6649b, // the sound instance, and two words that must be set
    kIntroSoundEvent = 0x2bc250e7,    // the sound
    kSoundStartEvent = 0xcbc78960,    // a sound event of an object: its name and a value
    kSoundStopEvent = 0x2bc78968,
};
enum : uint32_t {
    kStateKey = 0xcc313a33,
    kFlagKey = 0x8d696ffd,
    kObjectKey = 0x8c322c22,
    kRoomKey = 0x8d80f069,
    kLevelKey = 0xad80f06f,
    kTypeKey = 0x8c322c25,
    kQualityKey = 0x8c322c27,
    kSoundNameKey = 0x2bcb73fc,
    kSoundValueKey = 0xabd5d0a2,
};
constexpr uint32_t kMessage2StandardIid = 0x65297976;
constexpr uint32_t kUpdatePeriod = 20;

// The message types.
enum : uint32_t {
    kMsgLoadLot = 0xb3,
    kMsgLeaveLot = 0xb4,
    kMsgLoadNeighborhood = 0xb6,
    kMsgLotKind = 0x2bea2063,
    kMsgModeEnter = 0x4c3220e7,
    kMsgLotEntered = 0x4c8e7905,
};

using EventRef = cRZAutoRefCount<cITSAudioEvent>;
EventRef NewEvent(uint32_t id) { return EventRef(new cTSAudioEvent(id)); }

} // namespace

// ---- construction ----

cTSAudioMusicManager::cTSAudioMusicManager() : rz::cRZSystemService(kServiceId, kPriority)
{
    for (const uint32_t id : {kMsgModeEnter, kMsgLoadNeighborhood, kMsgLoadLot, kMsgLotEntered, kMsgLeaveLot, kMsgLotKind})
        mMessageIds.insert(id);
}

cTSAudioMusicManager::~cTSAudioMusicManager() noexcept = default;

cTSAudioMusicManager *__cdecl cTSAudioMusicManager::Create() { return new cTSAudioMusicManager; }

cTSAudioMusicManager *__fastcall cTSAudioMusicManagerAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cTSAudioMusicManager;
}

// ---- cIGZUnknown ----

bool cTSAudioMusicManager::QueryInterface(uint32_t riid, void **out)
{
    if (riid == 1) *out = Handler();
    else if (riid == cITSAudioMusicManager::kIid) *out = static_cast<cITSAudioMusicManager *>(this);
    else if (riid == kHandlerIid) *out = Handler();
    else return false;
    AddRef();
    return true;
}

uint32_t cTSAudioMusicManager::AddRef() { return ++mRefs; }

uint32_t cTSAudioMusicManager::Release()
{
    const uint32_t refs = --mRefs;
    if (refs) return refs;
    delete this;
    return 0;
}

// ---- starting and stopping ----

bool cTSAudioMusicManager::OnTimerThread()
{
    uint32_t thread;
    nGZLog::StoreCurrentThreadId(&thread);
    return mSoundSystem->GetTimerThreadId() == thread;
}

// Nothing (true) with the "nomusic" switch. False without the sound system or the sound library.
bool cTSAudioMusicManager::Init()
{
    if (RZFramework()->CommandLine()->IsSwitchPresent(cRZString("nomusic")) || mInitialized) return true;
    mInitialized = true;

    const SoundSystemRef soundSystem;
    mSoundSystem.Assign(soundSystem.Get());
    if (!mSoundSystem) return false;
    const SoundManagerRef soundLibrary;
    mSoundLibrary.Assign(soundLibrary.Get());
    if (!mSoundLibrary) return false;

    mMessageIds.AddNotifications(MessageTarget(), nullptr);
    mSoundSystem->AddEventHandler(this);
    mSoundSystem->AddUpdateTarget(this, kUpdatePeriod);
    CachedFramework()->AddSystemService(As<ifaces::cIGZSystemService>(Service()));
    for (const uint32_t id : {kNeighborhoodState, kCreateASimState, kLiveState, kBuildState, kBuyState})
        AddState(StateRef(new State(id)).Get());
    SetupStations();
    mPlaylistManager.Assign(new cTSAudioCustomPlaylistManager);
    SetupCustomStations();
    return true;
}

bool cTSAudioMusicManager::Shutdown()
{
    if (!mInitialized) return true;
    mInitialized = false;
    mMessageIds.RemoveNotifications(MessageTarget(), nullptr);
    CachedFramework()->RemoveSystemService(As<ifaces::cIGZSystemService>(Service()));
    // ORIGINAL-BUG: the sound system is used unchecked (an Init that found none leaves it null and initialised).
    mSoundSystem->RemoveUpdateTarget(this);
    mSoundSystem->RemoveEventHandler(this);
    ClearStates();
    ClearDirectories();
    mStationPlaylists.clear();
    ClearStationNames();
    mStations.clear();
    mCurrentState.Assign(nullptr);
    mPlayingState.Assign(nullptr);
    mSoundLibrary.Assign(nullptr);
    mSoundSystem.Assign(nullptr);
    mPlaylistManager.Assign(nullptr);
    return true;
}

// ---- the thread proxies ----

void cTSAudioMusicManager::StopPlayingState()
{
    if (!mSoundSystem || !mPlayingState) return;
    if (OnTimerThread()) return mPlayingState->StopAll();
    mSoundSystem->DispatchEvent(NewEvent(kStopPlayingStateEvent).Get());
}

void cTSAudioMusicManager::SetState(uint32_t state, bool currentOnly, bool viaManager)
{
    if (!mSoundSystem) return;
    if (OnTimerThread()) return DoSetState(state, currentOnly);
    const EventRef event = NewEvent(kSetStateEvent);
    event->SetUint32(kStateKey, state);
    event->SetUint32(kFlagKey, currentOnly);
    if (viaManager) SoundManager()->PostEvent(event.Get());
    else GetCachedSoundSystem()->DispatchEvent(event.Get());
}

void cTSAudioMusicManager::Start(uint32_t objectId, uint32_t room, int32_t level, const cIGZString *type,
                                 const cIGZString *quality)
{
    if (!mSoundSystem) return;
    if (OnTimerThread()) {
        const cRZString qualityText(*quality), typeText(*type);
        DoStart(objectId, room, level, typeText, qualityText);
        return;
    }
    const EventRef event = NewEvent(kStartEvent);
    event->SetUint32(kObjectKey, objectId);
    event->SetUint32(kRoomKey, room);
    event->SetSint32(kLevelKey, level);
    event->SetText(kTypeKey, type);
    event->SetText(kQualityKey, quality);
    SoundManager()->PostEvent(event.Get());
}

void cTSAudioMusicManager::Stop(uint32_t objectId)
{
    if (!mSoundSystem) return;
    if (OnTimerThread()) {
        DoStop(objectId);
        return;
    }
    const EventRef event = NewEvent(kStopEvent);
    event->SetUint32(kObjectKey, objectId);
    SoundManager()->PostEvent(event.Get());
}

void cTSAudioMusicManager::StopAllStates()
{
    if (!mSoundSystem) return;
    if (OnTimerThread()) return DoStopAllStates();
    SoundManager()->PostEvent(NewEvent(kStopAllStatesEvent).Get());
}

void cTSAudioMusicManager::QueueState(uint32_t state, bool stopFirst)
{
    if (!mSoundSystem) return;
    if (OnTimerThread()) return DoQueueState(state, stopFirst);
    const EventRef event = NewEvent(kQueueStateEvent);
    event->SetUint32(kStateKey, state);
    event->SetUint32(kFlagKey, stopFirst);
    GetCachedSoundSystem()->QueueEvent(event.Get());
}

// Off the timer thread the type travels as its word, which the handler turns back into the name.
void cTSAudioMusicManager::QueueMusic(uint32_t objectId, const char *type)
{
    if (!mSoundSystem) return;
    if (OnTimerThread()) return DoQueueMusic(objectId, type);
    const EventRef event = NewEvent(kQueueMusicEvent);
    event->SetUint32(kObjectKey, objectId);
    event->SetUint32(kTypeKey, NameToWord(type));
    GetCachedSoundSystem()->QueueEvent(event.Get());
}

// ---- stations and tracks ----

uint64_t cTSAudioMusicManager::FindStationId(const cIGZString *title)
{
    for (const MusicStation &station : mStations)
        if (title->CompareTo(station.title, true) == 0) return station.id;
    return 0;
}

const music::NameList *cTSAudioMusicManager::GetStationTracks(uint64_t station)
{
    DirectoryRef directory;
    return FindStationDirectory(station, &directory) ? directory->GetTrackNames() : &mNoTracks;
}

uint64_t cTSAudioMusicManager::FindTrackId(uint64_t station, const cIGZString *track)
{
    DirectoryRef directory;
    return FindStationDirectory(station, &directory) ? directory->FindTrackId(track) : 0;
}

bool cTSAudioMusicManager::GetTrackName(cIGZString *out, uint64_t track)
{
    if (FindTrackTitle(out, track)) return true;
    for (auto it = mDirectories.begin(); it != mDirectories.end(); ++it) {
        const DirectoryRef directory(*it);
        if (directory->GetTrackName(track, out)) return true;
    }
    return false;
}

void cTSAudioMusicManager::SetTrackEnabled(uint64_t station, uint64_t track, bool enabled)
{
    DirectoryRef directory;
    if (FindStationDirectory(station, &directory)) directory->SetTrackEnabled(track, enabled);
}

bool cTSAudioMusicManager::IsTrackEnabled(uint64_t station, uint64_t track)
{
    DirectoryRef directory;
    return FindStationDirectory(station, &directory) ? directory->IsTrackEnabled(track) : true;
}

void cTSAudioMusicManager::Pause(float seconds)
{
    if (mPlayingState) mPlayingState->PauseAll(seconds);
}

void cTSAudioMusicManager::Resume(float seconds)
{
    if (mPlayingState) mPlayingState->ResumeAll(seconds);
}

// ---- cIGZSndUpdateTarget (+8) ----

void cTSAudioMusicManager::Update(uint32_t ticks)
{
    if (mStartQueued) {
        mStartQueued = false;
        StartQueued();
    }
    if (mPlayingState) mPlayingState->UpdateAll(ticks);
}

// ---- cIGZMessageTarget2 (+0xc) ----

bool cTSAudioMusicManager::DoMessage(void *message)
{
    auto *const given = static_cast<cIGZUnknown *>(message);
    cRZAutoRefCount<cIGZMessage2Standard> standard;
    if (!given->QueryInterface(kMessage2StandardIid, standard.AsPPVoid())) return false;
    switch (As<ifaces::cIGZMessage2Standard>(given)->GetType()) {
    case kMsgLoadLot:
    case kMsgLotEntered: return OnLotLoad(standard.Get());
    case kMsgLeaveLot:
    case kMsgLotKind: return OnLotChange(standard.Get());
    case kMsgLoadNeighborhood: return OnNeighborhoodLoad(standard.Get());
    case kMsgModeEnter: return OnModeEnter(standard.Get());
    default: return false;
    }
}

// ---- cIGZSndEventHandler (+4) ----

// The events with values are asked for cITSAudioEvent first; false without it.
bool cTSAudioMusicManager::HandleEvent(cIGZUnknown *given)
{
    auto *const sound = static_cast<cIGZSndEventStd *>(given);
    EventRef event;
    const auto hasValues = [given, &event] { return given->QueryInterface(cITSAudioEvent::kIid, event.AsPPVoid()); };

    switch (sound->GetEventId()) {
    case kStopPlayingStateEvent:
        if (mPlayingState) mPlayingState->StopAll();
        return true;
    case kStopAllStatesEvent: DoStopAllStates(); return true;
    case kStartEvent: {
        if (!hasValues()) return false;
        cRZString type, quality;
        event->GetText(kTypeKey, &type);
        event->GetText(kQualityKey, &quality);
        const int32_t level = event->GetSint32(kLevelKey);
        const uint32_t room = event->GetUint32(kRoomKey);
        return DoStart(event->GetUint32(kObjectKey), room, level, type, quality);
    }
    case kStopEvent: return hasValues() && DoStop(event->GetUint32(kObjectKey));
    case kSetStateEvent: {
        if (!hasValues()) return false;
        const bool currentOnly = event->GetUint32(kFlagKey) != 0;
        DoSetState(event->GetUint32(kStateKey), currentOnly);
        return true;
    }
    case kQueueStateEvent: {
        if (!hasValues()) return false;
        const bool stopFirst = event->GetUint32(kFlagKey) != 0;
        DoQueueState(event->GetUint32(kStateKey), stopFirst);
        return true;
    }
    case kQueueMusicEvent: {
        if (!hasValues()) return false;
        cRZString type;
        WordToName(event->GetUint32(kTypeKey), &type);
        DoQueueMusic(event->GetUint32(kObjectKey), type.ToChar());
        return true;
    }
    case kIntroSoundEvent: {
        const cRZAutoRefCount<cIGZUnknown> object(sound->AsMessage()->GetIGZUnknown());
        return object && object->QueryInterface(cIGZSnd::kIid, mIntroSound.AsPPVoid());
    }
    case kSoundFinishedEvent: {
        // The next sound of the playlist follows, unless something else is waiting to play.
        const uint32_t instanceId = sound->AsMessage()->GetData1();
        const uint32_t second = sound->AsMessage()->GetData2();
        const uint32_t third = sound->AsMessage()->GetData3();
        if (!second || !third) return false;
        cRZAutoRefCount<cTSAudioMusicPlayingInstance> instance;
        if (!mPlayingState->FindByInstanceId(instanceId, &instance)) return false;
        if (!mQueuedType.IsEmpty() || mQueuedState != 0) {
            mStartQueued = true;
        } else if (!instance->IsPlaying()) {
            music::Report(kFile, ts2_rva_ff5f18, 0x3fe, 5, "Restarting playing instance %08x for %s.\n", instanceId,
                          instance->GetName().ToChar());
            instance->Restart();
        }
        return false;
    }
    case kSoundStartEvent:
    case kSoundStopEvent: {
        if (!hasValues()) return false;
        cRZString name;
        event->GetText(kSoundNameKey, &name);
        rzstring::LowerCase(name);
        if (!name.StartsWith("stereo", 6, true)) return true;
        const uint32_t value = event->HasUint32(kSoundValueKey) ? event->GetUint32(kSoundValueKey) : 0;
        if (sound->GetEventId() == kSoundStartEvent) StartStream(event.Get(), name, value);
        else StopStream(event.Get(), name, value);
        return true;
    }
    default: return false;
    }
}
