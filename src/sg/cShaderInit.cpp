// nGZSceneGraph::cShaderInit (lane RZ). See the header.
#include "sg/cShaderInit.h"

#include "game/original.h"
#include "sg/cShader.h"
#include "sg/SGVectorBlocks.h"
#include "sg/cTextureManager.h"

#include <cstring>
#include <new>
#include <stdexcept>

namespace nGZSceneGraph {

static_assert(offsetof(ShaderInitData, mObjects) == 4 && offsetof(ShaderInitData, mNames) == 0x10, "data");

namespace {

// Give `field` a new counted value: counted first, stored, the old one released (as the setters of the image).
void ReplaceObject(cIShaderObject *&field, cIShaderObject *object)
{
    cIShaderObject *const old = field;
    if (object == old) return;
    if (object) object->AddRef();
    field = object;
    if (old) old->Release();
}

void AppendHeld(ObjectVec &vec, cIShaderObject *object)
{
    if (object) object->AddRef();
    vec.PushBack(object);
    if (object) object->Release();
}

int32_t CountOf(const DescriptorVec &v) { return static_cast<int32_t>(v.mEnd - v.mBegin); }

} // namespace

void ObjectVec::PushBack(cIShaderObject *object)
{
    if (mEnd != mCap) {
        *mEnd = object;
        if (object) object->AddRef();
        ++mEnd;
        return;
    }
    const size_t size = static_cast<size_t>(mEnd - mBegin);
    const size_t cap = static_cast<size_t>(mCap - mBegin);
    const size_t grown = cap + (cap >> 1);
    const size_t newCap = grown > size ? grown : size + 1;
    auto *const block = static_cast<cIShaderObject **>(::operator new(newCap * sizeof(cIShaderObject *)));
    block[size] = object;
    if (object) object->AddRef();
    for (size_t i = 0; i < size; ++i) {
        cIShaderObject *const obj = mBegin[i];
        block[i] = obj;
        if (obj) obj->AddRef();
    }
    for (size_t i = 0; i < size; ++i) {
        if (mBegin[i]) mBegin[i]->Release();
    }
    if (mBegin) ::operator delete(mBegin, cap * sizeof(cIShaderObject *));
    mBegin = block;
    mEnd = block + size + 1;
    mCap = block + newCap;
}

void ObjectVec::CopyConstruct(const ObjectVec &from)
{
    const size_t count = static_cast<size_t>(from.mEnd - from.mBegin);
    if (count == 0) {
        mBegin = mEnd = mCap = nullptr;
        return;
    }
    auto *const block = static_cast<cIShaderObject **>(::operator new(count * sizeof(cIShaderObject *)));
    for (size_t i = 0; i < count; ++i) {
        cIShaderObject *const obj = from.mBegin[i];
        block[i] = obj;
        if (obj) obj->AddRef();
    }
    mBegin = block;
    mEnd = block + count;
    mCap = block + count;
}

void ObjectVec::Assign(const ObjectVec &from)
{
    if (this == &from) return;
    const size_t count = static_cast<size_t>(from.mEnd - from.mBegin);
    const size_t cap = static_cast<size_t>(mCap - mBegin);
    if (count <= cap) {
        const size_t size = static_cast<size_t>(mEnd - mBegin);
        const size_t overlap = count < size ? count : size;
        for (size_t i = 0; i < overlap; ++i) ReplaceObject(mBegin[i], from.mBegin[i]);
        for (size_t i = size; i < count; ++i) {
            cIShaderObject *const obj = from.mBegin[i];
            mBegin[i] = obj;
            if (obj) obj->AddRef();
        }
        for (size_t i = count; i < size; ++i) {
            if (mBegin[i]) mBegin[i]->Release();
        }
        mEnd = mBegin + count;
        return;
    }
    Destroy();
    auto *const block = static_cast<cIShaderObject **>(::operator new(count * sizeof(cIShaderObject *)));
    for (size_t i = 0; i < count; ++i) {
        cIShaderObject *const obj = from.mBegin[i];
        block[i] = obj;
        if (obj) obj->AddRef();
    }
    mBegin = block;
    mEnd = block + count;
    mCap = block + count;
}

void ObjectVec::Destroy()
{
    for (cIShaderObject **p = mBegin; p != mEnd; ++p) {
        if (*p) (*p)->Release();
    }
    if (mBegin) {
        ::operator delete(mBegin, static_cast<size_t>(mCap - mBegin) * sizeof(cIShaderObject *));
        mBegin = mEnd = mCap = nullptr;
    }
}

// 0xaa7500
void DescriptorVec::DestroyRange(ShaderDescriptor *first, ShaderDescriptor *last, DescriptorVec *)
{
    for (; first != last; ++first) {
        for (int32_t i = 15; i >= 0; --i) cTextureHandle::At(&first->mTextures[i].mHandle)->Destroy();
        first->mNames.Destroy();
        if (first->mPixelProgram) first->mPixelProgram->Release();
        if (first->mVertexProgram) first->mVertexProgram->Release();
        if (first->mOutputFormat) first->mOutputFormat->Release();
        if (first->mPreprocessProgram) first->mPreprocessProgram->Release();
        first->mPartsB.Destroy();
        first->mPartsA.Destroy();
        if (first->mPartMapper) first->mPartMapper->Release();
    }
}

// 0xaa7a90
ShaderDescriptor *DescriptorVec::FillDefault(ShaderDescriptor *first, uint32_t count, DescriptorVec *)
{
    for (; count != 0; --count, ++first) {
        first->mPartMapper = nullptr;
        first->mPartsA = {};
        first->mPartsB = {};
        first->mPreprocessProgram = first->mOutputFormat = first->mVertexProgram = first->mPixelProgram = nullptr;
        first->mNames.Construct();
        for (ShaderTextureSlot &t : first->mTextures) t.mHandle = cTextureHandle::kNone; // the value is left as it was
        first->mUseGeomVertexData = first->mModifiedEachFrame = first->mRenderEachFrame = first->mClipAlways = 0;
    }
    return first;
}

namespace {

constexpr uint32_t kMaxDescriptors = 0xffffffffu / sizeof(ShaderDescriptor); // 0x147ae14

// The capacity a vector of `cap` grows to for `count`: half again, at least count, at most the maximum.
uint32_t GrownCapacity(uint32_t cap, uint32_t count)
{
    if (cap > kMaxDescriptors - (cap >> 1)) return kMaxDescriptors;
    const uint32_t grown = cap + (cap >> 1);
    return grown < count ? count : grown;
}

void CopyCounted(cIShaderObject *&field, cIShaderObject *object)
{
    field = object;
    if (object) object->AddRef();
}

} // namespace

// 0xaa7c80
ShaderTextureSlot *ShaderTextureSlot::CopyConstruct(const ShaderTextureSlot *from)
{
    cTextureHandle::At(&mHandle)->CopyFrom(cTextureHandle::At(&from->mHandle));
    mValue = from->mValue;
    return this;
}

ShaderDescriptor *ShaderDescriptor::CopyConstruct(const ShaderDescriptor *from)
{
    CopyCounted(mPartMapper, from->mPartMapper);
    mPartsA.CopyConstruct(from->mPartsA);
    mPartsB.CopyConstruct(from->mPartsB);
    CopyCounted(mPreprocessProgram, from->mPreprocessProgram);
    CopyCounted(mOutputFormat, from->mOutputFormat);
    CopyCounted(mVertexProgram, from->mVertexProgram);
    CopyCounted(mPixelProgram, from->mPixelProgram);
    mNames.CopyConstruct(&from->mNames);
    for (uint32_t i = 0; i < 16; ++i) mTextures[i].CopyConstruct(&from->mTextures[i]);
    mUseGeomVertexData = from->mUseGeomVertexData;
    mModifiedEachFrame = from->mModifiedEachFrame;
    mRenderEachFrame = from->mRenderEachFrame;
    mClipAlways = from->mClipAlways;
    return this;
}

// 0xaa7db0
ShaderDescriptor *ShaderDescriptor::Assign(const ShaderDescriptor *from)
{
    if (from != this) ReplaceObject(mPartMapper, from->mPartMapper);
    mPartsA.Assign(from->mPartsA);
    mPartsB.Assign(from->mPartsB);
    if (from != this) {
        ReplaceObject(mPreprocessProgram, from->mPreprocessProgram);
        ReplaceObject(mOutputFormat, from->mOutputFormat);
        ReplaceObject(mVertexProgram, from->mVertexProgram);
        ReplaceObject(mPixelProgram, from->mPixelProgram);
    }
    mNames.Assign(&from->mNames);
    for (uint32_t i = 0; i < 16; ++i) {
        cTextureHandle::At(&mTextures[i].mHandle)->Assign(cTextureHandle::At(&from->mTextures[i].mHandle));
        mTextures[i].mValue = from->mTextures[i].mValue;
    }
    mUseGeomVertexData = from->mUseGeomVertexData;
    mModifiedEachFrame = from->mModifiedEachFrame;
    mRenderEachFrame = from->mRenderEachFrame;
    mClipAlways = from->mClipAlways;
    return this;
}

// 0xaa77c0
ShaderDescriptor *DescriptorVec::CopyRange(const ShaderDescriptor *first, const ShaderDescriptor *last, ShaderDescriptor *dest, DescriptorVec *)
{
    for (; first != last; ++first, ++dest) dest->CopyConstruct(first);
    return dest;
}

// 0xaa7930
ShaderDescriptor *DescriptorVec::CopyCount(const ShaderDescriptor *first, uint32_t count, ShaderDescriptor *dest, DescriptorVec *)
{
    for (; count != 0; --count, ++first, ++dest) dest->CopyConstruct(first);
    return dest;
}

// 0xaa72f0
ShaderDescriptor *DescriptorVec::AssignCount(const ShaderDescriptor *first, uint32_t count, ShaderDescriptor *dest)
{
    for (; count != 0; --count, ++first, ++dest) dest->Assign(first);
    return dest;
}

// 0xaa75e0
void DescriptorVec::Reallocate(uint32_t count)
{
    if (count > kMaxDescriptors) std::_Xlength_error("vector too long");
    const uint32_t oldSize = static_cast<uint32_t>(mEnd - mBegin);
    const uint32_t oldCap = static_cast<uint32_t>(mCap - mBegin);
    const uint32_t newCap = GrownCapacity(oldCap, count);
    const uint32_t bytes = newCap * static_cast<uint32_t>(sizeof(ShaderDescriptor));
    ShaderDescriptor *const block = vectorblocks::Allocate<ShaderDescriptor>(bytes);
    FillDefault(block + oldSize, count - oldSize, this);
    CopyRange(mBegin, mEnd, block, this);
    if (mBegin) {
        DestroyRange(mBegin, mEnd, this);
        vectorblocks::Free(mBegin, mCap);
    }
    mBegin = block;
    mEnd = block + count;
    mCap = block + newCap;
}

// 0xaa7130
void DescriptorVec::Assign(const ShaderDescriptor *first, uint32_t count)
{
    const uint32_t cap = static_cast<uint32_t>(mCap - mBegin);
    if (count <= cap) {
        const uint32_t size = static_cast<uint32_t>(mEnd - mBegin);
        if (count <= size) {
            ShaderDescriptor *const newEnd = AssignCount(first, count, mBegin);
            DestroyRange(newEnd, mEnd, this);
            mEnd = newEnd;
            return;
        }
        for (ShaderDescriptor *p = mBegin; p != mEnd; ++p, ++first) p->Assign(first);
        mEnd = CopyCount(first, count - size, mEnd, this);
        return;
    }
    if (count > kMaxDescriptors) std::_Xlength_error("vector too long");
    const uint32_t newCap = GrownCapacity(cap, count);
    if (mBegin) {
        DestroyRange(mBegin, mEnd, this);
        vectorblocks::Free(mBegin, mCap);
        mBegin = mEnd = mCap = nullptr;
    }
    const uint32_t bytes = newCap * static_cast<uint32_t>(sizeof(ShaderDescriptor));
    ShaderDescriptor *const block = vectorblocks::Allocate<ShaderDescriptor>(bytes);
    mBegin = mEnd = block;
    mCap = block + newCap;
    mEnd = CopyCount(first, count, block, this);
}

// 0xaa7cf0
void DescriptorVec::Destroy()
{
    if (!mBegin) return;
    DestroyRange(mBegin, mEnd, this);
    vectorblocks::Free(mBegin, mCap);
    mBegin = nullptr;
    mEnd = nullptr;
    mCap = nullptr;
}

// 0xc631d0
uint32_t NamePool::At(uint32_t i) const
{
    return mOffsetsBegin[i] + w[0];
}

// 0xaa7bc0
ShaderInitData *ShaderInitData::Construct()
{
    mAttribute = 0;
    mObjects = {};
    mNames.Construct();
    mDescs = {};
    std::memset(mRanges, 0xff, sizeof(mRanges));
    return this;
}

cShaderInit::cShaderInit() : mRefCount(0)
{
    mData.Construct();
}

cShaderInit::~cShaderInit()
{
    mData.mDescs.Destroy();
    mData.mNames.Destroy();
    mData.mObjects.Destroy();
}

// 0xaa7b90
cShaderInit *cShaderInit::Construct()
{
    return ::new (this) cShaderInit();
}

// 0xaa82a0
cShaderInit *cShaderInit::Create()
{
    return new (std::nothrow) cShaderInit();
}

// 0xaa8300: the id the scenegraph COM director files Create under (src/rz/COMDirectorData.cpp holds it in its table).
uint32_t __cdecl cShaderInit::GetClassId() { return 0x7c17ff25; }

// 0xaa7d70
void cShaderInit::DestructBody()
{
    this->cShaderInit::~cShaderInit();
}

// Slot 26, 0xaa7f60
cShaderInit *cShaderInit::DeleteBody(uint32_t flags)
{
    DestructBody();
    if (flags & 1) ::operator delete(this, sizeof(cShaderInit));
    return this;
}

// 0xaa8460. The image's branch for a pass inside the vector comes first; the branches for "the new size is smaller than the
// old" cannot be taken here (the pass is at or past the end), nor can "equal".
ShaderDescriptor *cShaderInit::Element(uint32_t pass)
{
    DescriptorVec &vec = mData.mDescs;
    const uint32_t have = uint32_t(CountOf(vec));
    if (have <= pass) {
        const uint32_t wanted = pass + 1;
        const uint32_t room = static_cast<uint32_t>(vec.mCap - vec.mBegin);
        if (room < wanted) {
            vec.Reallocate(wanted);
        } else {
            vec.mEnd = DescriptorVec::FillDefault(vec.mEnd, wanted - have, &vec);
        }
    }
    return vec.mBegin + pass;
}

// Slot 0, 0xaa8430
bool cShaderInit::QueryInterfaceBody(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid != 1 && iid != kIidCounted) return false;
    *out = this;
    AddRef();
    return true;
}

