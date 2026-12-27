// cTSAudioSoundManager's request workers and the handlers of the events that carry the requests (lane 261224l;
// src/audio/cTSAudioSoundManager.h). They run on the sound renderer's thread. RVAs are 1.18.0.187.
#include "audio/cTSAudioSoundManager.h"

#include "app/AppInit.h" // GetAppOptionList
#include "audio/cTSAudioEvent.h"
#include "audio/cTSAudioSoundInstance.h"
#include "audio/cTSAudioSoundManagerEvents.h"
#include "gz/cAbstractBehaviorTypeMT.h" // cIAbstractBehaviorType
#include "gz/cGZMessageServer2.h"       // cIGZMessageServer2
#include "gz/cGZPersistResourceManager.h"
#include "gz/cGZPropertySet.h"
#include "gz/cGZSndMgr.h"
#include "gz/cGZSndSys.h"
#include "gz/cHitTrackPlayerServices.h" // GetCachedHitMan
#include "gz/cIGZCOM.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistDBSegmentDirectoryFiles.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cTSObject.h"
#include "rz/RZMessageServer.h" // GetCachedMessageServer
#include "rz/RZTextParse.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals, ScopedRef
#include "rz/StaticGetters.h"    // GZCOM
#include "rz/cRZFileName.h"
#include "rz/cRZIniFile.h" // rzini::TrimBoth
#include "rz/cRZString.h"
#include "rz/cRZTextFile.h"
#include "sg/SGUtilities.h" // FindNodeByName
#include "ts/cITSVisualEffectFull.h"
#include "ts/cTSCatalog.h" // GZStringList, ProductRef
#include "ts/cTSCommonSystem.h"
#include "ts/cTSEffectsManager.h"

#include <bit>
#include <cstdint>
#include <cstdlib>
#include <optional>

namespace {

using namespace sound_manager;
using SoundRef = cRZAutoRefCount<cITSAudioSoundInstance>;
using Sound = cTSAudioSoundInstance; // its flags and pause reasons

// The properties of a sound's definition (and its own) the manager goes by.
enum SoundProperty : uint32_t {
    kLoopKey = 0xfff7b8df,           // not 0: the sound repeats
    k3DKey = 0xffcc156f,             // not 0: it has a place in the world
    kNearDistanceKey = 0xffaab623,   // the least and the greatest distance it is heard at
    kFarDistanceKey = 0xffa6a614,
    kExtentKey = 0xff0150f2,         // a float
    kChanceKey = 0xffe1cf85,         // percent
    kRetriggerKey = 0xff303b1b,      // a RetriggerPolicy
    kPitchKey = 0xff099db2,          // the sample rate
    kPitchScaleProperty = 0x0c433334,        // a float
    kAppliedPitchScaleProperty = 0xff3071b9, // a float
    kStartFlagKey = 0x0dcc3083,      // StartSound's flag, for the next start
    kRestartKey = 0xfffbd55d, // the sound starts again when it ends, and gives no room to others
    kSurvivesObjectKey = 0x4edbf805, // not 0: StopSoundsForObject leaves it alone
};

// What PlayNewSound does with a sound that has the instance id already.
enum RetriggerPolicy : uint32_t {
    kReplace = 0,
    kStopNow = 1,
    kKeepPlaying = 2, // and one like it of the same object keeps a new one from starting
    kReplaceToo = 3,  // the same as kReplace: neither PlayNewSound (0x220d0a) nor StartSound tells them apart
};

// The sound categories the manager treats apart (log channels: cTSAudioSoundManager::GetCategoryLogChannel).
enum SoundCategory : uint32_t {
    kSfx = 0,
    kVoice = 1,
    kAmbience = 2,
    kStereo = 3,
    kMusic = 4,
    kUI = 5,
    kCinematic = 6,
    kTelevision = 7,
    kStitcher = 8,
    kCategoryCount = 9,
};
constexpr uint32_t kAnyCategory = 0xffffffff;

constexpr uint32_t kSoundInstanceClass = 0x2d8ccccc;
constexpr uint32_t kSndDataSourceIid = 0x3afd825f;
constexpr uint32_t kCanvasEvent = 0x1b637474;
constexpr const char *kFootstepPrefix = "foot_";
constexpr const char *kFootstepLogChannel = "TSAudioFootsteps ";
constexpr const char *kSoundMissingFmt = "Failed to find sound instance(%08x)\n";
constexpr const char *kAllocateFailFmt = "Failed to allocate voice for instance(%08x)\n";
constexpr const char *kInitFailFmt = "Failed to initialize sound(%s) instance(%08x)\n";
constexpr const char *kSameObjectFmt = "Sound request %s ignored because another instance is playing for the same object.";
constexpr const char *kStopFmt = "Stop Event : %s SoundId(0x%llx) InstanceId(%08x)\n";

constexpr float kMillisecondsPerSecond = 1000.0f;

// Counts a walk over the sounds.
class SoundWalk {
public:
    explicit SoundWalk(uint32_t &depth) : mDepth(depth) { ++mDepth; }
    ~SoundWalk() { --mDepth; }
    SoundWalk(const SoundWalk &) = delete;
    SoundWalk &operator=(const SoundWalk &) = delete;

private:
    uint32_t &mDepth;
};

using Vec3 = cITSAudioSoundInstance::Vec3;
const Vec3 *AsVec3(const float *point) { return reinterpret_cast<const Vec3 *>(point); }

uint32_t CategoryBit(uint32_t category) { return 1u << (category & 31); }

// Music, stereo, television and stitched sounds play on without a place of their own among the others.
bool IsStreamCategory(cITSAudioSoundInstance *sound)
{
    return sound->GetCategory() == kMusic || sound->GetCategory() == kStereo || sound->GetCategory() == kStitcher ||
           sound->GetCategory() == kTelevision;
}

bool HaveSameSoundId(cITSAudioSoundInstance *a, cITSAudioSoundInstance *b)
{
    return a->GetSoundIdLow() == b->GetSoundIdLow() && a->GetSoundIdHigh() == b->GetSoundIdHigh();
}

uint64_t SoundIdOf(cITSAudioSoundInstance *sound)
{
    return static_cast<uint64_t>(sound->GetSoundIdHigh()) << 32 | sound->GetSoundIdLow();
}

const char *NameOf(cITSAudioSoundManager *manager, cITSAudioSoundInstance *sound)
{
    const uint32_t idHigh = sound->GetSoundIdHigh();
    return manager->GetSoundName(sound->GetSoundIdLow(), idHigh);
}

// A sound's message for the framework's message server.
cRZAutoRefCount<cITSAudioEvent> NewSoundMessage(uint32_t type)
{
    const cRZAutoRefCount<cITSAudioEvent> message(new cTSAudioEvent);
    message->AsMessage()->SetType(type);
    return message;
}
void PostMessage(cITSAudioEvent *message)
{
    static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessagePost(message->AsMessage(), false);
}

// The event's argument, or false when it has none.
bool OptionalFlag(cITSAudioEvent *event, uint32_t key) { return event->HasUint32(key) && event->GetUint32(key) != 0; }

} // namespace

SoundRef cTSAudioSoundManager::FindSound(uint32_t instance)
{
    const auto found = mSoundsById.find(instance);
    return SoundRef(found != mSoundsById.end() ? found->second : nullptr);
}

// ---- making and dropping sounds ----

