#pragma once
// Normalised words for the recording fakes (svcfx: tests/ts_services_fixture.h; drawfx: tests/drawfx_core.h). Lane PE,
// 2026-10-28, replacing the value-guessing Norm and its audit (docs/lane/test.md, "Normalised words").
//
// A word the fakes log has a declared kind; nothing is guessed from its value:
//   - data (an integer, a float's bits, an id, a colour) is logged as it is, whatever its value;
//   - a pointer is logged as a record of the object it points into and the byte offset, one word:
//       null                          0
//       a fake (svcfx, drawfx)        its id (200 + index for svcfx) at offset 0; svcfx's interior: 0xfa000000 | i << 12 | off
//       a registered block (AddRange) tag | offset (the tag is the object's id: the same object gets the same tag on both
//                                     sides, and AddRange checks tags cannot alias: below)
//       a heap block                  kHeapTag | number << 16 | offset: the blocks this thread allocates from StartHeap()
//                                     (svcfx::ResetAll, each side) are registered by the allocator itself; a block's number
//                                     is the order in which the side's records first reach it (0 for the first block
//                                     logged), so blocks compare up to a consistent renaming: the same objects reached in
//                                     the same order compare equal whatever their addresses and whatever else either side
//                                     allocated, and a pointer to another object than the first time, or to a new one where
//                                     the other side reaches a known one, differs
//       the thread's stack            kStack (both sides' frames differ: a stack object has no comparable offset)
//       the original image            the address itself (it is mapped at kGameBase on both sides: offset = address - base)
//       the runner's own image        kModuleTag | offset (statics of the tests and of src/)
//     anything else is an unregistered pointer: an error naming the address and where it was logged, and the test fails
//     (Errors(), through difftest::FailureNoteSources). It is never collapsed into something that could compare equal.
//   - a word whose kind the test did not declare is an error too when it is not zero, naming what to declare. Zero needs no
//     kind: null and 0 are the same record, so either reading logs the same thing on both sides.
// The hint in an undeclared word's error (Looks) says what the value resembles, for the person declaring it; it is never used
// to decide how to log the word.
#include "difftest.h"
#include "game/game.h"
#include "vt_pairs.h"

#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <source_location>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace normwords {

constexpr uint32_t kStack = 0x5ac00000;
constexpr uint32_t kModuleTag = 0xe8000000; // | offset (the runner image is under 128 MB)
constexpr uint32_t kFakeInterior = 0xfa000000; // svcfx: | index << 12 | offset, a pointer inside a fake
constexpr uint32_t kUnregistered = 0xffffbad0; // logged in place of an unregistered pointer (the test fails anyway)
constexpr uint32_t kUndeclared = 0xffffbad1;   // logged in place of an undeclared word that is not zero (likewise)
constexpr uint32_t kUntouched = 0xffffbad2;    // an out pointer the call left as the test set it (svcfx::NormOut)
constexpr uint32_t kLowestTag = 0x10000;       // tags below would alias null and the fakes' ids
constexpr uint32_t kHeapTag = 0x80000000;      // | rank << 16 | offset: a heap block allocated since StartHeap()
constexpr uint32_t kHeapSpan = 0x20000000;     // ranks below 0x2000, offsets up to 0xffff

struct Range {
    uintptr_t lo, hi;
    uint32_t tag;
};

