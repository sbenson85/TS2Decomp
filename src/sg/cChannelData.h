#pragma once
#include "game/owned.h"
#include "sg/AnimChannels.h"     // cChannelUberAttribute (MakeData's channel)
#include "sg/SGNodeInterfaces.h" // cPersistTypeInfo
#include "sg/cChannelType.h"     // cIChannelType
#include "sg/cGeometryBuilder.h" // cIGZPersistSerializable2
#include "ts/CountedRef.h"

#include <cstddef>
#include <cstdint>

// nGZSceneDBAnim::cChannelData (lane 261117o, row AN-2b; real C++ inheritance since lane 261211d): a channel's float
// values, as many as its channel type (sg/cChannelType.h) says, in a buffer from operator new[]. The objects come from
// the class's own fixed-size pool (0x9e0bb0 / 0x9e0c30), not the heap. RVAs are 1.18.0.187.
//
// The RTTI's bases: cChannelData on virtual cIChannelData, on virtual cIGZPersistSerializable2. MSVC 14.40 lays it out
// as the game's compiler did (0x2c bytes; tests/anim_channels_data.cpp checks the constructor's words):
//   +0x00 primary vtable (1 slot: the deleting destructor)
//   +0x04 vbptr: word 1 the persist face, word 2 the data face
//   +0x08 reference count        +0x0c the channel type (counted)
//   +0x10 the values             +0x14 the flag (1 after construction; Read and Write carry it)
//   +0x18 vtordisp, +0x1c the cIGZPersistSerializable2 face (QI, AddRef, Release, Read, GetTypeInfo, Write)
//   +0x20 vtordisp, +0x24 the cIChannelData face (9 slots), +0x28 its vbptr
//
// Every face slot is a vtordisp thunk `sub ecx, [ecx - 4]; jmp body` (the image's), so a hooked body's `this` is where
// the face sits: the hook rows take the adapters below. Not hooked (bodies the image folds with other classes'): AddRef
// 0x9e0c84 and Release 0x9e0ef2 (with cEventKeyList), SetFlag 0x9e0f19 (four classes), and data-face slots 1 and 7
// (0x9d8f1a), 5 (0x9d8e18) and 8 (0x9d686e).
namespace nGZSceneDBAnim {

// A channel's values (cIChannelData::vftable 0xe62cb8; slot order = declaration order).
class cIChannelData : public virtual cIGZPersistSerializable2 {
public:
    static constexpr uint32_t kIid = 0xbb017251;
    virtual float *SetType(cIChannelType *type) = 0;          // 0: the type, and a zeroed buffer for it (returned)
    virtual float *GetValues() = 0;                           // 1: the buffer, to write into
    virtual void SetValue(float value, uint32_t index) = 0;   // 2 (eax-ignored: no caller reads it)
    virtual float *SetValues(const float *values) = 0;        // 3: the type's ByteSize copied in (the buffer returned)
    virtual void SetFlag(uint8_t flag) = 0;                   // 4
    virtual cIChannelType *GetType() = 0;                     // 5 (uncounted)
    virtual float GetValue(uint32_t index) = 0;               // 6
    virtual const float *GetSource() = 0;                     // 7: the buffer, to read from
    virtual uint8_t GetFlag() = 0;                            // 8
};

class cChannelData : public virtual cIChannelData {
public:
    static constexpr uint32_t kSize = 0x2c;
    static constexpr uint32_t kClassId = 0x3b071a5b;
    static constexpr uint32_t kVersion = 3;
    static constexpr ptrdiff_t kPersistFaceOffset = 0x1c, kDataFaceOffset = 0x24;

    cChannelData();            // 0x9e0a80 (ret 4, the most-derived flag)
    virtual ~cChannelData();   // 0x9e0b10; primary slot 0 the deleting destructor (0x9e0c50)

