// Differential test for cTSAudioSoundPlaylist (lane 261224b, src/audio/cTSAudioSoundPlaylist.h).
//
// AudioSoundPlaylist_Run: a playlist built by the original's constructor (0x23413f) against ours on two routes: built by our
// constructor and driven through our tables, and built by the original's with every hooked slot called through its adapter
// (the slot it was called for trapped in a copy of the game's table: an adapter that dispatched would hit it). The same
// random operations on all: Init (0x2342a0), Shutdown (0x23443a), SetFlags / ClearFlags (0x234430 / 0x23420e), Add
// (0x2341e7), Remove (0x2343b8), Clear (0x2343ff), Shuffle (0x2342f9), PickSoundId (0x23425d), Reset (0x234418),
// QueryInterface on both faces (0x2342c6, thunk 0x2342f1), the counts, and the end: the deleting destructor (0x2341c8) by the
// last Release or with flags 0, or the destructor alone (0x2341a8). After every step the whole object and the list are
// compared (the current sound by its position).
// AudioSoundPlaylist_Create: the class factory (0x23421a), which answers the +8 face of a new playlist; compared as above.
// The generator's clock seed is a constant on both sides (0x1b8bc8, the constructor, is tested by rz_random.cpp).
//
// 0x2343b8 narrowed: a sound that is the next to play is not removed (0x2343ea frees its node and leaves +0x28 pointing at
// it, so the original reads freed memory at the next pick). AudioSoundPlaylist_RemoveCurrent has what ours does then
// (DEVIATION(ub-fix) in the source).
#include "audio_music_fixture.h"
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "shape.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "audio/cTSAudioSoundPlaylist.h"

#include <cstdint>
#include <cstring>
#include <iterator>
#include <random>
#include <vector>

