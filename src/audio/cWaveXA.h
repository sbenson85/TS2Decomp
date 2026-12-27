#pragma once
// cWaveXA (lane 261225zr): the data source for an .xa file on disk (class 0x1d07eb4b, iid 0x3afd825f). It reads what
// cGZSndSegmentDataSourceXA (gz/cGZSndSegmentDataSources.h, where the format is described) reads from a stream, with a
// decoder of its own that gives the same samples but for their rounding. 0xf90 bytes, /O1, vtable 0xe81360. RVAs 1.18.0.187.
//
// Only the constructor and the destructor name the vtable, and only the factory calls the constructor. Like cGZWave it goes
// for good when a count of 0 is released, too.
#include "gz/cIGZSndFaces.h"
#include "rz/cRZString.h"

#include <cstdint>
#include <memory>

class cWaveXA : public gzsnd::cIGZSndDataSource {
public:
    static constexpr uint32_t kVTable = 0xe81360; // the game's
    enum Error : uint32_t {
        kNoError = 0,
        kOpenFailed = 1,
        kNotXa = 3,
        kReadFailed = 4,
        kSeekFailed = 5,
    };

    cWaveXA(); // 0xb2798d
    cWaveXA(const cWaveXA &) = delete;
    cWaveXA &operator=(const cWaveXA &) = delete;

    static cWaveXA *__cdecl Create(); // 0xb223a7: the class's COM factory

    bool QueryInterface(uint32_t riid, void **out) override;       // slot 0, 0xb283b5
    uint32_t AddRef() override { return ++mRefCount; }             // slot 1, folded 0x148fb0
    uint32_t Release() override;                                   // slot 2, 0xb28609
    void SetStream(cIGZPersistDBSerialRecord *) override {}        // slot 3, folded 0x300a0
    bool SetFileName(const char *name) override;                   // slot 4, 0xb28631
    bool GetFileName(cIGZString *out) override;                    // slot 5, 0xb27d35
    bool Open() override;                                          // slot 6, 0xb2826b
    bool Close() override;                                         // slot 7, 0xb27aae
    bool IsOpen() override { return mFile != nullptr; }            // slot 8, 0xb2807d
    uint32_t GetDataSize() override { return mHeader.mDataSize; }  // slot 9, 0xb27b56
    uint32_t Read(void *out, uint32_t size) override;              // slot 10, 0xb284b1
    bool Rewind() override;                                        // slot 11, 0xb285b0
    const gzsnd::SndDataFormat *GetFormat() override { return &mFormat; } // slot 12, 0xb2806e
    bool IsSupported() override { return true; }                   // slot 13, folded 0x144910
    bool SetSupported(bool) override { return true; }              // slot 14, folded 0x148260
    uint32_t GetPosition() override { return 0; }                  // slot 15, folded 0x6c6b0
    bool SetPosition(uint32_t) override { return false; }          // slot 16, folded 0x18a7a0

    virtual ~cWaveXA() { Close(); }                                // slot 17, 0xb27a50 (0xb27a13)
    virtual void Destroy() { delete this; }                        // slot 18, folded 0xb27ad8
    virtual Error GetError() { return mError; }                    // slot 19, 0xb27b5d
    virtual bool Lock(void **data, uint32_t *size);                // slot 20, 0xb280d7: `size` may be null
    virtual bool Unlock();                                         // slot 21, 0xb28664
    virtual bool IsLocked() { return mLockedData != nullptr; }     // slot 22, folded 0x54fe30

private:
    static constexpr int32_t kBlocksSize = 0xf00;   // what is read from the file at once
    static constexpr int32_t kChannelBlockSize = 15;

    struct FileHeader {
        uint8_t mMagic[4];  // 'X', 'A'; the other two aren't looked at
        uint32_t mDataSize; // of the samples, in bytes
    };
    struct Weights {
        float mLast = 0.0f;
        float mBeforeLast = 0.0f;
    };
    struct Samples {
        int32_t mLast = 0;
        int32_t mBeforeLast = 0;
    };
    struct Bits { // a byte of a channel's: two samples
        uint32_t mFirst = 0;
        uint32_t mSecond = 0;
    };

    bool ReadFileInto(void *out, uint32_t size);
    Error ReadHeaders();
    bool ReadBlocks();                                                                   // 0xb27ae4
    bool DecodeMono(int16_t *first, int16_t *second);                                    // 0xb27b64
    bool DecodeStereo(int16_t *left, int16_t *right, int16_t *nextLeft, int16_t *nextRight); // 0xb27d6c
    void StartBlock(uint32_t channel, uint8_t header);
    void DecodeByte(uint32_t channel, uint8_t bits, int16_t *first, int16_t *second);
    int32_t DecodeSample(uint32_t channel, uint32_t bits);

    uint32_t mRefCount = 0;                 // +0x004
    cRZString mFileName;                    // +0x008
    std::unique_ptr<uint8_t[]> mLockedData; // +0x028: never any
    // DEVIATION(init): the constructor (0xb2798d) leaves the blocks, their offset, the weights, the scales, the header and
    // the bytes left as they were in memory.
    uint8_t mBlocks[kBlocksSize] = {};      // +0x02c
    int32_t mBlockOffset = 0;               // +0xf2c: of the next byte in mBlocks
    void *mFile = nullptr;                  // +0xf30
    Weights mWeights[2];                    // +0xf34: by channel, of the current block
    Samples mSamples[2];                    // +0xf44
    Bits mBits[2];                          // +0xf54
    uint32_t mScales[2] = {};               // +0xf64
    FileHeader mHeader{};                   // +0xf6c
    gzsnd::SndDataFormat mFormat{};         // +0xf74
    Error mError = kNoError;                // +0xf88
    int32_t mBytesLeft = 0;                 // +0xf8c: of the samples, still to be decoded

    static void CheckLayout();
};
static_assert(sizeof(cWaveXA) == 0xf90);