// ---- errors: the test fails with them (harness/main.cpp asks every FailureNoteSources entry's errors()) ----
constexpr unsigned kMaxErrors = 16;
inline std::vector<std::string> gErrors, gErrorKeys;
inline unsigned gErrorTotal = 0;
// `key` names the word (its slot and argument, or its call site): one error per word, the first value it had.
inline void Error(const std::string &text, const std::string &key)
{
    difftest::NotCounted bookkeeping;
    ++gErrorTotal;
    for (const std::string &k : gErrorKeys)
        if (k == key) return;
    if (gErrors.size() < kMaxErrors) gErrors.push_back(text), gErrorKeys.push_back(key);
}
// For self-tests: the errors so far, and none left for the runner.
inline std::vector<std::string> TakeErrors()
{
    std::vector<std::string> out;
    out.swap(gErrors);
    gErrorKeys.clear();
    gErrorTotal = 0;
    return out;
}
inline void StopHeap();
inline void ClearDrawn();
inline unsigned gTestNumber;
inline void Begin() { TakeErrors(), StopHeap(), ClearDrawn(), ++gTestNumber; }
inline void Report(bool, std::vector<std::string> &) {}
inline void Errors(std::vector<std::string> &out)
{
    for (const std::string &e : gErrors) out.push_back("normalised words: " + e);
    if (gErrorTotal > gErrors.size())
        out.push_back("normalised words: " + std::to_string(gErrorTotal - gErrors.size()) + " more (repeats or past the first " +
                      std::to_string(kMaxErrors) + ")");
    TakeErrors();
}
inline const bool gHooked = (difftest::FailureNoteSources().push_back({&Begin, &Report, &Errors}), true);

inline std::string Site(const std::source_location &where)
{
    const char *file = where.file_name();
    for (const char *p = file; *p; ++p)
        if (*p == '\\' || *p == '/') file = p + 1;
    return std::string(file) + ":" + std::to_string(where.line());
}

// ---- the fixed objects ----
struct Span {
    uintptr_t lo = 0, hi = 0;
};
inline Span ImageOf(uintptr_t base)
{
    const auto *dos = reinterpret_cast<const IMAGE_DOS_HEADER *>(base);
    const auto *nt = reinterpret_cast<const IMAGE_NT_HEADERS32 *>(base + uintptr_t(dos->e_lfanew));
    return {base, base + nt->OptionalHeader.SizeOfImage};
}
inline const Span &Original()
{
    static const Span span = ImageOf(kGameBase);
    return span;
}
inline const Span &Module()
{
    static const Span span = ImageOf(uintptr_t(GetModuleHandleW(nullptr)));
    return span;
}
inline bool OnStack(uint32_t value)
{
    const auto *tib = reinterpret_cast<const NT_TIB *>(NtCurrentTeb());
    return value >= uintptr_t(tib->StackLimit) && value < uintptr_t(tib->StackBase);
}

