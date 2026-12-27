#include "sg/cEventKey.h"

#include "game/game.h"
#include "game/vtable.h"
#include "rz/RZAutoRef.h"
#include "rz/RZMemory.h"
#include "rz/cRZString.h"
#include "sg/AnimChannels.h" // cEventKeyConst
#include "sg/EventKeyText.h"

#include <cstring>
#include "ifaces/cIGZPersistReader.h"
#include "ifaces/cIGZPersistWriter.h"

// Our compiler's constructors, by the C names the hook table uses (thiscall, the most-derived flag last on the stack).
#pragma comment(linker, "/alternatename:_AN_cEventKey_Constructor=??0cEventKey@nGZSceneDBAnim@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cEventKey_CopyConstructor=??0cEventKey@nGZSceneDBAnim@@QAE@ABV01@@Z")
#pragma comment(linker, "/alternatename:_AN_cEventKey_FromConstConstructor=??0cEventKey@nGZSceneDBAnim@@QAE@ABVcEventKeyConst@1@@Z")

namespace nGZSceneDBAnim {

namespace {

constexpr uint32_t kIidUnknown = 1, kIidUnknown2 = 0x5b0aaa74, kIidEventKey = 0x5b42776d;

uint8_t *Bytes(void *p) { return static_cast<uint8_t *>(p); }

// An empty name, built in place (the union member is not built by the class's own constructor).
void ConstructName(::cRZString &name) { name.Construct(); }

} // namespace

// 0x9e12f0.
cEventKey::cEventKey() : mRefCount(0), mTime(0.0f), mValue(0) { ConstructName(mName); }

// 0x9e1150. The name is built empty, then filled from the source's name through FromChar (0x1acf84, non-virtual); if
// that throws, the name is destroyed (the original's unwind) and the exception goes on.
cEventKey::cEventKey(const cEventKey &src) : mRefCount(0)
{
    std::memcpy(&mTime, &src.mTime, 4); // as a word, like the original
    mValue = src.mValue;
    ConstructName(mName);
    try {
        mName.FromChar(const_cast<cEventKey &>(src).GetName()); // the source's face slot 13
    } catch (...) {
        mName.Destruct();
        throw;
    }
}

// 0x9e1220. As the copy, from a key of an animation's key table (its slot 13 gives the name's text).
cEventKey::cEventKey(const cEventKeyConst &src) : mRefCount(0), mTime(float(src.time_)), mValue(src.value_)
{
    ConstructName(mName);
    try {
        mName.FromChar(src.GetName()); // the name's text, 0xa29230
    } catch (...) {
        mName.Destruct();
        throw;
    }
}

// 0x9e1370.
cEventKey::~cEventKey() { mName.Destruct(); }

// 0x9e1550.
cIGZUnknown *__cdecl cEventKey::Create()
{
    return new cEventKey;
}

// 0x9e13f0. Pops the free list; when it is empty, first takes a new block from RZMemory::Malloc (block size + 8 bytes),
// links it into the block list (its first word) and threads its elements, from block + 4, into the free list. A Malloc
// failure is not checked (the original writes through null).
void *__cdecl cEventKey::PoolAlloc(uint32_t)
{
    cEventKeyPool &pool = ts2_rva_10632b8;
    void *&freeList = pool.freeList;
    uint8_t *item = static_cast<uint8_t *>(freeList);
    if (!item) {
        void *&blocks = pool.blocks;
        const uint32_t elementSize = pool.elementSize;
        const uint32_t blockSize = pool.blockSize;
        void **const block = static_cast<void **>(RZMemory::Malloc(blockSize + 8));
        block[0] = blocks;
        uint8_t *const first = Bytes(block + 1);
        blocks = block;
        const uint32_t count = blockSize / elementSize;
        // With a count of 0 this is first - elementSize, as in the original (it is never so).
        uint8_t *const last = first + uint32_t((count - 1) * elementSize);
        for (uint8_t *p = first; p < last; p += elementSize) {
            *static_cast<void **>(static_cast<void *>(p)) = p + elementSize;
        }
        *static_cast<void **>(static_cast<void *>(last)) = nullptr;
        item = first;
    }
    freeList = *static_cast<void **>(static_cast<void *>(item));
    return item;
}

// 0x9e1470.
void __cdecl cEventKey::PoolFree(void *block)
{
    if (!block) return;
    void *&freeList = ts2_rva_10632b8.freeList;
    *static_cast<void **>(block) = freeList;
    freeList = block;
}

// 0x9e15c0 (after its vtordisp thunk 0x9e15af, in one function). Answers cIGZUnknown (iids 1 and 0x5b0aaa74) and the
// event key's iid alike, with the object's cIGZUnknown (the face), AddRef'd. Any other iid, or no out pointer: false.
// The image also answers null for an object at 0 (the face at 0x38); a C++ `this` is never null, so ours has no such
// branch (no caller can reach it).
bool cEventKey::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != kIidUnknown && riid != kIidUnknown2 && riid != kIidEventKey) return false;
    cIGZUnknown *const unknown = static_cast<cIGZUnknown *>(this);
    *ppv = unknown;
    unknown->AddRef();
    return true;
}

