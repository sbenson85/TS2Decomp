// The data source for an .xa file: see cWaveXA.h.
#include "audio/cWaveXA.h"

#include "audio/SoundFileImports.h"

#define NOMINMAX
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace {

constexpr IatSlot kIatCloseHandle = &ts2_rva_d9a17c, kIatCreateFileA = &ts2_rva_d9a1ac;
constexpr IatSlot kIatSetFilePointer = &ts2_rva_d9a1b0, kIatReadFile = &ts2_rva_d9a20c;

constexpr uint16_t kPcmFormat = 1; // WAVE_FORMAT_PCM
constexpr uint32_t kFormatSize = offsetof(gzsnd::SndDataFormat, mExtraSize);

} // namespace

void cWaveXA::CheckLayout()
{
    static_assert(offsetof(cWaveXA, mLockedData) == 0x28);
    static_assert(offsetof(cWaveXA, mBlockOffset) == 0xf2c);
    static_assert(offsetof(cWaveXA, mWeights) == 0xf34);
    static_assert(offsetof(cWaveXA, mSamples) == 0xf44);
    static_assert(offsetof(cWaveXA, mBits) == 0xf54);
    static_assert(offsetof(cWaveXA, mScales) == 0xf64);
    static_assert(offsetof(cWaveXA, mHeader) == 0xf6c);
    static_assert(offsetof(cWaveXA, mFormat) == 0xf74);
    static_assert(offsetof(cWaveXA, mBytesLeft) == 0xf8c);
}

cWaveXA::cWaveXA() = default;

cWaveXA *__cdecl cWaveXA::Create() { return new cWaveXA; }

bool cWaveXA::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != kIid) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cWaveXA::Release()
{
    if (mRefCount > 1) return --mRefCount;
    delete this;
    return 0;
}

bool cWaveXA::SetFileName(const char *name)
{
    mFileName.mString = name;
    return true;
}

bool cWaveXA::GetFileName(cIGZString *out)
{
    out->Copy(mFileName);
    return true;
}

// Whether the read worked: a file that ends sooner isn't a failure.
bool cWaveXA::ReadFileInto(void *out, uint32_t size)
{
    DWORD read = 0;
    return ImportSlot<decltype(&::ReadFile), kIatReadFile>()(mFile, out, size, &read, nullptr) != FALSE;
}

// DEVIATION(init): of a file that ends in its format 0xb28336 takes the rest from the stack; ours is zeroes.
cWaveXA::Error cWaveXA::ReadHeaders()
{
    if (!ReadFileInto(&mHeader, sizeof(mHeader))) return kReadFailed;
    if (mHeader.mMagic[0] != 'X' || mHeader.mMagic[1] != 'A') return kNotXa;
    gzsnd::SndDataFormat format{};
    if (!ReadFileInto(&format, kFormatSize)) return kReadFailed;
    if (format.mFormatTag != kPcmFormat) return kNotXa;
    mFormat = format;
    return kNoError;
}

