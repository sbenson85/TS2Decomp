// The two default sound environment models (lane 261223zf): see cHitSemDefaults.h. The game built this module for size (/O1).
#include "audio/cHitSemDefaults.h"

#include "audio/HitTrackProperties.h"
#include "gz/HitRegisters.h"
#include "gz/cHitTrackPlayerServices.h"

namespace {

constexpr int32_t kFullVolume = 1024; // both of a track's volumes are parts of it

void CopyRegister(cIGZSndRegisterSet *track, cIGZSndRegisterSet *channel, uint32_t number)
{
    channel->SetRegister(number, track->GetRegister(number), true);
}

// The script's volume times the caller's, halved while a track with a higher duck priority plays.
// ORIGINAL-BUG: ducking has no effect. The priority to beat is read from the global kDuckPriority (0xb37fcc), but cHitMan::Duck
// stores it under the register number 0x1b (0xb2d64d), and the globals know nothing of register numbers.
int32_t ChannelVolume(cIGZSndRegisterSet *track)
{
    const uint32_t caller = track->GetRegister(hit::kRegExternalVolume);
    const uint32_t script = track->GetRegister(hit::kRegVolume);
    const int32_t volume = static_cast<int32_t>(caller * script) / kFullVolume;
    const auto highest = static_cast<int32_t>(GetCachedHitMan()->GetGlobal(hit::kDuckPriority));
    if (highest && static_cast<int32_t>(track->GetRegister(hit::kDuckPriority)) < highest) return volume / 2;
    return volume;
}

} // namespace

// ---- cHitSem2dDefault ----

// 0xb2cf0c
cHitSem2dDefault::cHitSem2dDefault()
{
    mId = hittrack::kSem2dDefault;
    mName = "2D default";
}

// 0xb37e0f
bool cHitSem2dDefault::Update(cIGZSndRegisterSet *track, cIGZSndRegisterSet *channel)
{
    const uint32_t pan = track->GetRegister(hit::kRegExternalPan);
    const int32_t volume = ChannelVolume(track);
    channel->SetRegister(hit::kRegExternalPan, pan, true);
    channel->SetRegister(hit::kRegExternalVolume, volume, false);
    return true;
}

// 0xb37c29
bool cHitSem2dDefault::Initialize(cIGZSndRegisterSet *track, cIGZSndRegisterSet *channel)
{
    CopyRegister(track, channel, hit::kRegPriority);
    CopyRegister(track, channel, hit::kRegFxType);
    CopyRegister(track, channel, hit::kRegFxLevel);
    CopyRegister(track, channel, hit::kRegDuckPriority);
    CopyRegister(track, channel, hit::kRegUnidentified23);
    CopyRegister(track, channel, hit::kRegUnidentified24);
    CopyRegister(track, channel, hit::kRegUnidentified25);
    CopyRegister(track, channel, hit::kRegUnidentified26);
    CopyRegister(track, channel, hit::kRegLooped);
    return true;
}

// ---- cHitSem3dDefault ----

// 0xb2cf34
cHitSem3dDefault::cHitSem3dDefault()
{
    mId = hittrack::kSem3dDefault;
    mName = "3D default";
}

// 0xb37e9e
bool cHitSem3dDefault::Update(cIGZSndRegisterSet *track, cIGZSndRegisterSet *channel)
{
    if (channel == track) return false;
    CopyRegister(track, channel, hit::kRegPositionX);
    CopyRegister(track, channel, hit::kRegPositionY);
    CopyRegister(track, channel, hit::kRegPositionZ);
    CopyRegister(track, channel, hit::kRegVelocityX);
    CopyRegister(track, channel, hit::kRegVelocityY);
    CopyRegister(track, channel, hit::kRegVelocityZ);
    // ORIGINAL-BUG: asks for the greater distance twice (0xb37f41), so a track with no nearer one keeps 0 for it.
    if (track->GetRegister(hit::kRegMaxDistance) && track->GetRegister(hit::kRegMaxDistance)) {
        CopyRegister(track, channel, hit::kRegMinDistance);
        CopyRegister(track, channel, hit::kRegMaxDistance);
    } else {
        uint32_t distance = track->GetRegister(hit::kRegReferenceDistance);
        if (distance == 0) distance = 4;
        channel->SetRegister(hit::kRegMinDistance, distance, true);
        channel->SetRegister(hit::kRegMaxDistance, distance * 500, true);
    }
    return channel->SetRegister(hit::kRegExternalVolume, ChannelVolume(track), false);
}

// 0xb37cfe
bool cHitSem3dDefault::Initialize(cIGZSndRegisterSet *track, cIGZSndRegisterSet *channel)
{
    channel->SetRegister(hit::kRegPlayIn3D, 1, true);
    CopyRegister(track, channel, hit::kRegHeadRelative);
    CopyRegister(track, channel, hit::kRegPriority);
    CopyRegister(track, channel, hit::kRegFxType);
    CopyRegister(track, channel, hit::kRegFxLevel);
    CopyRegister(track, channel, hit::kRegDuckPriority);
    CopyRegister(track, channel, hit::kRegUnidentified23);
    CopyRegister(track, channel, hit::kRegUnidentified24);
    CopyRegister(track, channel, hit::kRegUnidentified25);
    CopyRegister(track, channel, hit::kRegUnidentified26);
    CopyRegister(track, channel, hit::kRegLooped);
    CopyRegister(track, channel, hit::kRegMinDistance);
    CopyRegister(track, channel, hit::kRegMaxDistance);
    return true;
}
