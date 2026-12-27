#pragma once
#include "game/owned.h"
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cIGZPersistResource.h"
#include "gz/cIGZSerializable.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "simantics/cTSTreeTableEntry.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSStringSet.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class cIGZOStream;
class cIGZPersistDBRecord;
class cIGZString;

// cTSTreeTable: an object's interaction table (resource type 'TTAB'): one cTSTreeTableEntry per pie-menu interaction, and
// the table's name. The rows' display names live beside it, in the string set of type 'TTAs' with the same group and
// instance: row i's name is string i + 1. RTTI: cITSTreeTable : cIGZSerializable : cIGZUnknown at +0 (vtable 0xdc45d0, 27
// slots), cIGZPersistResource at +4 (0xdc4640, 12 slots). 0x54 bytes. RVAs 1.18.0.187.
//
// Standalone shape (docs/standalone-shape.md): a real C++ class; the compiler emits both vtables. The game's constructor
// 0x430c40 is called by two functions only: the class factory 0x432820 (hooked to Create; registered by address in
// src/rz/COMDirectorData.cpp) and cTSPersistResourceFactoryTreeTable's slot 4 (our class). So every table carries our
// vtables and the game's slot functions are unreachable and trapped. Slots marked "folded" share one body with other
// classes.

// The table interface (iid 0xbb5a2041). Our names.
class cITSTreeTable : public cIGZSerializable {
public:
    virtual bool Init(uint32_t unidentified10) = 0;                                            // slot 6
    virtual uint32_t GetTableId() = 0;                                                         // slot 7
    virtual uint32_t GetUnidentified10() = 0;                                                  // slot 8
    virtual uint32_t GetCount() = 0;                                                           // slot 9
    virtual bool GetUnidentified0c() = 0;                                                      // slot 10
    virtual void SetUnidentified0c(bool value) = 0;                                            // slot 11
    virtual cITSTreeTableEntry *GetEntry(int32_t position) = 0;                                // slot 12
    virtual cITSTreeTableEntry *FindEntryByIndex(uint32_t index) = 0;                          // slot 13
    virtual cITSTreeTableEntry *FindEntryByTrees(int16_t checkTreeId, int16_t actionTreeId) = 0; // slot 14
    virtual uint32_t AddEntry(uint16_t checkTreeId, uint16_t actionTreeId) = 0;                // slot 15
    virtual uint32_t RemoveEntry(cITSTreeTableEntry *entry) = 0;                               // slot 16
    virtual void UnloadTrees() = 0;                                                            // slot 17
    virtual uint32_t DumpText(cIGZOStream *stream, uint32_t row) = 0;                          // slot 18
    virtual bool GetName(cIGZString *out) = 0;                                                 // slot 19
    virtual void SetName(const cIGZString &name) = 0;                                          // slot 20
    virtual bool ReadFrom(cIGZPersistDBRecord *record) = 0;                                    // slot 21
    virtual bool WriteTo(cIGZPersistDBRecord *record) = 0;                                     // slot 22
    virtual cIGZPersistResource *GetPersistResource() = 0;                                     // slot 23
    virtual cITSTreeTable *AsTreeTable() = 0;                                                  // slot 24
    virtual cITSTreeTable *AsTreeTable2() = 0;                                                 // slot 25
    virtual ~cITSTreeTable() noexcept(false) = default;                                        // slot 26
};

// Our vtables' addresses as link-time constants (cTSTreeTable.cpp, /alternatename).
extern "C" const OwnedVTable ts2_cTSTreeTable_vftable;
extern "C" const OwnedVTable ts2_cTSTreeTable_resource_vftable;

class cTSTreeTable : public cITSTreeTable, public cIGZPersistResource {
public:
    static constexpr uint32_t kVTable = 0xdc45d0, kResourceVTable = 0xdc4640; // the game's
    static const void *OwnVTable() { return &ts2_cTSTreeTable_vftable; }
    static const void *OwnResourceVTable() { return &ts2_cTSTreeTable_resource_vftable; }

