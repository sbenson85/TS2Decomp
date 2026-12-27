#pragma once
#include "game/owned.h"
#include "gz/cGZPersistDBSegment.h"
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cIGZDBSegmentMultiPackedFiles.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <vector>

// cGZPersistDBSegmentMultiPackedFiles: a read-only database segment made of the DBPF .package files below a directory.
// Primary vtable 0xe60504 (50 slots, cGZPersistDBSegment); the cIGZDBSegmentMultiPackedFiles face at +0x18 has vtable
// 0xe605d0 (11 slots). 0x94 bytes. RVAs are 1.18.0.187.
//
// Each open package is held (one reference) in mItems, and mIndex maps every resource key to the package that has it.
// The record operations look the key up and forward to that package.
class cGZPersistDBSegmentMultiPackedFiles : public cGZPersistDBSegment, public cIGZDBSegmentMultiPackedFiles {
public:
    static constexpr uint32_t kVTable = 0xe60504;
    static constexpr uint32_t kSubVTable = 0xe605d0;
    static const void *OwnVTable();    // ours (vtable pairs, tests/vt_pairs.cpp)
    static const void *OwnSubVTable(); // the +0x18 face's
    static constexpr uint32_t kClassIdPackedFile = 0x086d4a89; // the COM class Open makes for each package

    // The game hashes a key by its instance.
    struct KeyHash {
        size_t operator()(const cGZPersistResourceKey &key) const { return key.instance; }
    };
    struct KeyEqual {
        bool operator()(const cGZPersistResourceKey &a, const cGZPersistResourceKey &b) const
        {
            return a.type == b.type && a.group == b.group && a.instance == b.instance && a.resource == b.resource;
        }
    };
    using Index = std::unordered_map<cGZPersistResourceKey, cIGZPersistDBSegment *, KeyHash, KeyEqual>;

    // 0x9b8df0: closed, no path, the pattern "*.dat", no packages.
    cGZPersistDBSegmentMultiPackedFiles();
    // Slot 33, 0x9b8ef0 (deleting): the members, then the base. The packages are not released here (Close does).
    ~cGZPersistDBSegmentMultiPackedFiles() override;
    static cGZPersistDBSegment *__cdecl Create(); // 0x9b30b0: a new one, not counted (the COM director's class 0x090f8619)

    // Slot 0, 0x9b9950: the own id answers the +0x18 face (AddRef through slot 1); others go to the base.
    bool QueryInterface(uint32_t riid, void **ppvObj) override;
    uint32_t AddRef() override { return cGZPersistDBSegment::AddRef(); }
    uint32_t Release() override { return cGZPersistDBSegment::Release(); }

    // cIGZPersistDBSegment. The constant answers below (slots 6, 8, 38, 41, 43 and so on) stand for folded shared_vf_*
    // bodies, which are not hooked.
    bool Init() override;                                    // slot 3 (folded)
    bool Shutdown() override;                                // slot 4, 0x9b9a60: Close when open, then the base's
    // Slot 5, 0x9b9670: refused for writing or without a path. Opens every file below the path that matches the
    // pattern as a package and indexes its keys. True when at least one opened.
    uint8_t Open(bool read, bool write) override;
    bool AutoOpen(bool, bool) override { return false; }     // slot 6 (folded)
    bool IsOpen() const override { return mOpen != 0; }      // slot 7 (folded)
    bool IsWritable() const override { return false; }       // slot 8 (folded)
    uint8_t Close() override;                                // slot 9, 0x9b91b0: closes and releases every package
    uint8_t Flush() override { return 1; }                   // slot 10 (folded)
    void GetPath(cIGZString &path) override;                 // slot 11, 0x9b9630
    bool SetPath(const cIGZString &path) override;           // slot 12, 0x9b9a20: refused while open
    uint32_t GetSegmentID() const override { return mSegmentID; } // slot 15 (folded)
    bool SetSegmentID(const uint32_t *id) override;          // slot 16, 0x9b9a50