namespace musicplaylist_test {

using musicfx::Blob;
using svcfx::P;
using Playlist = cTSAudioSoundPlaylist;
using Face = cITSAudioSoundPlaylist;
using Adapters = cTSAudioSoundPlaylistAdapters;

const vtpair::Entry kPairs[] = {
    {"cTSAudioSoundPlaylist", Playlist::kVTable, [] { return musicfx::OurTable<Playlist, 0>(); }},
    {"cTSAudioSoundPlaylist+8", Playlist::kPlaylistVTable, [] { return musicfx::OurTable<Playlist, 8>(); }},
};
REGISTER_VT_PAIRS(kPairs);

enum Route { kOriginal, kOurs, kAdapters };

unsigned gTrapHits;

// The +8 face's table with the slot under call trapped.
struct TrappedSlot {
    void *table[15];
    void ***word;
    void **saved;
    TrappedSlot(Playlist *list, unsigned slot, unsigned words) : word(&shape::VTableAt(list, 8)), saved(*word)
    {
        std::memcpy(table, saved, sizeof(table));
        table[slot] = shape::TrapFor<&shape::Count<gTrapHits>>(words);
        *word = table;
    }
    ~TrappedSlot() { *word = saved; }
};

struct Op {
    unsigned kind;
    uint32_t arg;
};

Playlist *Build(difftest::Context &ctx, Route route, void *memory)
{
    std::memset(memory, 0xc5, sizeof(Playlist));
    if (route == kOurs) return Adapters::Construct(memory);
    ctx.Original<void *(__thiscall *)(void *)>(0x23413f)(memory);
    return static_cast<Playlist *>(memory);
}

void Dump(Blob &b, Playlist *list)
{
    b.push_back(vtpair::ToGame(vtpair::WordAt(list)));
    b.push_back(list->mRefCount);
    b.push_back(vtpair::ToGame(vtpair::WordAt(list, 8)));
    for (uint32_t offset : {0x0cu, 0x10u, 0x14u, 0x18u, 0x1cu, 0x2cu, 0x30u, 0x34u, 0x38u, 0x3cu, 0x40u, 0x44u})
        b.push_back(shape::Word(list, offset));
    b.push_back(uint32_t(list->mSoundIds.size()));
    const bool started = shape::Word(list, 0x28) != 0; // a new playlist's iterator is empty
    uint32_t at = started ? 0xffffffffu : 0xeeeeeeeeu, i = 0;
    for (auto it = list->mSoundIds.begin();; ++it, ++i) {
        if (started && it == list->mCurrent) at = i;
        if (it == list->mSoundIds.end()) break;
        b.push_back(uint32_t(*it));
        b.push_back(uint32_t(*it >> 32));
    }
    b.push_back(at);
}

// Few ids, so that the same comes twice; some differ in one half only.
uint64_t Id(uint32_t r) { return uint64_t(r % 5) << 32 | (r / 5) % 3; }

bool IsNext(Playlist *list, uint64_t id)
{
    for (auto it = list->mSoundIds.begin(); it != list->mSoundIds.end(); ++it)
        if (*it == id) return shape::Word(list, 0x28) != 0 && list->mCurrent == it;
    return false;
}

template <class R, class... A> R Slot(Face *face, unsigned slot, A... a)
{
    auto fn = reinterpret_cast<R(__thiscall *)(void *, A...)>((*static_cast<void ***>(static_cast<void *>(face)))[slot]);
    return fn(face, a...);
}

void Run(Blob &b, Playlist *list, const Op &op, Route route)
{
    Face *const face = list;
    const bool adapters = route == kAdapters;
    const uint64_t id = Id(op.arg);
    const uint32_t flags = op.arg % 8 | (op.arg & 0x80000000u);
    switch (op.kind) {
    case 0: b.push_back(Slot<uint32_t>(face, 3) & 0xff); break;
    case 1: b.push_back(Slot<uint32_t>(face, 4) & 0xff); break;
    case 2: adapters ? Adapters::SetFlags(face, nullptr, flags) : Slot<void>(face, 5, flags); break;
    case 3: adapters ? Adapters::ClearFlags(face, nullptr, flags) : Slot<void>(face, 6, flags); break;
    case 4:
    case 5:
    case 6: b.push_back((adapters ? Adapters::Add(face, nullptr, id) : Slot<uint32_t>(face, 7, id)) & 0xff); break;
    case 7:
        if (IsNext(list, id)) break; // see the file comment
        b.push_back((adapters ? Adapters::Remove(face, nullptr, id) : Slot<uint32_t>(face, 8, id)) & 0xff);
        break;
    case 8:
        if (op.arg % 4) break; // not so often
        b.push_back((adapters ? Adapters::Clear(face) : Slot<uint32_t>(face, 9)) & 0xff);
        break;
    case 9: b.push_back(Slot<uint32_t>(face, 10)); break;
    case 10: {
        TrappedSlot trap(list, adapters ? 11 : 0, 0);
        adapters ? Adapters::Shuffle(face) : Slot<void>(face, 11);
        break;
    }
    case 11:
    case 12:
    case 13: {
        TrappedSlot trap(list, adapters ? 12 : 0, 0);
        const uint64_t picked = adapters ? Adapters::PickSoundId(face) : Slot<uint64_t>(face, 12);
        b.push_back(uint32_t(picked));
        b.push_back(uint32_t(picked >> 32));
        break;
    }
    case 14: b.push_back(Slot<uint32_t>(face, 13) - P(list)); break;
    case 15: {
        TrappedSlot trap(list, adapters ? 14 : 0, 0);
        adapters ? Adapters::Reset(face) : Slot<void>(face, 14);
        break;
    }
    default: {
        const uint32_t iids[] = {1, Face::kIid, cITSAudioSoundMultiPlaylist::kIid, 0x12345678};
        const uint32_t iid = iids[op.arg % 4];
        void *out = reinterpret_cast<void *>(uintptr_t(0x5e5e5e5e));
        const bool viaFace = op.arg / 4 % 2 != 0;
        uint32_t ok;
        if (viaFace) ok = Slot<uint32_t>(face, 0, iid, &out);
        else if (adapters) ok = Adapters::QueryInterface(list, nullptr, iid, &out);
        else ok = (*reinterpret_cast<uint32_t(__thiscall ***)(void *, uint32_t, void **)>(list))[0](list, iid, &out);
        b.push_back(ok & 0xff);
        b.push_back(P(out) == 0x5e5e5e5e ? 0x5e5e5e5eu : P(out) - P(list));
        if (ok & 0xff) b.push_back(Slot<uint32_t>(face, 1)), b.push_back(Slot<uint32_t>(face, 2)), b.push_back(Slot<uint32_t>(face, 2));
        break;
    }
    }
}

} // namespace musicplaylist_test

using namespace musicplaylist_test;

