// nGZSceneDBAnim::cAnimResourceConst's life cycle (lane 261120a, row AN-5a): constructor, destructor, deleting
// destructor, factory, QueryInterface, the type-info record, and Unload (face slot 63); real C++ inheritance since lane
// 261122m. RVAs are 1.18.0.187.
#include "sg/cAnimResourceConst.h"

#include "gz/cIGZUnknown.h"
#include "rz/cRZString.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/cSGResource.h"

#include <cstring>
#include <new>

// The constructor's hook target (AN_cAnimResourceConst_Constructor, cAnimResourceConst.h).
#pragma comment(linker, "/alternatename:_AN_cAnimResourceConst_Constructor=??0cAnimResourceConst@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {

namespace {

constexpr uint32_t kTypeInfoVersion = 7;            // GetTypeInfo's version without an image
constexpr uint32_t kTypeNameSize = 0x20;            // a cRZString
constexpr char kTypeName[] = "cAnimResourceConst";  // 0xe665f0

constexpr uint32_t kChainStride = 0x46;       // an IK chain (cIKChainConstProxy) in the image
constexpr uint32_t kChainObjectOffset = 0x16; // the chain's counted object (unaligned)

// An object held through its virtual base (vbptr at +4, word 1): that base, its AddRef, its Release.
cIGZUnknown *VirtualBaseOf(void *counted)
{
    uint8_t *const p = static_cast<uint8_t *>(counted);
    const int32_t *table;
    std::memcpy(&table, p + 4, 4);
    return reinterpret_cast<cIGZUnknown *>(p + 4 + table[1]);
}
void AddRefThroughVirtualBase(void *counted) { VirtualBaseOf(counted)->AddRef(); }
void ReleaseThroughVirtualBase(void *counted) { VirtualBaseOf(counted)->Release(); }

// Each target record's IK chain objects released (through their virtual base) and cleared: the records counted from
// the header's word +2 and the records base re-read each round, each record's chains read once and its chain count
// re-read each round, as the destructor and Unload both do.
void ReleaseChainObjects(image::Header *const *header, image::ChannelRecord *const *records)
{
    for (int32_t i = 0; i < static_cast<int32_t>((*header)->channelCount); ++i) {
        image::ChannelRecord *const record = *records + i;
        uint8_t *slot = record->chains + kChainObjectOffset;
        for (int32_t j = 0; j < static_cast<int32_t>(record->chainCount); ++j, slot += kChainStride) {
            void *object;
            std::memcpy(&object, slot, 4);
            if (object) {
                ReleaseThroughVirtualBase(object);
                std::memset(slot, 0, 4);
            }
        }
    }
}

} // namespace

// 0xa10b10 (ret 4): cSGResource's part, then the fields cleared (the vbptrs, vtables and vtordisp the compiler's; the
// image's constructor also stores cIAnimResource's and cIAnimResourceConst's own vtables on the way, each overwritten
// before it returns).
cAnimResourceConst::cAnimResourceConst() = default;

// 0xa10bf0: the held object released (cleared first); the chain objects released; the image freed; the held object
// released again if its release put one back; then cSGResource's destructor (the compiler's).
cAnimResourceConst::~cAnimResourceConst()
{
    if (void *const held = mHeld) {
        mHeld = nullptr;
        ReleaseThroughVirtualBase(held);
    }
    mPreviousLink = nullptr;
    if (mHeader) ReleaseChainObjects(&mHeader, &mRecords);
    if (mBlock) {
        delete[] mBlock;
        mBlock = nullptr;
    }
    // The held-reference member's own destructor: it releases without clearing.
    if (mHeld) ReleaseThroughVirtualBase(mHeld);
}

// 0xa111c0 (cdecl): a new object; its virtual base found through the face's vbptr (+0x30), or null when the
// allocation gives none. The block is freed if the constructor throws.
void *cAnimResourceConst::Create()
{
    void *const block = ::operator new(kSize);
    if (!block) return nullptr;
    cAnimResourceConst *object;
    try {
        object = ::new (block) cAnimResourceConst;
    } catch (...) {
        ::operator delete(block);
        throw;
    }
    cIAnimResourceConst *const face = object;
    return static_cast<nGZSceneGraph::cISGResource *>(face);
}

// 0xa165b0 (primary slot 0, ret 8): false without `out`; the virtual base for cIGZPersistSerializable2, the face for
// cIAnimResourceConst / cIAnimResource (AddRef'd through the virtual base); other iids go to cSGResource's.
bool cAnimResourceConst::QueryInterface(uint32_t iid, void **out)
{
    if (out == nullptr) return false;
    if (iid == kSerializableIid) {
        *out = static_cast<nGZSceneGraph::cISGResource *>(this);
    } else if (iid == kIid || iid == kResourceIid) {
        *out = static_cast<cIAnimResourceConst *>(this);
    } else {
        return cSGResource::QueryInterface(iid, out);
    }
    static_cast<nGZSceneGraph::cISGResource *>(this)->AddRef();
    return true;
}

// 0xa177a0 (this = object + 0x58, ret 4): a new cRZString "cAnimResourceConst" (its block freed if the constructor
// throws), AddRef'd into the record; the version the image's header byte +7, or 7 without an image; the ANIM type id.
cPersistTypeInfo cAnimResourceConst::GetTypeInfo()
{
    const bool hasImage = mHeader != nullptr;
    void *const block = ::operator new(kTypeNameSize);
    ::cRZString *name = nullptr;
    if (block) {
        try {
            name = static_cast<::cRZString *>(block)->Construct(kTypeName);
        } catch (...) {
            ::operator delete(block, kTypeNameSize); // the original's unwind frees it sized
            throw;
        }
    }
    cPersistTypeInfo info;
    const uint32_t version = hasImage ? mHeader->version : kTypeInfoVersion;
    info.mName = reinterpret_cast<cIGZUnknown *>(name);
    if (name) info.mName->AddRef();
    info.mVersion = version;
    info.mTypeId = kTypeId;
    return info;
}

// Face slot 29, 0x9dc390 (the image folds it with cChannelTypeF's SetStrategy, so it is not hooked; ours is reached
// through our tables): a different object counted through its virtual base, stored, and the old one released the same
// way (nothing for the same).
void cAnimResourceConst::SetHeld(void *object)
{
    if (object == mHeld) return;
    if (object) AddRefThroughVirtualBase(object);
    void *const old = mHeld;
    mHeld = object;
    if (old) ReleaseThroughVirtualBase(old);
}

// 0xa17610 (face slot 63): with an image block, the chain objects released (when there is a header) and the block
// freed. Without a block nothing happens.
void cAnimResourceConst::Unload()
{
    if (mBlock == nullptr) return;
    if (mHeader) ReleaseChainObjects(&mHeader, &mRecords);
    delete[] mBlock;
    mBlock = nullptr;
}

} // namespace nGZSceneDBAnim
