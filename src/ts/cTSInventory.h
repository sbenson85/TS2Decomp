#pragma once
#include "gz/cRZAutoRefCount.h"
#include "ts/TSNeighborhoodHelpers.h" // KnownResourceIds
#include "ts/cTSInventoryToken.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class cIGZPersistDBSegment;

// cTSInventory: the inventory of a sim, family, lot or the neighbourhood (SetOwner's kind and id), as two lists of
// cTSInventoryToken (src/ts/cTSInventoryToken.h):
// - tokens: single objects, each with the id of the object whose records it carries in the owner's group (the
//   object table's records, the resource types kObjectResourceTypes);
// - entries: stacks of one guid and key (property 0 the count, property 1 the key), counts saturating at 0x7fff.
// Class id 0x0aba73af, interface id 0x0aba72b8; vtable 0xdcdb70 (51 slots). The factory 0x4e9b50 allocates 0x30 bytes
// and runs the constructor 0x4e8940. RVAs are 1.18.0.187.
//
// Removing a token whose owner has a group (SetOwnerGroup) also deletes its object's records in that group.

using InventoryTokenList = std::vector<cRZAutoRefCount<cITSInventoryToken>>;

// A test over tokens (FindTokenIf, and what a grid lists): the food dialogs' are in ui/FoodTokenFilters.h.
class cITSInventoryTokenFilter {
public:
    virtual bool Accept(cITSInventoryToken *token) = 0; // slot 0
};

// The inventory's own interface (RTTI cITSInventory, a cIGZSerializable at +0): slots 6..49, then the virtual destructor
// as slot 50 (the scalar deleting destructor). The matching tests on tokens (FindTokenByFlags, FindToken, CountTokens,
// RemoveTokens) skip tokens marked for removal (flag 4) and compare `flags & mask` with `value & mask` and the category.
// An index out of range answers false, null or the list's end.
class cITSInventory : public cIGZSerializable {
public:
    static constexpr uint32_t kInterfaceId = 0x0aba72b8;
    using Iterator = InventoryTokenList::iterator;

