// Speech compressed with Speex: see cGZSpeexCodec.h.
#include "audio/cGZSpeexCodec.h"

#include "gz/cIGZPersistDBRecord.h"

extern "C" {
#include <sb_celp.h>
#include <speex.h>
#include <speex_bits.h>
}

#include <intrin.h>

#include <algorithm>
#include <cstddef>
#include <iterator>

namespace {

constexpr uint32_t kMagic = 0x31585053; // "SPX1"
constexpr uint8_t kVersion = 1;
constexpr uint32_t kInputStreamIid = 0x051b11bd; // cIGZIStream

// ---- samples from the library's decoder ----
// The game's library is the released one but for the end of its decoder: each mode has a function more, which decodes to 16-bit
// samples (0xb18567, 0xb1b1c9), and the wideband modes put their two bands together with other arithmetic, which rounds
// differently. What follows does the same with the bands that the released library decodes.

constexpr int32_t kLargestFrame = 640; // ultra-wideband

// Every other coefficient of the filter that puts the bands together (h0 in the library's sb_celp.c). The filter is symmetric:
// the coefficients between these are the same ones from the last to the first.
constexpr int32_t kFilterSize = 32;
constexpr float kFilter[kFilterSize] = {
    3.596189e-05f, -0.0001104587f, 0.0002298438f, -0.0003823631f, 0.0005308539f, -0.0006243724f, 0.0005743159f, -0.0002584767f,
    -0.0004857935f, 0.001894714f, -0.004313674f, 0.00828756f, -0.01485397f, 0.026447f, -0.05095487f, 0.1382363f,
    0.4600981f, -0.09779096f, 0.05543245f, -0.03764973f, 0.02716055f, -0.01994365f, 0.01459396f, -0.01050689f,
    0.007367171f, -0.004989147f, 0.003235877f, -0.001986177f, 0.00113826f, -0.0005953563f, 0.0002790277f, -0.0001123515f,
};

// The two bands' samples, the last one first, up to those of the frame before that the filter still needs.
struct Bands {
    int32_t mSize; // of a band's frame
    float mLow[kLargestFrame / 2 + kFilterSize], mHigh[kLargestFrame / 2 + kFilterSize];
};

void ReadHistory(const float *history, float *out) // every other word of the library's
{
    for (int32_t i = 0; i < kFilterSize; ++i) out[i] = history[2 * i + 1];
}

// Decodes a frame, but for putting its bands together: what the released library makes of them isn't used.
int DecodeBands(void *decoder, SpeexBits *bits, Bands &bands)
{
    float unused[kLargestFrame];
    const SBDecState &state = *static_cast<const SBDecState *>(decoder);
    bands.mSize = state.frame_size;
    ReadHistory(state.g0_mem, bands.mLow + bands.mSize);
    ReadHistory(state.g1_mem, bands.mHigh + bands.mSize);
    const int result = sb_decode(decoder, bits, unused);
    std::reverse_copy(state.x0d, state.x0d + bands.mSize, bands.mLow);
    std::reverse_copy(state.high, state.high + bands.mSize, bands.mHigh);
    return result;
}

// Adds four products, in the original's order. It doesn't return the sum: MSVC may work out a float that a function returns on
// the FPU, which rounds less.
void FilterFour(const float *samples, const float (&filter)[4], float &sum)
{
    sum += (samples[0] * filter[0] + samples[1] * filter[1]) + (samples[2] * filter[2] + samples[3] * filter[3]);
}

// The library's decoding function of the wideband mode, for the lower band of an ultra-wideband decoder. 0xb1b109
int DecodeWidebandToFloat(void *decoder, SpeexBits *bits, float *samples)
{
    Bands bands;
    const int result = DecodeBands(decoder, bits, bands);
    if (result != 0) return result;

    float difference[std::size(bands.mLow)], sum[std::size(bands.mLow)];
    for (int32_t i = 0; i < bands.mSize + kFilterSize; ++i) { // 0xb1ae1b
        difference[i] = bands.mLow[i] - bands.mHigh[i];
        sum[i] = bands.mLow[i] + bands.mHigh[i];
    }
    for (int32_t first = bands.mSize - 1; first >= 0; --first) { // 0xb1af18
        float even = 0, odd = 0;
        for (int32_t i = 0; i < kFilterSize; i += 4) {
            const float *const f = kFilter + i, *const last = kFilter + kFilterSize - 1 - i;
            FilterFour(difference + first + i, {2 * f[0], 2 * f[1], 2 * f[2], 2 * f[3]}, even);
            FilterFour(sum + first + i, {2 * last[0], 2 * last[-1], 2 * last[-2], 2 * last[-3]}, odd);
        }
        *samples++ = even;
        *samples++ = odd;
    }
    return 0;
}

int16_t ClampSample(float sample) // 0xb1b0ea
{
    return static_cast<int16_t>(std::clamp(sample, -32768.0f, 32767.0f));
}

// Leaves `samples` as they are when the library can't decode the frame, as DecodeNarrowband does.
void DecodeWideband(void *decoder, SpeexBits *bits, int16_t *samples) // 0xb1b1c9
{
    Bands bands;
    if (DecodeBands(decoder, bits, bands) != 0) return;

    int16_t difference[std::size(bands.mLow)], sum[std::size(bands.mLow)];
    for (int32_t i = 0; i < bands.mSize + kFilterSize; ++i) { // 0xb1ae4f
        difference[i] = ClampSample(bands.mLow[i] - bands.mHigh[i]);
        sum[i] = ClampSample(bands.mLow[i] + bands.mHigh[i]);
    }
    const auto toFixed = [](float coefficient) { return static_cast<int16_t>(2 * coefficient * 0x8000); };
    for (int32_t first = bands.mSize - 1; first >= 0; --first) { // 0xb1b04e
        int32_t even = 0, odd = 0;
        for (int32_t i = 0; i < kFilterSize; ++i) {
            even += difference[first + i] * toFixed(kFilter[i]);
            odd += sum[first + i] * toFixed(kFilter[kFilterSize - 1 - i]);
        }
        *samples++ = static_cast<int16_t>((even * 2 + 0x8000) >> 16);
        *samples++ = static_cast<int16_t>((odd * 2 + 0x8000) >> 16);
    }
}

// A decoder and an encoder begin with their mode (the library's own functions rely on it).
int GetDecoderMode(const void *decoder)
{
    return (*static_cast<const SpeexMode *const *>(decoder))->modeID;
}

int32_t GetDecoderFrameSize(void *decoder)
{
    int size = 0;
    speex_decoder_ctl(decoder, SPEEX_GET_FRAME_SIZE, &size);
    return size;
}

void DecodeNarrowband(void *decoder, SpeexBits *bits, int16_t *samples) // 0xb18567
{
    float decoded[kLargestFrame];
    if (speex_decode(decoder, bits, decoded) != 0) return;
    // ORIGINAL-BUG: a sample too large for 16 bits wraps around (0xb176cd), where the other modes clamp it.
    std::transform(decoded, decoded + GetDecoderFrameSize(decoder), samples,
                   [](float sample) { return static_cast<int16_t>(static_cast<int32_t>(sample)); });
}

void *MakeDecoder(SpeexMode *mode)
{
    void *const decoder = speex_decoder_init(mode);
    if (decoder && mode == &speex_uwb_mode) {
        static SpeexMode lowerMode = [] {
            SpeexMode wideband = speex_wb_mode;
            wideband.dec = &DecodeWidebandToFloat;
            return wideband;
        }();
        static_cast<SBDecState *>(static_cast<SBDecState *>(decoder)->st_low)->mode = &lowerMode;
    }
    return decoder;
}

} // namespace

