// Differential test for nTSSG::cLotSkirt's life cycle and COM slots (lane 261112t, row LT1a4; src/sg/cLotSkirtClass.cpp).
// fakes: tests/ts_services_fixture.h.
//
// LotSkirt_Life: a skirt built by the original constructor (0x2f6ab0) over 0xc5 bytes or by the factory (0x2fadd0; the
// block's _msize compared, the bytes the constructor leaves alone masked: the heap's), on the other side by ours. The
// whole 0x13c-byte object is compared (vtable words canonicalised via vt_pairs). Then the
// members are populated alike on both sides: the ten counted members (+0xe4 .. +0xf8, the sea's +0x128 .. +0x130, the
// overlay +0x138) null or fakes whose Release logs the object's vtable words and members; the heights (+0x10c), the plain
// / flagged (8-byte) and road (44-byte) tile vectors none, small or past the big-block size (0x1000 bytes), their ends
// anywhere up to the capacity; the three names short (inline) or long (heap). 0-5 QueryInterface steps: on the object,
// or through the face's and the message target's adjustor thunks (0x2fbacf / 0x2fbad7 on the original side; virtual
// calls through cILotSkirt / cIGZMessageTarget2 on our side), ids 1, kIid, the message target's, others, 0, and null outs.
// The ending: the destructor (0x2f6d60), the deleting destructor (0x2f7120) with flags 0, 1, 3, 2, or a Release through
// the object's vtable at count 1 (the image's 0x1b94e9 on the original side; skirt->Release() on our side). The
// face's Shutdown (0x2fbf90, verified) is stood in on both sides: it logs the vtable words when called and nulls (and
// uncounts) a planned set of members, as the real one does when ready. The deletes are recorded (which block, the size)
// and the object's words and every fake's count compared at the end (the words holding untouched bytes exactly: they
// hold the plan's random fill, not pointers). In half the seeds a stray word is left at the face's
// vtable (+8) before the ending, as a derived class's would be: the destructor restores the face's table before Shutdown
// (logged by the stand-in). Each path counted (40+).
#include "code_patch.h"
#include "difftest.h"
#include "vt_pairs.h"
#include "ts_services_fixture.h"

#include "game/vtable.h"
#include "sg/cLotSkirt.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <iterator>
#include <malloc.h>
#include <memory>
#include <new>
#include <optional>
#include <random>
#include <string>
#include <vector>