// Slot 1 (0x148fb0)
uint32_t cShaderInit::AddRefBody() { return ++mRefCount; }

// Slot 2 (0x292890)
uint32_t cShaderInit::ReleaseBody()
{
    if (--mRefCount != 0) return mRefCount;
    Delete(1);
    return 0;
}

// Slot 4 (0x14a260)
uint32_t cShaderInit::SetAttributeBody(uint32_t value)
{
    mData.mAttribute = value;
    return value;
}

// Slot 21 (0x142840)
ShaderInitData *cShaderInit::GetDataBody() { return &mData; }

// Slot 3, 0xaa8180
uint32_t cShaderInit::CloneBody(uint32_t iid, void **out)
{
    cShaderInit *const copy = Create();
    copy->AddRef();
    copy->mData.mAttribute = mData.mAttribute;
    copy->mData.mObjects.Assign(mData.mObjects);
    copy->mData.mNames.Assign(&mData.mNames);
    if (&copy->mData.mDescs != &mData.mDescs) copy->mData.mDescs.Assign(mData.mDescs.mBegin, uint32_t(CountOf(mData.mDescs)));
    std::memcpy(copy->mData.mRanges, mData.mRanges, sizeof(mData.mRanges));
    copy->QueryInterface(iid, out);
    return copy->Release();
}

