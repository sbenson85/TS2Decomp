// Differential test of nGZSceneGraph::cTextureHandleIterator (lane 261128d, src/sg/cTextureHandleIterator.*; the game's
// vtable 0xe7c7f4), the texture manager's slot 28 iterator.
//
// The same seeded script runs twice, on the game's objects (the image's constructors and operator new, every slot
// through the object's own vtable 0xe7c7f4) and on ours (our constructors, `new` and the same slots through our
// vtable). Every step is noted: what the call answered, the object's words after the vtable (the count, the index and
// the table) and the pools (the class's own 0x10f8bd4 and, so that a block freed into the wrong pool shows, the
// material handle iterators' 0x10f6818, same block size): free list and used count. The two note lists must be equal.
// The script: construct at a random index (0 to size + 1, and 0xffffffff now and then: the constructor's and Next's
// unsigned compares; the constructor moves on to the first live id), copy-construct, Clone, AddRef / Release (the last
// release deletes: the deleting destructor 0xadd6a0 and operator delete 0xadd580 behind it), the destructor alone
// (flags 0) then deleting (flags 1), IsEqual, Get, Next, QueryInterface (cIGZUnknown, other ids, no output), and raw
// operator new / delete. The by-id tables are 0 to 9 long, with holes (the last entry and the first among them).
//
// RVAs this file verifies: constructor 0xadd130, copy constructor 0xadd100, destructor body 0xadd420, operator new
// 0xadd550, operator delete 0xadd580, Clone 0xaddb10, deleting destructor 0xadd6a0. The shared slot bodies
// (QueryInterface 0x178b20, AddRef 0x148fb0, Release 0x1a84c0, IsEqual 0x17b680, Get 0x46390, Next 0xacc480) are
// exercised through every game object but are other tests' (tests/sg_material_iterators.cpp,
// tests/sg_handle_iterator_next.cpp); ours are this class's own and are compared here.
//
// The pools point at test pages of their own, far from empty and from full, so neither side reaches the page
// bookkeeping (game code not under test); both sides start from the same page contents.
#include "difftest.h"
#include "game/game.h"
#include "game/vtable.h"
#include "sg/cTextureHandleIterator.h"

#include <malloc.h>

#include <cstdio>
#include <cstring>
#include <random>
#include <vector>

using nGZSceneGraph::cTextureHandleIterator;

namespace {

uint32_t P(const void *p) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p)); }

constexpr uint32_t kVTable = 0xe7c7f4, kCtor = 0xadd130, kCopy = 0xadd100, kNew = 0xadd550, kDelete = 0xadd580;

using Records = cTextureHandleIterator::Records;
using Notes = std::vector<std::vector<uint32_t>>;

Records BuildRecords(std::mt19937 &rng)
{
    const uint32_t size = rng() % 10;
    Records records(size, nullptr);
    for (uint32_t i = 0; i < size; ++i)
        if (rng() % 3 != 0) records[i] = reinterpret_cast<nGZSceneGraph::cTextureManager::Record *>(uintptr_t(0x1000 + i * 8));
    if (size != 0 && rng() % 3 == 0) records[size - 1] = nullptr;
    if (size != 0 && rng() % 4 == 0) records[0] = nullptr;
    return records;
}

struct Pool {
    uint32_t rva;
    uint8_t *page = nullptr;
    uint32_t saved = 0;
    static constexpr uint32_t kPage = 0x800, kBlock = 0x10;
    void Attach()
    {
        page = static_cast<uint8_t *>(_aligned_malloc(kPage, kPage));
        saved = *GameAddress<uint32_t>(rva + 4);
        *GameAddress<uint32_t>(rva + 4) = P(page);
    }
    void Detach()
    {
        *GameAddress<uint32_t>(rva + 4) = saved;
        _aligned_free(page);
        page = nullptr;
    }
    void Reset()
    {
        std::memset(page, 0, kPage);
        uint32_t *header = reinterpret_cast<uint32_t *>(page);
        header[3] = 1000;
        uint32_t next = 0;
        for (uint32_t at = kPage - kBlock; at >= 0x10; at -= kBlock) {
            *reinterpret_cast<uint32_t *>(page + at) = next;
            next = P(page + at);
        }
        header[2] = next;
    }
    void Note(Notes &notes) const
    {
        const uint32_t *header = reinterpret_cast<const uint32_t *>(page);
        notes.push_back({0x70, rva, header[2], header[3]});
    }
};

