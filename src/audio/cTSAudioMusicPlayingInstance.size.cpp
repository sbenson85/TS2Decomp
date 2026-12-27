// cTSAudioMusicPlayingInstance (lane 261224b, src/audio/cTSAudioMusicPlayingInstance.h).
#include "audio/cTSAudioMusicPlayingInstance.h"

#include "audio/cTSAudioEvent.h"
#include "audio/cTSAudioMusicCommon.h"
#include "audio/cTSAudioSoundManager.h"
#include "game/vtable.h" // As
#include "gz/cGZAny.h"
#include "gz/cHitTrackPlayerServices.h" // GetCachedSoundSystem
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZPersistResource.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cIGZPropertySet.h"
#include "gz/cIGZSndEventStd.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/TokenStringOwner.h"
#include "ts/cITSGlobals.h"
#include "ifaces/cTSObject.h"
#include "misc/UtilitiesC.h" // GetCachedServiceObjectC
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/cRZIniFile.h"       // rzini::SplitOff
#include "ts/cTSString.h"

namespace {

constexpr char kFile[] = R"(C:\dev\sims2remaster\DL\TS\TSAudioD\source\TSAudioMusicPlayingInstance.cpp)";

template <class... Args> void Log(uint32_t line, uint32_t level, const char *format, Args... args)
{
    music::Report(kFile, ts2_rva_ff5f18, line, level, format, args...);
}

cITSAudioSoundManager *SoundManager() { return static_cast<cITSAudioSoundManager *>(GetCachedServiceObjectC()); }

constexpr uint32_t kSoundFinishedEvent = 0x0bb6649b; // its first word: the sound instance
constexpr uint32_t kPersistResourceIid = 0x456b8f1d;

// The properties of a sound instance (the sound manager's slot 22 takes them in an event, its slot 42 changes one).
enum : uint32_t {
    kFadeOutKey = 0xff595ffd,
    kFadeInKey = 0xffff4e79,
    kUnidentified25Key = 0xff706616, // always 1 (0x23996e); nothing reads it (hit::kUnidentified25)
    kPriorityKey = 0xff050a94,
    kPlacedKey = 0xffcc156f,
    kMinDistanceKey = 0xffaab623,
    kMaxDistanceKey = 0xffa6a614,
    kHighPassKey = 0xffa42951,
    kLowPassKey = 0xffbdb196,
};
constexpr uint32_t kPausedByMusic = 1; // the sound manager's slot 30

// The entry of an object's string table 0x94 that may say "hipass=<level>".
constexpr uint16_t kObjectSoundTable = 0x94, kFilterEntry = 4;

// The music settings (a string-keyed property set, null when the resource has another interface).
uint32_t Setting(cIGZPropertySetString *settings, const char *name, uint32_t fallback)
{
    const GZServiceString key(name);
    gz::AnyUint32 value(0);
    return settings && settings->GetPropertyValue(&key, &value) ? value.mValue : fallback;
}
float Setting(cIGZPropertySetString *settings, const char *name, float fallback)
{
    const GZServiceString key(name);
    gz::AnyFloat32 value(0.0f);
    return settings && settings->GetPropertyValue(&key, &value) ? value.mValue : fallback;
}

} // namespace

cTSAudioMusicPlayingInstance::cTSAudioMusicPlayingInstance(uint64_t soundId, uint32_t objectId)
    : mObjectId(objectId), mSoundIdLow(music::LowWord(soundId)), mSoundIdHigh(music::HighWord(soundId))
{
}

cTSAudioMusicPlayingInstance::~cTSAudioMusicPlayingInstance() noexcept = default;

bool cTSAudioMusicPlayingInstance::QueryInterface(uint32_t riid, void **out)
{
    if (riid != kHandlerIid) return cRZUnknown::QueryInterface(riid, out);
    *out = static_cast<cIGZSndEventHandler *>(this);
    AddRef();
    return true;
}

uint32_t cTSAudioMusicPlayingInstance::AddRef() { return cRZUnknown::AddRef(); }
// The last one destroys it: 0x238e60, 0x238e00 (the playlist and the name).
uint32_t cTSAudioMusicPlayingInstance::Release() { return cRZUnknown::Release(); }

bool cTSAudioMusicPlayingInstance::HandleEvent(cIGZUnknown *event)
{
    auto *const sound = static_cast<cIGZSndEventStd *>(event);
    if (sound->GetEventId() == kSoundFinishedEvent && sound->AsMessage()->GetData1() == mInstanceId) mPlaying = false;
    return false;
}

bool cTSAudioMusicPlayingInstance::Init()
{
    LoadSettings();
    if (GetCachedSoundSystem()) GetCachedSoundSystem()->AddEventHandler(this);
    return true;
}

