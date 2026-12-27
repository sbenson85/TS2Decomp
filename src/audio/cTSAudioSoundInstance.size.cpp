// cTSAudioSoundInstance (lane 261222zq, src/audio/cTSAudioSoundInstance.h): the whole class in the standalone shape.
#include "audio/cTSAudioSoundInstance.h"

#include "audio/cTSAudioAmbienceSystem.h"
#include "audio/cTSAudioEvent.h"
#include "audio/cTSAudioListener.h" // cITSAudioListener, the audio log channel
#include "audio/cTSAudioResourceManager.h"
#include "audio/cTSAudioSoundInstanceServices.h"
#include "compgeom/Rigid.h"       // nGZCompGeom::Dot87
#include "gz/cGZAny.h"
#include "gz/cGZMessageServer2.h" // cIGZMessageServer2
#include "gz/cIGZCOM.h"
#include "rz/RZMessageServer.h"   // GetCachedMessageServer
#include "rz/StaticGetters.h"     // GZCOM
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZStd.h"
#include "rz/cRZString.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace {

using Vec3 = nGZCompGeom::Vec3;

// The definition's property keys (the ones the instance writes itself are in its own set).
enum : uint32_t {
    kVolumeKey = 0xff53dbf3,          // of 1024
    kVolumeScaleKey = 0xff90aac8,     // of 1024
    kPriorityKey = 0xff050a94,
    kPlaylistIdLowKey = 0xff3c2160,
    kPlaylistIdHighKey = 0xff99d2d5,
    kLowPassLevelKey = 0xffbdb196,    // of 65535
    kHighPassLevelKey = 0xffa42951,   // of 65535
    kPlayingSoundIdLowKey = 0xffaec905,
    kPlayingSoundIdHighKey = 0xff0d6bf5,
    kPitchKey = 0xff099db2,
    kPitchScaleKey = 0x0c433334,        // a float
    kAppliedPitchScaleKey = 0xff3071b9, // a float
    kPanKey = 0xff3ec880,
    kFadeInKey = 0xffff4e79,          // milliseconds
    kFadeOutKey = 0xff595ffd,         // milliseconds
    kStartDelayKey = 0xff0246fe,      // milliseconds
    // Of a streamed sound: how many buffers it has and how large each is (cIGZSndStreamed; Play 0x230282 hands them on)
    kStreamBufferCountKey = 0x8edd153b,
    kStreamBufferSizeKey = 0xcef267ba,
    // Either one keeps a sound alive that IsOutOfRange (0x231371) or the fast game speed (0x2324a0) would stop: the first by
    // being there (the manager starts such a sound again when it ends), the second by its value.
    kRestartKey = 0xfffbd55d,
    kNeverCutShortKey = 0xeef50068,
};

// The sound categories, as the manager's (cTSAudioSoundManagerRequests.cpp; the names are of their log channels).
enum : uint32_t {
    kSfx = 0, // this and kVoice follow the game's speed
    kVoice = 1,
    kAmbience = 2, // no attenuation by distance
    kStereo = 3, // this and kStitcher are not stopped out of range
    kMusic = 4, // this, kUI and kCinematic are not silenced by the game's speed
    kUI = 5,
    kCinematic = 6, // this and kTelevision are never out of range
    kTelevision = 7,
    kStitcher = 8,
};

constexpr uint32_t kSound3DClass = 0x8b0446df, kSoundClass = 0xa99b181a;
constexpr uint32_t kPropertySetIid = 0xebb10cdd;
constexpr uint32_t kSoundLoadFailedMessage = 0x4d213401;
constexpr uint32_t kStopEvent = 0x6a451908, kStopInstanceKey = 0x6bd63081, kStopNowKey = 0x8bd63096;

constexpr uint32_t kCenterPan = 0x200;
constexpr uint32_t kFadeOutAndStop = 0xffffffff; // FadeTo's target for a fade that ends the sound
constexpr float kFullFilter = 65535.0f;          // a low pass that lets everything through
constexpr float kMillisecondsPerSecond = 1000.0f;
constexpr uint32_t kPriorityFadeMilliseconds = 250;

constexpr const char *kSourceFile = "C:\\dev\\sims2remaster\\DL\\TS\\TSAudioD\\source\\TSAudioSoundInstance.cpp";
constexpr const char *kDefinitionFailFmt = "Failed to GetSoundDefinition for sound(%s) instance(%08x)\n";
constexpr const char *kHitListFailFmt = "Failed to GetHitList for sound(%s) instance(%08x)\n";
constexpr const char *kStoppingFmt = "Stopping sound after %d ticks\n";
constexpr const char *kPlayFmt = "Play : Instance(%08x) %s vol(%.02f)\n";
constexpr const char *kPauseFmt = "%s Pause(%d) %d pausevol(%.2f)\n";
constexpr const char *kResumeFmt = "%s Resume(%d) %d pausevol(%.2f)\n";
constexpr const char *kDurationFailFmt =
    "cTSAudioSoundInstance::CompletionTime failed to determine a valid time, returning 0 milliseconds\n";
constexpr const char *kCreateFailFmt = "Failed to create sound emitter. Class id %08x.\n";
constexpr const char *kInitFailFmt = "Failed to initialize sound emitter.\n";
constexpr const char *kStartDelayFmt = "Sound(%s) instance(%08x) is start delayed by %d milliseconds\n";
constexpr const char *kPlayFailFmt = "Failed to play sound(%s) instance(%08x)\n";
constexpr const char *kLevelFmt = "%08x %d\n";
constexpr const char *kInstantiateFailFmt = "Failed to instantiate sound emitter.\n";
constexpr const char *kDataSourceFailFmt = "Failed to create data source for sound(%s) instance(%08x)\n";

inline const char *AudioLogChannel() { return ts2_rva_ff5f10; }

// A log line: cRZStd(8, source file, line), then its Report through the table, as the original calls it.
template <class... A> void LogTo(const char *channel, uint32_t line, uint32_t level, const char *format, A... args)
{
    cRZStd log(8, kSourceFile, line);
    cRZStd *const report = &log;
    report->Report(channel, level, format, args...);
}
template <class... A> void Log(uint32_t line, uint32_t level, const char *format, A... args)
{
    LogTo(AudioLogChannel(), line, level, format, args...);
}

