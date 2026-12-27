// Differential tests of nTSSG::cAwningDataExtension (lane 261207c, src/sg/cAwningDataExtension.h).
//
// The game builds the extension inline (in the manager's 0x333920): the cExtension base constructor 0xa3b7d0 with the
// most-derived flag 0 over a set vbptr, then the class's vtables and the default fields. GameObject does the same.
//
//   AwningExtension_Slots     the vtable route: the game's object against our compiler's class, every own slot
//                             (QueryInterface 0x3349f0 and its thunks, GetData 0x334380, SetData 0x334c10, IsKindOf
//                             0x335077, GetTypeName 0x3342e2) and the folded slots 3, 15 and 24.
//   AwningExtension_Adapters  the hook entry points against the RVAs, both on a game-built object, with the deleting
//                             destructor 0x3338b0 (flags 0 and 1, with and without a next extension).
#include "difftest.h"

#include "sg/cAwningDataExtension.h"

#include <cstdint>
#include <cstring>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace {

using nGZSceneGraph::cIExtension;
using nGZSceneGraph::cIObjectGraphNode;
using nTSSG::AwningCell;
using nTSSG::cAwningDataExtension;
using nTSSG::cAwningDataExtensionAdapters;
using nTSSG::cIAwningDataExtension;

constexpr uint32_t kBaseCtor = 0xa3b7d0, kDeleting = 0x3338b0, kQuery = 0x3349f0, kGetData = 0x334380,
                   kSetData = 0x334c10, kIsKindOf = 0x335077, kTypeName = 0x3342e2;
constexpr uint32_t kPrimary = 0xdb92b0, kReferent = 0xdb92b8, kOwn = 0xdb92d8, kBase = 0xdb92f4;
constexpr unsigned kSize = 0x34;
constexpr uint32_t kIids[] = {cIAwningDataExtension::kIid, cIExtension::kIid, 0x5b0aaa74, 0xbb11a53e,
                              0x3b253dc7, 0xfb859324, 1, 0x12345678};

const int32_t kVbtable[2] = {-4, 0x2c};

void Put(uint8_t *at, const void *value) { std::memcpy(at, &value, 4); }
void Put(uint8_t *at, uint32_t value) { std::memcpy(at, &value, 4); }
uint32_t Word(const uint8_t *at)
{
    uint32_t v;
    std::memcpy(&v, at, 4);
    return v;
}

void GameObject(difftest::Context &ctx, uint8_t *bytes, uint8_t fill)
{
    std::memset(bytes, fill, kSize);
    Put(bytes + 4, kVbtable);
    ctx.Original<void *(__thiscall *)(void *, uint32_t)>(kBaseCtor)(bytes, 0);
    Put(bytes + 0x00, ctx.image.At(kPrimary));
    Put(bytes + 0x0c, ctx.image.At(kReferent));
    Put(bytes + 0x18, ctx.image.At(kOwn));
    Put(bytes + 0x30, ctx.image.At(kBase));
    Put(bytes + 0x2c, 0u); // the vtordisp
    Put(bytes + 0x1c, 0xffffffffu);
    Put(bytes + 0x20, 0xffffffffu);
    Put(bytes + 0x24, 0u);
    Put(bytes + 0x28, 0u);
}

cIGZPersistSerializableReferent *Referent(uint8_t *o) { return reinterpret_cast<cIGZPersistSerializableReferent *>(o + 0x0c); }
cIAwningDataExtension *Face(uint8_t *o) { return reinterpret_cast<cIAwningDataExtension *>(o + 0x18); }
cIExtension *Base(uint8_t *o) { return reinterpret_cast<cIExtension *>(o + 0x30); }

// A pointer into the object as its offset; anything else as it is.
uint32_t Norm(const void *p, const uint8_t *object)
{
    const uint8_t *const b = static_cast<const uint8_t *>(p);
    if (b >= object && b < object + kSize) return 0x80000000u + uint32_t(b - object);
    return uint32_t(reinterpret_cast<uintptr_t>(p));
}

