#pragma once
// Electronic Arts' MicroTalk speech codec (lane 261225zr), as cGZSndSegmentDataSourceUTalk uses it. RVAs 1.18.0.187.
//
// A stream begins with 15 bits of settings; then come frames of 432 samples. A frame has 12 reflection coefficients and four
// subframes. A subframe is an excitation (108 pulses, coded by how likely they are) plus a stretch of the samples before it,
// repeated at a pitch; the coefficients' filter turns the four into speech. Bits are read from the lowest one of a byte up.
#include <cstddef>
#include <cstdint>

class MicroTalkDecoder {
public:
    static constexpr uint32_t kFrameSamples = 432;

    // `end` is the end of the data: what is read beyond it is zeroes. The original's functions are C ones: they take the
    // decoder as their first argument, and no end.
    void Start(const uint8_t *data, const uint8_t *end); // the C function 0xb29c79
    void DecodeFrame(const uint8_t *end);                // the C function 0xb299c4

    // A sample of the frame as a 17-bit number: its low 16 bits are the sample if the high two are alike, otherwise it is
    // out of range.
    uint32_t GetSample(uint32_t index) const;

private:
    static constexpr uint32_t kSubframes = 4, kSubframeSamples = kFrameSamples / kSubframes;
    static constexpr uint32_t kOrder = 12;           // of the filter
    static constexpr uint32_t kHistorySamples = 324; // of the frames before, for the pitch

    uint32_t ReadBits(uint32_t count, const uint8_t *end); // the C function 0xb2972a
    void SkipBits(uint32_t count, const uint8_t *end);     // the C function 0xb28c88
    void ReadExcitation(bool multipulse, float *out, uint32_t stride, const uint8_t *end); // the C function 0xb297ce
    void ReadSubframe(uint32_t index, bool multipulse, const uint8_t *end);
    void Synthesize(uint32_t offset, uint32_t blocks);     // the C function 0xb28cc5

    const uint8_t *mInput = nullptr;               // +0x000: the byte after those in mBits
    uint32_t mBits = 0;                            // +0x004
    int32_t mBitCount = 0;                         // +0x008: 8 or more between two reads
    uint32_t mReducedBandwidth = 0;                // +0x00c: only every second pulse is in the stream
    uint32_t mMultipulseThreshold = 0;             // +0x010
    float mGains[64] = {};                         // +0x014
    float mReflection[kOrder] = {};                // +0x114
    float mFilterHistory[kOrder] = {};             // +0x144
    // The samples before the frame, then the frame: the filter's input until it has run.
    float mSamples[kHistorySamples + kFrameSamples] = {}; // +0x174

    static void CheckLayout();
};
static_assert(sizeof(MicroTalkDecoder) == 0xd44);