// Holds the pool's lock through its interface, as the original's operator new and delete do.
struct PoolLock {
    cIGZCriticalSection *lock = &ts2_rva_10cc5e8;
    PoolLock() { lock->Lock(); }
    ~PoolLock() { lock->Unlock(); }
};

// The float truncated to 64 bits (_ftol3), the low word kept.
uint32_t ToUint32(float value) { return static_cast<uint32_t>(static_cast<int64_t>(value)); }
// The engine sound's volume, 1024 the full one.
uint32_t ToSoundVolume(float volume) { return ToUint32(volume * 1024.0f); }

Vec3 Difference(const Vec3 &a, const Vec3 &b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec3 Scaled(const Vec3 &v, float scale) { return {v.x * scale, v.y * scale, v.z * scale}; }
Vec3 Divided(const Vec3 &v, float divisor) { return {v.x / divisor, v.y / divisor, v.z / divisor}; }
float Length(const Vec3 &v)
{
    return static_cast<float>(std::sqrt(static_cast<double>(v.x * v.x + v.y * v.y + v.z * v.z)));
}
float Distance(const Vec3 &a, const Vec3 &b) { return std::fabs(Length(Difference(a, b))); }
Vec3 Normalized(const Vec3 &v) { return Scaled(v, 1.0f / Length(v)); }
void AddTo(Vec3 &sum, const Vec3 &v)
{
    sum.x += v.x;
    sum.y += v.y;
    sum.z += v.z;
}

void SetSmallestChange(cTSCameraSmoothFloat &value)
{
    value.mMinChangeSq = 0.0001f;
    value.mMinChange = 0.01f;
}

} // namespace

// ---- construction ----

cTSAudioSoundInstance::cTSAudioSoundInstance()
{
    SetSmallestChange(mLevelVolume);
    SetSmallestChange(mLevelLowPass);
    SetSmallestChange(mDryLevel);
    mDryLevel.SetTarget(1.0f);
    SetSmallestChange(mWetLevel);
    mWetLevel.SetTarget(0.0f);
}

cTSAudioSoundInstance::~cTSAudioSoundInstance() noexcept {}

cTSAudioSoundInstance *__cdecl cTSAudioSoundInstance::Create() { return new cTSAudioSoundInstance; }

// 0x22f2ea
void *cTSAudioSoundInstance::operator new(size_t size)
{
    if (size != kSize) return ::operator new(size);
    PoolLock lock;
    return ts2_rva_10cc5dc.Alloc();
}

// 0x22f357
void cTSAudioSoundInstance::operator delete(void *block, size_t size)
{
    if (!block) return;
    if (size != kSize) {
        ::operator delete(block);
        return;
    }
    PoolLock lock;
    ts2_rva_10cc5dc.Free(block);
}

// ---- cIGZUnknown ----

bool cTSAudioSoundInstance::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != kIid) return false;
    *out = static_cast<cITSAudioSoundInstance *>(this);
    AddRef();
    return true;
}

uint32_t cTSAudioSoundInstance::AddRef()
{
    return static_cast<uint32_t>(RZAtomicAdd(reinterpret_cast<volatile int32_t *>(&mRefCount), 1));
}

uint32_t cTSAudioSoundInstance::Release()
{
    const int32_t left = RZAtomicAdd(reinterpret_cast<volatile int32_t *>(&mRefCount), -1);
    if (left != 0) return static_cast<uint32_t>(left);
    delete this;
    return 0;
}

// ---- setting up ----

void cTSAudioSoundInstance::SetSoundManager(cITSAudioSoundManager *manager) { mManager.Assign(manager); }

void cTSAudioSoundInstance::SetPlaylist(cITSAudioSoundPlaylist *playlist) { mPlaylist.Assign(playlist); }

const char *cTSAudioSoundInstance::GetSoundName() { return mManager->GetSoundName(GetSoundIdLow(), GetSoundIdHigh()); }

const char *cTSAudioSoundInstance::GetPlayingSoundName()
{
    const uint32_t high = GetPlayingSoundIdHigh();
    return mManager->GetSoundName(GetPlayingSoundIdLow(), high);
}

// A volume property of 1024; 1 when it is not there.
float cTSAudioSoundInstance::GetVolumeFactor(uint32_t key)
{
    return HasProperty(key) ? static_cast<float>(GetUint32Property(key)) * (1.0f / 1024.0f) : 1.0f;
}

// The definition of the sound's id, or, when it has none, the sound's data itself; then the hit list the definition names.
// A sound with neither is logged, told to the Esper statistics and to the message server (with the user data), and fails.
bool cTSAudioSoundInstance::Init()
{
    if (!mManager.Get()) return false;
    mOwnProperties.Assign(new cGZPropertySetUint32);

    cITSAudioResourceManager *resources = GetCachedAudioResourceManager();
    if (!resources->GetSoundDefinition(GetSoundId(), kPropertySetIid, mDefinition.AsPPVoid())) {
        resources = GetCachedAudioResourceManager();
        if (!resources->OpenDecoder(GetSoundId(), mDataSource.AsPPVoid())) {
            Log(0xd3, 2, kDefinitionFailFmt, GetSoundName(), mInstanceId);
            ScopedRef statistics;
            AcquireEsperStatistics(&statistics);
            if (statistics.mObject) {
                const cRZString name(GetSoundName());
                static_cast<cIEsperSoundStatistics *>(statistics.mObject)->MissingSound(&name);
            }
            statistics.ReleaseObject();
            if (auto *const server = static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())) {
                const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
                message->SetType(kSoundLoadFailedMessage);
                message->SetData1(GetUserData());
                server->MessagePost(message.Get(), false);
            }
            return false;
        }
    }

    const float scale = GetVolumeFactor(kVolumeScaleKey);
    mDefinitionVolume = GetVolumeFactor(kVolumeKey) * scale;

    const uint32_t playlistLow = GetUint32Property(kPlaylistIdLowKey);
    const uint32_t playlistHigh = GetUint32Property(kPlaylistIdHighKey);
    if (playlistLow) {
        const uint64_t playlist = static_cast<uint64_t>(playlistHigh) << 32 | playlistLow;
        resources = GetCachedAudioResourceManager();
        if (!resources->GetHitList(playlist, cITSAudioSoundPlaylist::kIid, mPlaylist.AsPPVoid())) {
            Log(0xf6, 2, kHitListFailFmt, GetSoundName(), mInstanceId);
            return false;
        }
    }
    if (HasProperty(kPriorityKey)) mBasePriority = GetUint32Property(kPriorityKey);

    ScopedRef statistics;
    AcquireEsperStatistics(&statistics);
    if (statistics.mObject) {
        const cRZString name(GetSoundName());
        static_cast<cIEsperSoundStatistics *>(statistics.mObject)->LoadedSound(&name);
    }
    statistics.ReleaseObject();
    return true;
}