// Slots 5, 6, 7, 14, 15
void cShaderInit::SetObject00Body(int32_t pass, cIShaderObject *object)
{
    if (pass < 0) return;
    ReplaceObject(Element(pass)->mPartMapper, object);
}
void cShaderInit::SetObject1cBody(int32_t pass, cIShaderObject *object)
{
    if (pass < 0) return;
    ReplaceObject(Element(pass)->mPreprocessProgram, object);
}
void cShaderInit::SetObject20Body(int32_t pass, cIShaderObject *object)
{
    if (pass < 0) return;
    ReplaceObject(Element(pass)->mOutputFormat, object);
}
void cShaderInit::SetObject24Body(int32_t pass, cIShaderObject *object)
{
    if (pass < 0) return;
    ReplaceObject(Element(pass)->mVertexProgram, object);
}
void cShaderInit::SetObject28Body(int32_t pass, cIShaderObject *object)
{
    if (pass < 0) return;
    ReplaceObject(Element(pass)->mPixelProgram, object);
}

// Slots 8, 9, 10: the object is counted before the pass is looked up (the lookup may grow the vector).
void cShaderInit::AddPartABody(int32_t pass, cIShaderObject *object)
{
    if (pass < 0) return;
    if (object) object->AddRef();
    Element(pass)->mPartsA.PushBack(object);
    if (object) object->Release();
}
void cShaderInit::AddPartBBody(int32_t pass, cIShaderObject *object)
{
    if (pass < 0) return;
    if (object) object->AddRef();
    Element(pass)->mPartsB.PushBack(object);
    if (object) object->Release();
}
void cShaderInit::AddObjectBody(cIShaderObject *object)
{
    AppendHeld(mData.mObjects, object);
}

