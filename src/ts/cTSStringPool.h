#pragma once
#include "rz/cRZRefCount.h"
#include "rz/nGZLog.h"
#include "ts/cITSStringPool.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <unordered_map>

// cTSStringPool (framework class 0xf074e038, interface cITSStringPool 0xf074e02a, size 0x30):
// Reference-counted pool of unique null-terminated strings allocated via RZMemory::Malloc/Free and indexed by
// nGZLog::HashChars / strcmp. With kFlagKeepUnused (1) set, entries whose refcount reaches 0 stay until PurgeUnused.
// RVAs are 1.18.0.187.
class cTSStringPool : public cITSStringPool, public cRZUnknown {
public:
    static constexpr uint32_t kVTable = 0xeb9ed0;        // cITSStringPool (+0), 9 slots
    static constexpr uint32_t kUnknownVTable = 0xeb9ef8; // cRZUnknown (+4), 6 slots
    static constexpr uint32_t kClassId = cITSStringPool::kClassId;
    static constexpr uint32_t kIid = cITSStringPool::kIid;
    static constexpr uint32_t kFlagKeepUnused = 1;

    struct Entry {
        const char *text = nullptr;
        int32_t refCount = 0;
    };
    struct CStringHash {
        size_t operator()(const char *text) const noexcept { return nGZLog::HashChars(text); }
    };
    struct CStringEqual {
        bool operator()(const char *a, const char *b) const noexcept { return std::strcmp(a, b) == 0; }
    };
    using EntryMap = std::unordered_map<const char *, Entry, CStringHash, CStringEqual>;

    cTSStringPool();           // 0xcd8e20
    ~cTSStringPool() override; // 0xcd8f70 body; deleting destructor 0xcd8fe0 (+4 thunk 0xcd8fcb)
    cTSStringPool(const cTSStringPool &) = delete;
    cTSStringPool &operator=(const cTSStringPool &) = delete;

    static cITSStringPool *Create(); // 0xcd9000 (cdecl): COM factory for kClassId

    // cIGZUnknown (shared across +0 and +4; +4 QueryInterface uses adjustor thunk 0xcd923a).
    bool QueryInterface(uint32_t riid, void **out) override; // 0xcd9210
    uint32_t AddRef() override { return cRZUnknown::AddRef(); }
    uint32_t Release() override { return cRZUnknown::Release(); }

    // cITSStringPool (+0).
    bool HasFlags(uint32_t flags) override;              // slot 3, 0xcd9200
    void SetFlags(uint32_t flags) override;              // slot 4, 0xcd92c0
    void PurgeUnused() override;                         // slot 5, 0xcd9070
    const char *Intern(const char *text) override;       // slot 6, 0xcd9150
    void ReleaseString(const char *pooled) override;     // slot 7, 0xcd9250
    cTSPooledString Acquire(const char *text) override;  // slot 8, 0xcd9120

    // Internal lookup/insert helper shared by Intern and Acquire.
    Entry *AcquireEntry(const char *text); // 0xcd9160

    EntryMap mEntries;   // +0x0c (0x20 bytes)
    uint32_t mFlags = 0; // +0x2c
};

static_assert(sizeof(cTSStringPool::Entry) == 8, "cTSStringPool::Entry layout");
static_assert(sizeof(cTSStringPool::EntryMap) == 0x20, "cTSStringPool::EntryMap layout");
static_assert(sizeof(cTSStringPool) == 0x30, "cTSStringPool layout");
static_assert(offsetof(cTSStringPool, mEntries) == 0x0c, "cTSStringPool::mEntries offset");
static_assert(offsetof(cTSStringPool, mFlags) == 0x2c, "cTSStringPool::mFlags offset");

struct cTSStringPoolAdapters {
    static cTSStringPool *__fastcall Construct(cTSStringPool *self, void *);
    static void __fastcall Destruct(cTSStringPool *self, void *);
    static cTSStringPool *__fastcall DeletingDestructor(cTSStringPool *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(cTSStringPool *self, void *, uint32_t riid, void **out);
    static bool __fastcall HasFlags(cTSStringPool *self, void *, uint32_t flags);
    static void __fastcall SetFlags(cTSStringPool *self, void *, uint32_t flags);
    static void __fastcall PurgeUnused(cTSStringPool *self, void *);
    static const char *__fastcall Intern(cTSStringPool *self, void *, const char *text);
    static void __fastcall ReleaseString(cTSStringPool *self, void *, const char *pooled);
    static cTSPooledString *__fastcall Acquire(cTSStringPool *self, void *, cTSPooledString *out, const char *text);
    static cTSStringPool::Entry *__fastcall AcquireEntry(cTSStringPool *self, void *, const char *text);
};