// ---- heap blocks, registered by the allocator (difftest::WatchHeap: the original's HeapAlloc and our CRT's alike) ----
struct HeapBlock {
    uintptr_t lo, hi; // hi: one past the end, which belongs to the block too (an end pointer)
    uint32_t ordinal; // allocation order since StartHeap (diagnostics)
    uint32_t number;  // 1 + the order in which records first reached it; 0 until then
};
constexpr size_t kMaxHeapBlocks = 1 << 17; // a whole saved lot keeps more than 32,768 alive
inline HeapBlock gHeap[kMaxHeapBlocks]; // the live blocks, in no order
inline size_t gHeapLive = 0;
inline uint32_t gHeapNext = 0;
inline uint32_t gHeapNumbered = 0;
inline bool gHeapOverflow = false;
// The live blocks by start address: an open-addressing table (linear probing) of 1 + their index in gHeap, so that every
// allocation and free costs a probe or two instead of a scan of the live blocks (a test that logs many calls keeps tens of
// thousands alive). Twice the blocks' capacity keeps the probes short. An entry holds the generation it was made in:
// bumping the generation empties the table (StartHeap runs at every side's start).
constexpr size_t kHeapIndexSize = kMaxHeapBlocks * 2;
struct HeapIndexEntry {
    uint32_t generation;
    uint32_t entry; // 1 + the block's index in gHeap; 0 empty
};
inline HeapIndexEntry gHeapIndex[kHeapIndexSize];
inline uint32_t gHeapGen = 1;
inline size_t HeapHash(uintptr_t lo) { return size_t((uint32_t(lo) >> 3) * 0x9e3779b1u >> 14); } // kHeapIndexSize: 18 bits
static_assert(kHeapIndexSize == size_t(1) << (32 - 14));
inline size_t HeapEntry(size_t h) { return gHeapIndex[h].generation == gHeapGen ? gHeapIndex[h].entry : 0; } // 0 empty
inline size_t HeapSlotOf(uintptr_t lo) // the index entry holding lo, or the empty entry where it would go
{
    size_t h = HeapHash(lo);
    while (HeapEntry(h) && gHeap[HeapEntry(h) - 1].lo != lo) h = (h + 1) & (kHeapIndexSize - 1);
    return h;
}
inline void HeapSetEntry(size_t h, size_t entry) { gHeapIndex[h] = {gHeapGen, uint32_t(entry)}; }
inline void HeapUnindex(size_t h) // backward-shift deletion: the entries after the hole that probed past it move up
{
    HeapSetEntry(h, 0);
    for (size_t j = (h + 1) & (kHeapIndexSize - 1); HeapEntry(j); j = (j + 1) & (kHeapIndexSize - 1)) {
        const size_t home = HeapHash(gHeap[HeapEntry(j) - 1].lo);
        if (((j - home) & (kHeapIndexSize - 1)) >= ((j - h) & (kHeapIndexSize - 1)))
            HeapSetEntry(h, HeapEntry(j)), HeapSetEntry(j, 0), h = j;
    }
}
// The callbacks run inside the heap wrappers: they never allocate.
inline HeapBlock *HeapAt(uintptr_t lo)
{
    const size_t e = HeapEntry(HeapSlotOf(lo));
    return e ? &gHeap[e - 1] : nullptr;
}
// A block registered again (reported by two layers, or freed where no watcher saw it) replaces the old entry.
inline void HeapAllocated(void *p, size_t bytes)
{
    if (HeapBlock *b = HeapAt(uintptr_t(p))) return void(*b = {uintptr_t(p), uintptr_t(p) + bytes, gHeapNext++, 0});
    if (gHeapLive == kMaxHeapBlocks) return void(gHeapOverflow = true);
    HeapSetEntry(HeapSlotOf(uintptr_t(p)), gHeapLive + 1);
    gHeap[gHeapLive++] = {uintptr_t(p), uintptr_t(p) + bytes, gHeapNext++, 0};
}
inline void HeapResized(void *p, size_t bytes)
{
    if (HeapBlock *b = HeapAt(uintptr_t(p))) b->hi = b->lo + bytes;
}
inline void HeapFreed(void *p)
{
    const size_t h = HeapSlotOf(uintptr_t(p));
    if (!HeapEntry(h)) return;
    const size_t at = HeapEntry(h) - 1;
    HeapUnindex(h);
    if (at != --gHeapLive) { // the last block moves into the hole
        gHeap[at] = gHeap[gHeapLive];
        HeapSetEntry(HeapSlotOf(gHeap[at].lo), at + 1);
    }
}
inline void HeapClear()
{
    gHeapLive = 0, gHeapNext = 0, gHeapNumbered = 0, gHeapOverflow = false;
    if (++gHeapGen == 0) gHeapGen = 1, std::memset(gHeapIndex, 0, sizeof(gHeapIndex));
}
inline const difftest::HeapWatcher gHeapWatcher{&HeapAllocated, &HeapResized, &HeapFreed};
// ---- drawn words (lane 261119g): the filler a fixture lays from a drawn engine ----
// A fixture that lays an object's words from a random engine (`Put(self + i, fill())`) and dumps them through a permissive
// normaliser (evfx::Rec: a record when the word points into something registered, else the word) would turn a drawn word
// that happens to equal a live address on ONE side (both sides' blocks sit at different addresses) into a record there
// and leave it raw on the other: a one-word difference in one run of many (the flakes of 2026-11-19). So every drawn
// word is registered as it is laid or drawn (Drawn(w): the same values on both sides, as both sides lay the same draws),
// and the permissive normaliser (Permissive, below) logs a registered value as it is, on both sides, whatever it points
// into at the time, and takes no heap block's number for it. Pointer() itself (the strict svcfx / drawfx 'p' words)
// ignores the registry: there a drawn word in a pointer word stays an error.
// What that costs: a word equal to a drawn value compares raw (exact equality), so a heap pointer whose address equals
// a registered value exactly is raw on that side and a record on the other: the test fails (never passes). Each pair
// (registered value, heap pointer dumped) has one chance in 2^32, so the risk grows with the values registered at once:
// register drawn words only (never a value derived from a pointer: a heap address reused later collides for sure), and
// keep them no longer than needed (below).
// Lifetime: a test's draws are often made before its sides start (a Draw struct, then side A, then side B), so a value
// stays registered through the side start it was drawn before and the next kDrawnSides - 1 ones (StartHeap: each side's
// start moves on a generation): drawn before A (age 2 in B), laid in A (age 1 in B), laid in B. Three, no more: each
// older generation adds a seed's draws to the collision risk (the full suite's sweep found no value dumped that was drawn
// only three or more side starts before, other than recurring constants), and the whole registry is cleared at a test's
// start (Begin). One table per generation (open addressing, at most half full); a full one is an error (the test
// fails), never a silent fall back.
constexpr unsigned kDrawnSides = 3;
constexpr size_t kDrawnSize = 1 << 15;
struct DrawnTable {
    uint32_t value[kDrawnSize];
    uint32_t stamp[kDrawnSize]; // an entry is live when it equals the table's `live`
    std::source_location site[kDrawnSize]; // where it was registered (the sweep's REG lines)
    uint32_t live = 1;
    size_t count = 0;
};
inline DrawnTable gDrawn[kDrawnSides];
inline unsigned gDrawnAt = 0; // the generation draws go into now
inline bool gDrawnFull = false;
inline size_t DrawnHash(uint32_t v) { return size_t(v * 0x9e3779b1u >> 16) & (kDrawnSize - 1); }
inline void EmptyDrawn(DrawnTable &t)
{
    t.count = 0;
    if (++t.live == 0) t.live = 1, std::memset(t.stamp, 0, sizeof(t.stamp));
}
inline void ClearDrawn() // a test's start
{
    for (DrawnTable &t : gDrawn) EmptyDrawn(t);
    gDrawnFull = false;
}
inline void NextDrawnSide() // a side's start: the oldest generation goes
{
    gDrawnAt = (gDrawnAt + 1) % kDrawnSides;
    EmptyDrawn(gDrawn[gDrawnAt]);
}
// Below 0x10000 and in the top 64 KB nothing is mapped (no pointer there): such words are never registered.
inline bool CouldPoint(uint32_t v) { return v >= 0x10000 && v < 0xffff0000u; }
inline bool InDrawn(const DrawnTable &t, uint32_t v)
{
    if (!t.count) return false;
    for (size_t h = DrawnHash(v); t.stamp[h] == t.live; h = (h + 1) & (kDrawnSize - 1))
        if (t.value[h] == v) return true;
    return false;
}
inline bool IsDrawn(uint32_t v)
{
    if (!CouldPoint(v)) return false;
    for (const DrawnTable &t : gDrawn)
        if (InDrawn(t, v)) return true;
    return false;
}
inline void SweepDrawn(uint32_t v, const std::source_location &where); // below (TS2_RAW_SWEEP)
// Registers a drawn word and returns it: `Put(self + i, Drawn(fill()))`. Never allocates (it runs inside a side).
inline uint32_t Drawn(uint32_t v, const std::source_location &where = std::source_location::current())
{
    if (!CouldPoint(v)) return v;
    SweepDrawn(v, where);
    DrawnTable &t = gDrawn[gDrawnAt];
    size_t h = DrawnHash(v);
    for (; t.stamp[h] == t.live; h = (h + 1) & (kDrawnSize - 1))
        if (t.value[h] == v) return v;
    if (t.count >= kDrawnSize / 2) {
        if (!gDrawnFull) Error("more drawn words in one side than the drawn-word table holds (normwords::Drawn)", "drawn table");
        gDrawnFull = true;
        return v;
    }
    t.value[h] = v, t.stamp[h] = t.live, ++t.count;
    t.site[h] = where;
    return v;
}
// The `n` bytes at `p` (whole words) as drawn: for a buffer a fixture filled from an engine bytewise, or words whose
// bytes are partly drawn.
inline void DrawnBytes(const void *p, size_t n, const std::source_location &where = std::source_location::current())
{
    for (size_t i = 0; i + 4 <= n; i += 4) {
        uint32_t w;
        std::memcpy(&w, static_cast<const uint8_t *>(p) + i, 4);
        Drawn(w, where);
    }
}