bool cTSAudioSoundInstance::Shutdown()
{
    mSound.Assign(nullptr);
    mSound3D.Assign(nullptr);
    mSoundExtent.Assign(nullptr);
    mSoundEffects.Assign(nullptr);
    mDefinition.Assign(nullptr);
    mOwnProperties.Assign(nullptr);
    mDataSource.Assign(nullptr);
    mPlaylist.Assign(nullptr);
    return true;
}

// A definition given by the caller instead of the resource manager's: the own properties start afresh.
bool cTSAudioSoundInstance::SetDefinition(cIGZUnknown *definition)
{
    if (!definition) return false;
    cRZAutoRefCount<cIGZPropertySetUint32> properties;
    if (!definition->QueryInterface(kPropertySetIid, properties.AsPPVoid())) return false;
    mOwnProperties.Assign(new cGZPropertySetUint32);
    mDefinition = properties;
    const float scale = GetVolumeFactor(kVolumeScaleKey);
    mDefinitionVolume = GetVolumeFactor(kVolumeKey) * scale;
    if (HasProperty(kPriorityKey)) mBasePriority = GetUint32Property(kPriorityKey);
    return true;
}

void cTSAudioSoundInstance::ApplyDistances()
{
    mSound3D->SetMinDistance(GetMinDistance());
    mSound3D->SetMaxDistance(GetMaxDistance());
}

void cTSAudioSoundInstance::QuerySoundFaces()
{
    mSound->QueryInterface(cIGZSnd3D::kIid, mSound3D.AsPPVoid());
    mSound->QueryInterface(cIGZSndEa3d::kIid, mSoundExtent.AsPPVoid());
    mSound->QueryInterface(cIGZSndEaEffects::kIid, mSoundEffects.AsPPVoid());
}

// The engine sound of the class the caller names; 3D when the object is.
bool cTSAudioSoundInstance::CreateSound(uint32_t classId)
{
    cIGZCOM *const com = GZCOM();
    if (!static_cast<uint8_t>(com->GetClassObject(classId, cIGZSnd::kIid, mSound.AsPPVoid()))) {
        Log(0x62d, 2, kCreateFailFmt, classId);
        return false;
    }
    if (mSound->QueryInterface(cIGZSnd3D::kIid, mSound3D.AsPPVoid())) {
        SetFlag(kIs3D);
        mSound->QueryInterface(cIGZSndEa3d::kIid, mSoundExtent.AsPPVoid());
        mSound->QueryInterface(cIGZSndEaEffects::kIid, mSoundEffects.AsPPVoid());
        ApplyDistances();
    }
    if (!mSound->Init()) {
        Log(0x644, 2, kInitFailFmt);
        return false;
    }
    mOwnProperties.Assign(new cGZPropertySetUint32);
    return true;
}

// The engine sound of the usual class, 3D or not by the flag.
bool cTSAudioSoundInstance::CreateDefaultSound()
{
    const bool is3D = HasFlag(kIs3D);
    {
        cRZAutoRefCount<cIGZSnd> sound;
        cIGZCOM *const com = GZCOM();
        com->GetClassObject(is3D ? kSound3DClass : kSoundClass, cIGZSnd::kIid, sound.AsPPVoid());
        if (!sound.Get()) {
            Log(is3D ? 0x809 : 0x819, 2, kInstantiateFailFmt);
            return false;
        }
        mSound = sound;
        if (is3D) {
            QuerySoundFaces();
            ApplyDistances();
        }
    }
    if (!mSound->Init()) {
        Log(0x821, 2, kInitFailFmt);
        return false;
    }
    mSound->SetId(GetInstanceId());
    return true;
}

// Gives the engine sound its data: the source set before, else the decoder of the hit list's pick (or of its own id),
// whose id is kept in the own properties.
bool cTSAudioSoundInstance::PrepareDataSource()
{
    cRZAutoRefCount<cIGZSndDataSourceHolder> holder;
    mSound->QueryInterface(cIGZSndDataSourceHolder::kIid, holder.AsPPVoid());
    if (holder->GetDataSource()) return true;
    if (!mDataSource.Get()) {
        const uint64_t id = mPlaylist.Get() ? mPlaylist->PickSoundId() : GetSoundId();
        SetUint32Property(kPlayingSoundIdLowKey, static_cast<uint32_t>(id), false);
        SetUint32Property(kPlayingSoundIdHighKey, static_cast<uint32_t>(id >> 32), false);
        cITSAudioResourceManager *const resources = GetCachedAudioResourceManager();
        if (!resources->OpenDecoder(id, mDataSource.AsPPVoid())) {
            Log(0x84e, 2, kDataSourceFailFmt, GetSoundName(), mInstanceId);
            return false;
        }
    }
    holder->SetDataSource(mDataSource.Get(), 2);
    return true;
}

void cTSAudioSoundInstance::SetDataSource(cIGZSndDataSource *source)
{
    if (!mSound.Get()) {
        mDataSource.Assign(source);
        return;
    }
    cRZAutoRefCount<cIGZSndDataSourceHolder> holder;
    mSound->QueryInterface(cIGZSndDataSourceHolder::kIid, holder.AsPPVoid());
    mDataSource.Assign(source);
    holder->SetDataSource(mDataSource.Get(), 2);
}

// ---- properties ----

// Into the own properties; unless `quiet`, the volume and the filter levels take effect too.
void cTSAudioSoundInstance::SetUint32Property(uint32_t key, uint32_t value, bool quiet)
{
    if (!mOwnProperties.Get()) return;
    gz::AnyUint32 any(value);
    mOwnProperties->SetProperty(&key, &any);
    if (quiet) return;
    switch (key) {
    case kVolumeKey: mDefinitionVolume = static_cast<float>(value) * (1.0f / 1024.0f); break;
    case kHighPassLevelKey: SetHighPassLevel(static_cast<float>(value)); break;
    case kLowPassLevelKey: SetLowPassLevel(static_cast<float>(value)); break;
    }
}

