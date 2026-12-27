// cTSAudioSoundStitcherManager: see cTSAudioSoundStitcherManager.h. The game built this module for size (/O1).
#include "audio/cTSAudioSoundStitcherManager.h"

#include "audio/cEventModifiers.h" // kStitcherStart
#include "audio/cTSAudioAmbienceLog.h"
#include "audio/cTSAudioAmbienceProperties.h"
#include "audio/cTSAudioEvent.h"
#include "audio/cTSAudioSoundManagerEvents.h"
#include "audio/cTSAudioSoundStitcherMessages.h"
#include "gz/cGZSndSys.h"
#include "gz/cHitTrackPlayerServices.h" // SoundSystemRef
#include "gz/cIGZMessage2Standard.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cTSObject.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/StringKeyParser.h"  // ParseNumber
#include "rz/cRZString.h"
#include "rz/nGZLog.h" // StoreCurrentThreadId

namespace {

constexpr const char *kSourceFile = "C:\\dev\\sims2remaster\\DL\\TS\\TSAudioD\\source\\TSAudioSoundStitcherManager.cpp";
constexpr const char *kStitcherLogChannel = "stitcher";

constexpr uint32_t kStopAllStitchersEvent = 0x0ef3afc9; // from StopAllSounds on another thread
constexpr uint32_t kStandardMessageIid = 0x65297976;    // cIGZMessage2Standard
// DoMessage (0x2331be) stops all sounds for both.
constexpr uint32_t kMsgLotUnloaded = 0xb5, kMsgNeighborhoodLoaded = 0xb6;

constexpr uint32_t kUpdateMilliseconds = 20;
constexpr uint32_t kMaxPlayers = 8;

// Takes the next entry off the front of a comma-separated list; empty ones do not count. False when there is none left.
bool TakeEntry(cRZString &list, cRZString &entry)
{
    while (list.SplitAt(',', entry) && entry.IsEmpty()) {}
    return !entry.IsEmpty();
}

} // namespace

cTSAudioSoundStitcherManager::cTSAudioSoundStitcherManager()
{
    mMessageIds.insert({stitcher::kSetAttributeMessage, kMsgNeighborhoodLoaded, kMsgLotUnloaded});
}

cTSAudioSoundStitcherManager::~cTSAudioSoundStitcherManager() noexcept = default;

cTSAudioSoundStitcherManager *__cdecl cTSAudioSoundStitcherManager::Create() { return new cTSAudioSoundStitcherManager; }

bool cTSAudioSoundStitcherManager::QueryInterface(uint32_t riid, void **out)
{
    if (riid == cITSAudioSoundStitcherManager::kIid) *out = static_cast<cITSAudioSoundStitcherManager *>(this);
    else if (riid == kEventHandlerIid) *out = static_cast<cIGZSndEventHandler *>(this);
    else return cRZUnknown::QueryInterface(riid, out);
    AddRef();
    return true;
}

bool cTSAudioSoundStitcherManager::Init()
{
    audioambience::PropertySetRef tuning;
    const cGZPersistResourceKey key = audioambience::PropertySetKey(audioambience::HashName(cRZString("StitcherManager")));
    if (!audioambience::LoadPropertySet(key, tuning)) {
        audioambience::Report(kSourceFile, 0x60, audioambience::AudioLogChannel(), audioambience::kProblem,
                              "Failed to load sound stitcher tuning values property set resource.\n");
        return false;
    }

    cRZString bands;
    audioambience::GetString(*tuning.Get(), "Stitchers", bands);
    cRZString prefix, count;
    while (TakeEntry(bands, prefix) && TakeEntry(bands, count)) {
        const uint32_t players = StringKeyParser::ParseNumber(count.ToChar());
        if (players == 0 || players > kMaxPlayers) continue;
        mStitchers.emplace_back(new cTSAudioSoundStitcher(cTSAudioSoundStitcher::PrefixOf(prefix), players));
    }
    mStitchers.emplace_back(new cTSAudioSoundStitcher(cTSAudioSoundStitcher::kBandPrefix, kMaxPlayers));

    const SoundSystemRef system;
    if (!system.Get()) return false;
    mSoundSystem.Assign(system.Get());
    mSoundSystem->AddEventHandler(this);
    mSoundSystem->AddUpdateTarget(this, kUpdateMilliseconds);
    mMessageIds.AddNotifications(this, nullptr);
    audioambience::Report(kSourceFile, 0x8f, kStitcherLogChannel, audioambience::kDetail, "StitcherManager init.\n");
    return true;
}

