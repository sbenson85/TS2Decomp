// Differential tests for the construction and destruction of cTSTreeSim (constructor 0x5755e0, destructor body 0x5759f0,
// deleting destructor 0x575c30). The services the constructor takes come from game globals that the test points at
// recording fakes; the objects are raw memory of the same size, filled with the same random bytes on both sides.
#include "simantics_treesim_services.h"
#include "shape.h"
#include "vt_pairs.h"

namespace {

using namespace tsw;

struct Result {
    std::vector<uint32_t> trace, state;
    uint32_t ret = 0;
    int kind = 0;
};

// The object after construction: the plain bytes except the heap pointers of the replay map, whose shape is checked
// instead (head linked to itself, both ends of eight buckets at the head).
void SnapshotConstructed(const cTSTreeSim *sim, Result &res)
{
    uint8_t b[sizeof(cTSTreeSim)];
    std::memcpy(b, sim, sizeof(b));
    vtpair::ToGameWords(b, sizeof(b)); // the stack's table at +0x18
    for (uint32_t off = 8; off < sizeof(cTSTreeSim); ++off) { // +0 and +4 (the tables): CheckTables
        const bool heap = (off >= 0x50 && off < 0x54) || (off >= 0x58 && off < 0x64);
        res.state.push_back(heap ? 0u : b[off]);
    }
    TreeReplayNode *head = sim->mReplayMap.mList.mHead;
    res.state.push_back(head && head->next == head && head->prev == head);
    bool buckets = true;
    for (const TreeReplayBucket &bucket : sim->mReplayMap.mBuckets)
        buckets = buckets && bucket.mFirst == head && bucket.mLast == head;
    res.state.push_back(buckets);
    res.state.push_back(static_cast<uint32_t>(sim->mReplayMap.mBuckets.size()));
    res.state.push_back(static_cast<uint32_t>(sim->mReplayMap.mBuckets.capacity()));
}

void *const *TableAt(uint32_t word)
{
    return static_cast<void *const *>(reinterpret_cast<const void *>(static_cast<uintptr_t>(word)));
}

// The two table words the constructor leaves. The original stores the game's tables of cTSTreeSim, whose three pure slots a
// derived constructor then replaces. Our entry point builds a concrete shell of the abstract class (TreeSimLife.cpp), so its
// tables are the shell's: the pure slots (6, 7, 8) are its own and every other slot is our cTSTreeSim table's. The shell's
// deleting destructor (+4 face, slot 3) is another function with the same code, which the linker may fold or not: the test
// runs it on both sides instead.
bool HasSimTables(const cTSTreeSim *sim, int side)
{
    const uint32_t words[2] = {vtpair::WordAt(sim, 0), vtpair::WordAt(sim, 4)};
    if (side == 0)
        return vtpair::IsTableOf(words[0], vtpair::Side::Original, cTSTreeSim::kVTable) &&
               vtpair::IsTableOf(words[1], vtpair::Side::Original, cTSTreeSim::kUnknownVTable);
    void **const ours[2] = {vtpair::OurTable(cTSTreeSim::kVTable), vtpair::OurTable(cTSTreeSim::kUnknownVTable)};
    if (!ours[0] || !ours[1]) return false;
    const unsigned slots[2] = {38, 6};
    for (int face = 0; face < 2; ++face) {
        void *const *table = TableAt(words[face]);
        for (unsigned s = 0; s < slots[face]; ++s) {
            const bool runInstead = face == 1 && s == 3;
            const bool pure = face == 0 && s >= 6 && s <= 8;
            if (!runInstead && (table[s] == ours[face][s]) == pure) return false;
        }
    }
    return true;
}

// Destroys a constructed object the way its owner does, through its own +4 table's deleting destructor, without freeing
// it. What it answers and what it calls are part of the result.
void DestroyThroughOwnTable(cTSTreeSim *sim, Result &res)
{
    using Delete = void *(__thiscall *)(void *, uint32_t);
    gTrace.clear();
    void *const ret = reinterpret_cast<Delete>(TableAt(vtpair::WordAt(sim, 4))[3])(static_cast<cRZUnknown *>(sim), 0);
    res.state.push_back(ret == sim);
    res.state.insert(res.state.end(), gTrace.begin(), gTrace.end());
}

} // namespace