void cTSAudioSoundInstance::SetFloatProperty(uint32_t key, float value, bool)
{
    if (!mOwnProperties.Get()) return;
    gz::AnyFloat32 any(value);
    mOwnProperties->SetProperty(&key, &any);
}

uint32_t cTSAudioSoundInstance::GetUint32Property(uint32_t key)
{
    gz::AnyUint32 any(0);
    if (mOwnProperties.Get() && mOwnProperties->GetPropertyValue(&key, &any)) return any.mValue;
    if (mDefinition.Get() && mDefinition->GetPropertyValue(&key, &any)) return any.mValue;
    return 0;
}

float cTSAudioSoundInstance::GetFloatProperty(uint32_t key)
{
    gz::AnyFloat32 any(0.0f);
    if (mOwnProperties.Get() && mOwnProperties->GetPropertyValue(&key, &any)) return any.mValue;
    if (mDefinition.Get() && mDefinition->GetPropertyValue(&key, &any)) return any.mValue;
    return 0.0f;
}

bool cTSAudioSoundInstance::HasProperty(uint32_t key)
{
    if (mOwnProperties.Get() && mOwnProperties->HasProperty(&key)) return true;
    return mDefinition.Get() && mDefinition->HasProperty(&key);
}

uint32_t cTSAudioSoundInstance::GetPlayingSoundIdLow()
{
    const uint32_t id = GetUint32Property(kPlayingSoundIdLowKey);
    return id ? id : GetSoundIdLow();
}

uint32_t cTSAudioSoundInstance::GetPlayingSoundIdHigh()
{
    const uint32_t id = GetUint32Property(kPlayingSoundIdHighKey);
    return id ? id : GetSoundIdHigh();
}

// ---- place ----

void cTSAudioSoundInstance::SetMinDistance(float distance)
{
    mMinDistance = distance;
    if (mSound3D.Get()) mSound3D->SetMinDistance(distance);
}

void cTSAudioSoundInstance::SetMaxDistance(float distance)
{
    mMaxDistance = distance;
    if (mSound3D.Get()) mSound3D->SetMaxDistance(distance);
}

void cTSAudioSoundInstance::SetExtent(float extent)
{
    mExtent = extent;
    if (mSoundExtent.Get()) mSoundExtent->SetExtent(extent, extent, mManager->Get2C4() * mExtent);
}

void cTSAudioSoundInstance::SetPosition(const Vec3 *position)
{
    if (!mFlags.test(kIs3D)) return;
    mPosition = *position;
    mFlags.set(kPositioned);
}

void cTSAudioSoundInstance::SetDirection(const Vec3 *direction)
{
    if (mFlags.test(kIs3D)) mDirection = Normalized(*direction);
}

// A 3D sound's place: the group's for one with children. Nothing is written for any other sound.
void cTSAudioSoundInstance::GetPosition(Vec3 *out)
{
    if (mFlags.test(kIs3D)) *out = mChildren.empty() ? mPosition : mGroupPosition;
}

void cTSAudioSoundInstance::GetDirection(Vec3 *out)
{
    if (mFlags.test(kIs3D)) *out = mChildren.empty() ? mDirection : mGroupDirection;
}

void cTSAudioSoundInstance::SetRoom(uint32_t room, uint32_t level)
{
    mRoom = room;
    mRoomLevel = level;
    mFlags.set(kRoomSet);
    mRoomScale = GetCachedAudioAmbienceSystem()->GetRoomScale(room);
}

bool cTSAudioSoundInstance::IsOutside() { return static_cast<uint16_t>(mRoom) == 0; }

void cTSAudioSoundInstance::SetOnListenerLevel(bool onLevel)
{
    if (mOnListenerLevel != onLevel) Log(0x7cc, 6, kLevelFmt, this, onLevel);
    mOnListenerLevel = onLevel;
}

// ---- volume, filters, pitch ----

void cTSAudioSoundInstance::SetVolume(float volume, float fadeSeconds)
{
    const float previous = mVolume;
    mVolume = volume;
    if (!IsPlaying()) return;
    const uint32_t target = ToSoundVolume(ComputeVolume());
    if (fadeSeconds == 0.0f) mSound->SetVolume(target);
    else mSound->FadeTo(ToSoundVolume(previous), target, ToUint32(fadeSeconds * kMillisecondsPerSecond), 1);
}

void cTSAudioSoundInstance::FadeVolumeTo(float volume, uint32_t milliseconds)
{
    mVolumeFade.target = volume;
    mVolumeFade.rate = (volume - mVolumeFade.value) / static_cast<float>(milliseconds);
}

void cTSAudioSoundInstance::FadeVolume(float from, float to, uint32_t milliseconds)
{
    mVolumeFade.target = to;
    if (milliseconds == 0) {
        mVolumeFade.value = to;
        return;
    }
    mVolumeFade.rate = (to - from) / static_cast<float>(milliseconds);
    mVolumeFade.value = from;
}

void cTSAudioSoundInstance::SetLowPassLevel(float level)
{
    mLowPassLevel = level / kFullFilter;
    mFlags.set(kLowPassFilter);
}

void cTSAudioSoundInstance::SetHighPassLevel(float level)
{
    mHighPassLevel = level / kFullFilter;
    mFlags.set(kHighPassFilter);
}

void cTSAudioSoundInstance::SetPitch(uint32_t pitch)
{
    SetUint32Property(kPitchKey, pitch, false);
    if (mSound.Get()) mSound->SetPitch(pitch);
}

float cTSAudioSoundInstance::GetCategoryVolume() { return mManager.Get() ? mManager->GetCategoryVolume(mCategory) : 0.0f; }

// The volume the engine sound gets (1 the full one): every fade and attenuation multiplied, in single precision.
float cTSAudioSoundInstance::ComputeVolume()
{
    const float own = GetVolume() * mDefinitionVolume;
    const float category = GetCategoryVolume();
    float volume = category * own * mVolumeFade.value * mPauseFade.value * mGameSpeedVolume;
    if (!HasFlag(kIs3D)) return volume;
    volume *= mListenerAttenuation;
    if (HasChildren()) volume *= mGroupAttenuation;
    if (mManager.Get() && mManager->Get20A()) volume *= mLevelVolume.mCurrent;
    return volume;
}