// From here on (a side's start) this thread's heap blocks are numbered from 0; the blocks allocated before are no longer
// registered (a pointer into one is unregistered). The drawn words move on a generation (NextDrawnSide).
inline void StartHeap()
{
    difftest::WatchHeap(nullptr);
    HeapClear();
    NextDrawnSide();
    difftest::WatchHeap(&gHeapWatcher);
}
inline void StopHeap()
{
    difftest::WatchHeap(nullptr);
    HeapClear();
}
// The innermost block `value` points into, else the block it ends (an end pointer). Inside first: blocks can be adjacent
// (a pool allocator's), and the next block's start is not the previous one's end. Innermost: a pool's chunk (from the
// heap) holds the blocks it hands out (from the pool's own allocation, watched too), and the block is the object.
inline HeapBlock *HeapBlockOf(uint32_t value)
{
    HeapBlock *best = nullptr;
    for (size_t i = gHeapLive; i-- > 0;)
        if (value >= gHeap[i].lo && value < gHeap[i].hi && (!best || gHeap[i].hi - gHeap[i].lo < best->hi - best->lo))
            best = &gHeap[i];
    if (best) return best;
    for (size_t i = gHeapLive; i-- > 0;)
        if (value == gHeap[i].hi) return &gHeap[i];
    return nullptr;
}

