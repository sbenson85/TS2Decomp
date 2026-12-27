// cTSAudioEventHandler (src/audio/cTSAudioEventHandler.h).
#include "audio/cTSAudioEventHandler.h"

#include "audio/cTSAudioAmbienceLog.h" // Report
#include "audio/cTSAudioSoundEvents.h"
#include "audio/cTSAudioSoundManager.h" // cITSAudioSoundManager
#include "gz/cGZAny.h"
#include "gz/cHitTrackPlayerServices.h" // the sound services
#include "gz/cIGZMessage2Standard.h"
#include "ifaces/GscObjectTable.h"
#include "misc/UtilitiesC.h"     // GetCachedServiceObjectC (the sound manager)
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/StringKeyParser.h"  // rzstring::LowerCase
#include "rz/cRZString.h"
#include "sg/SgSystemService.h"
#include "sg/cITSSGSystem.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSSimulator.h"

#include <new>

using audioambience::NameHash;

namespace {

enum EventId : uint32_t {
    kSetPerformanceLevel = 0x2cbf1a2b, // the audio performance level, 0 to 2: footsteps are off at the lowest
    kMusicDipping = 0x8dcc55e7,        // starts (not 0) or stops (0) lowering the other sounds
};
enum EventKey : uint32_t {
    kPerformanceLevelValue = 0xacbf1a9f,
    kMusicDippingValue = 0xadcc5609,
};

// The values a sound is told (the manager's Request42 and Request54).
enum SoundProperty : uint32_t {
    kLowFilterProperty = 0xffbdb196,
    kHighFilterProperty = 0xffa42951,
    kGameSpeedProperty = 0xac19638c,
    kGameSpeedTunableProperty = 0x0dc99afb,
};
constexpr uint32_t kGameSpeedConfig = 0xedc89ac8; // the sound manager's property set for the game's speed (0x2221e8 reads it)

enum MessageId : uint32_t {
    kMsgGameSpeed = 0x86,
    kMsgEventHandlerCheat = 0xac910b06, // the "eh" cheat's (cTSAudioCheats): subscribed to by the constructor, not handled
};

// The categories the sound manager plays sounds in.
enum SoundCategory : uint32_t {
    kSfx = 0,
    kVoice = 1,
    kStereo = 3,
    kMusic = 4,
    kCinematic = 6,
};
constexpr uint32_t kAnyCategory = 0xffffffff;
constexpr float kFullVolume = 1.0f;
constexpr int32_t kNormalGameSpeed = 2;

template <class... A> void Log(uint32_t line, const char *format, A... args)
{
    audioambience::Report("C:\\dev\\sims2remaster\\DL\\TS\\TSAudioD\\source\\TSAudioEventHandler.cpp", line,
                          audioambience::AudioLogChannel(), audioambience::kProblem, format, args...);
}

cITSAudioSoundManager *SoundManager() { return static_cast<cITSAudioSoundManager *>(GetCachedServiceObjectC()); }

bool SameName(NameHash a, NameHash b) { return a.Id() == b.Id(); }

template <size_t Size> bool HasPrefix(const cRZString &name, const char (&prefix)[Size])
{
    return name.StartsWith(prefix, Size - 1, true);
}

SoundCategory CategoryOf(const cRZString &name)
{
    if (HasPrefix(name, "vox")) return kVoice;
    if (HasPrefix(name, "cine")) return kCinematic;
    return kSfx;
}

// The event was sent for an object that has gone since.
bool IsStale(cITSAudioEvent &event, uint32_t objectId)
{
    cIGZMessage2Standard *const message = event.AsMessage();
    return message->HasIGZUnknown() && message->GetIGZUnknown() != TSGlobals()->GetObjectTable()->FindObject(objectId);
}

} // namespace

// ---- construction, cIGZUnknown ----

cTSAudioEventHandler::cTSAudioEventHandler()
{
    mMessageIds.insert(kMsgGameSpeed);
    mMessageIds.insert(kMsgEventHandlerCheat);
}

cTSAudioEventHandler::~cTSAudioEventHandler() noexcept = default;

