#pragma once
#include "gz/cIGZSerializable.h"
#include "ts/cTSObjectFolder.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// The lot's object save table (lane MB, F4e): the resource the folder's ReadSaveTable / WriteSaveTable hand the persist
// system (catalogue slots 73 / 72), which reads or writes it through its cIGZSerializable slots. One record per saved
// object: who it was (GUID, save index, object type, name) and what it looked like when saved (two tree checks, the
// definition's attribute and array counts, its catalog string count), so a load can tell objects that are gone (kept as
// cTSMissingObject entries in the folder's list) from objects that changed (flagged through selector slot 59).
//
// RTTI ObjectSaveTypeTable (type descriptor 0x10a6308), bases cIGZSerializable, cIGZUnknown; vtable 0xdcd0c0 (7 slots).
// 0x14 bytes. The game builds it only on the stack of the folder's ReadSaveTable 0x4d46d0 and WriteSaveTable 0x4d49a0 (the
// vtable's other references are its destructors 0x4cf490 and 0x4cfb60), both ours: so in the standalone shape it is a real
// C++ class, the compiler emits its vtable, and nothing reaches the game's slot functions (in effect through callers).
//
// Record format (Write / Read; version 0x55 written, every older version read):
//   u32 class id 'objt', u32 version, u32 0
//   per entry, until a GUID of 0:
//     i32 GUID; v != 0: i32 tree check A, i32 tree check B; v >= 0x46: i32 attribute count (definition field 0x3a),
//     i32 array count (field 0x3b); v >= 0x47: i32 catalog string count; i16 save index; v > 1: i16 object type
//     (field 9); the catalog name (v >= 0x3f a GZ string, older a padded C string through the record, slot 20);
//     v >= 0x49: i32 tile flag (0 single tile, 3 multi-tile lead, 1 other part), i32 definition field 0xd0.
//   i32 0

class cITSObjectFileRef; // ts/cTSObjectFileRef.h
namespace ifaces {
class cIGZIStream;
class cIGZOStream;
class cITSObjectSelector;
class cITSPersistSystem;
} // namespace ifaces

// One GUID mapping of the package's translation table: `from` stands for `to`. 12 bytes.
struct GUIDPair {
    uint32_t from;
    uint32_t to;
    uint8_t visited; // Resolve's mark: each pair is followed once per call

    // 0xc0b801 (thiscall, ret 4): writes `from` and `to` as sint32; true when the stream has no error.
    bool Write(ifaces::cIGZOStream *stream);
    // 0xc0b6c0 (thiscall, ret 4): reads `from` and `to` as sint32; true when the stream has no error.
    bool Read(ifaces::cIGZIStream *stream);
};
static_assert(sizeof(GUIDPair) == 12);

// GUIDTranslation (RTTI bases cIGZSerializable at +0, std::vector<GUIDPair> at +4; vtable 0xdcc87c, 6 slots): the package's
// GUID translation table, built and filled by the folder (NewGuidTranslation, then ReadFrom) and by cTSLotCatalog.
class GUIDTranslation : public cIGZSerializable {
public:
    static constexpr uint32_t kClassId = 0x47746162;        // 'Gtab', GetGZCLSID
    static constexpr uint32_t kSerializableId = 0xe4fda3d4; // cIGZSerializable
    static constexpr uint32_t kRecordVersion = 0x55;

    // 0xc0b688 (slot 0, ret 8): 1 and cIGZSerializable give this, counted through slot 1; false otherwise.
    bool QueryInterface(uint32_t riid, void **out) override;
    uint32_t AddRef() override { return ++mRefCount; } // slot 1, shared 0x146a40
    // 0xc0b7bd (slot 2): at a count of 1 or less, destroys mPairs, deletes this (shares the host CRT heap with the game's
    // 0xc375ae operator new(0x14)) and returns 0; else decrements mRefCount.
    uint32_t Release() override;
    // 0xc0b82e (slot 3, ret 4): writes metadata (0x55), class id, version 0x55, 0, pair count, and each pair; true when no error.
    bool Write(ifaces::cIGZOStream *stream) override;
    // 0xc0b6ed (slot 4, ret 4): reads class id, version, 0, sets metadata (version), reads count and pairs; true when no error.
    bool Read(ifaces::cIGZIStream *stream) override;
    // 0xc0b663 (slot 5, 6 bytes): 'Gtab'.
    uint32_t GetGZCLSID() override;

    // 0xc0b617 (thiscall, ret 4): the id `id` translates to: every visited mark cleared, then, from the first pair on,
    // an unvisited pair from the current id is followed (marked, its `to` the new id) and the search starts over, until
    // no pair matches. A chain is followed to its end, and a cycle stops when it comes back to a used pair.
    uint32_t Resolve(uint32_t id);

