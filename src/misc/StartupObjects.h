#pragma once
// Small objects the image's static initialisers construct, whose classes are otherwise unknown (lane HQ; the owned
// entries are lane HD's src/app/StaticInitConstructed.cpp, slots 110, 134, 212, 509-511, 637, 638, and lane HF's slot
// 512). Each constructor is hooked at its RVA (the statics' are the only callers of most; 0xc0a664 has six more) and the
// owned entries call it. Names are by layout and behaviour; the classes' own names are not known.
#include "app/StaticInitContainers.h"
#include "rz/cRZCriticalSection.h"

#include <cstddef>
#include <cstdint>
#include <list>
#include <vector>

class cRZString;

namespace startupobj {

// A raw (key, value) input point for ZeroedVector20::SetPoints (0xc0a77a).
struct CurvePoint {
    float x;
    float y;
};
static_assert(sizeof(CurvePoint) == 8);

// Slot 212's object (and six other callers' locals): a piecewise-linear curve. Its points (20 bytes each, sorted by key)
// are a std::vector the loader (0xc0a86a / 0xc0a77a) fills, nothing destroys one by one; a count follows the vector.
struct Element20 {
    float key;    // +0x00: the input this point sits at
    float value;  // +0x04: the curve's value at the key
    float origin; // +0x08: the line from the previous point to this one: (x - origin) * slope + offset
    float offset; // +0x0c
    float slope;  // +0x10
};
static_assert(sizeof(Element20) == 0x14);
struct ZeroedVector20 {
    std::vector<Element20> items; // +0 (first, last, end)
    int32_t count;                // +0xc: the points the evaluator reads (the loader sets it; the constructor zeroes it)
    ZeroedVector20 *Construct();  // 0xc0a664 (thiscall, returns this): the four words zero
    // 0xc0a6a1 (thiscall, ret 4, the answer in st0): the curve at x. A binary search over the count finds the first point
    // whose key is above x (a NaN x or key is never above). With none before it (index 0, or a count of 0 or 1) the answer
    // is the first point's value; with x at or past the last key (not a NaN) the last point's; else the line stored with
    // that point, in float arithmetic. The vector is read unchecked (an empty one with a count reads through its null
    // first pointer).
    float Evaluate(float x) const;
    // 0xc0a77a (thiscall, ret 4, bool in al): replaces the curve's segments from `points` (keeping capacity), updates
    // `count`, and returns whether `points` is non-empty.
    __declspec(noinline) bool SetPoints(const std::vector<CurvePoint> &points);
    // 0xc0a86a (thiscall, ret 4, bool in al): splits comma-separated `text` into up to 40 tokens; when the token count is
    // even, parses (x, y) float pairs with rztext::ParseDouble and loads them via SetPoints.
    __declspec(noinline) bool ParseFromString(const cRZString &text);
};
static_assert(sizeof(ZeroedVector20) == 16);

// The fixed-size pools (slots 509-511, 637, 638: the windowing code's): RZMalloc'd chunks of `chunkBytes` linked through
// their first word (the image's exit thunk 0x940e4e frees them).
struct PoolChunk {
    PoolChunk *next;
};
struct FixedPool {
    uint32_t elementSize; // +0: at least 4
    uint32_t chunkBytes;  // +4: elementSize * (128 below 0x200, 32 below 0x800, else 16)
    PoolChunk *chunks;    // +8: not written by the constructor (zero in the file)
    // 0x945bd6 (thiscall, ret 4): the two sizes. Returns nothing (eax is the chunk bytes, which no caller reads).
    void Construct(uint32_t elementSize);
    static uint32_t ChunkBytes(uint32_t elementSize);
};

// Slot 110's object (network-web): a std::list<uint32_t> and a lock.
struct ListAndLock {
    std::list<uint32_t> items; // +0 (head, size)
    cRZCriticalSection lock;   // +8
    ListAndLock *Construct();  // 0x1ce3f3 (thiscall, returns this): the list (the library constructor), then the lock
};
static_assert(sizeof(std::list<uint32_t>) == 8 && offsetof(ListAndLock, lock) == 8);

// Slot 512's object at 0x10f4eb8: an unordered set of 36-byte {cRZString, dword} records (lane HF's NamedWordHash36).
struct NamedWordHashSet {
    staticinit::NamedWordHash36 set;
    // 0x97df6d (thiscall, ret 8; std::_Hash's constructor from the traits and the allocator): max load factor 1.0f (the
    // traits' word is copied first, then overwritten), the list (a head node), 16 bucket entries at the list's end, mask
    // 7, max index 8. The arguments carry nothing else (an empty comparator and allocator).
    NamedWordHashSet *Construct(const void *traits, const void *allocator);
};
static_assert(sizeof(NamedWordHashSet) == 0x20);

// Slot 134's object at 0x10cca4e (empty; only its constructor runs): it resets the module's record pool before slot 135
// constructs the 401 records in it.
struct RecordPoolReset {
    static constexpr uint32_t kRecords = 0x10cca58;     // 401 records of 0x7c bytes (slot 135 constructs them)
    static constexpr uint32_t kRecordBytes = 0xc23c;
    static constexpr uint32_t kCount = 0x10cca40;       // dword, zeroed
    static constexpr uint32_t kReady = 0xff8ba8;        // byte, set to 1
    static constexpr uint32_t kObjects = 0x10d8ca0;     // a vector of 0x20-byte objects: {first, last, ...}
    // 0x26bbb0 (thiscall, returns this): the records zeroed, the count zero, the flag set, then each object in the
    // vector destroyed in place (its slot 33, the vector deleting destructor, with flags 0) and the vector emptied
    // (last = first; nothing freed).
    RecordPoolReset *Construct();
};

} // namespace startupobj