// The count, owner, next, tile and node (the vtables, vbptr and vtordisp are each side's own).
void State(const uint8_t *o, std::vector<uint32_t> &log)
{
    for (unsigned at : {0x08u, 0x10u, 0x14u, 0x1cu, 0x20u, 0x24u, 0x28u, 0x2cu}) log.push_back(Word(o + at));
}

int32_t Coordinate(std::mt19937 &rng) { return int32_t(rng() % 3 ? rng() % 64 : rng()); }

// Random calls through the object's own vtables.
std::vector<uint32_t> Drive(uint8_t *o, uint32_t seed)
{
    std::mt19937 rng(seed);
    std::vector<uint32_t> log;
    State(o, log);
    for (unsigned step = 0; step < 40; ++step) {
        const unsigned op = rng() % 9;
        log.push_back(op);
        switch (op) {
        case 0:
        case 1:
        case 2: { // QueryInterface through each face
            const uint32_t iid = kIids[rng() % 8];
            void *out = reinterpret_cast<void *>(uintptr_t(0x1111));
            void **const where = rng() % 8 ? &out : nullptr;
            const bool r = op == 0   ? Referent(o)->QueryInterface(iid, where)
                           : op == 1 ? Face(o)->QueryInterface(iid, where)
                                     : Base(o)->QueryInterface(iid, where);
            log.push_back(r);
            log.push_back(Norm(out, o));
            break;
        }
        case 3: { // counts through the own face (never down to zero)
            log.push_back(Face(o)->AddRef());
            log.push_back(Face(o)->AddRef());
            log.push_back(Face(o)->Release());
            break;
        }
        case 4: {
            AwningCell tile{Coordinate(rng), Coordinate(rng), Coordinate(rng)};
            cIObjectGraphNode *const node = reinterpret_cast<cIObjectGraphNode *>(uintptr_t(rng() % 4 ? rng() : 0));
            Face(o)->SetData(tile, node);
            break;
        }
        case 5: {
            AwningCell tile{7, 8, 9};
            log.push_back(uint32_t(reinterpret_cast<uintptr_t>(Face(o)->GetData(&tile))));
            log.insert(log.end(), {uint32_t(tile.x), uint32_t(tile.y), uint32_t(tile.level)});
            break;
        }
        case 6: log.push_back(Base(o)->IsKindOf(kIids[rng() % 8])); break;
        case 7: {
            const std::string name = Base(o)->GetTypeName();
            for (char c : name) log.push_back(uint8_t(c));
            break;
        }
        default:
            log.push_back(Norm(Face(o)->AsExtension(), o));
            log.push_back(uint32_t(reinterpret_cast<uintptr_t>(Base(o)->Clone())));
            log.push_back(Base(o)->IsPersistent());
            break;
        }
        State(o, log);
    }
    return log;
}

void Compare(difftest::Context &ctx, uint32_t seed, const std::vector<uint32_t> &a, const std::vector<uint32_t> &b)
{
    ++ctx.cases;
    size_t i = 0;
    while (i < a.size() && i < b.size() && a[i] == b[i]) ++i;
    if (i < a.size() || i < b.size())
        ctx.Fail("seed %u: logs differ at word %u: %08x, ours %08x", seed, unsigned(i), i < a.size() ? a[i] : 0,
                 i < b.size() ? b[i] : 0);
}

// A next extension as the destructor sees one: only Release.
struct NextFake {
    void *const *vtable;
    uint32_t releases = 0;
};
uint32_t __fastcall NextRelease(NextFake *self, void *) { return ++self->releases; }
void *const kNextVtable[3] = {nullptr, nullptr, reinterpret_cast<void *>(&NextRelease)};

} // namespace

