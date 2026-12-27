#pragma once
// The two data sources the game reads its sounds with (lane 261224a): cGZSndSegmentDataSourceXA (compressed .xa data,
// Maxis's ADPCM) and cGZSndSegmentWavDataSource (.wav files). cTSAudioResourceManager::CreateDecoder makes them and gives
// each the stream of a sound until one says that it supports it. Both /O1. RVAs 1.18.0.187.
//
// One face each, gzsnd::cIGZSndDataSource; the slots after the destructor are the classes' own. Nothing but the
// constructors names the vtables, and nothing but CreateDecoder's class calls those.
//
// A source counts its references like cRZUnknown, but closes its stream before it is deleted.
#include "gz/cIGZPersistDBSerialRecord.h"
#include "gz/cIGZSndFaces.h"
#include "gz/cRZAutoRefCount.h"

#include <cstddef>
#include <cstdint>

// An .xa file: an 8-byte header ('X', 'A', two bytes nobody reads, the size of the samples once decoded), a 16-byte wave
// format, then blocks of 15 bytes per channel. A block starts with a byte per channel (which predictor, which scale) and
// goes on with 28 four-bit samples per channel, those of a stereo block a byte in turn.
class cGZSndSegmentDataSourceXA : public gzsnd::cIGZSndDataSource {
public:
    static constexpr uint32_t kVTable = 0xe80e9c; // the game's

    cGZSndSegmentDataSourceXA() = default; // 0xb22549
    cGZSndSegmentDataSourceXA(const cGZSndSegmentDataSourceXA &) = delete;
    cGZSndSegmentDataSourceXA &operator=(const cGZSndSegmentDataSourceXA &) = delete;

    bool QueryInterface(uint32_t riid, void **out) override;       // slot 0, 0xb22ae2 (both classes')
    uint32_t AddRef() override { return ++mRefCount; }             // slot 1, folded 0x148fb0
    uint32_t Release() override;                                   // slot 2, 0xb22bf1 (both classes')
    void SetStream(cIGZPersistDBSerialRecord *stream) override { mStream = stream; } // slot 3, folded 0x5dabb0
    bool SetFileName(const char *) override { return false; }      // slot 4, folded 0x18a7a0
    bool GetFileName(cIGZString *) override { return false; }      // slot 5, folded 0x18a7a0
    bool Open() override;                                          // slot 6, 0xb22a05
    bool Close() override;                                         // slot 7, 0xb22602
    bool IsOpen() override { return mIsOpen; }                     // slot 8, folded 0x78e3d0
    uint32_t GetDataSize() override { return mHeader.mDataSize; }  // slot 9, folded 0x230120
    uint32_t Read(void *out, uint32_t size) override;              // slot 10, 0xb22b06
    bool Rewind() override { return Open(); }                      // slot 11, folded 0x1a9f00
    const gzsnd::SndDataFormat *GetFormat() override { return &mFormat; } // slot 12, folded 0x23eec0
    bool IsSupported() override;                                   // slot 13, 0xb2263c
    bool SetSupported(bool supported) override;                    // slot 14, 0xb22c18
    uint32_t GetPosition() override { return mPosition; }          // slot 15, folded 0x1674c0
    bool SetPosition(uint32_t position) override;                  // slot 16, folded 0x435250

    virtual ~cGZSndSegmentDataSourceXA() {}                        // slot 17, 0xb225e0 (0xb225cd)
    virtual bool Lock(void **data, uint32_t *size);                // slot 18, 0xb22997
    virtual bool Unlock();                                         // slot 19, 0xb22c28
    virtual bool IsLocked() { return mLockCount != 0; }             // slot 20, 0xb2298f

private:
    static constexpr uint32_t kBlocksSize = 0xf00;  // what is read from the stream at once: 256 mono blocks
    static constexpr uint32_t kBlockSamples = 28;   // per channel
    static constexpr uint32_t kChannelBlockSize = 1 + kBlockSamples / 2;

    struct FileHeader {
        uint8_t mMagic[4];  // 'X', 'A'; the other two aren't looked at
        uint32_t mDataSize; // of the samples, in bytes
    };
    enum Error : uint32_t {
        kNoError = 0,
        kNotXa = 3,
        kReadFailed = 4,
    };
    // Turns a channel's four-bit samples into 16-bit ones; each depends on the two before it.
    class Channel {
    public:
        int16_t Decode(uint8_t blockHeader, uint32_t bits);

        float mLast = 0.0f;       // +0x00
        float mBeforeLast = 0.0f; // +0x04
    };

    int32_t Decode(void *out, int32_t size); // 0xb22b5c: the bytes written; 0 when any of them is missing
    bool DecodeMonoBlock();                  // 0xb22668
    bool DecodeStereoBlock();                // 0xb22758
    bool ReadBlocks();                       // 0xb22914

