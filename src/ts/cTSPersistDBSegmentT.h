#pragma once
#include "game/owned.h"
#include "gz/cGZDBSegmentPackedFile.h"
#include "gz/cGZPersistResourceManager.h"
#include "gz/cIGZPersistDBSegmentNamespace.h"
#include "gz/cIGZUnknown.h"
#include "simantics/RefCountedDeque.h"

#include <cstddef>
#include <cstdint>
#include <map>

// cITSPersistKeyTranslation (game table 0xda5cc0, cTSKeyXlate's interface): one rule that rewrites a resource key, for
// example moving a neighbourhood's records into another group when it is saved or loaded.
class cITSPersistKeyTranslation : public cIGZUnknown {
public:
    // Slot 3 (0x1e5770 in cTSKeyXlate): writes `to` and answers true when the rule applies to `from`; false leaves the
    // caller to try the next rule.
    virtual bool TranslateKey(const cGZPersistResourceKey *from, cGZPersistResourceKey *to) = 0;
};

// cITSPersistDBSegmentWithRollback (interface id 0x8ceec300, game vtable 0xda59ec on cTSPersistDBSegmentT, 10 slots):
// transactional rollback control for a database segment. Enabling rollback flushes pending changes and suppresses
// subsequent flushes and compactions until EndRollback commits them or Rollback discards them by reopening the file.
class cITSPersistDBSegmentWithRollback : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x8ceec300;

    // Slot 3: the segment's cIGZPersistDBSegment face (named GetPersistDBSegment so specializations deriving from
    // cGZDBSegmentDirectoryFiles, whose +0 AsPersistDBSegment returns cIGZPersistDBSegment*, do not clash).
    virtual void *GetPersistDBSegment() = 0;                 // slot 3: the segment's cIGZPersistDBSegment face
    virtual bool BeginRollback() = 0;                        // slot 4: flush current changes and enter rollback mode
    virtual bool IsRollbackEnabled() = 0;                    // slot 5: whether rollback mode is active
    virtual bool IsUnchanged() = 0;                          // slot 6: true when index, header and free ranges are clean
    virtual bool EndRollback() = 0;                          // slot 7: leave rollback mode, flush, and run deferred compact
    virtual bool Rollback(bool keepChanges) = 0;             // slot 8: discard uncommitted changes (or no-op if keepChanges)
    virtual void SetDeleteIfEmptyOnRollback(bool enable) = 0; // slot 9: delete the file if rollback leaves 0 records
};

// cITSPersistDBSegment (interface id 0x3b2271bb, game vtable 0xda5a18 on cTSPersistDBSegmentT, 14 slots):
// Sims 2 extensions to a database segment — segment group/kind metadata, key-translation rule lists for load/save,
// and per-resource-type status overrides used when scoring segments.
class cITSPersistDBSegment : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x3b2271bb;

    virtual void *GetPersistDBSegment() = 0;                                            // slot 3
    virtual uint32_t GetSegmentGroup() = 0;                                             // slot 4 (+0x1c8)
    virtual void SetSegmentGroup(uint32_t group) = 0;                                   // slot 5 (+0x1c8)
    virtual uint32_t GetKind() = 0;                                                     // slot 6 (+0x1cc)
    virtual void SetKind(uint32_t kind) = 0;                                            // slot 7 (+0x1cc)
    virtual void AddOnLoadKeyTranslation(cITSPersistKeyTranslation *rule) = 0;          // slot 8 (0x1d24b0)
    virtual void AddForSaveKeyTranslation(cITSPersistKeyTranslation *rule) = 0;         // slot 9 (0x1d2440)
    virtual bool MapKeyForSave(const cGZPersistResourceKey *from,
                               cGZPersistResourceKey *to) = 0;                          // slot 10 (0x1d46c0)
    virtual bool MapKeyOnLoad(const cGZPersistResourceKey *from,
                              cGZPersistResourceKey *to) = 0;                           // slot 11 (0x1d4680)
    virtual bool SetKeyStatus(uint32_t type, uint32_t status) = 0;                      // slot 12 (0x1d2600)
    virtual uint32_t GetKeyStatus(uint32_t type) = 0;                                   // slot 13 (0x1d4170)
};