cTSAudioEventHandler *__cdecl cTSAudioEventHandler::Create() { return new cTSAudioEventHandler; }

cTSAudioEventHandler *__fastcall cTSAudioEventHandlerAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cTSAudioEventHandler;
}

bool cTSAudioEventHandler::QueryInterface(uint32_t riid, void **out)
{
    if (riid == 1 || riid == kHandlerIid) *out = static_cast<cIGZSndEventHandler *>(this);
    else if (riid == cIGZInitShutdown::kIid) *out = static_cast<cIGZInitShutdown *>(this);
    else return false;
    AddRef();
    return true;
}

uint32_t cTSAudioEventHandler::AddRef() { return ++mRefs; }

uint32_t cTSAudioEventHandler::Release()
{
    const uint32_t refs = --mRefs;
    if (refs) return refs;
    delete this;
    return 0;
}

// ---- cIGZInitShutdown ----

bool cTSAudioEventHandler::Init()
{
    const SoundSystemRef soundSystem;
    mSoundSystem.Assign(soundSystem.Get());
    if (!mSoundSystem) return false;
    const SoundManagerRef soundLibrary;
    mSoundLibrary.Assign(soundLibrary.Get());
    if (!mSoundLibrary) return false;
    LoadTuning();
    mSoundSystem->AddEventHandler(this);
    mNormalSpeed = true;
    mFootstepsEnabled = true;
    mMessageIds.AddNotifications(MessageTarget(), nullptr);
    return true;
}

bool cTSAudioEventHandler::Shutdown()
{
    mMessageIds.RemoveNotifications(MessageTarget(), nullptr);
    // ORIGINAL-BUG: the sound system is used unchecked (an Init that found none leaves it null).
    mSoundSystem->RemoveEventHandler(this);
    mSoundLibrary.Assign(nullptr);
    mSoundSystem.Assign(nullptr);
    return true;
}

bool cTSAudioEventHandler::LoadTuning()
{
    audioambience::PropertySetRef tuning;
    if (!audioambience::LoadPropertySet(audioambience::PropertySetKey(audioambience::HashName(cRZString("EventHandler"))),
                                        tuning)) {
        Log(0x1e0, "Failed to load event handler tuning values property set resource.\n");
        return false;
    }
    const auto read = [&](const char *name, float fallback) {
        return tuning ? audioambience::GetFloat(*tuning.Get(), name, fallback) : fallback;
    };
    mSfxDippingVolume = read("sfxdippingvolume", 0.5f);
    mVoiceDippingVolume = read("voxdippingvolume", 0.5f);
    mMusicDippingVolume = read("musicdippingvolume", 0.1f);
    mDippingStartTime = read("dippingstarttime", 0.5f);
    mDippingStopTime = read("dippingstoptime", 5.0f);
    return true;
}

// ---- cIGZMessageTarget2 ----

bool cTSAudioEventHandler::DoMessage(void *message)
{
    if (static_cast<cIGZMessage2 *>(message)->GetType() != kMsgGameSpeed) return false;
    const int32_t speed = static_cast<cITSSimulator *>(TSGlobals()->GetSimulator())->GetGameSpeed();
    int32_t tunable = 1;
    if (auto *const scene = static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService()))
        tunable = static_cast<int32_t>(scene->GetLotTunable(speed));
    gz::AnyUint32 speedValue(static_cast<uint32_t>(speed));
    SoundManager()->Request54(kGameSpeedConfig, kGameSpeedProperty, &speedValue);
    gz::AnyUint32 tunableValue(static_cast<uint32_t>(tunable));
    SoundManager()->Request54(kGameSpeedConfig, kGameSpeedTunableProperty, &tunableValue);
    mNormalSpeed = speed == kNormalGameSpeed;
    return false;
}

// ---- cIGZSndEventHandler ----

