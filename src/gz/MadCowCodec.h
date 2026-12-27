#pragma once
// The MadCow movie format's codecs (Electronic Arts' MAD video and its ADPCM sound), as cGZMadCowPlayer uses them
// (gz/cGZMadCowPlayer.h). RVAs 1.18.0.187.
//
// A picture is coded as MPEG-1 codes one: macroblocks of 16 x 16 pixels, each four 8 x 8 blocks of luma and one of either
// chroma. A block is a DC value and run/level pairs (MPEG-1's own variable-length codes), dequantised and put through an
// inverse cosine transform, or it is copied from the previous picture at a motion vector, with a change of brightness. The
// original keeps the state of the picture being decoded in statics; here it is a PictureDecoder.
#include "rz/cRZCriticalSection.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace madcow {

// ---- Sound ----

// The decoded sound waiting to be played (0x30 bytes): 16-bit samples in a ring, written by the decoder and taken by the
// sound system's thread. Equal read and write positions mean empty.
// ORIGINAL-BUG: a ring written full therefore reads as empty, and the four seconds in it are lost (0xc60490, 0xc60610).
class SampleRing {
public:
    static constexpr uint32_t kSamples = 176400;   // four seconds of 22,050 Hz stereo
    static constexpr uint32_t kBytesPerBlock = 15; // one channel's block: a header byte and 14 bytes of two samples
    static constexpr uint32_t kSamplesPerBlock = 28;

    SampleRing();  // 0xc603c0
    ~SampleRing(); // 0xc60400

    bool Reset();                             // 0xc609f0: empty, with room for kSamples; always true
    uint32_t Held() const;                    // 0xc60460: the samples waiting
    uint32_t Take(void *out, uint32_t bytes); // 0xc60920: up to `bytes` bytes of samples; the bytes copied
    // 0xc60490, 0xc60610: `blocks` ADPCM blocks of one or two channels into the ring; false once it is full.
    bool DecodeMono(const uint8_t *data, uint32_t blocks);
    bool DecodeStereo(const uint8_t *left, const uint8_t *right, uint32_t blocks);

    // A channel's last two samples: a block's samples go into them in turn, the first one into `even`.
    struct History {
        int32_t odd;
        int32_t even;
    };

    std::vector<int16_t> mSamples;
    int16_t *mRead = nullptr;
    int16_t *mWrite = nullptr;
    cRZCriticalSection mLock;
    uint32_t mUnidentified1c = 0; // UNKNOWN: 0xc603c0 clears it, nothing reads it
    History mHistory[2] = {};

private:
    bool Append(int16_t sample); // false: the ring is full
};
static_assert(sizeof(SampleRing) == 0x30);
static_assert(offsetof(SampleRing, mRead) == 0x0c && offsetof(SampleRing, mWrite) == 0x10);
static_assert(offsetof(SampleRing, mLock) == 0x14 && offsetof(SampleRing, mHistory) == 0x20);

// ---- Pictures ----

// Reads the picture's bits: little-endian 16-bit words, each from its top bit. At least the top 16 bits of the window are
// the stream's.
struct BitReader {
    void Start(const uint16_t *data);
    void Skip(int32_t bits); // up to 16
    uint32_t Peek(int32_t bits) const { return mWindow >> (32 - bits); }

    const uint16_t *mNext = nullptr;
    uint32_t mWindow = 0;
    int32_t mCount = 0; // valid bits in the window
};

// The look-up tables the codes are read with. An entry holds a signed level (bits 22 up), a run (bits 16 to 21) and the
// code's length with its sign bit (the low byte). Four lengths no code has say what the bits begin instead.
struct CodeTables {
    static constexpr uint8_t kLongCode = 0x0f;   // nine zeros: look the bits after them up in mLong
    static constexpr uint8_t kMiddleCode = 0x1f; // six zeros: look the bits after them up in mMiddle
    static constexpr uint8_t kEscape = 0x2f;     // a level and a run follow as they are
    static constexpr uint8_t kEndOfBlock = 0x3f;