// Owning deque of cITSPersistKeyTranslation* rules (layout identical to RefCountedDeque / std::deque<void*>, 0x14 B).
// Destroying it releases every held rule via RefCountedDeque::Clear before the deque proxy is freed.
class cTSPersistKeyRuleList {
public:
    cTSPersistKeyRuleList() = default;
    ~cTSPersistKeyRuleList() noexcept { mRules.Clear(); }
    cTSPersistKeyRuleList(const cTSPersistKeyRuleList &) = delete;
    cTSPersistKeyRuleList &operator=(const cTSPersistKeyRuleList &) = delete;

    void PushBack(cITSPersistKeyTranslation *rule);
    void Clear() noexcept { mRules.Clear(); }
    RefCountedDeque &Deque() { return mRules; }
    const RefCountedDeque &Deque() const { return mRules; }

    // 0x1d45e0 (__thiscall on the segment, `this` unused): asks the rules from newest (back) to oldest and stops at the
    // first that applies (true). With no rules the key is copied unchanged and the answer is false; when none applies
    // `to` holds whatever the rules wrote.
    static bool Translate(const cGZPersistResourceKey *from, cGZPersistResourceKey *to, const RefCountedDeque &rules);

private:
    RefCountedDeque mRules;
};
static_assert(sizeof(cTSPersistKeyRuleList) == 0x14, "cTSPersistKeyRuleList layout");

// cTSPersistDBSegmentWithRollbackT<Base>: adds transactional rollback state (+0x1b8..+0x1bf for cGZDBSegmentPackedFile)
// on top of a DB segment base class.
template <typename Base>
class cTSPersistDBSegmentWithRollbackT : public Base, public cITSPersistDBSegmentWithRollback {
public:
    cTSPersistDBSegmentWithRollbackT() = default;
    ~cTSPersistDBSegmentWithRollbackT() override = default;

    // cIGZUnknown (shared across all faces)
    bool QueryInterface(uint32_t riid, void **ppvObj) override;
    uint32_t AddRef() override { return Base::AddRef(); }
    uint32_t Release() override { return Base::Release(); }

    // cITSPersistDBSegmentWithRollback
    void *GetPersistDBSegment() override { return Base::AsPersistDBSegment(); }

    // Base overrides that respect rollback mode
    uint8_t Compact() override; // +0 slot 36, 0x1d29f0
    uint8_t Close() override;   // +4 slot 9, 0x1d26f0
    uint8_t Flush() override;   // +4 slot 10, 0x1d3b10

    // cITSPersistDBSegmentWithRollback (+0x1b8 face)
    bool BeginRollback() override;                        // slot 4, 0x1d44d0
    bool IsRollbackEnabled() override;                    // slot 5, 0x1458b0 (folded)
    bool IsUnchanged() override;                          // slot 6, 0x1d26a0
    bool EndRollback() override;                          // slot 7, 0x1d29c0
    bool Rollback(bool keepChanges) override;             // slot 8, 0x1d2f30
    void SetDeleteIfEmptyOnRollback(bool enable) override; // slot 9, 0x1d4530 (folded)

    bool mRollbackEnabled = false;          // +0x1bc (rollback face +4)
    bool mDeleteIfEmptyOnRollback = false;  // +0x1bd (rollback face +5)
    bool mCompactDeferred = false;          // +0x1be (rollback face +6)
};