    // cIGZDBSegmentMultiPackedFiles (the +0x18 face).
    cIGZString &SetPattern(const cIGZString &pattern) override; // 0x9b9a40
    // 0x9b9230: opens the package at `path` for writing and copies our packages' records that pass `filter` into it.
    // The number copied, or -1 when it could not be opened.
    uint32_t AddPackedFile(const cIGZString &path, cIGZPersistResourceKeyFilter *filter) override;
    // 0x9b92d0: copies the records of every package that pass `filter` into `other`; the number copied.
    uint32_t SumPackedFiles(cIGZPersistDBSegment *other, cIGZPersistResourceKeyFilter *filter) override;
    // 0x9b95c0: under the lock, the package holding `key` with a reference added; false when closed or not found.
    bool GetItem(const cGZPersistResourceKey &key, cIGZPersistDBSegment **out) override;
    uint32_t ItemCount() const override;                        // 0x9b9660
    cIGZPersistDBSegment *ItemAt(uint32_t index) const override; // 0x9b9650: no bounds check
    // 0x9b9020: `key` is found in `item` from now on (a later package replaces an earlier one). Null is ignored.
    void AddItem(const cGZPersistResourceKey &key, cIGZPersistDBSegment *item) override;
    // 0x9b99a0: forgets the key. The second argument is not read.
    void RemoveItem(const cGZPersistResourceKey &key, uint32_t unused) override;

protected:
    // The record operations: while open, forwarded to the package that has the key; false or 0 otherwise.
    bool DoTestForRecord(const cGZPersistResourceKey &key) override;     // 35, 0x9b9570
    uint32_t DoGetRecordSize(const cGZPersistResourceKey &key) override; // 36, 0x9b9410
    bool DoOpenRecord(const cGZPersistResourceKey &key, cIGZPersistDBRecord **out, uint32_t mode) override; // 37, 0x9b94b0
    bool DoCreateNewRecord(const cGZPersistResourceKey &, cIGZPersistDBRecord **) override { return false; } // 38
    bool DoCloseRecord(cIGZPersistDBRecord *record) override;            // 39, 0x9b93a0
    bool DoAbortRecord(cIGZPersistDBRecord *record) override;            // 40, 0x9b9340
    bool DoDeleteRecord(const cGZPersistResourceKey &) override { return false; } // 41
    uint32_t DoReadRecord(const cGZPersistResourceKey &key, void *data, uint32_t *size) override; // 42, 0x9b9510
    bool DoWriteRecord(const cGZPersistResourceKey &, const void *, uint32_t) override { return false; } // 43
    uint32_t DoGetRecordCount(cIGZPersistResourceKeyFilter *filter) override; // 44, 0x9b9400: every indexed key
    uint32_t DoGetResourceKeyList(cIGZPersistResourceKeyList *list,
                                  cIGZPersistResourceKeyFilter *filter) override; // 45, 0x9b9460: each package's

private:
    // The package for a key, or null. The open flag is not looked at here.
    cIGZPersistDBSegment *FindItem(const cGZPersistResourceKey &key) const;

    uint8_t mState = 0;           // +0x1c: set by Init, cleared by Shutdown
    uint32_t mSegmentID = 0;      // +0x20
    cRZString mPath;              // +0x24: the directory
    cRZString mPattern{"*.dat"};  // +0x44: which files below it are packages
    uint8_t mOpen = 0;            // +0x64
    std::vector<cIGZPersistDBSegment *> mItems; // +0x68
    Index mIndex;                 // +0x74

    friend struct cGZPersistDBSegmentMultiPackedFilesLayoutCheck;
    friend struct cGZPersistDBSegmentMultiPackedFilesAdapters;
};

struct cGZPersistDBSegmentMultiPackedFilesLayoutCheck {
    using Self = cGZPersistDBSegmentMultiPackedFiles;
    static_assert(offsetof(Self, mState) == 0x1c, "state at +0x1c");
    static_assert(offsetof(Self, mSegmentID) == 0x20, "ID at +0x20");
    static_assert(offsetof(Self, mPath) == 0x24, "path at +0x24");
    static_assert(offsetof(Self, mPattern) == 0x44, "pattern at +0x44");
    static_assert(offsetof(Self, mOpen) == 0x64, "open flag at +0x64");
    static_assert(offsetof(Self, mItems) == 0x68, "packages at +0x68");
    static_assert(offsetof(Self, mIndex) == 0x74, "index at +0x74");
    static_assert(sizeof(Self::Index) == 0x20, "the table and its bucket count");
    static_assert(sizeof(Self) == 0x94, "the size the deleting destructor frees");
};

