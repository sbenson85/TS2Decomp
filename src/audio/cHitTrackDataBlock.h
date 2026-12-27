#pragma once
// cHitTrackDataBlock (lane 261223o): a loaded HIT script file: its bytes, its name and where each track starts. 0x50 bytes, /O1.
// RVAs 1.18.0.187. One face, cIHitTrackDataBlock (vtable 0xe81b34, 11 slots).
//
// Built only by cHitMan::LoadTrackData (0xb2df5c, hooked; src/audio/cHitMan.h), so every block carries our vtable.
#include "audio/cIHitTrackDataBlock.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>
#include <unordered_map>

class cHitTrackDataBlock : public cIHitTrackDataBlock {
public:
    static constexpr uint32_t kVTable = 0xe81b34;

    cHitTrackDataBlock() {} // 0xb2cf79

    bool QueryInterface(uint32_t riid, void **out) override;           // slot 0, 0xb2e29e
    uint32_t AddRef() override { return ++mRefCount; }                 // slot 1, folded 0x148fb0
    uint32_t Release() override;                                       // slot 2, 0xb2e3e7

    const uint8_t *GetBase() override { return mData; }                // slot 3, folded 0x46390
    uint32_t GetSize() override { return mSize; }                      // slot 4, folded 0x147770
    bool FindTrack(uint32_t id, uint32_t *offset) override;            // slot 5, 0xb2d875
    void GetFileName(cIGZString &out) override { out.Copy(mFileName); } // slot 6, folded 0x41c390
    bool SetData(const uint8_t *data, uint32_t size) override;         // slot 7, 0xb2e4a8
    bool AddTrack(uint32_t id, uint32_t offset) override;              // slot 8, 0xb2d321

    // slot 9, 0xb2d2d9 (0xb2d1a6). The bytes stay: cHitMan's destructor frees them (0xb2d025).
    virtual ~cHitTrackDataBlock() {}
    // slot 10, 0xb2e4bb: kept in capitals; a name without a drive in its full path (\\server\...) goes after the application's
    // directory.
    virtual void SetFileName(const cIGZString &name);

    int32_t mRefCount = 0;                         // +0x04
    const uint8_t *mData = nullptr;                // +0x08
    std::unordered_map<uint32_t, uint32_t> mTracks; // +0x0c id -> offset
    uint32_t mSize = 0;                            // +0x2c
    cRZString mFileName;                           // +0x30
};
static_assert(sizeof(cHitTrackDataBlock) == 0x50, "new 0x50 in cHitMan::LoadTrackData");
static_assert(offsetof(cHitTrackDataBlock, mTracks) == 0xc && offsetof(cHitTrackDataBlock, mSize) == 0x2c &&
              offsetof(cHitTrackDataBlock, mFileName) == 0x30);

// 0x9c5979 (__cdecl): the application's directory (the file system service's), into `out`.
void __cdecl GetAppDirectory(cRZString &out);
