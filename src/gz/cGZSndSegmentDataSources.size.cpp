// The game's sound data sources: see cGZSndSegmentDataSources.h.
#include "gz/cGZSndSegmentDataSources.h"

#include "gz/cIGZPersistDBRecord.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace {

constexpr uint16_t kPcmFormat = 1;       // WAVE_FORMAT_PCM
constexpr uint32_t kXaHeadersSize = 0x18; // the .xa file's two headers: the blocks come after them

constexpr uint32_t ChunkTag(const char (&name)[5])
{
    return static_cast<uint8_t>(name[0]) | static_cast<uint8_t>(name[1]) << 8 | static_cast<uint8_t>(name[2]) << 16 |
           static_cast<uint8_t>(name[3]) << 24;
}

} // namespace

// ---- cGZSndSegmentDataSourceXA ---------------------------------------------------------------------------------------

void cGZSndSegmentDataSourceXA::CheckLayout()
{
    static_assert(offsetof(cGZSndSegmentDataSourceXA, mChannels) == 0x08);
    static_assert(offsetof(cGZSndSegmentDataSourceXA, mBlockOffset) == 0x18);
    static_assert(offsetof(cGZSndSegmentDataSourceXA, mStream) == 0x24);
    static_assert(offsetof(cGZSndSegmentDataSourceXA, mFormat) == 0x28);
    static_assert(offsetof(cGZSndSegmentDataSourceXA, mIsOpen) == 0x3c);
    static_assert(offsetof(cGZSndSegmentDataSourceXA, mLockedData) == 0x44);
    static_assert(offsetof(cGZSndSegmentDataSourceXA, mSupported) == 0x4c);
    static_assert(offsetof(cGZSndSegmentDataSourceXA, mStreamSize) == 0x50);
    static_assert(offsetof(cGZSndSegmentDataSourceXA, mHeader) == 0x5c);
    static_assert(offsetof(cGZSndSegmentDataSourceXA, mBytesLeft) == 0x68);
    static_assert(offsetof(cGZSndSegmentDataSourceXA, mDecoded) == 0x6c);
    static_assert(offsetof(cGZSndSegmentDataSourceXA, mBlocks) == 0xdc);
}

bool cGZSndSegmentDataSourceXA::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != kIid) return false;
    *out = this;
    AddRef();
    return true;
}

// A source starts closed and without a reference (the constructor 0xb22549).
uint32_t cGZSndSegmentDataSourceXA::Release()
{
    if (mRefCount != 1) return --mRefCount;
    mRefCount = 0;
    Close();
    delete this;
    return 0;
}

// Again from the start of the stream when some of the samples have been read.
// ORIGINAL-BUG: a source stays open when the headers aren't an .xa file's (0xb22a35), so a second call answers true.
// ORIGINAL-BUG: the channels keep their last samples (0xb22ab9), so the first ones of a sound that starts again are off.
bool cGZSndSegmentDataSourceXA::Open()
{
    if (mIsOpen) {
        if (mPosition == 0) return true;
        mStream->SeekAbsolute(0);
    }
    mIsOpen = true;

    if (!mStream->GetFieldVoid(&mHeader, sizeof(mHeader))) {
        mError = kReadFailed;
        return false;
    }
    if (mHeader.mMagic[0] != 'X' || mHeader.mMagic[1] != 'A') {
        mError = kNotXa;
        return false;
    }
    gzsnd::SndDataFormat format{};
    constexpr uint32_t kFormatSize = offsetof(gzsnd::SndDataFormat, mExtraSize);
    static_assert(sizeof(mHeader) + kFormatSize == kXaHeadersSize);
    if (!mStream->GetFieldVoid(&format, kFormatSize)) {
        mError = kReadFailed;
        return false;
    }
    if (format.mFormatTag != kPcmFormat) {
        mError = kNotXa;
        return false;
    }

    mFormat = format;
    mBytesLeft = static_cast<int32_t>(mHeader.mDataSize);
    mStreamPosition = kXaHeadersSize;
    mStreamSize = mStream->GetSize();
    mPosition = 0;
    mBlockOffset = kBlocksSize;
    mDecodedPosition = 0;
    mDecodedSize = 0;
    return true;
}

bool cGZSndSegmentDataSourceXA::Close()
{
    if (IsLocked()) Unlock();
    if (mStream) {
        mStream->AsPersistDBRecord()->Close();
        mStream = nullptr;
        mIsOpen = false;
    }
    return true;
}

uint32_t cGZSndSegmentDataSourceXA::Read(void *out, uint32_t size)
{
    if (mPosition + size > mHeader.mDataSize) size = mHeader.mDataSize - mPosition;
    if (static_cast<int32_t>(size) <= 0) return 0;
    if (IsLocked()) std::memcpy(out, mLockedData + mPosition, size);
    else Decode(out, static_cast<int32_t>(size));
    mPosition += size;
    return size;
}

bool cGZSndSegmentDataSourceXA::IsSupported()
{
    if (mSupported) return true;
    if (mSupportKnown) return false;
    SetSupported(Open());
    return mSupported;
}