DIFF_TEST(TreeSim_Construct, 0x5755e0)
{
    auto original = ctx.Original<void *(__thiscall *)(void *)>(0x5755e0);
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        Result res[2];
        for (int side = 0; side < 2; ++side) {
            LifeFx fx;
            const bool withDebug = seed % 3 != 0;
            BuildLife(fx, seed);
            const InstalledServices services(fx, withDebug);
            alignas(16) uint8_t raw[sizeof(cTSTreeSim) + 16];
            std::mt19937 r(seed);
            for (uint8_t &b : raw) b = static_cast<uint8_t>(r());
            cTSTreeSim *sim = reinterpret_cast<cTSTreeSim *>(raw);
            gTrace.clear();
            gHitCount = 0;
            gThrowAt = 0;
            void *ret = side == 0 ? original(sim) : cTSTreeSimAdapters::Construct(sim);
            res[side].ret = ret == sim ? 1 : 0;
            res[side].trace = gTrace;
            SnapshotConstructed(sim, res[side]);
            if (!HasSimTables(sim, side)) ctx.Fail("Construct seed %u: the tables of side %d are not cTSTreeSim's", seed, side);
            for (uint32_t i = sizeof(cTSTreeSim); i < sizeof(raw); ++i) res[side].state.push_back(raw[i]); // beyond the object
            for (Cell *c : {static_cast<Cell *>(&fx.context), &fx.gate, &fx.serviceC, &fx.debug}) res[side].state.push_back(c->refs);
            DestroyThroughOwnTable(sim, res[side]);
            for (Cell *c : {static_cast<Cell *>(&fx.context), &fx.gate, &fx.serviceC, &fx.debug}) res[side].state.push_back(c->refs);
            gBase = nullptr;
            gBaseSize = 0;
        }
        ++ctx.cases;
        if (res[0].trace != res[1].trace || res[0].state != res[1].state || res[0].ret != res[1].ret) {
            size_t k = 0;
            while (k < res[0].state.size() && k < res[1].state.size() && res[0].state[k] == res[1].state[k]) ++k;
            ctx.Fail("Construct seed %u: ret %u/%u trace %zu/%zu state %zu/%zu (first diff at %zu: 0x%x/0x%x)", seed, res[0].ret, res[1].ret,
                     res[0].trace.size(), res[1].trace.size(), res[0].state.size(), res[1].state.size(), k,
                     k < res[0].state.size() ? res[0].state[k] : 0xdead, k < res[1].state.size() ? res[1].state[k] : 0xdead);
        }
    }
}

namespace {

// A constructed object (ours) with frames on its stack, built the same way on both sides; the services held are the
// fixture's fakes (each carries the reference the constructor took).
cTSTreeSim *Make(LifeFx &fx, uint32_t seed, void *memory)
{
    cTSTreeSim *sim = reinterpret_cast<cTSTreeSim *>(memory);
    cTSTreeSimAdapters::Construct(sim);
    std::mt19937 r(seed + 99);
    const uint32_t frames = r() % 4;
    for (uint32_t i = 0; i < frames; ++i) RawFrames(sim->mStack.mFrames).push_back(&fx.frame[i]);
    return sim;
}

} // namespace

