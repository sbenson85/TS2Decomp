#include "sg/cEventKeyList.h"

#include "game/game.h"
#include "game/vtable.h"
#include "rz/RZAutoRef.h"
#include "rz/cRZString.h"

#include <cstring>
#include <new>
#include "ifaces/cIGZPersistReader.h"
#include "ifaces/cIGZPersistWriter.h"

// Our compiler's constructor, by the C name the hook table uses (thiscall, the most-derived flag last on the stack).
#pragma comment(linker, "/alternatename:_AN_cEventKeyList_Constructor=??0cEventKeyList@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {

namespace {

constexpr char kWriteLabel[] = "*EventKey(%d)"; // formatted for each key written, then unused

constexpr uint32_t kIidUnknown = 1, kIidUnknown2 = 0x5b0aaa74, kIidEventKeyList = 0xbb427bfe,
                   kIidEventKey = 0x5b42776d;

using KeyRef = cEventKeyList::KeyRef;
using KeyVector = cEventKeyList::KeyVector;

uint8_t *Bytes(void *p) { return static_cast<uint8_t *>(p); }

// The original's parameter, counted while the vector takes its copy: viewed as the counted pointer it is (one word).
const KeyRef &AsRef(cIGZUnknown *const &key)
{
    static_assert(sizeof(KeyRef) == sizeof(cIGZUnknown *));
    return reinterpret_cast<const KeyRef &>(key);
}

// PushBack, for both of the class's entries: the key is counted (a local copy), the vector takes its own counted copy
// (growing as the STL does), and the local is released. The original returns what is left in eax: the release's result
// for a key, else the new element's address.
uint32_t PushBackKey(KeyVector &keys, cIGZUnknown *key)
{
    if (key) key->AddRef();
    try {
        keys.push_back(AsRef(key));
    } catch (...) {
        RZAutoRef holder{key};
        holder.ReleaseUnguarded();
        throw;
    }
    uint32_t result = uint32_t(uintptr_t(&keys.back()));
    if (key) result = key->Release();
    return result;
}

} // namespace

// 0x9e1a30.
cEventKeyList::cEventKeyList() : mRefCount(0), mKeys() {}

// 0x9e1a90.
cEventKeyList::~cEventKeyList() {}

// 0x9e1b90.
cIGZUnknown *__cdecl cEventKeyList::Create()
{
    return new cEventKeyList;
}

// 0x9e1ca0.
uint32_t cEventKeyList::Append(cIGZUnknown *key) { return PushBackKey(mKeys, key); }

// 0x9e1c10. As Append, with the vector's insert (the image's emplace 0x9e18d0). The original returns nothing; for a key
// its eax is the release's result (a channel's AddKey passes it on), which ours returns. Without a key it is what the
// insert left (not determined here: 0).
uint32_t cEventKeyList::Insert(cIGZUnknown *key, uint32_t index)
{
    if (key) key->AddRef();
    try {
        mKeys.insert(mKeys.begin() + index, AsRef(key));
    } catch (...) {
        RZAutoRef holder{key};
        holder.ReleaseUnguarded();
        throw;
    }
    return key ? key->Release() : 0;
}

// 0x9e1d30 (after its vtordisp thunk 0x9e1d20). Answers cIGZUnknown (iids 1 and 0x5b0aaa74) and the list's iid alike,
// with the object's cIGZUnknown (the face, through the vbtable), AddRef'd. Any other iid, or no out pointer: false. The
// image also answers null for an object at 0 (the face at 0x1c); a C++ `this` is never null, so ours has no such branch
// (no caller can reach it).
bool cEventKeyList::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != kIidUnknown && riid != kIidUnknown2 && riid != kIidEventKeyList) return false;
    cIGZUnknown *const unknown = static_cast<cIEventKeyList *>(this);
    *ppv = unknown;
    unknown->AddRef();
    return true;
}

// 0x9e0c84 (the image's, shared).
uint32_t cEventKeyList::AddRef() { return ++mRefCount; }

// 0x9e0ef2 (shared likewise): at 0 the object's deleting destructor with 1.
uint32_t cEventKeyList::Release()
{
    if (--mRefCount != 0) return mRefCount;
    delete this;
    return 0;
}

void cEventKeyList::Read(ifaces::cIGZPersistReader *reader) { ReadList(reader); }