bool cGZSndSegmentDataSourceXA::SetSupported(bool supported)
{
    mSupported = supported;
    mSupportKnown = true;
    return true;
}

// ORIGINAL-BUG: nothing moves in the stream (0x435250), so what is read next is what would have been read anyway.
bool cGZSndSegmentDataSourceXA::SetPosition(uint32_t position)
{
    mPosition = position;
    return true;
}

// ORIGINAL-BUG: the compressed blocks are read as if they were the samples (0xb229da), and Close (0xb229ea) unlocks the
// source again: the answer is true, with no data.
bool cGZSndSegmentDataSourceXA::Lock(void **data, uint32_t *size)
{
    if (++mLockCount == 1) {
        mLockedData = new uint8_t[mHeader.mDataSize];
        if (!Open() || !mStream->GetFieldVoid(mLockedData, mHeader.mDataSize)) {
            Unlock();
            return false;
        }
        Close();
    }
    *data = mLockedData;
    *size = mHeader.mDataSize;
    return true;
}

bool cGZSndSegmentDataSourceXA::Unlock()
{
    if (--mLockCount == 0) {
        delete[] mLockedData;
        mLockedData = nullptr;
    }
    return true;
}

int32_t cGZSndSegmentDataSourceXA::Decode(void *out, int32_t size)
{
    if (mBytesLeft < 1) return 0;
    size = std::min(size, mBytesLeft);
    if (mFormat.mChannels != 1 && mFormat.mChannels != 2) return 0;

    auto *destination = static_cast<uint8_t *>(out);
    for (int32_t left = size; left > 0;) {
        const int32_t ready = std::min(mDecodedSize - mDecodedPosition, left);
        if (ready > 0) {
            std::memcpy(destination, reinterpret_cast<const uint8_t *>(mDecoded) + mDecodedPosition, ready);
            mDecodedPosition += ready;
            destination += ready;
            left -= ready;
        } else if (!(mFormat.mChannels == 1 ? DecodeMonoBlock() : DecodeStereoBlock())) {
            return 0;
        }
    }
    mBytesLeft -= size;
    return size;
}

// The header has the predictor in its high four bits and the scale in the low ones. A scale over 12 is silence.
// DEVIATION(ub-fix): 0xb226b9 reads past its tables for a predictor over 3, which no encoder writes; ours wraps it.
int16_t cGZSndSegmentDataSourceXA::Channel::Decode(uint8_t blockHeader, uint32_t bits)
{
    static constexpr float kLastWeights[] = {0.0f, 0.9375f, 1.796875f, 1.53125f};
    static constexpr float kBeforeLastWeights[] = {0.0f, 0.0f, -0.8125f, -0.859375f};
    const uint32_t predictor = (blockHeader >> 4) & 3;
    const uint32_t scale = blockHeader & 0xf;

    const int32_t signedBits = static_cast<int32_t>(bits ^ 8) - 8;
    const float difference = scale <= 12 ? static_cast<float>(signedBits * (0x1000 >> scale)) : 0.0f;
    const float sample = mBeforeLast * kBeforeLastWeights[predictor] + (mLast * kLastWeights[predictor] + difference);
    mBeforeLast = mLast;
    mLast = sample;
    return static_cast<int16_t>(std::lrintf(sample));
}

bool cGZSndSegmentDataSourceXA::DecodeMonoBlock()
{
    if (mBlockOffset >= kBlocksSize && !ReadBlocks()) return false;
    const uint8_t *const block = mBlocks + mBlockOffset;
    int16_t *out = mDecoded;
    for (uint32_t i = 1; i < kChannelBlockSize; ++i) {
        *out++ = mChannels[0].Decode(block[0], block[i] >> 4);
        *out++ = mChannels[0].Decode(block[0], block[i] & 0xf);
    }
    mBlockOffset += kChannelBlockSize;
    mDecodedPosition = 0;
    mDecodedSize = kBlockSamples * sizeof(int16_t);
    return true;
}

bool cGZSndSegmentDataSourceXA::DecodeStereoBlock()
{
    if (mBlockOffset >= kBlocksSize && !ReadBlocks()) return false;
    const uint8_t *const block = mBlocks + mBlockOffset;
    for (uint32_t channel = 0; channel < 2; ++channel) {
        int16_t *out = mDecoded + channel;
        for (uint32_t i = 1; i < kChannelBlockSize; ++i, out += 4) {
            const uint8_t bits = block[2 * i + channel];
            out[0] = mChannels[channel].Decode(block[channel], bits >> 4);
            out[2] = mChannels[channel].Decode(block[channel], bits & 0xf);
        }
    }
    mBlockOffset += 2 * kChannelBlockSize;
    mDecodedPosition = 0;
    mDecodedSize = 2 * kBlockSamples * sizeof(int16_t);
    return true;
}

bool cGZSndSegmentDataSourceXA::ReadBlocks()
{
    try {
        const uint32_t size = std::min(kBlocksSize, mStreamSize - mStreamPosition);
        if (!mStream->GetFieldVoid(mBlocks, size)) {
            mError = kReadFailed;
            return false;
        }
        mStreamPosition += size;
    } catch (...) {
        return false;
    }
    mBlockOffset = 0;
    return true;
}

