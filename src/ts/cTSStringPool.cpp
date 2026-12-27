#include "ts/cTSStringPool.h"

#include "rz/RZMemory.h"

#include <cstring>
#include <new>

// 0xcd9000.
cITSStringPool *cTSStringPool::Create()
{
    return new (std::nothrow) cTSStringPool;
}

// 0xcd8e20.
cTSStringPool::cTSStringPool() = default;

// 0xcd8f70.
cTSStringPool::~cTSStringPool()
{
    // Only refcount-0 entries are freed via PurgeUnused; still-live entries are dropped from the map without freeing
    // their string buffers (matches 0xcd8f70).
    cTSStringPool::PurgeUnused();
    mEntries.clear();
}

// 0xcd9210.
bool cTSStringPool::QueryInterface(uint32_t riid, void **out)
{
    if (riid == cITSStringPool::kIid) {
        *out = static_cast<cITSStringPool *>(this);
        AddRef();
        return true;
    }
    return cRZUnknown::QueryInterface(riid, out);
}

// 0xcd9200.
bool cTSStringPool::HasFlags(uint32_t flags)
{
    return (mFlags & flags) != 0;
}

// 0xcd92c0.
void cTSStringPool::SetFlags(uint32_t flags)
{
    mFlags |= flags;
}

// 0xcd9070.
void cTSStringPool::PurgeUnused()
{
    for (auto it = mEntries.begin(); it != mEntries.end();) {
        if (it->second.refCount == 0) {
            const char *const text = it->second.text;
            it = mEntries.erase(it);
            RZMemory::Free(const_cast<char *>(text));
        } else {
            ++it;
        }
    }
}

// 0xcd9160.
cTSStringPool::Entry *cTSStringPool::AcquireEntry(const char *text)
{
    const auto it = mEntries.find(text);
    if (it != mEntries.end()) {
        ++it->second.refCount;
        return &it->second;
    }
    const uint32_t size = static_cast<uint32_t>(std::strlen(text) + 1);
    // ORIGINAL-BUG (0xcd9160): RZMemory::Malloc return is unchecked before memcpy (matches original).
    char *const copy = static_cast<char *>(RZMemory::Malloc(size));
    std::memcpy(copy, text, size);
    Entry &entry = mEntries[copy];
    entry.text = copy;
    ++entry.refCount;
    return &entry;
}

// 0xcd9150.
const char *cTSStringPool::Intern(const char *text)
{
    return AcquireEntry(text)->text;
}

// 0xcd9250.
void cTSStringPool::ReleaseString(const char *pooled)
{
    const auto it = mEntries.find(pooled);
    // ORIGINAL-BUG (0xcd9250): original decrements the table sentinel on an unpooled string (UB); guarded here.
    if (it == mEntries.end()) return;
    --it->second.refCount;
    if ((mFlags & kFlagKeepUnused) == 0 && it->second.refCount == 0) {
        const char *const text = it->second.text;
        mEntries.erase(it);
        RZMemory::Free(const_cast<char *>(text));
    }
}

// 0xcd9120.
cTSPooledString cTSStringPool::Acquire(const char *text)
{
    Entry *const entry = AcquireEntry(text);
    return cTSPooledString(entry->text, this, &entry->refCount);
}

// ---- adapters ----

cTSStringPool *__fastcall cTSStringPoolAdapters::Construct(cTSStringPool *self, void *)
{
    return new (self) cTSStringPool;
}

void __fastcall cTSStringPoolAdapters::Destruct(cTSStringPool *self, void *)
{
    [[msvc::forceinline_calls]] self->cTSStringPool::~cTSStringPool();
}

cTSStringPool *__fastcall cTSStringPoolAdapters::DeletingDestructor(cTSStringPool *self, void *, uint32_t flags)
{
    constexpr uint32_t kDeleteFlag = 1;
    [[msvc::forceinline_calls]] self->cTSStringPool::~cTSStringPool();
    if (flags & kDeleteFlag) ::operator delete(self, sizeof(cTSStringPool));
    return self;
}

bool __fastcall cTSStringPoolAdapters::QueryInterface(cTSStringPool *self, void *, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return self->cTSStringPool::QueryInterface(riid, out);
}

bool __fastcall cTSStringPoolAdapters::HasFlags(cTSStringPool *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] return self->cTSStringPool::HasFlags(flags);
}

void __fastcall cTSStringPoolAdapters::SetFlags(cTSStringPool *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cTSStringPool::SetFlags(flags);
}

void __fastcall cTSStringPoolAdapters::PurgeUnused(cTSStringPool *self, void *)
{
    [[msvc::forceinline_calls]] self->cTSStringPool::PurgeUnused();
}

const char *__fastcall cTSStringPoolAdapters::Intern(cTSStringPool *self, void *, const char *text)
{
    [[msvc::forceinline_calls]] return self->cTSStringPool::Intern(text);
}

void __fastcall cTSStringPoolAdapters::ReleaseString(cTSStringPool *self, void *, const char *pooled)
{
    [[msvc::forceinline_calls]] self->cTSStringPool::ReleaseString(pooled);
}

cTSPooledString *__fastcall cTSStringPoolAdapters::Acquire(cTSStringPool *self, void *, cTSPooledString *out,
                                                           const char *text)
{
    return new (out) cTSPooledString(self->cTSStringPool::Acquire(text));
}

cTSStringPool::Entry *__fastcall cTSStringPoolAdapters::AcquireEntry(cTSStringPool *self, void *, const char *text)
{
    [[msvc::forceinline_calls]] return self->cTSStringPool::AcquireEntry(text);
}
