// nTSWorld::cProxyManager (lane 261208o, campaign world-lot WL-3c): differential tests of the manager's lifecycle,
// serialisation, original (by RVA) against ours on equal objects.
// - QueryInterface 0x81bbe0, Init 0x81adc0, Shutdown 0x81d070, the destructor 0x81ab60 and its deleting form 0x81acf0.
// - Write 0x81cfc0 and Read 0x81af70 against a persist system stand-in (its cache cell 0x10faf6c) that records the
//   resource, file, instance and metadata of each call; the two instance maps 0x81d0c0 / 0x81ad80.
// - CollectFrom, ApplyTo and the passes: tests/world_proxy_manager_passes.cpp.
// The word at +0x14 of a new map is not compared: Init leaves it as the heap had it and Read stores it before any use.
#include "difftest.h"
#include "free_recorder.h"
#include "game/game.h"
#include "vt_pairs.h"
#include "world/cProxyManager.h"
#include "world_proxy_no_memory.h"

#include <cstring>
#include <random>
#include <vector>

namespace {
using nTSWorld::cGuidMap;
using nTSWorld::cProxyManager;
using nTSWorld::cStringPairMap;
using A = nTSWorld::cProxyManagerAdapters;
using Blob = std::vector<uint32_t>;

constexpr uint32_t kTable = 0xe05124, kUnknownTable = 0xe0514c, kPersistCell = 0x10faf6c;

const void *OwnWord(size_t offset)
{
    static cProxyManager manager;
    return reinterpret_cast<const void *>(uintptr_t(vtpair::WordAt(&manager, offset)));
}
const vtpair::Entry kPairs[] = {
    {"cProxyManager", kTable, [] { return OwnWord(0); }},
    {"cProxyManager cRZUnknown", kUnknownTable, [] { return OwnWord(4); }},
};
REGISTER_VT_PAIRS(kPairs);

void SetWordAt(void *object, size_t offset, const void *word) { std::memcpy(static_cast<char *>(object) + offset, &word, 4); }

// A map as the game holds it (the game's tables).
template <class Map> Map *NewMap(uint32_t table, uint32_t face, uint32_t entries, uint32_t refs)
{
    auto *m = new Map;
    SetWordAt(m, 0, GameAddress<void>(table));
    SetWordAt(m, 8, GameAddress<void>(face));
    m->mRefCount = refs;
    for (uint32_t i = 0; i < entries; ++i) {
        typename Map::Tree::value_type entry{};
        if constexpr (std::is_same_v<Map, cGuidMap>) {
            m->mMap.emplace(i * 7 + 1, i);
        } else {
            nTSWorld::cMapString key, value;
            key.mString = std::string(1 + i, 'k');
            value.mString = "v";
            m->mMap.emplace(key, value);
        }
    }
    return m;
}

// A manager as the game holds it. `present` and `filled` are bit masks over the four maps (names 0-1, GUIDs 2-3); each
// present map has `refs` references, one of them the manager's.
cProxyManager *Make(uint32_t present, uint32_t filled, uint32_t refs = 1)
{
    auto *p = new cProxyManager;
    SetWordAt(p, 0, GameAddress<void>(kTable));
    SetWordAt(p, 4, GameAddress<void>(kUnknownTable));
    p->mRefCount = 3;
    for (int i = 0; i < 4; ++i) {
        if (!(present >> i & 1)) continue;
        const uint32_t entries = filled >> i & 1 ? 1 + i : 0;
        if (i < 2)
            p->mNameMaps[i].Assign(NewMap<cStringPairMap>(nTSWorld::kStringPairMapVTable, nTSWorld::kStringPairMapFaceVTable, entries, refs - 1));
        else
            p->mGuidMaps[i - 2].Assign(NewMap<cGuidMap>(nTSWorld::kGuidMapVTable, nTSWorld::kGuidMapFaceVTable, entries, refs - 1));
    }
    return p;
}

const void *MapAt(const cProxyManager *p, int i)
{
    return i < 2 ? static_cast<const void *>(p->mNameMaps[i].Get()) : static_cast<const void *>(p->mGuidMaps[i - 2].Get());
}

template <class Map> void CaptureAs(Blob &out, const Map *map)
{
    if (map == nullptr) {
        out.push_back(0);
        return;
    }
    out.insert(out.end(), {vtpair::ToGame(vtpair::WordAt(map, 0)), vtpair::ToGame(vtpair::WordAt(map, 8)), map->mRefCount,
        uint32_t(map->mMap.size())});
}

// Map i of a manager (names 0-1, GUIDs 2-3) as its own type.
void CaptureMap(Blob &out, const void *map, int i)
{
    if (i < 2) CaptureAs(out, static_cast<const cStringPairMap *>(map));
    else CaptureAs(out, static_cast<const cGuidMap *>(map));
}

void ReleaseMap(const void *map, int i)
{
    if (i < 2) static_cast<cStringPairMap *>(const_cast<void *>(map))->Release();
    else static_cast<cGuidMap *>(const_cast<void *>(map))->Release();
}

void Capture(Blob &out, const cProxyManager *p)
{
    out.insert(out.end(), {vtpair::ToGame(vtpair::WordAt(p, 0)), vtpair::ToGame(vtpair::WordAt(p, 4)), p->mRefCount});
    for (int i = 0; i < 4; ++i) CaptureMap(out, MapAt(p, i), i);
}

// Frees whatever the manager still holds.
void Discard(cProxyManager *p)
{
    p->cProxyManager::Shutdown();
    ::operator delete(p, sizeof(cProxyManager));
}

void Check(difftest::Context &ctx, const Blob (&blobs)[2], const char *what, uint32_t a, uint32_t b)
{
    if (blobs[0] != blobs[1]) ctx.Fail("%s %u %u: differs at word %u", what, a, b, uint32_t(vtpair::FirstDiff(blobs[0], blobs[1])));
    ++ctx.cases;
}

void QueryCases(difftest::Context &ctx)
{
    // The two known ids (ours and IUnknown's 1), their one-bit neighbours, extremes and random words.
    std::vector<uint32_t> ids = {cProxyManager::kInterfaceId, 1u, 0u, 0xffffffffu, 0x80000000u};
    for (int bit = 0; bit < 32; ++bit) ids.insert(ids.end(), {cProxyManager::kInterfaceId ^ (1u << bit), 1u ^ (1u << bit)});
    std::mt19937 rng(0x8ce45d17);
    for (int i = 0; i < 2048; ++i) ids.push_back(uint32_t(rng()));
    for (uint32_t riid : ids) for (int nullOut = 0; nullOut < 2; ++nullOut) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            cProxyManager *p = Make(0, 0);
            void *got = reinterpret_cast<void *>(uintptr_t(0x5a5a5a5a));
            void **out = nullOut ? nullptr : &got;
            const bool r = side ? A::QueryInterface(p, nullptr, riid, out)
                                : ctx.Original<bool(__thiscall *)(void *, uint32_t, void **)>(0x81bbe0)(p, riid, out);
            const uintptr_t at = reinterpret_cast<uintptr_t>(got), base = reinterpret_cast<uintptr_t>(p);
            blobs[side] = {uint32_t(r), uint32_t(at == 0x5a5a5a5a ? 0x5a5a5a5a : at - base)};
            Capture(blobs[side], p);
            Discard(p);
        }
        Check(ctx, blobs, "QueryInterface", riid, nullOut);
    }
}

