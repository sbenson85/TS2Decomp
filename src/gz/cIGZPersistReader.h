#pragma once
#include <cstdint>

#include "gz/cIGZUnknown.h"

class cIGZIStream;
class cIGZString;
class cIGZPersistResource2;
struct cPersistTypeInfo;

// cIGZPersistReader: the typed reads a persisted object makes while it loads (the first 29 slots of the binary
// reader's table 0xe60f34; slot 29 there is the class's deleting destructor). Slots 14 and 15 are the same body.
class cIGZPersistReader : public cIGZUnknown {
public:
    virtual void ReadRoot(cIGZPersistResource2 *root, cIGZIStream *stream, cIGZUnknown *context) = 0; // slot 3
    virtual bool GetBool() = 0;                                        // slot 4
    virtual int8_t GetSint8() = 0;                                     // slot 5
    virtual uint8_t GetUint8() = 0;                                    // slot 6
    virtual int16_t GetSint16() = 0;                                   // slot 7
    virtual uint16_t GetUint16() = 0;                                  // slot 8
    virtual int32_t GetSint32() = 0;                                   // slot 9
    virtual uint32_t GetUint32() = 0;                                  // slot 10
    virtual float GetFloat32() = 0;                                    // slot 11
    virtual double GetFloat64() = 0;                                   // slot 12
    virtual void GetBoolArray(bool *dst, uint32_t count) = 0;          // slot 13
    virtual bool GetBytes(void *dst, uint32_t size) = 0;               // slot 14
    virtual bool GetVoid(void *dst, uint32_t size) = 0;                // slot 15
    virtual void GetSint16Array(int16_t *dst, uint32_t count) = 0;     // slot 16
    virtual void GetUint16Array(uint16_t *dst, uint32_t count) = 0;    // slot 17
    virtual void GetSint32Array(int32_t *dst, uint32_t count) = 0;     // slot 18
    virtual void GetUint32Array(uint32_t *dst, uint32_t count) = 0;    // slot 19
    virtual void GetFloat32Array(float *dst, uint32_t count) = 0;      // slot 20
    virtual void GetFloat64Array(double *dst, uint32_t count) = 0;     // slot 21
    virtual bool GetGZStr(cIGZString *text) = 0;                       // slot 22
    virtual bool Skip(uint32_t count) = 0;                             // slot 23
    virtual uint32_t ReadObject(uint32_t iid, void **out) = 0;         // slot 24
    virtual bool GetObjectRef(uint32_t iid, void **out) = 0;           // slot 25
    virtual cPersistTypeInfo *ReadTypeInfo(cPersistTypeInfo *info) = 0; // slot 26
    virtual cIGZIStream *GetStream() = 0;                              // slot 27
    virtual uint32_t GetGroup() = 0;                                   // slot 28
};
