// Differential test for cGZPersistResourceManager::RegisterFactory (0x9b5380, registers a factory for a resource type). Each case
// builds two identical managers whose hash maps (+0x28 factory id -> factory, +0x48 type -> factory id) hold random
// entries in the game's layout (a list grouped by bucket, each bucket {first, last} or {head, head} when empty, FNV-1a
// over the key's bytes; the bucket arrays on the heap, so a rehash may replace them), loaded near the growth threshold
// so some inserts rehash (8x below 512 buckets). The factory is given (AddRefed) or null: then the director framework's
// GetClassObject(id, 0xa56b8f17) answers a factory or nothing. The factories, the framework and lock A (+0x20) are
// svcfx fakes that log their calls. In some cases there is no framework at all (the director's slot 12 answers null),
// so a null factory registers nothing and no fake is asked. The game's operator new / delete (0x824632 / 0x824624) are patched to ours, so both
// sides share one heap. The inserts are the game's unordered_multimap<uint32_t, uint32_t>::insert instantiations
// 0x9b3cf0 (the factory map) and 0x314ec0 (the type map) against the library's.
//
// Compared: the result byte; every fake call in order; both maps afterwards (size, bucket count and mask, the load
// factor, the list in order as {key, value} with each node's back link, the buckets as list positions); the factories'
// reference counts.
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "ts_services_fixture.h"

#include "gz_persist_resource_manager_ours.h"

#include <algorithm>
#include <cstring>
#include <new>
#include <random>
#include <vector>

namespace {

constexpr unsigned kLock = 0, kFramework = 1, kFactory0 = 2, kFactories = 4;
constexpr uint32_t kFactoryInterface = 0xa56b8f17;

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

uint32_t Hash(uint32_t key)
{
    const auto *bytes = reinterpret_cast<const uint8_t *>(&key);
    uint32_t hash = 0x811c9dc5u;
    for (int i = 0; i < 4; ++i) hash = (hash ^ bytes[i]) * 0x1000193u;
    return hash;
}

struct Entry {
    uint32_t key, value;
};

alignas(8) uint8_t gSelf[0x100];

cGZPersistHashMap &MapAt(int which) { return *reinterpret_cast<cGZPersistHashMap *>(gSelf + (which == 0 ? 0x28 : 0x48)); }

uint32_t FactoryWord(unsigned i) { return svcfx::P(&svcfx::F(kFactory0 + i)); }

void BuildMap(int which, const std::vector<Entry> &entries, uint32_t bucketCount, float maxLoad, std::mt19937 &gen)
{
    auto *head = static_cast<cGZPersistListNode *>(::operator new(sizeof(cGZPersistListNode)));
    head->key = head->value = 0;
    auto *buckets = static_cast<cGZPersistBucket *>(::operator new(bucketCount * sizeof(cGZPersistBucket)));
    for (uint32_t b = 0; b < bucketCount; ++b) buckets[b] = {head, head};
    std::vector<uint32_t> order(bucketCount);
    for (uint32_t i = 0; i < bucketCount; ++i) order[i] = i;
    std::shuffle(order.begin(), order.end(), gen);
    cGZPersistListNode *prev = head;
    for (uint32_t b : order) {
        for (const Entry &e : entries) {
            if ((Hash(e.key) & (bucketCount - 1)) != b) continue;
            auto *node = static_cast<cGZPersistListNode *>(::operator new(sizeof(cGZPersistListNode)));
            node->key = e.key;
            node->value = e.value;
            node->prev = prev;
            prev->next = node;
            prev = node;
            if (buckets[b].first == head) buckets[b].first = node;
            buckets[b].last = node;
        }
    }
    prev->next = head;
    head->prev = prev;
    cGZPersistHashMap &map = MapAt(which);
    map.maxLoadFactor = maxLoad;
    map.head = head;
    map.size = static_cast<uint32_t>(entries.size());
    map.buckets = buckets;
    map.bucketsEnd = map.bucketsCap = buckets + bucketCount;
    map.mask = bucketCount - 1;
    map.maxIndex = bucketCount;
}

// Entries for one map: `count` keys from a small set (so keys repeat), the bucket count a power of two at or a little
// under the load the next insert grows past.
void Build(std::mt19937 &gen)
{
    std::memset(gSelf, 0, sizeof(gSelf));
    std::memcpy(gSelf + 0x20, &svcfx::F(kLock), 8); // lock A embedded: its vtable word, then the fake's id
    for (int which = 0; which < 2; ++which) {
        const uint32_t buckets = 1u << (gen() % 4);
        const float maxLoad = gen() % 5 ? 1.0f : 0.5f + static_cast<float>(gen() % 4);
        const uint32_t room = static_cast<uint32_t>(static_cast<float>(buckets) * maxLoad);
        const uint32_t count = gen() % 3 ? room - (room ? gen() % (room < 3 ? room + 1 : 3) : 0) : gen() % (room + 1);
        const uint32_t keySet = 1 + gen() % 6;
        std::vector<Entry> entries;
        for (uint32_t i = 0; i < count; ++i) {
            const uint32_t key = gen() % 4 ? 1 + gen() % keySet : gen();
            entries.push_back({key, which == 0 ? FactoryWord(gen() % kFactories) : 1 + gen() % keySet});
        }
        BuildMap(which, entries, buckets, maxLoad, gen);
    }
}

uint32_t ValueWord(int which, uint32_t value)
{
    if (which == 1) return value;
    for (unsigned i = 0; i < kFactories; ++i)
        if (value == FactoryWord(i)) return 0xfac0 + i;
    return 0xbad0bad0;
}

void Capture(svcfx::Blob &o)
{
    for (int which = 0; which < 2; ++which) {
        cGZPersistHashMap &map = MapAt(which);
        std::vector<const cGZPersistListNode *> nodes;
        for (const cGZPersistListNode *n = map.head->next; n != map.head && nodes.size() < 512; n = n->next) nodes.push_back(n);
        auto pos = [&](const cGZPersistListNode *n) -> uint32_t {
            if (n == map.head) return 0xffff;
            for (size_t i = 0; i < nodes.size(); ++i)
                if (nodes[i] == n) return static_cast<uint32_t>(i);
            return 0xfffe;
        };
        uint32_t load;
        std::memcpy(&load, &map.maxLoadFactor, 4);
        o.insert(o.end(), {0x3a90u + which, map.size, map.mask, map.maxIndex, load,
                           static_cast<uint32_t>(map.bucketsEnd - map.buckets), static_cast<uint32_t>(map.bucketsCap - map.buckets),
                           static_cast<uint32_t>(nodes.size())});
        for (const cGZPersistListNode *n : nodes) o.insert(o.end(), {n->key, ValueWord(which, n->value), pos(n->prev)});
        for (const cGZPersistBucket *b = map.buckets; b != map.bucketsEnd; ++b) o.insert(o.end(), {pos(b->first), pos(b->last)});
    }
}

void Cleanup()
{
    for (int which = 0; which < 2; ++which) {
        cGZPersistHashMap &map = MapAt(which);
        for (cGZPersistListNode *n = map.head->next; n != map.head;) {
            cGZPersistListNode *next = n->next;
            ::operator delete(n);
            n = next;
        }
        ::operator delete(map.head);
        ::operator delete(map.buckets);
    }
}

unsigned gAnswer; // the framework's GetClassObject: a factory index, or kFactories for none

uint32_t ClassObject(svcfx::Obj *, uint32_t *args)
{
    if (gAnswer >= kFactories) return 0;
    svcfx::Obj &factory = svcfx::F(kFactory0 + gAnswer);
    ++factory.refs;
    *reinterpret_cast<void **>(static_cast<uintptr_t>(args[2])) = &factory;
    return 1;
}

void *__fastcall NoFramework(void *, void *) { return nullptr; }

using Vf20Fn = uint8_t(__thiscall *)(void *, uint32_t, uint32_t, void *);

} // namespace

