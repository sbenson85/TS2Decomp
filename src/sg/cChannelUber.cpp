// The construction side of the nGZSceneDBAnim Uber channels (lane 261117s, row AN-2f; real C++ inheritance since
// lane 261214zf): the base constructor, the Q, XYZ and Attribute constructors, their pools (each class's operator new)
// and their factories. RVAs are 1.18.0.187.
//
// Each constructor's exception frame is written as a try / catch (...) that undoes what the image's unwind map undoes
// (the members' releases; for derived constructors the compiler automatically runs cChannelUber::~cChannelUber() on
// rethrow) and rethrows. What can throw is the channel type's Instance (operator new on first use) and the data's
// SetType (its operator new[]).
#include "sg/AnimChannels.h"

#include "rz/RZMemory.h"
#include "sg/cChannelData.h"
#include "sg/cChannelFunction.h"
#include "sg/cChannelType.h"

#include <cstring>

#pragma comment(linker, "/alternatename:_AN_cChannelUber_Constructor=??0cChannelUber@nGZSceneDBAnim@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cChannelUberQ_Constructor=??0cChannelUberQ@nGZSceneDBAnim@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cChannelUberXYZ_Constructor=??0cChannelUberXYZ@nGZSceneDBAnim@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cChannelUberAttribute_Constructor=??0cChannelUberAttribute@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {

namespace {

// Owned static accessors (bound once to avoid bare ts2_rva_* names in logic).
inline cChannelUberPool &ChannelUberQPool() { return ts2_rva_1064be8; }
inline cChannelUberPool &ChannelUberXYZPool() { return ts2_rva_1064ed8; }
inline cChannelUberPool &ChannelUberAttributePool() { return ts2_rva_10651c8; }

// The shared step of the base and the Q / XYZ constructors: a new cChannelData (from its pool) counted into `field`
// (smart-pointer assignment: AddRef the new face, store, Release the old one), then typed with the channel type
// singleton Type.
template <class Type> struct TypedDataBuilder {
    static void Build(void *&field)
    {
        cIChannelData *const data = new cChannelData;
        cIChannelData *const old = static_cast<cIChannelData *>(field); // the field holds a cIChannelData face
        if (data != old) {
            data->AddRef();
            field = data;
            if (old) old->Release();
        }
        data->SetType(Type::Instance()); // the field holds data now
    }
};

} // namespace

// A class's pool: the element size, block size, block list and free list. Same algorithm as cChannelData::PoolAlloc:
// pop the free list; when empty take a block of blockSize + 8 bytes from RZMemory::Malloc (not null-checked), link it
// into the block list and thread its elements, from block + 4, into the free list.
void *cChannelUber::PoolTake(cChannelUberPool &pool)
{
    uint8_t *item = static_cast<uint8_t *>(pool.freeList);
    if (!item) {
        void **const block = static_cast<void **>(RZMemory::Malloc(pool.blockSize + 8));
        block[0] = pool.blocks;
        uint8_t *const first = reinterpret_cast<uint8_t *>(block + 1);
        pool.blocks = block;
        const uint32_t count = pool.blockSize / pool.elementSize;
        uint8_t *const last = first + uint32_t((count - 1) * pool.elementSize);
        for (uint8_t *p = first; p < last; p += pool.elementSize) {
            void *next = p + pool.elementSize;
            std::memcpy(p, &next, sizeof(next));
        }
        void *nullNext = nullptr;
        std::memcpy(last, &nullNext, sizeof(nullNext));
        item = first;
    }
    void *nextFree = nullptr;
    std::memcpy(&nextFree, item, sizeof(nextFree));
    pool.freeList = nextFree;
    return item;
}

void cChannelUber::PushFreeList(cChannelUberPool &pool, void *object)
{
    if (object == nullptr) return;
    *static_cast<void **>(object) = pool.freeList;
    pool.freeList = object;
}

// 0xa26750: detaches the previous function's back-link, swaps the counted reference, and attaches the new back-link.
void cChannelUber::SetFunction(cIChannelFunction *function)
{
    if (ref14_) static_cast<cIChannelFunction *>(ref14_)->SetLink(nullptr);
    cIChannelFunction *const old = static_cast<cIChannelFunction *>(ref14_);
    if (function != old) {
        if (function) function->AddRef();
        ref14_ = function;
        if (old) old->Release();
    }
    if (function) function->SetLink(this);
}

void __fastcall cChannelUberAdapters::SetFunction(cChannelUber *self, void *, cIChannelFunction *function)
{
    [[msvc::forceinline_calls]] self->cChannelUber::SetFunction(function);
}

// ---- cChannelUber ----