// cTSPersistDBSegmentT<Base>: Sims 2's concrete saved-data package segment, wrapping a rollback-capable DB segment
// with cITSPersistDBSegment (+0x1c0) and cIGZPersistDBSegmentNamespace (+0x1c4) faces, key-translation rule lists,
// and per-type key status overrides. Total size for Base = cTSPersistDBSegmentWithRollbackT<cGZDBSegmentPackedFile>:
// 0x208 bytes (520 bytes). Game vtables: 0xda582c (+0), 0xda5920 (+4), 0xda59ec (+440), 0xda5a18 (+448), 0xda5a54 (+452).
template <typename Base>
class cTSPersistDBSegmentT : public Base,
                             public cITSPersistDBSegment,
                             public cIGZPersistDBSegmentNamespace {
public:
    static constexpr uint32_t kVTable = 0xda582c;          // +0: cIGZDBSegmentPackedFile (60 slots)
    static constexpr uint32_t kSegmentVTable = 0xda5920;   // +4: cGZPersistDBSegment (50 slots)
    static constexpr uint32_t kRollbackVTable = 0xda59ec;  // +440: cITSPersistDBSegmentWithRollback (10 slots)
    static constexpr uint32_t kTsSegmentVTable = 0xda5a18; // +448: cITSPersistDBSegment (14 slots)
    static constexpr uint32_t kNamespaceVTable = 0xda5a54; // +452: cIGZPersistDBSegmentNamespace (7 slots)

    static constexpr uint32_t kNamespaceIid = 0xad095a01;  // cIGZPersistDBSegmentNamespace

    cTSPersistDBSegmentT();
    ~cTSPersistDBSegmentT() override; // deleting 0x1d22b0 (+4 slot 33 thunk 0x1d2233)

    // COM factory (0x1d2b60, __cdecl): allocates a new segment, AddRefs, queries `riid`, Releases, returns QueryInterface result.
    static bool __cdecl Create(uint32_t riid, void **ppvObj);

    // cIGZUnknown (shared across all 5 faces)
    bool QueryInterface(uint32_t riid, void **ppvObj) override; // 0x1d4000 (+4: 0x1d4052, +440: 0x1d405a, +448: 0x1d4065, +452: 0x1d4070)
    uint32_t AddRef() override { return Base::AddRef(); }
    uint32_t Release() override { return Base::Release(); }

    // cITSPersistDBSegmentWithRollback / cITSPersistDBSegment
    void *GetPersistDBSegment() override { return Base::GetPersistDBSegment(); }
    bool Shutdown() override; // +0 slot 5, 0x1d4570 (+4 slot 4 thunk 0x1d4591)

    // cGZPersistDBSegment overrides (+4 face)
    uint8_t Open(bool read, bool write) override;              // +4 slot 5, 0x1d3ee0
    bool CloseRecord(cIGZPersistDBRecord *record) override;    // +4 slot 24, 0x1d2700

    // cITSPersistDBSegment (+448 face)
    uint32_t GetSegmentGroup() override { return mSegmentGroup; }                     // slot 4, 0x46390 (folded)
    void SetSegmentGroup(uint32_t group) override { mSegmentGroup = group; }          // slot 5, 0x14a260 (folded)
    uint32_t GetKind() override { return mKind; }                                     // slot 6, 0x145770 (folded)
    void SetKind(uint32_t kind) override { mKind = kind; }                            // slot 7, 0x149c60 (folded)
    void AddOnLoadKeyTranslation(cITSPersistKeyTranslation *rule) override;           // slot 8, 0x1d24b0
    void AddForSaveKeyTranslation(cITSPersistKeyTranslation *rule) override;          // slot 9, 0x1d2440
    bool MapKeyForSave(const cGZPersistResourceKey *from,
                       cGZPersistResourceKey *to) override;                           // slot 10, 0x1d46c0 (+452 slot 3 thunk 0x1d46f3)
    bool MapKeyOnLoad(const cGZPersistResourceKey *from,
                      cGZPersistResourceKey *to) override;                            // slot 11, 0x1d4680 (+452 slot 4 thunk 0x1d46b3)
    bool SetKeyStatus(uint32_t type, uint32_t status) override;                       // slot 12, 0x1d2600
    uint32_t GetKeyStatus(uint32_t type) override;                                    // slot 13, 0x1d4170

    // cIGZPersistDBSegmentNamespace (+452 face)
    uint32_t GetGroup() override { return mNamespaceGroup; }                          // slot 5, 0x145770 (folded)
    void SetGroup(uint32_t group) override { mNamespaceGroup = group; }               // slot 6, 0x149c60 (folded)

    // Primary +0 face slot 59 (0x1d3da0, folded shared_vf_1d3da0): exposes mSegmentGroup directly on the primary face
    // without requiring callers to QueryInterface for cITSPersistDBSegment.
    virtual uint32_t GetSegmentGroupPrimary() { return mSegmentGroup; }

    // Fields (+0x1c8..+0x207)
    uint32_t mSegmentGroup = 0;               // +0x1c8 (cITSPersistDBSegment +0x08)
    uint32_t mKind = 0;                       // +0x1cc (cITSPersistDBSegment +0x0c)
    uint32_t mNamespaceGroup = 0;             // +0x1d0 (cIGZPersistDBSegmentNamespace +0x0c)
    bool mUntranslated = false;               // +0x1d4 (set by Open when record {0x50544250,0,0,0} exists)
    cTSPersistKeyRuleList mOnLoad;            // +0x1d8 (on-load key translation rules)
    cTSPersistKeyRuleList mForSave;           // +0x1ec (for-save key translation rules)
    std::map<uint32_t, uint32_t> mKeyStatus;  // +0x200 (resource type -> status override)
};

