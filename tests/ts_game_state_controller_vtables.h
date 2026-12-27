#pragma once

// cTSGameStateController's vtables: the original's, and ours, read off an object of our class.

#include "ts/cTSGameStateController.h"
#include "vt_pairs.h"

#include <cstdint>
#include <cstring>
#include <new>

namespace gsc_tables {

inline constexpr uint32_t kOriginalVTable = 0xe9996c;
inline constexpr uint32_t kOriginalTargetVTable = 0xe99a04; // of the face at +4

template <size_t Offset> const void *OwnTable()
{
    alignas(8) uint8_t storage[sizeof(cTSGameStateController)];
    auto *const sample = ::new (storage) cTSGameStateController;
    const void *table = nullptr;
    std::memcpy(&table, storage + Offset, sizeof(table));
    sample->cTSGameStateController::~cTSGameStateController();
    return table;
}

// Our function in a slot of the face at +0 or of the one at +4.
inline const void *OwnSlot(uint32_t face, uint32_t index)
{
    static const void *const sTables[] = {OwnTable<0>(), OwnTable<4>()};
    return static_cast<void *const *>(sTables[face / 4])[index];
}

} // namespace gsc_tables
