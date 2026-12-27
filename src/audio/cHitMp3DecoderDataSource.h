#pragma once
// cHitMp3DecoderDataSource (lane 261225zr): the data source for MPEG audio (class 0x3cec2b47, iid 0x3afd825f), from a stream
// or a file. It finds the frames itself (0xb388ad) and leaves their decoding to CMpegBase, through cHitMp3Decoder.
// 0x1150 bytes, /O1, vtable 0xe83880. RVAs 1.18.0.187.
//
// Only the constructor and the destructor name the vtable, and only the factory calls the constructor.
#include "audio/CMpegBase.h"
#include "gz/cIGZPersistDBSerialRecord.h"
#include "gz/cIGZSndFaces.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZFile.h"
#include "rz/cRZString.h"

#include <cstdint>
#include <memory>

// Hands out a stream's samples in the amounts asked for. The original has no name for it.
class cHitMp3Decoder {
public:
    cHitMp3Decoder(); // 0xb38dcc, after CMpegBase's own

    // The next input: whole frames. False while the last input isn't used up, or when it isn't MPEG audio.
    // `maxSamples` is how many samples to give at most, -1 for all of them.
    bool SetInput(const uint8_t *data, int32_t size, int32_t maxSamples); // 0xb38509
    // Writes up to `samples` samples of each channel, unless its buffer is null, and answers how many.
    int32_t Decode(int16_t *const *channels, int32_t samples);            // 0xb3830e

private:
    void DecodeNextFrame();

    CMpegBase mMpeg;                 // +0x0000
    const uint8_t *mInput = nullptr; // +0x4a44
    int32_t mInputSize = 0;          // +0x4a48
    int32_t mMaxSamples = 0;         // +0x4a4c
    int32_t mSamplesLeft = 0;        // +0x4a50: of the decoded frame
    int32_t mNextSample = 0;         // +0x4a54
    int32_t mDelay = 0;              // +0x4a58: how many samples at the start of the stream to drop
    bool mIsFirstFrame = true;       // +0x4a5c
};
static_assert(sizeof(cHitMp3Decoder) == 0x4a60);

class cHitMp3DecoderDataSource : public gzsnd::cIGZSndDataSource {
public:
    static constexpr uint32_t kVTable = 0xe83880; // the game's

    // What a frame's header tells; all zeroes when there is no frame.
    struct FrameInfo {
        uint32_t mLayer;           // 1 to 3
        int32_t mSize;             // in bytes, with the header
        int32_t mSamples;          // per channel
        uint32_t mChannels;
        int32_t mSamplesPerSecond;
        int32_t mBitRate;          // in thousands of bits per second
    };

    cHitMp3DecoderDataSource(); // 0xb3800d
    cHitMp3DecoderDataSource(const cHitMp3DecoderDataSource &) = delete;
    cHitMp3DecoderDataSource &operator=(const cHitMp3DecoderDataSource &) = delete;

    static cHitMp3DecoderDataSource *__cdecl Create(); // 0xb382bc: the class's COM factory

    bool QueryInterface(uint32_t riid, void **out) override;      // slot 0, 0xb389f4
    uint32_t AddRef() override { return ++mRefCount; }            // slot 1, folded 0x148fb0
    uint32_t Release() override;                                  // slot 2, 0xb38db1
    void SetStream(cIGZPersistDBSerialRecord *stream) override;   // slot 3, 0xb38e33
    bool SetFileName(const char *name) override;                  // slot 4, 0xb38e03
    bool GetFileName(cIGZString *out) override;                   // slot 5, 0xb386e2
    bool Open() override;                                         // slot 6, 0xb3871a: answers whether it is supported
    bool Close() override;                                        // slot 7, 0xb38225: the stream too
    bool IsOpen() override { return mIsOpen; }                    // slot 8, 0xb38713
    uint32_t GetDataSize() override { return mDataSize; }         // slot 9, 0xb38623: an estimate from the bit rate
    uint32_t Read(void *out, uint32_t size) override;             // slot 10, 0xb38a56
    bool Rewind() override;                                       // slot 11, 0xb38ca3
    const gzsnd::SndDataFormat *GetFormat() override { return &mFormat; } // slot 12, 0xb3870c
    bool IsSupported() override;                                  // slot 13, 0xb382f1: opens it to see
    bool SetSupported(bool supported) override;                   // slot 14, 0xb38dea
    uint32_t GetPosition() override;                              // slot 15, 0xb386fe
    bool SetPosition(uint32_t position) override;                 // slot 16, 0xb38e1a