    virtual void SetOwner(uint16_t kind, uint16_t id) = 0;                                       // slot 6
    virtual uint16_t GetOwnerKind() = 0;                                                         // slot 7
    virtual uint16_t GetOwnerId() = 0;                                                           // slot 8
    virtual void ClearTokens(bool deleteObjects) = 0;                                            // slot 9
    virtual void ClearEntries() = 0;                                                             // slot 10
    virtual void SetTokensDirty(bool dirty) = 0;                                                 // slot 11
    virtual void SetDirty(bool dirty) = 0;                                                       // slot 12
    virtual bool AreTokensDirty() = 0;                                                           // slot 13
    virtual bool IsDirty() = 0;                                                                  // slot 14
    virtual int16_t AddToken(cITSInventoryToken *token) = 0;                                     // slot 15: the new index
    virtual int32_t CreateToken(uint32_t guid, uint16_t flags, int16_t category) = 0;            // slot 16: the new index, -1 when full
    virtual bool RemoveTokensWithGuid(uint32_t guid) = 0;                                        // slot 17
    virtual bool RemoveTokens(uint32_t guid, int16_t value, int16_t mask, int16_t category) = 0; // slot 18
    virtual bool PurgeMarkedTokens() = 0;                                                        // slot 19: those with flag 4
    virtual bool RemoveTokenAt(int16_t index) = 0;                                               // slot 20
    virtual Iterator TokenAt(int16_t index) = 0;                                                 // slot 21
    virtual bool MoveTokenUp(int16_t index) = 0;                                                 // slot 22
    virtual bool MoveTokenDown(int16_t index) = 0;                                               // slot 23
    virtual Iterator FindTokenByFlags(int16_t start, uint16_t value, uint16_t mask, bool backwards, int16_t category) = 0; // slot 24
    virtual Iterator FindToken(uint32_t guid, int16_t start, uint16_t value, uint16_t mask, bool backwards,
                               int16_t category) = 0;                                            // slot 25
    virtual cITSInventoryToken *FindTokenIf(cITSInventoryTokenFilter *filter) = 0;               // slot 26
    virtual cITSInventoryToken *GetTokenAt(int16_t index) = 0;                                   // slot 27
    virtual Iterator TokensBegin() = 0;                                                          // slot 28
    virtual Iterator TokensEnd() = 0;                                                            // slot 29
    virtual int32_t CountTokens(uint16_t value, uint16_t mask, int16_t category) = 0;            // slot 30
    virtual int32_t TokenCount() = 0;                                                            // slot 31
    virtual bool AddEntry(cITSInventoryToken *entry) = 0;                                        // slot 32: merged into a stack
    virtual bool AddEntryCount(uint32_t guid, uint16_t key, uint16_t flags, int16_t count) = 0;  // slot 33
    virtual bool RemoveEntryCount(uint32_t guid, uint16_t key, int16_t count) = 0;               // slot 34
    virtual bool RemoveEntry(uint32_t guid, uint16_t key) = 0;                                   // slot 35
    virtual bool RemoveEntryAt(int16_t index) = 0;                                               // slot 36
    virtual Iterator FindEntry(uint32_t guid, uint16_t key) = 0;                                 // slot 37
    virtual Iterator FindEntryByKey(int32_t key, int16_t after) = 0;                             // slot 38
    virtual Iterator EntryAt(int16_t index) = 0;                                                 // slot 39
    virtual bool MoveEntryUp(int16_t index) = 0;                                                 // slot 40
    virtual bool MoveEntryDown(int16_t index) = 0;                                               // slot 41
    virtual Iterator EntriesBegin() = 0;                                                         // slot 42
    virtual Iterator EntriesEnd() = 0;                                                           // slot 43
    virtual int32_t EntryCount() = 0;                                                            // slot 44
    virtual void SetOwnerGroup(uint32_t group) = 0;                                              // slot 45
    virtual uint32_t GetOwnerGroup() = 0;                                                        // slot 46
    virtual void ValidateTokens(KnownResourceIds *knownIds, int32_t *duplicates, int32_t *missing,
                                int32_t *reserved) = 0;                                          // slot 47
    virtual bool TransferToken(cITSInventory *from, int16_t index, bool copyProperties, bool moveObject) = 0; // slot 48
    virtual bool MergeEntryFrom(cITSInventory *from, int16_t index) = 0;                         // slot 49
    virtual ~cITSInventory() = default;                                                          // slot 50
};

class cTSInventory : public cITSInventory {
public:
    static constexpr uint32_t kOriginalVTable = 0xdcdb70;
    static constexpr uint32_t kClassId = 0x0aba73af;
    static constexpr uint32_t kSerializableInterfaceId = 0xe4fda3d4;

    cTSInventory();           // 0x4e8940
    ~cTSInventory() noexcept override; // slot 50: the scalar deleting destructor 0x4e8a50 (noexcept as the base)

    // 0x4e9b50 (cdecl): the factory the COM director registers for kClassId.
    static cITSInventory *__cdecl Create();

    // The next object id of `group` (the counter record {kObjectIdCounterType, group, 0, 0} in `segment`, or, when null,
    // in the segment the persist system finds for that key), first advanced by `count`; a missing counter is created at
    // 1000 (ignoring count). 0 when there is no segment or the counter cannot be opened. 0x4eabf0 (cdecl).
    static int32_t __cdecl ReserveObjectIds(int32_t count, uint32_t group, cIGZPersistDBSegment *segment);

