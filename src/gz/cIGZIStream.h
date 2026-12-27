#pragma once
#include "gz/cIGZUnknown.h"

#include <cstdint>

class cIGZSerializable;
class cIGZString;
class cIGZVariant;

// cIGZIStream: the GZ framework's binary input stream, for classes in the standalone shape (docs/standalone-shape.md)
// to derive from. The original's name and slot order (global, as its RTTI). Implemented by cRZIStream
// (src/rz/cRZIStream.h) and its subclasses; the output twin is cIGZOStream.
//
// Return widths: the typed getters answer a byte (true when the read succeeded). Skip, the raw read (GetVoid) and
// GetError are 32-bit: the string adaptor (cIStreamStringBehaviourAdaptor) hands back its inner stream's whole eax, and
// cRZIStream's callers test only the low byte of the raw read and of GetError; the streams that answer a byte
// zero-extend it.
class cIGZIStream : public cIGZUnknown {
public:
    virtual uint32_t Skip(uint32_t count) = 0;                       // slot 3: drop `count` bytes
    virtual bool GetSint8(int8_t *value) = 0;                        // slot 4
    virtual bool GetUint8(uint8_t *value) = 0;                       // slot 5
    virtual bool GetSint16(int16_t *value) = 0;                      // slot 6
    virtual bool GetUint16(uint16_t *value) = 0;                     // slot 7
    virtual bool GetSint32(int32_t *value) = 0;                      // slot 8
    virtual bool GetUint32(uint32_t *value) = 0;                     // slot 9
    virtual bool GetSint64(int64_t *value) = 0;                      // slot 10
    virtual bool GetUint64(uint64_t *value) = 0;                     // slot 11
    virtual bool GetFloat32(float *value) = 0;                       // slot 12
    virtual bool GetFloat64(double *value) = 0;                      // slot 13
    virtual uint8_t GetRZCharStr(char *buffer, uint32_t size) = 0;   // slot 14
    virtual uint8_t GetGZStr(cIGZString *text) = 0;                  // slot 15
    virtual uint32_t GetGZSerializable(cIGZSerializable *serializable) = 0;      // slot 16: the object's slot 4 (Read) on this
    virtual uint32_t GetVoid(void *data, uint32_t size) = 0;         // slot 17: the raw read
    virtual uint32_t GetError() = 0;                                 // slot 18: nonzero after a failed read
    virtual void *SetOwner(cIGZVariant *owner) = 0;                  // slot 19 (the metadata variant, counted)
    virtual cIGZVariant *GetOwner() = 0;                             // slot 20
    virtual ~cIGZIStream() noexcept(false) = default;                // slot 21: the scalar deleting destructor
    virtual bool SetByteOrder(uint32_t order) = 0;                   // slot 22: nonzero is the machine's order
    virtual bool Reset() = 0;                                        // slot 23
};