// Slots 11, 12
void cShaderInit::AddPassNameBody(int32_t pass, const void *name)
{
    if (pass < 0) return;
    Element(pass)->mNames.Add(static_cast<const cIShaderName *>(name));
}
void cShaderInit::AddNameBody(const void *name)
{
    mData.mNames.Add(static_cast<const cIShaderName *>(name));
}

// Slot 13, 0xaa8690
void cShaderInit::SetTextureBody(int32_t pass, uint32_t index, const char *name, uint32_t value)
{
    if (pass < 0) return;
    ShaderDescriptor *const desc = Element(pass);
    uint32_t made;
    const cTextureHandle *const temp = cTextureHandle::At(&made)->InitFromName(name);
    cTextureHandle::At(&desc->mTextures[index].mHandle)->Assign(temp);
    cTextureHandle::At(&made)->Destroy();
    desc->mTextures[index].mValue = value;
}

// Slots 16..19
void cShaderInit::SetByteC4Body(int32_t pass, uint8_t value)
{
    if (pass < 0) return;
    Element(pass)->mUseGeomVertexData = value;
}
void cShaderInit::SetByteC5Body(int32_t pass, uint8_t value)
{
    if (pass < 0) return;
    Element(pass)->mModifiedEachFrame = value;
}
void cShaderInit::SetByteC6Body(int32_t pass, uint8_t value)
{
    if (pass < 0) return;
    Element(pass)->mRenderEachFrame = value;
}
void cShaderInit::SetByteC7Body(int32_t pass, uint8_t value)
{
    if (pass < 0) return;
    Element(pass)->mClipAlways = value;
}