namespace lotskirtclass_test {

using namespace svcfx;
using nTSSG::cLotSkirt;
using nTSSG::cLotSkirtFace;

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

constexpr uint32_t evShutdown = 0x7a590001u, evRelease = 0x7a590002u, evQuery = 0x7a590003u, evEnd = 0x7a590004u;
constexpr uint32_t kIidTarget = 0x452294aa;
constexpr uint32_t kObjTag = 0x53000000u;

enum : unsigned { kMember0 = 0 }; // ten member fakes
const uint32_t kMembers[10] = {0xe4, 0xe8, 0xec, 0xf0, 0xf4, 0xf8, 0x128, 0x12c, 0x130, 0x138};
// The members the real Shutdown nulls when ready (all but the overlay).
const uint32_t kShutdownMembers[9] = {0xe4, 0xe8, 0x128, 0x12c, 0x130, 0xec, 0xf0, 0xf4, 0xf8};

uint8_t *gO; // the object under test
uint32_t Get(uint32_t off)
{
    uint32_t v;
    std::memcpy(&v, gO + off, 4);
    return v;
}
void Put(uint32_t off, uint32_t v) { std::memcpy(gO + off, &v, 4); }

// The test's heap blocks handed to the object (user pointer, bytes) and the strings' heaps, by index.
struct Block {
    uint8_t *user;
    uint32_t bytes;
};
std::vector<Block> gBlocks;

// A word of the object: a fake (200 + index), the object (tag | offset), one of the blocks (0xa1000000 | index << 16 |
// offset, up to its end), else data.
uint32_t Word(uint32_t v)
{
    for (unsigned i = 0; i < kFakes; ++i)
        if (v == P(&F(i))) return 0xfa000000u | (200 + i);
    const uintptr_t o = reinterpret_cast<uintptr_t>(gO);
    if (v >= o && v <= o + cLotSkirt::kSize) return kObjTag | (v - uint32_t(o));
    for (size_t i = 0; i < gBlocks.size(); ++i) {
        const uintptr_t b = reinterpret_cast<uintptr_t>(gBlocks[i].user);
        if (v >= b && v <= b + gBlocks[i].bytes) return 0xa1000000u | uint32_t(i) << 16 | uint32_t(v - b);
    }
    return v;
}
// A deleted block: which of ours (its user pointer, or the big-block form's real start), with the size passed.
uint32_t DeletedBlock(const void *block)
{
    for (size_t i = 0; i < gBlocks.size(); ++i) {
        uint8_t *const u = gBlocks[i].user;
        if (block == u) return 0xa1000000u | uint32_t(i) << 16;
        if (gBlocks[i].bytes + 1 >= 0x1000 && block == *reinterpret_cast<void **>(u - 4))
            return 0xa1000000u | uint32_t(i) << 16 | 0xbbb;
    }
    if (block == gO) return kObjTag;
    return 0xdead0000u;
}

uint32_t MemberSum()
{
    uint32_t h = 0;
    for (uint32_t o : kMembers) h = h * 0x9e3779b1u ^ Word(Get(o));
    return h;
}
uint32_t LoggedRelease(Obj *self, uint32_t *)
{
    Ev(evRelease), Ev(self->id), Ev(vtpair::ToGame(Get(0))), Ev(vtpair::ToGame(Get(8))), Ev(vtpair::ToGame(Get(0xc))),
        Ev(MemberSum());
    return uint32_t(--self->refs);
}

uint32_t gShutdownNulls; // bit k: the stand-in nulls kShutdownMembers[k]
unsigned gShutdowns;
bool __fastcall StandShutdown(void *face, void *)
{
    ++gShutdowns;
    Ev(evShutdown), Ev(Word(P(face))), Ev(vtpair::ToGame(Get(0))), Ev(vtpair::ToGame(Get(8))),
        Ev(vtpair::ToGame(Get(0xc))), Ev(MemberSum());
    for (unsigned k = 0; k < 9; ++k) {
        if (!(gShutdownNulls >> k & 1)) continue;
        const uint32_t v = Get(kShutdownMembers[k]);
        Put(kShutdownMembers[k], 0);
        for (unsigned i = 0; i < 10; ++i)
            if (v == P(&F(kMember0 + i))) --F(kMember0 + i).refs;
    }
    return true;
}

// The bytes the constructor leaves alone (masked on the factory path, whose block is the heap's).
bool Untouched(uint32_t b)
{
    return (b >= 0x12 && b < 0x54) || (b >= 0xd8 && b < 0xe4) || (b >= 0xfc && b < 0x10c) || (b >= 0x118 && b < 0x124) ||
           (b >= 0x125 && b < 0x128) || (b >= 0x136 && b < 0x138);
}

// The names' heap buffers (0 when inline) and where each name's buffer word is: a destroyed long name keeps the freed
// pointer's upper three bytes there (its first character zeroed), which is the heap's, not the code's.
uint32_t gNameHeap[3], gNameWord[3];

void Dump(Blob &b, bool mask)
{
    for (uint32_t off = 0; off < cLotSkirt::kSize; off += 4) {
        bool leftover = false;
        for (unsigned s = 0; s < 3 && !mask; ++s)
            if (off == gNameWord[s] && gNameHeap[s] && Get(off) == (gNameHeap[s] & ~0xffu)) {
                b.push_back(0xb0000000u | s);
                leftover = true;
            }
        if (leftover) continue;
        if (mask) {
            // Byte by byte; a vtable pair's table of ours as the game's it stands for (tests/vt_pairs.h).
            const uint32_t word = vtpair::ToGame(Get(off));
            uint8_t bytes[4];
            std::memcpy(bytes, &word, 4);
            for (uint32_t i = 0; i < 4; ++i) b.push_back(Untouched(off + i) ? 0x100u : bytes[i]);
        } else {
            // A word holding any byte the constructor leaves alone holds no pointer: compared exactly (its random fill
            // could otherwise fall inside one of the test's heap blocks on one side only and be normalised there).
            bool data = false;
            for (uint32_t i = 0; i < 4; ++i) data |= Untouched(off + i);
            b.push_back(data ? Get(off) : Word(vtpair::ToGame(Get(off))));
        }
    }
}

void Check(difftest::Context &ctx, const char *what, std::initializer_list<unsigned> counts)
{
    std::fprintf(stderr, "%s reached:", what);
    for (unsigned n : counts) std::fprintf(stderr, " %u", n);
    std::fprintf(stderr, "\n");
    for (unsigned n : counts)
        if (n < 40) return ctx.Fail("%s: a path was reached only %u times (see the counts above)", what, n);
}

// One element count for a vector: none (0), small, or past the big-block size.
uint32_t DrawCount(std::mt19937 &gen, uint32_t elem)
{
    const uint32_t d = gen() % 6;
    if (d == 0) return 0;
    if (d < 4) return 1 + gen() % 9;
    const uint32_t big = 0x1000 / elem;
    return big - 1 + gen() % 3; // just under, at and past 0x1000 bytes
}

struct Plan {
    bool create;
    uint32_t members; // bit k: kMembers[k] is a fake
    uint32_t counts[4], ends[4];
    std::string names[3];
    uint32_t fill[0x13c / 4]; // the untouched bytes' values after the build (both sides alike)
    struct Step {
        uint32_t way, iid, nullOut;
    };
    std::vector<Step> steps;
    unsigned ending; // 0 Destruct, 1-4 the deleting destructor (kFlags), 5 a Release at count 1
};
const uint32_t kFlags[] = {0, 1, 3, 2};
const uint32_t kVectors[4] = {0x10c, 0x54, 0x60, 0x6c};
const uint32_t kElem[4] = {4, 8, 8, 44};
const uint32_t kNames[3] = {0x78, 0x98, 0xb8};

void Populate(const Plan &plan)
{
    for (uint32_t off = 0; off < cLotSkirt::kSize; ++off)
        if (Untouched(off)) gO[off] = uint8_t(plan.fill[off / 4] >> (off % 4 * 8));
    for (unsigned k = 0; k < 10; ++k) Put(kMembers[k], plan.members >> k & 1 ? P(&F(kMember0 + k)) : 0);
    for (unsigned v = 0; v < 4; ++v) {
        const uint32_t n = plan.counts[v];
        if (!n) continue; // left as the constructor made it (null)
        const uint32_t bytes = n * kElem[v];
        uint8_t *const user = std::allocator<uint8_t>().allocate(bytes); // the big-block form from 0x1000 bytes
        std::memset(user, int(0x40 + v), bytes);
        gBlocks.push_back({user, bytes});
        Put(kVectors[v], P(user));
        Put(kVectors[v] + 4, P(user + plan.ends[v] % (n + 1) * kElem[v]));
        Put(kVectors[v] + 8, P(user + bytes));
    }
    for (unsigned s = 0; s < 3; ++s) {
        auto *name = reinterpret_cast<cRZString *>(gO + kNames[s]);
        name->mString.assign(plan.names[s]);
        gNameWord[s] = uint32_t(reinterpret_cast<uint8_t *>(&name->mString) - gO);
        gNameHeap[s] = name->mString.capacity() > 15 ? P(name->mString.data()) : 0;
        if (gNameHeap[s])
            gBlocks.push_back({reinterpret_cast<uint8_t *>(name->mString.data()), uint32_t(name->mString.capacity() + 1)});
    }
}

DIFF_TEST(LotSkirt_Life, 0x2f6ab0)
{
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    shape::StandIn shutdown(0x2fbf90, &cLotSkirtFace::Shutdown, &StandShutdown);
    shape::DeleteRecorder deletes; // after the delete patch: they unwind in reverse

    auto ctorO = ctx.Original<void *(__thiscall *)(void *)>(0x2f6ab0);
    auto createO = ctx.Original<void *(__cdecl *)()>(0x2fadd0);
    auto dtorO = ctx.Original<void(__thiscall *)(void *)>(0x2f6d60);
    auto deletingO = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x2f7120);
    auto queryO = ctx.Original<bool(__thiscall *)(void *, uint32_t, void **)>(0x2fba90);
    auto faceQuery = ctx.Original<bool(__thiscall *)(void *, uint32_t, void **)>(0x2fbacf); // the image's thunks
    auto targetQuery = ctx.Original<bool(__thiscall *)(void *, uint32_t, void **)>(0x2fbad7);

