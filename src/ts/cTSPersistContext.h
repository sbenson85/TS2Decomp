#pragma once
#include "gz/cIGZPersistResource.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZRefCount.h"
#include "ts/cITSPersistContext.h"
#include "ts/cITSPersistResource.h"
#include "ts/PersistKey.h"

#include <cstdint>
#include <unordered_map>

// cTSPersistContext, the persistence context (game vtables 0xda7228 for cITSPersistContext at +0 and 0xda7270 for the
// cRZUnknown base at +4). RVAs are 1.18.0.187. The game constructs it.
//
// The index at +0x0c is a MSVC 14.40 std::unordered_map (0x20 bytes, as the game's: its erase 0x1fa500, try_emplace
// 0x1fa310, clear 0x1f9b80 and destructor 0x1fa5d0 are that library code) from a resource key to an Entry; nodes are
// 0x2c bytes (links, key at +8, entry at +0x18).
class cTSPersistContext : public cITSPersistContext, public cRZUnknown {
public:
    static constexpr uint32_t kVTable = 0xda7228; // the game's (the tests relate ours to it)
    static constexpr uint32_t kIdContext = 0x105231cf;

    struct Entry {
        uint8_t mDirty = 0;           // +0x18 (node) set by AddResource and SetDirty; Save clears it on success
        uint32_t mPriority = 0;       // +0x1c the order Save writes in (ascending)
        uint32_t mMask = 0xffffffffu; // +0x20 the entry is in a mask's set when (mask & entry mask) == entry mask
        cRZAutoRefCount<cITSPersistResource> mState;    // +0x24 the resource's dirty-state face, when it has one
        cRZAutoRefCount<cIGZPersistResource> mResource; // +0x28
    };
    using Index = std::unordered_map<PersistKey, Entry, PersistKeyHash, PersistKeyEqual>;

    // 0x1fa6e0 is the deleting destructor (reached through the +4 face's slot 3 thunk 0x1fa6c9): the index goes first
    // (each entry's resource released, then its state face), then the cRZUnknown base.
    cTSPersistContext(); // an empty context (the game constructs its own; not hooked)
    ~cTSPersistContext() override;

    // Slots 1 and 2 (thunks 0x1dab20 and 0x1e3970): the cRZUnknown base's count.
    uint32_t AddRef() override { return cRZUnknown::AddRef(); }
    uint32_t Release() override { return cRZUnknown::Release(); }

    // Slot 0, 0x1fabb0 (ret 8): null out: false. Id 0x105231cf: this, AddRef'd (the count at +8). Others: the cRZUnknown
    // base at +4 answers (0x1b945c: id 1).
    bool QueryInterface(uint32_t iid, void **out) override;
    // Slot 3, 0x1faaa0 (ret 0xc): FindIndexedResource (slot 7) answers when it can; otherwise the resource manager (cached
    // service 0xb390c0, slot 5 with iid 0x456b8f1d) loads it, it is asked for `iid` and, if it answers, added (slot 4
    // with 0, 0, -1). Returns whether `out` was filled.
    uint8_t GetResource(const PersistKey *key, uint32_t iid, void **out) override;
    // Slot 4, 0x1fa720 (ret 0x10): null or already indexed (slot 8 with the resource's key): false. Otherwise the
    // key's entry gets dirty, priority, mask and the resource, and its state face (0x456b8543) anew; dirty is or'ed
    // with the face's slot 14. Returns true.
    bool AddResource(cIGZPersistResource *resource, uint8_t dirty, uint32_t priority, uint32_t mask) override;
    // Slot 5, 0x1fabf0 (ret 4): drops the key's entry; whether there was one.
    bool RemoveResource(const PersistKey *key) override;
    // Slot 6, 0x1fab80 (ret 4): RemoveResource (slot 5), then the manager's slot 17 with the key; either result (al).
    uint8_t DeleteResource(const PersistKey *key) override;
    // Slot 7, 0x1faa00 (ret 0xc): the indexed resource's QueryInterface; false (al) when not indexed.
    uint8_t FindIndexedResource(const PersistKey *key, uint32_t iid, void **out) override;
    // Slot 8, 0x1faa60 (ret 4): whether the key is indexed (al).
    bool HasResource(const PersistKey *key) override;
    // Slot 10, 0x1faf50 (ret 8): sets the entry's dirty byte and tells its state face (slot 15). Whether indexed.
    bool SetDirty(const PersistKey *key, uint32_t dirty) override;
    // Slot 11, 0x1fa990 (ret 8): the entry's dirty byte, or its state face's slot 14 when it has one, into *out.
    bool GetDirty(const PersistKey *key, uint8_t *out) override;
    // Slot 12, 0x1faf00 (ret 8) and slot 13, 0x1fa940 (ret 8): set / get the entry's mask. Whether indexed.
    bool SetMask(const PersistKey *key, uint32_t mask) override;
    bool GetMask(const PersistKey *key, uint32_t *out) override;
    // Slot 14, 0x1fad60 (ret 8): Save(force, mask): the entries in the mask's set that are forced, dirty, or whose
    // state face says so (slot 14), by ascending priority (std::sort), are saved by the resource manager (slot 16
    // with the resource, 0): dirty = !saved, told to the state face (slot 15). Returns whether all saved.
    uint8_t Save(uint8_t force, uint32_t mask) override;
    // Slot 15, 0x1fa7f0: empties the index (releasing every entry's resource, then its face). Returns true.
    bool Clear() override;
    // Slot 16, 0x1fafb0 (ret 4): Release(mask): every entry in the mask's set is handed to the object the manager's
    // slot 3 returns (its slot 10 with a copy of the key) and dropped. Returns whether every hand-over said true.
    uint8_t ReleaseResources(uint32_t mask) override;

    // Slot 9, 0x1fac50 (ret 4): drops every entry whose key's second word (the group) is *group, in index order
    // (the entry's resource released, then its state face). Returns whether any was dropped (al).
    bool RemoveGroup(const uint32_t *group) override;

    Index mIndex; // +0x0c
};
static_assert(sizeof(cTSPersistContext) == 0x2c, "persist context size");

struct cTSPersistContextAdapters {
    using Self = cTSPersistContext;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t iid, void **out);
    static uint8_t __fastcall GetResource(Self *self, void *, const PersistKey *key, uint32_t iid, void **out);
    static bool __fastcall AddResource(Self *self, void *, cIGZPersistResource *resource, uint8_t dirty,
                                       uint32_t priority, uint32_t mask);
    static bool __fastcall RemoveResource(Self *self, void *, const PersistKey *key);
    static uint8_t __fastcall DeleteResource(Self *self, void *, const PersistKey *key);
    static uint8_t __fastcall FindIndexedResource(Self *self, void *, const PersistKey *key, uint32_t iid, void **out);
    static bool __fastcall HasResource(Self *self, void *, const PersistKey *key);
    static bool __fastcall RemoveGroup(Self *self, void *, const uint32_t *group);
    static bool __fastcall SetDirty(Self *self, void *, const PersistKey *key, uint32_t dirty);
    static bool __fastcall GetDirty(Self *self, void *, const PersistKey *key, uint8_t *out);
    static bool __fastcall SetMask(Self *self, void *, const PersistKey *key, uint32_t mask);
    static bool __fastcall GetMask(Self *self, void *, const PersistKey *key, uint32_t *out);
    static uint8_t __fastcall Save(Self *self, void *, uint8_t force, uint32_t mask);
    static bool __fastcall Clear(Self *self, void *);
    static uint8_t __fastcall ReleaseResources(Self *self, void *, uint32_t mask);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
};
