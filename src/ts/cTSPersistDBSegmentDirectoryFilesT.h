#pragma once
#include "game/owned.h"
#include "gz/cGZDBSegmentDirectoryFiles.h"
#include "gz/cRZAutoRefCount.h"
#include "ts/cTSPersistDBSegmentT.h"

#include <cstddef>
#include <cstdint>
#include <map>

// cTSPersistDBSegmentWithRollbackT<cGZDBSegmentDirectoryFiles>: full specialization of transactional rollback for
// directory-backed DB segments (0x110 bytes; game vtables 0xda54d0 +0, 0xda5568 +4, 0xda5634 +248).
//
// While rollback is active, mRollbackSegment points to a shadow cGZDBSegmentDirectoryFiles under "<path>.0/" (or
// "<path>.0") holding newly created/modified records, and mDeletedKeys tracks keys deleted from the base segment.
// Records of type 0xe86b1eef (DIR/CLST) bypass rollback and go straight to the base directory segment.
template <>
class cTSPersistDBSegmentWithRollbackT<cGZDBSegmentDirectoryFiles> : public cGZDBSegmentDirectoryFiles,
                                                                     public cITSPersistDBSegmentWithRollback {
public:
    static constexpr uint32_t kVTable = 0xda54d0;         // +0: cIGZPersistDBSegmentDirectoryFiles (37 slots)
    static constexpr uint32_t kSegmentVTable = 0xda5568;  // +4: cGZPersistDBSegment (50 slots)
    static constexpr uint32_t kRollbackVTable = 0xda5634; // +248: cITSPersistDBSegmentWithRollback (10 slots)

    cTSPersistDBSegmentWithRollbackT() = default;
    ~cTSPersistDBSegmentWithRollbackT() noexcept override; // base 0x1d2010, deleting 0x1d2370 (+4 slot 33 thunk 0x1d223b)

    // cIGZUnknown (shared across all 3 faces)
    bool QueryInterface(uint32_t riid, void **ppvObj) override; // 0x1d4080 (+4: 0x1d40b4, +248: 0x1d40bc)
    uint32_t AddRef() override { return cGZDBSegmentDirectoryFiles::AddRef(); }
    uint32_t Release() override { return cGZDBSegmentDirectoryFiles::Release(); }

    // cGZDBSegmentDirectoryFiles / cGZPersistDBSegment overrides
    bool Shutdown() override; // +0 slot 5, 0x1d45a0 (+4 slot 4 thunk 0x1d45ba)
    uint8_t Flush() override; // +4 slot 10, 0x1d3af0

    // cITSPersistDBSegmentWithRollback (+248 face)
    void *GetPersistDBSegment() override;                 // slot 3, 0x1d26c0
    bool BeginRollback() override;                        // slot 4, 0x1d4220
    bool IsRollbackEnabled() override;                    // slot 5, 0x1624f0 (folded)
    bool IsUnchanged() override;                          // slot 6, 0x1d2680
    bool EndRollback() override;                          // slot 7, 0x1d27c0
    bool Rollback(bool keepChanges) override;             // slot 8, 0x1d2d50
    void SetDeleteIfEmptyOnRollback(bool enable) override; // slot 9, 0x1d4520 (folded)

protected:
    // cGZPersistDBSegment record-operation overrides (+4 face slots 35..43, 45)
    bool DoTestForRecord(const cGZPersistResourceKey &key) override;                                     // slot 35, 0x1d39c0
    uint32_t DoGetRecordSize(const cGZPersistResourceKey &key) override;                                 // slot 36, 0x1d33d0
    bool DoOpenRecord(const cGZPersistResourceKey &key, cIGZPersistDBRecord **out, uint32_t mode) override; // slot 37, 0x1d36c0
    bool DoCreateNewRecord(const cGZPersistResourceKey &key, cIGZPersistDBRecord **out) override;        // slot 38, 0x1d3170
    bool DoCloseRecord(cIGZPersistDBRecord *record) override;                                            // slot 39, 0x1d3100
    bool DoAbortRecord(cIGZPersistDBRecord *record) override;                                            // slot 40, 0x1d3090
    bool DoDeleteRecord(const cGZPersistResourceKey &key) override;                                      // slot 41, 0x1d3240
    uint32_t DoReadRecord(const cGZPersistResourceKey &key, void *data, uint32_t *size) override;        // slot 42, 0x1d38f0
    bool DoWriteRecord(const cGZPersistResourceKey &key, const void *data, uint32_t size) override;      // slot 43, 0x1d3a70
    uint32_t DoGetResourceKeyList(cIGZPersistResourceKeyList *list,
                                  cIGZPersistResourceKeyFilter *filter) override;                        // slot 45, 0x1d3430

public:
    void EnsureDeletedKeysSorted();
    bool IsKeyDeleted(const cGZPersistResourceKey &key);

    DirKeyVector mDeletedKeys;                                  // +0xfc..+0x107
    bool mDeletedKeysDirty = false;                             // +0x108 (rollback face +0x10)
    bool mDeleteIfEmptyOnRollback = false;                      // +0x109 (rollback face +0x11)
    cRZAutoRefCount<cGZDBSegmentDirectoryFiles> mRollbackSegment; // +0x10c (rollback face +0x14)

    friend struct cTSPersistDBSegmentDirectoryFilesAdapters;
};

