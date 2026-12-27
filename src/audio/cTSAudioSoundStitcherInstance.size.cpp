// cTSAudioSoundStitcherInstance: see cTSAudioSoundStitcherInstance.h. The game built this module for size (/O1).
#include "audio/cTSAudioSoundStitcherInstance.h"

#include "audio/cTSAudioAmbienceProperties.h" // NameHash, HashName
#include "audio/cTSAudioResourceManager.h"
#include "audio/cTSAudioSoundEvents.h"
#include "audio/cTSAudioSoundInstanceServices.h" // GetCachedAudioResourceManager
#include "audio/cTSAudioSoundManager.h"
#include "audio/cTSAudioSoundManagerEvents.h"
#include "audio/cTSAudioSoundPlaylist.h"
#include "audio/cTSAudioSoundStitcherMessages.h"
#include "gz/cGZMessageServer2.h" // cIGZMessageServer2
#include "gz/cIGZCOM.h"
#include "gz/cIGZPropertySet.h"
#include "gz/cIGZSnd.h"
#include "misc/UtilitiesC.h"    // GetCachedServiceObjectC: the sound manager
#include "rz/RZMessageServer.h" // GetCachedMessageServer
#include "rz/StaticGetters.h"   // GZCOM
#include "rz/StringKeyParser.h" // rzstring::LowerCase
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"

#include <algorithm>
#include <cfloat>
#include <cstring>

namespace {

using EventRef = cRZAutoRefCount<cITSAudioEvent>;
using namespace sound_manager;

constexpr uint32_t kAudioEventClass = 0xcbc79579;
constexpr uint32_t kPropertySetIid = 0xebb10cdd;

// The definition of the sound the sound manager plays (cTSAudioSoundManagerRequests.cpp, cTSAudioSoundInstance.size.cpp).
enum DefinitionKey : uint32_t {
    k3DKey = 0xffcc156f,
    kFadeOutKey = 0xff595ffd, // milliseconds
    kFadeInKey = 0xffff4e79,
    kPriorityKey = 0xff050a94,
    kNearDistanceKey = 0xffaab623,
    kFarDistanceKey = 0xffa6a614,
    kVolumeScaleKey = 0xff90aac8, // of 1024, as the volume
    kDefinitionVolumeKey = 0xff53dbf3,
    kSampleRateKey = 0xff099db2,
    kSurvivesObjectKey = 0x4edbf805, // stopping the object's sounds leaves it alone
    // The first two are the streamed sound's buffers (cIGZSndStreamed), the third keeps the sound alive out of range
    // (cTSAudioSoundInstance::IsOutOfRange 0x231371).
    kStreamBufferCountKey = 0x8edd153b,
    kStreamBufferSizeKey = 0xcef267ba,
    kNeverCutShortKey = 0xeef50068,
};
constexpr uint32_t kFullVolume = 0x400;
constexpr uint32_t kBandCategory = 8;

constexpr float kFadeSeconds = 0.1f;
constexpr float kHeardAhead = 0.3f; // a sound counts as heard this long before its phrase begins
constexpr float kNever = FLT_MAX;

// Sounds made by the synthesizer have no variants, whatever their names end in.
constexpr const char *kSynthesizerPrefix = "synth";

cITSAudioSoundManager *SoundManager() { return static_cast<cITSAudioSoundManager *>(GetCachedServiceObjectC()); }

EventRef NewEvent()
{
    EventRef event;
    GZCOM()->GetClassObject(kAudioEventClass, cITSAudioEvent::kIid, event.AsPPVoid());
    return event;
}

// A request to the sound manager about one of its sounds; null when the framework makes no events.
EventRef NewRequest(AudioRequest request, uint32_t instance)
{
    EventRef event = NewEvent();
    if (event) {
        event->SetEventId(request);
        event->SetUint32(kInstanceKey, instance);
    }
    return event;
}

void RequestVolume(uint32_t instance, float volume)
{
    const EventRef event = NewRequest(kSetVolumeRequest, instance);
    if (!event) return;
    event->SetFloat(kVolumeKey, volume);
    event->SetFloat(kFadeSecondsKey, kFadeSeconds);
    SoundManager()->PostEvent(event.Get());
}

// Where the name of a sound says which variant it is: the letter a to c before the part, "_a" to "_k", at its end. Null
// when it does not.
char *FindVariant(cRZString &name)
{
    constexpr uint32_t kSuffixLength = 3;
    std::string &text = name.mString;
    if (name.StartsWith(kSynthesizerPrefix, static_cast<uint32_t>(std::strlen(kSynthesizerPrefix)), true) ||
        text.size() < kSuffixLength)
        return nullptr;
    char *const suffix = &text[text.size() - kSuffixLength];
    const bool hasVariant = suffix[0] >= 'a' && suffix[0] <= 'c' && suffix[1] == '_' && suffix[2] >= 'a' && suffix[2] <= 'k';
    return hasVariant ? suffix : nullptr;
}

} // namespace