// 1 up to the smallest distance, falling with the manager's rolloff, 0 beyond the largest.
float cTSAudioSoundInstance::GetDistanceAttenuation(float distance)
{
    if (!mManager.Get()) return 0.0f;
    const float rolloff = mManager->GetRendererFloat();
    if (mMinDistance > distance || rolloff == 0.0f) return 1.0f;
    if (distance > mMaxDistance) return 0.0f;
    return 1.0f / ((distance / mMinDistance - 1.0f) * rolloff + 1.0f);
}

// ---- playing ----

// Starts the engine sound at the computed volume; a failure is logged at the caller's line.
bool cTSAudioSoundInstance::StartSound(uint32_t failureLine)
{
    const uint32_t volume = ToSoundVolume(ComputeVolume());
    if (mSound->Play(volume, HasFlag(kLooping), 1)) return true;
    Log(failureLine, 2, kPlayFailFmt, GetSoundName(), mInstanceId);
    return false;
}

void cTSAudioSoundInstance::LogPlaying(uint32_t line)
{
    const double volume = ComputeVolume();
    const char *const name = GetPlayingSoundName();
    const char *const channel = mManager->GetCategoryLogChannel(GetCategory());
    LogTo(channel, line, 6, kPlayFmt, mInstanceId, name, volume);
}

bool cTSAudioSoundInstance::Play()
{
    if (!mSound.Get()) CreateDefaultSound();
    if (!mSound.Get() || !PrepareDataSource()) return false;

    SetFloatProperty(kPitchScaleKey, 1.0f, false);
    SetFloatProperty(kAppliedPitchScaleKey, 1.0f, false);
    mSound->SetPan(HasProperty(kPanKey) ? GetUint32Property(kPanKey) : kCenterPan);

    const float fadeIn = HasProperty(kFadeInKey) ? static_cast<float>(GetUint32Property(kFadeInKey)) : 0.0f;
    mPauseFade.target = 1.0f;
    if (fadeIn != 0.0f) {
        mPauseFade.rate = 1.0f / fadeIn;
        mPauseFade.value = 0.0f;
    } else {
        mPauseFade.value = 1.0f;
    }

    if (HasProperty(kStreamBufferCountKey)) {
        cRZAutoRefCount<cIGZSndStreamed> streamed;
        if (mSound->QueryInterface(cIGZSndStreamed::kIid, streamed.AsPPVoid()))
            streamed->UnidentifiedSlot4(static_cast<float>(GetUint32Property(kStreamBufferCountKey)));
    }
    if (HasProperty(kStreamBufferSizeKey)) {
        cRZAutoRefCount<cIGZSndStreamed> streamed;
        if (mSound->QueryInterface(cIGZSndStreamed::kIid, streamed.AsPPVoid()))
            streamed->UnidentifiedSlot3(GetUint32Property(kStreamBufferSizeKey));
    }
    if (HasProperty(kStartDelayKey)) {
        mStartDelay = GetUint32Property(kStartDelayKey);
        if (mStartDelay) { // Update starts it (StepStartDelay)
            Log(0x67b, 5, kStartDelayFmt, GetSoundName(), mInstanceId, mStartDelay);
            return true;
        }
    }

    if (!StartSound(0x682)) return false;
    if (HasProperty(kPitchKey)) mSound->SetPitch(GetUint32Property(kPitchKey));
    LogPlaying(0x68e);
    return true;
}

bool cTSAudioSoundInstance::Stop(bool now)
{
    if (!mSound.Get()) return true;
    if (now) {
        mSound->Finish();
    } else if (mSound->IsPlaying()) {
        if (HasProperty(kFadeOutKey)) {
            const uint32_t volume = ToSoundVolume(ComputeVolume());
            mSound->FadeTo(volume, kFadeOutAndStop, GetUint32Property(kFadeOutKey), 1);
        } else {
            mSound->Stop();
        }
    }
    return true;
}

bool cTSAudioSoundInstance::IsPlaying() { return mSound.Get() && mSound->IsPlaying(); }

// Counts the pause under its reason; the first one pauses the sound, at once or after the fade (StepPauseFade). A child is
// left to its master. Returns the count for all reasons.
uint32_t cTSAudioSoundInstance::Pause(uint32_t reason, float fadeSeconds)
{
    if (reason >= kPauseReasonCount) return mPauseCount;
    ++mPauseCount;
    ++mPauseCounts[reason];
    mPauseFadeLeft = ToUint32(fadeSeconds * kMillisecondsPerSecond);
    if (mPauseCount == 1 && !mMaster && mPauseFadeLeft == 0 && mSound.Get()) mSound->Pause(1);
    if (mPauseFadeLeft) {
        mPauseFade.target = 0.0f;
        mPauseFade.rate = (0.0f - mPauseFade.value) / static_cast<float>(mPauseFadeLeft);
    }
    Log(0x444, 6, kPauseFmt, GetSoundName(), reason, mPauseCount, static_cast<double>(mPauseVolume));
    return mPauseCount;
}

uint32_t cTSAudioSoundInstance::Resume(uint32_t reason, float fadeSeconds)
{
    if (reason >= kPauseReasonCount) return mPauseCount;
    if (mPauseCounts[reason] > 0) {
        --mPauseCount;
        --mPauseCounts[reason];
        if (mPauseCount == 0 && !mMaster && mPauseFadeLeft == 0 && mSound.Get()) mSound->Resume();
        mPauseFadeLeft = 0;
        if (fadeSeconds != 0.0f) {
            mPauseFade.target = 1.0f;
            mPauseFade.rate = (1.0f - mPauseFade.value) / (fadeSeconds * kMillisecondsPerSecond);
        }
    }
    Log(0x46f, 6, kResumeFmt, GetSoundName(), reason, mPauseCount, static_cast<double>(mPauseVolume));
    return mPauseCount;
}

bool cTSAudioSoundInstance::IsPaused(uint32_t reason)
{
    return reason < kPauseReasonCount ? mPauseCounts[reason] > 0 : mPauseCount != 0;
}