// cTSPersistDBSegmentDirectoryFilesT<Base>: Sims 2's concrete directory-backed segment, adding cITSPersistDBSegment
// (+0x110) with kind metadata, per-type key status overrides, and production logging (+0 slot 30). Total size for
// Base = cTSPersistDBSegmentWithRollbackT<cGZDBSegmentDirectoryFiles>: 0x120 bytes (288 bytes).
// Game vtables: 0xda5660 (+0), 0xda56f8 (+4), 0xda57c4 (+248), 0xda57f0 (+272).
template <typename Base>
class cTSPersistDBSegmentDirectoryFilesT : public Base, public cITSPersistDBSegment {
public:
    static constexpr uint32_t kVTable = 0xda5660;          // +0: cIGZPersistDBSegmentDirectoryFiles (37 slots)
    static constexpr uint32_t kSegmentVTable = 0xda56f8;   // +4: cGZPersistDBSegment (50 slots)
    static constexpr uint32_t kRollbackVTable = 0xda57c4;  // +248: cITSPersistDBSegmentWithRollback (10 slots)
    static constexpr uint32_t kTsSegmentVTable = 0xda57f0; // +272: cITSPersistDBSegment (14 slots)

    cTSPersistDBSegmentDirectoryFilesT() = default;
    ~cTSPersistDBSegmentDirectoryFilesT() noexcept override; // deleting 0x1d2250 (+4 slot 33 thunk 0x1d222b)

    // COM factory (0x1d2a10, __cdecl): allocates 0x120-byte segment, AddRefs, queries `riid`, Releases.
    static bool __cdecl Create(uint32_t riid, void **ppvObj);

    // cIGZUnknown (shared across all 4 faces)
    bool QueryInterface(uint32_t riid, void **ppvObj) override; // 0x1d3f90 (+4: 0x1d3fd3, +248: 0x1d3fe6, +272: 0x1d3fdb)
    uint32_t AddRef() override { return Base::AddRef(); }
    uint32_t Release() override { return Base::Release(); }

    // cIGZPersistDBSegmentDirectoryFiles override (+0 slot 30, 0x1d3f50)
    void Log(const char *text) override;

    // cITSPersistDBSegmentWithRollback / cITSPersistDBSegment (+272 slot 3 thunk 0x1d26d2 -> 0x1d26c0)
    void *GetPersistDBSegment() override { return Base::GetPersistDBSegment(); }

    // cITSPersistDBSegment (+272 face)
    uint32_t GetSegmentGroup() override;                                              // slot 4, 0x1d3b40
    void SetSegmentGroup(uint32_t group) override;                                    // slot 5, 0x1d44fa -> 0x1d44f0
    uint32_t GetKind() override { return mKind; }                                     // slot 6, 0x147a30 (folded)
    void SetKind(uint32_t kind) override { mKind = kind; }                            // slot 7, 0x1489e0 (folded)
    void AddOnLoadKeyTranslation(cITSPersistKeyTranslation *) override {}             // slot 8, 0x300a0 (folded)
    void AddForSaveKeyTranslation(cITSPersistKeyTranslation *) override {}            // slot 9, 0x300a0 (folded)
    bool MapKeyForSave(const cGZPersistResourceKey *from,
                       cGZPersistResourceKey *to) override;                           // slot 10, 0x1d4660
    bool MapKeyOnLoad(const cGZPersistResourceKey *from,
                      cGZPersistResourceKey *to) override;                            // slot 11, 0x1d4660
    bool SetKeyStatus(uint32_t type, uint32_t status) override;                       // slot 12, 0x1d2580
    uint32_t GetKeyStatus(uint32_t type) override;                                    // slot 13, 0x1d4120

    // Fields (+0x114..+0x11f)
    uint32_t mKind = 0;                      // +0x114 (cITSPersistDBSegment +0x04)
    std::map<uint32_t, uint32_t> mKeyStatus; // +0x118 (cITSPersistDBSegment +0x08)
};

using cTSPersistDBSegmentDirectoryFilesRollback =
    cTSPersistDBSegmentWithRollbackT<cGZDBSegmentDirectoryFiles>;
using cTSPersistDBSegmentDirectoryFiles =
    cTSPersistDBSegmentDirectoryFilesT<cTSPersistDBSegmentDirectoryFilesRollback>;

