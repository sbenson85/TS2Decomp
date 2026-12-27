#include "ts/cTSStringSet.h"
#include "ts/cTSObjectFileRef.h"

#include <cstring>
#include <new>

// The map value's destructor: the vector's strings are destroyed and freed (Tidy 0x1441eb), as _Erase_tree 0x1eab00 needs.
cTSStringSetStringList::~cTSStringSetStringList() { Tidy(); }

// 0x1eace0: an empty set; compiler stores both vtables and constructs members in declaration order.
cTSStringSet::cTSStringSet()
    : mRefCount(0),
      mKey{0, 0, 0, 0},
      mName(),
      mStrings(),
      mComments(),
      mSortOrder(),
      mShowSource(0),
      mSourceName()
{
}

// 0x1eae50 body: compiler restores both vtables and destroys members in reverse order.
cTSStringSet::~cTSStringSet() = default;

// 0x1eba70 (cdecl): the COM creator for the set's class id.
cTSStringSet *cTSStringSet::Create()
{
    return new cTSStringSet();
}

bool cTSStringSet::QueryInterface(uint32_t riid, void **out)
{
    switch (riid) {
    case 1:
    case kIid:
    case kClassIid:
        *out = static_cast<cITSStringSet *>(this);
        break;
    case kPersistIid:
        *out = static_cast<cIGZPersistResource *>(this);
        break;
    default:
        return false;
    }
    AddRef();
    return true;
}

uint32_t cTSStringSet::AddRef()
{
    return ++mRefCount;
}

uint32_t cTSStringSet::Release()
{
    if (mRefCount <= 1) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

cIGZPersistResource *cTSStringSet::GetPersistResource()
{
    return static_cast<cIGZPersistResource *>(this);
}

void cTSStringSet::Clear()
{
    mStrings.clear();
    mComments.clear();
}

void cTSStringSet::SetInstance(int16_t instance)
{
    mKey[2] = static_cast<uint32_t>(static_cast<int32_t>(instance));
}

void cTSStringSet::SetKey(const uint32_t *key)
{
    if (key[0] != mKey[0] || key[1] != mKey[1] || key[2] != mKey[2] || key[3] != mKey[3]) Clear();
    std::memcpy(mKey, key, sizeof mKey);
    if (mKey[0] == 0) mKey[0] = kTypeSTR;
}

uint32_t cTSStringSet::Load()
{
    return 0;
}

uint32_t cTSStringSet::LoadFromFile(cITSObjectFileRef *file, uint32_t instance)
{
    SetKeyFromFile(file, instance, mKey[0]);
    return Load();
}

uint32_t cTSStringSet::SaveToFile(cITSObjectFileRef *file, uint32_t instance)
{
    SetKeyFromFile(file, instance, mKey[0]);
    return Commit();
}

uint16_t cTSStringSet::GetInstanceId()
{
    return static_cast<uint16_t>(mKey[2]);
}

uint8_t cTSStringSet::GetShowSource()
{
    return mShowSource;
}

uint32_t cTSStringSet::GetGroup()
{
    return mKey[1];
}

void cTSStringSet::SetGroupId(uint32_t group)
{
    mKey[1] = group;
}

// ---- cIGZPersistResource (+4 face) ----

cGZPersistResourceKey cTSStringSet::GetKey()
{
    return {mKey[0], mKey[1], mKey[2], mKey[3]};
}

bool cTSStringSet::SetKey(const cGZPersistResourceKey &key)
{
    mKey[0] = key.type;
    mKey[1] = key.group;
    mKey[2] = key.instance;
    mKey[3] = key.resource;
    return true;
}

uint32_t cTSStringSet::GetType()
{
    return mKey[0];
}

uint32_t cTSStringSet::GetInstance()
{
    return mKey[2];
}

bool cTSStringSet::SetType(uint32_t type)
{
    mKey[0] = type;
    return true;
}

bool cTSStringSet::SetGroup(uint32_t group)
{
    mKey[1] = group;
    return true;
}

bool cTSStringSet::SetInstance(uint32_t instance)
{
    mKey[2] = instance;
    return true;
}

uint32_t cTSStringSet::GetRefCount()
{
    return mRefCount;
}

// ---- cTSStringSetAdapters (for cTSStringSet.cpp methods) ----

cTSStringSet *__fastcall cTSStringSetAdapters::Construct(Self *self, void *)
{
    return ::new (self) Self();
}

void __fastcall cTSStringSetAdapters::Destruct(Self *self, void *)
{
    self->Self::~Self();
}

cTSStringSet *__fastcall cTSStringSetAdapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}

bool __fastcall cTSStringSetAdapters::QueryInterface(Self *self, void *, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return self->Self::QueryInterface(riid, out);
}

uint32_t __fastcall cTSStringSetAdapters::Release(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::Release();
}

void __fastcall cTSStringSetAdapters::Clear(Self *self, void *)
{
    [[msvc::forceinline_calls]] self->Self::Clear();
}

void __fastcall cTSStringSetAdapters::SetInstance(Self *self, void *, int16_t instance)
{
    [[msvc::forceinline_calls]] self->Self::SetInstance(instance);
}

void __fastcall cTSStringSetAdapters::SetKey(Self *self, void *, const uint32_t *key)
{
    [[msvc::forceinline_calls]] self->Self::SetKey(key);
}

uint32_t __fastcall cTSStringSetAdapters::LoadFromFile(Self *self, void *, cITSObjectFileRef *file, uint32_t instance)
{
    [[msvc::forceinline_calls]] return self->Self::LoadFromFile(file, instance);
}

uint32_t __fastcall cTSStringSetAdapters::SaveToFile(Self *self, void *, cITSObjectFileRef *file, uint32_t instance)
{
    [[msvc::forceinline_calls]] return self->Self::SaveToFile(file, instance);
}

// ---- cTSResourceFactoryStringSet (STR# and CTSS) ----

cTSResourceFactoryStringSet *cTSResourceFactoryStringSet::Create()
{
    return new cTSResourceFactoryStringSet();
}

bool cTSResourceFactoryStringSet::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != kIid) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cTSResourceFactoryStringSet::AddRef()
{
    return ++mRefCount;
}

uint32_t cTSResourceFactoryStringSet::Release()
{
    if (mRefCount <= 1) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

bool cTSResourceFactoryStringSet::Read(cIGZUnknown *, cIGZUnknown *)
{
    return false;
}

cTSResourceFactoryStringSet *__fastcall cTSResourceFactoryStringSetAdapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}
