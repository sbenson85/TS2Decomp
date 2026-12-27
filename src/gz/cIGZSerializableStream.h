#pragma once
#include "gz/cIGZSerializable.h"

#include <cstdint>

class cIGZIStream;
class cIGZOStream;

// cIGZSerializableStream (interface id 0x853d26de): an in-memory stream that is also a serializable, for classes in the
// standalone shape (docs/standalone-shape.md) to derive from. The original's name; slot order from the game's tables
// (cRZSerializableStream's +0x20 table 0xe61b08). The byte order, reset and error slots have the stream interfaces'
// signatures, so an implementer that is also a cIGZOStream / cIGZIStream overrides them once for every face.
class cIGZSerializableStream : public cIGZSerializable {
public:
    virtual cIGZOStream *GetOStream() = 0;          // slot 6: the implementer as an output stream
    virtual cIGZIStream *GetIStream() = 0;          // slot 7: the implementer as an input stream
    virtual bool SetByteOrder(uint32_t order) = 0;  // slot 8
    virtual bool Reset() = 0;                       // slot 9: drops the contents
    virtual uint8_t *GetData() = 0;                 // slot 10: the contents
    virtual uint32_t GetDataSize() = 0;             // slot 11: bytes written
    virtual uint32_t GetCapacity() = 0;             // slot 12: bytes allocated
    virtual uint32_t GetError() = 0;                // slot 13: nonzero after a failed read
};
