#pragma once
#include "gz/cIGZUnknown.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class cITSObjectFileRef;
class cITSObjectSelector;

// cITSObjectTypeList (interface id 0x9b7ef291): a filtered, sorted list of the object definitions in the object folder.
// The filters, the name pattern and the sort order only mark the list; GetFilteredCount walks the folder again when one of
// them changed, and the other accessors read the list as it stands.
class cITSObjectTypeList : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x9b7ef291;

    // The filters, by bit of the filter word.
    enum Filter : uint32_t {
        kOmitMultiTileParts = 0, // of a multi-tile object, keep the lead only
        kOmitMultiTileLeads = 1, // of a multi-tile object, keep the parts only
        kPersonsOnly = 2,        // definition type 2
        kWritableOnly = 4,       // the definition's file has a writable segment
        kOmitPersons = 5,
        kOmitType11 = 6,         // UNKNOWN: definition type 0x11; no caller of the filter found
    };
    // The name an entry is sorted by and the pattern is matched against. A multi-tile object goes by its lead's name
    // (kFileName; kCatalogName sorts so, but matches the part's own).
    enum SortOrder : uint32_t {
        kDisplayName = 0,
        kFileName = 1, // the name in the definition's record (GetNameText)
        kCatalogName = 2,
    };

    virtual void SetFilter(uint32_t filter) = 0;                    // slot 3
    virtual void ClearFilter(uint32_t filter) = 0;                  // slot 4
    virtual bool HasFilter(uint32_t filter) = 0;                    // slot 5
    virtual void ResetFilters() = 0;                                // slot 6: no filter, any name
    virtual void SetSortOrder(uint32_t order) = 0;                  // slot 7
    virtual void SetFileFilter(cITSObjectFileRef *file) = 0;        // slot 8: only this file's definitions; null for any
    virtual void SetNamePattern(const char *pattern) = 0;           // slot 9: '*' stands for any run of characters
    virtual uint32_t GetFilteredCount() = 0;                        // slot 10: refilters when needed
    virtual uint32_t GetCount() = 0;                                // slot 11
    virtual cITSObjectSelector *GetAt(int32_t index) = 0;           // slot 12: null outside the list
    virtual cITSObjectSelector *FindByGUID(int32_t guid) = 0;       // slot 13
    virtual void Add(cITSObjectSelector *selector) = 0;             // slot 14: with its whole multi-tile group
    virtual void Remove(cITSObjectSelector *selector) = 0;          // slot 15: with its whole multi-tile group
    virtual void RemoveEntry(cITSObjectSelector *selector) = 0;     // slot 16: this one alone
    virtual void Clear() = 0;                                       // slot 17
    virtual int32_t FindIndexByGUID(int32_t guid) = 0;              // slot 18: -1 for none
    virtual ~cITSObjectTypeList() = default;                        // slot 19
};

// cTSObjectTypeList: 0x44 bytes, made by Create 0x4cc960 (class 0x9b7ef292 of the cTSSimCOMDirector), the only creation
// site. The selectors are the folder's, not counted.
//
// Standalone shape (docs/standalone-shape.md): the compiler emits the vtable. Create hooks directly; the other bodies are then
// reached only through the game's vtable and are trapped ("in_effect": "callers").
class cTSObjectTypeList : public cITSObjectTypeList {
public:
    static constexpr uint32_t kClassId = 0x9b7ef292;
    static constexpr uint32_t kVTable = 0xdccdd4; // the game's, 20 slots
    static constexpr uint32_t kSize = 0x44;

    cTSObjectTypeList() = default;
    ~cTSObjectTypeList() override = default; // slot 19: deleting destructor 0x4cc270
    cTSObjectTypeList(const cTSObjectTypeList &) = delete;
    cTSObjectTypeList &operator=(const cTSObjectTypeList &) = delete;

    // 0x4cc960 (cdecl): an empty list, any name, by display name; null when the allocation fails.
    static cTSObjectTypeList *Create();