    // cIGZUnknown
    bool QueryInterface(uint32_t riid, void **out) override;        // slot 0, 0x4e9cd0
    uint32_t AddRef() override { return ++mRefCount; }              // slot 1, folded 0x148fb0
    uint32_t Release() override;                                    // slot 2, 0x46dba0
    // cIGZSerializable
    bool Write(ifaces::cIGZOStream *stream) override;               // slot 3, 0x4eae90
    bool Read(ifaces::cIGZIStream *stream) override;                // slot 4, 0x4e9d00
    uint32_t GetGZCLSID() override { return kClassId; }             // slot 5, 0x4e9bb0
    // cITSInventory
    void SetOwner(uint16_t kind, uint16_t id) override;             // slot 6
    uint16_t GetOwnerKind() override { return mOwnerKind; }         // slot 7
    uint16_t GetOwnerId() override { return mOwnerId; }             // slot 8
    void ClearTokens(bool deleteObjects) override;                  // slot 9
    void ClearEntries() override;                                   // slot 10
    void SetTokensDirty(bool dirty) override { mTokensDirty = dirty; } // slot 11
    void SetDirty(bool dirty) override { mDirty = dirty; }          // slot 12
    bool AreTokensDirty() override { return mTokensDirty; }         // slot 13
    bool IsDirty() override { return mDirty; }                      // slot 14
    int16_t AddToken(cITSInventoryToken *token) override;           // slot 15
    int32_t CreateToken(uint32_t guid, uint16_t flags, int16_t category) override; // slot 16
    bool RemoveTokensWithGuid(uint32_t guid) override;              // slot 17
    bool RemoveTokens(uint32_t guid, int16_t value, int16_t mask, int16_t category) override; // slot 18
    bool PurgeMarkedTokens() override;                              // slot 19
    bool RemoveTokenAt(int16_t index) override;                     // slot 20
    Iterator TokenAt(int16_t index) override;                       // slot 21
    bool MoveTokenUp(int16_t index) override;                       // slot 22
    bool MoveTokenDown(int16_t index) override;                     // slot 23
    Iterator FindTokenByFlags(int16_t start, uint16_t value, uint16_t mask, bool backwards, int16_t category) override; // slot 24
    Iterator FindToken(uint32_t guid, int16_t start, uint16_t value, uint16_t mask, bool backwards,
                       int16_t category) override;                  // slot 25
    cITSInventoryToken *FindTokenIf(cITSInventoryTokenFilter *filter) override; // slot 26
    cITSInventoryToken *GetTokenAt(int16_t index) override;         // slot 27
    Iterator TokensBegin() override { return mTokens.begin(); }     // slot 28, folded 0x4ea4a0
    Iterator TokensEnd() override { return mTokens.end(); }         // slot 29
    int32_t CountTokens(uint16_t value, uint16_t mask, int16_t category) override; // slot 30
    int32_t TokenCount() override { return static_cast<int32_t>(mTokens.size()); } // slot 31
    bool AddEntry(cITSInventoryToken *entry) override;              // slot 32
    bool AddEntryCount(uint32_t guid, uint16_t key, uint16_t flags, int16_t count) override; // slot 33
    bool RemoveEntryCount(uint32_t guid, uint16_t key, int16_t count) override; // slot 34
    bool RemoveEntry(uint32_t guid, uint16_t key) override;         // slot 35
    bool RemoveEntryAt(int16_t index) override;                     // slot 36
    Iterator FindEntry(uint32_t guid, uint16_t key) override;       // slot 37
    Iterator FindEntryByKey(int32_t key, int16_t after) override;   // slot 38
    Iterator EntryAt(int16_t index) override;                       // slot 39
    bool MoveEntryUp(int16_t index) override;                       // slot 40
    bool MoveEntryDown(int16_t index) override;                     // slot 41
    Iterator EntriesBegin() override { return mEntries.begin(); }   // slot 42
    Iterator EntriesEnd() override { return mEntries.end(); }       // slot 43
    int32_t EntryCount() override { return static_cast<int32_t>(mEntries.size()); } // slot 44
    void SetOwnerGroup(uint32_t group) override { mGroup = group; } // slot 45
    uint32_t GetOwnerGroup() override { return mGroup; }            // slot 46
    void ValidateTokens(KnownResourceIds *knownIds, int32_t *duplicates, int32_t *missing, int32_t *reserved) override; // slot 47
    bool TransferToken(cITSInventory *from, int16_t index, bool copyProperties, bool moveObject) override; // slot 48
    bool MergeEntryFrom(cITSInventory *from, int16_t index) override; // slot 49

