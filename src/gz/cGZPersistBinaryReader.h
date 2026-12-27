#pragma once
#include <cstddef>
#include <cstdint>
#include <deque>
#include <vector>

#include "gz/cIGZPersistReader.h"

class cIGZPersistDBSerialRecord;

// cGZPersistBinaryReader: reads typed values from a persisted binary stream, used when loading
// resources. Primary vtable 0xe60f34 (cIGZPersistReader and cIGZUnknown at +0). RVAs are 1.18.0.187.
//
// Layout, from the constructor (RVA 0x9bf9a0), the deleting destructor (0x9bfc20, size 0x28) and the
// methods below:
//   +0x00 vtable
//   +0x04 reference count (AddRef at slot 1 increments it)
//   +0x08 ring sub-object: owns an 8-byte sentinel node (the constructor allocates it), and holds a
//         circular buffer of entry pointers. Its destructor (0x9bfa70) frees the entries and the buffer.
//   +0x0c   buffer: Entry * [capacity]         (sub-object +4)
//   +0x10   capacity, a power of two               (sub-object +8)
//   +0x14   head index                              (sub-object +0xc)
//   +0x18   count of live entries                   (sub-object +0x10)
//   +0x1c cIGZIStream *: the stream every read goes through (set by the creator; zero after construction)
//   +0x20 cIGZPersistReader *: optional delegate for the array readers (zero after construction)
//   +0x24 the group ReadRoot looks dependent resources up in first (zeroed by the constructor)
// +0x08..+0x1b is MSVC 14.40's std::deque of 32-byte entries (EntryRing below; the deque keeps a proxy in every
// build).
//
// The scalar reads go straight to the stream; the array reads (slots 16..21) forward to the stream's serial record
// face (the delegate) when it has one.
class cGZPersistBinaryReader : public cIGZPersistReader {
public:
    static constexpr uint32_t kVTable = 0xe60f34; // the game's table (30 slots)
    static const void *OwnVTable();               // ours: the word the constructor stores

    static cIGZPersistReader *__cdecl Create(); // 0x9b3030: a new one, not counted (the COM director's class 0x5b101e6b)

    // 0x9bf9a0: a zero count, an empty ring (its proxy node allocated) and no stream, delegate or group. The creator
    // AddRefs.
    cGZPersistBinaryReader();

    // Interface ids QueryInterface accepts (compared directly, no subtraction).
    static constexpr uint32_t kIdFirst = 1;
    static constexpr uint32_t kIdSecond = 0xfb0c4344;

    // A counted reference (slot 1 AddRef, slot 2 Release, null allowed), the element type of the ring entries' vectors
    // and of their stream / record fields. Copying stores, then AddRefs; there is no move, so the vectors' growth copies
    // and releases the old elements, as the game's (0x9bef30 / 0x9bf850) do.
    class Ref {
    public:
        Ref() = default;
        explicit Ref(void *object) : mObject(object) { Hold(mObject); }
        Ref(const Ref &other) : mObject(other.mObject) { Hold(mObject); }
        Ref &operator=(const Ref &) = delete;
        ~Ref() noexcept(false) { Drop(mObject); }
        void *Get() const { return mObject; }
        void **Out() { return &mObject; }
        // Clears the field, then releases the old object (the order the game's inlined reset uses).
        void Reset()
        {
            void *old = mObject;
            if (old == nullptr) return;
            mObject = nullptr;
            Drop(old);
        }

    private:
        static void Hold(void *object);
        static void Drop(void *object);
        void *mObject = nullptr;
    };

    // One element of the ring (32 bytes): what ReadRoot pushes for the stream it reads from. GetObjectRef indexes the
    // two vectors (its first flag picks the resources).
    struct Entry {
        std::vector<Ref> mResources; // +0: the dependent resources, in the order the stream lists them (null if not found)
        std::vector<Ref> mObjects;   // +0xc: the root, then the objects the stream lists (created by class id)
        Ref mStream;                 // +0x18: the stream (cIGZIStream)
        Ref mRecord;                 // +0x1c: the stream's serial record face (QueryInterface 0xc56b8f08), or null
        explicit Entry(const Ref &stream) : mStream(stream) {}
    };
    using EntryRing = std::deque<Entry>; // at +8: the game's std::deque<Blob4<32>> (proxy, map, map size, offset, size)

    static constexpr uint32_t kGroupContextIid = 0xad095a01;  // the context's group face (slots 4 remap, 5 get, 6 set)
    static constexpr uint32_t kSerialRecordIid = 0xc56b8f08;  // the stream's serial record face (the delegate)
    static constexpr uint32_t kResourceIid = 0x9b11bf70;      // asked of the resource manager for each dependent resource
    static constexpr uint32_t kSerializableIid = 0xbb11a53e;  // the listed objects (CreateInstance)
    static constexpr uint32_t kReadObjectIid = 0x5b0aaa74;    // ReadObject's CreateInstance
    static constexpr uint32_t kFallbackGroup = 0x1c0532fa;    // the last group a dependent resource is looked up in

