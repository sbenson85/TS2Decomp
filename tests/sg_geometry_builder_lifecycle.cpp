// Differential test of nGZSceneGraph::cGeometryBuilder's constructor and destructor (src/sg/cGeometryBuilder.h).
//
// The game builds a cGeometryBuilder only as a base part: a derived constructor sets the vbptr, then calls 0xa44b50 with
// the most-derived flag 0 (its derived destructors tail-jump to 0xa44bd0). The test does the same on both sides: a buffer
// whose vbptr (+4) points at a vbtable {-4, vbase - 4}, then the game's constructor or ours (the hook target, our
// compiler's constructor), at four placements of the virtual base (the bare base's +0x18, further out as derived classes
// put it). Compared: the constructor's answer and every word through the virtual base's vtable and one past it (vtables
// as the face they are: the game's 0xe69be4 / 0xe69bec / 0xe69c08 against ours), then the same after a listener and a
// count are set and the destructor runs (0xa44bd0 against the Destruct adapter, with stand-in derived vtables in the
// vtable words first as a derived destructor leaves them, or the deleting destructor 0xa44c20 with flag 0 against our
// primary slot 0).
//
// After destruction the original's last code is the template's destructor 0xa44ba0: three dead stores (its vtables
// 0xe69b90 at +0 and 0xe69b98 at the virtual base, the vtordisp for its own placement, vbase offset - 0xc). Nothing reads
// them (the callers return or free the block); our template destructor is inline and empty, so those three words are
// left out of the destroyed object (kDead). The template's constructor 0xa44b10 runs inside 0xa44b50 on the game side;
// every word it leaves is compared.
#include "difftest.h"
#include "sg_deleting_destructor.h"
#include "shape.h"

#include "sg/cGeometryBuilder.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>
#include <random>
#include <string>

namespace {

using namespace nGZSceneGraph;

constexpr uint32_t kCtor = 0xa44b50, kDtor = 0xa44bd0, kDeleting = 0xa44c20;
constexpr uint32_t kGamePrimary = 0xe69be4, kGamePersist = 0xe69bec, kGameBase = 0xe69c08;
constexpr uint32_t kDead = 0xdead0000u;

using CtorFn = void *(__thiscall *)(void *, uint32_t);
using DtorFn = void(__thiscall *)(void *);
using DeletingFn = void *(__thiscall *)(void *, uint32_t);

uint32_t P(const void *p) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p)); }
uint32_t Word(const uint8_t *bytes, uint32_t offset)
{
    uint32_t w;
    std::memcpy(&w, bytes + offset, 4);
    return w;
}

// ---- our vtables, read off a concrete test class while it is built (the Snapshot base runs after the cGeometryBuilder
// part and before the test class stores its own vtables) ----
struct OurVTables {
    uint32_t primary, persist, base;
};
uint8_t *gBuilding;
OurVTables gOurs;
struct Snapshot {
    Snapshot()
    {
        gOurs.primary = Word(gBuilding, 0);
        gOurs.persist = Word(gBuilding, 0xc);
        const int32_t *vbtable = reinterpret_cast<const int32_t *>(uintptr_t(Word(gBuilding, 4)));
        gOurs.base = Word(gBuilding, 4 + vbtable[1]);
    }
};
class TestBuilder : public cGeometryBuilder, private Snapshot {
public:
    void Build(cIGeometryDataContainer *) override {}
    const char *GetName() override { return nullptr; }
};
const OurVTables &Ours()
{
    static bool done = false;
    if (!done) {
        alignas(8) static uint8_t buffer[sizeof(TestBuilder)];
        gBuilding = buffer;
        TestBuilder *t = ::new (buffer) TestBuilder;
        t->~TestBuilder();
        done = true;
    }
    return gOurs;
}

// A vtable word as the face it is, on its side.
uint32_t Code(uint32_t w, bool original)
{
    const OurVTables &o = Ours();
    if (w == (original ? P(GameAddress<void>(kGamePrimary)) : o.primary)) return 0xd0000000u;
    if (w == (original ? P(GameAddress<void>(kGamePersist)) : o.persist)) return 0xd0000001u;
    if (w == (original ? P(GameAddress<void>(kGameBase)) : o.base)) return 0xd0000002u;
    return w;
}

struct Object {
    alignas(8) uint8_t bytes[0x60];
    int32_t vbtable[2];
    uint32_t vbase;
};

void Prepare(Object &o, uint32_t vbase)
{
    std::memset(o.bytes, 0xcd, sizeof(o.bytes));
    o.vbtable[0] = -4;
    o.vbtable[1] = int32_t(vbase - 4);
    o.vbase = vbase;
    const uint32_t vbptr = P(o.vbtable);
    std::memcpy(o.bytes + 4, &vbptr, 4);
}

bool DeadAfterDestruction(uint32_t offset, uint32_t vbase) { return offset == 0 || offset == vbase - 4 || offset == vbase; }