using cTSPersistDBSegmentPackedFile =
    cTSPersistDBSegmentT<cTSPersistDBSegmentWithRollbackT<cGZDBSegmentPackedFile>>;

struct cTSPersistDBSegmentPackedFileLayoutCheck {
    using S = cTSPersistDBSegmentPackedFile;
    using R = cTSPersistDBSegmentWithRollbackT<cGZDBSegmentPackedFile>;
    static_assert(sizeof(R) == 0x1c0, "cTSPersistDBSegmentWithRollbackT<cGZDBSegmentPackedFile> size");
    static_assert(sizeof(S) == 0x208, "cTSPersistDBSegmentPackedFile size (operator new 0x208)");
    static_assert(offsetof(S, mRollbackEnabled) == 0x1bc, "+0x1bc");
    static_assert(offsetof(S, mDeleteIfEmptyOnRollback) == 0x1bd, "+0x1bd");
    static_assert(offsetof(S, mCompactDeferred) == 0x1be, "+0x1be");
    static_assert(offsetof(S, mSegmentGroup) == 0x1c8, "+0x1c8");
    static_assert(offsetof(S, mKind) == 0x1cc, "+0x1cc");
    static_assert(offsetof(S, mNamespaceGroup) == 0x1d0, "+0x1d0");
    static_assert(offsetof(S, mUntranslated) == 0x1d4, "+0x1d4");
    static_assert(offsetof(S, mOnLoad) == 0x1d8, "+0x1d8");
    static_assert(offsetof(S, mForSave) == 0x1ec, "+0x1ec");
    static_assert(offsetof(S, mKeyStatus) == 0x200, "+0x200");
};

// Our 5 vtables as link-time constants (src/ts/cTSPersistDBSegmentT.cpp, /alternatename), for tests/vt_pairs.cpp.
extern "C" const OwnedVTable ts2_cTSPersistDBSegmentPackedFile_vftable;
extern "C" const OwnedVTable ts2_cTSPersistDBSegmentPackedFile_segment_vftable;
extern "C" const OwnedVTable ts2_cTSPersistDBSegmentPackedFile_rollback_vftable;
extern "C" const OwnedVTable ts2_cTSPersistDBSegmentPackedFile_tssegment_vftable;
extern "C" const OwnedVTable ts2_cTSPersistDBSegmentPackedFile_namespace_vftable;

