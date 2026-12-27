#pragma once
#include "gz/cIGZUnknown.h"

#include <cstdint>

class cIGZSerializable;
class cIGZString;
class cIGZVariant;

// cIGZOStream: the GZ framework's binary output stream, for classes in the standalone shape (docs/standalone-shape.md)
// to derive from. The original's name and slot order (global, as its RTTI). Implemented by cRZOStream
// (src/rz/cRZOStream.h) and its subclasses.
//
// Return widths: the typed setters of cRZOStream return the raw write's (slot 17's) whole eax, and the file stream's
// return its callee's, so they are 32-bit here; the text streams' setters return a byte (zero-extended into the word).
// Flush and GetError are 32-bit for the same reason: the string adaptor (cOStreamStringBehaviourAdaptor) hands back its
// inner stream's whole eax; the streams that answer a byte zero-extend it.
class cIGZOStream : public cIGZUnknown {
public:
    virtual uint32_t Flush() = 0;                                    // slot 3
    virtual uint32_t SetSint8(int8_t value) = 0;                     // slot 4
    virtual uint32_t SetUint8(uint8_t value) = 0;                    // slot 5
    virtual uint32_t SetSint16(int16_t value) = 0;                   // slot 6
    virtual uint32_t SetUint16(uint16_t value) = 0;                  // slot 7
    virtual uint32_t SetSint32(int32_t value) = 0;                   // slot 8
    virtual uint32_t SetUint32(uint32_t value) = 0;                  // slot 9
    virtual uint32_t SetSint64(int64_t value) = 0;                   // slot 10
    virtual uint32_t SetUint64(uint64_t value) = 0;                  // slot 11
    virtual uint32_t SetFloat32(float value) = 0;                    // slot 12
    virtual uint32_t SetFloat64(double value) = 0;                   // slot 13
    virtual uint8_t SetRZCharStr(const char *text) = 0;              // slot 14
    virtual uint32_t SetGZStr(const cIGZString *text) = 0;           // slot 15
    virtual uint32_t SetGZSerializable(cIGZSerializable *serializable) = 0; // slot 16: the object's slot 3 (Write) on this
    virtual uint32_t SetVoid(const void *data, uint32_t size) = 0;   // slot 17: the raw write
    virtual uint32_t GetError() = 0;                                 // slot 18: nonzero after a failed write
    virtual void *SetOwner(cIGZVariant *owner) = 0;                  // slot 19 (the metadata variant, counted)
    virtual cIGZVariant *GetOwner() = 0;                             // slot 20
    virtual ~cIGZOStream() noexcept(false) = default;                // slot 21: the scalar deleting destructor
    virtual bool SetByteOrder(uint32_t order) = 0;                   // slot 22: nonzero is the machine's order
    virtual bool Reset() = 0;                                        // slot 23
};

// Text into a stream: the string's SetGZStr (slot 15) / SetRZCharStr (slot 14); the stream is returned for chaining.
// 0x57cb40 / 0x57cb60 (cdecl).
cIGZOStream &operator<<(cIGZOStream &stream, const cIGZString &text);
cIGZOStream &operator<<(cIGZOStream &stream, const char *text);