    // The tests of the removal loops, passed by value as the original does.
    struct HasGuid { // 0x4e8510's
        uint32_t guid;
        bool operator()(cITSInventoryToken *token) const { return token->GetGuid() == guid; }
    };
    struct MatchesGuidAndFlags { // 0x4e8650's
        uint32_t guid;
        int16_t value;
        int16_t mask;
        int16_t category;
        bool operator()(cITSInventoryToken *token) const;
    };
    struct IsMarked { // 0x4e83c0's
        bool operator()(cITSInventoryToken *token) const;
    };

    // Removes the tokens `test` accepts (null tokens are skipped), deleting their objects' records when the owner has a
    // group, and marks the tokens dirty: whether any went. 0x4e8510, 0x4e8650, 0x4e83c0.
    template <class Test> bool RemoveTokensIf(Test test);
    // Deletes the records of `token`'s object from the owner's group, if it has one. 0x4e9c80.
    void DeleteObjectRecords(cITSInventoryToken *token);

private:
    static bool InRange(const InventoryTokenList &list, int16_t index)
    {
        return index >= 0 && static_cast<size_t>(index) < list.size();
    }
    static cRZAutoRefCount<cITSInventoryToken> NewToken();
    static bool MatchesFlags(cITSInventoryToken *token, uint16_t value, uint16_t mask, int16_t category);
    static void AddToStack(cITSInventoryToken *entry, int16_t count);
    static bool MoveToken(InventoryTokenList &list, int16_t from, int16_t to);
    template <class Test> Iterator FindTokenFrom(int16_t start, bool backwards, Test test);

    // +0x00: the vtable pointer.
    uint32_t mRefCount = 0;                             // +0x04
    bool mTokensDirty = false;                          // +0x08
    bool mDirty = false;                                // +0x09: the entries changed
    uint16_t mOwnerKind = 0;                            // +0x0a
    uint16_t mOwnerId = 0;                              // +0x0c
    // UNKNOWN: a token made by the constructor (0x4e8940) with two zero properties and released by the destructor;
    // none of the 51 slots of either class reads it.
    cRZAutoRefCount<cITSInventoryToken> mUnidentified10; // +0x10
    InventoryTokenList mTokens;                         // +0x14
    InventoryTokenList mEntries;                        // +0x20
    uint32_t mGroup = 0;                                // +0x2c: the owner's group, 0 for none

    friend struct cTSInventoryLayout;
};

struct cTSInventoryLayout {
    static_assert(sizeof(cTSInventory) == 0x30, "cTSInventory layout");
    static_assert(offsetof(cTSInventory, mRefCount) == 0x04, "cTSInventory refcount");
    static_assert(offsetof(cTSInventory, mTokensDirty) == 0x08, "cTSInventory tokens dirty");
    static_assert(offsetof(cTSInventory, mDirty) == 0x09, "cTSInventory dirty");
    static_assert(offsetof(cTSInventory, mOwnerKind) == 0x0a, "cTSInventory owner kind");
    static_assert(offsetof(cTSInventory, mOwnerId) == 0x0c, "cTSInventory owner id");
    static_assert(offsetof(cTSInventory, mUnidentified10) == 0x10, "cTSInventory +0x10 token");
    static_assert(offsetof(cTSInventory, mTokens) == 0x14, "cTSInventory tokens");
    static_assert(offsetof(cTSInventory, mEntries) == 0x20, "cTSInventory entries");
    static_assert(offsetof(cTSInventory, mGroup) == 0x2c, "cTSInventory group");
};