// Hook adapters for the game's RVAs (__thiscall bodies as __fastcall with unused edx). Each invokes our qualified
// member on the typed face pointer.
struct cTSPersistDBSegmentPackedFileAdapters {
    using Self = cTSPersistDBSegmentPackedFile;
    using RollbackBase = cTSPersistDBSegmentWithRollbackT<cGZDBSegmentPackedFile>;
    using SegmentFace = cGZPersistDBSegment;
    using RollbackFace = cITSPersistDBSegmentWithRollback;
    using TsSegmentFace = cITSPersistDBSegment;
    using NamespaceFace = cIGZPersistDBSegmentNamespace;

    // Factory (0x1d2b60, __cdecl)
    static bool __cdecl Create(uint32_t riid, void **ppvObj);

    // Deleting destructor (0x1d22b0)
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);

    // Intermediate base destructors of cTSPersistDBSegmentWithRollbackT<cGZDBSegmentPackedFile>: non-deleting
    // (0x1d20b0) and deleting (0x1d23a0, frees sizeof(RollbackBase)).
    static void __fastcall RollbackBaseDestructor(RollbackBase *self, void *);
    static RollbackBase *__fastcall RollbackBaseDeletingDestructor(RollbackBase *self, void *, uint32_t flags);

    // +0 face
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppvObj);
    static bool __fastcall Shutdown(Self *self, void *);
    static uint8_t __fastcall Compact(RollbackBase *self, void *);

    // +4 face
    static uint8_t __fastcall Open(SegmentFace *face, void *, bool read, bool write);
    static uint8_t __fastcall Close(SegmentFace *face, void *);
    static uint8_t __fastcall Flush(SegmentFace *face, void *);
    static bool __fastcall CloseRecord(SegmentFace *face, void *, cIGZPersistDBRecord *record);

    // +440 face (cITSPersistDBSegmentWithRollback)
    static bool __fastcall BeginRollback(RollbackFace *face, void *);
    static bool __fastcall IsUnchanged(RollbackFace *face, void *);
    static bool __fastcall EndRollback(RollbackFace *face, void *);
    static bool __fastcall Rollback(RollbackFace *face, void *, bool keepChanges);

    // +448 face (cITSPersistDBSegment)
    static void __fastcall AddOnLoadKeyTranslation(TsSegmentFace *face, void *, cITSPersistKeyTranslation *rule);
    static void __fastcall AddForSaveKeyTranslation(TsSegmentFace *face, void *, cITSPersistKeyTranslation *rule);
    static bool __fastcall MapKeyForSave(TsSegmentFace *face, void *, const cGZPersistResourceKey *from,
                                         cGZPersistResourceKey *to);
    static bool __fastcall MapKeyOnLoad(TsSegmentFace *face, void *, const cGZPersistResourceKey *from,
                                        cGZPersistResourceKey *to);
    static bool __fastcall SetKeyStatus(TsSegmentFace *face, void *, uint32_t type, uint32_t status);
    static uint32_t __fastcall GetKeyStatus(TsSegmentFace *face, void *, uint32_t type);

    // +452 face (cIGZPersistDBSegmentNamespace) adjustor thunks (0x1d46b3, 0x1d46f3)
    static bool __fastcall MapKeyOnLoadNamespace(NamespaceFace *face, void *, const cGZPersistResourceKey *from,
                                                 cGZPersistResourceKey *to);
    static bool __fastcall MapKeyForSaveNamespace(NamespaceFace *face, void *, const cGZPersistResourceKey *from,
                                                  cGZPersistResourceKey *to);

    // 0x1d45e0 (__thiscall on the segment, `this` unused)
    static bool __fastcall TranslateKey(const void *, void *, const cGZPersistResourceKey *from,
                                        cGZPersistResourceKey *to, const RefCountedDeque *rules);
};