void cGZSpeexCodec::CheckLayout()
{
    static_assert(sizeof(SpeexBits) == sizeof(mBits));
    static_assert(offsetof(cGZSpeexCodec, mRefCount) == 0x08);
    static_assert(offsetof(cGZSpeexCodec, mBits) == 0x0c);
    static_assert(offsetof(cGZSpeexCodec, mMode) == 0x30);
    static_assert(offsetof(cGZSpeexCodec, mEncoder) == 0x34);
    static_assert(offsetof(cGZSpeexCodec, mIsEncoding) == 0x38);
    static_assert(offsetof(cGZSpeexCodec, mEncodedSize) == 0x3c);
    static_assert(offsetof(cGZSpeexCodec, mFrameBytes) == 0x40);
    static_assert(offsetof(cGZSpeexCodec, mDecoder) == 0x4c);
    static_assert(offsetof(cGZSpeexCodec, mIsDecoding) == 0x50);
    static_assert(offsetof(cGZSpeexCodec, mNextSample) == 0x54);
    static_assert(offsetof(cGZSpeexCodec, mSamplesSize) == 0x58);
    static_assert(offsetof(cGZSpeexCodec, mFrameToEncode) == 0x5c);
    static_assert(offsetof(cGZSpeexCodec, mDecodedFrame) == 0x68);
    static_assert(offsetof(cGZSpeexCodec, mSampleCount) == 0x74);
    static_assert(offsetof(cGZSpeexCodec, mFrameSize) == 0x78);
    static_assert(offsetof(cGZSpeexCodec, mRecord) == 0x7c);
    static_assert(offsetof(cGZSpeexCodec, mStream) == 0x80);
    static_assert(offsetof(cGZSpeexCodec, mIsOpen) == 0x84);
    static_assert(offsetof(cGZSpeexCodec, mFormat) == 0x88);
    static_assert(offsetof(cGZSpeexCodec, mIsSupported) == 0x9c);
    static_assert(offsetof(cGZSpeexCodec, mIsSupportKnown) == 0x9d);
}

