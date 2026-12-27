// The data source for MPEG audio: see cHitMp3DecoderDataSource.h.
#include "audio/cHitMp3DecoderDataSource.h"

#include "gz/cIGZPersistDBRecord.h"
#include "gz/cIGZString.h"

#include <algorithm>
#include <cstddef>
#include <cstring>

// ---- cHitMp3Decoder --------------------------------------------------------------------------------------------------

cHitMp3Decoder::cHitMp3Decoder() = default;

bool cHitMp3Decoder::SetInput(const uint8_t *data, int32_t size, int32_t maxSamples)
{
    if (mInputSize > 0 || size < 4) return false;
    mInput = data;
    if (!mMpeg.ReadHeader(uint32_t{data[0]} << 24 | data[1] << 16 | data[2] << 8 | data[3])) return false;
    mMaxSamples = maxSamples;
    mInputSize = size;
    return true;
}

// A damaged frame is silence.
void cHitMp3Decoder::DecodeNextFrame()
{
    static constexpr int32_t kDelays[] = {0, 481, 481, 1105}; // by layer: what the encoder and the decoder add
    constexpr int32_t kHeaderSize = 4;
    if (mIsFirstFrame) {
        mMpeg.Start(mInput, 0);
        mIsFirstFrame = false;
        mDelay = kDelays[mMpeg.mLayer];
    } else {
        mMpeg.mInputBit = 0;
        mMpeg.mInput = mInput;
    }
    if (!mMpeg.DecodeFrame(mMpeg.mSamples)) std::memset(mMpeg.mSamples, 0, mMpeg.mSamplesSize);
    mInput += mMpeg.mFrameSize + kHeaderSize;
    mInputSize -= mMpeg.mFrameSize + kHeaderSize;
    mSamplesLeft = mMpeg.mSamplesSize / (mMpeg.mChannels * static_cast<int32_t>(sizeof(int16_t)));
    mNextSample = 0;
}

int32_t cHitMp3Decoder::Decode(int16_t *const *channels, int32_t samples)
{
    const int32_t wanted = mMaxSamples < 0 ? samples : std::min(samples, mMaxSamples);
    int32_t written = 0;
    while (written < wanted) {
        if (mSamplesLeft == 0) {
            if (mInputSize == 0) break;
            DecodeNextFrame();
        }
        const int32_t dropped = std::min(mDelay, mSamplesLeft);
        mDelay -= dropped;
        mNextSample += dropped;
        mSamplesLeft -= dropped;

        // DEVIATION(ub-fix): 0xb38443 takes up to `samples` of each frame, past the end of the caller's buffers when the
        // input has several.
        const int32_t count = std::min(mSamplesLeft, wanted - written);
        for (int32_t channel = 0; channel < mMpeg.mChannels; ++channel) {
            if (!channels[channel]) continue;
            const int16_t *from = &mMpeg.mSamples[mNextSample * mMpeg.mChannels + channel];
            for (int32_t i = 0; i < count; ++i, from += mMpeg.mChannels) channels[channel][written + i] = *from;
        }
        mNextSample += count;
        mSamplesLeft -= count;
        if (mMaxSamples >= 0) mMaxSamples -= count;
        written += count;
    }
    return written;
}

// ---- the format ------------------------------------------------------------------------------------------------------

bool cHitMp3DecoderDataSource::ReadFrameHeader(const uint8_t *header, FrameInfo *frame)
{
    static constexpr int32_t kBitRates[2][3][15] = {
        // MPEG-1, by layer; 0 is a rate that the header doesn't tell
        {{0, 32, 64, 96, 128, 160, 192, 224, 256, 288, 320, 352, 384, 416, 448},
         {0, 32, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 384},
         {0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320}},
        // MPEG-2 and 2.5
        {{0, 32, 48, 56, 64, 80, 96, 112, 128, 144, 160, 176, 192, 224, 256},
         {0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160},
         {0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160}},
    };
    static constexpr int32_t kSampleRates[4][3] = {{11025, 12000, 8000}, {}, {22050, 24000, 16000}, {44100, 48000, 32000}};
    constexpr uint32_t kMpeg1 = 3, kReservedVersion = 1; // 0 is MPEG-2.5, 2 is MPEG-2
    constexpr uint32_t kReservedLayer = 0, kBadBitRate = 15, kReservedSampleRate = 3, kMono = 3;

    *frame = {};
    if (header[0] != 0xff || (header[1] & 0xe0) != 0xe0) return false;
    const uint32_t version = header[1] >> 3 & 3, layerBits = header[1] >> 1 & 3;
    const uint32_t bitRate = header[2] >> 4, sampleRate = header[2] >> 2 & 3;
    if (version == kReservedVersion || layerBits == kReservedLayer) return false;
    if (bitRate == kBadBitRate || sampleRate == kReservedSampleRate) return false;

    const bool isMpeg1 = version == kMpeg1;
    const int32_t padding = header[2] >> 1 & 1;
    frame->mLayer = 4 - layerBits;
    frame->mBitRate = kBitRates[isMpeg1 ? 0 : 1][frame->mLayer - 1][bitRate];
    frame->mSamplesPerSecond = kSampleRates[version][sampleRate];
    frame->mChannels = header[3] >> 6 == kMono ? 1 : 2;
    if (frame->mLayer == 1) {
        frame->mSize = (frame->mBitRate * 12000 / frame->mSamplesPerSecond + padding) * 4;
        frame->mSamples = 384;
    } else if (frame->mLayer == 3 && !isMpeg1) {
        frame->mSize = frame->mBitRate * 144000 / frame->mSamplesPerSecond / 2 + padding;
        frame->mSamples = 576;
    } else {
        frame->mSize = frame->mBitRate * 144000 / frame->mSamplesPerSecond + padding;
        frame->mSamples = 1152;
    }
    return true;
}