    virtual ~cHitMp3DecoderDataSource() { Close(); }              // slot 17, 0xb38200 (0xb38151)
    // 18 to 20 answer false. They come after the interface's own slots, and nothing in the game calls them (src/, tests/
    // and standalone/ searched by slot name).
    virtual bool UnidentifiedSlot18(uint32_t, uint32_t) { return false; } // slot 18, folded
    virtual bool UnidentifiedSlot19() { return false; }           // slot 19, folded 0x147480
    virtual bool UnidentifiedSlot20() { return false; }           // slot 20, folded 0x147480
    virtual bool ReadBytes(void *out, uint32_t size);             // slot 21, 0xb38a1a: from the stream or the file
    virtual bool FindFrame(FrameInfo *frame);                     // slot 22, 0xb38575: goes to the next two frames in a row
    virtual void ForgetSupported() { mIsSupportedKnown = false; } // slot 23, 0xb38de2

    static bool ReadFrameHeader(const uint8_t *header, FrameInfo *frame); // 0xb388ad
    static int32_t GetTagSize(const uint8_t *header);                     // 0xb386a3: an ID3 tag's, 0 when it isn't one

private:
    static constexpr int32_t kHeaderSize = 4;     // a frame's
    static constexpr int32_t kTagHeaderSize = 10; // an ID3 tag's
    static constexpr int32_t kPcmSize = 0x1000;   // of a channel's buffer, in samples; a frame has 1152

    void SeekToStart();
    bool ReadFrame();
    void DecodeFrame();

    uint32_t mRefCount = 0;                   // +0x0004
    FrameInfo mFrame{};                       // +0x0008
    cRZFile mFile;                            // +0x0020
    std::unique_ptr<cHitMp3Decoder> mDecoder; // +0x00bc
    std::unique_ptr<int16_t[]> mPcm[2];       // +0x00c0: the last frame's samples, by channel
    int16_t *mPcmOut[2] = {};                 // +0x00c8: mPcm for the decoder
    uint8_t mInput[0x1000] = {};              // +0x00d0
    uint32_t mUnidentified10d0 = 0;           // +0x10d0: nothing uses it
    int32_t mTagSize = 0;                     // +0x10d4: of the ID3 tag before the frames
    uint32_t mSamplesAvailable = 0;           // +0x10d8: in mPcm, not read yet
    uint32_t mSamplesRead = 0;                // +0x10dc: by the last Read
    uint32_t mUnidentified10e0 = 0;           // +0x10e0: nothing uses it
    const int16_t *mNextPcm[2] = {};          // +0x10e4
    bool mIsOpen = false;                     // +0x10ec
    cRZString mUnidentified10f0;              // +0x10f0: nothing uses it
    bool mIsSupported = false;                // +0x1110
    bool mHasFoundFrame = false;              // +0x1111: the stream is at a frame
    bool mIsSupportedKnown = false;           // +0x1112
    // DEVIATION(init): 0xb380c0 takes the block size from the bits per sample before it sets them.
    gzsnd::SndDataFormat mFormat{1, 2, 44100, 44100 * 4, 4, 16, 0}; // +0x1114
    uint32_t mDataSize = 0;                   // +0x1128: of the samples, in bytes
    cRZAutoRefCount<cIGZPersistDBSerialRecord> mStream; // +0x112c
    cRZString mFileName;                      // +0x1130

    static void CheckLayout();
};
static_assert(sizeof(cHitMp3DecoderDataSource) == 0x1150);