    uint32_t mRefCount = 0;                             // +0x04
    Channel mChannels[2];                               // +0x08
    uint32_t mBlockOffset = 0;                          // +0x18: of the next block in mBlocks
    int32_t mDecodedPosition = 0;                       // +0x1c: in mDecoded, in bytes
    int32_t mDecodedSize = 0;                           // +0x20
    cRZAutoRefCount<cIGZPersistDBSerialRecord> mStream; // +0x24
    gzsnd::SndDataFormat mFormat{};                     // +0x28
    bool mIsOpen = false;                               // +0x3c
    uint32_t mPosition = 0;                             // +0x40
    uint8_t *mLockedData = nullptr;                     // +0x44
    int32_t mLockCount = 0;                             // +0x48
    bool mSupported = false;                            // +0x4c
    bool mSupportKnown = false;                         // +0x4d
    uint32_t mStreamSize = 0;                           // +0x50
    uint32_t mStreamPosition = 0;                       // +0x54
    // Unused: the constructor (0xb22549) clears it, nothing else touches it
    uint32_t mUnused58 = 0; // +0x58
    FileHeader mHeader{};                               // +0x5c
    Error mError = kNoError;                            // +0x64: nobody reads it
    int32_t mBytesLeft = 0;                             // +0x68: of the samples, still to be decoded
    int16_t mDecoded[2 * kBlockSamples] = {};           // +0x6c: the current block
    uint8_t mBlocks[kBlocksSize] = {};                  // +0xdc

    static void CheckLayout();
};
static_assert(sizeof(cGZSndSegmentDataSourceXA) == 0xfdc);

class cGZSndSegmentWavDataSource : public gzsnd::cIGZSndDataSource {
public:
    static constexpr uint32_t kVTable = 0xe80f00; // the game's

    cGZSndSegmentWavDataSource() = default; // 0xb22c42
    cGZSndSegmentWavDataSource(const cGZSndSegmentWavDataSource &) = delete;
    cGZSndSegmentWavDataSource &operator=(const cGZSndSegmentWavDataSource &) = delete;

    bool QueryInterface(uint32_t riid, void **out) override;       // slot 0, 0xb22ae2 (both classes')
    uint32_t AddRef() override { return ++mRefCount; }             // slot 1, folded 0x148fb0
    uint32_t Release() override;                                   // slot 2, 0xb22bf1 (both classes')
    void SetStream(cIGZPersistDBSerialRecord *stream) override { mStream = stream; } // slot 3, folded 0x1b6617
    bool SetFileName(const char *) override { return false; }      // slot 4, folded 0x18a7a0
    bool GetFileName(cIGZString *) override { return false; }      // slot 5, folded 0x18a7a0
    bool Open() override;                                          // slot 6, 0xb22d85
    bool Close() override;                                         // slot 7, 0xb22cab
    bool IsOpen() override { return mIsOpen; }                     // slot 8, folded 0x1d12a0
    uint32_t GetDataSize() override { return mDataSize; }          // slot 9, folded 0x149d00
    uint32_t Read(void *out, uint32_t size) override;              // slot 10, 0xb22e1e
    bool Rewind() override;                                        // slot 11, 0xb22e76
    const gzsnd::SndDataFormat *GetFormat() override { return &mFormat; } // slot 12, folded 0x44c540
    bool IsSupported() override;                                   // slot 13, 0xb22cd5
    bool SetSupported(bool supported) override;                    // slot 14, 0xb22e84
    uint32_t GetPosition() override { return mPosition; }          // slot 15, folded 0x148ba0
    bool SetPosition(uint32_t position) override;                  // slot 16, 0xb22e94

    virtual ~cGZSndSegmentWavDataSource() {}                       // slot 17, 0xb22c8c (0xb22c79)
    virtual bool Unload();                                         // slot 18, 0xb22eb2: closed, and unlocked by all
    virtual bool Lock(void **data, uint32_t *size);                // slot 19, 0xb22d57
    virtual bool Unlock();                                         // slot 20, 0xb22ed5
    virtual bool IsLocked() { return mLockCount != 0; }             // slot 21, folded 0x17da80

private:
    bool FindChunk(uint32_t tag, uint32_t *size); // 0xb22d01

    uint32_t mRefCount = 0;                             // +0x04
    int32_t mLockCount = 0;                             // +0x08
    cRZAutoRefCount<cIGZPersistDBSerialRecord> mStream; // +0x0c
    bool mSupported = false;                            // +0x10
    bool mSupportKnown = false;                         // +0x11
    uint32_t mDataSize = 0;                             // +0x14
    uint32_t mPosition = 0;                             // +0x18
    gzsnd::SndDataFormat mFormat{};                     // +0x1c
    bool mIsOpen = false;                               // +0x30
    uint8_t *mLockedData = nullptr;                     // +0x34

    static void CheckLayout();
};
static_assert(sizeof(cGZSndSegmentWavDataSource) == 0x38);