bool cTSAudioSoundStitcherManager::Shutdown()
{
    mMessageIds.RemoveNotifications(this, nullptr);
    ClearStitchers();
    if (mSoundSystem) {
        mSoundSystem->RemoveEventHandler(this);
        mSoundSystem->RemoveUpdateTarget(this);
        mSoundSystem.Assign(nullptr);
    }
    return true;
}

bool cTSAudioSoundStitcherManager::HandleEvent(cIGZUnknown *event)
{
    cRZAutoRefCount<cITSAudioEvent> request;
    if (!event->QueryInterface(cITSAudioEvent::kIid, request.AsPPVoid())) return false;
    switch (request->GetEventId()) {
    case kStopAllStitchersEvent: StopAllStitchers(); return false;
    case sound_manager::kStopSoundsForObjectRequest: StopSound(request->GetUint32(sound_manager::kObjectKey)); return false;
    case sound_manager::kStopSoundRequest: StopSound(request->GetUint32(sound_manager::kInstanceKey)); return false;
    case cEMStitcherModifier::kStitcherStart: StartSound(request.Get()); return true;
    default: return false;
    }
}

void cTSAudioSoundStitcherManager::Update(uint32_t now)
{
    for (const auto &stitcher : mStitchers) stitcher->Update(now);
}

bool cTSAudioSoundStitcherManager::DoMessage(void *message)
{
    auto *const notice = static_cast<cIGZMessage2 *>(message);
    switch (notice->GetType()) {
    case kMsgLotUnloaded:
    case kMsgNeighborhoodLoaded: StopAllSounds(); break;
    case stitcher::kSetAttributeMessage: {
        cRZAutoRefCount<cIGZMessage2Standard> data;
        notice->QueryInterface(kStandardMessageIid, data.AsPPVoid());
        cITSGlobals *const globals = data ? TSGlobals() : nullptr;
        if (!globals) break;
        const uint32_t id = data->GetData1(), attribute = data->GetData2(), value = data->GetData3();
        const cRZAutoRefCount<ifaces::cTSObject> object(
            static_cast<ifaces::cTSObject *>(globals->GetObjectTable()->FindObject(static_cast<int32_t>(id))));
        // The attribute the count names is one too many, but the object looks at the index itself (0x53d6b0).
        if (!object || attribute > static_cast<uint32_t>(object->GetOwnerWordCount())) break;
        object->SetOwnerWord(attribute, value);
        audioambience::Report(kSourceFile, 0x11f, kStitcherLogChannel, static_cast<audioambience::LogLevel>(6),
                              "Setting band object %d attribute %d to %d\n", id, attribute, value);
        break;
    }
    default: break;
    }
    return false;
}

void cTSAudioSoundStitcherManager::ClearStitchers()
{
    StopAllSounds();
    for (const auto &stitcher : mStitchers) stitcher->Shutdown();
    mStitchers.clear();
}

void cTSAudioSoundStitcherManager::StopAllSounds()
{
    if (!mSoundSystem) return;
    uint32_t thread;
    nGZLog::StoreCurrentThreadId(&thread);
    if (mSoundSystem->GetTimerThreadId() == thread) {
        StopAllStitchers();
        return;
    }
    const cRZAutoRefCount<cITSAudioEvent> event(new cTSAudioEvent(kStopAllStitchersEvent));
    mSoundSystem->DispatchEvent(event.Get());
}

void cTSAudioSoundStitcherManager::StopAllStitchers()
{
    for (const auto &stitcher : mStitchers) stitcher->StopAllSounds();
}

bool cTSAudioSoundStitcherManager::StopSound(uint32_t object)
{
    for (const auto &stitcher : mStitchers) stitcher->StopSound(object);
    return true;
}

bool cTSAudioSoundStitcherManager::StartSound(cITSAudioEvent *event)
{
    if (!event) return false;
    for (const auto &stitcher : mStitchers)
        if (stitcher->StartSound(event)) return true;
    return false;
}