extern "C" const OwnedVTable ts2_cGZPersistDBSegmentMultiPackedFiles_vftable;
extern "C" const OwnedVTable ts2_cGZPersistDBSegmentMultiPackedFiles_sub_vftable;
inline const void *cGZPersistDBSegmentMultiPackedFiles::OwnVTable() { return &ts2_cGZPersistDBSegmentMultiPackedFiles_vftable; }
inline const void *cGZPersistDBSegmentMultiPackedFiles::OwnSubVTable()
{
    return &ts2_cGZPersistDBSegmentMultiPackedFiles_sub_vftable;
}

// The hook rows' entry points: our member, qualified, on the object (or +0x18 face) the original would be given.
struct cGZPersistDBSegmentMultiPackedFilesAdapters {
    using Self = cGZPersistDBSegmentMultiPackedFiles;
    using Face = cIGZDBSegmentMultiPackedFiles;
    using Key = cGZPersistResourceKey;
    using Record = cIGZPersistDBRecord;
    using Segment = cIGZPersistDBSegment;
    using Filter = cIGZPersistResourceKeyFilter;

    static Self *__fastcall Construct(void *memory, void *);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **out);
    static bool __fastcall Shutdown(Self *self, void *);
    static uint8_t __fastcall Open(Self *self, void *, bool read, bool write);
    static uint8_t __fastcall Close(Self *self, void *);
    static void __fastcall GetPath(Self *self, void *, cIGZString &path);
    static bool __fastcall SetPath(Self *self, void *, const cIGZString &path);
    static bool __fastcall SetSegmentID(Self *self, void *, const uint32_t *id);

    static bool __fastcall DoTestForRecord(Self *self, void *, const Key &key);
    static uint32_t __fastcall DoGetRecordSize(Self *self, void *, const Key &key);
    static bool __fastcall DoOpenRecord(Self *self, void *, const Key &key, Record **out, uint32_t mode);
    static bool __fastcall DoCloseRecord(Self *self, void *, Record *record);
    static bool __fastcall DoAbortRecord(Self *self, void *, Record *record);
    static uint32_t __fastcall DoReadRecord(Self *self, void *, const Key &key, void *data, uint32_t *size);
    static uint32_t __fastcall DoGetRecordCount(Self *self, void *, Filter *filter);
    static uint32_t __fastcall DoGetResourceKeyList(Self *self, void *, cIGZPersistResourceKeyList *list, Filter *filter);

    static bool __fastcall FaceQueryInterface(Face *face, void *, uint32_t riid, void **out); // 0x9b997f
    static uint32_t __fastcall FaceAddRef(Face *face, void *);                                // 0x9b9012
    static uint32_t __fastcall FaceRelease(Face *face, void *);                               // 0x9b9995
    static cIGZString *__fastcall SetPattern(Face *face, void *, const cIGZString &pattern);
    static uint32_t __fastcall AddPackedFile(Face *face, void *, const cIGZString &path, Filter *filter);
    static uint32_t __fastcall SumPackedFiles(Face *face, void *, Segment *other, Filter *filter);
    static bool __fastcall GetItem(Face *face, void *, const Key &key, Segment **out);
    static uint32_t __fastcall ItemCount(Face *face, void *);
    static Segment *__fastcall ItemAt(Face *face, void *, uint32_t index);
    static void __fastcall AddItem(Face *face, void *, const Key &key, Segment *item);
    static void __fastcall RemoveItem(Face *face, void *, const Key &key, uint32_t unused);

    // 0x1fc2f0: the index's clear().
    static void __fastcall ClearIndex(Self::Index *index, void *);
};