struct PoolSet {
    Pool pools[2] = {{cTextureHandleIterator::kPool}, {0x10f6818}};
    void Attach() { for (Pool &p : pools) p.Attach(); }
    void Detach() { for (Pool &p : pools) p.Detach(); }
    void Reset() { for (Pool &p : pools) p.Reset(); }
    void Note(Notes &notes) const { for (const Pool &p : pools) p.Note(notes); }
};

struct Live {
    void *object;
    int refs; // our own model: both sides see the same sequence
};

// One side's run of the script.
struct Runner {
    difftest::Context &ctx;
    bool game;
    const Records &records;
    PoolSet &pool;
    Notes notes;
    std::vector<Live> live;
    std::vector<void *> raw;
    std::mt19937 rng;

    Runner(difftest::Context &c, bool g, const Records &r, PoolSet &p, uint32_t seed) : ctx(c), game(g), records(r), pool(p), rng(seed) {}

    void NoteObject(const char *what, void *object)
    {
        std::vector<uint32_t> n{uint32_t(what[0]), uint32_t(what[1])};
        if (object == nullptr) {
            n.push_back(0xffffffff);
        } else {
            const uint32_t *w = static_cast<const uint32_t *>(object);
            n.push_back(w[1]);
            n.push_back(w[2]);
            n.push_back(w[3] == P(&records) ? 1u : w[3]);
        }
        notes.push_back(n);
        pool.Note(notes);
    }

    void *NewBlock()
    {
        if (game) return ctx.Original<void *(__cdecl *)(uint32_t)>(kNew)(0x10);
        return cTextureHandleIterator::operator new(0x10);
    }

    void FreeBlock(void *block)
    {
        if (game) ctx.Original<void(__cdecl *)(void *)>(kDelete)(block);
        else cTextureHandleIterator::operator delete(block);
    }

    void *Construct()
    {
        const uint32_t size = uint32_t(records.size());
        const uint32_t index = rng() % 8 == 0 ? 0xffffffffu : rng() % (size + 2);
        if (game) {
            void *block = NewBlock();
            return ctx.Original<void *(__thiscall *)(void *, const void *, uint32_t)>(kCtor)(block, &records, index);
        }
        return new cTextureHandleIterator(&records, index);
    }

    void *CopyConstruct(void *other)
    {
        if (game) {
            void *block = NewBlock();
            return ctx.Original<void *(__thiscall *)(void *, const void *)>(kCopy)(block, other);
        }
        return new cTextureHandleIterator(*static_cast<cTextureHandleIterator *>(other));
    }

    uint32_t AddRef(void *o) { return VirtualSlot<uint32_t(__thiscall *)(void *)>(o, 1)(o); }
    uint32_t Release(void *o) { return VirtualSlot<uint32_t(__thiscall *)(void *)>(o, 2)(o); }

    void Track(void *o)
    {
        if (o == nullptr) return;
        // Each object runs through its own side's table.
        notes.push_back({0x76, game ? uint32_t(*static_cast<void **>(o) == GameAddress<void>(kVTable)) : 1u});
        live.push_back({o, 0});
        Add(live.back());
    }
    void Add(Live &l)
    {
        const uint32_t n = AddRef(l.object);
        ++l.refs;
        notes.push_back({0x41, n});
        NoteObject("ar", l.object);
    }

