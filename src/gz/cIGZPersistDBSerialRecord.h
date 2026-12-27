#pragma once
#include "gz/cIGZUnknown.h"

#include <cstdint>

class cIGZIStream;
class cIGZOStream;
class cIGZPersistDBRecord;
class cIGZString;
class cRZVariant;
struct cGZPersistResourceKey;

// cIGZPersistDBSerialRecord (interface id 0xc56b8f08): a record read or written as typed fields, for classes in the
// standalone shape (docs/standalone-shape.md) to derive from. Slot order from the game's tables (cGZPersistDBSerialRecord's
// primary table 0xda6098, 62 slots). Each type has a counted form (`count` elements from or to a buffer) and a single
// form; multi-byte integers are byte-reversed unless the record takes values as stored. GetFieldVoid / SetFieldVoid are
// the raw read and write every other field goes through. Slots 52-56 have the names and signatures of
// cIGZPersistDBRecord's slots 10-14, so a class with both bases overrides each pair with one function.
class cIGZPersistDBSerialRecord : public cIGZUnknown {
public:
    virtual cIGZPersistDBRecord *AsPersistDBRecord() = 0; // slot 3

    virtual bool GetFieldUint8Array(uint8_t *dst, uint32_t count) = 0;   // slot 4
    virtual bool GetFieldUint8(uint8_t *dst) = 0;                        // slot 5
    virtual bool GetFieldSint8Array(int8_t *dst, uint32_t count) = 0;    // slot 6
    virtual bool GetFieldSint8(int8_t *dst) = 0;                         // slot 7
    virtual bool GetFieldUint16Array(uint16_t *dst, uint32_t count) = 0; // slot 8
    virtual bool GetFieldUint16(uint16_t *dst) = 0;                      // slot 9
    virtual bool GetFieldSint16Array(int16_t *dst, uint32_t count) = 0;  // slot 10
    virtual bool GetFieldSint16(int16_t *dst) = 0;                       // slot 11
    virtual bool GetFieldUint32Array(uint32_t *dst, uint32_t count) = 0; // slot 12
    virtual bool GetFieldUint32(uint32_t *dst) = 0;                      // slot 13
    virtual bool GetFieldSint32Array(int32_t *dst, uint32_t count) = 0;  // slot 14
    virtual bool GetFieldSint32(int32_t *dst) = 0;                       // slot 15
    virtual bool GetFieldUint64Array(uint64_t *dst, uint32_t count) = 0; // slot 16
    virtual bool GetFieldUint64(uint64_t *dst) = 0;                      // slot 17
    virtual bool GetFieldSint64Array(int64_t *dst, uint32_t count) = 0;  // slot 18
    virtual bool GetFieldSint64(int64_t *dst) = 0;                       // slot 19
    virtual bool GetFieldFloat32Array(float *dst, uint32_t count) = 0;   // slot 20
    virtual bool GetFieldFloat32(float *dst) = 0;                        // slot 21
    virtual bool GetFieldFloat64Array(double *dst, uint32_t count) = 0;  // slot 22
    virtual bool GetFieldFloat64(double *dst) = 0;                       // slot 23
    virtual bool GetFieldString(cIGZString *dst) = 0;                    // slot 24
    virtual bool GetFieldResKey(cGZPersistResourceKey *dst) = 0;         // slot 25
    virtual bool GetFieldVariant(cRZVariant **out) = 0;                  // slot 26: a new variant, AddRef'd
    virtual bool GetFieldVoid(void *dst, uint32_t size) = 0;             // slot 27: the raw read

    virtual bool SetFieldUint8Array(const uint8_t *src, uint32_t count) = 0;   // slot 28
    virtual bool SetFieldUint8(uint8_t value) = 0;                             // slot 29
    virtual bool SetFieldSint8Array(const int8_t *src, uint32_t count) = 0;    // slot 30
    virtual bool SetFieldSint8(int8_t value) = 0;                              // slot 31
    virtual bool SetFieldUint16Array(const uint16_t *src, uint32_t count) = 0; // slot 32
    virtual bool SetFieldUint16(uint16_t value) = 0;                           // slot 33
    virtual bool SetFieldSint16Array(const int16_t *src, uint32_t count) = 0;  // slot 34
    virtual bool SetFieldSint16(int16_t value) = 0;                            // slot 35
    virtual bool SetFieldUint32Array(const uint32_t *src, uint32_t count) = 0; // slot 36
    virtual bool SetFieldUint32(uint32_t value) = 0;                           // slot 37
    virtual bool SetFieldSint32Array(const int32_t *src, uint32_t count) = 0;  // slot 38
    virtual bool SetFieldSint32(int32_t value) = 0;                            // slot 39
    virtual bool SetFieldUint64Array(const uint64_t *src, uint32_t count) = 0; // slot 40
    virtual bool SetFieldUint64(uint64_t value) = 0;                           // slot 41
    virtual bool SetFieldSint64Array(const int64_t *src, uint32_t count) = 0;  // slot 42
    virtual bool SetFieldSint64(int64_t value) = 0;                            // slot 43
    virtual bool SetFieldFloat32Array(const float *src, uint32_t count) = 0;   // slot 44
    virtual bool SetFieldFloat32(float value) = 0;                             // slot 45
    virtual bool SetFieldFloat64Array(const double *src, uint32_t count) = 0;  // slot 46
    virtual bool SetFieldFloat64(double value) = 0;                            // slot 47
    virtual bool SetFieldString(const cIGZString *value) = 0;                  // slot 48
    virtual bool SetFieldResKey(const cGZPersistResourceKey *key) = 0;         // slot 49
    virtual bool SetFieldVariant(const cRZVariant *value) = 0;                 // slot 50
    virtual bool SetFieldVoid(const void *src, uint32_t size) = 0;             // slot 51: the raw write

    virtual uint32_t GetSize() = 0;                   // slot 52
    virtual bool SetSize(uint32_t size) = 0;          // slot 53
    virtual uint32_t GetPosition() = 0;               // slot 54
    virtual bool SeekAbsolute(uint32_t position) = 0; // slot 55
    virtual bool SeekRelative(int32_t offset) = 0;    // slot 56

    virtual bool GetFieldBlob(void *dst, uint32_t size, uint32_t count) = 0;       // slot 57: size * count raw bytes
    virtual bool SetFieldBlob(const void *src, uint32_t size, uint32_t count) = 0; // slot 58
    // Slots 59-61: the record's output or input stream (59 and 61 after writing or reading a string).
    virtual cIGZOStream *SetFieldStringThenOStream(const cIGZString *value) = 0; // slot 59
    virtual cIGZOStream *GetOStream(uint32_t unused) = 0;                        // slot 60
    virtual cIGZIStream *GetFieldStringThenIStream(cIGZString *dst) = 0;         // slot 61
};