// 0x9e1d90. Reads the type record and the count, then that many keys (objects of the event key's iid), each handed to
// the face's PushBack (slot 8, through the vtable: a channel's AddKey) and released. The record's string is released at
// the end (and on unwind, by its holder; a key by its own). The original also builds an empty string per key and never
// uses it (no effect; not reproduced). The result is the record release's; without a record string it is what the loop
// left in eax (the last PushBack's or key release's, or 0 when the count is 0).
uint32_t cEventKeyList::ReadList(ifaces::cIGZPersistReader *reader)
{
    cPersistTypeInfo info;
    reader->ReadTypeInfo(&info);
    uint32_t result;
    try {
        const uint32_t count = reader->GetUint32();
        result = count;
        for (uint32_t i = 0; i < count; ++i) {
            void *key = nullptr;
            try {
                reader->ReadObject(kIidEventKey, &key);
                result = static_cast<cIEventKeyList *>(this)->PushBack(static_cast<cIGZUnknown *>(key));
            } catch (...) {
                RZAutoRef holder{key};
                holder.ReleaseUnguarded();
                throw;
            }
            if (key) result = static_cast<cIGZUnknown *>(key)->Release(); // receiver: cIGZUnknown (the key's)
        }
    } catch (...) {
        RZAutoRef holder{info.mName};
        holder.ReleaseObject();
        throw;
    }
    if (info.mName) result = info.mName->Release(); // receiver: cRZString
    return result;
}

// 0x9e2060: the type record: a new 0x20-byte cRZString "cEventKeyList" (small buffer at +4, capacity 15, reference count
// at +0x1c), AddRef'd, the type id and version 1.
cPersistTypeInfo cEventKeyList::GetTypeInfo()
{
    static constexpr char kName[] = "cEventKeyList";
    // The original's operator new throws on failure, so its null branch is dead.
    cIGZUnknown *const name = new cRZString(kName);
    name->AddRef(); // receiver: cRZString (0x18e960)
    return {name, kTypeId, kVersion};
}

void cEventKeyList::Write(ifaces::cIGZPersistWriter *writer) { WriteList(writer); }

// 0x9e2120: writes the type record (released after, and on unwind by its holder), the count, then each key as an
// object, the count re-read (signed) before each; the count and the keys through the face's slots 13 and 6 (a channel's
// own), the face found through the vbtable again for each call (a writer's call may change the vbptr). For each key
// the original first formats "*EventKey(%d)" with the index into a local string it does not use (kept: a long index
// allocates). Returns the last count read.
uint32_t cEventKeyList::WriteList(ifaces::cIGZPersistWriter *writer)
{
    const auto face = [this] { return static_cast<cIEventKeyList *>(this); };
    cPersistTypeInfo info = cEventKeyList::GetTypeInfo();
    try {
        writer->WriteTypeInfo(&info);
    } catch (...) {
        RZAutoRef holder{info.mName};
        holder.ReleaseObject();
        throw;
    }
    if (info.mName) info.mName->Release(); // receiver: cRZString
    As<ifaces::cIGZPersistWriter>(writer)->SetUint32(face()->Count()); // receiver: cIGZPersistWriter (WriteUint32)
    int32_t i = 0;
    uint32_t count = face()->Count();
    while (i < int32_t(count)) {
        {
            cRZString label;
            label.Sprintf(kWriteLabel, i);
            writer->WriteSerialized(face()->KeyAt(uint32_t(i)));
        }
        ++i;
        count = face()->Count();
    }
    return count;
}

// 0x9e1b70 (shared, slots 6 and 7): the key at `index` (not checked).
cIGZUnknown *cEventKeyList::KeyAt(uint32_t index) { return mKeys[index].Get(); }
cIGZUnknown *cEventKeyList::GetAt(uint32_t index) { return mKeys[index].Get(); }

// 0x9e1af0 (after its vtordisp thunk 0x9e1ae0).
uint32_t cEventKeyList::PushBack(cIGZUnknown *key) { return PushBackKey(mKeys, key); }

// 0x9e1f50 (after its vtordisp thunk 0x9e1f3c): the vector's erase at `index` (not checked): the later keys move down
// (counted assignment), the last slot is released.
void cEventKeyList::RemoveAt(uint32_t index) { mKeys.erase(mKeys.begin() + index); }

