// EA iSND mixer: where a voice is heard from: 256 gains around the circle for each speaker, made once at startup.
#include "audio/EaSoundMixerInternal.h"

#include <algorithm>
#include <initializer_list>

namespace isnd {

namespace {

constexpr float kFullCircle = 360.0f;
constexpr int kDirections = 256;
constexpr int kLowFrequencyOutput = 5; // of a 5.1 layout

// The two neighbouring speakers' gains as table entries.
void StoreGains(int direction, int speaker, int otherSpeaker, float from, float to, float angle)
{
    float gains[2];
    PanBetween(gains, from, to, angle);
    PanTables()[speaker][direction] = uint8_t(RoundToInt(gains[0] * 255.0f));
    PanTables()[otherSpeaker][direction] = uint8_t(RoundToInt(gains[1] * 255.0f));
}

} // namespace

// 0xe95d9: the speakers' angles and the default azimuths of sounds with several channels.
void SetUpSpeakers()
{
    float *const angles = SpeakerAngles();
    switch (OutputCount()) {
    case 1:
        CurrentPanMode() = kPanMono;
        angles[0] = 0.0f;
        break;
    case 2:
        CurrentPanMode() = kPanStereo;
        angles[0] = 90.0f;
        angles[1] = 270.0f;
        break;
    case 4:
        CurrentPanMode() = kPanQuad;
        angles[0] = 45.0f;
        angles[1] = 135.0f;
        angles[2] = 225.0f;
        angles[3] = 315.0f;
        break;
    case 6:
        CurrentPanMode() = kPan5Point1;
        angles[0] = 0.0f;
        angles[1] = 45.0f;
        angles[2] = 135.0f;
        angles[3] = 225.0f;
        angles[4] = 315.0f;
        break;
    default: break;
    }

    const auto setRow = [](int channels, std::initializer_list<uint16_t> azimuths) {
        std::copy(azimuths.begin(), azimuths.end(), ChannelAzimuths()[channels - 1]);
    };
    const Options &options = CurrentSettings().options;
    if (options.channels == 2)
        setRow(2, {0xc000, 0x4000});
    else
        setRow(2, {0xe000, 0x2000});
    setRow(3, {options.leftAzimuth, options.centerAzimuth, options.rightAzimuth});
    setRow(4, {0xe000, 0x2000, 0xa000, 0x6000});
    setRow(5, {0xe000, 0, 0x2000, 0xa000, 0x6000});
    setRow(6, {0xe000, 0, 0x2000, 0xa000, 0x6000, 0});
}

// 0xe923f: a sound at `angle` between two speakers: constant power from the first (gains[0]) to the second.
void PanBetween(float *gains, float from, float to, float angle)
{
    constexpr float kDegree = 0.017453294f, kHalfPi = 1.5707964f;
    const double first = double(from) * kDegree, second = double(to) * kDegree;
    const float share = float((double(angle) * kDegree - second) / (first - second) * kHalfPi);
    gains[0] = float(Sine(share));
    gains[1] = float(Cosine(share));
}

// 0xe928e
void BuildPanTables()
{
    EnterCritical();
    const int speakers = CurrentSettings().options.channels;
    PanTableMemory() = static_cast<uint8_t *>(HeapAllocate(speakers * kDirections));
    LeaveCritical();
    for (int speaker = 0; speaker < speakers; ++speaker)
        PanTables()[speaker] = PanTableMemory() + speaker * kDirections;

    const float *const angles = SpeakerAngles();
    for (int direction = 0; direction < kDirections; ++direction) {
        if (speakers == 1) {
            PanTables()[0][direction] = 127;
            continue;
        }
        for (int speaker = 0; speaker < speakers; ++speaker) PanTables()[speaker][direction] = 0;
        const float angle = float(direction) * (kFullCircle / kDirections);
        const int last = speakers - 1;
        // Angles between the last speaker and the first are negated, the way round through the front.
        if (angle <= angles[0]) {
            if (speakers >= 5)
                StoreGains(direction, 0, 1, angles[0], angles[1], angle);
            else
                StoreGains(direction, 0, last, angles[0], -(kFullCircle - angles[last]), angle);
        } else if (angle >= angles[last]) {
            StoreGains(direction, 0, last, angles[0], -(kFullCircle - angles[last]), -(kFullCircle - angle));
        } else {
            for (int speaker = 0; speaker < last; ++speaker)
                if (angle >= angles[speaker] && angle <= angles[speaker + 1])
                    StoreGains(direction, speaker, speaker + 1, angles[speaker], angles[speaker + 1], angle);
        }
    }
}

// 0xe95c3
void FreePanTables()
{
    EnterCritical();
    HeapFree(PanTableMemory());
    LeaveCritical();
}

// 0xe956b
void AzimuthToGains(uint16_t azimuth, float *gains)
{
    const int direction = azimuth >> 8;
    for (int speaker = 0; speaker < CurrentSettings().options.channels; ++speaker)
        gains[speaker] = PanTables()[speaker][direction] * (1.0f / 255.0f);
    if (CurrentPanMode() == kPan5Point1) gains[kLowFrequencyOutput] = 0.0f;
}

// 0xeb7d7
void ApplyPan(int index)
{
    const Voice &voice = Voices()[index];
    const float *const pan = VoicePlayers()[index].pan;
    const float level = float(double(voice.dryLevel) * voice.level * (1.0f / 127.0f));
    for (int output = 0; output < OutputCount(); ++output) SetChannelGain(index, output, level * pan[output]);
}

// 0xeb83f
void UpdatePan(int index)
{
    const Voice &voice = Voices()[index];
    float *const pan = VoicePlayers()[index].pan;
    if (voice.subwooferOnly) {
        std::fill_n(pan, OutputCount(), 0.0f);
        pan[kLowFrequencyOutput] = 1.0f;
    } else {
        AzimuthToGains(voice.azimuth, pan);
    }
    ApplyGains(index);
}

// 0xed63d: which output feeds a speaker, 6 when none does.
int OutputForSpeaker(int speaker)
{
    const int8_t *const order = kSpeakerOrder[OutputCount()];
    int output = 0;
    while (output < kMaxChannels && order[output] != speaker) ++output;
    return output;
}

} // namespace isnd
