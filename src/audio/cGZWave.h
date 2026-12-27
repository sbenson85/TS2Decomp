#pragma once
// cGZWave (lane 261225zr): the data source for a .wav file on disk, read with the multimedia library (class 0xbb7051f5, iid
// 0x3afd825f). 0x70 bytes, /O1, vtable 0xe812fc. RVAs 1.18.0.187.
//
// Only the constructor and the destructor name the vtable, and only the factory calls the constructor. Unlike the sources
// that read streams it goes for good when a count of 0 is released, too.
#include "gz/cIGZSndFaces.h"
#include "rz/cRZString.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <mmsystem.h>

#include <cstdint>
#include <memory>

class cGZWave : public gzsnd::cIGZSndDataSource {
public:
    static constexpr uint32_t kVTable = 0xe812fc; // the game's
    enum Error : uint32_t {
        kNoError = 0,
        kNotWave = 3,
        kReadFailed = 4,
        kChunkMissing = 5, // or the file can't be moved in
    };

    cGZWave(); // 0xb2793b
    cGZWave(const cGZWave &) = delete;
    cGZWave &operator=(const cGZWave &) = delete;

    static cGZWave *__cdecl Create(); // 0xb22391: the class's COM factory

    bool QueryInterface(uint32_t riid, void **out) override;   // slot 0, 0xb22ae2 (the sources')
    uint32_t AddRef() override { return ++mRefCount; }         // slot 1, 0xb27a72
    uint32_t Release() override;                               // slot 2, 0xb285f2
    void SetStream(cIGZPersistDBSerialRecord *) override {}    // slot 3, folded 0x300a0
    bool SetFileName(const char *name) override;               // slot 4, 0xb28620
    bool GetFileName(cIGZString *out) override;                // slot 5, 0xb27cfe
    bool Open() override;                                      // slot 6, 0xb28102
    bool Close() override;                                     // slot 7, 0xb27a7a
    bool IsOpen() override { return mFile != nullptr; }        // slot 8, folded 0xa6aea0
    uint32_t GetDataSize() override { return mData.cksize; }   // slot 9, folded 0x1674c0: what is left of it
    uint32_t Read(void *out, uint32_t size) override;          // slot 10, 0xb283e7
    bool Rewind() override;                                    // slot 11, 0xb28570
    const gzsnd::SndDataFormat *GetFormat() override { return &mFormat; } // slot 12, folded 0x60abb0
    bool IsSupported() override { return true; }               // slot 13, folded 0x144910
    bool SetSupported(bool) override { return true; }          // slot 14, folded 0x148260
    uint32_t GetPosition() override { return 0; }              // slot 15, folded 0x6c6b0
    bool SetPosition(uint32_t) override { return Rewind(); }   // slot 16, 0xb28642

    virtual ~cGZWave() { CloseFile(); }                        // slot 17, 0xb27a31 (0xb279f5)
    virtual void Destroy() { delete this; }                    // slot 18, folded 0xb27ad8
    virtual bool CloseFile() { return Close(); }               // slot 19, folded 0x2b5b10
    virtual Error GetError() { return mError; }                // slot 20, folded 0x22fca0
    virtual bool Lock(void **data, uint32_t *size);            // slot 21, 0xb28088: `size` may be null; never gives samples
    virtual bool Unlock();                                     // slot 22, 0xb2864a
    virtual bool IsLocked() { return mLockedData != nullptr; } // slot 23, 0xb28075

private:
    Error OpenChunks();
    bool SeekToChunks();

    cRZString mFileName;                    // +0x04
    HMMIO mFile = nullptr;                  // +0x24
    MMCKINFO mRiff{};                       // +0x28
    MMCKINFO mData{};                       // +0x3c: cksize is what is left to read
    gzsnd::SndDataFormat mFormat{};         // +0x50
    Error mError = kNoError;                // +0x64
    uint32_t mRefCount = 0;                 // +0x68
    std::unique_ptr<uint8_t[]> mLockedData; // +0x6c

    static void CheckLayout();
};
static_assert(sizeof(cGZWave) == 0x70);