// The size comes in four bytes of seven bits.
int32_t cHitMp3DecoderDataSource::GetTagSize(const uint8_t *header)
{
    if (header[0] != 'I' || header[1] != 'D' || header[2] != '3') return 0;
    return (((header[6] << 7) + header[7] << 7) + header[8] << 7) + header[9] + kTagHeaderSize;
}

// ---- cHitMp3DecoderDataSource ----------------------------------------------------------------------------------------

void cHitMp3DecoderDataSource::CheckLayout()
{
    static_assert(offsetof(cHitMp3DecoderDataSource, mFile) == 0x20);
    static_assert(offsetof(cHitMp3DecoderDataSource, mDecoder) == 0xbc);
    static_assert(offsetof(cHitMp3DecoderDataSource, mInput) == 0xd0);
    static_assert(offsetof(cHitMp3DecoderDataSource, mTagSize) == 0x10d4);
    static_assert(offsetof(cHitMp3DecoderDataSource, mNextPcm) == 0x10e4);
    static_assert(offsetof(cHitMp3DecoderDataSource, mIsSupported) == 0x1110);
    static_assert(offsetof(cHitMp3DecoderDataSource, mFormat) == 0x1114);
    static_assert(offsetof(cHitMp3DecoderDataSource, mStream) == 0x112c);
    static_assert(offsetof(cHitMp3DecoderDataSource, mFileName) == 0x1130);
}

cHitMp3DecoderDataSource::cHitMp3DecoderDataSource() = default;

cHitMp3DecoderDataSource *__cdecl cHitMp3DecoderDataSource::Create() { return new cHitMp3DecoderDataSource; }

bool cHitMp3DecoderDataSource::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != kIid) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cHitMp3DecoderDataSource::Release()
{
    if (--mRefCount != 0) return mRefCount;
    delete this;
    return 0;
}

void cHitMp3DecoderDataSource::SetStream(cIGZPersistDBSerialRecord *stream) { mStream = stream; }

bool cHitMp3DecoderDataSource::SetFileName(const char *name)
{
    mFileName.mString = name;
    return true;
}

bool cHitMp3DecoderDataSource::GetFileName(cIGZString *out)
{
    out->Copy(mFileName);
    return true;
}

bool cHitMp3DecoderDataSource::Open()
{
    constexpr uint32_t kReadAccess = 1, kOpenExisting = 2, kShareRead = 1;
    if (!mStream) {
        mFile.SetPath(mFileName);
        if (!mFile.Open(kReadAccess, kOpenExisting, kShareRead)) return false;
    }
    ForgetSupported();
    if (mIsOpen) return mIsSupported;

    mIsOpen = true;
    mDecoder = std::make_unique<cHitMp3Decoder>();
    for (auto &pcm : mPcm) pcm = std::make_unique<int16_t[]>(kPcmSize);
    Rewind();
    uint8_t samples[4];
    SetSupported(Read(samples, sizeof(samples)) != 0);
    if (mIsSupported) {
        const uint32_t size = mStream ? mStream->GetSize() : mFile.Length();
        const float seconds = static_cast<float>(size * 8) / static_cast<float>(mFrame.mBitRate * 1024);
        mDataSize = static_cast<uint32_t>(seconds * static_cast<float>(mFormat.mBytesPerSecond));
    }
    return mIsSupported;
}

bool cHitMp3DecoderDataSource::Close()
{
    if (mIsOpen) {
        for (auto &pcm : mPcm) pcm.reset();
        mDecoder.reset();
        mIsOpen = false;
    }
    if (mFile.IsOpen()) mFile.Close();
    if (mStream) {
        mStream->AsPersistDBRecord()->Close();
        mStream = nullptr;
    }
    return true;
}

