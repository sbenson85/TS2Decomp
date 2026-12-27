#pragma once
#include "gz/cGZPersistResourceKeyFilter.h"

#include <cstdint>
#include <set>

// cGZPersistResourceKeyFilterByTypes (0x10 bytes, game vtable 0xdcd07c, 5 slots): a key filter that accepts keys of any of the
// types it was given (cGZPersistResourceKeyFilterByType.h: of one). The object folder's PackageKeyFilter
// (ts/cTSObjectFolderParts.h) is the same class of the game's, not yet merged with this one. RVAs are 1.18.0.187.
class cGZPersistResourceKeyFilterByTypes : public cGZPersistResourceKeyFilter {
public:
    static constexpr uint32_t kOriginalVTable = 0xdcd07c;
    static const void *OwnVTable(); // our vtable (tests)

    ~cGZPersistResourceKeyFilterByTypes() override = default; // slot 4, the deleting destructor 0x4cfbc0

    void AddType(const uint32_t &type); // 0x4ee070
    bool IsKeyIncluded(const uint32_t *key) override; // slot 3, 0x4d40a0

private:
    std::set<uint32_t> mTypes; // +0x08
};
static_assert(sizeof(cGZPersistResourceKeyFilterByTypes) == 0x10);