// Whether the listener's primary point is beyond the sound's largest distance. A sound that would not be heard again (not
// looping, nothing that keeps it) is also asked to stop.
bool cTSAudioSoundInstance::IsOutOfRange()
{
    if (mMaster || !HasFlag(kIs3D) || !HasFlag(kPositioned)) return false;
    const uint32_t category = GetCategory();
    if (category == kCinematic || category == kTelevision) return false;
    Vec3 position, primary;
    GetPosition(&position);
    GetCachedAudioListener()->GetPrimary(&primary.x);
    const bool outOfRange = Distance(primary, position) >= mMaxDistance;
    if (outOfRange && !HasFlag(kLooping) && !HasProperty(kRestartKey) && category != kStereo &&
        category != kStitcher && GetUint32Property(kNeverCutShortKey) == 0)
        PostStopEvent(true);
    return outOfRange;
}

bool cTSAudioSoundInstance::IsSilencedByGameSpeed()
{
    if (!mManager->Get2C1()) return false;
    const uint32_t category = GetCategory();
    if (category == kMusic || category == kUI || category == kCinematic)
        return false;
    return mManager->Get338() < 2;
}

// The manager's completion function on the engine sound, or none.
bool cTSAudioSoundInstance::SetCompletionNotify(bool notify)
{
    if (!mSound.Get()) return false;
    cRZAutoRefCount<cIGZSndCompletionNotification> notification;
    if (!mSound->QueryInterface(cIGZSndCompletionNotification::kIid, notification.AsPPVoid())) return false;
    cRZAutoRefCount<cIGZSndCompletionFunctionObject> completion;
    if (!mManager->QueryInterface(cIGZSndCompletionFunctionObject::kIid, completion.AsPPVoid())) return false;
    const cRZAutoRefCount<cIGZSndCompletionFunctionObject> function(notify ? completion.Get() : nullptr);
    return notification->SetCompletionFunction(function.Get());
}

// Milliseconds until the end time; 0xffffffff for a loop.
uint32_t cTSAudioSoundInstance::GetTimeLeft()
{
    if (HasFlag(kLooping)) return 0xffffffff;
    if (!mManager.Get()) return 0;
    const uint32_t now = mManager->GetElapsed();
    return now <= mEndTime ? mEndTime - now : 0;
}

// The playing data's length in seconds (the master's for a child).
float cTSAudioSoundInstance::GetDuration()
{
    if (mMaster) return mMaster->GetDuration();
    if (IsPlaying() && mDataSource.Get()) {
        if (const SndDataFormat *const format = mDataSource->GetFormat())
            return static_cast<float>(mDataSource->GetSampleCount()) / static_cast<float>(format->mSampleRate);
    }
    Log(0x606, 6, kDurationFailFmt);
    return 0.0f;
}

// The base priority, less for a 3D sound that is far away or about to end.
void cTSAudioSoundInstance::UpdatePriority(uint32_t)
{
    uint32_t priority = mBasePriority;
    if (!mMaster && HasFlag(kIs3D)) {
        const uint32_t left = GetTimeLeft();
        const float ending = left < kPriorityFadeMilliseconds
                                 ? static_cast<float>(left) / static_cast<float>(kPriorityFadeMilliseconds)
                                 : 1.0f;
        priority = ToUint32(static_cast<float>(priority) * ending * mDistanceAttenuation);
    }
    mPriority = priority;
}

// Asks the manager to stop this sound (it does so when it handles the event).
void cTSAudioSoundInstance::PostStopEvent(bool now)
{
    const cRZAutoRefCount<cTSAudioEvent> event(new cTSAudioEvent(kStopEvent));
    event->SetUint32(kStopInstanceKey, GetInstanceId());
    event->SetUint32(kStopNowKey, now);
    mManager->PostEvent(event.Get());
}

// ---- groups ----

bool cTSAudioSoundInstance::AddChild(cITSAudioSoundInstance *child)
{
    if (!child || child->GetMaster()) return false;
    child->SetMaster(this);
    mChildren.push_back(child);
    return true;
}

bool cTSAudioSoundInstance::RemoveChild(cITSAudioSoundInstance *child)
{
    const auto found = std::find(mChildren.begin(), mChildren.end(), child);
    if (found == mChildren.end()) return false;
    child->SetMaster(nullptr);
    mChildren.erase(found);
    return true;
}

// The first child becomes the group's master: it takes this one's engine sound and the other children. The caller checks
// that there is a child (HasChildren).
void cTSAudioSoundInstance::HandOverToFirstChild()
{
    cITSAudioSoundInstance *const first = mChildren.front();
    mChildren.pop_front();
    for (cITSAudioSoundInstance *const child : mChildren) child->SetMaster(first);
    first->TakeOver(this);          // swaps the two child lists
    if (!mChildren.empty()) {       // what the new master had
        ChildList *const children = first->GetChildren();
        children->splice(children->end(), mChildren);
    }
    mSound.Assign(nullptr);
    mSound3D.Assign(nullptr);
    // ORIGINAL-BUG: 0x2316bb keeps its reference on the extent face (+0x40), so the old master still sets the extent of a
    // sound it gave away.
    mSoundEffects.Assign(nullptr);
}

void cTSAudioSoundInstance::StopChildren(bool now)
{
    for (cITSAudioSoundInstance *const child : mChildren) {
        const cRZAutoRefCount<cITSAudioSoundInstance> held(child);
        held->SetMaster(nullptr);
        held->PostStopEvent(now);
    }
    mChildren.clear();
}

void cTSAudioSoundInstance::TakeOver(cITSAudioSoundInstance *from)
{
    mSound.Assign(from->GetSound());
    QuerySoundFaces();
    mDefinition.Assign(from->GetDefinition());
    mOwnProperties.Assign(from->GetOwnProperties());
    mChildren.swap(*from->GetChildren());
    mMaster = nullptr;
}

// A group's master has no extent of its own: its place is the group's middle.
void cTSAudioSoundInstance::SetGroupMode(bool on)
{
    if (on == mFlags.test(kGroupMode)) return;
    if (on) {
        mExtentBeforeGroup = GetExtent();
        SetExtent(0.0f);
        mFlags.set(kGroupMode);
    } else {
        SetExtent(mExtentBeforeGroup);
        mFlags.reset(kGroupMode);
        mGroupAttenuation = 1.0f;
    }
}