// 0x21d262. The map's reference and the caller's are taken apart from the new object's own.
bool cTSAudioSoundManager::AllocateSound(uint32_t instance, cITSAudioSoundInstance **out)
{
    if (!out || !instance || mSoundsById.contains(instance)) return false;
    SoundRef sound;
    if (!static_cast<uint8_t>(GZCOM()->GetClassObject(kSoundInstanceClass, cITSAudioSoundInstance::kIid, sound.AsPPVoid()))) {
        Log(0xaec, 2, "Failed to create sound instance.\n");
        return false;
    }
    sound->SetSoundManager(this);
    sound->AddRef();
    sound->SetSoundIdLow(instance);
    sound->SetSoundIdHigh(0);
    sound->SetInstanceId(instance);
    sound->SetVolume(1.0f, 0.0f);
    sound->SetMinDistance(2.0f);
    sound->SetMaxDistance(64.0f);
    sound->SetFlag(Sound::kPrimaryDistanceFilter);
    sound->SetFlag(Sound::kSecondaryDistanceFilter);
    sound->AddRef();
    *out = sound.Get();
    mSoundsById[instance] = sound.Get();
    mSounds.push_back(sound);
    return true;
}

// 0x21d3ff.
bool cTSAudioSoundManager::CreateSoundOfClass(uint32_t idLow, uint32_t idHigh, uint32_t instance, uint32_t classId,
                                              uint32_t iid, void **out)
{
    if (!instance) instance = NewInstanceId();
    if (mSoundsById.contains(instance)) StopSound(instance, true, false);
    SoundRef sound;
    if (!AllocateSound(instance, sound.AsOut())) {
        Log(0xbcc, 2, kAllocateFailFmt, instance);
        return false;
    }
    sound->SetSoundIdLow(idLow);
    sound->SetSoundIdHigh(idHigh);
    if (!sound->CreateSound(classId)) {
        RemoveSound(instance);
        return false;
    }
    return sound->GetSoundEmitter()->QueryInterface(iid, out);
}

// 0x21d4ff.
bool cTSAudioSoundManager::CreateSoundWithDefinition(uint32_t idLow, uint32_t idHigh, uint32_t instance,
                                                     cIGZUnknown *definition)
{
    if (!instance) instance = NewInstanceId();
    if (mSoundsById.contains(instance)) StopSound(instance, true, false);
    SoundRef sound;
    if (!AllocateSound(instance, sound.AsOut())) {
        Log(0xbac, 2, kAllocateFailFmt, instance);
        return false;
    }
    sound->SetSoundIdLow(idLow);
    sound->SetSoundIdHigh(idHigh);
    if (!sound->SetDefinition(definition)) {
        RemoveSound(instance);
        return false;
    }
    return true;
}

// 0x21db90.
bool cTSAudioSoundManager::RemoveSound(uint32_t instance)
{
    const SoundRef sound = FindSound(instance);
    if (!sound) return false;
    sound->SetCompletionNotify(false);
    ForgetSound(sound.Get());
    mSoundsById.erase(instance);
    sound->Shutdown();
    sound->Release(); // the map's reference
    return true;
}

// 0x21fc5a.
void cTSAudioSoundManager::ForgetSound(cITSAudioSoundInstance *sound)
{
    const SoundWalk walk(mUpdateSoundsDepth);
    for (auto it = mSounds.begin(); it != mSounds.end(); ++it)
        if (it->Get() == sound) {
            mSounds.erase(it);
            return;
        }
}

// ---- playing ----

// 0x220d0a.
bool cTSAudioSoundManager::PlayNewSound(uint32_t idLow, uint32_t idHigh, uint32_t instance, uint32_t object,
                                     uint32_t category, bool flag)
{
    if (!instance) instance = NewInstanceId();
    if (const SoundRef old = FindSound(instance)) {
        switch (old->GetUint32Property(kRetriggerKey)) {
        case kReplace:
        case kReplaceToo:
            if (old->HasFlag(Sound::kLooping) || old->IsPaused(Sound::kPausedForAnyReason))
                StopSound(instance, false, false);
            else
                RemoveSound(instance);
            break;
        case kStopNow: StopSound(instance, true, false); break;
        case kKeepPlaying: return true;
        default: break;
        }
    }
    SoundRef sound;
    if (!AllocateSound(instance, sound.AsOut())) {
        Log(0xb88, 2, "Failed to allocate voice for sound(%s) instance(%08x)\n", GetSoundName(idLow, idHigh), instance);
        return false;
    }
    sound->SetSoundIdLow(idLow);
    sound->SetSoundIdHigh(idHigh);
    sound->SetUserData(object);
    if (!sound->Init()) {
        StopSound(instance, false, false);
        Log(0xb96, 2, kInitFailFmt, GetSoundName(idLow, idHigh), instance);
        return false;
    }
    return StartSound(instance, object, category, flag);
}