    bool QueryInterface(uint32_t id, void **out) override;     // slot 0, 0x9bfcb0
    uint32_t AddRef() override { return ++mRefCount; }         // slot 1, shared 0x148fb0
    uint32_t Release() override;                               // slot 2, shared_vf_178b40: never hooked
    // Slot 3, 0x9bfd10 (ret 0xc): reads `root` and the objects it refers to from `stream`; `context` may give a group
    // face. Details in the .cpp.
    void ReadRoot(cIGZPersistResource2 *root, cIGZIStream *stream, cIGZUnknown *context) override;
    bool GetBool() override;                                   // slot 4, 0x9c0510: stream Uint8, normalised
    int8_t GetSint8() override;                                // slot 5, 0x9c0800
    uint8_t GetUint8() override;                               // slot 6, 0x9c0900
    int16_t GetSint16() override;                              // slot 7, 0x9c0740
    uint16_t GetUint16() override;                             // slot 8, 0x9c0840
    int32_t GetSint32() override;                              // slot 9, 0x9c07a0
    uint32_t GetUint32() override;                             // slot 10, 0x9c08a0
    float GetFloat32() override;                               // slot 11, 0x9c0570
    double GetFloat64() override;                              // slot 12, 0x9c05d0
    void GetBoolArray(bool *dst, uint32_t count) override;     // slot 13, 0x9c0530: no delegate
    bool GetBytes(void *dst, uint32_t size) override { return GetVoid(dst, size); } // slot 14, the same body as 15
    bool GetVoid(void *dst, uint32_t size) override;           // slot 15, 0x9c0820
    void GetSint16Array(int16_t *dst, uint32_t count) override;   // slot 16, 0x9c0760
    void GetUint16Array(uint16_t *dst, uint32_t count) override;  // slot 17, 0x9c0860
    void GetSint32Array(int32_t *dst, uint32_t count) override;   // slot 18, 0x9c07c0
    void GetUint32Array(uint32_t *dst, uint32_t count) override;  // slot 19, 0x9c08c0
    void GetFloat32Array(float *dst, uint32_t count) override;    // slot 20, 0x9c0590
    void GetFloat64Array(double *dst, uint32_t count) override;   // slot 21, 0x9c05f0
    bool GetGZStr(cIGZString *text) override;                  // slot 22, 0x9c0830
    bool Skip(uint32_t count) override;                        // slot 23, 0x9c0920
    // Slot 24, 0x9c0630 (ret 8): reads a class id; 0 gives *out = null (and returns 1), else the framework creates the
    // object (iid 0x5b0aaa74), it reads itself with this, answers QueryInterface(iid, out) and is released (the result
    // is the Release's count).
    uint32_t ReadObject(uint32_t iid, void **out) override;
    bool GetObjectRef(uint32_t iid, void **out) override;      // slot 25, 0x9c06b0: ring lookup, then QueryInterface
    // Slot 26, 0x9c0490 (ret 4): a new empty cRZString as the name (the field is overwritten without a release), the
    // stream's string read into it, then the type id and version. Returns `info`.
    cPersistTypeInfo *ReadTypeInfo(cPersistTypeInfo *info) override;
    cIGZIStream *GetStream() override { return mStream; }      // slot 27, shared 0x147d00
    uint32_t GetGroup() override { return mGroup; }            // slot 28, shared 0x15e970
    // Slot 29, 0x9bfc20: destroys the ring (its entries and blocks, the map and the proxy).
    virtual ~cGZPersistBinaryReader();

    uint32_t mRefCount;                       // +4
    EntryRing mEntries;                       // +8
    cIGZIStream *mStream;                     // +0x1c: set by ReadRoot or the creator
    cIGZPersistDBSerialRecord *mDelegate;     // +0x20: the stream's serial record face, or null
    uint32_t mGroup;                          // +0x24: the group ReadRoot looks dependent resources up in first (0 = none)
};
static_assert(sizeof(cGZPersistBinaryReader::Entry) == 0x20, "cGZPersistBinaryReader: ring entry 32 bytes");
static_assert(sizeof(cGZPersistBinaryReader::EntryRing) == 0x14, "cGZPersistBinaryReader: ring = proxy, map, size, offset, count");
static_assert(offsetof(cGZPersistBinaryReader, mRefCount) == 4, "cGZPersistBinaryReader: refcount at +4");
static_assert(offsetof(cGZPersistBinaryReader, mEntries) == 8, "cGZPersistBinaryReader: ring at +8");
static_assert(offsetof(cGZPersistBinaryReader, mStream) == 0x1c, "cGZPersistBinaryReader: stream at +0x1c");
static_assert(offsetof(cGZPersistBinaryReader, mDelegate) == 0x20, "cGZPersistBinaryReader: delegate at +0x20");
static_assert(offsetof(cGZPersistBinaryReader, mGroup) == 0x24, "cGZPersistBinaryReader: group at +0x24");
static_assert(sizeof(cGZPersistBinaryReader) == 0x28, "cGZPersistBinaryReader: size 0x28");

extern "C" const uint8_t ts2_cGZPersistBinaryReader_vftable;
#pragma comment(linker, "/alternatename:_ts2_cGZPersistBinaryReader_vftable=??_7cGZPersistBinaryReader@@6B@")
inline const void *cGZPersistBinaryReader::OwnVTable() { return &ts2_cGZPersistBinaryReader_vftable; }
