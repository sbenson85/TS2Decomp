#pragma once
#include "game/owned.h"
#include "gz/cIGZPersistDBSegment.h"
#include "rz/cRZCriticalSection.h"

#include <cstddef>
#include <cstdint>

// cGZPersistDBSegment: the base of the database segments (packed files, directories) that make up the game's resource
// database. It owns the reference count, the lock, the segment cache and the namespace, and implements the record slots
// of cIGZPersistDBSegment as locked forwarders to its protected Do* virtuals, which the subclasses implement. The
// game's table is 0xe5e8c4 (50 slots); the object is 0x18 bytes. RVAs are 1.18.0.187.
class cGZPersistDBSegment : public cIGZPersistDBSegment {
public:
    static constexpr uint32_t kVTable = 0xe5e8c4;
    static const void *OwnVTable(); // ours (vtable pairs, tests/vt_pairs.cpp)
    static constexpr uint32_t kIdUnknown = 1;

    // 0x99b790: no references, no cache, no namespace.
    cGZPersistDBSegment();
    // Slot 33 (deleting, 0x99b990; body 0x99b8e0): releases the namespace, then the cache (neither pointer cleared).
    virtual ~cGZPersistDBSegment();

    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0x99cf70: kIID or 1, AddRef through slot 1
    uint32_t AddRef() override;                              // slot 1, 0x99ba50
    uint32_t Release() override;                             // slot 2, 0x99d070: at zero, Destroy (slot 34)
    bool Shutdown() override;                                // slot 4, 0x99de70: drops the namespace, then the cache
    bool Lock() override;                                    // slot 13, 0x99cef0
    bool Unlock() override;                                  // slot 14, 0x99def0
    void SetSegmentCache(cIGZUnknown *cache) override;       // slot 17, 0x1d4540: AddRef the new, Release the old

    // Slots 18..32: each takes the lock around the matching Do* slot (the arguments passed on in order).
    uint32_t GetRecordCount(cIGZPersistResourceKeyFilter *filter) override;                           // 18, 0x99ce10
    uint32_t GetResourceKeyList(cIGZPersistResourceKeyList *list,
                                cIGZPersistResourceKeyFilter *filter) override;                       // 19, 0x99ce70
    bool TestForRecord(const cGZPersistResourceKey &key) override;                                    // 20, 0x99deb0
    uint32_t GetRecordSize(const cGZPersistResourceKey &key) override;                                // 21, 0x99ce40
    bool OpenRecord(const cGZPersistResourceKey &key, cIGZPersistDBRecord **out, uint32_t mode) override; // 22, 0x99cf00
    bool CreateNewRecord(const cGZPersistResourceKey &key, cIGZPersistDBRecord **out) override;       // 23, 0x99bad0
    bool CloseRecord(cIGZPersistDBRecord *record) override;                                           // 24, 0x99ba90
    bool AbortRecord(cIGZPersistDBRecord *record) override;                                           // 25, 0x99ba10
    bool DeleteRecord(const cGZPersistResourceKey &key) override;                                     // 26, 0x99bb10
    uint32_t ReadRecord(const cGZPersistResourceKey &key, void *data, uint32_t *size) override;      // 27, 0x99d010
    bool WriteRecord(const cGZPersistResourceKey &key, const void *data, uint32_t size) override;     // 28, 0x99df00
    uint32_t GetSegmentChangeID() override;                                                           // 29, 0x99ceb0
    bool GetRecordChangeID(const cGZPersistResourceKey &key, uint32_t *changeId) override;            // 30, 0x99cdd0
    void SetNamespace(cIGZUnknown *ns) override;                                                      // 31, 0x99dd70
    bool GetNamespace(cIGZUnknown **out) override;                                                    // 32, 0x99cd90

    // Slot 34, 0x99bba0: what Release runs at zero (delete this, through slot 33).
    virtual void Destroy();

protected:
    // The record operations (35..45, pure in the game's table) and the change-id and namespace hooks (46..49), called
    // under the lock by the slots above.
    virtual bool DoTestForRecord(const cGZPersistResourceKey &key) = 0;                                  // 35
    virtual uint32_t DoGetRecordSize(const cGZPersistResourceKey &key) = 0;                              // 36
    virtual bool DoOpenRecord(const cGZPersistResourceKey &key, cIGZPersistDBRecord **out, uint32_t mode) = 0; // 37
    virtual bool DoCreateNewRecord(const cGZPersistResourceKey &key, cIGZPersistDBRecord **out) = 0;     // 38
    virtual bool DoCloseRecord(cIGZPersistDBRecord *record) = 0;                                         // 39
    virtual bool DoAbortRecord(cIGZPersistDBRecord *record) = 0;                                         // 40
    virtual bool DoDeleteRecord(const cGZPersistResourceKey &key) = 0;                                   // 41
    virtual uint32_t DoReadRecord(const cGZPersistResourceKey &key, void *data, uint32_t *size) = 0;    // 42
    virtual bool DoWriteRecord(const cGZPersistResourceKey &key, const void *data, uint32_t size) = 0;   // 43
    virtual uint32_t DoGetRecordCount(cIGZPersistResourceKeyFilter *filter) = 0;                         // 44
    virtual uint32_t DoGetResourceKeyList(cIGZPersistResourceKeyList *list,
                                          cIGZPersistResourceKeyFilter *filter) = 0;                     // 45
    virtual uint32_t DoGetSegmentChangeID();                                          // 46 (folded): 0
    virtual bool DoGetRecordChangeID(const cGZPersistResourceKey &key, uint32_t *changeId); // 47, 0x99bb70: 0 when present
    virtual void DoSetNamespace(cIGZUnknown *ns);    // 48 (0x4b8e40, folded across 10 classes): AddRef new, Release old
    virtual bool DoGetNamespace(cIGZUnknown **out);  // 49, 0x99bb50: the namespace with a reference added