// The group's place, filters and reverb: every positioned member's, weighted by its distance from the primary point and by
// how nearly the camera looks along the line to it. (The original also reads the nearest member's position, unused.)
void cTSAudioSoundInstance::BlendGroup(const Vec3 &primary, const Vec3 &cameraPosition, const Vec3 &cameraForward)
{
    Vec3 position{}, direction{};
    float weights = 0.0f, lowPass = 0.0f, highPass = 0.0f, dryLevel = 0.0f, wetLevel = 0.0f;
    float nearest = std::numeric_limits<float>::max();

    SetGroupMode(!mChildren.empty());
    mChildren.push_front(this);
    for (cITSAudioSoundInstance *const member : mChildren) {
        if (!member->HasFlag(kPositioned)) continue;
        const float distance = Distance(member->GetOwnPosition(), primary);
        if (nearest > distance) nearest = distance;
        const Vec3 line = Normalized(Difference(member->GetOwnPosition(), cameraPosition));
        const float along = static_cast<float>(nGZCompGeom::Dot87(&line.x, &cameraForward.x));
        const float weight = static_cast<float>(1.0 / (1.0000000001 - std::fabs(along)) * distance);
        weights += weight;
        AddTo(position, Scaled(member->GetOwnPosition(), weight));
        AddTo(direction, Scaled(member->GetOwnDirection(), weight));
        lowPass += member->GetLowPass() * weight;
        highPass += member->GetHighPass() * weight;
        dryLevel += member->GetDryLevel() * weight;
        wetLevel += member->GetWetLevel() * weight;
    }
    mChildren.pop_front();

    // ORIGINAL-BUG: 0x232bc5 divides by the weights untested: a group with no positioned member gets NaNs.
    mGroupPosition = Divided(position, weights);
    mGroupDirection = Divided(direction, weights);
    mGroupLowPass = lowPass / weights;
    mGroupHighPass = highPass / weights;
    mGroupDryLevel = dryLevel / weights;
    mGroupWetLevel = wetLevel / weights;
    mGroupAttenuation = GetDistanceAttenuation(nearest);
}

// ---- the update ----

void cTSAudioSoundInstance::Update(uint32_t elapsed)
{
    mVolumeFade.Step(static_cast<float>(elapsed));
    mPauseFade.Step(static_cast<float>(elapsed));
    if (mFlags.test(kIs3D)) {
        MeasureDistances();
        if (mFlags.test(kFacingFilter)) MeasureFacing();
        if (mManager.Get()) {
            StepListenerLevel(elapsed);
            EvaluateFilters();
            StepReverb(elapsed);
        }
    }
    StepStartDelay(elapsed);
    if (IsPlaying()) UpdatePlaying();
    UpdatePauses();
    StepPauseFade(elapsed);
}

void cTSAudioSoundInstance::MeasureDistances()
{
    Vec3 primary, secondary;
    GetCachedAudioListener()->GetPoints(&primary.x, &secondary.x);
    const Vec3 position = GetOwnPosition();
    mPrimaryDistance = Distance(position, primary);
    mSecondaryDistance = Distance(position, secondary);
    mGroupAttenuation = 1.0f;
}

// How far the sound is turned towards the camera, on the ground plane.
void cTSAudioSoundInstance::MeasureFacing()
{
    Vec3 cameraPosition, cameraForward, direction;
    GetCachedAudioListener()->GetCameraPosAndForward(&cameraPosition.x, &cameraForward.x);
    GetDirection(&direction);
    cameraForward.z = 0.0f;
    const Vec3 back{-direction.x, -direction.y, -0.0f};
    mFacing = static_cast<float>((nGZCompGeom::Dot87(&back.x, &cameraForward.x) + 1.0) * 0.5);
}

// A sound off the listener's level is muffled, unless the manager does not do levels or it is of category 6.
void cTSAudioSoundInstance::StepListenerLevel(uint32_t elapsed)
{
    mLevelVolume.Step(elapsed);
    mLevelLowPass.Step(elapsed);
    if (mManager->Get20A() && GetCategory() != kCinematic && !IsOnListenerLevel()) {
        mLevelLowPass.SetTarget(mManager->Get2D4());
        mLevelVolume.SetTarget(mManager->Get2D8());
    } else {
        mLevelLowPass.SetTarget(1.0f);
        mLevelVolume.SetTarget(1.0f);
    }
}

// The low pass is the smallest of the manager's curves the flags ask for (and the level's); the high pass has one curve.
void cTSAudioSoundInstance::EvaluateFilters()
{
    float primary = 1.0f, secondary = 1.0f, facing = 1.0f, own = 1.0f;
    if (mFlags.test(kPrimaryDistanceFilter))
        primary = mManager->EvaluateCurve160(std::max(mPrimaryDistance - mMinDistance, 0.0f)) / kFullFilter;
    if (mFlags.test(kSecondaryDistanceFilter))
        secondary = mManager->EvaluateCurve170(std::max(mSecondaryDistance - mMinDistance, 0.0f)) / kFullFilter;
    if (mFlags.test(kFacingFilter)) facing = mManager->EvaluateCurve180(mFacing) / kFullFilter;
    if (mFlags.test(kLowPassFilter)) own = mManager->EvaluateCurve190(mLowPassLevel) / kFullFilter;
    const float level = mManager->Get20A() ? mLevelLowPass.mCurrent : 1.0f;
    const bool highPass = mFlags.test(kHighPassFilter);
    const float highPassValue = highPass ? mManager->EvaluateCurve1A0(mHighPassLevel) / kFullFilter : 1.0f;

    if (mFlags.test(kPrimaryDistanceFilter) || mFlags.test(kSecondaryDistanceFilter) || mFlags.test(kFacingFilter) ||
        mFlags.test(kLowPassFilter))
        mLowPass = std::min(level, std::min(std::min(own, facing), std::min(secondary, primary))) * kFullFilter;
    if (highPass) mHighPass = highPassValue * kFullFilter;
}

// Inside, the wet level goes to the room's; outside, or with the manager's reverb off, to none.
void cTSAudioSoundInstance::StepReverb(uint32_t elapsed)
{
    if (mManager->Get20B()) {
        mDryLevel.Step(elapsed);
        mWetLevel.Step(elapsed);
        mWetLevel.SetTarget(IsOutside() ? 0.0f : mManager->EvaluateCurve1B0(mRoomScale));
    } else {
        mDryLevel.SetTarget(1.0f);
        mWetLevel.SetTarget(0.0f);
    }
}

