#pragma once
#include "gz/cIGZUnknown.h"

#include <cstdint>

struct cGZPersistResourceKey;

// cIGZPersistDBRecord (interface id 0xe56b8f03): one resource of a package, open for reading or writing, for classes in
// the standalone shape (docs/standalone-shape.md) to derive from. The original's name; slot order from the game's tables
// (cTSPersistDBRecord's +0x3c table 0xda6cb8). The raw reads and writes are 32-bit like the stream interfaces' GetVoid /
// SetVoid (nonzero on success); the callers test the low byte.
class cIGZPersistDBRecord : public cIGZUnknown {
public:
    virtual const cGZPersistResourceKey &GetKey() const = 0;          // slot 3
    virtual void SetKey(const cGZPersistResourceKey &key) = 0;        // slot 4
    virtual uint32_t GetAccessFlags() const = 0;                      // slot 5
    virtual bool Close() = 0;                                         // slot 6
    virtual bool Abort() = 0;                                         // slot 7
    virtual uint32_t ReadBytes(void *buffer, uint32_t size) = 0;      // slot 8
    virtual uint32_t WriteBytes(const void *data, uint32_t size) = 0; // slot 9
    virtual uint32_t GetSize() = 0;                                   // slot 10: bytes of data
    virtual bool SetSize(uint32_t size) = 0;                          // slot 11
    virtual uint32_t GetPosition() = 0;                               // slot 12
    virtual bool SeekAbsolute(uint32_t position) = 0;                 // slot 13
    virtual bool SeekRelative(int32_t offset) = 0;                    // slot 14
    virtual bool QueryChild(uint32_t riid, void **out) = 0;           // slot 15
    virtual void SetChild(cIGZUnknown *child) = 0;                    // slot 16
    virtual bool TestHighFlags(uint8_t mask) = 0;                     // slot 17
    virtual void SetHighFlags(uint8_t bits, bool set) = 0;            // slot 18
};
