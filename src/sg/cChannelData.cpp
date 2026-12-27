// nGZSceneDBAnim::cChannelData (lane 261117o, row AN-2b; real C++ since lane 261211d). Layout, interfaces and RVAs:
// src/sg/cChannelData.h.
#include "sg/cChannelData.h"

#include "ifaces/cIGZPersistReader.h"
#include "ifaces/cIGZPersistWriter.h"
#include "rz/RZMemory.h"
#include "sg/cIKStrategyCommon.h"    // At, the cIGZUnknown and persist iids
#include "sg/cObjectGraphNodeImpl.h" // NewTypeName

#include <cstring>

// The constructor's hook target (cChannelData.h).
#pragma comment(linker, "/alternatename:_AN_cChannelData_Constructor=??0cChannelData@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {

using ikstrategy::At;
using ikstrategy::kIidSerializable2;
using ikstrategy::kIidUnknown;

static_assert(sizeof(cChannelData) == cChannelData::kSize);

// ---- life ----

// 0x9e0a80: the count, type and values cleared, the flag set (the compiler writes the vbptrs, the vtordisps and the
// tables).
cChannelData::cChannelData() = default;

// 0x9e0b10: the values freed (delete[]) and cleared, then the type released (the member's destructor).
cChannelData::~cChannelData()
{
    delete[] mValues;
    mValues = nullptr;
}

// 0x9e0bb0: pops the free list; when it is empty, first takes a new block from RZMemory::Malloc (block size + 8 bytes),
// links it into the block list (its first word) and threads its elements, from block + 4, into the free list.
// ORIGINAL-BUG: RZMemory::Malloc's result is not checked; on failure the block link is written through null.
void *__cdecl cChannelData::PoolAlloc(uint32_t)
{
    cChannelDataPool &pool = ts2_rva_10632a8;
    auto *item = static_cast<uint8_t *>(pool.freeList);
    if (!item) {
        const uint32_t elementSize = pool.elementSize;
        void **const block = static_cast<void **>(RZMemory::Malloc(pool.blockSize + 8));
        block[0] = pool.blocks;
        pool.blocks = block;
        auto *const first = reinterpret_cast<uint8_t *>(block + 1);
        const uint32_t count = pool.blockSize / elementSize;
        // With a count of 0 this is first - elementSize, as in the original (it is never so).
        uint8_t *const last = first + static_cast<uint32_t>((count - 1) * elementSize);
        for (uint8_t *p = first; p < last; p += elementSize)
            *static_cast<void **>(static_cast<void *>(p)) = p + elementSize;
        *static_cast<void **>(static_cast<void *>(last)) = nullptr;
        item = first;
    }
    pool.freeList = *static_cast<void **>(static_cast<void *>(item)); // a free element's first word links the next
    return item;
}

// 0x9e0c30: the block pushed on the free list.
void __cdecl cChannelData::PoolFree(void *block)
{
    if (!block) return;
    void *&freeList = ts2_rva_10632a8.freeList;
    *static_cast<void **>(block) = freeList;
    freeList = block;
}

// 0x9e0cb0: a new pooled object as its cIGZUnknown, uncounted.
cIGZUnknown *__cdecl cChannelData::Create()
{
    return static_cast<cIGZUnknown *>(new cChannelData);
}

// 0x9e0d20.
uint32_t __cdecl cChannelData::ClassId()
{
    return kClassId;
}

// ---- cIGZUnknown ----

// 0x9e0db0 (ret 8). cIGZUnknown (1) and cIGZPersistSerializable2 answer the persist face, cIChannelData its face; each
// counted through the cIGZUnknown. Any other iid, or no out pointer: false. The image also answers null for an object
// at 0; a C++ `this` is never null, so ours has no such branch.
bool cChannelData::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    switch (riid) {
    case kIidUnknown:
    case kIidSerializable2: *ppv = static_cast<cIGZPersistSerializable2 *>(this); break;
    case cIChannelData::kIid: *ppv = static_cast<cIChannelData *>(this); break;
    default: return false;
    }
    static_cast<cIGZUnknown *>(this)->AddRef();
    return true;
}