DIFF_TEST(GZPersistResourceManager_RegisterFactory, 0x9b5380)
{
    shape::CodePatch gameNew{GameAddress<void>(0x824632), shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{GameAddress<void>(0x824624), shape::CodeOf(&GameDelete)};
    auto vf20 = ctx.Original<Vf20Fn>(0x9b5380);
    for (uint32_t seed = 0; seed < 6000; ++seed) {
        svcfx::Blob outcome[2];
        uint32_t results[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 gen(seed * 7919u + 0x9b5380u);
            svcfx::ResetAll();
            svcfx::Globals cells;
            svcfx::gFrameworkIndex = kFramework;
            svcfx::F(kLock).Set(1, "");
            svcfx::F(kLock).Set(2, "");
            svcfx::F(kFramework).Set(3, "ddx", 0, &ClassObject); // the out pointer: the test's local, not compared
            for (unsigned i = 0; i < kFactories; ++i) svcfx::F(kFactory0 + i).refs = 1 + gen() % 3;
            Build(gen);
            const uint32_t id = gen() % 4 ? 1 + gen() % 6 : gen();
            const uint32_t type = gen() % 3 ? 0x1000 + gen() % 16 : gen();
            const bool given = gen() % 3 != 0;
            void *const factory = given ? &svcfx::F(kFactory0 + gen() % kFactories) : nullptr;
            gAnswer = gen() % (kFactories + 2);
            if (gen() % 5 == 0) svcfx::detail::gDirectorVT[12] = reinterpret_cast<void *>(&NoFramework); // Globals resets it
            ctx.Mark(side ? "ours" : "original");
            results[side] = side ? Ours(&cGZPersistResourceManagerAdapters::RegisterFactory, gSelf, id, type, factory)
                                 : vf20(gSelf, id, type, factory);
            svcfx::Blob &o = outcome[side];
            o.push_back(results[side] & 0xff);
            Capture(o);
            o.insert(o.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            for (unsigned i = 0; i < kFactories; ++i) o.push_back(static_cast<uint32_t>(svcfx::F(kFactory0 + i).refs));
            Cleanup();
        }
        ++ctx.cases;
        if (outcome[0] != outcome[1]) {
            size_t k = 0;
            while (k < outcome[0].size() && k < outcome[1].size() && outcome[0][k] == outcome[1][k]) ++k;
            ctx.Fail("vf20 seed %u: outcomes differ at word %zu of %zu / %zu (%08x vs %08x)", seed, k, outcome[0].size(),
                     outcome[1].size(), k < outcome[0].size() ? outcome[0][k] : 0u, k < outcome[1].size() ? outcome[1][k] : 0u);
        }
    }
}