void InitCases(difftest::Context &ctx)
{
    for (uint32_t present = 0; present < 16; ++present) for (uint32_t refs : {1u, 2u}) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            cProxyManager *p = Make(present, 5, refs);
            const void *old[4];
            for (int i = 0; i < 4; ++i) old[i] = MapAt(p, i);
            difftest::AllocationCounter heap;
            const bool r = side ? A::Init(p, nullptr) : ctx.Original<bool(__thiscall *)(void *)>(0x81adc0)(p);
            heap.Stop();
            blobs[side] = {uint32_t(r), uint32_t(heap.Blocks()), uint32_t(heap.Bytes()), uint32_t(heap.Allocations())};
            Capture(blobs[side], p);
            // A replaced map that was also held elsewhere survives with one reference fewer.
            for (int i = 0; i < 4; ++i)
                if (old[i] && refs > 1) {
                    CaptureMap(blobs[side], old[i], i);
                    ReleaseMap(old[i], i);
                }
            Discard(p);
        }
        Check(ctx, blobs, "Init present/refs", present, refs);
    }
    // No memory for one of the four maps: that one is left null (its old map released), the others are made. Each map
    // takes two allocations (the object, then its tree's head), so map i is allocation 2i.
    for (int fail = 0; fail < 4; ++fail) for (uint32_t present : {0u, 15u}) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            cProxyManager *p = Make(present, 5, 1);
            bool r;
            int news;
            {
                proxyfx::FailNew noMemory(2 * fail);
                r = side ? A::Init(p, nullptr) : ctx.Original<bool(__thiscall *)(void *)>(0x81adc0)(p);
                news = proxyfx::gNews;
            }
            blobs[side] = {uint32_t(r), uint32_t(news), uint32_t(MapAt(p, fail) == nullptr)};
            Capture(blobs[side], p);
            Discard(p);
        }
        Check(ctx, blobs, "Init without memory", fail, present);
    }
}