// 0x9e1fc0 (after its vtordisp thunk 0x9e1fb4): the keys from `index` (not checked) to the end released and dropped.
void cEventKeyList::EraseFrom(uint32_t index)
{
    const auto first = mKeys.begin() + index;
    if (first != mKeys.end()) mKeys.erase(first, mKeys.end());
}

// 0x9e1ed0 (after its vtordisp thunk 0x9e1ebe): every key released, in order, and the vector emptied (its storage kept).
void cEventKeyList::Clear() { mKeys.clear(); }

// 0x9e1bd0 (after its vtordisp thunk 0x9e1bc6, in one function): the index of the first slot from `start` holding
// `key` (the same pointer), or -1; a start at or past the end gives -1.
int32_t cEventKeyList::Find(cIGZUnknown *key, uint32_t start)
{
    const uint32_t size = uint32_t(mKeys.size());
    for (uint32_t i = start; i < size; ++i)
        if (mKeys[i].Get() == key) return int32_t(i);
    return -1;
}

// 0x9e1c82 (shared): the number of keys.
uint32_t cEventKeyList::Count() { return uint32_t(mKeys.size()); }

// ---- the hooks' adapters ----

namespace {
cEventKeyList *FromFace(void *face) { return reinterpret_cast<cEventKeyList *>(Bytes(face) - cEventKeyList::kFaceOffset); }
} // namespace

void __fastcall cEventKeyListAdapters::Destruct(cEventKeyList *self, void *)
{
    [[msvc::forceinline_calls]] self->cEventKeyList::~cEventKeyList();
}
// The flag 4 is not read.
cEventKeyList *__fastcall cEventKeyListAdapters::DeletingDestructor(cEventKeyList *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cEventKeyList::~cEventKeyList();
    if (flags & 1) ::operator delete(self, cEventKeyList::kSize);
    return self;
}
uint32_t __fastcall cEventKeyListAdapters::Append(cEventKeyList *self, void *, cIGZUnknown *key)
{
    [[msvc::forceinline_calls]] return self->cEventKeyList::Append(key);
}
uint32_t __fastcall cEventKeyListAdapters::Insert(cEventKeyList *self, void *, cIGZUnknown *key, uint32_t index)
{
    [[msvc::forceinline_calls]] return self->cEventKeyList::Insert(key, index);
}
bool __fastcall cEventKeyListAdapters::QueryInterface(void *face, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cEventKeyList::QueryInterface(riid, ppv);
}
uint32_t __fastcall cEventKeyListAdapters::Read(void *face, void *, ifaces::cIGZPersistReader *reader)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cEventKeyList::ReadList(reader);
}
SharedChannelTypeName *__fastcall cEventKeyListAdapters::GetTypeInfo(void *face, void *, SharedChannelTypeName *out)
{
    cPersistTypeInfo info;
    [[msvc::forceinline_calls]] info = FromFace(face)->cEventKeyList::GetTypeInfo();
    out->name = info.mName;
    out->typeId = info.mTypeId;
    out->count = info.mVersion;
    return out;
}
uint32_t __fastcall cEventKeyListAdapters::Write(void *face, void *, ifaces::cIGZPersistWriter *writer)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cEventKeyList::WriteList(writer);
}
uint32_t __fastcall cEventKeyListAdapters::PushBack(void *face, void *, cIGZUnknown *key)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cEventKeyList::PushBack(key);
}
void __fastcall cEventKeyListAdapters::RemoveAt(void *face, void *, uint32_t index)
{
    [[msvc::forceinline_calls]] FromFace(face)->cEventKeyList::RemoveAt(index);
}
void __fastcall cEventKeyListAdapters::EraseFrom(void *face, void *, uint32_t index)
{
    [[msvc::forceinline_calls]] FromFace(face)->cEventKeyList::EraseFrom(index);
}
void __fastcall cEventKeyListAdapters::Clear(void *face, void *)
{
    [[msvc::forceinline_calls]] FromFace(face)->cEventKeyList::Clear();
}
int32_t __fastcall cEventKeyListAdapters::Find(void *face, void *, cIGZUnknown *key, uint32_t start)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cEventKeyList::Find(key, start);
}

} // namespace nGZSceneDBAnim