// 0x9e0c84 and 0x9e0ef2 (folded): the count up; the count down, the object deleting itself (to the pool) at 0.
uint32_t cChannelData::AddRef()
{
    return ++mRefCount;
}
uint32_t cChannelData::Release()
{
    const uint32_t left = --mRefCount;
    if (left) return left;
    delete this;
    return 0;
}

// ---- cIGZPersistSerializable2 ----

// 0x9e0e20: the type record, the channel type (an object of cIChannelType's iid) handed to SetType, the count and that
// many floats into the new buffer, then the flag. The type is released, then the record's name (on unwind too); the
// answer is the last of those counts (0 with neither).
uint32_t cChannelData::ReadRecord(ifaces::cIGZPersistReader *reader)
{
    cPersistTypeInfo info;
    reader->ReadTypeInfo(&info);
    void *type = nullptr; // the reader may store its reference and then throw: the unwind still releases it
    try {
        reader->ReadObject(cIChannelType::kIid, &type);
        SetType(static_cast<cIChannelType *>(type));
        const uint32_t count = reader->GetUint32();
        // ORIGINAL-BUG: the stream's count is not checked against the type's: a larger one overruns the buffer.
        reader->GetFloat32Array(GetValues(), count);
        mFlag = reader->GetUint32() != 0;
    } catch (...) {
        if (type) static_cast<cIChannelType *>(type)->Release();
        if (info.mName) info.mName->Release();
        throw;
    }
    const uint32_t left = type ? static_cast<cIChannelType *>(type)->Release() : 0;
    return info.mName ? info.mName->Release() : left;
}
void cChannelData::Read(ifaces::cIGZPersistReader *reader)
{
    ReadRecord(reader);
}

// 0x9e0fb0 (hidden out): {"cChannelData" (a new counted name), the class id, version 3}.
cPersistTypeInfo cChannelData::GetTypeInfo()
{
    cPersistTypeInfo info;
    info.mName = nGZSceneGraph::NewTypeName("cChannelData");
    info.mTypeId = kClassId;
    info.mVersion = kVersion;
    return info;
}

// 0x9e1060: the type record (its name released after), then the channel type as an object (its cIGZUnknown, or null),
// the type's count, the values (that many floats) and the flag as a word.
uint32_t cChannelData::WriteRecord(ifaces::cIGZPersistWriter *writer)
{
    WriteNamedRecord(writer, cChannelData::GetTypeInfo());
    writer->WriteSerialized(static_cast<cIGZUnknown *>(GetType()));
    writer->SetUint32(GetType()->Count());
    const uint32_t count = GetType()->Count(); // asked again, as the image does (a test's type logs each call)
    writer->SetFloat32Array(const_cast<float *>(GetSource()), count);
    return writer->SetUint32(mFlag);
}
void cChannelData::Write(ifaces::cIGZPersistWriter *writer)
{
    WriteRecord(writer);
}

// ---- cIChannelData ----

// 0x9e0d30: the type counted in (the old one released), then a zeroed buffer of its Count floats, returned. A null type
// crashes (its Count is asked).
float *cChannelData::SetType(cIChannelType *type)
{
    mType.Assign(type);
    // ORIGINAL-BUG: the old buffer is not freed (it leaks when a channel's type is set twice).
    mValues = new float[type->Count()];
    std::memset(mValues, 0, type->ByteSize());
    return mValues;
}

// 0x9d8f1a (folded): the buffer.
float *cChannelData::GetValues()
{
    return mValues;
}

// 0x9e0f50.
void cChannelData::SetValue(float value, uint32_t index)
{
    mValues[index] = value;
}

// 0x9e0f70: the type's ByteSize bytes copied from `values`; the buffer returned.
float *cChannelData::SetValues(const float *values)
{
    std::memcpy(mValues, values, GetType()->ByteSize());
    return mValues;
}