cGZSpeexCodec::cGZSpeexCodec() : mMode(&speex_uwb_mode)
{
    sSimdLevel = FindSimdLevel();
}

// DEVIATION(leak-fix): 0xb16921 leaves what is still encoding or decoding, as the source of a sound that isn't closed is.
cGZSpeexCodec::~cGZSpeexCodec()
{
    DestroyEncoder();
    DestroyDecoder();
}

cGZSpeexCodec *__cdecl cGZSpeexCodec::Create()
{
    return new cGZSpeexCodec;
}

uint32_t cGZSpeexCodec::FindSimdLevel()
{
    constexpr uint32_t kSse = 1u << 25, k3DNow = 1u << 31; // in edx
    int basic[4], count[4], extended[4] = {};              // eax, ebx, ecx, edx
    __cpuid(basic, 1);
    __cpuid(count, static_cast<int>(0x80000000));
    if (static_cast<uint32_t>(count[0]) >= 0x80000001) __cpuid(extended, static_cast<int>(0x80000001));
    if (basic[3] & kSse) return 2; // the original also tries an instruction (0xb16b7b)
    return extended[3] & k3DNow ? 1 : 0;
}

bool cGZSpeexCodec::QueryInterface(uint32_t riid, void **out)
{
    if (riid == 1 || riid == cIGZSndDataSource::kIid) *out = static_cast<cIGZSndDataSource *>(this);
    else if (riid == cIGZSpeexCodec::kIid) *out = static_cast<cIGZSpeexCodec *>(this);
    else return false;
    AddRef();
    return true;
}

uint32_t cGZSpeexCodec::Release()
{
    if (--mRefCount != 0) return mRefCount;
    delete this;
    return 0;
}

void cGZSpeexCodec::SelectMode(int32_t mode)
{
    if (mode >= kNarrowband && mode <= kUltraWideband) mMode = speex_mode_list[mode];
}

// ---- the encoder ----

// DEVIATION(ub-fix): the encoder and the decoder share the bits, which are made with the first of them and go with the last.
// The original makes and frees them with each: with both, it loses one buffer and frees the other twice (0xb16a5f, 0xb16b2a).
void cGZSpeexCodec::DestroyEncoder()
{
    if (!mEncoder) return;
    speex_encoder_destroy(mEncoder);
    mEncoder = nullptr;
    if (!mDecoder) speex_bits_destroy(Bits());
}

bool cGZSpeexCodec::StartEncoding(cIGZOStream *out, int32_t mode, uint32_t dataSize)
{
    if (mIsEncoding) return false;
    DestroyEncoder(); // DEVIATION(leak-fix): 0xb16aa8 forgets the one whose header couldn't be written
    SelectMode(mode);
    mEncoder = speex_encoder_init(mMode);
    if (!mEncoder) return false;

    mSamplesSize = dataSize;
    speex_encoder_ctl(mEncoder, SPEEX_GET_FRAME_SIZE, &mFrameSize);
    mFrameToEncode.resize(mFrameSize);
    mSampleCount = 0;
    if (!mDecoder) speex_bits_init(Bits());
    mIsEncoding = WriteHeader(out);
    return mIsEncoding;
}