    void Step()
    {
        const uint32_t op = rng() % 100;
        if (live.empty() || op < 14) {
            Track(Construct());
            return;
        }
        Live &l = live[rng() % live.size()];
        void *o = l.object;
        if (op < 22) {
            Track(CopyConstruct(o));
        } else if (op < 32) {
            void *c = VirtualSlot<void *(__thiscall *)(void *)>(o, 3)(o);
            notes.push_back({0x43, c != nullptr});
            Track(c);
        } else if (op < 40) {
            Add(l);
        } else if (op < 52) {
            if (l.refs > 0) {
                const uint32_t n = Release(o);
                --l.refs;
                notes.push_back({0x52, n});
                if (n == 0) {
                    pool.Note(notes);
                    live.erase(live.begin() + (&l - live.data()));
                } else {
                    NoteObject("re", o);
                }
            }
        } else if (op < 62) {
            Live &b = live[rng() % live.size()];
            const uint32_t eq = VirtualSlot<uint32_t(__thiscall *)(void *, void *)>(o, 4)(o, b.object) & 0xff;
            notes.push_back({0x45, eq});
        } else if (op < 72) {
            notes.push_back({0x47, VirtualSlot<uint32_t(__thiscall *)(void *)>(o, 5)(o)});
        } else if (op < 86) {
            VirtualSlot<void(__thiscall *)(void *)>(o, 6)(o);
            NoteObject("nx", o);
        } else if (op < 92) {
            void *out = nullptr;
            const uint32_t iid = rng() % 3 == 0 ? 1 : rng() % 2 ? 0x1234 : 0;
            const bool noOut = rng() % 4 == 0;
            const uint32_t ok = VirtualSlot<uint32_t(__thiscall *)(void *, uint32_t, void **)>(o, 0)(o, iid, noOut ? nullptr : &out) & 0xff;
            notes.push_back({0x71, iid, noOut, ok, out == o, out == nullptr});
            if (ok && out) {
                const uint32_t n = Release(out);
                notes.push_back({0x72, n});
            }
            NoteObject("qi", o);
        } else if (op < 96) {
            // The destructor alone on an object nobody holds (flags 0), then deleting (flags 1).
            void *fresh = Construct();
            NoteObject("d0", fresh);
            VirtualSlot<void *(__thiscall *)(void *, uint32_t)>(fresh, 7)(fresh, 0);
            NoteObject("d1", fresh);
            VirtualSlot<void *(__thiscall *)(void *, uint32_t)>(fresh, 7)(fresh, 1);
            pool.Note(notes);
        } else {
            if (raw.empty() || rng() % 2) {
                void *b = NewBlock();
                raw.push_back(b);
                notes.push_back({0x6e, P(b)});
            } else {
                const size_t i = rng() % raw.size();
                FreeBlock(raw[i]);
                raw.erase(raw.begin() + i);
                notes.push_back({0x6f});
            }
            pool.Note(notes);
        }
    }

    void Finish()
    {
        while (!live.empty()) {
            Live &l = live.back();
            while (l.refs > 0) {
                const uint32_t n = Release(l.object);
                --l.refs;
                notes.push_back({0x52, n});
            }
            live.pop_back();
            pool.Note(notes);
        }
        for (void *b : raw) FreeBlock(b);
        raw.clear();
        pool.Note(notes);
    }
};

} // namespace

DIFF_TEST(SG_TextureHandleIterator, 0xadd130)
{
    PoolSet pool;
    pool.Attach();
    for (uint32_t seed = 1; seed <= 80; ++seed) {
        std::mt19937 build(seed * 7919u);
        const Records records = BuildRecords(build);
        Notes both[2];
        for (int side = 0; side < 2; ++side) {
            pool.Reset();
            Runner runner(ctx, side == 0, records, pool, seed);
            const int steps = 60 + int(seed % 40);
            for (int i = 0; i < steps; ++i) runner.Step();
            runner.Finish();
            both[side] = std::move(runner.notes);
        }
        ++ctx.cases;
        size_t i = 0;
        for (; i < both[0].size() && i < both[1].size(); ++i)
            if (both[0][i] != both[1][i]) break;
        if (i != both[0].size() || i != both[1].size()) {
            char text[200];
            int n = std::snprintf(text, sizeof(text), "seed %u step %zu of %zu/%zu: game", seed, i, both[0].size(), both[1].size());
            if (i < both[0].size())
                for (uint32_t w : both[0][i]) n += std::snprintf(text + n, sizeof(text) - n, " %x", w);
            n += std::snprintf(text + n, sizeof(text) - n, " ours");
            if (i < both[1].size())
                for (uint32_t w : both[1][i]) n += std::snprintf(text + n, sizeof(text) - n, " %x", w);
            ctx.Fail("%s", text);
            break;
        }
    }
    pool.Detach();
}