// 0xa26250. The defaults (flagC_ 1, axis24_ 3, i94_ 1, i98_ 3, placement_.rotation.w / f9c_ / fa4_ 1.0, fa0_ -1.0, quatB0_ the
// identity, the rest 0), then the weight data. The keys at +0x34..+0x40 and +0x50..+0x5c are cleared only after the
// data is typed. A throw from the data step releases the counted members (only ref28_ can be set) and goes on.
cChannelUber::cChannelUber()
{
    refCount_ = 0;
    outlet_ = nullptr;
    flagC_ = 1;
    mode_ = 0;
    ref14_ = nullptr;
    target_ = nullptr;
    raw1c_ = nullptr;
    ref20_ = nullptr;
    axis24_ = 3;
    ref28_ = nullptr;
    ref2c_ = nullptr;
    flag30_ = 0;
    key44_ = 0;
    ref48_ = nullptr;
    ref4c_ = nullptr;
    key60_ = 0;
    ref64_ = nullptr;
    ref68_ = nullptr;
    placement_ = {{0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}};
    raw88_ = nullptr;
    flag8c_ = 0;
    index90_ = 0;
    i94_ = 1;
    i98_ = 3;
    f9c_ = 1.0f;
    fa0_ = -1.0f;
    fa4_ = 1.0f;
    rawA8_ = nullptr;
    flagAC_ = 0;
    flagAD_ = 0;
    quatB0_[0] = 0.0f;
    quatB0_[1] = 0.0f;
    quatB0_[2] = 0.0f;
    quatB0_[3] = 1.0f;
    refC0_ = nullptr;
    try {
        TypedDataBuilder<cChannelTypeF1>::Build(ref28_);
    } catch (...) {
        // The unwind map releases every counted member (+0xc0 down to +0x08); all but ref28_ are still null here.
        ReleaseFieldV(ref28_);
        throw;
    }
    for (int i = 0; i < 4; ++i) {
        sourceKey_[i] = 0;
        key50_[i] = 0;
    }
}

// ---- cChannelUberQ ----

// 0x9eed10. The base, the members (0 but for the identity quaternions at +0xc8 and +0xfc and the 1.0 words of the
// matrix-like block), then channelData_'s data typed cChannelTypeQ. A throw releases channelData_ (and the compiler unwinds the
// base destructor).
cChannelUberQ::cChannelUberQ()
{
    channelData_ = nullptr;
    quatC8_[0] = 0.0f; quatC8_[1] = 0.0f; quatC8_[2] = 0.0f; quatC8_[3] = 1.0f;
    for (float &a : angles_) a = 0.0f;
    trig_[0] = 0.0f; trig_[1] = 1.0f; // +0xe8
    trig_[2] = 0.0f; trig_[3] = 1.0f; // +0xf0
    trig_[4] = 0.0f; trig_[5] = 1.0f; // +0xf8
    quatFC_[0] = 0.0f; quatFC_[1] = 0.0f; quatFC_[2] = 0.0f; quatFC_[3] = 1.0f;
    for (float &w : block10c_) w = 0.0f;
    block10c_[4] = 1.0f;  // +0x11c
    block10c_[6] = 1.0f;  // +0x124
    block10c_[8] = 1.0f;  // +0x12c
    block10c_[12] = 1.0f; // +0x13c
    quat140_[0] = 0.0f; quat140_[1] = 0.0f; quat140_[2] = 0.0f; quat140_[3] = 1.0f;
    ref150_ = nullptr;
    i154_ = 0;
    for (float &a : newAngles_) a = 0.0f;
    try {
        TypedDataBuilder<cChannelTypeQ>::Build(channelData_);
    } catch (...) {
        ReleaseFieldV(channelData_);
        throw;
    }
}

// 0x9ef030.
void *__cdecl cChannelUberQ::PoolAlloc(uint32_t) { return PoolTake(ChannelUberQPool()); }
void cChannelUberQ::operator delete(void *block) { PoolFree(block); }

// 0x9efca0. Null when the pool gives none; a throwing constructor gives the block back to the pool.
cChannelUberQ *__cdecl cChannelUberQ::Create()
{
    return new cChannelUberQ();
}

// ---- cChannelUberXYZ ----

// 0x9efd50. The base, channelData_ and position_ cleared, then channelData_'s data typed cChannelTypeXYZ. A throw releases channelData_
// (and the compiler unwinds the base destructor).
cChannelUberXYZ::cChannelUberXYZ()
{
    channelData_ = nullptr;
    position_[0] = 0.0f;
    position_[1] = 0.0f;
    position_[2] = 0.0f;
    try {
        TypedDataBuilder<cChannelTypeXYZ>::Build(channelData_);
    } catch (...) {
        ReleaseFieldV(channelData_);
        throw;
    }
}

// 0x9efee0.
void *__cdecl cChannelUberXYZ::PoolAlloc(uint32_t) { return PoolTake(ChannelUberXYZPool()); }
void cChannelUberXYZ::operator delete(void *block) { PoolFree(block); }

// 0x9f07d0.
cChannelUberXYZ *__cdecl cChannelUberXYZ::Create()
{
    return new cChannelUberXYZ();
}

// ---- cChannelUberAttribute ----

// 0x9f0870. The base and the members cleared (count_, ref_, values_); nothing after the base can throw.
cChannelUberAttribute::cChannelUberAttribute()
{
    count_ = 0;
    ref_ = nullptr;
    for (float &value : values_) value = 0.0f;
}

// 0x9f0970.
void *__cdecl cChannelUberAttribute::PoolAlloc(uint32_t) { return PoolTake(ChannelUberAttributePool()); }
void cChannelUberAttribute::operator delete(void *block) { PoolFree(block); }

// 0x9f0c00.
cChannelUberAttribute *__cdecl cChannelUberAttribute::Create()
{
    return new cChannelUberAttribute();
}

} // namespace nGZSceneDBAnim