// 0x220eec.
bool cTSAudioSoundManager::StartSound(uint32_t instance, uint32_t object, uint32_t category, bool flag)
{
    if (!instance) return false;
    const SoundRef sound = FindSound(instance);
    if (!sound) {
        Log(0xbfa, 2, kSoundMissingFmt, instance);
        return false;
    }
    const auto ignore = [&](uint32_t line, const char *reason) {
        Log(line, 6, reason, NameOf(this, sound.Get()));
        StopSound(instance, false, false);
        return true;
    };

    const char *const name = NameOf(this, sound.Get());
    if (!IsFootstep(name)) {
        const uint64_t id = SoundIdOf(sound.Get());
        Log(0xc04, 5, "Start Event: %s SoundId(0x%llx) InstanceId(%08x) objectId(%08x)\n", name, id, sound->GetInstanceId(),
            object);
    } else {
        const uint64_t id = SoundIdOf(sound.Get());
        LogTo(kFootstepLogChannel, 0xc08, 5, "Start Event:%s SoundId(0x%llx) InstanceId(%08x) objectId(%08x)\n", name, id,
              sound->GetInstanceId(), object);
    }

    // What the definition and the caller say about it.
    if (sound->GetUint32Property(kLoopKey)) sound->SetFlag(Sound::kLooping);
    if (sound->GetUint32Property(k3DKey)) sound->SetFlag(Sound::kIs3D);
    sound->SetUint32Property(kStartFlagKey, flag, false);
    sound->SetStartTime(mElapsed);
    sound->SetEndTime(0xffffffff);
    sound->SetCategory(category);
    sound->SetUserData(object);
    if (!sound->HasFlag(Sound::kLooping) && !IsStreamCategory(sound.Get()) && !sound->GetUint32Property(kRestartKey))
        sound->SetFlag(Sound::kDroppable);
    if (sound->HasFlag(Sound::kIs3D)) {
        if (sound->HasProperty(kNearDistanceKey))
            sound->SetMinDistance(static_cast<float>(sound->GetUint32Property(kNearDistanceKey)));
        if (sound->HasProperty(kFarDistanceKey))
            sound->SetMaxDistance(static_cast<float>(sound->GetUint32Property(kFarDistanceKey)));
        // A sound of no object is on the listener's level, unless the object's setting says otherwise.
        const float noObject = object == 0 ? 1.0f : 0.0f;
        bool onListenerLevel = true;
        if (sound->GetCategory() != kCinematic) {
            float setting = noObject;
            if (HasConfigProperty(sound->GetUserData(), kOnListenerLevelKey)) {
                gz::AnyFloat32 value(0.0f);
                GetConfigProperty(sound->GetUserData(), kOnListenerLevelKey, &value);
                setting = value.mValue;
            }
            onListenerLevel = setting != 0.0f;
        }
        sound->SetOnListenerLevel(onListenerLevel);
    }

    // The reasons not to start it.
    if (GetCategoryVolume(category) == 0.0f && sound->HasFlag(Sound::kDroppable))
        return ignore(0xc4c, "Sound request %s ignored because group volume is silent.\n");
    if (Get338() > 2 && sound->GetCategory() == kVoice && ObjectHasSound(sound.Get(), true)) return ignore(0xc58, kSameObjectFmt);
    if (sound->GetUint32Property(kRetriggerKey) && sound->GetUint32Property(kRetriggerKey) == kKeepPlaying &&
        ObjectHasSound(sound.Get(), false))
        return ignore(0xc66, kSameObjectFmt);
    if (sound->GetUint32Property(kChanceKey)) {
        const uint32_t chance = sound->GetUint32Property(kChanceKey);
        const int32_t roll = std::rand() * 100 / RAND_MAX;
        if (chance < static_cast<uint32_t>(roll)) {
            StopSound(instance, false, false);
            Log(0xc75, 6, "Sound request %s ignored because of random probability %d%%.\n", NameOf(this, sound.Get()), roll);
            return true;
        }
    }

    // The tuning's sample rates: a fixed one, and for effects and voices a change in percent.
    const auto forceSampleRate = [&](uint32_t rate) {
        if (rate) sound->SetUint32Property(kPitchKey, rate, false);
    };
    // ORIGINAL-BUG: a voice is changed by the effects' percentage; its own only says whether to (0x2214b1).
    const auto adjustSampleRate = [&](float wanted) {
        if (wanted == 0.0f) return;
        const float percent = mAdjustSampleRates[0];
        const float rate = static_cast<float>(sound->GetUint32Property(kPitchKey));
        sound->SetUint32Property(kPitchKey, static_cast<uint32_t>(static_cast<int64_t>(rate * percent / 100.0f + rate)), false);
    };
    switch (category) {
    case kSfx:
    case kUI:
    case kTelevision:
    case kStitcher:
        forceSampleRate(mForceSampleRates[0]);
        adjustSampleRate(mAdjustSampleRates[0]);
        break;
    case kVoice:
        forceSampleRate(mForceSampleRates[1]);
        adjustSampleRate(mAdjustSampleRates[1]);
        break;
    case kStereo:
    case kMusic: forceSampleRate(mForceSampleRates[2]); break;
    case kAmbience: forceSampleRate(mForceSampleRates[3]); break;
    default: break;
    }

    const uint32_t categoryBit = CategoryBit(category);
    if ((mPausedCategories & categoryBit) && sound->HasFlag(Sound::kDroppable))
        return ignore(0xca9, "Sound request %s ignored because the group it belongs to is paused.\n");

    // It joins a playing sound with the same id (one that repeats, or on the caller's word), or plays by itself if there is
    // room or it makes some.
    SoundRef twin;
    const bool found = FindPlayingTwin(sound.Get(), instance, twin.AsOut());
    if (found && (twin->HasFlag(Sound::kLooping) || flag)) {
        twin->AddChild(sound.Get());
    } else {
        sound->SetFloatProperty(kPitchScaleProperty, 1.0f, false);
        const uint32_t playing = mPlayingGroupSoundCount + mPlayingSpecialSoundCount;
        bool room = true;
        if (mPlayingCountsByCategory[category] > GetMaxSoundsInCategory(category)) {
            sound->UpdatePriority(mElapsed);
            room = MakeRoomFor(category, sound.Get());
        } else if (category != kStitcher && playing > GetMaxSounds()) {
            sound->UpdatePriority(mElapsed);
            room = MakeRoomFor(kAnyCategory, sound.Get());
        }
        if (!room) {
            StopSound(instance, false, false);
            return false;
        }
        ++mPlayingCountsByCategory[category];
        if (sound->HasFlag(Sound::kLooping))
            ++mPlayingSpecialSoundCount;
        else
            ++mPlayingGroupSoundCount;
        if (!sound->Play()) {
            StopSound(instance, false, false);
            const uint32_t id = sound->GetInstanceId();
            Log(0xceb, 2, "Failed to play sound(%s) instance(%08x)\n", NameOf(this, sound.Get()), id);
            return false;
        }
    }

    // It is on: its pauses, its end, and those who want to know.
    float extent = sound->GetFloatProperty(kExtentKey);
    if (extent == 0.0f) extent = 1.0f;
    sound->SetExtent(extent);
    sound->SetFlag(Sound::kStarted);
    if (mPausedCategories & categoryBit) sound->Pause(0, 0.0f);
    if (sound->IsSilencedByGameSpeed()) {
        Log(0xd01, 6, "Sound %s paused for simulator speed.\n", NameOf(this, sound.Get()));
        sound->Pause(Sound::kPausedByGameSpeed, 0.0f);
    }
    sound->SetCompletionNotify(true);
    const float duration = sound->GetDuration() * kMillisecondsPerSecond;
    sound->SetEndTime(mElapsed + static_cast<uint32_t>(static_cast<int64_t>(duration)));
    if (sound->HasFlag(Sound::kIs3D)) {
        const auto message = NewSoundMessage(kSoundPlaysMessage);
        message->SetUint32(kObjectKey, sound->GetUserData());
        message->SetUint32(kInstanceKey, sound->GetInstanceId());
        message->SetUint32(kCategoryKey, sound->GetCategory());
        message->SetFloat(kMinDistanceKey, sound->GetMinDistance());
        message->SetUint32(kFlagKey, 1);
        PostMessage(message.Get());
    }
    const uint32_t id = sound->GetInstanceId();
    const uint32_t idHigh = sound->GetSoundIdHigh();
    mRenderer->PostEvent(kSoundStartedNotice, sound->GetSoundIdLow(), idHigh, id, 0);
    return true;
}

// 0x221c1e.
bool cTSAudioSoundManager::StopSound(uint32_t instance, bool now, bool finished)
{
    const SoundRef sound = FindSound(instance);
    if (!sound) return false;
    if (sound->HasFlag(Sound::kIs3D)) {
        const auto message = NewSoundMessage(kSoundPlaysMessage);
        message->SetUint32(kObjectKey, sound->GetUserData());
        message->SetUint32(kInstanceKey, sound->GetInstanceId());
        message->SetUint32(kFlagKey, 0);
        PostMessage(message.Get());
    }
    sound->SetCompletionNotify(false);
    const bool ended = sound->HasFlag(Sound::kLooping) || finished;
    mRenderer->PostEvent(kSoundStoppedNotice, instance, sound->HasFlag(Sound::kStarted), ended, 0);

    // Its children go on without it, or stop with it.
    if (!sound->HasChildren())
        sound->Stop(now);
    else if (sound->IsPlaying())
        sound->HandOverToFirstChild();
    else
        sound->StopChildren(true);
    if (sound->GetMaster()) sound->GetMaster()->RemoveChild(sound.Get());

    if (ended && sound->HasProperty(kRestartKey) && sound->GetUint32Property(kRestartKey)) {
        sound->Shutdown();
        if (!sound->Init()) {
            // ORIGINAL-BUG: a looping sound that can never be initialized again is stopped here without end (0x221e48).
            StopSound(sound->GetInstanceId(), false, false);
            const uint32_t id = sound->GetInstanceId();
            Log(0xd76, 2, kInitFailFmt, NameOf(this, sound.Get()), id);
            return false;
        }
        const bool flag = sound->GetUint32Property(kStartFlagKey) != 0;
        const uint32_t category = sound->GetCategory();
        const uint32_t object = sound->GetUserData();
        return StartSound(sound->GetInstanceId(), object, category, flag);
    }

    sound->Shutdown();
    RemoveSound(instance);
    const char *const name = NameOf(this, sound.Get());
    if (!IsFootstep(name)) {
        const uint64_t id = SoundIdOf(sound.Get());
        Log(0xd8c, 5, kStopFmt, name, id, sound->GetInstanceId());
    } else {
        const uint64_t id = SoundIdOf(sound.Get());
        LogTo(kFootstepLogChannel, 0xd90, 5, kStopFmt, name, id, sound->GetInstanceId());
    }
    return true;
}