void stitcher::NotifyBandObject(uint32_t object)
{
    auto *const server = static_cast<cIGZMessageServer2 *>(GetCachedMessageServer());
    if (!server) return;
    const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    message->SetType(kSetAttributeMessage);
    message->SetData1(object);
    message->SetData2(kBandSoundChangedAttribute);
    message->SetData3(1);
    server->MessagePost(message.Get(), false);
}

cTSAudioSoundStitcherInstance::cTSAudioSoundStitcherInstance(uint32_t phraseMilliseconds, uint32_t samplesPerSecond,
                                                             uint16_t channels, uint16_t bitsPerSample)
    : mPhraseMilliseconds(phraseMilliseconds)
{
    mFormat.mChannels = channels;
    mFormat.mSamplesPerSecond = samplesPerSecond;
    mFormat.mBitsPerSample = bitsPerSample;
}

cTSAudioSoundStitcherInstance::~cTSAudioSoundStitcherInstance() noexcept = default;

bool cTSAudioSoundStitcherInstance::QueryInterface(uint32_t riid, void **out)
{
    if (riid != gzsnd::cIGZSndDataSource::kIid) return cRZUnknown::QueryInterface(riid, out);
    *out = static_cast<gzsnd::cIGZSndDataSource *>(this);
    AddRef();
    return true;
}

bool cTSAudioSoundStitcherInstance::Init()
{
    if (mInitialized) return true;

    mFormat.mFormatTag = 0;
    mFormat.mBlockAlign = 4;
    mFormat.mExtraSize = 0;
    mFormat.mBytesPerSecond = mFormat.mBitsPerSample * mFormat.mChannels * mFormat.mSamplesPerSecond / 8;
    mPhraseBytes = static_cast<uint32_t>(static_cast<uint64_t>(mPhraseMilliseconds) * mFormat.mBytesPerSecond / 1000);
    mSoundInstance = SoundManager()->NewInstanceId();

    if (const EventRef create = NewRequest(kCreateSoundWithDefinitionRequest, mSoundInstance)) {
        const EventRef definition = NewEvent();
        if (definition) {
            definition->SetUint32(k3DKey, 1);
            definition->SetUint32(kFadeOutKey, 0);
            definition->SetUint32(kFadeInKey, 0);
            definition->SetUint32(kPriorityKey, 32);
            definition->SetUint32(kNearDistanceKey, 4);
            definition->SetUint32(kFarDistanceKey, 32);
            definition->SetUint32(kVolumeScaleKey, kFullVolume);
            definition->SetUint32(kDefinitionVolumeKey, kFullVolume);
            definition->SetUint32(kSampleRateKey, mFormat.mSamplesPerSecond);
            definition->SetUint32(kSurvivesObjectKey, 1);
            definition->SetUint32(kStreamBufferCountKey, 4);
            definition->SetUint32(kStreamBufferSizeKey, mFormat.mSamplesPerSecond);
            definition->SetUint32(kNeverCutShortKey, 1);
        }
        create->SetUint32(kSoundIdLowKey, mSoundInstance);
        create->SetUint32(kSoundIdHighKey, mSoundInstance);
        create->AsMessage()->SetIGZUnknown(definition.Get());
        SoundManager()->PostEvent(create.Get());
    }
    if (const EventRef setSource = NewRequest(kSetDataSourceRequest, mSoundInstance)) {
        setSource->AsMessage()->SetIGZUnknown(static_cast<gzsnd::cIGZSndDataSource *>(this));
        SoundManager()->PostEvent(setSource.Get());
    }
    if (const EventRef start = NewRequest(kStartSoundRequest, mSoundInstance)) {
        start->SetUint32(kCategoryKey, kBandCategory);
        start->SetUint32(kObjectKey, mObject);
        start->SetUint32(kFlagKey, 1);
        SoundManager()->PostEvent(start.Get());
    }
    mInitialized = true;
    return true;
}

bool cTSAudioSoundStitcherInstance::Shutdown()
{
    if (!mInitialized) return true;
    mInitialized = false;
    mEmitter.Assign(nullptr);
    SoundManager()->Request27(mSoundInstance, false);
    return true;
}

bool cTSAudioSoundStitcherInstance::Start(uint32_t object)
{
    mObject = object;
    if (const EventRef event = NewRequest(kSetSoundObjectRequest, mSoundInstance)) {
        event->SetUint32(kObjectKey, mObject);
        SoundManager()->PostEvent(event.Get());
    }
    RequestVolume(mSoundInstance, 1.0f);
    mPlaying = true;
    return true;
}

