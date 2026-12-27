#pragma once
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cIGZUnknown.h"
#include "ts/cTSDirectoryCache.h"

#include <cstddef>
#include <cstdint>

class cIGZString;
class cITSPersistDBRecord;

// cITSObjectFileRef (interface id 0xeb54e473): a handle on one package file (one resource group of the persist system),
// through which the game opens, names, writes and deletes the package's records by type and instance, or by the name
// a record carries in its header. Made by the COM director (class 0x0b54e37d, cTSObjectFileRef::Create). Slot order from
// the game's table 0xda6d14.
//
// Results: the int32_t slots answer 0 on success, -0x62 when the package (or the record's segment) is not found, -0x60
// when it cannot be written and -0x5e (AddRecord) when no writable segment holds the key. The record slots answer the
// cITSPersistDBRecord face, AddRef'd.
class cITSObjectFileRef : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xeb54e473;

    // Creates the package file when it does not exist and adds it to the persist system. -1 when it already existed.
    virtual int32_t CreatePackageFile(cIGZString *path) = 0;                       // slot 3
    // Forgets the package's cached resources, releases its segments and deletes the file.
    virtual int32_t DeletePackageFile(cIGZString *path) = 0;                       // slot 4
    // Binds to a group (mode: kModeCreate and the like, kept in 4 bits); -0x62 when no segment holds the group.
    virtual int32_t Open(uint32_t group, uint32_t mode) = 0;                       // slot 5
    // Binds to the package of a file path (the file's group), creating it with kModeCreate.
    virtual int32_t BindFile(cIGZString *path, uint32_t mode) = 0;                 // slot 6
    virtual int32_t Reopen() = 0;                                                  // slot 7: Open(GetGroup(), 0)
    // Clears the open flag and flushes the package's segments; with `purge`, forgets their resources and closes them.
    virtual int32_t Close(bool purge) = 0;                                         // slot 8
    virtual bool HasWritableSegment() = 0;                                         // slot 9
    virtual uint32_t GetPackedFileKind() = 0;                                      // slot 10: the segments' kind
    virtual uint32_t GetGroup() = 0;                                               // slot 11
    // "+" and the path of the first segment that has one; -0x62 (and empty) when none has.
    virtual int32_t GetPath(cIGZString *out) = 0;                                  // slot 12
    virtual void GetFileName(cIGZString *out) = 0;                                 // slot 13: the path without extension
    virtual int32_t GetDisplayName(cIGZString *out) = 0;                           // slot 14: SetName's, or the file's
    virtual void SetName(cIGZString *name) = 0;                                    // slot 15
    virtual bool IsOpen() = 0;                                                     // slot 16
    virtual uint32_t GetPackedFileGroup() = 0;                                     // slot 17
    virtual bool OpenRecordByKey(const cGZPersistResourceKey *key, cITSPersistDBRecord **out) = 0; // slot 18
    virtual bool OpenRecord(uint32_t type, uint32_t instance, cITSPersistDBRecord **out) = 0;      // slot 19
    virtual bool GetResourceName(uint32_t type, uint32_t instance, cIGZString *out) = 0;           // slot 20
    virtual bool OpenRecordByName(uint32_t type, cIGZString *name, cITSPersistDBRecord **out) = 0; // slot 21
    virtual bool GetInstanceForName(uint32_t type, cIGZString *name, uint16_t *out) = 0;           // slot 22
    virtual void GetRecordName(cITSPersistDBRecord *record, cIGZString *out) = 0;                   // slot 23
    virtual void GetRecordInstance(cITSPersistDBRecord *record, uint16_t *out) = 0;                 // slot 24
    virtual void GetRecordType(cITSPersistDBRecord *record, uint32_t *out) = 0;                     // slot 25
    // Turns `name` into one no record of the type has yet: the name with 1, 2, ... appended.
    virtual void MakeUniqueName(uint32_t type, cIGZString *name) = 0;                               // slot 26
    // Writes a copy of `record` (named `name`, its header 0x40 bytes) into the package as (type, instance).
    virtual int32_t AddRecord(cITSPersistDBRecord *record, uint32_t type, uint32_t instance, cIGZString *name,
                              uint32_t flags) = 0;                                                  // slot 27
    virtual int32_t CommitRecord(cITSPersistDBRecord *record) = 0;                                  // slot 28
    virtual int32_t DeleteRecord(cITSPersistDBRecord *record) = 0;                                  // slot 29
    // Rekeys and renames `record`, then CommitRecord.
    virtual int32_t CommitRecordAs(cITSPersistDBRecord *record, uint32_t type, uint32_t instance, cIGZString *name,
                                   uint32_t flags) = 0;                                             // slot 30
    virtual ~cITSObjectFileRef() = default;                                                         // slot 31

    static constexpr uint32_t kModeCreate = 1; // BindFile: create the package when it is missing
};