// The record of a pointer that is not a fake (the fixture checks its fakes first): see the header. False when it points
// into no registered object: then the caller reports Unregistered with where it was logged.
inline bool Pointer(uint32_t value, const std::vector<Range> &ranges, uint32_t &record)
{
    record = 0;
    if (!value) return true;
    for (const Range &r : ranges)
        if (value >= r.lo && value < r.hi) return record = r.tag | uint32_t(value - r.lo), true;
    if (HeapBlock *b = HeapBlockOf(value)) {
        const uint32_t offset = uint32_t(value - b->lo);
        const uint32_t number = b->number ? b->number - 1 : gHeapNumbered;
        if (number >= kHeapSpan >> 16 || offset > 0xffff) return record = kUnregistered, false;
        if (!b->number) b->number = ++gHeapNumbered;
        return record = kHeapTag | number << 16 | offset, true;
    }
    if (OnStack(value)) return record = kStack, true;
    if (value >= Original().lo && value < Original().hi) return record = value, true;
    // A vtable pair's table of ours (tests/vt_pairs.h) is recorded as the game's table it stands for.
    if (const uint32_t game = vtpair::ToGame(uint32_t(value)); game != value) return record = game, true;
    if (value >= Module().lo && value < Module().hi) return record = kModuleTag | uint32_t(value - Module().lo), true;
    record = kUnregistered;
    return false;
}
// The permissive normaliser of the laid-object fixtures (evfx::Rec, tmfx::Rec): a pointer's record, else the word as it
// is. With TS2_RAW_SWEEP=<file>, each word it leaves raw that could be an address (CouldPoint) and is not a drawn word is
// appended to the file with the test's number in the run (Begin counts; -Jobs 1 to map it to a name) and the dump site:
// such a word becomes a record on a side where it happens to point into something live, so each one is a word to lay
// with Drawn() (filler) or to dump as data (not through Rec). No heap use (a CRT FILE would allocate inside a side and
// change what the side's heap records see): a Win32 handle and a stack buffer.
inline HANDLE RawSweepFile()
{
    static const HANDLE file = [] {
        char path[MAX_PATH];
        const DWORD n = GetEnvironmentVariableA("TS2_RAW_SWEEP", path, MAX_PATH);
        if (!n || n >= MAX_PATH) return HANDLE(nullptr);
        const HANDLE h = CreateFileA(path, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS,
                                     FILE_ATTRIBUTE_NORMAL, nullptr);
        return h == INVALID_HANDLE_VALUE ? HANDLE(nullptr) : h;
    }();
    return file;
}
inline void SweepLine(const char *kind, const std::source_location &where, uint32_t v)
{
    const HANDLE sweep = RawSweepFile();
    static unsigned lines = 0;
    if (!sweep || lines++ >= 200000) return;
    char line[400];
    const char *const file = where.file_name(), *const slash = std::strrchr(file, '\\');
    const int n = std::snprintf(line, sizeof(line), "%s\t%u\t%s:%u\t%08x\n", kind, gTestNumber, slash ? slash + 1 : file,
                                unsigned(where.line()), v);
    DWORD written;
    if (n > 0) WriteFile(sweep, line, DWORD(n < int(sizeof(line)) ? n : int(sizeof(line)) - 1), &written, nullptr);
}
// The sweep's check of a drawn word: whether it points into something whose record differs between the sides (a range,
// a live heap block, the stack), without numbering a block.
inline bool PointsIntoSideObject(uint32_t v, const std::vector<Range> *ranges)
{
    if (ranges)
        for (const Range &r : *ranges)
            if (v >= r.lo && v < r.hi) return true;
    return HeapBlockOf(v) || OnStack(v);
}
// LAID: a drawn word that points into a live heap block or the stack as it is registered (a fixture registering a
// pointer, or filler that happens to); HIT: a registered word that points into a range, block or the stack as it is
// dumped (logged raw where its record would differ), followed by a REG line per generation holding it (its Drawn site and
// age). A HIT into a heap block on one side only is a flake: the filler case the registry exists for (both sides HIT),
// or a real pointer equal to a drawn value (one side only: find the REG site).
inline void SweepDrawn(uint32_t v, const std::source_location &where)
{
    if (RawSweepFile() && PointsIntoSideObject(v, nullptr)) SweepLine("LAID", where, v);
}
inline uint32_t Permissive(uint32_t v, const std::vector<Range> &ranges, const std::source_location &where)
{
    if (IsDrawn(v)) { // a drawn word (above): as it is on both sides, and no heap block's number taken
        if (RawSweepFile() && PointsIntoSideObject(v, &ranges)) {
            SweepLine("HIT", where, v);
            for (unsigned g = 0; g < kDrawnSides; ++g) { // where it was registered, and how many side starts ago
                const DrawnTable &t = gDrawn[g];
                if (t.count)
                    for (size_t h = DrawnHash(v); t.stamp[h] == t.live; h = (h + 1) & (kDrawnSize - 1))
                        if (t.value[h] == v) {
                            char kind[] = "REG age 0";
                            kind[8] = char('0' + (gDrawnAt + kDrawnSides - g) % kDrawnSides);
                            SweepLine(kind, t.site[h], v);
                        }
            }
        }
        return v;
    }
    uint32_t record;
    if (Pointer(v, ranges, record)) return record;
    if (RawSweepFile() && CouldPoint(v)) SweepLine("RAW", where, v);
    return v;
}
// A buffer's words as a fixture laid them (a snapshot taken just before the call), for the test-local normalisers that
// turn a word the body STORED into a record (a block's index: `index >= 0 ? tag + index : w`). Such a normaliser must
// never look at a word the body left alone: that word is filler (or data) and, whenever it happens to equal a live
// block's address on one side only, it became a record there and stayed raw on the other (lane 261119j: AnimChannels_
// UberQ_Construct seed 173, a filler word 0df9b7c0 that was ours' block 1). Keyed by the word's position, not its
// value, so it also holds for a pointer the body stores that equals some other laid word (the registry of Drawn
// would turn that one raw on one side).
inline void SnapLaid(uint32_t *laid, const void *p, size_t bytes) { std::memcpy(laid, p, bytes / 4 * 4); }
// `w` at a position that held `laid`: raw while unchanged, else the record `tag + index` of the block it points at
// (`indexOf(w)` >= 0), else raw.
template <class IndexOf> inline uint32_t StoredBlock(uint32_t w, uint32_t laid, uint32_t tag, IndexOf &&indexOf)
{
    if (w == laid) return w;
    const int index = indexOf(w);
    return index >= 0 ? tag + uint32_t(index) : w;
}
inline FILE *KindsFile(); // below: the sweep file
// The sweep's note of a pointer that did point into a registered object (what kind of object), a few per site: a word
// declared 'p' that only ever held data shows up as a site with no such lines.
inline void Registered(uint32_t record, const std::string &where)
{
    difftest::NotCounted bookkeeping;
    const char *kind = record < 0x10000                         ? "fake"
                       : (record & 0xff000000) == kFakeInterior ? "fake interior"
                       : record == kStack                        ? "stack"
                       : record >= kHeapTag && record < kHeapTag + kHeapSpan ? "heap"
                       : (record & 0xf8000000) == kModuleTag     ? "module"
                       : record >= Original().lo && record < Original().hi ? "original"
                                                                 : "range";
    const std::string line = "PTR\t" + where + "\t" + kind;
    static std::unordered_set<std::string> seen;
    if (seen.insert(line).second) std::fprintf(KindsFile(), "%s\n", line.c_str()), std::fflush(KindsFile());
}
inline void Unregistered(uint32_t value, const std::string &where)
{
    char text[480], why[160];
    if (const HeapBlock *b = HeapBlockOf(value))
        std::snprintf(why, sizeof(why), "live heap block (allocation #%u of this side) at +%#x: past the heap records' range", b->ordinal,
                      unsigned(value - b->lo));
    else
        std::snprintf(why, sizeof(why), "%s",
                      value < 0x10000 ? "below 0x10000: data passed as a pointer?"
                      : gHeapOverflow ? "more heap blocks than the registry holds"
                                      : "memory allocated before the side started (ResetAll), by another thread, or not "
                                        "from the heap");
    std::snprintf(text, sizeof(text),
                  "%s: pointer %08x points into no registered object (%s): register the block it points into (AddRange "
                  "with a tag) or, if the word is data, declare it as data",
                  where.c_str(), value, why);
    Error(text, where);
    if (FILE *const sweep = KindsFile()) {
        difftest::NotCounted bookkeeping;
        char line[400];
        std::snprintf(line, sizeof(line), "UNREG\t%s\t%.12s\t%08x", where.c_str(), why, value);
        static std::unordered_set<std::string> seen;
        static std::unordered_map<std::string, unsigned> perSite;
        if (!seen.count(line) && perSite[where] < 12)
            seen.insert(line), ++perSite[where], std::fprintf(sweep, "%s\n", line), std::fflush(sweep);
    }
}