    static constexpr uint32_t kClassId = 0x54544142;        // 'TTAB': the class id and the resource type
    static constexpr uint32_t kNamesType = 0x54544173;      // 'TTAs': the string set of the rows' names
    static constexpr uint32_t kInterfaceId = 0xbb5a2041;    // cITSTreeTable
    static constexpr uint32_t kSerializableId = 0xe4fda3d4; // cIGZSerializable
    static constexpr uint32_t kResourceId = 0x456b8f1d;     // cIGZPersistResource: the +4 face
    static constexpr uint32_t kFileVersion = 0x55;          // what Write stores
    static constexpr uint32_t kRecordNameSize = 0x40;       // the name's fixed room at the head of a record

    explicit cTSTreeTable(uint32_t unidentified10);             // 0x430c40 (ret 4)
    ~cTSTreeTable() noexcept(false) override;                   // slot 26: scalar deleting destructor 0x431220 (ret 4)
    cTSTreeTable(const cTSTreeTable &) = delete;
    cTSTreeTable &operator=(const cTSTreeTable &) = delete;
    static cTSTreeTable *Create();                              // 0x432820 (cdecl): the class factory, a table with 0

    bool QueryInterface(uint32_t riid, void **out) override;    // slot 0, 0x4339f0 (ret 8; the +4 face's thunk 0x433a42)
    uint32_t AddRef() override;                                 // slot 1, folded 0x145260
    uint32_t Release() override;                                // slot 2, 0x4343e0 (the +4 face's thunk 0x4343f7)
    bool Write(ifaces::cIGZOStream *stream) override;           // slot 3, 0x4356d0 (ret 4)
    bool Read(ifaces::cIGZIStream *stream) override;            // slot 4, 0x433b10 (ret 4, EH frame)
    uint32_t GetGZCLSID() override;                             // slot 5, 0x4328c0
    bool Init(uint32_t unidentified10) override;                // slot 6, 0x433680 (ret 4): forget file, key and +0xc
    uint32_t GetTableId() override;                             // slot 7, 0x433080: the resource face's GetInstance
    uint32_t GetUnidentified10() override;                      // slot 8, folded 0x149cf0
    uint32_t GetCount() override;                               // slot 9, folded 0x3a5a20
    bool GetUnidentified0c() override;                          // slot 10, folded 0x1b7090
    void SetUnidentified0c(bool value) override;                // slot 11, folded 0x1f0e90 (ret 4)
    cITSTreeTableEntry *GetEntry(int32_t position) override;    // slot 12, 0x433100 (ret 4): null when out of range
    cITSTreeTableEntry *FindEntryByIndex(uint32_t index) override; // slot 13, 0x432e60 (ret 4)
    cITSTreeTableEntry *FindEntryByTrees(int16_t checkTreeId, int16_t actionTreeId) override; // slot 14, 0x432ea0 (ret 8)
    uint32_t AddEntry(uint16_t checkTreeId, uint16_t actionTreeId) override; // slot 15, 0x431410 (ret 8, EH frame)
    uint32_t RemoveEntry(cITSTreeTableEntry *entry) override;   // slot 16, 0x434420 (ret 4, EH frame)
    void UnloadTrees() override;                                // slot 17, 0x431560: every row forgets its recent uses
    uint32_t DumpText(cIGZOStream *stream, uint32_t row) override; // slot 18, 0x431fd0 (ret 8): the next free row number
    bool GetName(cIGZString *out) override;                     // slot 19, folded 0x4330c0 (ret 4)
    void SetName(const cIGZString &name) override;              // slot 20, 0x435370 (tail call, ret 4)
    bool ReadFrom(cIGZPersistDBRecord *record) override;        // slot 21, 0x434520 (ret 4, EH frame)
    bool WriteTo(cIGZPersistDBRecord *record) override;         // slot 22, 0x434ab0 (ret 4, EH frame)
    cIGZPersistResource *GetPersistResource() override;         // slot 23, folded 0x1c04e0
    cITSTreeTable *AsTreeTable() override;                      // slot 24, folded 0x1413e0
    cITSTreeTable *AsTreeTable2() override;                     // slot 25, folded 0x1413e0