// ORIGINAL-BUG: a file that isn't there gives INVALID_HANDLE_VALUE, which isn't 0 (0xb282af): the first read fails instead.
// ORIGINAL-BUG: a file that can't be used is closed but not forgotten (0xb282ec): the source says that it is open, and
// Close closes the handle again.
// ORIGINAL-BUG: an open source loses its file (0xb282a9).
bool cWaveXA::Open()
{
    mFile = ImportSlot<decltype(&::CreateFileA), kIatCreateFileA>()(mFileName.mString.c_str(), GENERIC_READ, FILE_SHARE_READ,
                                                                    nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (!mFile) {
        mError = kOpenFailed;
        return false;
    }
    if (const Error error = ReadHeaders(); error != kNoError) {
        mError = error;
        ImportSlot<decltype(&::CloseHandle), kIatCloseHandle>()(mFile);
        return false;
    }
    mBytesLeft = static_cast<int32_t>(mHeader.mDataSize);
    mBlockOffset = kBlocksSize;
    return true;
}

bool cWaveXA::Close()
{
    mError = kNoError;
    if (!mFile) return false;
    ImportSlot<decltype(&::CloseHandle), kIatCloseHandle>()(mFile);
    mFile = nullptr;
    return true;
}

// Decodes two samples per channel at a time; of the last two the second may have no room, and is lost.
// ORIGINAL-BUG: with two channels the last 8 bytes of a size that is a multiple of 8 are left as they were (0xb28520), but
// counted.
uint32_t cWaveXA::Read(void *out, uint32_t size)
{
    if (mBytesLeft < 1) return 0;
    const int32_t wanted = std::min(static_cast<int32_t>(size), mBytesLeft);
    int32_t left = wanted;
    auto *samples = static_cast<int16_t *>(out);
    int16_t lost;
    if (mFormat.mChannels == 1) {
        for (; left >= 4; left -= 4, samples += 2)
            if (!DecodeMono(&samples[0], &samples[1])) return 0;
        if (left == 2 && !DecodeMono(&samples[0], &lost)) return 0;
    } else if (mFormat.mChannels == 2) {
        for (; left > 8; left -= 8, samples += 4)
            if (!DecodeStereo(&samples[0], &samples[1], &samples[2], &samples[3])) return 0;
        if (left == 4 && !DecodeStereo(&samples[0], &samples[1], &lost, &lost)) return 0;
    } else {
        return 0;
    }
    mBytesLeft -= wanted;
    return static_cast<uint32_t>(wanted);
}

// ORIGINAL-BUG: the last samples stay (0xb285b0), so the first ones of a sound that starts again are off.
bool cWaveXA::Rewind()
{
    constexpr LONG kHeadersSize = sizeof(FileHeader) + kFormatSize;
    mBlockOffset = kBlocksSize;
    mBytesLeft = static_cast<int32_t>(mHeader.mDataSize);
    const auto seek = ImportSlot<decltype(&::SetFilePointer), kIatSetFilePointer>();
    if (seek(mFile, kHeadersSize, nullptr, FILE_BEGIN) == static_cast<DWORD>(kHeadersSize)) return true;
    mError = kSeekFailed;
    return false;
}

// ORIGINAL-BUG: gives the next 20 bytes of the samples only, whatever their size, in memory that nobody keeps (0xb280e9): it is
// the caller's, and the source isn't locked.
bool cWaveXA::Lock(void **data, uint32_t *size)
{
    constexpr uint32_t kLockedSize = 0x14;
    auto *const samples = new uint8_t[kLockedSize];
    *data = samples;
    const uint32_t read = Read(samples, kLockedSize);
    if (size) *size = read;
    return true;
}

bool cWaveXA::Unlock()
{
    mLockedData.reset();
    return true;
}

bool cWaveXA::ReadBlocks()
{
    if (!ReadFileInto(mBlocks, sizeof(mBlocks))) {
        mError = kReadFailed;
        return false;
    }
    mBlockOffset = 0;
    return true;
}

// The header has the predictor in its high four bits and the scale in the low ones.
// DEVIATION(ub-fix): 0xb27ba4 and 0xb27dc0 read past their tables for a predictor over 3, which no encoder writes; ours wraps
// it.
void cWaveXA::StartBlock(uint32_t channel, uint8_t header)
{
    static constexpr float kLastWeights[] = {0.0f, 0.9375f, 1.796875f, 1.53125f};
    static constexpr float kBeforeLastWeights[] = {0.0f, 0.0f, -0.8125f, -0.859375f};
    const uint32_t predictor = (header >> 4) & 3;
    mWeights[channel] = {kLastWeights[predictor], kBeforeLastWeights[predictor]};
    mScales[channel] = header & 0xf;
}

// A scale over 12 is silence. Samples are rounded down.
int32_t cWaveXA::DecodeSample(uint32_t channel, uint32_t bits)
{
    const Weights &weights = mWeights[channel];
    const Samples &samples = mSamples[channel];
    const uint32_t scale = mScales[channel];
    const int32_t signedBits = static_cast<int32_t>(bits ^ 8) - 8;
    const float difference = scale <= 12 ? static_cast<float>(signedBits * (0x1000 >> scale)) : 0.0f;
    const float last = static_cast<float>(samples.mLast), beforeLast = static_cast<float>(samples.mBeforeLast);
    return static_cast<int32_t>(std::floor(last * weights.mLast + difference + beforeLast * weights.mBeforeLast));
}

void cWaveXA::DecodeByte(uint32_t channel, uint8_t bits, int16_t *first, int16_t *second)
{
    mBits[channel] = {uint32_t(bits >> 4), uint32_t(bits & 0xf)};
    Samples &samples = mSamples[channel];
    const int32_t next = DecodeSample(channel, mBits[channel].mFirst);
    samples = {next, samples.mLast};
    samples = {DecodeSample(channel, mBits[channel].mSecond), next};
    *first = static_cast<int16_t>(samples.mBeforeLast);
    *second = static_cast<int16_t>(samples.mLast);
}

bool cWaveXA::DecodeMono(int16_t *first, int16_t *second)
{
    if (mBlockOffset >= kBlocksSize && !ReadBlocks()) return false;
    if (mBlockOffset % kChannelBlockSize == 0) StartBlock(0, mBlocks[mBlockOffset++]);
    DecodeByte(0, mBlocks[mBlockOffset++], first, second);
    return true;
}

// The channels' bytes take turns.
bool cWaveXA::DecodeStereo(int16_t *left, int16_t *right, int16_t *nextLeft, int16_t *nextRight)
{
    if (mBlockOffset >= kBlocksSize && !ReadBlocks()) return false;
    if (mBlockOffset % kChannelBlockSize == 0) {
        StartBlock(0, mBlocks[mBlockOffset++]);
        StartBlock(1, mBlocks[mBlockOffset++]);
    }
    DecodeByte(0, mBlocks[mBlockOffset++], left, nextLeft);
    DecodeByte(1, mBlocks[mBlockOffset++], right, nextRight);
    return true;
}