// Slot 20, 0xaa8510
void cShaderInit::SetRangeBody(uint32_t pair, uint32_t first, uint32_t second)
{
    mData.mRanges[2 * pair] = first;
    mData.mRanges[2 * pair + 1] = second;
}

// Slots 22, 23: the vector is found again after every refusal (a part's answer could in principle change it).
bool cShaderInit::PartAIsBody(int32_t pass, uint32_t iid, void **out)
{
    if (pass < 0 || uint32_t(pass) >= uint32_t(CountOf(mData.mDescs))) return false;
    cIShaderObject **p = mData.mDescs.mBegin[pass].mPartsA.mBegin;
    if (p == mData.mDescs.mBegin[pass].mPartsA.mEnd) return false;
    for (;;) {
        if ((*p)->QueryInterface(iid, out)) return true;
        ++p;
        if (p == mData.mDescs.mBegin[pass].mPartsA.mEnd) return false;
    }
}
bool cShaderInit::PartBIsBody(int32_t pass, uint32_t iid, void **out)
{
    if (pass < 0 || uint32_t(pass) >= uint32_t(CountOf(mData.mDescs))) return false;
    cIShaderObject **p = mData.mDescs.mBegin[pass].mPartsB.mBegin;
    if (p == mData.mDescs.mBegin[pass].mPartsB.mEnd) return false;
    for (;;) {
        if ((*p)->QueryInterface(iid, out)) return true;
        ++p;
        if (p == mData.mDescs.mBegin[pass].mPartsB.mEnd) return false;
    }
}