// The object's words through the virtual base's vtable and one past it (left 0xcd): vtables coded, the vbptr as whether
// it is still the derived class's, pointers into the object as offsets.
std::string Words(const Object &o, bool original, bool destroyed)
{
    std::string out;
    char buf[16];
    for (uint32_t offset = 0; offset <= o.vbase + 4; offset += 4) {
        uint32_t w = Word(o.bytes, offset);
        if (destroyed && DeadAfterDestruction(offset, o.vbase))
            w = kDead;
        else if (offset == 4)
            w = w == P(o.vbtable);
        else
            w = Code(w, original);
        std::snprintf(buf, sizeof(buf), " %08x", w);
        out += buf;
    }
    return out;
}

} // namespace

DIFF_TEST(sg_geometry_builder_lifecycle, 0xa44b50)
{
    (void)Ours();
    const uint32_t placements[] = {0x18, 0x1c, 0x2c, 0x40};
    for (uint32_t seed = 1; seed <= 64 && ctx.failures.size() < 8; ++seed) {
        std::string out[2];
        for (int side = 0; side < 2; ++side) {
            const bool original = side == 0;
            std::mt19937 g(seed);
            Object o;
            Prepare(o, placements[seed % 4]);
            const CtorFn ctor = original ? ctx.Original<CtorFn>(kCtor)
                                         : reinterpret_cast<CtorFn>(const_cast<uint8_t *>(&cGeometryBuilder_BasePartConstructor));
            void *const r = ctor(o.bytes, 0);
            out[side] = std::string("returns this ") + (r == o.bytes ? "yes" : "no") + "; built" + Words(o, original, false);
            const uint32_t listener = g() % 2 ? 0 : g(), count = g() % 4;
            std::memcpy(o.bytes + 0x10, &listener, 4);
            std::memcpy(o.bytes + 0x8, &count, 4);
            if (seed / 4 % 2) {
                if (original)
                    ctx.Original<DeletingFn>(kDeleting)(o.bytes, 0);
                else
                    reinterpret_cast<cGeometryBuilder *>(o.bytes)->~cGeometryBuilder(); // virtual: primary slot 0, flag 0
            } else {
                // As a derived destructor leaves it: the derived class's vtables in the three vtable words (random
                // stand-ins, never called), which 0xa44bd0 puts back to cGeometryBuilder's.
                for (const uint32_t offset : {0u, 0xcu, o.vbase}) {
                    const uint32_t derived = 0xa0000000u | (g() & 0xffffff0u);
                    std::memcpy(o.bytes + offset, &derived, 4);
                }
                if (original)
                    ctx.Original<DtorFn>(kDtor)(o.bytes);
                else
                    cGeometryBuilderAdapters::Destruct(reinterpret_cast<cGeometryBuilder *>(o.bytes), nullptr);
            }
            out[side] += "; destroyed" + Words(o, original, true);
        }
        ++ctx.cases;
        if (out[0] != out[1]) {
            ctx.Fail("seed %u original: %.400s", seed, out[0].c_str());
            ctx.Fail("seed %u ours:     %.400s", seed, out[1].c_str());
        }
    }
}

// The deleting destructors: cGeometryBuilder's own (slot 0 of 0xe69be4) and the behaviour template's under it (slot 0 of
// 0xe69b90). The game's tables with them are only ever a base part's; ours are asked for by classes that add no member and
// no destructor of their own, so what runs is the base's and the compiler's.
namespace {
struct BareBuilderBehavior : cGeometryBuilderBehavior {
    nGZEvent::cIAbstractBehaviorType *SetListener(nGZEvent::cIAbstractBehaviorType *) override { return nullptr; }
    void Build(cIGeometryDataContainer *) override {}
    const char *GetName() override { return nullptr; }
};
struct BareBuilder : cGeometryBuilder {
    void Build(cIGeometryDataContainer *) override {}
    const char *GetName() override { return nullptr; }
};
static_assert(sizeof(BareBuilderBehavior) == 0x14);
static_assert(sizeof(BareBuilder) == 0x1c);

// Builds the game's part: the pointer to the virtual base offsets first, as a derived constructor does.
void BuildBasePart(difftest::Context &ctx, uint32_t constructor, void *block, const int32_t *virtualBases)
{
    static_cast<const int32_t **>(block)[1] = virtualBases;
    ctx.Original<CtorFn>(constructor)(block, 0);
}
} // namespace

DIFF_TEST(sg_geometry_builder_behavior_deleting, 0xa44c00)
{
    static const int32_t kVirtualBases[2] = {-4, 0xc};
    sgdelete::Compare(
        ctx, {0xa44c00, 0x14, 0, {8}}, [&](void *block) { BuildBasePart(ctx, 0xa44b10, block, kVirtualBases); },
        [] { return static_cast<void *>(new BareBuilderBehavior); });
}

DIFF_TEST(sg_geometry_builder_deleting, 0xa44c20)
{
    static const int32_t kVirtualBases[2] = {-4, 0x14};
    sgdelete::Compare(
        ctx, {kDeleting, 0x1c, 0, {8, 0x10}}, [&](void *block) { BuildBasePart(ctx, kCtor, block, kVirtualBases); },
        [] { return static_cast<void *>(new BareBuilder); });
}
