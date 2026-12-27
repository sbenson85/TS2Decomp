// The data source for speech: see cGZSndSegmentDataSourceUTalk.h.
#include "audio/cGZSndSegmentDataSourceUTalk.h"

#include "gz/cIGZPersistDBRecord.h"

#include <algorithm>
#include <cstddef>
#include <cstring>

namespace {

constexpr uint32_t kMagic = 'U' | 'T' << 8 | 'M' << 16 | '0' << 24;

} // namespace

void cGZSndSegmentDataSourceUTalk::CheckLayout()
{
    static_assert(offsetof(cGZSndSegmentDataSourceUTalk, mStream) == 0x08);
    static_assert(offsetof(cGZSndSegmentDataSourceUTalk, mFormat) == 0x0c);
    static_assert(offsetof(cGZSndSegmentDataSourceUTalk, mLockedData) == 0x24);
    static_assert(offsetof(cGZSndSegmentDataSourceUTalk, mCompressed) == 0x2c);
    static_assert(offsetof(cGZSndSegmentDataSourceUTalk, mSupported) == 0x3c);
    static_assert(offsetof(cGZSndSegmentDataSourceUTalk, mFinished) == 0x48);
    static_assert(offsetof(cGZSndSegmentDataSourceUTalk, mDecoder) == 0x4c);
}

cGZSndSegmentDataSourceUTalk::cGZSndSegmentDataSourceUTalk() = default;

bool cGZSndSegmentDataSourceUTalk::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != kIid) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cGZSndSegmentDataSourceUTalk::Release()
{
    if (--mRefCount != 0) return mRefCount;
    Close();
    delete this;
    return 0;
}

void cGZSndSegmentDataSourceUTalk::ForgetSizes()
{
    mCompressedSize = 0;
    mDataSize = 0;
    mBytesMissed = 0;
}

// The magic number, the size of the samples, and the format after its own size. True at once when the source is open.
bool cGZSndSegmentDataSourceUTalk::ReadHeader()
{
    if (mCompressed) return true;
    if (!mStream) return false;

    uint32_t magic = 0, formatSize = 0;
    if (mStream->GetFieldUint32Array(&magic, 1) && magic == kMagic && mStream->GetFieldUint32Array(&mDataSize, 1)) {
        mStream->GetFieldUint32Array(&formatSize, 1);
        if (formatSize == sizeof(mFormat) && mStream->GetFieldVoid(&mFormat, sizeof(mFormat))) {
            if (const uint32_t size = mStream->GetSize()) {
                mCompressedSize = size - sizeof(mFormat) - 3 * sizeof(uint32_t);
                return true;
            }
        }
    }
    ForgetSizes();
    return false;
}

// Reads all of the stream.
// ORIGINAL-BUG: a source that is open already reads on at the end of the stream (0xb28aa5), and forgets the size of its
// samples (0xb28a71); mFinished stays, so a sound that has been read to its end never plays again.
// DEVIATION(leak-fix): 0xb28a8a loses the data that an open source has.
// DEVIATION(init): what the stream doesn't fill is zeroes in ours, not what was on the heap.
bool cGZSndSegmentDataSourceUTalk::Open()
{
    mDataSize = 0;
    if (ReadHeader()) {
        mCompressed = std::make_unique<uint8_t[]>(mCompressedSize);
        mStream->GetFieldVoid(mCompressed.get(), mCompressedSize);
        mDecoder.Start(mCompressed.get(), mCompressed.get() + mCompressedSize);
        mPosition = 0;
        SetSupported(true);
    }
    return mCompressedSize != 0;
}

bool cGZSndSegmentDataSourceUTalk::Close()
{
    if (IsLocked()) Unlock();
    mCompressed.reset();
    ForgetSizes();
    if (mStream) {
        mStream->AsPersistDBRecord()->Close();
        mStream = nullptr;
    }
    return true;
}

// A sample out of range is the end of the sound.
// ORIGINAL-BUG: each call begins with a new frame (0xb28ba9): what is left of the last one is lost.
// ORIGINAL-BUG: the call that comes to the end gives silence instead of the samples before it (0xb28c33).
// DEVIATION(ub-fix): without data the original's decoder reads through a null pointer, which 0xb28b66 catches, or, after Close,
// in the data that was freed (0xb29758); and it writes past the end of an odd size (0xb28bf5).
uint32_t cGZSndSegmentDataSourceUTalk::Read(void *out, uint32_t size)
{
    if (!mCompressed && size != 0) mFinished = true;

    uint32_t left = size;
    auto *samples = static_cast<uint16_t *>(out);
    while (!mFinished && left >= sizeof(*samples)) {
        mDecoder.DecodeFrame(mCompressed.get() + mCompressedSize);
        for (uint32_t i = 0; i < MicroTalkDecoder::kFrameSamples && !mFinished && left >= sizeof(*samples); ++i) {
            uint32_t sample = mDecoder.GetSample(i);
            if (sample >= 0x8000 && sample < 0x18000) {
                mFinished = true;
                sample = 0;
            }
            *samples++ = static_cast<uint16_t>(sample);
            left -= sizeof(*samples);
        }
    }
    if (mFinished) std::memset(out, 0, size);
    mBytesMissed += left;
    return size - left;
}

bool cGZSndSegmentDataSourceUTalk::IsSupported()
{
    if (!mSupportKnown) {
        SetSupported(ReadHeader());
        ForgetSizes();
    }
    return mSupported;
}

bool cGZSndSegmentDataSourceUTalk::SetSupported(bool supported)
{
    mSupported = supported;
    mSupportKnown = true;
    return true;
}

bool cGZSndSegmentDataSourceUTalk::SetPosition(uint32_t position)
{
    mPosition = position;
    return true;
}

// ORIGINAL-BUG: Open has read the stream to its end (0xb28a05), so this fails with a stream that gives no more. With one that
// does, what is read isn't the samples but the stream again, and Close (0xb28a4a) unlocks the source: the answer is true,
// with no data.
// DEVIATION(ub-fix): 0xb28a5b asks for the stream's size after Close has let the stream go, and 0xb28a3d reads the whole
// stream into room for the samples. Ours asks before, and has room for either.
bool cGZSndSegmentDataSourceUTalk::Lock(void **data, uint32_t *size)
{
    const uint32_t streamSize = mStream ? mStream->GetSize() : 0;
    if (++mLockCount == 1) {
        if (!Open()) {
            Unlock();
            return false;
        }
        mLockedData = std::make_unique<uint8_t[]>(std::max(mDataSize, streamSize));
        if (!mStream->GetFieldVoid(mLockedData.get(), streamSize)) {
            Unlock();
            return false;
        }
        Close();
    }
    *data = mLockedData.get();
    *size = streamSize;
    return true;
}

bool cGZSndSegmentDataSourceUTalk::Unlock()
{
    if (--mLockCount == 0) mLockedData.reset();
    return true;
}
