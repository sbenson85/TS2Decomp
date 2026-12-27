// cTSAudioSoundStitcher: see cTSAudioSoundStitcher.h. The game built this module for size (/O1).
#include "audio/cTSAudioSoundStitcher.h"

#include "audio/cTSAudioAmbienceProperties.h" // NameHash, HashName
#include "audio/cTSAudioResourceManager.h"
#include "audio/cTSAudioSoundEvents.h"
#include "audio/cTSAudioSoundInstanceServices.h" // GetCachedAudioResourceManager
#include "audio/cTSAudioSoundManager.h"
#include "audio/cTSAudioSoundManagerEvents.h"
#include "audio/cTSAudioSoundPlaylist.h"
#include "audio/cTSAudioSoundStitcherMessages.h"
#include "misc/UtilitiesC.h"     // GetCachedServiceObjectC: the sound manager
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/StringKeyParser.h"  // rzstring::LowerCase
#include "rz/cRZString.h"

#include <algorithm>
#include <cstring>

namespace {
constexpr uint32_t kSampleRateKey = 0xff099db2; // of a sound's definition
}

cTSAudioSoundStitcher::cTSAudioSoundStitcher(uint32_t prefix, uint32_t playerCount) : mPrefix(prefix), mPlayerCount(playerCount)
{
}

cTSAudioSoundStitcher::~cTSAudioSoundStitcher() noexcept = default;

// DEVIATION(init): 0x243284 takes whatever is in the name's buffer behind a shorter one.
uint32_t cTSAudioSoundStitcher::PrefixOf(const cRZString &name)
{
    char letters[4] = {};
    name.mString.copy(letters, sizeof letters);
    uint32_t prefix;
    std::memcpy(&prefix, letters, sizeof prefix);
    return prefix;
}

bool cTSAudioSoundStitcher::Shutdown()
{
    mUnused08.Assign(nullptr);
    return true;
}

bool cTSAudioSoundStitcher::StartSound(cITSAudioEvent *event)
{
    if (!event) return false;
    cRZString name;
    event->GetText(soundevent::kName, &name);
    rzstring::LowerCase(name);
    if (PrefixOf(name) != mPrefix && mPrefix != kBandPrefix) return false;

    const audioambience::NameHash id = audioambience::HashName(name);
    event->SetUint32(sound_manager::kSoundIdLowKey, id.instance);
    event->SetUint32(sound_manager::kSoundIdHighKey, id.resource);
    const uint32_t object = event->GetUint32(soundevent::kObjectId);
    event->SetUint32(sound_manager::kInstanceKey, object);
    if (TSGlobals()->TestingCheatsEnabled())
        static_cast<cITSAudioSoundManager *>(GetCachedServiceObjectC())->Request59(&name, id.instance, id.resource);

    if (!mStarted && !CreatePlayers(id.Id(), object)) return false;
    UpdateLeader();
    if (cTSAudioSoundStitcherInstance *const player = FindPlayer(object)) {
        player->QueueEvent(event);
        return true;
    }
    if (cTSAudioSoundStitcherInstance *const player = FindIdlePlayer()) {
        player->QueueEvent(event);
        player->Start(object);
        return true;
    }
    stitcher::NotifyBandObject(object);
    return false;
}

// The first sound sets the length of the phrases and the format of all of them.
bool cTSAudioSoundStitcher::CreatePlayers(uint64_t sound, uint32_t object)
{
    cITSAudioResourceManager *const resources = GetCachedAudioResourceManager();
    cRZAutoRefCount<cITSAudioSoundPlaylist> playlist;
    if (resources->GetHitList(sound, cITSAudioSoundPlaylist::kIid, playlist.AsPPVoid())) sound = playlist->PickSoundId();

    cRZAutoRefCount<gzsnd::cIGZSndDataSource> source;
    if (!resources->OpenDecoder(sound, source.AsPPVoid())) return false;
    const gzsnd::SndDataFormat *const format = source->GetFormat();
    if (!format) return false;
    const auto milliseconds =
        static_cast<uint32_t>(static_cast<uint64_t>(source->GetDataSize()) * 1000 / format->mBytesPerSecond);

    uint32_t sampleRate = format->mSamplesPerSecond;
    // ORIGINAL-BUG: <0x243433> asks for the definition as an event, an interface cTSAudioResourceSoundMetaData does not have
    // (0x2424fa), so a sample rate in the definition of a band's sound is never taken.
    cRZAutoRefCount<cITSAudioEvent> definition;
    if (resources->GetSoundDefinition(sound, cITSAudioEvent::kIid, definition.AsPPVoid()) &&
        definition->HasProperty(&kSampleRateKey))
        sampleRate = definition->GetUint32(kSampleRateKey);

    for (uint32_t i = 0; i < mPlayerCount; ++i) {
        const PlayerRef player(
            new cTSAudioSoundStitcherInstance(milliseconds, sampleRate, format->mChannels, format->mBitsPerSample));
        player->SetLeader(object);
        player->Init();
        mPlayers.push_back(player);
    }
    mStarted = true;
    return true;
}

bool cTSAudioSoundStitcher::StopSound(uint32_t object)
{
    cTSAudioSoundStitcherInstance *const player = mStarted ? FindPlayer(object) : nullptr;
    if (!player) return true;
    player->Stop();
    UpdateLeader();
    if (std::none_of(mPlayers.begin(), mPlayers.end(), [](const PlayerRef &other) { return other->IsPlaying(); })) {
        while (!mPlayers.empty()) RemoveFirstPlayer();
        mStarted = false;
    }
    return true;
}

void cTSAudioSoundStitcher::StopAllSounds()
{
    while (!mPlayers.empty()) {
        mPlayers.front()->Stop();
        RemoveFirstPlayer();
    }
    mStarted = false;
}

void cTSAudioSoundStitcher::RemoveFirstPlayer()
{
    mPlayers.front()->Shutdown();
    mPlayers.pop_front();
}

void cTSAudioSoundStitcher::Update(uint32_t now)
{
    for (const PlayerRef &player : mPlayers)
        if (player->IsPlaying()) player->Update(now);
}

void cTSAudioSoundStitcher::UpdateLeader()
{
    const auto playing =
        std::find_if(mPlayers.begin(), mPlayers.end(), [](const PlayerRef &player) { return player->IsPlaying(); });
    if (playing != mPlayers.end()) (*playing)->SetLeader((*playing)->GetPlayingObject());
}

cTSAudioSoundStitcherInstance *cTSAudioSoundStitcher::FindPlayer(uint32_t object) const
{
    for (const PlayerRef &player : mPlayers)
        if (player->GetPlayingObject() == object && player->IsPlaying()) return player.Get();
    return nullptr;
}

cTSAudioSoundStitcherInstance *cTSAudioSoundStitcher::FindIdlePlayer() const
{
    for (const PlayerRef &player : mPlayers)
        if (!player->IsPlaying()) return player.Get();
    return nullptr;
}