bool cGZSpeexCodec::StopEncoding(cIGZOStream *out)
{
    if (!mIsEncoding) return false;
    WriteFrame(out);
    mIsEncoding = false;
    DestroyEncoder();
    return true;
}

bool cGZSpeexCodec::Encode(cIGZOStream *out, const int16_t *samples, uint32_t count)
{
    if (!mIsEncoding) return false;
    for (; count != 0; --count) {
        if (mSampleCount >= mFrameSize) {
            WriteFrame(out);
            mSampleCount = 0;
        }
        mFrameToEncode[mSampleCount++] = *samples++;
    }
    return true;
}

bool cGZSpeexCodec::WriteHeader(cIGZOStream *out)
{
    return static_cast<uint8_t>(out->SetUint32(kMagic)) && static_cast<uint8_t>(out->SetUint8(kVersion)) &&
           static_cast<uint8_t>(out->SetUint32(mSamplesSize)) && static_cast<uint8_t>(out->SetSint32(mMode->modeID)) &&
           static_cast<uint8_t>(out->SetUint16(static_cast<uint16_t>(mFrameSize)));
}

bool cGZSpeexCodec::WriteFrame(cIGZOStream *out)
{
    if (!mIsEncoding) return false;
    std::fill(mFrameToEncode.begin() + mSampleCount, mFrameToEncode.end(), 0.0f);
    speex_bits_reset(Bits());
    speex_encode(mEncoder, mFrameToEncode.data(), Bits());

    const int32_t size = speex_bits_nbytes(Bits());
    if (mFrameBytes.size() < static_cast<uint32_t>(size)) mFrameBytes.resize(size);
    const int32_t written = speex_bits_write(Bits(), mFrameBytes.data(), static_cast<int32_t>(mFrameBytes.size()));
    mEncodedSize += size;
    return written == size && static_cast<uint8_t>(out->SetUint8(static_cast<uint8_t>(size))) &&
           static_cast<uint8_t>(out->SetVoid(mFrameBytes.data(), size));
}

bool cGZSpeexCodec::SetEncoderOption(int32_t request, int32_t value)
{
    if (!mEncoder) return false;
    speex_encoder_ctl(mEncoder, request, &value);
    return true;
}

bool cGZSpeexCodec::SetEncoderOption(int32_t request, float value)
{
    if (!mEncoder) return false;
    speex_encoder_ctl(mEncoder, request, &value);
    return true;
}

bool cGZSpeexCodec::GetEncoderOption(int32_t request, int32_t *value)
{
    if (!mEncoder) return false;
    speex_encoder_ctl(mEncoder, request, value);
    return true;
}

bool cGZSpeexCodec::GetEncoderOption(int32_t request, float *value)
{
    if (!mEncoder) return false;
    speex_encoder_ctl(mEncoder, request, value);
    return true;
}

// ---- the decoder ----

void cGZSpeexCodec::DestroyDecoder()
{
    if (!mDecoder) return;
    speex_decoder_destroy(mDecoder);
    mDecoder = nullptr;
    if (!mEncoder) speex_bits_destroy(Bits());
}

bool cGZSpeexCodec::StartDecoding(cIGZIStream *in)
{
    if (mIsDecoding) return true;
    if (!ReadHeader(in)) return false;
    mDecoder = MakeDecoder(mMode);
    if (!mDecoder) return false;

    // DEVIATION(ub-fix): 0xb16a1b takes the size from the header alone, and a smaller one than the mode's is written past.
    mDecodedFrame.resize(std::max(mFrameSize, GetDecoderFrameSize(mDecoder)));
    mSampleCount = 0;
    if (!mEncoder) speex_bits_init(Bits());
    mIsDecoding = true;
    return true;
}

bool cGZSpeexCodec::StopDecoding()
{
    mIsDecoding = false;
    DestroyDecoder();
    return true;
}