// What an undeclared word resembles, for the error that asks for its kind (a hint, never used to log it).
inline std::string Looks(uint32_t value, const std::vector<Range> &ranges)
{
    char text[120];
    for (const Range &r : ranges)
        if (value >= r.lo && value < r.hi) {
            std::snprintf(text, sizeof(text), "inside block tag %08x at +%#x: a pointer?", r.tag, unsigned(value - r.lo));
            return text;
        }
    if (value < 0x10000) return "below 0x10000: data?";
    if (const HeapBlock *b = HeapBlockOf(value)) {
        std::snprintf(text, sizeof(text), "inside live heap block (allocation #%u) at +%#x: a pointer?", b->ordinal, unsigned(value - b->lo));
        return text;
    }
    if (OnStack(value)) return "a stack address: a pointer?";
    if (value >= Original().lo && value < Original().hi) {
        std::snprintf(text, sizeof(text), "in the original image (rva %#x): a pointer?", unsigned(value - Original().lo));
        return text;
    }
    if (value >= Module().lo && value < Module().hi) return "in the runner's image: a pointer?";
    MEMORY_BASIC_INFORMATION info;
    if (VirtualQuery(reinterpret_cast<const void *>(uintptr_t(value)), &info, sizeof(info)) == sizeof(info) &&
        info.State == MEM_FREE)
        return "free address space: data?";
    return "mapped memory in no registered block";
}