// 0x222000.
bool cTSAudioSoundManager::StopPlayback(uint32_t instance, bool now)
{
    const SoundRef sound = FindSound(instance);
    if (!sound) return false;
    sound->SetCompletionNotify(false);
    sound->Stop(now);
    return true;
}

// 0x221a18. A stop may take any number of sounds out of the list, so the search starts over after each one.
void cTSAudioSoundManager::StopAllSounds(bool now, uint32_t categories)
{
    const auto findNext = [&]() {
        for (const SoundRef &listed : mSounds) {
            const SoundRef sound = listed;
            if (categories & CategoryBit(sound->GetCategory())) return sound;
        }
        return SoundRef();
    };
    while (const SoundRef sound = findNext()) {
        if (StopSound(sound->GetInstanceId(), now, false)) continue;
        cRZString text;
        const uint32_t instance = sound->GetInstanceId();
        text.Sprintf("Failed to stop sound %s in _StopAllSounds. Found instance %08x in list but not allocation map.\n",
                     NameOf(this, sound.Get()), instance);
        // ORIGINAL-BUG: the text is the format of the log line (0x221b12), so a '%' in the sound's name is read as one.
        Log(0xfd6, 2, text.ToChar());
        ForgetSound(sound.Get());
    }
}

// 0x221b59.
bool cTSAudioSoundManager::StopSoundsForObject(uint32_t object, bool now)
{
    Log(0xdb9, 5, "StopAllSoundsForObject %08x\n", object);
    const SoundWalk walk(mUpdateSoundsDepth);
    for (const SoundRef &listed : mSounds) {
        const SoundRef sound = listed;
        if (sound->GetUserData() == object && !sound->GetUint32Property(kSurvivesObjectKey)) sound->PostStopEvent(now);
    }
    return true;
}

// 0x21f0cc.
bool cTSAudioSoundManager::PauseSound(uint32_t instance, bool pause, float fadeSeconds)
{
    const SoundRef sound = FindSound(instance);
    if (!sound) return false;
    if (pause)
        sound->Pause(0, fadeSeconds);
    else
        sound->Resume(0, fadeSeconds);
    return sound->IsPaused(Sound::kPausedForAnyReason);
}

// 0x21f000.
bool cTSAudioSoundManager::PauseCategories(bool pause, uint32_t categories)
{
    if (pause)
        mPausedCategories |= categories;
    else
        mPausedCategories &= ~categories;
    {
        const SoundWalk walk(mUpdateSoundsDepth);
        for (const SoundRef &listed : mSounds) {
            const SoundRef sound = listed;
            if (categories & CategoryBit(sound->GetCategory())) PauseSound(sound->GetInstanceId(), pause, 0.0f);
        }
    }
    SetFloatPropertyOnAll(kAppliedPitchScaleProperty, 1.0f, true);
    return true;
}

// 0x21fc9e. What was playing and should go on is played again; the rest is told to stop.
void cTSAudioSoundManager::RestartSounds()
{
    const SoundWalk walk(mUpdateSoundsDepth);
    for (const SoundRef &sound : mSounds) {
        if (sound->IsPlaying()) continue;
        if (sound->HasFlag(Sound::kLooping) || IsStreamCategory(sound.Get())) {
            sound->Stop(true);
            sound->Shutdown();
            sound->Init();
            sound->Play();
        } else {
            sound->PostStopEvent(true);
        }
    }
}

// ---- what a sound may take ----

uint32_t cTSAudioSoundManager::GetMaxSounds() { return mMaxSounds[mPerformanceLevel]; }
uint32_t cTSAudioSoundManager::GetMaxSoundsInCategory(uint32_t category) { return mMaxSoundsByGroup[mPerformanceLevel][category]; }

// 0x21dc83.
cITSAudioSoundInstance *cTSAudioSoundManager::FindLeastImportantSound(uint32_t category)
{
    const SoundWalk walk(mUpdateSoundsDepth);
    cITSAudioSoundInstance *found = nullptr;
    uint32_t lowest = 0xffffffff;
    for (const SoundRef &sound : mSounds) {
        const uint32_t own = sound->GetCategory();
        if (category != kAnyCategory && own != category) continue;
        if (own == kMusic || own == kStereo || own == kCinematic || own == kTelevision || own == kStitcher) continue;
        if (sound->HasFlag(Sound::kLooping) || sound->HasProperty(kRestartKey)) continue;
        sound->UpdatePriority(mElapsed);
        if (!sound->IsPlaying() || sound->IsPaused(Sound::kPausedForAnyReason)) continue;
        if (sound->GetPriority() < lowest) {
            lowest = sound->GetPriority();
            found = sound.Get();
        }
    }
    return found;
}

// 0x21d7ab.
bool cTSAudioSoundManager::MakeRoomFor(uint32_t category, cITSAudioSoundInstance *sound)
{
    const SoundRef least(FindLeastImportantSound(category));
    if (!least) return false;
    const uint32_t leastPriority = least->GetPriority();
    if (leastPriority >= sound->GetPriority()) return false;
    Log(0xd2b, 6, "Sound %s was stopped because it has a lower priority than another sound.\n", NameOf(this, least.Get()));
    least->PostStopEvent(false);
    return true;
}

// 0x21d99a.
bool cTSAudioSoundManager::ObjectHasSound(cITSAudioSoundInstance *sound, bool anySound)
{
    const SoundWalk walk(mUpdateSoundsDepth);
    for (const SoundRef &other : mSounds) {
        if (other.Get() == sound || (!anySound && !HaveSameSoundId(other.Get(), sound))) continue;
        if (other->GetUserData() == sound->GetUserData()) return true;
    }
    return false;
}

// 0x21d8ca.
bool cTSAudioSoundManager::FindPlayingTwin(cITSAudioSoundInstance *sound, uint32_t, cITSAudioSoundInstance **out)
{
    if (!sound || !out) return false;
    *out = nullptr;
    const SoundWalk walk(mUpdateSoundsDepth);
    for (const SoundRef &other : mSounds) {
        if (other.Get() == sound || !HaveSameSoundId(other.Get(), sound) || other->GetMaster() || !other->IsPlaying()) continue;
        *out = other.Get();
        other->AddRef();
        return true;
    }
    return false;
}

// ---- a sound's settings ----

// 0x220af9.
bool cTSAudioSoundManager::SetSoundPosition(uint32_t instance, const float *position)
{
    const SoundRef sound = FindSound(instance);
    if (!sound) return false;
    sound->SetPosition(AsVec3(position));
    return true;
}

// 0x2208dc.
bool cTSAudioSoundManager::SetSoundDirection(uint32_t instance, const float *direction)
{
    const SoundRef sound = FindSound(instance);
    if (!sound) return false;
    sound->SetDirection(AsVec3(direction));
    return true;
}

// 0x2222ec.
void cTSAudioSoundManager::PlaceSound(uint32_t instance, const float *position, const float *direction, uint32_t room,
                                      uint32_t level, bool onListenerLevel)
{
    const SoundRef sound = FindSound(instance);
    if (!sound) return;
    sound->SetPosition(AsVec3(position));
    if (sound->HasFlag(Sound::kFacingFilter)) sound->SetDirection(AsVec3(direction));
    sound->SetRoom(room, level);
    sound->SetOnListenerLevel(onListenerLevel);
}

