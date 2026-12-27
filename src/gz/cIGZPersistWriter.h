#pragma once
#include <cstdint>

#include "gz/cIGZUnknown.h"

class cIGZOStream;
class cIGZString;
class cIGZPersistResource2;
class cIGZPersistSerializableReferent;
struct cPersistTypeInfo;
namespace nGZSceneGraph {
class cISGResource;
}

// cIGZPersistWriter: the typed writes a persisted object makes while it saves (the first 30 slots of the binary
// writer's table 0xe60fb0). Slots 4 and 6 are one body, as are 14, 15 and 22.
class cIGZPersistWriter : public cIGZUnknown {
public:
    virtual void WriteRoot(cIGZPersistResource2 *root, cIGZOStream *stream, cIGZUnknown *context) = 0; // slot 3
    virtual uint32_t SetUint8(uint8_t value) = 0;                                 // slot 4
    virtual uint32_t SetSint8(int8_t value) = 0;                                  // slot 5
    virtual uint32_t SetByte(uint8_t value) = 0;                                  // slot 6
    virtual uint32_t SetSint16(int16_t value) = 0;                                // slot 7
    virtual uint32_t SetUint16(uint16_t value) = 0;                               // slot 8
    virtual uint32_t SetSint32(int32_t value) = 0;                                // slot 9
    virtual uint32_t SetUint32(uint32_t value) = 0;                               // slot 10
    virtual uint32_t SetFloat32(float value) = 0;                                 // slot 11
    virtual uint32_t SetFloat64(double value) = 0;                                // slot 12
    virtual uint32_t SetUint8Array(const uint8_t *data, uint32_t count) = 0;      // slot 13
    virtual uint32_t SetBytesA(const void *data, uint32_t size) = 0;              // slot 14
    virtual uint32_t SetBytesB(const void *data, uint32_t size) = 0;              // slot 15
    virtual uint32_t SetSint16Array(const int16_t *data, uint32_t count) = 0;     // slot 16
    virtual uint32_t SetUint16Array(const uint16_t *data, uint32_t count) = 0;    // slot 17
    virtual uint32_t SetSint32Array(const int32_t *data, uint32_t count) = 0;     // slot 18
    virtual uint32_t SetUint32Array(const uint32_t *data, uint32_t count) = 0;    // slot 19
    virtual uint32_t SetFloat32Array(const float *data, uint32_t count) = 0;      // slot 20
    virtual uint32_t SetFloat64Array(const double *data, uint32_t count) = 0;     // slot 21
    virtual uint32_t SetVoid(const void *data, uint32_t size) = 0;                // slot 22
    virtual uint32_t WriteRZCharStr(const char *text) = 0;                        // slot 23
    virtual uint32_t WriteGZStr(const cIGZString *text) = 0;                      // slot 24
    virtual void WriteSerialized(cIGZPersistSerializableReferent *object) = 0;    // slot 25
    virtual void WriteObjectRef(cIGZUnknown *object) = 0;                         // slot 26
    virtual uint32_t WriteFlaggedObject(cIGZPersistSerializableReferent *object) = 0; // slot 27
    virtual uint32_t WriteTypeInfo(const cPersistTypeInfo *info) = 0;             // slot 28
    virtual cIGZOStream *GetCurrent() = 0;                                        // slot 29: the stream written to
};

// The write context / surveyor writer the binary writer creates per root (framework class 0xbb194c78, iid 0x9b194c66):
// a writer that also keeps the lists of objects and dependent resources the root refers to. Slot 3 begins a root.
class cIGZPersistSurveyorWriter : public cIGZPersistWriter {
public:
    static constexpr uint32_t kClassId = 0xbb194c78;
    static constexpr uint32_t kIID = 0x9b194c66;

    virtual uint32_t GetGroup() = 0;                                              // slot 30
    virtual void Clear() = 0;                                                     // slot 31
    virtual void *GetOwner() = 0;                                                 // slot 32: compared with an object's owner
    virtual uint32_t GetObjectCount() = 0;                                        // slot 33
    virtual cIGZPersistSerializableReferent *GetObject(uint32_t index) = 0;       // slot 34
    virtual uint32_t GetObjectIndex(cIGZPersistSerializableReferent *object) = 0; // slot 35
    virtual uint32_t GetResourceCount() = 0;                                      // slot 36
    virtual nGZSceneGraph::cISGResource *GetResource(uint32_t index) = 0;         // slot 37
    virtual uint32_t GetResourceIndex(void *owner) = 0;                           // slot 38
};

using cIGZPersistWriteContext = cIGZPersistSurveyorWriter;
