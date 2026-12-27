// The MPEG audio decoder over minimp3: see CMpegBase.h and docs/contracts/mpeg-decoder.md.
#include "audio/CMpegBase.h"

#include <minimp3.h>

#include <cstring>

namespace {

constexpr int32_t kHeaderSize = 4;
constexpr int32_t kSamplesPerFrame = 1152; // per channel; layer III of MPEG-2 has half
constexpr uint8_t kLayer3 = 3;

uint32_t HeaderAt(const uint8_t *frame)
{
    return uint32_t{frame[0]} << 24 | frame[1] << 16 | frame[2] << 8 | frame[3];
}

bool IsMpeg1(uint32_t header) { return (header >> 19 & 1) != 0; }

} // namespace

// Of the layers, the library knows I too but never plays it. MPEG-2.5 lacks the last bit of the sync word.
// DEVIATION(ub-fix): 0xc94fd0 looks reserved layers, bit rates and sample rates up past the ends of its tables' rows. The data
// source refuses them before (0xb388ad), and so does ours here.
bool CMpegBase::ReadHeader(uint32_t header)
{
    static constexpr int32_t kBitRates[2][2][15] = {
        // in thousands of bits per second; layers II and III of MPEG-2, then of MPEG-1; 0 is a rate that the header doesn't tell
        {{0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160},
         {0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160}},
        {{0, 32, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 384},
         {0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320}},
    };
    static constexpr int32_t kSampleRates[2][3] = {{22050, 24000, 16000}, {44100, 48000, 32000}};
    constexpr uint32_t kSync = 0xfff, kReservedLayer = 0, kReservedBitRate = 15, kReservedSampleRate = 3, kMono = 3;

    const uint32_t layerBits = header >> 17 & 3, bitRate = header >> 12 & 15, sampleRate = header >> 10 & 3;
    if (header >> 20 != kSync) return false;
    if (layerBits == kReservedLayer || bitRate == kReservedBitRate || sampleRate == kReservedSampleRate) return false;

    mLayer = static_cast<uint8_t>(4 - layerBits);
    mChannels = (header >> 6 & 3) == kMono ? 1 : 2;
    if (mLayer == 1 || bitRate == 0) return false;

    const bool isMpeg1 = IsMpeg1(header);
    const int32_t padding = header >> 9 & 1;
    int32_t size = kBitRates[isMpeg1][mLayer - 2][bitRate] * 144000 / kSampleRates[isMpeg1][sampleRate];
    if (mLayer == kLayer3 && !isMpeg1) size /= 2;
    mFrameSize = size + padding - kHeaderSize;
    return true;
}

void CMpegBase::Start(const uint8_t *data, uint32_t)
{
    mInput = data;
    mInputBit = 0;
    const uint32_t header = HeaderAt(data);
    if (!ReadHeader(header)) return;
    const int32_t samples = mLayer == kLayer3 && !IsMpeg1(header) ? kSamplesPerFrame / 2 : kSamplesPerFrame;
    mSamplesSize = samples * mChannels * static_cast<int32_t>(sizeof(int16_t));
    std::memset(mDecoder, 0, sizeof(mDecoder));
}

// DEVIATION(init): 0xc94ce8 leaves `samples` as they were for a frame of layer II, and beyond a frame that has fewer than the first
// one. Ours are silent.
bool CMpegBase::DecodeFrame(int16_t *samples)
{
    static_assert(sizeof(mp3dec_t) <= sizeof(mDecoder) && alignof(mp3dec_t) <= 4);
    static_assert(MINIMP3_MAX_SAMPLES_PER_FRAME * sizeof(int16_t) <= sizeof(mSamples));

    const uint8_t *const frame = mInput + mInputBit / 8;
    if (!ReadHeader(HeaderAt(frame))) return false;
    const int32_t size = kHeaderSize + mFrameSize;
    mInputBit += size * 8;
    std::memset(samples, 0, mSamplesSize);
    if (mLayer != kLayer3) return true;

    mp3dec_frame_info_t info;
    return mp3dec_decode_frame(reinterpret_cast<mp3dec_t *>(mDecoder), frame, size, samples, &info) != 0;
}