    // The class's pool: a free list threaded through blocks from RZMemory::Malloc, never given back.
    static void *__cdecl PoolAlloc(uint32_t size); // 0x9e0bb0 (the size is not read)
    static void __cdecl PoolFree(void *block);     // 0x9e0c30 (null ignored)
    // An empty pool grows by an unchecked RZMemory::Malloc (ORIGINAL-BUG in PoolAlloc), so the result is a live element
    // or a crash, never null: the original's null checks after it are dead.
    static void *operator new(size_t size) { return PoolAlloc(static_cast<uint32_t>(size)); }
    static void operator delete(void *block) { PoolFree(block); }

    static cIGZUnknown *__cdecl Create(); // 0x9e0cb0: a new pooled object as its cIGZUnknown (uncounted)
    static uint32_t __cdecl ClassId();    // 0x9e0d20

    // cIGZUnknown.
    bool QueryInterface(uint32_t riid, void **ppv) override;
    uint32_t AddRef() override;
    uint32_t Release() override;

    // cIGZPersistSerializable2.
    void Read(ifaces::cIGZPersistReader *reader) override;
    // Read's body: the record, the type, the count, the values and the flag; the last release's count.
    uint32_t ReadRecord(ifaces::cIGZPersistReader *reader);
    cPersistTypeInfo GetTypeInfo() override;
    void Write(ifaces::cIGZPersistWriter *writer) override;
    // Write's body: the record, the type, the count, the values and the flag; the last write's answer.
    uint32_t WriteRecord(ifaces::cIGZPersistWriter *writer);

    // cIChannelData.
    float *SetType(cIChannelType *type) override;
    float *GetValues() override;
    void SetValue(float value, uint32_t index) override;
    float *SetValues(const float *values) override;
    void SetFlag(uint8_t flag) override;
    cIChannelType *GetType() override;
    float GetValue(uint32_t index) override;
    const float *GetSource() override;
    uint8_t GetFlag() override;

private:
    uint32_t mRefCount = 0;            // +0x08
    fx::CountedRef<cIChannelType> mType; // +0x0c
    float *mValues = nullptr;          // +0x10
    uint8_t mFlag = 1;                 // +0x14
};

// The pool's .data words (0x10632a8): the element size and the block size (the block holds blockSize / elementSize
// elements after a link word), the list of blocks and the free list (each free element's first word links to the
// next). The image's .data starts the sizes at one element's size and 0x1600.
struct cChannelDataPool {
    uint32_t elementSize = cChannelData::kSize;
    uint32_t blockSize = 0x1600;
    void *blocks = nullptr;
    void *freeList = nullptr;
};

// The hook rows' entry points: `this` as the image passes it (the object for the destructors, the face for the face
// slots), in ecx (__fastcall, edx unused).
struct cChannelDataAdapters {
    static void __fastcall Destruct(void *self, void *);
    static void *__fastcall DeletingDestructor(void *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(void *persist, void *, uint32_t riid, void **ppv);
    static uint32_t __fastcall Read(void *persist, void *, ifaces::cIGZPersistReader *reader);
    static cPersistTypeInfo *__fastcall GetTypeInfo(void *persist, void *, cPersistTypeInfo *out);
    static uint32_t __fastcall Write(void *persist, void *, ifaces::cIGZPersistWriter *writer);
    static float *__fastcall SetType(void *data, void *, cIChannelType *type);
    static void __fastcall SetValue(void *data, void *, float value, uint32_t index); // eax-ignored: no caller reads it
    static float *__fastcall SetValues(void *data, void *, const float *values);
    static float __fastcall GetValue(void *data, void *, uint32_t index);
};

// Our compiler's constructor (thiscall, the most-derived flag on the stack), named for the hook row.
extern "C" const uint8_t AN_cChannelData_Constructor;

// 0x9f0ca0 (__thiscall, ret 4) on a cChannelUberAttribute (sg/AnimChannels.h): stores the component count (+0xc4),
// gives the channel a new cChannelData (its data face, counted, in +0xc8) and sets the data's type to the
// cChannelTypeF<count> singleton (count 1-4; another count leaves the data without a type).
class cChannelAttributeData : public cChannelUberAttribute {
public:
    void MakeData(int32_t count);
};

} // namespace nGZSceneDBAnim

TS2_OWNED_STATIC(nGZSceneDBAnim::cChannelDataPool, 10632a8); // cChannelData's fixed-size pool
