// A cTSObject test world: one block of random bytes holding the object at offset 0 and, after it, the objects its
// fields point at (fake vtables live outside it). A case builds the same world twice from one seed, runs the original
// on one copy and ours on the other, and compares the return value, the calls the fakes recorded and every byte that
// changed. Pointers into the world compare as offsets (Rel), so the two copies' different addresses never matter: every
// cell World::Link stores (and every cell World::PointerCell names) is registered for the case and normalized in both
// snapshots before they are compared.
#pragma once
#include "difftest.h"
#include "shape.h"
#include "vt_pairs.h"
#include "ts/cTSObject.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <random>
#include <utility>
#include <vector>

namespace tsworld {

constexpr size_t kBytes = 0x3000;

// Pointer cells registered by the case being built (World::Link / World::PointerCell), cleared by Run before each
// case; kept sorted and free of duplicates, so a cell is normalized once however often it is named. gLinkedCells tracks
// the subset actually written by World::Link, and gRandomBytes snapshots Randomize's fill so an untouched random word
// in an output-only PointerCell is never mistaken for a pointer into one copy's buffer if its 32-bit value happens to
// fall inside [&w.data, &w.data + kBytes).
inline std::vector<size_t> gCaseCells;
inline std::vector<size_t> gLinkedCells;
inline uint8_t gRandomBytes[kBytes];
inline bool gHasRandomBytes = false;

inline void AddSortedCell(std::vector<size_t> &vec, size_t at)
{
    const auto it = std::lower_bound(vec.begin(), vec.end(), at);
    if (it == vec.end() || *it != at) vec.insert(it, at);
}

inline void AddCaseCell(size_t at)
{
    AddSortedCell(gCaseCells, at);
}

inline bool IsLinkedCell(size_t at)
{
    return std::binary_search(gLinkedCells.begin(), gLinkedCells.end(), at);
}

struct World {
    alignas(8) uint8_t data[kBytes];

    cTSObject *Object() { return reinterpret_cast<cTSObject *>(data); }
    uint8_t *At(size_t at) { return data + at; }
    template <typename T> void Put(size_t at, T value) { std::memcpy(data + at, &value, sizeof(value)); }
    template <typename T> T Get(size_t at) const
    {
        T value;
        std::memcpy(&value, data + at, sizeof(value));
        return value;
    }
    // Stores a pointer to `target` bytes into the world at `at`, and registers the cell for normalization.
    void Link(size_t at, size_t target)
    {
        Put<void *>(at, data + target);
        AddCaseCell(at);
        AddSortedCell(gLinkedCells, at);
    }
    // Registers a pointer cell the case leaves null, or one only the code under test writes.
    void PointerCell(size_t at) { AddCaseCell(at); }
};

// The world being run and the calls its fakes have recorded so far.
inline World *gWorld = nullptr;
inline std::vector<uint32_t> gTrace;
// Fields holding pointers a case may store: compared as offsets (Rel) before and after, like every other address.
inline std::vector<size_t> gPointerCells;

// An address as an offset into the current world; other addresses as themselves, null as ~0.
inline uint32_t Rel(const void *p)
{
    if (!p) return ~0u;
    const auto a = reinterpret_cast<uintptr_t>(p);
    const auto base = reinterpret_cast<uintptr_t>(gWorld->data);
    if (a >= base && a < base + kBytes) return static_cast<uint32_t>(a - base);
    return static_cast<uint32_t>(a);
}

inline uint32_t RelWord(uint32_t address)
{
    return Rel(reinterpret_cast<const void *>(static_cast<uintptr_t>(address)));
}

// Records a fake's call: its slot, its object, then any arguments.
template <typename... Args> void Note(uint32_t slot, const void *self, Args... args)
{
    gTrace.push_back(slot);
    gTrace.push_back(Rel(self));
    (gTrace.push_back(static_cast<uint32_t>(args)), ...);
}

// Fills the world with the seed's random bytes and returns the generator, ready for the case's own choices.
inline std::mt19937 Randomize(World &w, uint32_t seed)
{
    std::mt19937 rng(seed * 2654435761u + 5);
    for (auto &b : w.data) b = static_cast<uint8_t>(rng());
    std::memcpy(gRandomBytes, w.data, kBytes);
    gHasRandomBytes = true;
    return rng;
}

// Every registered pointer cell (the test's gPointerCells and the case's gCaseCells, each once).
inline std::vector<size_t> AllPointerCells()
{
    std::vector<size_t> cells = gCaseCells;
    for (const size_t at : gPointerCells) AddSortedCell(cells, at);
    return cells;
}

inline bool IsUntouchedNoiseCell(const World &rawBefore, size_t at)
{
    return gHasRandomBytes && !IsLinkedCell(at) && std::memcmp(rawBefore.data + at, gRandomBytes + at, 4) == 0;
}

// Every registered pointer cell as an offset, leaving untouched random noise in unlinked cells unnormalized.
inline void RelativizePointerCells(World &w, const World &rawBefore)
{
    for (const size_t at : AllPointerCells()) {
        if (IsUntouchedNoiseCell(rawBefore, at) && std::memcmp(w.data + at, rawBefore.data + at, 4) == 0) continue;
        w.Put(at, Rel(w.Get<void *>(at)));
    }
}

struct Outcome {
    uint32_t ret = 0;
    std::vector<uint32_t> trace;
    std::vector<std::pair<size_t, uint8_t>> changes;
    bool operator==(const Outcome &) const = default;
};

// Builds the world with `prepare(world, seed)`, then runs `call(world)`.
template <typename Prepare, typename Call> Outcome Run(World &w, uint32_t seed, Prepare &prepare, Call &call)
{
    gWorld = &w;
    gCaseCells.clear();
    gLinkedCells.clear();
    gHasRandomBytes = false;
    prepare(w, seed);
    const World rawBefore = w;
    World before = w;
    RelativizePointerCells(before, rawBefore);
    gTrace.clear();
    Outcome out;
    out.ret = call(w);
    out.trace = gTrace;
    RelativizePointerCells(w, rawBefore);
    for (size_t i = 0; i < kBytes; ++i)
        if (before.data[i] != w.data[i]) out.changes.push_back({i, w.data[i]});
    gWorld = nullptr;
    return out;
}

template <typename Prepare, typename Original, typename Ours>
void Compare(difftest::Context &ctx, const char *name, uint32_t cases, Prepare prepare, Original original, Ours ours)
{
    static World a, b;
    for (uint32_t seed = 0; seed < cases; ++seed) {
        const Outcome oa = Run(a, seed, prepare, original);
        const Outcome ob = Run(b, seed, prepare, ours);
        ++ctx.cases;
        if (!(oa == ob))
            ctx.Fail("%s seed %u: returned 0x%x / 0x%x, %zu / %zu trace words, %zu / %zu bytes changed", name, seed, oa.ret,
                     ob.ret, oa.trace.size(), ob.trace.size(), oa.changes.size(), ob.changes.size());
    }
}

// Resolves a cTSObject member pointer (virtual or non-virtual) to its real code address without going through an MSVC
// vcall thunk, so fake-vtable World tests invoke our implementation directly.
template <typename Fn, typename Member> Fn Ours(Member member)
{
    void *code = shape::MemberCodeWord(member);
    uint32_t offset = 0;
    if (shape::VcallThunkOffset(code, &offset)) {
        auto *const vt = vtpair::OurTable(cTSObject::kVTablePrimary);
        return reinterpret_cast<Fn>(vt[offset / 4]);
    }
    return reinterpret_cast<Fn>(code);
}

} // namespace tsworld