// ---- cGZSndSegmentWavDataSource --------------------------------------------------------------------------------------

void cGZSndSegmentWavDataSource::CheckLayout()
{
    static_assert(offsetof(cGZSndSegmentWavDataSource, mLockCount) == 0x08);
    static_assert(offsetof(cGZSndSegmentWavDataSource, mStream) == 0x0c);
    static_assert(offsetof(cGZSndSegmentWavDataSource, mSupported) == 0x10);
    static_assert(offsetof(cGZSndSegmentWavDataSource, mDataSize) == 0x14);
    static_assert(offsetof(cGZSndSegmentWavDataSource, mFormat) == 0x1c);
    static_assert(offsetof(cGZSndSegmentWavDataSource, mIsOpen) == 0x30);
    static_assert(offsetof(cGZSndSegmentWavDataSource, mLockedData) == 0x34);
}

bool cGZSndSegmentWavDataSource::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != kIid) return false;
    *out = this;
    AddRef();
    return true;
}

// A source starts closed and without a reference (the constructor 0xb22c42).
uint32_t cGZSndSegmentWavDataSource::Release()
{
    if (mRefCount != 1) return --mRefCount;
    mRefCount = 0;
    Close();
    delete this;
    return 0;
}

// Reads on to the chunk, a word at a time, and its size. False at the end of the stream.
bool cGZSndSegmentWavDataSource::FindChunk(uint32_t tag, uint32_t *size)
{
    uint32_t word = 0;
    while (mStream->GetFieldUint32Array(&word, 1)) {
        if (word != tag) continue;
        uint32_t chunkSize = 0;
        if (!mStream->GetFieldUint32Array(&chunkSize, 1)) return false;
        *size = chunkSize;
        return true;
    }
    return false;
}

// Again from the start of the stream when some of the samples have been read. A data chunk without a size goes on to the
// end of the stream.
// ORIGINAL-BUG: a source stays open when the stream isn't a .wav file (0xb22daf), so a second call answers true.
// DEVIATION(ub-fix): 0xb22dd1 reads the whole format chunk over the members after the format, and past the object for a
// WAVEFORMATEXTENSIBLE; ours skips what is longer than the format.
bool cGZSndSegmentWavDataSource::Open()
{
    if (mIsOpen) {
        if (mPosition == 0) return true;
        mStream->SeekAbsolute(0);
    }
    mIsOpen = true;

    uint32_t formatSize = 0;
    if (!FindChunk(ChunkTag("fmt "), &formatSize)) return false;
    const uint32_t known = std::min<uint32_t>(formatSize, sizeof(mFormat));
    mStream->GetFieldVoid(&mFormat, known);
    if (formatSize > known) mStream->SeekRelative(static_cast<int32_t>(formatSize - known));
    mFormat.mExtraSize = 0;

    if (!FindChunk(ChunkTag("data"), &mDataSize)) return false;
    if (mDataSize == 0) mDataSize = mStream->GetSize() - mStream->GetPosition();
    mPosition = 0;
    return true;
}

bool cGZSndSegmentWavDataSource::Close()
{
    if (mStream) {
        mStream->AsPersistDBRecord()->Close();
        mStream = nullptr;
        mIsOpen = false;
    }
    return true;
}

uint32_t cGZSndSegmentWavDataSource::Read(void *out, uint32_t size)
{
    if (!mIsOpen && !Open()) return 0;
    size = std::min(size, mDataSize - mPosition);
    if (mLockCount != 0) std::memcpy(out, mLockedData + mPosition, size);
    else mStream->GetFieldVoid(out, size);
    mPosition += size;
    return size;
}

bool cGZSndSegmentWavDataSource::Rewind()
{
    SetPosition(0);
    return true;
}

bool cGZSndSegmentWavDataSource::IsSupported()
{
    if (mSupported) return true;
    if (mSupportKnown) return false;
    SetSupported(Open());
    return mSupported;
}

bool cGZSndSegmentWavDataSource::SetSupported(bool supported)
{
    mSupported = supported;
    mSupportKnown = true;
    return true;
}

// ORIGINAL-BUG: the stream goes to that place in the file, not in the samples (0xb22ea5): a sound that starts again
// begins with its headers.
bool cGZSndSegmentWavDataSource::SetPosition(uint32_t position)
{
    mPosition = position;
    return mStream && mStream->SeekAbsolute(position);
}

bool cGZSndSegmentWavDataSource::Unload()
{
    Close();
    if (mLockCount != 0) {
        delete[] mLockedData;
        mLockedData = nullptr;
        mLockCount = 0;
    }
    return true;
}

// ORIGINAL-BUG: makes room for the samples but doesn't read them (0xb22d57), and leaves `size` as it was.
bool cGZSndSegmentWavDataSource::Lock(void **data, uint32_t *)
{
    if (++mLockCount == 1) mLockedData = new uint8_t[mDataSize];
    *data = mLockedData;
    return true;
}

bool cGZSndSegmentWavDataSource::Unlock()
{
    if (--mLockCount == 0) {
        delete[] mLockedData;
        mLockedData = nullptr;
    }
    return true;
}