// 0x220741.
void cTSAudioSoundManager::SetSoundRoom(uint32_t instance, uint32_t room, int32_t level)
{
    if (const SoundRef sound = FindSound(instance)) sound->SetRoom(room, static_cast<uint32_t>(level));
}

// 0x220b67.
bool cTSAudioSoundManager::SetSoundVolume(uint32_t instance, float volume, float fadeSeconds)
{
    const SoundRef sound = FindSound(instance);
    if (!sound) return false;
    sound->SetVolume(volume, fadeSeconds);
    sound->SetFlag(Sound::kVolumeSet);
    return true;
}

// 0x2206ca.
void cTSAudioSoundManager::SetSoundPitchScale(uint32_t instance, float scale)
{
    if (const SoundRef sound = FindSound(instance)) sound->SetFloatProperty(kPitchScaleProperty, scale, false);
}

// 0x22029e.
void cTSAudioSoundManager::SetSoundDistances(uint32_t instance, float minDistance, float maxDistance)
{
    if (const SoundRef sound = FindSound(instance)) {
        sound->SetMinDistance(minDistance);
        sound->SetMaxDistance(maxDistance);
    }
}

// 0x2201f9.
void cTSAudioSoundManager::SetSoundLowPassLevel(uint32_t instance, float level)
{
    if (const SoundRef sound = FindSound(instance)) sound->SetLowPassLevel(level);
}

// 0x2200ae.
void cTSAudioSoundManager::SetSoundHighPassLevel(uint32_t instance, float level)
{
    if (const SoundRef sound = FindSound(instance)) sound->SetHighPassLevel(level);
}

// 0x2207ea.
void cTSAudioSoundManager::SetObjectLowPassLevel(uint32_t object, float level)
{
    for (const SoundRef &sound : mSounds)
        if (sound->GetUserData() == object) sound->SetLowPassLevel(level);
}

// 0x2207ac.
void cTSAudioSoundManager::SetObjectHighPassLevel(uint32_t object, float level)
{
    for (const SoundRef &sound : mSounds)
        if (sound->GetUserData() == object) sound->SetHighPassLevel(level);
}

// 0x220bf5.
bool cTSAudioSoundManager::SetSoundUint32Property(uint32_t instance, uint32_t key, uint32_t value, bool quiet)
{
    const SoundRef sound = FindSound(instance);
    if (!sound) return false;
    sound->SetUint32Property(key, value, quiet);
    return true;
}

// 0x21ff8d.
bool cTSAudioSoundManager::SetSoundFloatProperty(uint32_t instance, uint32_t key, float value, bool quiet)
{
    const SoundRef sound = FindSound(instance);
    if (!sound) return false;
    sound->SetFloatProperty(key, value, quiet);
    return true;
}

// 0x21fef0.
bool cTSAudioSoundManager::SetFloatPropertyOnAll(uint32_t key, float value, bool quiet)
{
    const SoundWalk walk(mUpdateSoundsDepth);
    for (const SoundRef &sound : mSounds) sound->SetFloatProperty(key, value, quiet);
    return true;
}

// 0x22094a.
bool cTSAudioSoundManager::SetSoundPlaylist(uint32_t instance, cITSAudioSoundPlaylist *playlist)
{
    if (!instance) return false;
    const SoundRef sound = FindSound(instance);
    if (!sound) {
        Log(0xab4, 2, kSoundMissingFmt, instance);
        return false;
    }
    sound->SetPlaylist(playlist);
    return true;
}

// 0x220835.
bool cTSAudioSoundManager::SetSoundDataSource(uint32_t instance, cIGZSndDataSource *source)
{
    if (!instance) return false;
    const SoundRef sound = FindSound(instance);
    if (!sound) {
        Log(0xaca, 2, kSoundMissingFmt, instance);
        return false;
    }
    sound->SetDataSource(source);
    return true;
}

// 0x2209f1.
void cTSAudioSoundManager::SetSoundObject(uint32_t instance, uint32_t object)
{
    const SoundRef sound = FindSound(instance);
    if (!sound) return;
    sound->SetUserData(object);
    const auto message = NewSoundMessage(kSoundObjectMessage);
    message->SetUint32(kObjectKey, sound->GetUserData());
    message->SetUint32(kInstanceKey, sound->GetInstanceId());
    message->SetFloat(kMinDistanceKey, sound->GetMinDistance());
    PostMessage(message.Get());
}

// ---- asking about one ----

// 0x21dd75.
float cTSAudioSoundManager::GetSoundDuration(uint32_t instance)
{
    const SoundRef sound = FindSound(instance);
    return sound ? sound->GetDuration() : 0.0f;
}

// 0x21dde7.
bool cTSAudioSoundManager::FindSoundEmitter(uint32_t instance, bool master, void **out)
{
    SoundRef sound = FindSound(instance);
    if (!sound) return false;
    if (master && sound->GetMaster()) sound.Assign(sound->GetMaster());
    cIGZSnd *const emitter = sound->GetSoundEmitter();
    if (!emitter) return false;
    emitter->AddRef();
    *out = emitter;
    return true;
}

// 0x220c98.
bool cTSAudioSoundManager::IsSoundPlaying(uint32_t instance)
{
    const SoundRef sound = FindSound(instance);
    return sound && sound->IsPlaying();
}

// 0x21e9e5.
bool cTSAudioSoundManager::IsInstancePlaying(uint32_t instance)
{
    const auto found = mSoundsById.find(instance);
    return found != mSoundsById.end() && found->second->IsPlaying();
}

// ---- volumes, performance, the game's state ----

// 0x220269.
bool cTSAudioSoundManager::FadeMasterVolume(float target, float seconds)
{
    mMasterFade.target = target;
    mMasterFade.rate = (target - mMasterFade.value) / (seconds * kMillisecondsPerSecond);
    return true;
}

// 0x21d882.
bool cTSAudioSoundManager::FadeCategoryVolume(uint32_t category, float target, float seconds)
{
    if (category >= kCategoryCount) return false;
    AudioRamp &fade = mCategoryFades[category];
    fade.target = target;
    fade.rate = (target - fade.value) / (seconds * kMillisecondsPerSecond);
    return true;
}

// 0x220062.
bool cTSAudioSoundManager::SetCategoryVolume(uint32_t category, float volume)
{
    if (category >= kCategoryCount) return false;
    mCategoryVolumes[category] = volume;
    if (category == kSfx) {
        mCategoryVolumes[kUI] = volume;
        mCategoryVolumes[kTelevision] = volume;
        mCategoryVolumes[kStitcher] = volume;
    } else if (category == kMusic) {
        mCategoryVolumes[kStereo] = volume;
    }
    return true;
}

// 0x22001a.
void cTSAudioSoundManager::EnableCategory(uint32_t category, bool enabled)
{
    if (category >= kCategoryCount) return;
    mCategoryEnabled[category] = enabled;
    if (category == kSfx) {
        mCategoryEnabled[kUI] = enabled;
        mCategoryEnabled[kTelevision] = enabled;
        mCategoryEnabled[kStitcher] = enabled;
    } else if (category == kVoice) {
        mCategoryEnabled[kCinematic] = enabled;
    } else if (category == kMusic) {
        mCategoryEnabled[kStereo] = enabled;
    }
}