bool cTSAudioMusicPlayingInstance::Shutdown()
{
    if (GetCachedSoundSystem()) GetCachedSoundSystem()->RemoveEventHandler(this);
    if (mPlaying) Stop(false);
    mPlaylist.Assign(nullptr);
    mDuration = 0;
    mElapsed = 0;
    return true;
}

bool cTSAudioMusicPlayingInstance::LoadSettings()
{
    auto *const resources =
        CachedService<cIGZPersistResourceManager, ts2_rva_10f51a8, kPersistResourceManagerService, kPersistResourceManagerIid>();
    if (!resources) return false;
    const uint64_t name = music::IdOf("MusicManager");
    const cGZPersistResourceKey key = {music::kSettingsType, music::kSettingsGroup, music::LowWord(name),
                                       music::HighWord(name)};
    cRZAutoRefCount<cIGZPropertySetString> held;
    if (!static_cast<uint8_t>(resources->GetResource(key, music::kSettingsIid, held.AsPPVoid(), 0, 0))) {
        Log(0x1eb, 2, "Failed to load music manager tuning values property set resource.\n");
        return false;
    }
    cIGZPropertySetString *const settings = held.Get();
    if (settings) {
        // The resource manager need not keep it: each instance reads it once.
        cRZAutoRefCount<cIGZPersistResourceManager> manager;
        QueryServiceInto<kPersistResourceManagerService, kPersistResourceManagerIid>(manager.AsPPVoid());
        cRZAutoRefCount<cIGZPersistResource> resource;
        if (manager && settings->QueryInterface(kPersistResourceIid, resource.AsPPVoid()))
            manager->ForgetResource(resource->GetKey());
    }
    mFadeIn = Setting(settings, "trackfadeintime", 0u);
    mCrossfade = Setting(settings, "trackcrossfadetime", 0u);
    mFadeOut = Setting(settings, "trackfadeouttime", 3000u);
    mPriority = Setting(settings, "musicpriority", 0x80u);
    mShortFade = Setting(settings, "shortfadetime", 100u);
    mDefaultVolume = Setting(settings, "defaultmusicvolume", 1.0f);
    mPauseFade = Setting(settings, "musicpausefadetime", 3.0f);
    mMinDistance = Setting(settings, "musicmindistance", 4.0f);
    mMaxDistance = Setting(settings, "musicmaxdistance", 64.0f);
    return true;
}

bool cTSAudioMusicPlayingInstance::Play()
{
    if (!mPlaylist || mPlaying || mPlaylist->GetCount() == 0 || !PrepareSound()) return false;
    SoundManager()->Request26(mInstanceId, mObjectId, mCategory, true); // starts the instance
    mPlaying = true;
    if (mPaused) SoundManager()->Request30(mInstanceId, kPausedByMusic, 0.0f);
    SoundManager()->Request50(mInstanceId, 0, 0);
    mElapsed = 0;
    mDuration = static_cast<int32_t>(SoundManager()->GetSoundCompletionTime(mInstanceId) * 1000.0f);
    music::Report(kFile, ts2_rva_ff5f10, 0x11c, 5, "Track completion time %d milliseconds.\n", mDuration);
    if (mPlaced) {
        SetPosition(mPosition);
        SetDirection(mDirection);
    }
    SetVolume(mVolume);
    SetLowPass(mLowPass);
    SetHighPass(mHighPass);
    Log(0x12a, 5, "%08x : Playing music type %s.\n", this, mName.ToChar());
    return true;
}

bool cTSAudioMusicPlayingInstance::PrepareSound()
{
    mInstanceId = SoundManager()->NewInstanceId();
    // ORIGINAL-BUG: <0x2398d5> a first track fades in over the fade-out time ("trackfadeintime" is never used).
    const uint32_t fadeIn = mRestarted ? mCrossfade : mFadeOut;
    const cRZAutoRefCount<cITSAudioEvent> properties(new cTSAudioEvent);
    properties->SetUint32(kFadeOutKey, mFadeOut);
    properties->SetUint32(kFadeInKey, fadeIn);
    properties->SetUint32(kUnidentified25Key, 1);
    properties->SetUint32(kPriorityKey, mPriority);
    if (mPlaced) {
        properties->SetUint32(kPlacedKey, 1);
        properties->SetUint32(kMinDistanceKey, static_cast<uint32_t>(mMinDistance));
        properties->SetUint32(kMaxDistanceKey, static_cast<uint32_t>(mMaxDistance));
        properties->SetUint32(kFadeInKey, mShortFade);
    } else {
        properties->SetUint32(kPlacedKey, 0);
    }
    SoundManager()->Request22(mSoundIdLow, mSoundIdHigh, mInstanceId, properties.Get());
    SoundManager()->Request23(mInstanceId, mPlaylist.Get());

    // An object can ask for its music without the low tones.
    cITSGlobals *const globals = TSGlobals();
    ifaces::GscObjectTable *const objects = globals ? globals->GetObjectTable() : nullptr;
    if (!objects) return true;
    const cRZAutoRefCount<cIGZUnknown> object(static_cast<cIGZUnknown *>(objects->FindObject(mObjectId)));
    if (!object) return true;
    const cRZAutoRefCount<cIGZUnknown> info(
        reinterpret_cast<cIGZUnknown *>(As<ifaces::cTSObject>(object.Get())->GetObjectInfo()));
    if (!info) return true;
    cTSString filter;
    filter.Construct(kObjectSoundTable, kFilterEntry, As<ifaces::TokenObjectInfo>(info.Get())->GetStringOwner()->GetPrivateGroup(),
                     1, cTSString::kStringTableType);
    if (!filter.mString.IsEmpty() && filter.mString.StartsWith("hipass", 6, true) && filter.mString.Find("=", 0, true) != -1) {
        cRZString name;
        rzini::SplitOff(filter.mString, "=", name);
        mHighPass = StringKeyParser::ParseNumber(filter.mString.ToChar());
    }
    filter.Destruct();
    return true;
}