    static const uint32_t kIids[] = {1, cLotSkirt::kIid, kIidTarget, 0xec439388, 0, 0x6c360ced};
    unsigned built[2] = {}, endings[6] = {}, query[3] = {}, kid = 0, nullOut = 0, other = 0, bigBlock = 0, heapName = 0,
             withMember = 0, withoutMember = 0, strayFace = 0, plainFace = 0;

    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x2f6ab0u);
        Plan plan{};
        plan.create = gen() % 3 == 0;
        plan.members = gen() & 0x3ff;
        for (unsigned v = 0; v < 4; ++v) {
            plan.counts[v] = DrawCount(gen, kElem[v]);
            plan.ends[v] = gen();
            bigBlock += plan.counts[v] * kElem[v] >= 0x1000;
        }
        for (auto &name : plan.names) {
            static const unsigned kLens[] = {0, 5, 15, 16, 40};
            const unsigned len = kLens[gen() % 5];
            for (unsigned i = 0; i < len; ++i) name.push_back(char('a' + gen() % 26));
            heapName += len > 15;
        }
        for (uint32_t &w : plan.fill) w = gen();
        plan.steps.resize(gen() % 6);
        for (auto &s : plan.steps) s = {gen() % 3, kIids[gen() % std::size(kIids)], gen() % 5 == 0};
        plan.ending = gen() % 6;
        gShutdownNulls = gen() % 3 ? 0 : gen() & 0x1ff;
        const bool faceWord = gen() % 2; // a stray word at +8 before the ending: the destructor must restore the face's
        ++built[plan.create], ++endings[plan.ending], ++(faceWord ? strayFace : plainFace);
        for (unsigned k = 0; k < 10; ++k) (plan.members >> k & 1 ? withMember : withoutMember) += 1;

        std::vector<Blob> outcome[2];
        for (int side = 0; side < 2; ++side) {
            ResetAll();
            gEv.reserve(1 << 12);
            gBlocks.clear();
            std::memset(gNameHeap, 0, sizeof gNameHeap);
            gShutdowns = 0;
            for (unsigned k = 0; k < 10; ++k) F(kMember0 + k).Set(2, 0, 0u, &LoggedRelease);
            ctx.Mark(side ? "ours" : "original");
            void *r;
            if (plan.create) {
                r = side == 0 ? createO() : cLotSkirt::Create();
                gO = static_cast<uint8_t *>(r) - 8;
            } else {
                gO = static_cast<uint8_t *>(::operator new(cLotSkirt::kSize));
                std::memset(gO, 0xc5, cLotSkirt::kSize);
                r = side == 0 ? ctorO(gO) : ::new (gO) cLotSkirt();
            }
            auto *skirt = reinterpret_cast<cLotSkirt *>(gO);
            Blob b = gEv;
            b.push_back(Word(P(r)));
            if (plan.create) b.push_back(uint32_t(_msize(gO)));
            Dump(b, plan.create);
            CaptureFakes(b);
            outcome[side].push_back(b);

            Populate(plan);
            for (const auto &s : plan.steps) {
                ctx.Mark("query");
                gEv.clear();
                void *out = reinterpret_cast<void *>(uintptr_t(0x5e5e5e5e));
                void **const where = s.nullOut ? nullptr : &out;
                bool result;
                if (s.way == 0) result = side == 0 ? queryO(gO, s.iid, where) : skirt->QueryInterface(s.iid, where);
                else if (s.way == 1)
                    result = side == 0 ? faceQuery(gO + 8, s.iid, where)
                                       : static_cast<nTSSG::cILotSkirt *>(skirt)->QueryInterface(s.iid, where);
                else
                    result = side == 0 ? targetQuery(gO + 0xc, s.iid, where)
                                       : static_cast<cIGZMessageTarget2 *>(skirt)->QueryInterface(s.iid, where);
                ++query[s.way];
                if (side == 0) kid += s.iid == cLotSkirt::kIid && !s.nullOut, nullOut += s.nullOut,
                               other += s.iid != cLotSkirt::kIid && !s.nullOut;
                Blob q = gEv;
                q.push_back(evQuery), q.push_back(result), q.push_back(Word(P(out))), q.push_back(Get(4));
                outcome[side].push_back(q);
            }

            ctx.Mark(side ? "ours end" : "original end");
            gEv.clear();
            deletes.Begin();
            if (faceWord) Put(8, 0x7e7e7e7eu);
            if (plan.ending == 0) {
                if (side == 0) dtorO(gO);
                else skirt->~cLotSkirt();
            } else if (plan.ending < 5) {
                const uint32_t flags = kFlags[plan.ending - 1];
                void *d = side == 0 ? deletingO(gO, flags) : static_cast<void *>(skirt->DeletingDestructor(flags));
                Ev(Word(P(d)));
            } else {
                Put(4, 1);
                const uint32_t left =
                    side == 0 ? VirtualCall<uint32_t(__thiscall *)(void *), 2>(gO) : skirt->Release();
                Ev(left);
            }
            deletes.End();
            if (deletes.Overflowed()) {
                ctx.Fail("seed %u (%s): more than %d deletes", seed, side ? "ours" : "original", shape::DeleteRecorder::kMax);
                return;
            }
            Blob end = gEv;
            end.push_back(evEnd), end.push_back(gShutdowns);
            bool objectFreed = false;
            for (int i = 0; i < deletes.Count(); ++i) {
                end.push_back(DeletedBlock(deletes.At(i).block));
                end.push_back(deletes.At(i).size);
                objectFreed |= deletes.At(i).block == gO;
            }
            Dump(end, false);
            CaptureFakes(end);
            outcome[side].push_back(end);
            deletes.Release();
            if (!objectFreed) ::operator delete(gO);
        }
        bool same = outcome[0].size() == outcome[1].size();
        for (size_t i = 0; i < outcome[0].size() && same; ++i) {
            const char *what = i == 0 ? "build" : i == outcome[0].size() - 1 ? "end" : "query";
            same = Same(ctx, outcome[0][i], outcome[1][i], what, seed);
        }
        if (outcome[0].size() != outcome[1].size()) ctx.Fail("seed %u: step counts differ", seed);
        if (!same) return;
    }
    Check(ctx, "life", {built[0], built[1], endings[0], endings[1], endings[2], endings[3], endings[4], endings[5],
                        query[0], query[1], query[2], kid, nullOut, other, bigBlock, heapName, withMember, withoutMember, strayFace, plainFace});
}

} // namespace lotskirtclass_test
