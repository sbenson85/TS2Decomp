#pragma once
#include "gz/cIGZUnknown.h"

#include <cstdint>

class cIGZIStream;
class cIGZOStream;
class cIGZPersistDBRecord;
class cIGZSerializableStream;
class cIGZString;
struct cGZPersistResourceKey;

// cITSPersistDBRecord (interface id 0x3b2271c0): the Sims' in-memory package record, a buffer whose first
// GetHeaderSize() bytes are a header (a NUL-terminated name, GetName) and whose data follows. For classes in the
// standalone shape (docs/standalone-shape.md) to derive from. The original's name; slot order from the game's tables
// (cTSPersistDBRecord's +0x38 table 0xda6c44). The stream slots have the stream interfaces' signatures and the key slots
// cIGZPersistDBRecord's, so an implementer of those overrides each once for every face.
//
// The data accessors (GetData, GetDataSize, GetDataLength, Get/SetDataPosition) count from the end of the header; the raw
// ones (GetRawData, the stream's size and position) from the start of the buffer.
class cITSPersistDBRecord : public cIGZUnknown {
public:
    virtual cIGZOStream *GetOStream() = 0;                                 // slot 3
    virtual cIGZIStream *GetIStream() = 0;                                 // slot 4
    virtual cIGZSerializableStream *GetSerializableStream() = 0;           // slot 5
    virtual cIGZPersistDBRecord *GetPersistDBRecord() = 0;                 // slot 6
    virtual bool SetByteOrder(uint32_t order) = 0;                         // slot 7
    virtual bool Reset() = 0;                                              // slot 8
    virtual uint8_t *GetData() = 0;                                        // slot 9: past the header
    virtual uint32_t GetDataSize() = 0;                                    // slot 10: bytes past the header
    virtual uint8_t *GetRawData() = 0;                                     // slot 11: the whole buffer
    virtual uint32_t GetHeaderSize() = 0;                                  // slot 12
    virtual void SetHeaderSize(uint32_t size) = 0;                         // slot 13
    virtual void SetDataSize(uint32_t size) = 0;                           // slot 14
    virtual uint32_t GetDataLength() = 0;                                  // slot 15
    virtual uint32_t SetDataPosition(uint32_t position) = 0;               // slot 16
    virtual uint32_t GetDataPosition() = 0;                                // slot 17
    virtual uint32_t SetVoid(const void *data, uint32_t size) = 0;         // slot 18
    virtual bool Fill(uint8_t value, uint32_t count) = 0;                  // slot 19
    virtual bool GetPaddedCString(cIGZString *out) = 0;                    // slot 20
    virtual bool Resize(uint32_t dataSize) = 0;                            // slot 21
    virtual bool SetName(const cIGZString &name) = 0;                      // slot 22
    virtual bool GetName(cIGZString *out) = 0;                             // slot 23
    virtual const cGZPersistResourceKey &GetKey() const = 0;               // slot 24
    virtual void SetKey(const cGZPersistResourceKey &key) = 0;             // slot 25
    virtual void SetMarker(uint8_t marker) = 0;                            // slot 26
    virtual uint8_t GetMarker() = 0;                                       // slot 27
};