// The deleting destructor runs by four routes: the original, our adapter, and slot 3 of the game's and of our +4 table.
static void RunDestructor(difftest::Context &ctx, const char *name, uint32_t seeds, bool deleting)
{
    using Delete = void *(__thiscall *)(void *, uint32_t);
    void *const *const ourFace = vtpair::OurTable(cTSTreeSim::kUnknownVTable);
    if (!ourFace) {
        ctx.Fail("no table of ours is registered for cTSTreeSim's +4 face");
        return;
    }
    const int routes = deleting ? 4 : 2;
    auto destructor = ctx.Original<void *(__thiscall *)(void *)>(0x5759f0);
    auto deletingDestructor = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x575c30);
    for (uint32_t seed = 0; seed < seeds; ++seed) {
        Result res[4];
        for (int side = 0; side < routes; ++side) {
            LifeFx fx;
            const bool withDebug = seed % 3 != 0;
            BuildLife(fx, seed);
            const InstalledServices services(fx, withDebug);
            const uint32_t flags = deleting ? (seed & 3) : 0;
            void *memory = flags & 1 ? ::operator new(sizeof(cTSTreeSim)) : nullptr;
            alignas(16) uint8_t local[sizeof(cTSTreeSim)];
            if (!memory) memory = local;
            cTSTreeSim *sim = Make(fx, seed, memory);
            gTrace.clear();
            gHitCount = 0;
            gThrowAt = 0;
            // The replay map is freed by the destructor itself (through its original helper); keep a copy of nothing.
            void *ret;
            if (side >= 2) {
                void *const *const table = side == 2 ? shape::GameVTable(cTSTreeSim::kUnknownVTable) : ourFace;
                ret = reinterpret_cast<Delete>(table[3])(static_cast<cRZUnknown *>(sim), flags);
            } else if (deleting) ret = side == 0 ? deletingDestructor(sim, flags) : cTSTreeSimAdapters::DeletingDestructor(sim, nullptr, flags);
            else ret = side == 0 ? destructor(sim) : (cTSTreeSimAdapters::Destruct(sim), static_cast<void *>(sim));
            res[side].ret = deleting ? (ret == sim ? 1 : 0) : 0; // the non-deleting destructor leaves eax as it was: nothing to compare
            res[side].trace = gTrace;
            if (!(flags & 1)) {
                // The destructed base's table word: ours is cRZUnknown's own (a vtable pair, tests/vt_pairs.h).
                uint8_t b[0x4c];
                std::memcpy(b, sim, sizeof(b));
                vtpair::ToGameWords(b, sizeof(b));
                for (uint32_t off = 0; off < 0x4c; ++off) res[side].state.push_back(off >= 0x1c && off < 0x28 ? 0u : b[off]);
                RawFrames(sim->mStack.mFrames).~vector();
            }
            for (Cell *c : {static_cast<Cell *>(&fx.context), &fx.gate, &fx.serviceC, &fx.debug, &fx.frame[0], &fx.frame[1], &fx.frame[2], &fx.frame[3]})
                res[side].state.push_back(c->refs);
            gBase = nullptr;
            gBaseSize = 0;
        }
        ++ctx.cases;
        for (int side = 1; side < routes; ++side) {
            const Result &a = res[0], &b = res[side];
            if (a.trace != b.trace || a.state != b.state || a.ret != b.ret) {
                size_t k = 0;
                while (k < a.state.size() && k < b.state.size() && a.state[k] == b.state[k]) ++k;
                ctx.Fail("%s seed %u route %d: ret %u/%u trace %zu/%zu state %zu/%zu (first diff at %zu: 0x%x/0x%x)", name,
                         seed, side, a.ret, b.ret, a.trace.size(), b.trace.size(), a.state.size(), b.state.size(), k,
                         k < a.state.size() ? a.state[k] : 0xdead, k < b.state.size() ? b.state[k] : 0xdead);
            }
        }
    }
}

DIFF_TEST(TreeSim_Destruct, 0x5759f0)
{
    RunDestructor(ctx, "Destruct", 3000, false);
}

DIFF_TEST(TreeSim_DeletingDestructor, 0x575c30)
{
    RunDestructor(ctx, "DeletingDestructor", 3000, true);
}