// 0x21ff2c.
void cTSAudioSoundManager::SetPerformanceLevel(uint32_t level)
{
    mPerformanceLevel = level;
    if (mRenderer) mRenderer->SetTimerPeriod(mTimerPeriods[level]);
    if (level == 0) {
        mFiltersEnabled = 0;
        mReverbEnabled = 0;
    } else if (level == 1) {
        mFiltersEnabled = 1;
        mReverbEnabled = 0;
    } else if (level == 2) {
        mFiltersEnabled = 1;
        mReverbEnabled = 1;
    }
}

void cTSAudioSoundManager::SetLotLoaded(bool on) { mLotLoaded = on; }
void cTSAudioSoundManager::SetIgnoreGameSpeed(bool on) { mIgnoreGameSpeed = on; }

// 0x22012b.
void cTSAudioSoundManager::SetConfigProperty(uint32_t set, uint32_t key, void *value)
{
    auto found = mConfigSets.find(set);
    if (found == mConfigSets.end()) {
        const cRZAutoRefCount<cIGZPropertySetUint32> properties(new cGZPropertySetUint32);
        mConfigSets[set] = properties;
        found = mConfigSets.find(set);
    }
    found->second->SetProperty(&key, value);
}

// ---- names ----

// 0x21ea18: each line of a "lookup.txt" gives a sound id its file ("0x... = name"): an .xml file is a track, a sample file
// a sample. The first name an id gets stays; an id in both maps is reported.
bool cTSAudioSoundManager::LoadNameMaps()
{
    constexpr uint32_t kSoundDirectories = 0xccbe1c05;
    constexpr int32_t kNotFound = -1;
    mUseNameMaps = false;
    mTrackNames.clear();
    mSampleNames.clear();
    GZStringList directories;
    appinit::GetAppOptionList(kSoundDirectories, &directories, 1, 1, -1);
    for (auto directory = directories.rbegin(); directory != directories.rend(); ++directory) {
        cRZString path(directory->c_str());
        path.mString.append("lookup.txt");
        cRZTextFile file(path);
        if (!file.Exists()) continue;
        if (!file.Open(1, 2, 1)) {
            Log(0x12c9, 2, "%s exists, but failed to open.\n", path.ToChar());
            return false;
        }
        cRZString line; // the file name, once the id is split off
        while (file.ReadLine(line)) {
            cRZString key;
            line.SplitAt('=', key);
            rzini::TrimBoth(key);
            rzini::TrimBoth(line);
            if (!key.StartsWith("0x", 2, true)) {
                Log(0x12dc, 2, "The file %s contains legacy key information, please rebuild your lookup file.\n", path.ToChar());
                return false;
            }
            const uint64_t id = rztext::ParseInt64(key.ToChar());
            cRZFileName name(line);
            const auto hasExtension = [&](const char *extension) {
                return name.GetExtensionSplit()->Find(extension, 0, false) != kNotFound;
            };
            const auto add = [&](AudioNameMap &names, AudioNameMap &others, uint32_t logLine, const char *clash) {
                cRZString fileName;
                if (!names.contains(id)) names[id].s.mString = name.GetFileName(&fileName)->mString;
                if (others.contains(id))
                    Log(logLine, 2, clash, name.GetFileName(&fileName)->ToChar(), others[id].s.ToChar());
            };
            if (hasExtension("xml"))
                add(mTrackNames, mSampleNames, 0x12ee, "%s already exists in sample names resource map as %s.\n");
            else if (hasExtension("mp3") || hasExtension("xa") || hasExtension("spx") || hasExtension("wav"))
                add(mSampleNames, mTrackNames, 0x1303, "%s already exists in track names resource map as %s.\n");
        }
        file.Close();
    }
    mUseNameMaps = true;
    return true;
}

// 0x21aa3b.
bool cTSAudioSoundManager::IsFootstep(const char *soundName)
{
    return cRZString(soundName).StartsWith(kFootstepPrefix, 5, false);
}

// 0x21efa5.
bool cTSAudioSoundManager::FindRegisteredName(uint32_t idLow, uint32_t idHigh, cRZString *out)
{
    const auto found = mRegisteredNames.find(uint64_t(idHigh) << 32 | idLow);
    if (found == mRegisteredNames.end()) return false;
    out->mString = found->second.s.mString;
    return true;
}

// 0x21fba9.
bool cTSAudioSoundManager::RegisterName(const cIGZString *name, uint32_t idLow, uint32_t idHigh)
{
    const uint64_t id = uint64_t(idHigh) << 32 | idLow;
    if (mRegisteredNames.contains(id)) return false;
    const cRZString text(*name);
    mRegisteredNames[id].s.mString = text.mString;
    return true;
}

// 0x21fd55: the first of the HIT manager's segments that has the id under one of the sound types; the name comes from the
// segment's directory face.
bool cTSAudioSoundManager::FindFileName(uint32_t idLow, uint32_t idHigh, cIGZString *out)
{
    static constexpr uint32_t kSoundTypes[] = {0x0b8d821a, 0x0b9eb87e, 0x2026960b};
    const cRZAutoRefCount<cIHitMan> hitMan(GetCachedHitMan());
    if (!hitMan) return false;
    const cRZAutoRefCount<cIGZPersistResourceManager> resources(static_cast<cIGZPersistResourceManager *>(
        CachedServiceGetter<ts2_rva_10f51a8, kPersistResourceManagerService, kPersistResourceManagerIid>()));
    if (!resources) return false;
    for (const auto &entry : *hitMan->GetSegments()) {
        const uint32_t group = hitMan->GetSegmentGroup(entry.second.Get());
        for (const uint32_t type : kSoundTypes) {
            const cGZPersistResourceKey key = {type, group, idLow, idHigh};
            cRZAutoRefCount<cIGZPersistDBSegment> segment;
            if (!resources->FindSegmentWithKey(key, segment.AsOut())) continue;
            cRZAutoRefCount<cIGZPersistDBSegmentDirectoryFiles> directory;
            if (segment->QueryInterface(cIGZPersistDBSegmentDirectoryFiles::kIid, directory.AsPPVoid()))
                return directory->GetFileName(&key, out);
        }
    }
    return false;
}

// 0x21d654: the headline is put at the object's head, or at its "root_trans" node, or at the model itself.
void cTSAudioSoundManager::ShowMissingSound(uint32_t object)
{
    constexpr uint32_t kModelClass = 0xfa1c39f7, kModelIid = 0xfa1c39ed;
    constexpr int32_t kSkippedNodeFlag = 0xf;
    constexpr uint32_t kPlaceResource = 2;
    if (!mShowMissingSounds) return;
    const AudioRef found(static_cast<cIGZUnknown *>(TSGlobals()->GetObjectTable()->FindObject(object)));
    if (!found) return;
    ProductRef model;
    if (!As<ifaces::cTSObject>(found.Get())->QueryModelInterface(kModelClass, kModelIid, model.Reset())) return;
    auto *const root = reinterpret_cast<nGZSceneGraph::cICompositionTreeNode *>(model.Get());
    auto *place = nGZSceneGraph::FindNodeByName("head", root, kSkippedNodeFlag);
    if (!place) place = nGZSceneGraph::FindNodeByName("root_trans", root, kSkippedNodeFlag);
    void *const at = place ? static_cast<void *>(place) : static_cast<void *>(root);

    cRZAutoRefCount<nTSSG::cITSVisualEffectFull> headline;
    bool made;
    {
        // ORIGINAL-BUG: the common system is used without a null check.
        cRZAutoRefCount<cITSCommonSystem> common;
        QueryServiceInto<0x8af76dc8, cITSCommonSystem::kIid>(common.AsPPVoid());
        made = static_cast<cITSEffectsManager *>(common->GetEffectsManager())
                   ->CreateVisualEffect("uiHeadlineGroup_MissingSound", headline.AsPPVoid());
    }
    if (!made) return;
    headline->SetResource(kPlaceResource, static_cast<cIGZUnknown *>(at));
    headline->StartEffect(0);
}