bool cGZSpeexCodec::Decode(cIGZIStream *in, int16_t *samples, uint32_t *count)
{
    uint32_t left = *count;
    *count = 0;
    if (!mIsDecoding) return false;
    while (left != 0) {
        if (mSampleCount == 0 && !ReadFrame(in)) return false;
        const uint32_t size = std::min(left, static_cast<uint32_t>(mSampleCount));
        std::copy_n(mDecodedFrame.begin() + mNextSample, size, samples + *count);
        *count += size;
        mNextSample += size;
        mSampleCount -= size;
        left -= size;
    }
    return true;
}

bool cGZSpeexCodec::ReadHeader(cIGZIStream *in)
{
    uint32_t magic = 0;
    if (!in->GetUint32(&magic) || magic != kMagic) return false;
    uint8_t version = 0;
    if (!in->GetUint8(&version) || version != kVersion) return false;
    int32_t mode = 0;
    if (!in->GetUint32(&mSamplesSize) || !in->GetSint32(&mode)) return false;
    SelectMode(mode);
    uint16_t frameSize = 0;
    if (!in->GetUint16(&frameSize)) return false;
    mFrameSize = frameSize;
    return true;
}

// ORIGINAL-BUG: 0xb16e23 doesn't look at whether the library could decode the frame: a damaged one plays the last one again.
bool cGZSpeexCodec::ReadFrame(cIGZIStream *in)
{
    if (!mIsDecoding) return false;
    uint8_t size = 0;
    if (!in->GetUint8(&size)) return false;
    if (mFrameBytes.size() < size) mFrameBytes.resize(size);
    if (!static_cast<uint8_t>(in->GetVoid(mFrameBytes.data(), size))) return false;

    speex_bits_read_from(Bits(), mFrameBytes.data(), size);
    if (GetDecoderMode(mDecoder) == kNarrowband) DecodeNarrowband(mDecoder, Bits(), mDecodedFrame.data());
    else DecodeWideband(mDecoder, Bits(), mDecodedFrame.data());
    mNextSample = 0;
    // DEVIATION(ub-fix): the size may be an encoder's, started since, and larger than the frame (0xb16e28).
    mSampleCount = std::min(mFrameSize, static_cast<int32_t>(mDecodedFrame.size()));
    return true;
}

// ---- the data source ----

bool cGZSpeexCodec::Open()
{
    if (!mRecord) return false;
    if (IsOpen()) {
        StopDecoding();
        if (mRecord) mRecord->SeekAbsolute(0);
        mIsOpen = false;
    }
    mRecord->QueryInterface(kInputStreamIid, mStream.AsPPVoid());
    if (!mStream || !StartDecoding(mStream.Get())) return false;

    // mFormatTag stays 0.
    mFormat = {};
    mFormat.mChannels = 1;
    mFormat.mBlockAlign = sizeof(int16_t);
    mFormat.mBitsPerSample = 16;
    switch (mMode->modeID) {
    case kNarrowband: mFormat.mSamplesPerSecond = 8000; break;
    case kWideband: mFormat.mSamplesPerSecond = 16000; break;
    case kUltraWideband: mFormat.mSamplesPerSecond = 32000; break;
    }
    mFormat.mBytesPerSecond = mFormat.mSamplesPerSecond * 16; // ORIGINAL-BUG: bits per second (0xb16ceb)
    mIsOpen = true;
    return true;
}

bool cGZSpeexCodec::Close()
{
    StopDecoding();
    if (mRecord) mRecord->AsPersistDBRecord()->Close();
    mIsOpen = false;
    return true;
}

uint32_t cGZSpeexCodec::GetDataSize()
{
    return IsOpen() ? mSamplesSize : 0;
}

uint32_t cGZSpeexCodec::Read(void *out, uint32_t size)
{
    if (!IsOpen()) return 0;
    uint32_t count = size / sizeof(int16_t);
    Decode(mStream.Get(), static_cast<int16_t *>(out), &count);
    return count * sizeof(int16_t);
}

bool cGZSpeexCodec::IsSupported()
{
    if (mIsSupported) return true;
    if (mIsSupportKnown) return false;
    SetSupported(Open());
    return mIsSupported;
}

bool cGZSpeexCodec::SetSupported(bool supported)
{
    mIsSupported = supported;
    mIsSupportKnown = true;
    return true;
}