    static constexpr int32_t Level(uint32_t entry) { return static_cast<int32_t>(entry) >> 22; }
    static constexpr uint32_t Run(uint32_t entry) { return entry >> 16 & 0x3f; }
    static constexpr uint8_t Length(uint32_t entry) { return static_cast<uint8_t>(entry); }
    static CodeTables Build(); // 0xc60bb0

    uint8_t mClamp[256];   // by the byte of a signed sample: -64 .. 63 as 0 .. 127, anything past them the nearest
    uint32_t mFirst[512];  // by the next 9 bits
    uint32_t mLong[256];   // by the 8 bits after nine zeros
    uint32_t mMiddle[256]; // by the 8 bits after six zeros
    uint32_t mVector[64];  // by the next 6 bits: motion vectors and brightness changes, -16 .. 16 as levels
};

// Decodes one picture at a time into a plane of 4:2:2 pixels: four bytes for two pixels, red difference, blue difference,
// the right pixel's luma and the left's, each 0 .. 127 with the zero level at 64.
class PictureDecoder {
public:
    static constexpr int32_t kBlock = 8;
    static constexpr int32_t kMacroblock = 16;
    static constexpr int32_t kZeroLevel = 64;

    // 0xc61a70: starts on a picture's bits. Only an `inter` picture refers to the one before; `quantiser` scales every
    // coefficient but a block's first.
    void StartPicture(const uint16_t *data, bool inter, int32_t quantiser);
    // 0xc616e0: the next macroblock, into `current`. `previous` is the same place in the picture before, `width` the
    // picture's width in pixels.
    void DecodeMacroblock(const uint8_t *previous, uint8_t *current, uint32_t width);

    // The steps of the two above. Samples are 16.16 fixed point; `stride` is the samples from a block's row to the next.
    int32_t ReadVector();                                                    // 0xc60b40
    int32_t ReadCoefficients();                                              // 0xc620e0: how many, the zeros between included
    void FillBlock(int32_t *block, int32_t stride) const;                    // a block with only its first coefficient
    void InverseTransform(int32_t *block, int32_t stride) const;
    static void Transform(const int32_t *in, int32_t *out, int32_t outStep); // 0xc623c0, 0xc62580: eight samples
    // 0xc610f0, 0xc60e20: a block from the previous picture, `change` added. `previousStride` is in bytes. An `odd` block
    // of luma starts at the right pixel of a pair.
    static void CopyPredictedLuma(const uint8_t *previous, uint32_t previousStride, bool odd, int32_t change, int32_t *block);
    static void CopyPredictedChroma(const uint8_t *previous, uint32_t previousStride, int32_t change, int32_t *block);
    // 0xc61e40: a row of the macroblock, 16 pixels.
    static void PackRow(const int32_t *luma, const int32_t *blue, const int32_t *red, uint8_t *out);

    BitReader mBits;
    bool mInter = false;
    int32_t mQuantiser[64] = {};    // by the coefficient's place in the block, the transform's scale included
    int32_t mCoefficients[64] = {}; // the block being read
    int32_t mLuma[kMacroblock * kMacroblock] = {};
    int32_t mBlueDifference[kBlock * kBlock] = {};
    int32_t mRedDifference[kBlock * kBlock] = {};
};

// ---- Colours ----

// Turns the decoder's pixels into the screen's (the original's statics from 0x10ffff8). A luma and the two chroma values add
// up to one word with an index into each of the last three tables, which hold a component to its range and put it in its
// place in the pixel.
struct ColourTables {
    void Fill(uint32_t bitsPerPixel); // 0xc5c360: 16 for 1555 pixels, anything else for 8888

    // `pairs` pairs of pixels. The 16-bit row is dithered (`row` picks the pattern's line) and goes by two pairs at a time.
    void ConvertRow32(const uint8_t *source, uint32_t *out, int32_t pairs) const;
    void ConvertRow16(const uint8_t *source, uint16_t *out, int32_t pairs, uint32_t row) const; // 0xc5d3c0

    uint32_t mLuma[128];
    uint32_t mBlueDifference[128];
    uint32_t mRedDifference[128];
    uint32_t mRed[314];
    uint32_t mGreen[270];
    uint32_t mBlue[362];

private:
    uint32_t Pixel(uint8_t luma, uint32_t chroma, uint32_t dither) const;
};

} // namespace madcow