// 0x9e14c4 (the image's, shared).
uint32_t cEventKey::AddRef() { return ++mRefCount; }

// 0x9e169a (shared likewise): at 0 the object's deleting destructor with 1.
uint32_t cEventKey::Release()
{
    if (--mRefCount != 0) return mRefCount;
    delete this;
    return 0;
}

void cEventKey::SetTime(float time) { mTime = time; }     // 0x9e1735 (shared)
void cEventKey::SetValue(int32_t value) { mValue = value; } // 0x2f472c (shared)
float cEventKey::GetTime() { return mTime; }               // 0x9e1769 (shared)
int32_t cEventKey::GetValue() { return mValue; }           // 0x2b6357 (shared)

void cEventKey::Read(ifaces::cIGZPersistReader *reader) { ReadKey(reader); }

// 0x9e1620. Reads the type record, the time, the value and the name. The record's string is released at the end (and
// on unwind, by its holder); the result is that release's, or the name read's when there was no string.
uint32_t cEventKey::ReadKey(ifaces::cIGZPersistReader *reader)
{
    cPersistTypeInfo info;
    reader->ReadTypeInfo(&info);
    uint32_t result;
    try {
        mTime = reader->GetFloat32();
        mValue = reader->GetSint32();
        result = reader->GetGZStr(mName.AsInterface());
    } catch (...) {
        RZAutoRef holder{info.mName};
        holder.ReleaseObject();
        throw;
    }
    if (info.mName) result = info.mName->Release();
    return result;
}

// 0x9e1790: the type record: a new cRZString "cEventKey", AddRef'd, the type id and version 5.
cPersistTypeInfo cEventKey::GetTypeInfo()
{
    // The original's operator new throws on failure, so its null branch is dead.
    cRZString *const name = new cRZString("cEventKey");
    name->AddRef();
    return {name, kTypeId, kVersion};
}

void cEventKey::Write(ifaces::cIGZPersistWriter *writer) { WriteKey(writer); }

// 0x9e1840: writes the type record (released after, and on unwind by its holder), the time, the value and the name.
// Returns the last write's result.
uint32_t cEventKey::WriteKey(ifaces::cIGZPersistWriter *writer)
{
    cPersistTypeInfo info = cEventKey::GetTypeInfo();
    try {
        writer->WriteTypeInfo(&info);
    } catch (...) {
        RZAutoRef holder{info.mName};
        holder.ReleaseObject();
        throw;
    }
    if (info.mName) info.mName->Release();
    writer->SetFloat32(mTime);
    writer->SetSint32(mValue);
    return writer->WriteGZStr(&mName);
}