    // cIGZUnknown
    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0x4ccdc0
    uint32_t AddRef() override { return ++mRefCount; }       // slot 1, folded 0x148fb0
    uint32_t Release() override;                             // slot 2, folded 0x44cc60

    // cITSObjectTypeList
    void SetFilter(uint32_t filter) override;                // slot 3, 0x4cc330
    void ClearFilter(uint32_t filter) override;              // slot 4, 0x4cce10
    bool HasFilter(uint32_t filter) override;                // slot 5, 0x4ccf70
    void ResetFilters() override;                            // slot 6, 0x4ccdf0
    void SetSortOrder(uint32_t order) override;              // slot 7, 0x4ccf60
    void SetFileFilter(cITSObjectFileRef *file) override;    // slot 8, 0x4cc910
    void SetNamePattern(const char *pattern) override;       // slot 9, 0x4cc8f0
    uint32_t GetFilteredCount() override;                    // slot 10, 0x4cc6b0
    uint32_t GetCount() override;                            // slot 11, 0x4cc6a0
    cITSObjectSelector *GetAt(int32_t index) override;       // slot 12, 0x4cca90
    cITSObjectSelector *FindByGUID(int32_t guid) override;   // slot 13, 0x4cca30
    void Add(cITSObjectSelector *selector) override;         // slot 14, 0x4cc350
    void Remove(cITSObjectSelector *selector) override;      // slot 15, 0x4cce30
    void RemoveEntry(cITSObjectSelector *selector) override; // slot 16, 0x4ccf00
    void Clear() override;                                   // slot 17, 0x4cc690
    int32_t FindIndexByGUID(int32_t guid) override;          // slot 18, 0x4cc920

    // 0x4ccac0: whether the whole name matches the pattern, ignoring the case of A to Z.
    bool MatchesPattern(const char *name) const;
    // 0x4ccf90: lists the folder's definitions that pass the filters, sorted, unless nothing changed since the last time.
    void Refilter();

    // The three sort orders. Equal names are told apart by the record's name, then by the id.
    using Order = bool(__cdecl *)(cITSObjectSelector *const &a, cITSObjectSelector *const &b);
    // 0x4cc6d0. Of two multi-tile definitions with one name, the smaller group id comes first, then the parts before the lead.
    static bool __cdecl DisplayNameBefore(cITSObjectSelector *const &a, cITSObjectSelector *const &b);
    static bool __cdecl FileNameBefore(cITSObjectSelector *const &a, cITSObjectSelector *const &b);    // 0x4ccbc0
    static bool __cdecl CatalogNameBefore(cITSObjectSelector *const &a, cITSObjectSelector *const &b); // 0x4cc4a0

private:
    bool PassesFilters(cITSObjectSelector *selector) const;
    bool PassesPattern(cITSObjectSelector *selector) const;
    void Sort();
    bool FilterBit(uint32_t filter) const { return (mFilters & (1u << (filter & 31))) != 0; }

    friend struct cTSObjectTypeListLayout;

    uint32_t mRefCount = 0;
    uint32_t mSortOrder = kDisplayName;
    uint32_t mFilters = 0;
    bool mChanged = true;                   // a filter changed since the last Refilter
    cITSObjectFileRef *mFileFilter = nullptr; // not counted
    cRZString mNamePattern{"*"};
    std::vector<cITSObjectSelector *> mSelectors;
};

struct cTSObjectTypeListLayout {
    static_assert(sizeof(cTSObjectTypeList) == cTSObjectTypeList::kSize);
    static_assert(offsetof(cTSObjectTypeList, mRefCount) == 0x04);
    static_assert(offsetof(cTSObjectTypeList, mSortOrder) == 0x08);
    static_assert(offsetof(cTSObjectTypeList, mFilters) == 0x0c);
    static_assert(offsetof(cTSObjectTypeList, mChanged) == 0x10);
    static_assert(offsetof(cTSObjectTypeList, mFileFilter) == 0x14);
    static_assert(offsetof(cTSObjectTypeList, mNamePattern) == 0x18);
    static_assert(offsetof(cTSObjectTypeList, mSelectors) == 0x38);
};