// The RVA hooks' entry points (src/hook/tables/cTSInventory.cpp): every inventory the game creates carries our vtable
// (the Create hook), so these run only where the game calls an old entry point directly.
struct cTSInventoryAdapters {
    using Self = cTSInventory;
    using Iterator = cTSInventory::Iterator;
    using Token = cITSInventoryToken;
    static Self *__fastcall Construct(Self *memory, void *);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **out);
    static bool __fastcall Write(Self *self, void *, ifaces::cIGZOStream *stream);
    static bool __fastcall Read(Self *self, void *, ifaces::cIGZIStream *stream);
    static uint32_t __fastcall GetGZCLSID(Self *self, void *);
    static void __fastcall SetOwner(Self *self, void *, uint16_t kind, uint16_t id);
    static void __fastcall ClearTokens(Self *self, void *, bool deleteObjects);
    static void __fastcall ClearEntries(Self *self, void *);
    static int16_t __fastcall AddToken(Self *self, void *, Token *token);
    static int32_t __fastcall CreateToken(Self *self, void *, uint32_t guid, uint16_t flags, int16_t category);
    static bool __fastcall RemoveTokens(Self *self, void *, uint32_t guid, int16_t value, int16_t mask, int16_t category);
    static bool __fastcall PurgeMarkedTokens(Self *self, void *);
    static bool __fastcall RemoveTokenAt(Self *self, void *, int16_t index);
    static Iterator *__fastcall TokenAt(Self *self, void *, Iterator *out, int16_t index);
    static bool __fastcall MoveTokenUp(Self *self, void *, int16_t index);
    static bool __fastcall MoveTokenDown(Self *self, void *, int16_t index);
    static Iterator *__fastcall FindTokenByFlags(Self *self, void *, Iterator *out, int16_t start, uint16_t value,
                                                 uint16_t mask, bool backwards, int16_t category);
    static Iterator *__fastcall FindToken(Self *self, void *, Iterator *out, uint32_t guid, int16_t start, uint16_t value,
                                          uint16_t mask, bool backwards, int16_t category);
    static Token *__fastcall FindTokenIf(Self *self, void *, cITSInventoryTokenFilter *filter);
    static Token *__fastcall GetTokenAt(Self *self, void *, int16_t index);
    static Iterator *__fastcall TokensEnd(Self *self, void *, Iterator *out);
    static int32_t __fastcall CountTokens(Self *self, void *, uint16_t value, uint16_t mask, int16_t category);
    static bool __fastcall AddEntry(Self *self, void *, Token *entry);
    static bool __fastcall AddEntryCount(Self *self, void *, uint32_t guid, uint16_t key, uint16_t flags, int16_t count);
    static bool __fastcall RemoveEntryCount(Self *self, void *, uint32_t guid, uint16_t key, int16_t count);
    static bool __fastcall RemoveEntry(Self *self, void *, uint32_t guid, uint16_t key);
    static bool __fastcall RemoveEntryAt(Self *self, void *, int16_t index);
    static Iterator *__fastcall FindEntry(Self *self, void *, Iterator *out, uint32_t guid, uint16_t key);
    static Iterator *__fastcall FindEntryByKey(Self *self, void *, Iterator *out, int32_t key, int16_t after);
    static Iterator *__fastcall EntryAt(Self *self, void *, Iterator *out, int16_t index);
    static bool __fastcall MoveEntryUp(Self *self, void *, int16_t index);
    static bool __fastcall MoveEntryDown(Self *self, void *, int16_t index);
    static Iterator *__fastcall EntriesBegin(Self *self, void *, Iterator *out);
    static Iterator *__fastcall EntriesEnd(Self *self, void *, Iterator *out);
    static void __fastcall ValidateTokens(Self *self, void *, KnownResourceIds *knownIds, int32_t *duplicates,
                                          int32_t *missing, int32_t *reserved);
    static bool __fastcall TransferToken(Self *self, void *, cITSInventory *from, int16_t index, bool copyProperties,
                                         bool moveObject);
    static bool __fastcall MergeEntryFrom(Self *self, void *, cITSInventory *from, int16_t index);
    // The removal loops and the record deletion (0x4e8510, 0x4e8650, 0x4e83c0, 0x4e9c80).
    static bool __fastcall RemoveTokensWithGuidIf(Self *self, void *, Self::HasGuid test);
    static bool __fastcall RemoveMatchingTokensIf(Self *self, void *, Self::MatchesGuidAndFlags test);
    static bool __fastcall RemoveMarkedTokensIf(Self *self, void *, Self::IsMarked test);
    static void __fastcall DeleteObjectRecords(Self *self, void *, Token *token);
};