// 0x9e14e0 (after its vtordisp thunk 0x9e14d8): a pooled copy, as its face, not AddRef'd; null if the pool gave none.
// A throw from the copy returns the block to the pool and goes on (operator delete).
cIEventKey *cEventKey::Clone() { return new cEventKey(*this); }

// 0x9e1710 (after its thunk 0x9e16f9, in one function): the name's FromChar (slot 4); null empties the name (the
// string's assign of "", the image's at 0xd9b9d0). The original returns whatever those calls leave in eax; no caller
// reads it.
void cEventKey::SetName(const char *name)
{
    if (!name) {
        mName.mString.assign("");
        return;
    }
    mName.FromChar(name);
}

// 0x9e16e0 (after its thunk 0x9e16c9, in one function), with the separator 10.
void cEventKey::SetProperty(const char *key, const char *value)
{
    EventKeyText::SetProperty(mName.AsInterface(), key, value, 10);
}

// 0x9e1760 (after its thunk 0x9e174e, in one function): the name's ToChar (slot 5).
const char *cEventKey::GetName()
{
    return mName.ToChar();
}

// 0x9e1590 (after its thunk 0x9e1586, in one function), with the separator 10; the text is the name's ToChar (slot 5).
void cEventKey::GetProperty(const char *key, cIGZString *out)
{
    EventKeyText::GetProperty(mName.ToChar(), key, out, 10);
}

// ---- the hooks' adapters ----

namespace {
cEventKey *FromFace(void *face) { return reinterpret_cast<cEventKey *>(Bytes(face) - cEventKey::kFaceOffset); }
} // namespace

void __fastcall cEventKeyAdapters::Destruct(cEventKey *self, void *)
{
    [[msvc::forceinline_calls]] self->cEventKey::~cEventKey();
}
// With the flag 4 too the image calls a sized delete that does nothing (0x140fe0 is a bare ret): the block is neither
// pooled nor freed.
cEventKey *__fastcall cEventKeyAdapters::DeletingDestructor(cEventKey *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cEventKey::~cEventKey();
    if ((flags & 1) && !(flags & 4)) cEventKey::PoolFree(self);
    return self;
}
bool __fastcall cEventKeyAdapters::QueryInterface(void *face, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cEventKey::QueryInterface(riid, ppv);
}
uint32_t __fastcall cEventKeyAdapters::Read(void *face, void *, ifaces::cIGZPersistReader *reader)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cEventKey::ReadKey(reader);
}
SharedChannelTypeName *__fastcall cEventKeyAdapters::GetTypeInfo(void *face, void *, SharedChannelTypeName *out)
{
    cPersistTypeInfo info;
    [[msvc::forceinline_calls]] info = FromFace(face)->cEventKey::GetTypeInfo();
    out->name = info.mName;
    out->typeId = info.mTypeId;
    out->count = info.mVersion;
    return out;
}
uint32_t __fastcall cEventKeyAdapters::Write(void *face, void *, ifaces::cIGZPersistWriter *writer)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cEventKey::WriteKey(writer);
}
cIEventKey *__fastcall cEventKeyAdapters::Clone(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cEventKey::Clone();
}
void __fastcall cEventKeyAdapters::SetName(void *face, void *, const char *name)
{
    [[msvc::forceinline_calls]] FromFace(face)->cEventKey::SetName(name);
}
void __fastcall cEventKeyAdapters::SetProperty(void *face, void *, const char *key, const char *value)
{
    [[msvc::forceinline_calls]] FromFace(face)->cEventKey::SetProperty(key, value);
}
const char *__fastcall cEventKeyAdapters::GetName(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cEventKey::GetName();
}
void __fastcall cEventKeyAdapters::GetProperty(void *face, void *, const char *key, cIGZString *out)
{
    [[msvc::forceinline_calls]] FromFace(face)->cEventKey::GetProperty(key, out);
}

} // namespace nGZSceneDBAnim