    int32_t mRefCount = 0;                   // +0x04 (RZAtomicAdd)
    cRZCriticalSection mLock;                // +0x08
    cIGZUnknown *mSegmentCache = nullptr;    // +0x10 (type not identified yet)
    cIGZUnknown *mNamespace = nullptr;       // +0x14 (a cIGZPersistDBSegmentNamespace)

    friend struct cGZPersistDBSegmentLayoutCheck;
    friend struct cGZPersistDBSegmentAdapters;
};

struct cGZPersistDBSegmentLayoutCheck {
    static_assert(offsetof(cGZPersistDBSegment, mRefCount) == 4, "refcount at +4");
    static_assert(offsetof(cGZPersistDBSegment, mLock) == 8, "lock at +8");
    static_assert(offsetof(cGZPersistDBSegment, mSegmentCache) == 0x10, "cache at +0x10");
    static_assert(offsetof(cGZPersistDBSegment, mNamespace) == 0x14, "namespace at +0x14");
    static_assert(sizeof(cGZPersistDBSegment) == 0x18, "the size 0x99b990 frees");
};

extern "C" const OwnedVTable ts2_cGZPersistDBSegment_vftable;
extern "C" const uint8_t cGZPersistDBSegment_Constructor; // cGZPersistDBSegment(), for the 0x99b790 row
extern "C" const uint8_t cGZPersistDBSegment_Destructor;  // ~cGZPersistDBSegment, for the 0x99b8e0 row
inline const void *cGZPersistDBSegment::OwnVTable() { return &ts2_cGZPersistDBSegment_vftable; }

// The hook rows' entry points (__thiscall bodies as __fastcall with the unused edx): each runs our member, qualified, on
// the object it is given, so the slots the body calls go through the object's own table.
struct cGZPersistDBSegmentAdapters {
    using Key = cGZPersistResourceKey;
    using Record = cIGZPersistDBRecord;
    using Filter = cIGZPersistResourceKeyFilter;
    static bool __fastcall QueryInterface(cGZPersistDBSegment *self, void *, uint32_t riid, void **out);
    static uint32_t __fastcall Release(cGZPersistDBSegment *self, void *);
    static bool __fastcall Shutdown(cGZPersistDBSegment *self, void *);
    static bool __fastcall Lock(cGZPersistDBSegment *self, void *);
    static bool __fastcall Unlock(cGZPersistDBSegment *self, void *);
    static void __fastcall SetSegmentCache(cGZPersistDBSegment *self, void *, cIGZUnknown *cache);
    static uint32_t __fastcall GetRecordCount(cGZPersistDBSegment *self, void *, Filter *filter);
    static uint32_t __fastcall GetResourceKeyList(cGZPersistDBSegment *self, void *, cIGZPersistResourceKeyList *list,
                                                  Filter *filter);
    static bool __fastcall TestForRecord(cGZPersistDBSegment *self, void *, const Key &key);
    static uint32_t __fastcall GetRecordSize(cGZPersistDBSegment *self, void *, const Key &key);
    static bool __fastcall OpenRecord(cGZPersistDBSegment *self, void *, const Key &key, Record **out, uint32_t mode);
    static bool __fastcall CreateNewRecord(cGZPersistDBSegment *self, void *, const Key &key, Record **out);
    static bool __fastcall CloseRecord(cGZPersistDBSegment *self, void *, Record *record);
    static bool __fastcall AbortRecord(cGZPersistDBSegment *self, void *, Record *record);
    static bool __fastcall DeleteRecord(cGZPersistDBSegment *self, void *, const Key &key);
    static uint32_t __fastcall ReadRecord(cGZPersistDBSegment *self, void *, const Key &key, void *data, uint32_t *size);
    static bool __fastcall WriteRecord(cGZPersistDBSegment *self, void *, const Key &key, const void *data, uint32_t size);
    static uint32_t __fastcall GetSegmentChangeID(cGZPersistDBSegment *self, void *);
    static bool __fastcall GetRecordChangeID(cGZPersistDBSegment *self, void *, const Key &key, uint32_t *changeId);
    static void __fastcall SetNamespace(cGZPersistDBSegment *self, void *, cIGZUnknown *ns);
    static bool __fastcall GetNamespace(cGZPersistDBSegment *self, void *, cIGZUnknown **out);
    static cGZPersistDBSegment *__fastcall DeletingDestructor(cGZPersistDBSegment *self, void *, uint32_t flags);
    static void __fastcall Destroy(cGZPersistDBSegment *self, void *);
    static bool __fastcall DoGetRecordChangeID(cGZPersistDBSegment *self, void *, const Key &key, uint32_t *changeId);
    static void __fastcall DoSetNamespace(cGZPersistDBSegment *self, void *, cIGZUnknown *ns); // folded 0x4b8e40: tests only
    static bool __fastcall DoGetNamespace(cGZPersistDBSegment *self, void *, cIGZUnknown **out);
};

// Builds the base part of a hand-built segment at `memory` (the derived class then stores its own table over it).
inline cGZPersistDBSegment *ConstructPersistDBSegment(void *memory)
{
    using Ctor = cGZPersistDBSegment *(__thiscall *)(void *);
    return reinterpret_cast<Ctor>(const_cast<uint8_t *>(&cGZPersistDBSegment_Constructor))(memory);
}