// Slot 24, 0xaa8380
bool cShaderInit::ObjectIsBody(uint32_t iid, void **out)
{
    cIShaderObject **p = mData.mObjects.mBegin;
    if (p == mData.mObjects.mEnd) return false;
    for (;;) {
        if ((*p)->QueryInterface(iid, out)) return true;
        ++p;
        if (p == mData.mObjects.mEnd) return false;
    }
}

// Slot 25, 0xaa8760
void *cShaderInit::TextureOfBody(int32_t pass, uint32_t index)
{
    if (pass < 0 || uint32_t(pass) >= uint32_t(CountOf(mData.mDescs))) return nullptr;
    return cTextureHandle::At(&mData.mDescs.mBegin[pass].mTextures[index].mHandle)->Get();
}

bool cShaderInit::QueryInterface(uint32_t iid, void **out) { return QueryInterfaceBody(iid, out); }
uint32_t cShaderInit::AddRef() { return AddRefBody(); }
uint32_t cShaderInit::Release() { return ReleaseBody(); }
uint32_t cShaderInit::Clone(uint32_t iid, void **out) { return CloneBody(iid, out); }
uint32_t cShaderInit::SetAttribute(uint32_t value) { return SetAttributeBody(value); }
void cShaderInit::SetObject00(int32_t pass, cIShaderObject *object) { SetObject00Body(pass, object); }
void cShaderInit::SetObject1c(int32_t pass, cIShaderObject *object) { SetObject1cBody(pass, object); }
void cShaderInit::SetObject20(int32_t pass, cIShaderObject *object) { SetObject20Body(pass, object); }
void cShaderInit::AddPartA(int32_t pass, cIShaderObject *object) { AddPartABody(pass, object); }
void cShaderInit::AddPartB(int32_t pass, cIShaderObject *object) { AddPartBBody(pass, object); }
void cShaderInit::AddObject(cIShaderObject *object) { AddObjectBody(object); }
void cShaderInit::AddPassName(int32_t pass, const void *name) { AddPassNameBody(pass, name); }
void cShaderInit::AddName(const void *name) { AddNameBody(name); }
void cShaderInit::SetTexture(int32_t pass, uint32_t index, const char *name, uint32_t value) { SetTextureBody(pass, index, name, value); }
void cShaderInit::SetObject24(int32_t pass, cIShaderObject *object) { SetObject24Body(pass, object); }
void cShaderInit::SetObject28(int32_t pass, cIShaderObject *object) { SetObject28Body(pass, object); }
void cShaderInit::SetByteC4(int32_t pass, uint8_t value) { SetByteC4Body(pass, value); }
void cShaderInit::SetByteC5(int32_t pass, uint8_t value) { SetByteC5Body(pass, value); }
void cShaderInit::SetByteC6(int32_t pass, uint8_t value) { SetByteC6Body(pass, value); }
void cShaderInit::SetByteC7(int32_t pass, uint8_t value) { SetByteC7Body(pass, value); }
void cShaderInit::SetRange(uint32_t pair, uint32_t first, uint32_t second) { SetRangeBody(pair, first, second); }
ShaderInitData *cShaderInit::GetData() { return GetDataBody(); }
bool cShaderInit::PartAIs(int32_t pass, uint32_t iid, void **out) { return PartAIsBody(pass, iid, out); }
bool cShaderInit::PartBIs(int32_t pass, uint32_t iid, void **out) { return PartBIsBody(pass, iid, out); }
bool cShaderInit::ObjectIs(uint32_t iid, void **out) { return ObjectIsBody(iid, out); }
void *cShaderInit::TextureOf(int32_t pass, uint32_t index) { return TextureOfBody(pass, index); }
cShaderInit *cShaderInit::Delete(uint32_t flags) { return DeleteBody(flags); }

} // namespace nGZSceneGraph
