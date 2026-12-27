#pragma once
// cGZSndSegmentDataSourceUTalk (lane 261225zr): the data source for speech compressed with MicroTalk ("UTM0" streams). Only
// cGZSndSegmentDataSourceCreator makes one. 0xd90 bytes, /O1, vtable 0xe814b8. RVAs 1.18.0.187.
//
// Like the two sources of gz/cGZSndSegmentDataSources.h it closes its stream before it is deleted.
#include "audio/MicroTalkDecoder.h"
#include "gz/cIGZPersistDBSerialRecord.h"
#include "gz/cIGZSndFaces.h"
#include "gz/cRZAutoRefCount.h"

#include <cstdint>
#include <memory>

class cGZSndSegmentDataSourceUTalk : public gzsnd::cIGZSndDataSource {
public:
    static constexpr uint32_t kVTable = 0xe814b8; // the game's

    cGZSndSegmentDataSourceUTalk(); // 0xb288ea
    cGZSndSegmentDataSourceUTalk(const cGZSndSegmentDataSourceUTalk &) = delete;
    cGZSndSegmentDataSourceUTalk &operator=(const cGZSndSegmentDataSourceUTalk &) = delete;

    bool QueryInterface(uint32_t riid, void **out) override;       // slot 0, 0xb22ae2 (three classes')
    uint32_t AddRef() override { return ++mRefCount; }             // slot 1, folded 0x148fb0
    uint32_t Release() override;                                   // slot 2, 0xb22bf1 (three classes')
    void SetStream(cIGZPersistDBSerialRecord *stream) override { mStream = stream; } // slot 3, folded
    bool SetFileName(const char *) override { return false; }      // slot 4, folded 0x18a7a0
    bool GetFileName(cIGZString *) override { return false; }      // slot 5, folded 0x18a7a0
    bool Open() override;                                          // slot 6, 0xb28a6d
    bool Close() override;                                         // slot 7, 0xb28976
    bool IsOpen() override { return mCompressed != nullptr; }      // slot 8, folded
    uint32_t GetDataSize() override { return mDataSize; }          // slot 9, folded
    uint32_t Read(void *out, uint32_t size) override;              // slot 10, 0xb28b66
    bool Rewind() override { return Open(); }                      // slot 11, folded 0x1a9f00
    const gzsnd::SndDataFormat *GetFormat() override { return &mFormat; } // slot 12, folded
    bool IsSupported() override;                                   // slot 13, 0xb289d0
    bool SetSupported(bool supported) override;                    // slot 14, 0xb28c5e
    uint32_t GetPosition() override { return mPosition; }          // slot 15, folded
    bool SetPosition(uint32_t position) override;                  // slot 16, folded

    virtual ~cGZSndSegmentDataSourceUTalk() {}                     // slot 17, 0xb28954 (0xb28941)
    virtual bool Lock(void **data, uint32_t *size);                // slot 18, 0xb289f7
    virtual bool Unlock();                                         // slot 19, 0xb28c6e
    virtual bool IsLocked() { return mLockCount != 0; }             // slot 20, folded

private:
    bool ReadHeader();  // 0xb28acc
    void ForgetSizes(); // 0xb289c4

    uint32_t mRefCount = 0;                             // +0x04
    cRZAutoRefCount<cIGZPersistDBSerialRecord> mStream; // +0x08
    gzsnd::SndDataFormat mFormat{};                     // +0x0c
    uint32_t mPosition = 0;                             // +0x20: only what SetPosition was given
    std::unique_ptr<uint8_t[]> mLockedData;             // +0x24
    int32_t mLockCount = 0;                             // +0x28
    std::unique_ptr<uint8_t[]> mCompressed;             // +0x2c
    uint32_t mCompressedSize = 0;                       // +0x30
    uint32_t mDataSize = 0;                             // +0x34: of the samples, in bytes
    uint32_t mBytesMissed = 0;                          // +0x38: what the calls of Read left out; nothing uses it
    bool mSupported = false;                            // +0x3c
    bool mSupportKnown = false;                         // +0x3d
    // The constructor (0xb288ea) clears the next two; no method of the class uses them.
    uint32_t mUnused40 = 0;                       // +0x40
    uint32_t mUnused44 = 0;                       // +0x44
    bool mFinished = false;                             // +0x48: no more samples, for good
    MicroTalkDecoder mDecoder;                          // +0x4c

    static void CheckLayout();
};
static_assert(sizeof(cGZSndSegmentDataSourceUTalk) == 0xd90);