// ---- the renderer's events ----

// 0x21de95.
bool cTSAudioSoundManager::OnCreateSoundOfClass(cITSAudioEvent *event)
{
    auto *const out = std::bit_cast<void **>(event->GetUint32(kOutKey));
    const uint32_t iid = event->GetUint32(kInterfaceKey);
    const uint32_t classId = event->GetUint32(kClassKey);
    const uint32_t instance = event->GetUint32(kInstanceKey);
    const uint32_t idHigh = event->GetUint32(kSoundIdHighKey);
    return CreateSoundOfClass(event->GetUint32(kSoundIdLowKey), idHigh, instance, classId, iid, out);
}

// 0x21def7. The definition is asked for the event's interface (0x0bc7957d), not a property set's; CreateSoundWithDefinition
// takes any object, and what it gets may be null.
bool cTSAudioSoundManager::OnCreateSoundWithDefinition(cITSAudioEvent *event)
{
    const AudioRef object(event->AsMessage()->GetIGZUnknown());
    AudioRef definition;
    object->QueryInterface(cITSAudioEvent::kIid, definition.AsPPVoid());
    const uint32_t instance = event->GetUint32(kInstanceKey);
    const uint32_t idHigh = event->GetUint32(kSoundIdHighKey);
    return CreateSoundWithDefinition(event->GetUint32(kSoundIdLowKey), idHigh, instance, definition.Get());
}

// 0x21dfae.
bool cTSAudioSoundManager::OnFadeCategoryVolume(cITSAudioEvent *event)
{
    const float seconds = event->GetFloat(kFadeSecondsKey);
    const float target = event->GetFloat(kVolumeKey);
    FadeCategoryVolume(event->GetUint32(kCategoryKey), target, seconds);
    return true;
}

// 0x21dff1.
bool cTSAudioSoundManager::OnGameActive(cITSAudioEvent *event)
{
    const bool active = event->GetUint32(kFlagKey) != 0;
    if (active != mGameActive) {
        mGameActive = active;
        PauseCategories(!active, 0xffffffff);
    }
    return true;
}

// 0x21e02d.
bool cTSAudioSoundManager::OnRemoveSound(cITSAudioEvent *event) { return RemoveSound(event->GetUint32(kInstanceKey)); }

// 0x21e04a.
bool cTSAudioSoundManager::OnGetDuration(cITSAudioEvent *event)
{
    const uint32_t instance = event->GetUint32(kInstanceKey);
    auto *const out = std::bit_cast<float *>(event->GetUint32(kOutKey));
    if (!out) return false;
    *out = GetSoundDuration(instance);
    return true;
}

// 0x21e087.
bool cTSAudioSoundManager::OnGetEmitter(cITSAudioEvent *event)
{
    auto *const out = std::bit_cast<void **>(event->GetUint32(kOutKey));
    const bool master = event->GetUint32(kFlagKey) != 0;
    return FindSoundEmitter(event->GetUint32(kInstanceKey), master, out);
}

// 0x21e0ca: the renderer's listener is put between the camera's point and the point it looks at, by the tuning's scalar.
bool cTSAudioSoundManager::OnMoveListener(cITSAudioEvent *event)
{
    mServiceWord |= 1;
    Vec3 point, top, front, secondary;
    event->GetVector3(kListenerPointKey, &point.x);
    event->GetVector3(kListenerTopKey, &top.x);
    event->GetVector3(kListenerFrontKey, &front.x);
    event->GetVector3(kListenerSecondaryPointKey, &secondary.x);
    const float scalar = mListenerAttenuationPositionsScalar;
    const Vec3 between = {(point.x - secondary.x) * scalar + secondary.x, (point.y - secondary.y) * scalar + secondary.y,
                          (point.z - secondary.z) * scalar + secondary.z};
    const auto asSnd = [](const Vec3 &v) { return reinterpret_cast<const cGZSndVec3 *>(&v); };
    mVoiceService->SetPositionB(asSnd(point));
    mVoiceService->SetListener(asSnd(between), asSnd(top), asSnd(front));
    return true;
}

// 0x21e1ac.
bool cTSAudioSoundManager::OnPauseCategories(cITSAudioEvent *event)
{
    const uint32_t categories = event->GetUint32(kCategoriesKey);
    return PauseCategories(event->GetUint32(kFlagKey) != 0, categories);
}

// 0x21e1e2.
bool cTSAudioSoundManager::OnPauseSound(cITSAudioEvent *event)
{
    const float fadeSeconds = event->GetFloat(kFadeSecondsKey);
    const bool pause = event->GetUint32(kFlagKey) != 0;
    return PauseSound(event->GetUint32(kInstanceKey), pause, fadeSeconds);
}

// 0x21e228.
bool cTSAudioSoundManager::OnSetFloatProperty(cITSAudioEvent *event)
{
    const bool quiet = event->GetUint32(kFlagKey) != 0;
    const float value = event->GetFloat(kPropertyValueKey);
    const uint32_t key = event->GetUint32(kPropertyKeyKey);
    SetSoundFloatProperty(event->GetUint32(kInstanceKey), key, value, quiet);
    return true;
}

// 0x21e27d.
bool cTSAudioSoundManager::OnSetCategoryVolume(cITSAudioEvent *event)
{
    const float volume = event->GetFloat(kVolumeKey);
    SetCategoryVolume(event->GetUint32(kCategoryKey), volume);
    return false;
}

// 0x21e2b0.
bool cTSAudioSoundManager::OnSetHighPassLevel(cITSAudioEvent *event)
{
    const float level = event->GetFloat(kFilterLevelKey);
    SetSoundHighPassLevel(event->GetUint32(kInstanceKey), level);
    return true;
}

// 0x21e2e3.
bool cTSAudioSoundManager::OnSetLowPassLevel(cITSAudioEvent *event)
{
    const float level = event->GetFloat(kFilterLevelKey);
    SetSoundLowPassLevel(event->GetUint32(kInstanceKey), level);
    return true;
}

// 0x21e316.
bool cTSAudioSoundManager::OnFadeMasterVolume(cITSAudioEvent *event)
{
    const float seconds = event->GetFloat(kFadeSecondsKey);
    FadeMasterVolume(event->GetFloat(kVolumeKey), seconds);
    return false;
}

// 0x21e34c.
bool cTSAudioSoundManager::OnSetDistances(cITSAudioEvent *event)
{
    const float maxDistance = event->GetFloat(kMaxDistanceKey);
    const float minDistance = event->GetFloat(kMinDistanceKey);
    SetSoundDistances(event->GetUint32(kInstanceKey), minDistance, maxDistance);
    return true;
}

// 0x21e38f.
bool cTSAudioSoundManager::OnSetPitchScale(cITSAudioEvent *event)
{
    const float scale = event->GetFloat(kPitchScaleKey);
    SetSoundPitchScale(event->GetUint32(kInstanceKey), scale);
    return true;
}

// 0x21e3c2.
bool cTSAudioSoundManager::OnSetRoom(cITSAudioEvent *event)
{
    const int32_t level = event->GetSint32(kLevelKey);
    const uint32_t room = event->GetUint32(kRoomKey);
    SetSoundRoom(event->GetUint32(kInstanceKey), room, level);
    return true;
}