struct cTSPersistDBSegmentDirectoryFilesLayoutCheck {
    using R = cTSPersistDBSegmentDirectoryFilesRollback;
    using S = cTSPersistDBSegmentDirectoryFiles;
    static_assert(sizeof(R) == 0x110, "cTSPersistDBSegmentWithRollbackT<cGZDBSegmentDirectoryFiles> size");
    static_assert(sizeof(S) == 0x120, "cTSPersistDBSegmentDirectoryFiles size (operator new 0x120)");
    static_assert(offsetof(R, mDeletedKeys) == 0xfc, "+0xfc");
    static_assert(offsetof(R, mDeletedKeysDirty) == 0x108, "+0x108");
    static_assert(offsetof(R, mDeleteIfEmptyOnRollback) == 0x109, "+0x109");
    static_assert(offsetof(R, mRollbackSegment) == 0x10c, "+0x10c");
    static_assert(offsetof(S, mKind) == 0x114, "+0x114");
    static_assert(offsetof(S, mKeyStatus) == 0x118, "+0x118");
};

// Link-time vtable aliases (src/ts/cTSPersistDBSegmentDirectoryFilesT.cpp, /alternatename) for tests/vt_pairs.cpp.
extern "C" const OwnedVTable ts2_cTSPersistDBSegmentDirectoryFilesRollback_vftable;
extern "C" const OwnedVTable ts2_cTSPersistDBSegmentDirectoryFilesRollback_segment_vftable;
extern "C" const OwnedVTable ts2_cTSPersistDBSegmentDirectoryFilesRollback_rollback_vftable;
extern "C" const OwnedVTable ts2_cTSPersistDBSegmentDirectoryFiles_vftable;
extern "C" const OwnedVTable ts2_cTSPersistDBSegmentDirectoryFiles_segment_vftable;
extern "C" const OwnedVTable ts2_cTSPersistDBSegmentDirectoryFiles_rollback_vftable;
extern "C" const OwnedVTable ts2_cTSPersistDBSegmentDirectoryFiles_tssegment_vftable;

// Hook adapters for the game's RVAs (__thiscall bodies as __fastcall with unused edx). Each invokes our qualified
// member on the typed face pointer.
struct cTSPersistDBSegmentDirectoryFilesAdapters {
    using Self = cTSPersistDBSegmentDirectoryFiles;
    using RollbackBase = cTSPersistDBSegmentDirectoryFilesRollback;
    using SegmentFace = cGZPersistDBSegment;
    using RollbackFace = cITSPersistDBSegmentWithRollback;
    using TsSegmentFace = cITSPersistDBSegment;
    using Key = cGZPersistResourceKey;
    using Record = cIGZPersistDBRecord;

    // Factory (0x1d2a10, __cdecl)
    static bool __cdecl Create(uint32_t riid, void **ppvObj);

    // Destructors (0x1d2250, 0x1d2370, 0x1d2010)
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static RollbackBase *__fastcall RollbackDeletingDestructor(RollbackBase *self, void *, uint32_t flags);
    static void __fastcall RollbackDestructor(RollbackBase *self, void *);

    // +0 face
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppvObj);
    static bool __fastcall RollbackQueryInterface(RollbackBase *self, void *, uint32_t riid, void **ppvObj);
    static void __fastcall Log(Self *self, void *, const char *text);
    static bool __fastcall Shutdown(RollbackBase *self, void *);

    // +4 face (cGZPersistDBSegment)
    static uint8_t __fastcall Flush(SegmentFace *face, void *);
    static bool __fastcall DoTestForRecord(SegmentFace *face, void *, const Key &key);
    static uint32_t __fastcall DoGetRecordSize(SegmentFace *face, void *, const Key &key);
    static bool __fastcall DoOpenRecord(SegmentFace *face, void *, const Key &key, Record **out, uint32_t mode);
    static bool __fastcall DoCreateNewRecord(SegmentFace *face, void *, const Key &key, Record **out);
    static bool __fastcall DoCloseRecord(SegmentFace *face, void *, Record *record);
    static bool __fastcall DoAbortRecord(SegmentFace *face, void *, Record *record);
    static bool __fastcall DoDeleteRecord(SegmentFace *face, void *, const Key &key);
    static uint32_t __fastcall DoReadRecord(SegmentFace *face, void *, const Key &key, void *data, uint32_t *size);
    static bool __fastcall DoWriteRecord(SegmentFace *face, void *, const Key &key, const void *data, uint32_t size);
    static uint32_t __fastcall DoGetResourceKeyList(SegmentFace *face, void *, cIGZPersistResourceKeyList *list,
                                                    cIGZPersistResourceKeyFilter *filter);

    // +248 face (cITSPersistDBSegmentWithRollback)
    static void *__fastcall GetPersistDBSegment(RollbackFace *face, void *);
    static bool __fastcall BeginRollback(RollbackFace *face, void *);
    static bool __fastcall IsUnchanged(RollbackFace *face, void *);
    static bool __fastcall EndRollback(RollbackFace *face, void *);
    static bool __fastcall Rollback(RollbackFace *face, void *, bool keepChanges);

    // +272 face (cITSPersistDBSegment)
    static uint32_t __fastcall GetSegmentGroup(TsSegmentFace *face, void *);
    static bool __fastcall MapKey(TsSegmentFace *face, void *, const Key *from, Key *to);
    static bool __fastcall SetKeyStatus(TsSegmentFace *face, void *, uint32_t type, uint32_t status);
    static uint32_t __fastcall GetKeyStatus(TsSegmentFace *face, void *, uint32_t type);
};