// cTSObjectFileRef (0x10 bytes, the game's vtable 0xda6d14).
class cTSObjectFileRef : public cITSObjectFileRef {
public:
    static constexpr uint32_t kVTable = 0xda6d14;
    static constexpr uint32_t kClassId = 0x0b54e37d;

    static cITSObjectFileRef *__cdecl Create(); // 0x1f2a00, the COM director's factory

    cTSObjectFileRef();
    ~cTSObjectFileRef() override; // slot 31 (0x1f20e0, the deleting destructor)

    bool QueryInterface(uint32_t riid, void **out) override; // 0x1f40d0
    uint32_t AddRef() override;                              // 0x1f24c0
    uint32_t Release() override;                             // 0x1f4100

    int32_t CreatePackageFile(cIGZString *path) override;                       // 0x1f24e0
    int32_t DeletePackageFile(cIGZString *path) override;                       // 0x1f2670
    int32_t Open(uint32_t group, uint32_t mode) override;                       // 0x1f3fa0
    int32_t BindFile(cIGZString *path, uint32_t mode) override;                 // 0x1f3d40
    int32_t Reopen() override;                                                  // 0x1f4220
    int32_t Close(bool purge) override;                                         // 0x1f42f0
    bool HasWritableSegment() override;                                         // 0x1f4440
    uint32_t GetPackedFileKind() override;                                      // 0x1f3350
    uint32_t GetGroup() override;                                               // 0x147a30 (shared, not hooked)
    int32_t GetPath(cIGZString *out) override;                                  // 0x1f3030
    void GetFileName(cIGZString *out) override;                                 // 0x1f2d70
    int32_t GetDisplayName(cIGZString *out) override;                           // 0x1f38b0
    void SetName(cIGZString *name) override;                                    // 0x1f4090
    bool IsOpen() override;                                                     // 0x1f4430
    uint32_t GetPackedFileGroup() override;                                     // 0x1f3420
    bool OpenRecordByKey(const cGZPersistResourceKey *key, cITSPersistDBRecord **out) override; // 0x1f2a60
    bool OpenRecord(uint32_t type, uint32_t instance, cITSPersistDBRecord **out) override;      // 0x1f2c20
    bool GetResourceName(uint32_t type, uint32_t instance, cIGZString *out) override;           // 0x1f3390
    bool OpenRecordByName(uint32_t type, cIGZString *name, cITSPersistDBRecord **out) override; // 0x1f2c60
    bool GetInstanceForName(uint32_t type, cIGZString *name, uint16_t *out) override;           // 0x1f3240
    void GetRecordName(cITSPersistDBRecord *record, cIGZString *out) override;                   // 0x1f3360
    void GetRecordInstance(cITSPersistDBRecord *record, uint16_t *out) override;                 // 0x1f3220
    void GetRecordType(cITSPersistDBRecord *record, uint32_t *out) override;                     // 0x1f3b50
    void MakeUniqueName(uint32_t type, cIGZString *name) override;                               // 0x1f28f0
    int32_t AddRecord(cITSPersistDBRecord *record, uint32_t type, uint32_t instance, cIGZString *name,
                      uint32_t flags) override;                                                  // 0x1f2150
    int32_t CommitRecord(cITSPersistDBRecord *record) override;                                  // 0x1f4560
    int32_t DeleteRecord(cITSPersistDBRecord *record) override;                                  // 0x1f4120
    int32_t CommitRecordAs(cITSPersistDBRecord *record, uint32_t type, uint32_t instance, cIGZString *name,
                           uint32_t flags) override;                                             // 0x1f4230

    // 0x1f3440: the package's named resources from the directory cache, read from the package on first use.
    cTSDirectoryCache::Listing *GetListing();

    uint32_t mGroup = 0;           // +0x04
    const char *mName = nullptr;   // +0x08: pooled (ObjectStringPool), SetName's
    uint16_t mOpen : 1;            // +0x0c bit 0
    uint16_t mMode : 4;            // bits 1-4: Open's and BindFile's mode
    uint16_t mUnused : 9;          // bits 5-13: never written by the game
    uint16_t mKind : 2;            // bits 14-15: the kind of the last segment with an ITS face
    uint16_t mRefCount = 0;        // +0x0e
};
static_assert(sizeof(cTSObjectFileRef) == 0x10, "the size the factory allocates and the deleting destructor frees");
static_assert(offsetof(cTSObjectFileRef, mGroup) == 4, "layout");
static_assert(offsetof(cTSObjectFileRef, mName) == 8, "layout");
static_assert(offsetof(cTSObjectFileRef, mRefCount) == 0xe, "layout");