void ShutdownCases(difftest::Context &ctx)
{
    for (uint32_t present = 0; present < 16; ++present) for (uint32_t refs : {1u, 2u}) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            cProxyManager *p = Make(present, 5, refs);
            const void *old[4];
            for (int i = 0; i < 4; ++i) old[i] = MapAt(p, i);
            difftest::AllocationCounter heap;
            const bool r = side ? A::Shutdown(p, nullptr) : ctx.Original<bool(__thiscall *)(void *)>(0x81d070)(p);
            heap.Stop();
            blobs[side] = {uint32_t(r), uint32_t(heap.Blocks()), uint32_t(heap.Bytes())};
            Capture(blobs[side], p);
            for (int i = 0; i < 4; ++i)
                if (old[i] && refs > 1) {
                    CaptureMap(blobs[side], old[i], i);
                    ReleaseMap(old[i], i);
                }
            Discard(p);
        }
        Check(ctx, blobs, "Shutdown present/refs", present, refs);
    }
}

void DestructorCases(difftest::Context &ctx, bool deleting)
{
    for (uint32_t present = 0; present < 16; ++present) for (uint32_t flags : {0u, 1u, 2u, 3u}) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            cProxyManager *p = Make(present, 15);
            difftest::FreeRecorder rec;
            if (deleting) {
                void *r = side ? A::Destroy(p, nullptr, flags) : ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x81acf0)(p, flags);
                blobs[side].push_back(uint32_t(r == p));
            } else if (side) {
                A::Destruct(p, nullptr);
            } else {
                ctx.Original<void(__thiscall *)(void *)>(0x81ab60)(p);
            }
            rec.Stop();
            size_t sizes[64]{};
            const size_t n = rec.SortedSizes(sizes, 64);
            blobs[side].insert(blobs[side].end(), {uint32_t(n), uint32_t(rec.Freed(p))});
            for (size_t i = 0; i < n && i < 64; ++i) blobs[side].push_back(uint32_t(sizes[i]));
            if (!rec.Freed(p)) {
                // The members are gone: the base's table and the count are what is left to see.
                blobs[side].insert(blobs[side].end(), {vtpair::ToGame(vtpair::WordAt(p, 4)), p->mRefCount});
                ::operator delete(p, sizeof(cProxyManager));
            }
        }
        Check(ctx, blobs, deleting ? "DeletingDestruct present/flags" : "Destruct present/flags", present, flags);
    }
}

// ---- Write and Read ----

struct Persist {
    void **table;
};
const cProxyManager *sManager;
Blob *sLog;