bool cTSAudioEventHandler::HandleEvent(cIGZUnknown *event)
{
    cRZAutoRefCount<cITSAudioEvent> audioEvent;
    if (!event->QueryInterface(cITSAudioEvent::kIid, audioEvent.AsPPVoid())) return false;
    switch (audioEvent->GetEventId()) {
    case soundevent::kStart:
    case soundevent::kStop:
        return OnSoundEvent(*audioEvent.Get());
    case kSetPerformanceLevel: {
        const uint32_t value = audioEvent->GetUint32(kPerformanceLevelValue);
        if (value <= 2) mFootstepsEnabled = value != 0;
        return false;
    }
    case kMusicDipping:
        if (audioEvent->GetUint32(kMusicDippingValue)) StartDipping();
        else StopDipping();
        return true;
    default:
        return false;
    }
}

void cTSAudioEventHandler::StartDipping()
{
    SoundManager()->Request20(kMusic, mMusicDippingVolume, mDippingStartTime);
    SoundManager()->Request20(kStereo, mMusicDippingVolume, mDippingStartTime);
    SoundManager()->Request20(kVoice, mVoiceDippingVolume, mDippingStartTime);
    SoundManager()->Request20(kSfx, mSfxDippingVolume, mDippingStartTime);
}

void cTSAudioEventHandler::StopDipping()
{
    for (const SoundCategory category : {kMusic, kStereo, kVoice, kSfx})
        SoundManager()->Request20(category, kFullVolume, mDippingStopTime);
}

// True for a sound that is a command; nothing is done here for the two about dipping.
bool cTSAudioEventHandler::OnSoundEvent(cITSAudioEvent &event)
{
    constexpr char kStopPrefix[] = "stop_"; // "stop_<name>" stops the sound <name>

    bool starting = event.GetEventId() == soundevent::kStart;
    cRZString name;
    event.GetText(soundevent::kName, &name);
    rzstring::LowerCase(name);
    uint32_t instance = event.GetUint32(soundevent::kInstance);
    const uint32_t objectId = event.HasUint32(soundevent::kObjectId) ? event.GetUint32(soundevent::kObjectId) : 0;
    if (IsStale(event, objectId)) {
        Log(0xdc, "Rejecting audio event for %s because the object it was started on is invalid.\n", name.ToChar());
        return false;
    }
    if (HasPrefix(name, "stereo")) return false; // the music manager's
    if (HasPrefix(name, "foot") && !(mNormalSpeed && mFootstepsEnabled)) return false;
    if (HasPrefix(name, kStopPrefix)) {
        if (!starting) {
            Log(0xf6, "Stopping a stop event (%s)\n", name.ToChar());
            return false;
        }
        starting = false;
        name.mString.erase(0, sizeof(kStopPrefix) - 1);
    }

    const NameHash hash = audioambience::HashName(name);
    if (SameName(hash, ts2_rva_10cc470)) {
        SoundManager()->Request31(false, kAnyCategory);
        return true;
    }
    if (SameName(hash, ts2_rva_10cc478) || SameName(hash, ts2_rva_10cc480)) return true;
    if (objectId != 0) instance *= objectId;
    if (starting) StartSound(event, name, hash, instance, objectId);
    else SoundManager()->Request27(instance, false);
    return false;
}

void cTSAudioEventHandler::StartSound(cITSAudioEvent &event, const cRZString &name, NameHash hash, uint32_t instance,
                                      uint32_t objectId)
{
    if (TSGlobals()->TestingCheatsEnabled()) SoundManager()->Request59(&name, hash.instance, hash.resource);
    SoundManager()->Request25(hash.instance, hash.resource, instance, objectId, CategoryOf(name), false);
    // ORIGINAL-BUG: without a position in the event, the sound is placed at whatever was in the memory.
    float position[3];
    event.GetVector3(soundevent::kPosition, position);
    SoundManager()->Request34(instance, position);
    if (event.HasUint32(soundevent::kLowFilter))
        SoundManager()->Request42(instance, kLowFilterProperty, event.GetUint32(soundevent::kLowFilter), false);
    if (event.HasUint32(soundevent::kHighFilter))
        SoundManager()->Request42(instance, kHighFilterProperty, event.GetUint32(soundevent::kHighFilter), false);
    if (event.HasUint32(soundevent::kRoom) && event.HasSint32(soundevent::kLevel))
        SoundManager()->Request50(instance, event.GetUint32(soundevent::kRoom),
                                  event.GetSint32(soundevent::kLevel));
}
