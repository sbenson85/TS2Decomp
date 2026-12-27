#include "gz/MadCowCodec.h"

#include "rz/cRZLock.h"

#include <algorithm>
#include <cstring>

namespace madcow {

// ---- SampleRing ----

namespace {

// The ADPCM predictors: what the last sample and the one before it count for, in 1/256ths.
struct Predictor {
    int32_t last;
    int32_t beforeLast;
};
constexpr Predictor kPredictors[4] = {{0, 0}, {240, 0}, {460, -208}, {392, -220}};

// What a block's header byte says: the predictor in its high nibble, how far the block's nibbles are shifted down in its low.
struct BlockHeader {
    explicit BlockHeader(uint8_t header) : predictor(kPredictors[header >> 4]), shift((header & 0xf) + 8) {}

    // `code` has the sample's nibble in its low four bits.
    int16_t Decode(uint32_t code, int32_t last, int32_t beforeLast) const
    {
        const int32_t step = static_cast<int32_t>(code << 28) >> shift;
        const int32_t sample = (step + predictor.last * last + predictor.beforeLast * beforeLast) >> 8;
        return static_cast<int16_t>(std::clamp(sample, -0x8000, 0x7fff));
    }

    Predictor predictor;
    int32_t shift;
};

uint32_t BytesBetween(const int16_t *from, const int16_t *to) { return static_cast<uint32_t>(to - from) * sizeof(int16_t); }

} // namespace

SampleRing::SampleRing() = default;
SampleRing::~SampleRing() = default;

bool SampleRing::Reset()
{
    if (mSamples.size() < kSamples) mSamples.resize(kSamples);
    mRead = mWrite = mSamples.data();
    for (History &history : mHistory) history = {};
    return true;
}

uint32_t SampleRing::Held() const
{
    if (mRead == mWrite) return 0;
    if (mRead < mWrite) return static_cast<uint32_t>(mWrite - mRead);
    const int16_t *const begin = mSamples.data();
    return static_cast<uint32_t>((begin + mSamples.size() - mRead) + (mWrite - begin));
}

uint32_t SampleRing::Take(void *out, uint32_t bytes)
{
    cRZLock lock(&mLock);
    int16_t *const begin = mSamples.data();
    int16_t *const end = begin + mSamples.size();
    const bool wraps = mWrite < mRead;
    const uint32_t first = BytesBetween(mRead, wraps ? end : mWrite); // in one piece from the read position
    const uint32_t taken = std::min(bytes, wraps ? first + BytesBetween(begin, mWrite) : first);
    if (first < taken) {
        const uint32_t second = taken - first;
        std::memcpy(out, mRead, first);
        std::memcpy(static_cast<uint8_t *>(out) + first, begin, second);
        mRead = begin + second / sizeof(int16_t);
    } else {
        std::memcpy(out, mRead, taken);
        mRead += taken / sizeof(int16_t);
        if (mRead == end) mRead = begin;
    }
    return taken;
}

bool SampleRing::Append(int16_t sample)
{
    *mWrite++ = sample;
    if (mWrite == mSamples.data() + mSamples.size()) mWrite = mSamples.data();
    return mWrite != mRead;
}

bool SampleRing::DecodeMono(const uint8_t *data, uint32_t blocks)
{
    cRZLock lock(&mLock);
    History &history = mHistory[0];
    for (; blocks != 0; --blocks) {
        const BlockHeader header(*data++);
        for (uint32_t i = 0; i < kSamplesPerBlock / 2; ++i) {
            const uint8_t codes = *data++;
            const int16_t even = header.Decode(codes >> 4, history.odd, history.even);
            if (!Append(even)) return false;
            history.even = even;
            const int16_t odd = header.Decode(codes, history.even, history.odd);
            if (!Append(odd)) return false;
            history.odd = odd;
        }
    }
    return true;
}

bool SampleRing::DecodeStereo(const uint8_t *left, const uint8_t *right, uint32_t blocks)
{
    cRZLock lock(&mLock);
    bool room = true;
    for (; blocks != 0; --blocks) {
        const BlockHeader headers[2] = {BlockHeader(*left++), BlockHeader(*right++)};
        for (uint32_t i = 0; i < kSamplesPerBlock / 2; ++i) {
            const uint8_t codes[2] = {*left++, *right++};
            int16_t even[2], odd[2];
            for (int32_t channel = 0; channel < 2; ++channel) {
                History &history = mHistory[channel];
                history.even = even[channel] = headers[channel].Decode(codes[channel] >> 4, history.odd, history.even);
                history.odd = odd[channel] = headers[channel].Decode(codes[channel], history.even, history.odd);
            }
            // Once the ring is full the rest is decoded, for the history, but not kept.
            room = room && Append(even[0]) && Append(even[1]) && Append(odd[0]) && Append(odd[1]);
        }
    }
    return room;
}

// ---- BitReader ----

void BitReader::Start(const uint16_t *data)
{
    mWindow = static_cast<uint32_t>(data[0]) << 16 | data[1];
    mCount = 32;
    mNext = data + 2;
}

// 0xc60ae0, `bits` in a register there.
void BitReader::Skip(int32_t bits)
{
    mCount -= bits;
    mWindow <<= bits;
    if (mCount < 16) {
        mWindow |= static_cast<uint32_t>(*mNext++) << (16 - mCount);
        mCount += 16;
    }
}

// ---- CodeTables ----

namespace {

// MPEG-1's codes for a run of zeros and the size of the coefficient after it (ISO/IEC 11172-2, annex B, "DCT coefficients").
// A sign bit follows each.
struct RunLevelCode {
    uint8_t length;
    uint8_t run;
    uint8_t level;
    uint8_t code;
};
constexpr RunLevelCode kRunLevelCodes[] = {
    {2, 0, 1, 0x03},   {3, 1, 1, 0x03},   {4, 0, 2, 0x04},   {4, 2, 1, 0x05},   {5, 0, 3, 0x05},   {5, 3, 1, 0x07},
    {5, 4, 1, 0x06},   {6, 1, 2, 0x06},   {6, 5, 1, 0x07},   {6, 6, 1, 0x05},   {6, 7, 1, 0x04},   {7, 0, 4, 0x06},
    {7, 2, 2, 0x04},   {7, 8, 1, 0x07},   {7, 9, 1, 0x05},   {8, 0, 5, 0x26},   {8, 0, 6, 0x21},   {8, 1, 3, 0x25},
    {8, 3, 2, 0x24},   {8, 10, 1, 0x27},  {8, 11, 1, 0x23},  {8, 12, 1, 0x22},  {8, 13, 1, 0x20},  {10, 0, 7, 0x0a},
    {10, 1, 4, 0x0c},  {10, 2, 3, 0x0b},  {10, 4, 2, 0x0f},  {10, 5, 2, 0x09},  {10, 14, 1, 0x0e}, {10, 15, 1, 0x0d},
    {10, 16, 1, 0x08}, {12, 0, 8, 0x1d},  {12, 0, 9, 0x18},  {12, 0, 10, 0x13}, {12, 0, 11, 0x10}, {12, 1, 5, 0x1b},
    {12, 2, 4, 0x14},  {12, 3, 3, 0x1c},  {12, 4, 3, 0x12},  {12, 6, 2, 0x1e},  {12, 7, 2, 0x15},  {12, 8, 2, 0x11},
    {12, 17, 1, 0x1f}, {12, 18, 1, 0x1a}, {12, 19, 1, 0x19}, {12, 20, 1, 0x17}, {12, 21, 1, 0x16}, {13, 0, 12, 0x1a},
    {13, 0, 13, 0x19}, {13, 0, 14, 0x18}, {13, 0, 15, 0x17}, {13, 1, 6, 0x16},  {13, 1, 7, 0x15},  {13, 2, 5, 0x14},
    {13, 3, 4, 0x13},  {13, 5, 3, 0x12},  {13, 9, 2, 0x11},  {13, 10, 2, 0x10}, {13, 22, 1, 0x1f}, {13, 23, 1, 0x1e},
    {13, 24, 1, 0x1d}, {13, 25, 1, 0x1c}, {13, 26, 1, 0x1b}, {14, 0, 16, 0x1f}, {14, 0, 17, 0x1e}, {14, 0, 18, 0x1d},
    {14, 0, 19, 0x1c}, {14, 0, 20, 0x1b}, {14, 0, 21, 0x1a}, {14, 0, 22, 0x19}, {14, 0, 23, 0x18}, {14, 0, 24, 0x17},
    {14, 0, 25, 0x16}, {14, 0, 26, 0x15}, {14, 0, 27, 0x14}, {14, 0, 28, 0x13}, {14, 0, 29, 0x12}, {14, 0, 30, 0x11},
    {14, 0, 31, 0x10}, {15, 0, 32, 0x18}, {15, 0, 33, 0x17}, {15, 0, 34, 0x16}, {15, 0, 35, 0x15}, {15, 0, 36, 0x14},
    {15, 0, 37, 0x13}, {15, 0, 38, 0x12}, {15, 0, 39, 0x11}, {15, 0, 40, 0x10}, {15, 1, 8, 0x1f},  {15, 1, 9, 0x1e},
    {15, 1, 10, 0x1d}, {15, 1, 11, 0x1c}, {15, 1, 12, 0x1b}, {15, 1, 13, 0x1a}, {15, 1, 14, 0x19}, {16, 1, 15, 0x13},
    {16, 1, 16, 0x12}, {16, 1, 17, 0x11}, {16, 1, 18, 0x10}, {16, 6, 3, 0x14},  {16, 11, 2, 0x1a}, {16, 12, 2, 0x19},
    {16, 13, 2, 0x18}, {16, 14, 2, 0x17}, {16, 15, 2, 0x16}, {16, 16, 2, 0x15}, {16, 27, 1, 0x1f}, {16, 28, 1, 0x1e},
    {16, 29, 1, 0x1d}, {16, 30, 1, 0x1c}, {16, 31, 1, 0x1b},
};

constexpr uint32_t Entry(int32_t level, uint32_t run, uint32_t length)
{
    return static_cast<uint32_t>(level) << 22 | run << 16 | length;
}

// Puts `entry` in every place of a table, looked up by `indexBits` bits, that begins with a code of `length` bits.
void AddCode(uint32_t *table, uint32_t indexBits, uint32_t code, uint32_t length, uint32_t entry)
{
    const uint32_t places = 1u << (indexBits - length);
    std::fill_n(table + code * places, places, entry);
}

} // namespace

CodeTables CodeTables::Build()
{
    CodeTables tables = {};
    // ORIGINAL-BUG: the brightest byte, 127, is left out and comes out black (0xc60bb0).
    for (int32_t sample = -128; sample < 127; ++sample)
        tables.mClamp[static_cast<uint8_t>(sample)] = static_cast<uint8_t>(std::clamp(sample, -64, 63) + 64);

    std::fill_n(tables.mFirst, 8, kMiddleCode); // six zeros
    tables.mFirst[0] = kLongCode;
    AddCode(tables.mFirst, 9, 0b000001, 6, kEscape);
    AddCode(tables.mFirst, 9, 0b10, 2, kEndOfBlock);
    for (const RunLevelCode &c : kRunLevelCodes) {
        const uint32_t length = c.length + 1u; // with the sign
        for (uint32_t negative = 0; negative < 2; ++negative) {
            const uint32_t code = c.code * 2u | negative;
            const int32_t level = negative ? -c.level : c.level;
            if (length <= 9)
                AddCode(tables.mFirst, 9, code, length, Entry(level, c.run, length));
            else if (length <= 14)
                AddCode(tables.mMiddle, 8, code, length - 6, Entry(level, c.run, length - 6));
            else
                AddCode(tables.mLong, 8, code, length - 9, Entry(level, c.run, length - 9));
        }
    }

    AddCode(tables.mVector, 6, 0, 1, Entry(0, 0, 1));
    for (int32_t i = 0; i < 16; ++i) {
        tables.mVector[32 + i] = Entry(i + 1, 0, 6);
        tables.mVector[48 + i] = Entry(i - 16, 0, 6);
    }
    return tables;
}

// ---- PictureDecoder ----

namespace {

const CodeTables &Codes()
{
    static const CodeTables tables = CodeTables::Build();
    return tables;
}

// MPEG-1's default quantiser matrix.
constexpr uint8_t kQuantiserMatrix[64] = {
    8,  16, 19, 22, 26, 27, 29, 34, //
    16, 16, 22, 24, 27, 29, 34, 37, //
    19, 22, 26, 27, 29, 34, 34, 38, //
    22, 22, 26, 27, 29, 34, 37, 40, //
    22, 26, 27, 29, 32, 35, 40, 48, //
    26, 27, 29, 32, 35, 40, 48, 58, //
    26, 27, 29, 34, 38, 46, 56, 69, //
    27, 29, 35, 38, 46, 56, 69, 83,
};

// The transform wants its input scaled by these along both directions: 1 / (sqrt(2) * cos(k * pi / 16)), but 1 for the first.
constexpr double kTransformScale[8] = {1.0,
                                       0.7209598220069479,
                                       0.7653668647301796,
                                       0.8504300947672564,
                                       1.0,
                                       1.2727585805728336,
                                       1.847759065022573,
                                       3.6245097854115502};

// Where the coefficients go in the block, in the order they are coded: diagonals, down the first column first.
constexpr uint8_t kZigzag[64] = {
    0,  8,  1,  2,  9,  16, 24, 17, 10, 3,  4,  11, 18, 25, 32, 40, 33, 26, 19, 12, 5,  6,
    13, 20, 27, 34, 41, 48, 56, 49, 42, 35, 28, 21, 14, 7,  15, 22, 29, 36, 43, 50, 57, 58,
    51, 44, 37, 30, 23, 31, 38, 45, 52, 59, 60, 53, 46, 39, 47, 54, 61, 62, 55, 63,
};

// `value` times a 16.16 fixed-point factor, rounded towards zero.
int32_t FixedMultiply(int32_t value, int32_t factor) { return static_cast<int32_t>(int64_t{value} * factor / 0x10000); }

// The low byte of a 16.16 sample's whole part, all that is used of it.
uint8_t &SampleByte(int32_t &sample) { return reinterpret_cast<uint8_t *>(&sample)[2]; }
uint8_t SampleByte(const int32_t &sample) { return static_cast<uint8_t>(sample >> 16); }

// Where pixel `x` of a row has its luma: the left pixel of a pair in the pair's last byte, the right one before it.
constexpr int32_t LumaOffset(int32_t x) { return x / 2 * 4 + 3 - x % 2; }

} // namespace

void PictureDecoder::StartPicture(const uint16_t *data, bool inter, int32_t quantiser)
{
    constexpr double kScaleOne = 8192.0; // 1 in the scale's fixed point

    mBits.Start(data);
    mInter = inter;
    for (int32_t i = 0; i < 64; ++i) {
        const int32_t scale = static_cast<int32_t>(kScaleOne * kTransformScale[i / 8] * kTransformScale[i % 8] + 0.5);
        // The first coefficient is coded in halves, whatever the quantiser.
        const int32_t step = i == 0 ? kQuantiserMatrix[0] << 15 : kQuantiserMatrix[i] * quantiser << 12;
        mQuantiser[i] = FixedMultiply(step, scale);
    }
}

int32_t PictureDecoder::ReadVector()
{
    const uint32_t entry = Codes().mVector[mBits.Peek(6)];
    mBits.Skip(CodeTables::Length(entry));
    return CodeTables::Level(entry);
}

int32_t PictureDecoder::ReadCoefficients()
{
    const CodeTables &codes = Codes();
    std::fill_n(mCoefficients, 64, 0);
    mCoefficients[0] = static_cast<int8_t>(mBits.Peek(8)) * mQuantiser[0];
    mBits.Skip(8);

    for (int32_t n = 1;; ++n) {
        uint32_t entry = codes.mFirst[mBits.Peek(9)];
        int32_t length = CodeTables::Length(entry);
        switch (length) {
        case CodeTables::kEndOfBlock: mBits.Skip(2); return n;
        case CodeTables::kEscape: // a level in 10 bits, then a run in 6: laid out as an entry is
            mBits.Skip(6);
            entry = mBits.mWindow;
            length = 16;
            break;
        case CodeTables::kMiddleCode:
            mBits.Skip(6);
            entry = codes.mMiddle[mBits.Peek(8)];
            length = CodeTables::Length(entry);
            break;
        case CodeTables::kLongCode:
            mBits.Skip(9);
            entry = codes.mLong[mBits.Peek(8)];
            length = CodeTables::Length(entry);
            break;
        default: break;
        }
        mBits.Skip(length);
        n += CodeTables::Run(entry);
        const uint8_t place = kZigzag[n];
        mCoefficients[place] = CodeTables::Level(entry) * mQuantiser[place];
    }
}

// 0xc60a70, both arguments in registers there.
void PictureDecoder::FillBlock(int32_t *block, int32_t stride) const
{
    for (int32_t y = 0; y < kBlock; ++y) std::fill_n(block + y * stride, kBlock, mCoefficients[0]);
}

// A fast one-dimensional inverse cosine transform: five multiplications, by 16.16 factors, once the input is scaled.
void PictureDecoder::Transform(const int32_t *in, int32_t *out, int32_t outStep)
{
    constexpr int32_t kCos4 = 46341;          // cos(4 pi / 16)
    constexpr int32_t kCos6 = 25080;          // cos(6 pi / 16)
    constexpr int32_t kCos2MinusCos6 = 35468; // cos(2 pi / 16) - cos(6 pi / 16)
    constexpr int32_t kCos2PlusCos6 = 85627;  // cos(2 pi / 16) + cos(6 pi / 16)

    const int32_t sum17 = in[1] + in[7];
    const int32_t sum35 = in[3] + in[5];
    const int32_t difference17 = in[1] - in[7];
    const int32_t difference53 = in[5] - in[3];
    const int32_t rotation = FixedMultiply(difference17 + difference53, kCos6);
    const int32_t outer = FixedMultiply(difference17, kCos2PlusCos6) - rotation;
    const int32_t inner = FixedMultiply(difference53, kCos2MinusCos6) + rotation;
    const int32_t middle = FixedMultiply(sum17 - sum35, kCos4);
    const int32_t odd0 = sum17 + sum35 + outer;
    const int32_t odd1 = outer + middle;
    const int32_t odd2 = middle + inner;
    const int32_t odd3 = inner;

    const int32_t sum04 = in[0] + in[4];
    const int32_t difference04 = in[0] - in[4];
    const int32_t difference26 = FixedMultiply(in[2] - in[6], kCos4);
    const int32_t sum26 = in[2] + in[6] + difference26;
    const int32_t even0 = sum04 + sum26;
    const int32_t even1 = difference04 + difference26;
    const int32_t even2 = difference04 - difference26;
    const int32_t even3 = sum04 - sum26;

    out[0 * outStep] = even0 + odd0;
    out[1 * outStep] = even1 + odd1;
    out[2 * outStep] = even2 + odd2;
    out[3 * outStep] = even3 + odd3;
    out[4 * outStep] = even3 - odd3;
    out[5 * outStep] = even2 - odd2;
    out[6 * outStep] = even1 - odd1;
    out[7 * outStep] = even0 - odd0;
}

// 0xc626c0, both arguments in registers there.
void PictureDecoder::InverseTransform(int32_t *block, int32_t stride) const
{
    int32_t columns[kBlock * kBlock]; // the first pass turns the block over its diagonal
    for (int32_t i = 0; i < kBlock; ++i) Transform(mCoefficients + i * kBlock, columns + i, kBlock);
    for (int32_t i = 0; i < kBlock; ++i) Transform(columns + i * kBlock, block + i * stride, 1);
}

void PictureDecoder::CopyPredictedLuma(const uint8_t *previous, uint32_t previousStride, bool odd, int32_t change,
                                       int32_t *block)
{
    for (int32_t y = 0; y < kBlock; ++y, previous += previousStride, block += kMacroblock)
        for (int32_t x = 0; x < kBlock; ++x)
            SampleByte(block[x]) = static_cast<uint8_t>(previous[LumaOffset(x + odd)] + change);
}

void PictureDecoder::CopyPredictedChroma(const uint8_t *previous, uint32_t previousStride, int32_t change, int32_t *block)
{
    for (int32_t y = 0; y < kBlock; ++y, previous += previousStride, block += kBlock)
        for (int32_t x = 0; x < kBlock; ++x) SampleByte(block[x]) = static_cast<uint8_t>(previous[x * 4] + change);
}

void PictureDecoder::PackRow(const int32_t *luma, const int32_t *blue, const int32_t *red, uint8_t *out)
{
    const uint8_t *const clamp = Codes().mClamp;
    for (int32_t pair = 0; pair < kBlock; ++pair, out += 4) {
        out[0] = clamp[SampleByte(red[pair])];
        out[1] = clamp[SampleByte(blue[pair])];
        out[2] = clamp[SampleByte(luma[pair * 2 + 1])];
        out[3] = clamp[SampleByte(luma[pair * 2])];
    }
}

void PictureDecoder::DecodeMacroblock(const uint8_t *previous, uint8_t *current, uint32_t width)
{
    // Which blocks come from the previous picture: the four of luma in the low bits, then the two of chroma.
    enum : uint32_t { kPredictBlue = 0x10, kPredictRed = 0x20, kPredictAll = 0x3f };

    const uint32_t stride = width / 2 * 4; // a line of the picture in bytes
    uint32_t predicted = 0;
    bool odd = false;
    if (mInter) {
        if (mBits.Peek(2) == 0) {
            mBits.Skip(2);
        } else {
            if (mBits.Peek(1) != 0) {
                predicted = kPredictAll;
                mBits.Skip(1);
            } else {
                predicted = mBits.Peek(8);
                mBits.Skip(8);
            }
            const int32_t x = ReadVector();
            const int32_t y = ReadVector();
            odd = (x & 1) != 0;
            previous += y * static_cast<int32_t>(stride) + (x >> 1) * 4;
        }
    }
    // The previous picture's samples are up by the zero level.
    const auto readChange = [this] { return ReadVector() - kZeroLevel; };
    const auto readBlock = [this](int32_t *block, int32_t blockStride) {
        if (ReadCoefficients() == 1)
            FillBlock(block, blockStride);
        else
            InverseTransform(block, blockStride);
    };

    for (uint32_t i = 0; i < 4; ++i) {
        const uint32_t right = i % 2, lower = i / 2;
        int32_t *const block = mLuma + lower * kBlock * kMacroblock + right * kBlock;
        if (predicted & 1u << i)
            CopyPredictedLuma(previous + lower * kBlock * stride + right * kBlock * 2, stride, odd, readChange(), block);
        else
            readBlock(block, kMacroblock);
    }
    if (predicted & kPredictBlue)
        CopyPredictedChroma(previous + 1, stride * 2, readChange(), mBlueDifference);
    else
        readBlock(mBlueDifference, kBlock);
    if (predicted & kPredictRed)
        CopyPredictedChroma(previous, stride * 2, readChange(), mRedDifference);
    else
        readBlock(mRedDifference, kBlock);

    for (int32_t y = 0; y < kMacroblock; ++y, current += stride)
        PackRow(mLuma + y * kMacroblock, mBlueDifference + y / 2 * kBlock, mRedDifference + y / 2 * kBlock, current);
}

// ---- ColourTables ----

namespace {

// Three indexes in one word: red from bit 23, green from bit 11, blue from bit 0.
constexpr uint32_t kRedShift = 23, kGreenShift = 11, kIndexMask = 0x1ff;
constexpr uint32_t PackIndexes(uint32_t red, uint32_t green, uint32_t blue)
{
    return red << kRedShift | green << kGreenShift | blue;
}

// Fills a component's table: every second value from `first` up, held to 0 .. 255, as `place` puts it in the pixel.
template <size_t N, class Place> void FillComponent(uint32_t (&table)[N], int32_t first, Place place)
{
    for (size_t i = 0; i < N; ++i)
        table[i] = place(static_cast<uint32_t>(std::clamp(first + 2 * static_cast<int32_t>(i), 0, 255)));
}

} // namespace

void ColourTables::Fill(uint32_t bitsPerPixel)
{
    for (int32_t i = 0; i < 128; ++i) {
        const int32_t level = i - PictureDecoder::kZeroLevel;
        // Mid grey's place in each component's table, and one on for each step of luma.
        mLuma[i] = PackIndexes(153, 131, 177) + static_cast<uint32_t>(level) * PackIndexes(1, 1, 1);
        // The usual weights of the two chroma values. Added to the luma's word, a negative blue or green carries into the
        // unused bits above it; a negative red wraps.
        const auto index = [level](float weight) {
            return static_cast<uint32_t>(static_cast<int32_t>((static_cast<float>(level) + 0.5f) * weight));
        };
        mBlueDifference[i] = PackIndexes(0, index(-0.3441f) & kIndexMask, index(1.772f) & kIndexMask);
        mRedDifference[i] = PackIndexes(0, index(-0.7141f) & kIndexMask, 0) - (index(-1.402f) << kRedShift);
    }
    constexpr int32_t kFirstRed = -185, kFirstGreen = -141, kFirstBlue = -233;
    if (bitsPerPixel == 16) { // the pixel is in both halves of the word
        FillComponent(mRed, kFirstRed, [](uint32_t c) { return ((c >> 3) + 0x20) * 0x04000400; }); // with the top bit set
        FillComponent(mGreen, kFirstGreen, [](uint32_t c) { return (c >> 3) * 0x00200020; });
        FillComponent(mBlue, kFirstBlue, [](uint32_t c) { return (c >> 3) * 0x00010001; });
    } else {
        FillComponent(mRed, kFirstRed, [](uint32_t c) { return (c + 0xff00) << 16; }); // opaque
        FillComponent(mGreen, kFirstGreen, [](uint32_t c) { return c << 8; });
        FillComponent(mBlue, kFirstBlue, [](uint32_t c) { return c; });
    }
}

inline uint32_t ColourTables::Pixel(uint8_t luma, uint32_t chroma, uint32_t dither) const
{
    const uint32_t indexes = mLuma[luma] + chroma;
    return mRed[(indexes >> kRedShift) + dither] + mGreen[(indexes >> kGreenShift & kIndexMask) + dither] +
           mBlue[(indexes & kIndexMask) + dither];
}

void ColourTables::ConvertRow32(const uint8_t *source, uint32_t *out, int32_t pairs) const
{
    constexpr uint32_t kRounding = 4; // the middle of the dither pattern
    for (; pairs > 0; --pairs, source += 4, out += 2) {
        const uint32_t chroma = mBlueDifference[source[1]] + mRedDifference[source[0]];
        out[0] = Pixel(source[3], chroma, kRounding);
        out[1] = Pixel(source[2], chroma, kRounding);
    }
}

void ColourTables::ConvertRow16(const uint8_t *source, uint16_t *out, int32_t pairs, uint32_t row) const
{
    static constexpr uint8_t kDither[4][4] = {{0, 4, 1, 5}, {6, 2, 7, 3}, {1, 5, 0, 4}, {7, 3, 6, 2}};
    const uint8_t *const dither = kDither[row % 4];
    for (int32_t pair = 0; pair + 1 < pairs; pair += 2, source += 8, out += 4) {
        const uint32_t left = mBlueDifference[source[1]] + mRedDifference[source[0]];
        out[0] = static_cast<uint16_t>(Pixel(source[3], left, dither[0]));
        out[1] = static_cast<uint16_t>(Pixel(source[2], left, dither[1]));
        const uint32_t right = mBlueDifference[source[5]] + mRedDifference[source[4]];
        out[2] = static_cast<uint16_t>(Pixel(source[7], right, dither[2]));
        out[3] = static_cast<uint16_t>(Pixel(source[6], right, dither[3]));
    }
}

} // namespace madcow