// Sweeps for declaring kinds (TS2_NORM_KINDS=<file>): every undeclared word's name and what it looked like, each pair once
// per run, appended to the file (lane PE's migration; the hint is for the person declaring, never a decision).
inline FILE *KindsFile()
{
    static FILE *file = [] {
        char path[MAX_PATH];
        const DWORD n = GetEnvironmentVariableA("TS2_NORM_KINDS", path, MAX_PATH);
        return n && n < MAX_PATH ? std::fopen(path, "a") : nullptr;
    }();
    return file;
}


// An undeclared word that is not zero: `what` names it, `declare` says how to declare its kind. Returns the word to log in
// its place (kUndeclared, the same on both sides: the error is the failure, not a difference it would cause).
inline uint32_t Undeclared(uint32_t value, const std::string &what, const std::string &declare, const std::vector<Range> &ranges)
{
    FILE *const sweep = KindsFile();
    // The sweep's lines per word, and the values looked at per word (Looks is slow: VirtualQuery; a few hundred values of
    // one word show what it holds).
    static std::unordered_map<std::string, unsigned> perWord, looked;
    bool known = gErrors.size() >= kMaxErrors; // (a word past the first errors only counts)
    for (const std::string &k : gErrorKeys) known = known || k == what;
    if (sweep ? ++looked[what] > 256 : known) return ++gErrorTotal, kUndeclared;
    const std::string looks = Looks(value, ranges);
    char text[480];
    std::snprintf(text, sizeof(text), "%s = %08x has no declared kind (it looks like: %s): declare it %s", what.c_str(), value,
                  looks.c_str(), declare.c_str());
    Error(text, what);
    if (sweep) {
        difftest::NotCounted bookkeeping;
        std::string line = what + "\t" + looks.substr(0, looks.find(':'));
        if (looks.rfind("mapped", 0) == 0) { // the values themselves, a few per word: constant ones are pointers, varied data
            char hex[12];
            std::snprintf(hex, sizeof(hex), "\t%08x", value);
            line += hex;
        }
        static std::unordered_set<std::string> seen;
        if (!seen.count(line) && perWord[what] < 12)
            seen.insert(line), ++perWord[what], std::fprintf(sweep, "%s\n", line.c_str()), std::fflush(sweep);
    }
    return kUndeclared;
}