// 0x9e0f19 (folded).
void cChannelData::SetFlag(uint8_t flag)
{
    mFlag = flag;
}

// 0x9d8e18 (folded): the type, uncounted.
cIChannelType *cChannelData::GetType()
{
    return mType.Get();
}

// 0x9e0ca0 (after its vtordisp thunk 0x9e0c98).
float cChannelData::GetValue(uint32_t index)
{
    return mValues[index];
}

// 0x9d8f1a (folded): the buffer.
const float *cChannelData::GetSource()
{
    return mValues;
}

// 0x9d686e (folded).
uint8_t cChannelData::GetFlag()
{
    return mFlag;
}

// ---- cChannelUberAttribute's data ----

// 0x9f0ca0.
void cChannelAttributeData::MakeData(int32_t count)
{
    count_ = count;
    cIChannelData *const data = new cChannelData;
    cIChannelData *const old = static_cast<cIChannelData *>(ref_);
    if (data != old) {
        data->AddRef();
        ref_ = data;
        if (old) old->Release();
    }
    cIChannelType *type;
    switch (count) {
    case 1: type = cChannelTypeF1::Instance(); break;
    case 2: type = cChannelTypeF2::Instance(); break;
    case 3: type = cChannelTypeF3::Instance(); break;
    case 4: type = cChannelTypeF4::Instance(); break;
    default: return;
    }
    data->SetType(type); // ref_ holds data now
}

// ---- the hooks' adapters ----

namespace {
cChannelData *FromPersist(void *face)
{
    return At<cChannelData>(face, -cChannelData::kPersistFaceOffset);
}
cChannelData *FromData(void *face)
{
    return At<cChannelData>(face, -cChannelData::kDataFaceOffset);
}
} // namespace

using A = cChannelDataAdapters;
using C = cChannelData;

void __fastcall A::Destruct(void *self, void *)
{
    [[msvc::forceinline_calls]] static_cast<C *>(self)->C::~cChannelData();
}
// 0x9e0c50: the destructor, then flag 1 gives the block back to the pool. With flag 4 too the image calls a sized
// global delete that does nothing (0x140fe0 is a bare ret).
void *__fastcall A::DeletingDestructor(void *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] static_cast<C *>(self)->C::~cChannelData();
    if ((flags & 1) && !(flags & 4)) C::PoolFree(self);
    return self;
}
bool __fastcall A::QueryInterface(void *persist, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return FromPersist(persist)->C::QueryInterface(riid, ppv);
}
uint32_t __fastcall A::Read(void *persist, void *, ifaces::cIGZPersistReader *reader)
{
    [[msvc::forceinline_calls]] return FromPersist(persist)->C::ReadRecord(reader);
}
cPersistTypeInfo *__fastcall A::GetTypeInfo(void *persist, void *, cPersistTypeInfo *out)
{
    [[msvc::forceinline_calls]] *out = FromPersist(persist)->C::GetTypeInfo();
    return out;
}
uint32_t __fastcall A::Write(void *persist, void *, ifaces::cIGZPersistWriter *writer)
{
    [[msvc::forceinline_calls]] return FromPersist(persist)->C::WriteRecord(writer);
}
float *__fastcall A::SetType(void *data, void *, cIChannelType *type)
{
    [[msvc::forceinline_calls]] return FromData(data)->C::SetType(type);
}
void __fastcall A::SetValue(void *data, void *, float value, uint32_t index)
{
    [[msvc::forceinline_calls]] FromData(data)->C::SetValue(value, index);
}
float *__fastcall A::SetValues(void *data, void *, const float *values)
{
    [[msvc::forceinline_calls]] return FromData(data)->C::SetValues(values);
}
float __fastcall A::GetValue(void *data, void *, uint32_t index)
{
    [[msvc::forceinline_calls]] return FromData(data)->C::GetValue(index);
}

} // namespace nGZSceneDBAnim