// 0x21e3ff: the object id comes under the instance's key.
bool cTSAudioSoundManager::OnSetObjectHighPassLevel(cITSAudioEvent *event)
{
    const float level = event->GetFloat(kFilterLevelKey);
    SetObjectHighPassLevel(event->GetUint32(kInstanceKey), level);
    return true;
}

// 0x21e432: the same.
bool cTSAudioSoundManager::OnSetObjectLowPassLevel(cITSAudioEvent *event)
{
    const float level = event->GetFloat(kFilterLevelKey);
    SetObjectLowPassLevel(event->GetUint32(kInstanceKey), level);
    return true;
}

// 0x21e465.
bool cTSAudioSoundManager::OnSetDataSource(cITSAudioEvent *event)
{
    const AudioRef object(event->AsMessage()->GetIGZUnknown());
    cRZAutoRefCount<cIGZSndDataSource> source;
    object->QueryInterface(kSndDataSourceIid, source.AsPPVoid());
    return SetSoundDataSource(event->GetUint32(kInstanceKey), source.Get());
}

// 0x21e502.
bool cTSAudioSoundManager::OnSetPlaylist(cITSAudioEvent *event)
{
    const AudioRef object(event->AsMessage()->GetIGZUnknown());
    cRZAutoRefCount<cITSAudioSoundPlaylist> playlist;
    object->QueryInterface(cITSAudioSoundPlaylist::kIid, playlist.AsPPVoid());
    return SetSoundPlaylist(event->GetUint32(kInstanceKey), playlist.Get());
}

// 0x21e59f.
bool cTSAudioSoundManager::OnSetPosition(cITSAudioEvent *event)
{
    Vec3 position;
    if (!event->GetVector3(kPositionKey, &position.x)) return false;
    return SetSoundPosition(event->GetUint32(kInstanceKey), &position.x);
}

// 0x21e5e2.
bool cTSAudioSoundManager::OnSetVolume(cITSAudioEvent *event)
{
    const float fadeSeconds = event->GetFloat(kFadeSecondsKey);
    const float volume = event->GetFloat(kVolumeKey);
    return SetSoundVolume(event->GetUint32(kInstanceKey), volume, fadeSeconds);
}

// 0x21e623.
bool cTSAudioSoundManager::OnSetUint32Property(cITSAudioEvent *event)
{
    const bool quiet = event->GetUint32(kFlagKey) != 0;
    const uint32_t value = event->GetUint32(kPropertyValueKey);
    const uint32_t key = event->GetUint32(kPropertyKeyKey);
    SetSoundUint32Property(event->GetUint32(kInstanceKey), key, value, quiet);
    return true;
}

// 0x21e675.
bool cTSAudioSoundManager::OnIsSoundPlaying(cITSAudioEvent *event)
{
    const uint32_t instance = event->GetUint32(kInstanceKey);
    auto *const out = std::bit_cast<bool *>(event->GetUint32(kOutKey));
    if (!out) return false;
    *out = IsSoundPlaying(instance);
    return true;
}

// 0x21e6b2: a sound that starts with a position gets it.
bool cTSAudioSoundManager::OnPlaySound(cITSAudioEvent *event)
{
    const uint32_t idHigh = event->HasUint32(kSoundIdHighKey) ? event->GetUint32(kSoundIdHighKey) : 0;
    const bool flag = event->GetUint32(kFlagKey) != 0;
    const uint32_t category = event->GetUint32(kCategoryKey);
    const uint32_t object = event->GetUint32(kObjectKey);
    const uint32_t instance = event->GetUint32(kInstanceKey);
    if (!PlayNewSound(event->GetUint32(kSoundIdLowKey), idHigh, instance, object, category, flag)) return false;
    return !event->HasVector3(kPositionKey) || OnSetPosition(event);
}

// 0x21e751.
bool cTSAudioSoundManager::OnStartSound(cITSAudioEvent *event)
{
    const bool flag = event->GetUint32(kFlagKey) != 0;
    const uint32_t category = event->GetUint32(kCategoryKey);
    const uint32_t object = event->GetUint32(kObjectKey);
    if (!StartSound(event->GetUint32(kInstanceKey), object, category, flag)) return false;
    return !event->HasVector3(kPositionKey) || OnSetPosition(event);
}

// 0x21e7c1.
bool cTSAudioSoundManager::OnStopSoundsForObject(cITSAudioEvent *event)
{
    const bool now = OptionalFlag(event, kFlagKey);
    return StopSoundsForObject(event->GetUint32(kObjectKey), now);
}

// 0x21e80e.
bool cTSAudioSoundManager::OnStopSound(cITSAudioEvent *event)
{
    const bool finished = OptionalFlag(event, kFinishedKey);
    const bool now = event->GetUint32(kFlagKey) != 0;
    return StopSound(event->GetUint32(kInstanceKey), now, finished);
}

// 0x21e870.
bool cTSAudioSoundManager::OnStopSoundsPlaying(cITSAudioEvent *event)
{
    const uint32_t idLow = event->GetUint32(kSoundIdLowKey);
    const uint32_t idHigh = event->GetUint32(kSoundIdHighKey);
    const SoundWalk walk(mUpdateSoundsDepth);
    for (const SoundRef &sound : mSounds)
        if (sound->GetPlayingSoundIdLow() == idLow && sound->GetPlayingSoundIdHigh() == idHigh) sound->PostStopEvent(false);
    return true;
}

// 0x21e8f5.
bool cTSAudioSoundManager::OnStopPlayback(cITSAudioEvent *event)
{
    const bool now = event->GetUint32(kFlagKey) != 0;
    return StopPlayback(event->GetUint32(kInstanceKey), now);
}

// 0x21e92b.
bool cTSAudioSoundManager::OnPlaceSound(cITSAudioEvent *event)
{
    Vec3 position, direction;
    event->GetVector3(kPositionKey, &position.x);
    event->GetVector3(kDirectionKey, &direction.x);
    const bool onListenerLevel = event->GetUint32(kOnListenerLevelKey) != 0;
    const int32_t level = event->GetSint32(kPlaceLevelKey);
    const uint32_t room = event->GetUint32(kPlaceRoomKey);
    PlaceSound(event->GetUint32(kInstanceKey), &position.x, &direction.x, room, static_cast<uint32_t>(level), onListenerLevel);
    return true;
}

// ---- the behaviour type's event registry ----

namespace {
std::optional<nGZEvent::cEventAttributeMap> gRegistry;
bool gClassEventsRegistered;
} // namespace

// 0x21b370: built on first use as a copy of the base's registry; a non-zero `id` then stores `*attribute` under it.
nGZEvent::cEventAttributeMap *__cdecl cTSAudioSoundManager::RegistryFor(uint32_t id, const nGZEvent::cEventAttribute *attribute)
{
    RegisterClassEvents();
    if (!gRegistry) gRegistry.emplace(*nGZEvent::cAbstractBehaviorType::Registry());
    if (id) (*gRegistry)[id] = *attribute;
    return &*gRegistry;
}

// 0x21805c: the base's events into the base's registry, then the class's own (0x21886d, 0x218889) into this one.
void __cdecl cTSAudioSoundManager::RegisterClassEvents()
{
    if (gClassEventsRegistered) return;
    gClassEventsRegistered = true;
    nGZEvent::cAbstractBehaviorType::RegisterBaseEvents();
    const nGZEvent::cEventAttribute canvasEvent = {kCanvasEvent, "CanvasEvent", 1, 0x7b637514, 2, 4};
    RegistryFor(kCanvasEvent, &canvasEvent);
}

void cTSAudioSoundManager::ResetRegistryForTest()
{
    gRegistry.reset();
    gClassEventsRegistered = false;
}
