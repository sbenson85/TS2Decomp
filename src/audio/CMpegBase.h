#pragma once
// CMpegBase: the MPEG audio decoder. The game linked a third-party library of unknown make for it (vtable 0xea70a8); ours has
// the same members and results, and minimp3 decodes the frames (docs/contracts/mpeg-decoder.md, which has what differs). Its one
// user is cHitMp3Decoder (cHitMp3DecoderDataSource.h). Names are tentative. RVAs 1.18.0.187.
//
// minimp3 (https://github.com/lieff/minimp3) is dedicated to the public domain by its authors (CC0 1.0 Universal,
// http://creativecommons.org/publicdomain/zero/1.0/); CMakeLists.txt has the version.
#include <cstddef>
#include <cstdint>

class CMpegBase {
public:
    CMpegBase() = default;  // 0xc94c52
    ~CMpegBase() = default; // 0xc94c95
    CMpegBase(const CMpegBase &) = delete;
    CMpegBase &operator=(const CMpegBase &) = delete;

    // Takes the stream whose first frame is at `data`, and forgets the one before. The flags, 0 from its only caller (0xb3830e),
    // go into a position that nothing reads.
    void Start(const uint8_t *data, uint32_t flags); // 0xc94e29
    // Whether `header` (big-endian in the stream) is of a frame that plays; the frame's layer, size and channels come from it.
    bool ReadHeader(uint32_t header);                // 0xc94fc4; eax-width: 0 and -1 originally; every caller is ours.
    // Decodes the frame at mInput, all of which has to be there, into room for 1152 samples of two channels. False when it is
    // damaged, or begins in frames that were never given. A frame of layer II is silence.
    bool DecodeFrame(int16_t *samples);              // 0xc94ce8; eax-width: 0 and -1 originally; its one caller (0xb3830e) is ours.

    // The library's object, whose members outside of these nothing reads.
private:
    uint8_t mUnidentified0[0x1244] = {}; // the original's vtable and synthesis window
public:
    int16_t mSamples[0x924] = {};        // +0x1244: a frame's, the channels' taking turns
    int32_t mSamplesSize = 0;           // +0x248c: in bytes; the first frame's, which goes for all of them
    uint8_t mLayer = 0;                 // +0x2490: 1 to 3
private:
    uint8_t mUnidentified2491[7] = {};
public:
    int32_t mFrameSize = 0;             // +0x2498: in bytes, without the header's four
private:
    uint8_t mUnidentified249c[8] = {};
public:
    const uint8_t *mInput = nullptr;          // +0x24a4
private:
    uint8_t mUnidentified24a8[4] = {};
public:
    uint32_t mInputBit = 0;             // +0x24ac: how far mInput has been read
private:
    // minimp3's state (mp3dec_t; only CMpegBase.cpp sees its header), where the original has its bit reservoir and overlap. All
    // zeroes is a decoder without a past.
    alignas(4) uint8_t mDecoder[0x2590] = {}; // +0x24b0
public:
    int32_t mChannels = 0;              // +0x4a40
};
static_assert(offsetof(CMpegBase, mSamples) == 0x1244);
static_assert(offsetof(CMpegBase, mSamplesSize) == 0x248c);
static_assert(offsetof(CMpegBase, mLayer) == 0x2490);
static_assert(offsetof(CMpegBase, mFrameSize) == 0x2498);
static_assert(offsetof(CMpegBase, mInput) == 0x24a4);
static_assert(offsetof(CMpegBase, mInputBit) == 0x24ac);
static_assert(offsetof(CMpegBase, mChannels) == 0x4a40);
static_assert(sizeof(CMpegBase) == 0x4a44);
