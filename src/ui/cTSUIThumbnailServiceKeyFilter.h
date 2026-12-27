#pragma once
// cTSPersistResourceKeyFilterByGroups: the key filter cTSUIThumbnailService lists a package's pictures with. RVAs are
// 1.18.0.187.
#include "gz/cGZPersistResourceKeyFilter.h"

#include <cstddef>
#include <cstdint>
#include <set>

namespace thumbsvc {

// The game's class of this name (in an unnamed namespace; vtable 0xdf39b0, 5 slots): accepts the keys whose group is in the
// set. Its constructor is inline in the one function that makes one (AdoptPackage, 0x72c0fd).
class KeyFilterByGroups : public cGZPersistResourceKeyFilter {
public:
    static constexpr uint32_t kVTable = 0xdf39b0;

    ~KeyFilterByGroups() override = default;          // slot 4 (deleting), 0x72590c
    bool IsKeyIncluded(const uint32_t *key) override; // slot 3, 0x72bac7

    std::set<uint32_t> mGroups; // +0x08
};
static_assert(sizeof(KeyFilterByGroups) == 0x10, "cTSPersistResourceKeyFilterByGroups size");
static_assert(offsetof(KeyFilterByGroups, mGroups) == 8, "cTSPersistResourceKeyFilterByGroups layout");

// What the game's vtable slots are hooked to.
struct KeyFilterByGroupsAdapters {
    static bool __fastcall IsKeyIncluded(KeyFilterByGroups *self, void *, const uint32_t *key);
    static KeyFilterByGroups *__fastcall DeletingDestructor(KeyFilterByGroups *self, void *, uint32_t flags);
};

} // namespace thumbsvc