void cTSAudioMusicPlayingInstance::Stop(bool now)
{
    if (!mPlaying) return;
    if (mPlaced) SoundManager()->Request42(mInstanceId, kFadeOutKey, mShortFade, false);
    SoundManager()->Request27(mInstanceId, now);
    mPlaying = false;
    Log(0x15e, 5, "%08x : Stopping music sound for %s.\n", this, mName.ToChar());
}

void cTSAudioMusicPlayingInstance::Restart()
{
    Stop(false);
    mDuration = 0;
    mElapsed = 0;
    mRestarted = true;
    Play();
    if (mPaused) SoundManager()->Request30(mInstanceId, kPausedByMusic, 0.0f);
    Log(0x17c, 5, "%08x : Music sound for %s restarted.\n", this, mName.ToChar());
}

void cTSAudioMusicPlayingInstance::Pause(float seconds)
{
    if (!mPlaying || mPaused) return;
    SoundManager()->Request30(mInstanceId, kPausedByMusic, seconds == 0.0f ? mPauseFade : seconds);
    mPaused = true;
    Log(0x13d, 5, "%08x : Pausing music sound for %s.\n", this, mName.ToChar());
}

void cTSAudioMusicPlayingInstance::Resume(float seconds)
{
    if (!mPlaying || !mPaused) return;
    mPaused = false;
    SoundManager()->Request30(mInstanceId, 0, seconds == 0.0f ? mPauseFade : seconds);
    Log(0x149, 5, "%08x : Resuming music sound for %s.\n", this, mName.ToChar());
}

void cTSAudioMusicPlayingInstance::Update(uint32_t ticks)
{
    if (mPaused || mCrossfade == 0) return;
    mElapsed += ticks;
    if (mElapsed <= mDuration - mCrossfade) return; // unsigned: a sound shorter than the fade plays to its end
    Log(0x196, 5, "Current time exceeded allotted time. Restarting.\n");
    Restart();
}

void cTSAudioMusicPlayingInstance::SetPosition(const Vec3 &position)
{
    mPosition = position;
    if (!mPlaying) return;
    SoundManager()->Request34(mInstanceId, &mPosition.x);
    Log(0xc7, 5, "%08x : Setting music position %.2f,%.2f,%.2f\n", this, mPosition.x, mPosition.y, mPosition.z);
}

void cTSAudioMusicPlayingInstance::SetDirection(const Vec3 &direction)
{
    mDirection = direction;
    if (!mPlaying) return;
    SoundManager()->Request35(mInstanceId, &mDirection.x);
    Log(0xd9, 5, "%08x : Setting music direction %.2f,%.2f,%.2f\n", this, mDirection.x, mDirection.y, mDirection.z);
}

void cTSAudioMusicPlayingInstance::SetVolume(float volume)
{
    mVolume = volume;
    if (!mPlaying) return;
    SoundManager()->Request36(mInstanceId, mVolume, 0.0f);
    Log(0xe5, 5, "%08x : Setting music volume %.2f\n", this, mVolume);
}

void cTSAudioMusicPlayingInstance::SetLowPass(uint32_t level)
{
    mLowPass = level;
    if (mPlaying) SoundManager()->Request42(mInstanceId, kLowPassKey, mLowPass, false);
}

void cTSAudioMusicPlayingInstance::SetHighPass(uint32_t level)
{
    mHighPass = level;
    if (mPlaying) SoundManager()->Request42(mInstanceId, kHighPassKey, mHighPass, false);
}