// Goes on with the samples left from the last frame.
// ORIGINAL-BUG: bytes that are no frame, such as a tag at the end, lose the sound its last samples: they set the format's
// channels to 0 (0xb38c48), so the answer is 0 bytes.
// DEVIATION(ub-fix): the next read then divides by zero (0xb38a8d); ours gives nothing.
uint32_t cHitMp3DecoderDataSource::Read(void *out, uint32_t size)
{
    const uint32_t blockSize = mFormat.mChannels * mFormat.mBitsPerSample / 8;
    const uint32_t wanted = blockSize != 0 ? size / blockSize : 0;
    auto *samples = static_cast<int16_t *>(out);
    const auto copySamples = [&](uint32_t channels) {
        for (; mSamplesAvailable != 0 && mSamplesRead < wanted; --mSamplesAvailable, ++mSamplesRead) {
            *samples++ = *mNextPcm[0]++;
            if (channels == 2) *samples++ = *mNextPcm[1]++;
        }
    };
    mSamplesRead = 0;
    copySamples(mFormat.mChannels);
    while (mSamplesRead < wanted && ReadFrame()) {
        DecodeFrame();
        copySamples(mFrame.mChannels);
    }

    constexpr uint16_t kPcmFormat = 1, kBitsPerSample = 16; // WAVE_FORMAT_PCM
    const auto blockAlign = static_cast<uint16_t>(mFrame.mChannels * sizeof(int16_t));
    mFormat = {kPcmFormat, static_cast<uint16_t>(mFrame.mChannels), static_cast<uint32_t>(mFrame.mSamplesPerSecond),
               static_cast<uint32_t>(mFrame.mSamplesPerSecond * blockAlign), blockAlign, kBitsPerSample, 0};
    return mSamplesRead * blockAlign;
}

// The next frame, into mInput. False at the end of the sound.
// DEVIATION(ub-fix): 0xb38b54 reads a frame shorter than its header, which has no bit rate, as one of 4 GB.
bool cHitMp3DecoderDataSource::ReadFrame()
{
    if (!mHasFoundFrame && !FindFrame(&mFrame)) return false;
    if (!ReadBytes(mInput, kHeaderSize)) return false;
    if (!ReadFrameHeader(mInput, &mFrame) || mFrame.mSize < kHeaderSize) return false;
    return ReadBytes(mInput + kHeaderSize, mFrame.mSize - kHeaderSize);
}

// The first frames give fewer samples than they have, or none.
void cHitMp3DecoderDataSource::DecodeFrame()
{
    constexpr int32_t kAllSamples = -1;
    mDecoder->SetInput(mInput, mFrame.mSize, kAllSamples);
    for (int channel = 0; channel < 2; ++channel) mNextPcm[channel] = mPcmOut[channel] = mPcm[channel].get();
    mSamplesAvailable = mDecoder->Decode(mPcmOut, mFrame.mSamples);
}

void cHitMp3DecoderDataSource::SeekToStart()
{
    if (mStream)
        mStream->SeekAbsolute(0);
    else
        mFile.SeekToBegin();
}

// To the first byte after the ID3 tag, when there is one.
bool cHitMp3DecoderDataSource::Rewind()
{
    mSamplesRead = 0;
    mSamplesAvailable = 0;
    if (!mStream && !mFile.IsOpen()) return false;
    SeekToStart();
    if (!ReadBytes(mInput, kTagHeaderSize)) return false;
    mTagSize = GetTagSize(mInput);
    if (mTagSize == 0) SeekToStart();
    uint8_t skipped;
    for (int32_t i = kTagHeaderSize; i < mTagSize; ++i) ReadBytes(&skipped, sizeof(skipped));
    mHasFoundFrame = false;
    return true;
}

bool cHitMp3DecoderDataSource::IsSupported()
{
    mIsSupported = Open();
    Rewind();
    return mIsSupported;
}

bool cHitMp3DecoderDataSource::SetSupported(bool supported)
{
    mIsSupported = supported;
    mIsSupportedKnown = true;
    return true;
}

// DEVIATION(ub-fix): 0xb386fe and 0xb38e1a want a stream, also from a source with a file, which FindFrame crashes.
uint32_t cHitMp3DecoderDataSource::GetPosition()
{
    return mStream ? mStream->GetPosition() : static_cast<uint32_t>(mFile.Position());
}

bool cHitMp3DecoderDataSource::SetPosition(uint32_t position)
{
    mHasFoundFrame = false;
    if (mStream) return mStream->SeekAbsolute(position);
    return static_cast<uint32_t>(mFile.SeekToPosition(static_cast<int32_t>(position))) == position;
}

bool cHitMp3DecoderDataSource::ReadBytes(void *out, uint32_t size)
{
    if (mStream) return mStream->GetFieldVoid(out, size);
    return mFile.IsOpen() && mFile.Read(out, size);
}

// ORIGINAL-BUG: looks at 4096 bytes only (0xb38591), and has to have them all: a shorter sound isn't recognized.
bool cHitMp3DecoderDataSource::FindFrame(FrameInfo *frame)
{
    constexpr int32_t kLastHeader = sizeof(mInput) - kHeaderSize;
    const uint32_t start = GetPosition();
    if (!ReadBytes(mInput, sizeof(mInput))) {
        SetPosition(start);
        return false;
    }
    for (int32_t offset = 0; offset < kLastHeader; ++offset) {
        FrameInfo next;
        if (!ReadFrameHeader(&mInput[offset], frame) || frame->mSize == 0 || offset + frame->mSize >= kLastHeader) continue;
        if (!ReadFrameHeader(&mInput[offset + frame->mSize], &next) || next.mSize == 0) continue;
        SetPosition(start + offset);
        mHasFoundFrame = true;
        return true;
    }
    return false;
}