DIFF_TEST(AudioSoundPlaylist_Run, 0x23413f)
{
    musicfx::GameHeap heap;
    musicfx::Seeds seeds;
    gTrapHits = 0;
    for (uint32_t seed = 1; seed <= 1500; ++seed) {
        std::mt19937 rng(seed);
        std::vector<Op> ops;
        for (unsigned n = 3 + rng() % 40; n-- > 0;) ops.push_back({rng() % 17, rng()});
        const uint32_t end = rng() % 3;
        std::vector<Blob> results[3];
        for (const Route route : {kOriginal, kOurs, kAdapters}) {
            svcfx::gEv.clear();
            void *const memory = ::operator new(sizeof(Playlist));
            Playlist *const list = Build(ctx, route, memory);
            Blob built(svcfx::gEv.begin(), svcfx::gEv.end());
            Dump(built, list);
            results[route].push_back(built);
            Slot<uint32_t>(list, 1); // the owner's reference
            for (const Op &op : ops) {
                Blob b;
                Run(b, list, op, route);
                Dump(b, list);
                results[route].push_back(std::move(b));
            }
            Blob last;
            if (end == 0) { // the last release destroys and frees it
                last.push_back(Slot<uint32_t>(list, 2));
            } else {
                if (end == 1)
                    last.push_back(P((*reinterpret_cast<void *(__thiscall ***)(void *, uint32_t)>(list))[3](list, 0u)) - P(list));
                else if (route == kOriginal) ctx.Original<void(__thiscall *)(void *)>(0x2341a8)(list);
                else Adapters::Destruct(list);
                last.push_back(vtpair::ToGame(vtpair::WordAt(memory))); // the counted base's
                ::operator delete(memory);
            }
            results[route].push_back(last);
        }
        for (const Route route : {kOurs, kAdapters})
            for (size_t i = 0; i < results[0].size(); ++i)
                if (!svcfx::Same(ctx, results[0][i], results[route][i], "AudioSoundPlaylist_Run", seed)) {
                    ctx.Fail("  route %d at op %u of %u (kind %u)", route, unsigned(i), unsigned(ops.size()),
                             i && i <= ops.size() ? ops[i - 1].kind : 99u);
                    return;
                }
    }
    if (gTrapHits) ctx.Fail("%u adapter calls dispatched to their own slot", gTrapHits);
}

namespace {
// The heap's free blocks of `size` bytes, filled with other bytes on each side: a factory's new object shows what its
// constructor leaves unwritten as a difference every time, not by the luck of what was freed before.
void DirtyHeap(size_t size, int side)
{
    void *blocks[64];
    for (void *&block : blocks) block = std::memset(::operator new(size), side ? 0x5a : 0xa5, size);
    for (void *const block : blocks) ::operator delete(block);
}
} // namespace

DIFF_TEST(AudioSoundPlaylist_Create, 0x23421a)
{
    musicfx::GameHeap heap;
    musicfx::Seeds seeds;
    Blob results[2];
    for (const Route route : {kOriginal, kOurs}) {
        svcfx::gEv.clear();
        DirtyHeap(sizeof(Playlist), route);
        Face *const face = route == kOurs ? Playlist::Create() : ctx.Original<Face *(__cdecl *)()>(0x23421a)();
        if (!face) return ctx.Fail("no playlist (route %d)", route);
        auto *const list = reinterpret_cast<Playlist *>(reinterpret_cast<uint8_t *>(face) - 8);
        // What the constructor leaves as the heap had it: each side's block is its own.
        for (const uint32_t unwritten : {0x14u, 0x2cu, 0x3cu, 0x40u, 0x44u}) std::memset(reinterpret_cast<uint8_t *>(list) + unwritten, 0, 4);
        std::memset(reinterpret_cast<uint8_t *>(list) + 0x11, 0, 3); // behind the flag at +0x10 (0x234179 writes one byte)
        Blob &b = results[route];
        b.assign(svcfx::gEv.begin(), svcfx::gEv.end());
        Dump(b, list);
        Slot<uint32_t>(face, 7, uint64_t(5));
        Slot<uint32_t>(face, 1);
        b.push_back(Slot<uint32_t>(face, 10));
        b.push_back(Slot<uint32_t>(face, 2));
    }
    svcfx::Same(ctx, results[0], results[1], "AudioSoundPlaylist_Create", 0);
}

// Ours only: removing the sound that is next to play leaves the one after it next (the end after the last).
DIFF_TEST(AudioSoundPlaylist_RemoveCurrent, 0x2343b8)
{
    musicfx::GameHeap heap;
    musicfx::Seeds seeds;
    Playlist list;
    list.ClearFlags(Playlist::kLoop | Playlist::kShuffle | Playlist::kShuffleOnReset);
    for (uint64_t id : {10u, 20u, 30u}) list.Add(id);
    list.Init();
    ++ctx.cases;
    if (list.PickSoundId() != 10 || !list.Remove(20) || list.PickSoundId() != 30) ctx.Fail("the sound after the removed one is not next");
    ++ctx.cases;
    list.Reset();
    if (list.PickSoundId() != 10 || !list.Remove(30) || list.PickSoundId() != 0 || list.GetCount() != 1) ctx.Fail("not at the end");
}