inline uint32_t LowBit(uint32_t v) { return v & (0u - v); }
// AddRange's checks: a tag is an object's id, so two objects must never log the same word. The tag leaves the offset's bits
// clear (tag | offset == tag + offset), is not below kLowestTag, and its words [tag, tag + size) overlap no other tag's, the
// stack record's, the original image's addresses or the runner image's records.
inline void CheckTag(const std::vector<Range> &ranges, uintptr_t lo, uintptr_t hi, uint32_t tag, const std::source_location &where)
{
    const uint64_t size = hi - lo, first = tag, last = uint64_t(tag) + (size ? size : 1);
    char text[400];
    auto fail = [&](const char *why) {
        std::snprintf(text, sizeof(text), "%s: AddRange tag %08x for a block of %#llx bytes: %s", Site(where).c_str(), tag,
                      static_cast<unsigned long long>(size), why);
        Error(text, text);
    };
    if (tag < kLowestTag) return fail("a tag below 0x10000 aliases null and the fakes' ids");
    if (size > 1 && LowBit(tag) && LowBit(tag) < size) return fail("the offsets reach into the tag's own bits");
    auto overlaps = [&](uint64_t a, uint64_t b) { return first < b && a < last; };
    if (overlaps(kStack, kStack + 1)) return fail("its words include the stack record");
    if (overlaps(kFakeInterior, kFakeInterior + 0x100000)) return fail("its words overlap the fakes' interior records");
    if (overlaps(kHeapTag, uint64_t(kHeapTag) + kHeapSpan)) return fail("its words overlap the heap blocks' records");
    if (overlaps(kUnregistered, kUntouched + 1)) return fail("its words include the unregistered / undeclared / untouched words");
    if (overlaps(Original().lo, Original().hi)) return fail("its words overlap the original image's addresses");
    if (overlaps(kModuleTag, kModuleTag + (Module().hi - Module().lo))) return fail("its words overlap the runner image's records");
    for (const Range &r : ranges)
        if (r.tag != tag && overlaps(r.tag, uint64_t(r.tag) + (r.hi - r.lo ? r.hi - r.lo : 1))) {
            char why[120];
            std::snprintf(why, sizeof(why), "its words overlap tag %08x's (a block of %#x bytes)", r.tag, unsigned(r.hi - r.lo));
            return fail(why);
        }
}

} // namespace normwords