    // 0xc0b669 (thiscall, ret 4): reads the table from `file`, where it is instance 1 of its type.
    void ReadFrom(cITSObjectFileRef *file);
    // 0xc0b7e4 (thiscall, ret 4): writes it there.
    void WriteTo(cITSObjectFileRef *file);

    std::vector<GUIDPair> mPairs; // +0x04
    uint32_t mRefCount = 0;       // +0x10
};
static_assert(sizeof(GUIDTranslation) == 0x14);
static_assert(offsetof(GUIDTranslation, mPairs) == 4 && offsetof(GUIDTranslation, mRefCount) == 0x10);

// A new GUID translation table, empty and counted once; null when the allocation failed.
GUIDTranslation *NewGuidTranslation();

// Non-virtual hook adapters for GUIDTranslation's virtual slots (original code at 0xc375ae still constructs objects with
// vtable 0xdcc87c, so its five own virtual slots are hooked at their RVAs without re-dispatching through the vtable).
struct GUIDTranslationAdapters {
    static bool __fastcall QueryInterface(GUIDTranslation *self, void *, uint32_t riid, void **out);
    static uint32_t __fastcall Release(GUIDTranslation *self, void *);
    static bool __fastcall Write(GUIDTranslation *self, void *, ifaces::cIGZOStream *stream);
    static bool __fastcall Read(GUIDTranslation *self, void *, ifaces::cIGZIStream *stream);
    static uint32_t __fastcall GetGZCLSID(GUIDTranslation *self, void *);
};

class ObjectSaveTypeTable : public cIGZSerializable {
public:
    static constexpr uint32_t kClassId = 0x6f626a74; // 'objt', GetGZCLSID
    static constexpr uint32_t kSerializableId = 0xe4fda3d4; // cIGZSerializable
    static constexpr uint32_t kRecordVersion = 0x55;

    // The folder's stack table: the folder (its objects and its finder face), the folder's missing-object list, the
    // translation (counted while the table holds it); count 1.
    ObjectSaveTypeTable(cTSObjectFolder *folder, FolderObjects *missing, GUIDTranslation *translation);
    ObjectSaveTypeTable(const ObjectSaveTypeTable &) = delete;
    ObjectSaveTypeTable &operator=(const ObjectSaveTypeTable &) = delete;
    // 0x4cf490 (slot 6 as 0x4cfb60 with the free): the translation released.
    virtual ~ObjectSaveTypeTable();

    // shared 0x4d4ba0 (slot 0, ret 8): 1 and cIGZSerializable give this, counted through slot 1; false otherwise.
    bool QueryInterface(uint32_t riid, void **out) override;
    uint32_t AddRef() override { return ++mRefCount; } // slot 1, shared 0x146a40
    // 0x4d55c0 (slot 2): at a count of 1 or less, delete this (slot 6 with 1) and 0; else the count, decremented.
    uint32_t Release() override;

    // 0x4d7040 (slot 3, ret 4): the record (format above) for the lot's objects, then the neighbourhood's; true when the
    // stream has no error.
    bool Write(ifaces::cIGZOStream *stream) override;
    // 0x4d4c30 (slot 4, ret 4): reads a record of any version: each entry's GUID through the translation, the folder's
    // object of that GUID given the saved index and flagged when it differs from the record; an entry without its object
    // (from 0x49 on, also one whose tile flag disagrees with the object's) becomes a missing object in the folder's list.
    // True when the stream has no error.
    bool Read(ifaces::cIGZIStream *stream) override;
    // 0x4d3350 (slot 5, 6 bytes): 'objt'.
    uint32_t GetGZCLSID() override;

    // 0x4d7180 (thiscall, ret 8): one object's entry (format above), none for an object without a save index.
    void WriteEntry(ifaces::cIGZOStream *stream, ifaces::cITSObjectSelector *object);

private:
    static uint32_t CatalogStringCount(ifaces::cITSObjectSelector *selector, ifaces::cITSPersistSystem *persist);
    cTSObjectFolder *mFolder;       // +0x04 (the folder's cITSBehaviorFinder face, its address)
    FolderObjects *mMissing;        // +0x08 the folder's missing objects (mLotScripts)
    GUIDTranslation *mTranslation;  // +0x0c counted
    uint32_t mRefCount;             // +0x10
};
static_assert(sizeof(ObjectSaveTypeTable) == 0x14);

// The hook entry for the destructor body 0x4cf490 (thiscall; the qualified call does no dispatch). The original's only
// references are the unwind funclets of the folder's ReadSaveTable / WriteSaveTable (both ours), and it is the only
// code that stores the game's vtable: hooked, no object can carry that vtable, which the slots' callers check rests on.
struct ObjectSaveTypeTableAdapters {
    static void __fastcall Destroy(ObjectSaveTypeTable *self, void *edx);
};
