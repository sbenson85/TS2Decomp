#pragma once
// Sounds kept in memory (lane 261224a): cTSAudioResourceMemoryBuffer holds the bytes of a sound's record, and
// cTSAudioResourceMemorySerialRecord reads them as if it was that record. cTSAudioResourceManager keeps a buffer for each
// sound it has preloaded and opens a record over it for each decoder. Both /O1. RVAs 1.18.0.187.
#include "gz/cGZPersistDBSerialRecord.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZRefCount.h"

#include <cstddef>
#include <cstdint>
#include <vector>

struct cGZPersistResourceKey;

class cTSAudioResourceMemoryBuffer : public cRZUnknown {
public:
    static constexpr uint32_t kVTable = 0xdacd3c; // the game's: cRZUnknown's slots, but for the destructor

    cTSAudioResourceMemoryBuffer() = default;  // 0x23b4a8
    ~cTSAudioResourceMemoryBuffer() override = default; // 0x23b4ce; slot 3, 0x23b4f1

    // The whole of a record: false when there isn't one, or it isn't a serial record.
    bool Load(cIGZUnknown *record);               // 0x21b2e2
    bool Load(const cGZPersistResourceKey &key);  // 0x21b203: the record of a resource, closed afterwards

    // False, and nothing copied, unless all of the bytes are in the buffer.
    // ORIGINAL-BUG: they throw std::out_of_range at the end of the buffer (0x22e9aa, 0x22e5b6), even for no bytes.
    bool Read(void *out, uint32_t offset, uint32_t size);        // 0x22e98a
    bool Write(const void *data, uint32_t offset, uint32_t size); // 0x22e593

    uint8_t *GetData() { return mData.data(); }
    uint32_t GetSize() const { return mSize; }

private:
    std::vector<uint8_t> mData; // +0x08
    uint32_t mSize = 0;         // +0x14

    static void CheckLayout();
};
static_assert(sizeof(cTSAudioResourceMemoryBuffer) == 0x18);

class cTSAudioResourceMemorySerialRecord : public cGZPersistDBSerialRecord {
public:
    static constexpr uint32_t kVTable = 0xdaac1c; // the game's
    static constexpr uint32_t kRecordVTable = 0xdaad18;  // +0x04
    static constexpr uint32_t kOStreamVTable = 0xdaad70; // +0x20
    static constexpr uint32_t kIStreamVTable = 0xdaadd4; // +0x30

    explicit cTSAudioResourceMemorySerialRecord(cTSAudioResourceMemoryBuffer *buffer); // 0x22b41e
    // 0x22b69c; deleting 0x22b7ad (+4 slot 19 0x22b703, +0x20 0x22b70b, +0x30 0x22b713)
    ~cTSAudioResourceMemorySerialRecord() noexcept(false) override = default;

    bool GetFieldVoid(void *out, uint32_t size) override;        // slot 27, 0x22c876 (+4 slot 8, 0x22c8bc)
    bool SetFieldVoid(const void *data, uint32_t size) override; // slot 51, 0x22e648 (+4 slot 9, 0x22e68e)
    uint32_t GetSize() override;                                 // slot 52, 0x22ca1e (+4 slot 10, 0x22ca2a)
    bool SetSize(uint32_t) override { return false; }            // slot 53, folded 0x18a7a0 (+4 slot 11, the same)
    uint32_t GetPosition() override { return mPosition; }        // slot 54, folded (+4 slot 12, 0x22ca16)
    bool SeekAbsolute(uint32_t position) override;               // slot 55, 0x22e5fa (+4 slot 13, 0x22e61a)
    bool SeekRelative(int32_t offset) override;                  // slot 56, 0x22e622 (+4 slot 14, 0x22e640)

private:
    bool HasBytes(uint32_t size); // from here on

    cRZAutoRefCount<cTSAudioResourceMemoryBuffer> mBuffer; // +0x44
    uint32_t mPosition = 0;                                // +0x48
    uint32_t mUnused4C = 0;                                // +0x4c the constructor (0x22b46f) clears it; no method uses it

    static void CheckLayout();
};
static_assert(sizeof(cTSAudioResourceMemorySerialRecord) == 0x50);