bool cTSAudioSoundStitcherInstance::Stop()
{
    mPlaying = false;
    RequestVolume(mSoundInstance, 0.0f);
    if (mSource) {
        mSource->Close();
        mSource.Assign(nullptr);
    }
    mEvents.clear();
    mAudibleFrom = kNever;
    mAudibleTo = 0.0f;
    mAudible = false;
    return true;
}

void cTSAudioSoundStitcherInstance::QueueEvent(cITSAudioEvent *event)
{
    if (!event) return;
    const EventRef copy = NewEvent(); // the sender goes on using its own
    if (!copy) return;
    cRZAutoRefCount<cIGZPropertySetUint32> from, to;
    event->QueryInterface(kPropertySetIid, from.AsPPVoid());
    copy->QueryInterface(kPropertySetIid, to.AsPPVoid());
    if (!from || !to) return;
    to->CopyFrom(from.Get());
    mEvents.push_back(copy);
    while (mEvents.size() > kMaxQueuedEvents) mEvents.pop_front();
}

// Tells the object when its sound begins and ends to be heard.
void cTSAudioSoundStitcherInstance::Update(uint32_t)
{
    if (!mPlaying) return;
    if (!mEmitter) SoundManager()->GetSoundEmitter(mSoundInstance, true, mEmitter.AsPPVoid());
    if (!mEmitter) return;
    cRZAutoRefCount<cIGZSndGetElapsedTime> clock;
    mEmitter->QueryInterface(cIGZSndGetElapsedTime::kIid, clock.AsPPVoid());
    if (!clock) return;

    uint32_t milliseconds = 0;
    clock->GetElapsedTime(&milliseconds);
    const float seconds = static_cast<float>(milliseconds) / 1000.0f;
    const bool audible = seconds >= mAudibleFrom && seconds < mAudibleTo;
    if (audible == mAudible) return;
    mAudible = audible;
    stitcher::NotifyBandObject(mObject);
}

// The sound of the next event in line becomes the phrase's; false when there is none, or it can't be opened.
bool cTSAudioSoundStitcherInstance::OpenNextSound()
{
    if (mSource || mEvents.empty()) return false;
    const EventRef event = mEvents.front();
    mEvents.pop_front();

    audioambience::NameHash id{event->GetUint32(kSoundIdLowKey), event->GetUint32(kSoundIdHighKey)};
    cRZString name;
    event->GetText(soundevent::kName, &name);
    rzstring::LowerCase(name);
    if (char *const variant = FindVariant(name)) {
        char &leaderVariant = ts2_rva_10cc780;
        if (mObject == ts2_rva_10cc784) {
            leaderVariant = *variant;
        } else {
            *variant = leaderVariant;
            id = audioambience::HashName(name);
        }
    }

    cITSAudioResourceManager *const resources = GetCachedAudioResourceManager();
    uint64_t sound = id.Id();
    cRZAutoRefCount<cITSAudioSoundPlaylist> playlist;
    if (resources->GetHitList(sound, cITSAudioSoundPlaylist::kIid, playlist.AsPPVoid())) sound = playlist->PickSoundId();
    // DEVIATION(dead-call): 0x244682 queries SoundManager->GetSoundName and 0x244706 calls mSource->GetFormat, discarding both results.
    return resources->OpenDecoder(sound, mSource.AsPPVoid());
}

uint32_t cTSAudioSoundStitcherInstance::Read(void *out, uint32_t size)
{
    auto *destination = static_cast<uint8_t *>(out);
    uint32_t left = size;
    while (left != 0) {
        if (mPhraseBytesLeft == 0) {
            const bool hadSound = mSource.Get() != nullptr;
            if (hadSound) {
                mSource->Close();
                mSource.Assign(nullptr);
            }
            mPhraseBytesLeft = mPhraseBytes;
            OpenNextSound();
            const float phraseStart =
                static_cast<float>(mPhraseBytes * mPhrasesRead++) / static_cast<float>(mFormat.mBytesPerSecond);
            if (mSource && !hadSound) {
                mAudibleFrom = phraseStart - kHeardAhead;
                mAudibleTo = kNever;
            } else if (!mSource && hadSound) {
                mAudibleFrom = kNever;
                mAudibleTo = phraseStart;
            }
        }
        const uint32_t part = std::min(left, mPhraseBytesLeft);
        uint32_t read = mSource ? mSource->Read(destination, part) : 0;
        if (read == 0) { // silence: no sound, or one shorter than the phrase
            std::memset(destination, 0, part);
            read = part;
        }
        mPhraseBytesLeft -= read;
        destination += read;
        left -= read;
    }
    return size;
}