    cGZPersistResourceKey GetKey() override;                    // +4 slot 3, 0x4330a0
    bool SetKey(const cGZPersistResourceKey &key) override;     // +4 slot 4, 0x4352a0 (ret 4)
    uint32_t GetType() override;                                // +4 slot 5, folded 0x1674b0
    uint32_t GetGroup() override;                               // +4 slot 6, folded 0x1674c0
    uint32_t GetInstance() override;                            // +4 slot 7, folded 0x1674d0
    bool SetType(uint32_t type) override;                       // +4 slot 8, folded 0x4355d0
    bool SetGroup(uint32_t group) override;                     // +4 slot 9, folded 0x435250
    bool SetInstance(uint32_t instance) override;               // +4 slot 10, folded 0x435290
    uint32_t GetRefCount() override;                            // +4 slot 11, folded 0x147a30

    // WriteTo's two steps that save the rows' names (no slots).
    bool SaveNames(cITSObjectFileRef &file, uint32_t instance);       // 0x431590 (ret 8, EH frame)
    bool StoreEntryNames(cITSObjectFileRef &file, uint32_t instance); // 0x434c40 (ret 8, EH frame)

private:
    using StringSetRef = cRZAutoRefCount<cITSStringSet>;

    // Read's two file layouts share this: `count` new rows, each reading itself.
    void ReadEntries(ifaces::cIGZIStream *stream, int16_t count);
    // The row's name when the string set has none: its action tree's, or "?" and the tree's number.
    void NameAfterActionTree(cITSTreeTableEntry &entry);
    static bool FindNames(cITSObjectFileRef &file, uint32_t instance, StringSetRef &names);

public:
    // +0x00 vtable, +0x04 the resource face's vtable
    uint32_t mRefCount;                                        // +0x08
    // (The data members are public because the differential tests seed and compare them directly.)
    // UNKNOWN: a flag that construction (0x430c40) and Init (0x433680) clear, slot 11 (0x1f0e90) sets and slot 10 (0x1b7090)
    // reads; the file does not hold it, and no caller of the two slots is in src/.
    bool mUnidentified0c;                                      // +0x0c
    // UNKNOWN: a number given at construction (0 by the class factory) and by Init (0x10 by the persist resource factory). The
    // object module only walks a table where it is above 0, so there it tells a table read from a resource from an empty one.
    // In the original, Read and AddEntry call slot 8 and hand the number to each new row's constructor, which ignores it; ours
    // leave that call out (cTSTreeTableEntry's constructor takes no argument), so here only slot 8 reads it.
    uint32_t mUnidentified10;                                  // +0x10
    std::vector<cRZAutoRefCount<cITSTreeTableEntry>> mEntries; // +0x14
    cRZString mName;                                           // +0x20
    cGZPersistResourceKey mKey;                                // +0x40
    cRZAutoRefCount<cITSObjectFileRef> mFile;                  // +0x50: the object file the action trees' names come from
};
static_assert(sizeof(cTSTreeTable) == 0x54, "new 0x54 in 0x432820");
static_assert(offsetof(cTSTreeTable, mRefCount) == 0x08);
static_assert(offsetof(cTSTreeTable, mUnidentified0c) == 0x0c);
static_assert(offsetof(cTSTreeTable, mUnidentified10) == 0x10);
static_assert(offsetof(cTSTreeTable, mEntries) == 0x14);
static_assert(offsetof(cTSTreeTable, mName) == 0x20);
static_assert(offsetof(cTSTreeTable, mKey) == 0x40);
static_assert(offsetof(cTSTreeTable, mFile) == 0x50);