DIFF_TEST(AwningExtension_Slots, 0x3349f0)
{
    for (uint32_t seed = 0; seed < 300; ++seed) {
        alignas(8) uint8_t game[kSize];
        alignas(8) uint8_t ours[sizeof(cAwningDataExtension)];
        GameObject(ctx, game, uint8_t(seed));
        std::memset(ours, uint8_t(seed), sizeof ours);
        cAwningDataExtension *const object = ::new (ours) cAwningDataExtension;
        Compare(ctx, seed, Drive(game, seed), Drive(ours, seed));
        object->~cAwningDataExtension();
    }
}

DIFF_TEST(AwningExtension_Adapters, 0x3338b0)
{
    for (uint32_t seed = 0; seed < 300; ++seed) {
        std::vector<uint32_t> logs[2];
        for (int side = 0; side < 2; ++side) {
            const bool original = side == 0;
            std::mt19937 rng(seed);
            std::vector<uint32_t> &log = logs[side];
            log.reserve(256);
            uint8_t *const o = static_cast<uint8_t *>(::operator new(kSize));
            GameObject(ctx, o, uint8_t(seed));

            const AwningCell tile{Coordinate(rng), Coordinate(rng), Coordinate(rng)};
            cIObjectGraphNode *const node = reinterpret_cast<cIObjectGraphNode *>(uintptr_t(rng()));
            if (original)
                ctx.Original<void(__thiscall *)(void *, const AwningCell *, cIObjectGraphNode *)>(kSetData)(o + 0x18, &tile, node);
            else
                cAwningDataExtensionAdapters::SetData(Face(o), nullptr, &tile, node);
            AwningCell out{1, 2, 3};
            cIObjectGraphNode *const got =
                original ? ctx.Original<cIObjectGraphNode *(__thiscall *)(void *, AwningCell *)>(kGetData)(o + 0x18, &out)
                         : cAwningDataExtensionAdapters::GetData(Face(o), nullptr, &out);
            log.insert(log.end(), {uint32_t(reinterpret_cast<uintptr_t>(got)), uint32_t(out.x), uint32_t(out.y), uint32_t(out.level)});

            for (uint32_t iid : kIids) {
                void *result = nullptr;
                const bool r = original
                                   ? ctx.Original<bool(__thiscall *)(void *, uint32_t, void **)>(kQuery)(o + 0x0c, iid, &result)
                                   : cAwningDataExtensionAdapters::QueryInterface(o + 0x0c, nullptr, iid, &result);
                log.push_back(r);
                log.push_back(Norm(result, o));
                log.push_back(original ? ctx.Original<bool(__thiscall *)(void *, uint32_t)>(kIsKindOf)(o + 0x30, iid)
                                       : cAwningDataExtensionAdapters::IsKindOf(o + 0x30, nullptr, iid));
            }
            log.push_back(original ? ctx.Original<bool(__thiscall *)(void *, uint32_t, void **)>(kQuery)(o + 0x0c, 1, nullptr)
                                   : cAwningDataExtensionAdapters::QueryInterface(o + 0x0c, nullptr, 1, nullptr));
            const char *const name = original ? ctx.Original<const char *(__thiscall *)(void *)>(kTypeName)(o + 0x30)
                                              : cAwningDataExtensionAdapters::GetTypeName(o + 0x30, nullptr);
            for (const char *c = name; *c; ++c) log.push_back(uint8_t(*c));
            State(o, log);

            NextFake next{kNextVtable};
            if (seed % 2) Put(o + 0x14, &next);
            const uint32_t flags = seed / 2 % 2;
            void *returned;
            bool freed;
            {
                difftest::FreeRecorder frees;
                returned = original ? ctx.Original<void *(__thiscall *)(void *, uint32_t)>(kDeleting)(o, flags)
                                    : cAwningDataExtensionAdapters::DeletingDestruct(
                                          reinterpret_cast<cAwningDataExtension *>(o), nullptr, flags);
                frees.Stop();
                freed = frees.Freed(o);
            }
            log.insert(log.end(), {uint32_t(returned == o), uint32_t(freed), next.releases});
            if (!freed) ::operator delete(o);
        }
        Compare(ctx, seed, logs[0], logs[1]);
    }
}
