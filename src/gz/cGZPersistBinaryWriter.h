#pragma once
#include <cstddef>
#include <cstdint>
#include <deque>

#include "gz/cGZPersistBinaryReader.h" // its counted reference type
#include "gz/cIGZPersistWriter.h"

// cGZPersistBinaryWriter: writes typed values to the persisted binary stream (cIGZPersistWriter and
// cIGZUnknown at +0). Vtable 0xe60fb0. RVAs are 1.18.0.187.
//
// Almost every typed write is forwarded to the current stream: the writer calls its own slot 29
// (GetCurrent, below), which returns the element at the back of the deque, and then calls the same
// slot on that element to get the stream object. The stream is then given the value through the
// matching cIGZOStream slot (4 SetSint8, 5 SetUint8, 6 SetSint16, 7 SetUint16, 8 SetSint32,
// 9 SetUint32, 12 SetFloat32, 13 SetFloat64, 14 SetRZCharStr, 15 SetGZStr, 17 SetVoid). Writer slots
// 4 and 6 are SetUint8, 14, 15 and 22 are SetVoid-style raw writes. The array forms loop over
// elements and repeat the GetCurrent call for each one (their result for a count of 0 is 0; the original leaves eax).
//
// The deque at +8 holds the write contexts, one per root being written; the writes go to the back one, whose own
// slot 29 answers with the stream, so nested writers delegate down the chain.
class cGZPersistBinaryWriter : public cIGZPersistWriter {
public:
    static constexpr uint32_t kVTable = 0xe60fb0; // the game's table (32 slots)
    static const void *OwnVTable();               // ours

    // Interface ids accepted by QueryInterface (0x9bfce0; compared directly). The last is the class's own id.
    static constexpr uint32_t kGZIID_cIGZUnknown = 0x00000001;
    static constexpr uint32_t kGZIID_cIGZPersistWriter = 0x1b0aab0e;
    static constexpr uint32_t kGZIID_cGZPersistBinaryWriter = 0xbb100367;

    cGZPersistBinaryWriter() : mRefCount(0), mGroup(0) {} // 0x9bfa10: no context, no group
    static cIGZPersistWriter *__cdecl Create(); // 0x9b3070: a new one, not counted (the COM director's class 0xbb100367)

    bool QueryInterface(uint32_t riid, void **ppvObj) override;  // slot 0, 0x9bfce0
    uint32_t AddRef() override { return ++mRefCount; }           // slot 1, shared 0x148fb0
    uint32_t Release() override;                                 // slot 2, shared 0x17dcb0: never hooked
    // Slot 3, 0x9c0d50 (ret 0xc): writes `root` to `stream` through a new write context pushed on the deque for the
    // duration; `context` may give a group face. Details in the .cpp.
    void WriteRoot(cIGZPersistResource2 *root, cIGZOStream *stream, cIGZUnknown *context) override;
    uint32_t SetUint8(uint8_t value) override;                   // slot 4; 0x9c0930 (stream slot 5)
    uint32_t SetSint8(int8_t value) override;                    // slot 5; 0x9c0c80 (stream slot 4)
    uint32_t SetByte(uint8_t value) override { return SetUint8(value); }  // slot 6, the body of slot 4
    uint32_t SetSint16(int16_t value) override;                  // slot 7; 0x9c0be0
    uint32_t SetUint16(uint16_t value) override;                 // slot 8; 0x9c0cb0
    uint32_t SetSint32(int32_t value) override;                  // slot 9; 0x9c0c30
    uint32_t SetUint32(uint32_t value) override;                 // slot 10; 0x9c0d00
    uint32_t SetFloat32(float value) override;                   // slot 11; 0x9c0980
    uint32_t SetFloat64(double value) override;                  // slot 12; 0x9c09f0
    uint32_t SetUint8Array(const uint8_t *data, uint32_t count) override;      // slot 13; 0x9c0940
    uint32_t SetBytesA(const void *data, uint32_t size) override { return SetVoid(data, size); } // slot 14
    uint32_t SetBytesB(const void *data, uint32_t size) override { return SetVoid(data, size); } // slot 15
    uint32_t SetSint16Array(const int16_t *data, uint32_t count) override;     // slot 16; 0x9c0bf0
    uint32_t SetUint16Array(const uint16_t *data, uint32_t count) override;    // slot 17; 0x9c0cc0
    uint32_t SetSint32Array(const int32_t *data, uint32_t count) override;     // slot 18; 0x9c0c40
    uint32_t SetUint32Array(const uint32_t *data, uint32_t count) override;    // slot 19; 0x9c0d10
    uint32_t SetFloat32Array(const float *data, uint32_t count) override;      // slot 20; 0x9c09a0
    uint32_t SetFloat64Array(const double *data, uint32_t count) override;     // slot 21; 0x9c0a10
    uint32_t SetVoid(const void *data, uint32_t size) override;  // slot 22; 0x9c0bd0 (stream slot 17)
    uint32_t WriteRZCharStr(const char *text) override;          // slot 23; 0x9c0c90 (stream slot 14)
    uint32_t WriteGZStr(const cIGZString *text) override;        // slot 24; 0x9c0ca0 (stream slot 15)
    void WriteSerialized(cIGZPersistSerializableReferent *object) override;     // slot 25; 0x9c0a60
    void WriteObjectRef(cIGZUnknown *object) override;           // slot 26; shared 0x9bf780: never hooked
    uint32_t WriteFlaggedObject(cIGZPersistSerializableReferent *object) override; // slot 27; 0x9c0ad0
    uint32_t WriteTypeInfo(const cPersistTypeInfo *info) override; // slot 28; 0x9c1230
    cIGZOStream *GetCurrent() override;                          // slot 29, 0x9bfc80
    virtual uint32_t GetGroup() { return mGroup; }               // slot 30, shared 0x147d00
    // Slot 31, 0x9bfc50: destroys the deque (releasing its elements).
    virtual ~cGZPersistBinaryWriter();

    using ElementRing = std::deque<cGZPersistBinaryReader::Ref>; // the game's std::deque of counted elements

    uint32_t mRefCount;     // +4
    ElementRing mElements;  // +8
    uint32_t mGroup;        // +0x1c: the context's group (its 0xad095a01 face), set by WriteRoot

private:
    cIGZPersistWriteContext *BackContext();
};

static_assert(offsetof(cGZPersistBinaryWriter, mRefCount) == 4, "cGZPersistBinaryWriter: refcount at +4");
static_assert(offsetof(cGZPersistBinaryWriter, mElements) == 8, "cGZPersistBinaryWriter: deque at +8");
static_assert(offsetof(cGZPersistBinaryWriter, mGroup) == 0x1c, "cGZPersistBinaryWriter: group at +0x1c");
static_assert(sizeof(cGZPersistBinaryWriter) == 0x20, "cGZPersistBinaryWriter: 0x20 bytes");
static_assert(sizeof(cGZPersistBinaryWriter::ElementRing) == 0x14, "cGZPersistBinaryWriter: deque = proxy, map, size, offset, count");

extern "C" const uint8_t ts2_cGZPersistBinaryWriter_vftable;
#pragma comment(linker, "/alternatename:_ts2_cGZPersistBinaryWriter_vftable=??_7cGZPersistBinaryWriter@@6B@")
inline const void *cGZPersistBinaryWriter::OwnVTable() { return &ts2_cGZPersistBinaryWriter_vftable; }