// The resource as (which map, that it is the map's cIGZSerializable subobject).
void LogResource(const void *resource)
{
    for (int i = 0; i < 4; ++i) {
        const char *map = static_cast<const char *>(MapAt(sManager, i));
        if (map && resource == map + 8) {
            sLog->push_back(uint32_t(i + 1));
            return;
        }
    }
    sLog->push_back(resource == nullptr ? 0 : 0xbad);
}
uint32_t __fastcall PersistWrite(Persist *, void *, void *resource, void *file, uint32_t instance)
{
    sLog->push_back(72);
    LogResource(resource);
    sLog->insert(sLog->end(), {uint32_t(reinterpret_cast<uintptr_t>(file)), instance & 0xffff});
    return 0; // the answer is not looked at
}
uint32_t __fastcall PersistRead(Persist *, void *, void *resource, void *segment, uint32_t instance, uint32_t metadata)
{
    sLog->push_back(73);
    LogResource(resource);
    sLog->insert(sLog->end(), {uint32_t(reinterpret_cast<uintptr_t>(segment)), instance & 0xffff, metadata});
    return 0;
}

void SerialCases(difftest::Context &ctx, bool write)
{
    static void *table[80];
    table[72] = reinterpret_cast<void *>(&PersistWrite);
    table[73] = reinterpret_cast<void *>(&PersistRead);
    static Persist persist{table};
    void **cell = ctx.image.At<void *>(kPersistCell);
    void *const saved = *cell;
    *cell = &persist;
    // Write looks into every map, so it needs all four; Read only passes them on, so it also runs with maps absent.
    for (uint32_t present = write ? 15 : 0; present < 16; ++present) for (uint32_t filled = 0; filled < 16; ++filled) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            cProxyManager *p = Make(present, filled);
            sManager = p;
            sLog = &blobs[side];
            blobs[side].reserve(128);
            void *const file = reinterpret_cast<void *>(uintptr_t(0x1000 + filled));
            const uint32_t rva = write ? 0x81cfc0 : 0x81af70;
            const bool r = side ? (write ? A::Write(p, nullptr, file) : A::Read(p, nullptr, file))
                                : ctx.Original<bool(__thiscall *)(void *, void *)>(rva)(p, file);
            blobs[side].push_back(r);
            Capture(blobs[side], p);
            Discard(p);
        }
        Check(ctx, blobs, write ? "Write present/filled" : "Read present/filled", present, filled);
    }
    *cell = saved;
}

void InstanceCases(difftest::Context &ctx, uint32_t rva, uint16_t (cProxyManager::*ours)(int32_t))
{
    cProxyManager *p = Make(0, 0);
    for (int32_t index : {0, 1, 2, 3, -1, -2, 256, 257, 0x10000, 0x10001, int32_t(0x80000000)}) {
        // The result is a 16-bit instance: only ax is compared.
        const uint16_t original = ctx.Original<uint16_t(__thiscall *)(void *, int32_t)>(rva)(p, index);
        const uint16_t got = (p->*ours)(index);
        if (original != got) ctx.Fail("instance 0x%x index %d: 0x%04x against ours 0x%04x", rva, index, original, got);
        ++ctx.cases;
    }
    Discard(p);
}

} // namespace

DIFF_TEST(ProxyManager_QueryInterface, 0x81bbe0) { QueryCases(ctx); }
DIFF_TEST(ProxyManager_Init, 0x81adc0) { InitCases(ctx); }
DIFF_TEST(ProxyManager_Shutdown, 0x81d070) { ShutdownCases(ctx); }
DIFF_TEST(ProxyManager_Destruct, 0x81ab60) { DestructorCases(ctx, false); }
DIFF_TEST(ProxyManager_DeletingDestruct, 0x81acf0) { DestructorCases(ctx, true); }
DIFF_TEST(ProxyManager_Write, 0x81cfc0) { SerialCases(ctx, true); }
DIFF_TEST(ProxyManager_Read, 0x81af70) { SerialCases(ctx, false); }
DIFF_TEST(ProxyManager_NameMapInstance, 0x81d0c0) { InstanceCases(ctx, 0x81d0c0, &cProxyManager::NameMapInstance); }
DIFF_TEST(ProxyManager_GuidMapInstance, 0x81ad80) { InstanceCases(ctx, 0x81ad80, &cProxyManager::GuidMapInstance); }