// Starts a sound Play has put off.
void cTSAudioSoundInstance::StepStartDelay(uint32_t elapsed)
{
    if (mStartDelay == 0) return;
    mStartDelay -= std::min(elapsed, mStartDelay);
    if (mStartDelay != 0) return;
    if (!StartSound(0x3fb)) PostStopEvent(true);
    if (HasProperty(kPitchKey)) mSound->SetPitch(GetUint32Property(kPitchKey));
    LogPlaying(0x407);
}

void cTSAudioSoundInstance::UpdatePlaying()
{
    const bool is3D = mFlags.test(kIs3D);
    if (is3D) PlaceSound();
    SetVolume(GetVolume(), 0.0f);
    if (is3D) {
        ApplyFilters();
        ApplyReverb();
    }
    ApplyGameSpeed();
}

// The attenuations and the engine sound's position (a group's middle).
void cTSAudioSoundInstance::PlaceSound()
{
    if (HasChildren()) {
        Vec3 primary, secondary, cameraPosition, cameraForward;
        GetCachedAudioListener()->GetPoints(&primary.x, &secondary.x);
        GetCachedAudioListener()->GetCameraPosAndForward(&cameraPosition.x, &cameraForward.x);
        BlendGroup(primary, cameraPosition, cameraForward);
    }
    if (mCategory != kAmbience) {
        mDistanceAttenuation = GetDistanceAttenuation(mPrimaryDistance);
        const float lost = 1.0f - GetDistanceAttenuation(mSecondaryDistance);
        mListenerAttenuation = 1.0f - mManager->Get2B8() * lost;
    } else {
        mSecondaryDistance = 0.0f;
        mListenerAttenuation = 1.0f;
    }
    Vec3 position;
    GetPosition(&position);
    mSound3D->SetPosition(position.x, position.y, position.z);
}

// Sends the filters that changed; with the manager's filters off, both are opened.
void cTSAudioSoundInstance::ApplyFilters()
{
    if (!mManager->Get209()) {
        if (mAppliedLowPass != kFullFilter) {
            mAppliedLowPass = kFullFilter;
            mSoundEffects->SetLowPass(0xffff);
        }
        if (mAppliedHighPass != 0.0f) {
            mAppliedHighPass = 0.0f;
            // ORIGINAL-BUG: 0x232231 sends the low pass's value (65535 here), not the 0 that opens the high pass.
            mSoundEffects->SetHighPass(ToUint32(mAppliedLowPass));
        }
        return;
    }
    const float lowPass = HasChildren() ? mGroupLowPass : mLowPass;
    if (lowPass != mAppliedLowPass) {
        mAppliedLowPass = lowPass;
        mSoundEffects->SetLowPass(ToUint32(lowPass));
    }
    const float highPass = HasChildren() ? mGroupHighPass : mHighPass;
    if (highPass != mAppliedHighPass) {
        mAppliedHighPass = highPass;
        mSoundEffects->SetHighPass(ToUint32(highPass));
    }
}

void cTSAudioSoundInstance::ApplyReverb()
{
    const float dryLevel = HasChildren() ? mGroupDryLevel : mDryLevel.mCurrent;
    if (dryLevel != mAppliedDryLevel) {
        mAppliedDryLevel = dryLevel;
        mSoundEffects->SetDryLevel(dryLevel);
    }
    const float wetLevel = HasChildren() ? mGroupWetLevel : mWetLevel.mCurrent;
    // ORIGINAL-BUG: 0x232342 compares the sound's own wet level even when it sends the group's.
    if (mWetLevel.mCurrent != mAppliedWetLevel) {
        mAppliedWetLevel = wetLevel;
        mSoundEffects->SetWetLevel(wetLevel);
    }
}

// Categories 0 and 1 follow the game's speed: volume and pitch by the manager's factors, and at the fast speeds a sound that
// does not loop is faded out once its share of its time is over.
void cTSAudioSoundInstance::ApplyGameSpeed()
{
    const uint32_t category = GetCategory();
    const bool followsSpeed = category == kSfx || category == kVoice;
    float pitchScale = GetFloatProperty(kPitchScaleKey);
    if (followsSpeed) {
        pitchScale *= mManager->Get33C();
        mGameSpeedVolume = mManager->Get340();
    }
    const float applied = GetFloatProperty(kAppliedPitchScaleKey);
    if (IsPaused(kPausedForAnyReason) || applied == pitchScale || !followsSpeed) return;

    SetFloatProperty(kAppliedPitchScaleKey, pitchScale, false);
    mSound->SetPitch(ToUint32(static_cast<float>(GetUint32Property(kPitchKey)) * pitchScale));
    if (mManager->Get338() <= 2 || HasFlag(kLooping) || HasProperty(kRestartKey) ||
        GetUint32Property(kNeverCutShortKey) != 0)
        return;
    const uint32_t ticks = (GetEndTime() - GetStartTime()) / mManager->Get344();
    if (mManager->GetElapsed() > GetStartTime() + ticks) {
        Log(0x3ab, 6, kStoppingFmt, ticks);
        SetUint32Property(kFadeOutKey, 500, false);
        PostStopEvent(false);
    }
}

float cTSAudioSoundInstance::GetFadeOutSeconds()
{
    return HasProperty(kFadeOutKey) ? static_cast<float>(GetUint32Property(kFadeOutKey)) / kMillisecondsPerSecond : 0.0f;
}

// Pauses the sound while it is out of range and while the game's speed silences it.
void cTSAudioSoundInstance::UpdatePauses()
{
    if (HasFlag(kIs3D)) {
        if (IsOutOfRange() && !IsPaused(kPausedOutOfRange)) Pause(kPausedOutOfRange, 0.0f);
        else if (!IsOutOfRange() && IsPaused(kPausedOutOfRange)) Resume(kPausedOutOfRange, 0.0f);
    }
    if (GetCategory() != kMusic) {
        if (IsSilencedByGameSpeed() && !IsPaused(kPausedByGameSpeed)) Pause(kPausedByGameSpeed, GetFadeOutSeconds());
        else if (!IsSilencedByGameSpeed() && IsPaused(kPausedByGameSpeed)) Resume(kPausedByGameSpeed, GetFadeOutSeconds());
    }
}

// The pause Pause put off until its fade is over.
void cTSAudioSoundInstance::StepPauseFade(uint32_t elapsed)
{
    if (mPauseFadeLeft == 0) return;
    mPauseFadeLeft -= std::min(elapsed, mPauseFadeLeft);
    if (mPauseFadeLeft == 0 && mSound.Get()) mSound->Pause(1);
}
