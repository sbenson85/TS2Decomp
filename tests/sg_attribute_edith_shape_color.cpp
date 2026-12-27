// Differential tests of nTSSG::cAttributeEdithShapeColor (lane 261213z; src/sg/cAttributeEdithShapeColor.h), in the
// world of tests/sg_shader_attr_fx.h, which this file extends:
//   - the original's parts are the image's constructor 0x2460f0 (the only producer, cEdithShapeColorCommand's slot 4
//     0x24a140, runs it on a block of the image's operator new 0x824632); ours are our class;
//   - HashParams is the part's address (every part its own), so the script's parts live in two fixed blocks on both
//     sides (placement; the image's constructor on them), and the hashes compare. Their counts never drop to zero:
//     they are torn down by the destructors (the image's 0x246cb0, ours) at the end. One more part per run is made on
//     the heap (the image's new and constructor, or `new`) for the last Release through the deleting destructor
//     0x247a40 (the material manager fake noting the unregistration of a registered part);
//   - the item's word 0 is null or one of a few material names; the TSSG system cache 0x10cc458 holds a fake whose
//     slot 61 (GetRugManager) gives a rug manager fake; its slot 9 (FindObjectByName) notes the name and gives null or
//     an object fake whose slot 13 (GetAttribute) notes the index and gives a drawn word (high bits too: the original
//     reads the short).
#include "sg_shader_attr_fx.h"

#include "sg/cAttributeEdithShapeColor.h"

#include <string>

namespace {

using nTSSG::cAttributeEdithShapeColor;

struct Fake {
    void **vt;
};
void __fastcall FakeTrap(Fake *, void *) { Note({0xdeab}); }

void NoteText(uint32_t tag, const char *text)
{
    const std::string s(text);
    gLog.push_back(tag);
    gLog.push_back(static_cast<uint32_t>(s.size()));
    for (size_t i = 0; i < s.size(); i += 4) {
        uint32_t w = 0;
        std::memcpy(&w, s.data() + i, s.size() - i < 4 ? s.size() - i : 4);
        gLog.push_back(w);
    }
    gLog.push_back(0xeeeeeeee);
}

// ---- the object, the rug manager and the system ----
void *gObjectVTable[40];
Fake gObject{gObjectVTable};
uint32_t gAttributes[0x60];
uint32_t __fastcall ObjectGetAttribute(Fake *, void *, uint32_t index)
{
    Note({0x71, index});
    return index < std::size(gAttributes) ? gAttributes[index] : 0xbad0bad0;
}

void *gRugVTable[16];
Fake gRugs{gRugVTable};
bool gFound;
Fake *__fastcall RugsFind(Fake *, void *, const char *name)
{
    NoteText(0x72, name);
    return gFound ? &gObject : nullptr;
}

void *gSystemVTable[80];
Fake gSystem{gSystemVTable};
Fake *__fastcall SystemGetRugs(Fake *, void *)
{
    Note({0x73});
    return &gRugs;
}

const char *const kMaterials[] = {"edith_shape", "rugMaterial_01", "", "a"};

void EdithWorld(std::mt19937 &rng)
{
    for (auto &v : gObjectVTable) v = reinterpret_cast<void *>(&FakeTrap);
    gObjectVTable[13] = reinterpret_cast<void *>(&ObjectGetAttribute);
    for (auto &v : gRugVTable) v = reinterpret_cast<void *>(&FakeTrap);
    gRugVTable[9] = reinterpret_cast<void *>(&RugsFind);
    for (auto &v : gSystemVTable) v = reinterpret_cast<void *>(&FakeTrap);
    gSystemVTable[61] = reinterpret_cast<void *>(&SystemGetRugs);
    // Colour bytes and the two alpha words: small signed values both ways, now and then any word.
    for (uint32_t &a : gAttributes) {
        switch (rng() % 4) {
        case 0: a = rng(); break;
        case 1: a = 0xffff0000u | (rng() & 0xffff); break;
        default: a = rng() % 0x200 - 0x80; break;
        }
    }
    gFound = rng() % 4 != 0;
    const char *const name = rng() % 4 == 0 ? nullptr : kMaterials[rng() % std::size(kMaterials)];
    std::memcpy(gItem, &name, 4);
}

// Plants the system fake in its cache 0x10cc458 and the material manager in 0x10f8fcc for a test's run.
struct World {
    void **system, **manager;
    void *savedSystem, *savedManager;
    explicit World(difftest::Context &ctx)
        : system(ctx.image.At<void *>(0x10cc458)), manager(ctx.image.At<void *>(0x10f8fcc)), savedSystem(*system),
          savedManager(*manager)
    {
        gImageBase = ctx.image.Base();
        gWorldExtra = &EdithWorld;
        *system = &gSystem;
        *manager = &gManager;
    }
    ~World()
    {
        *system = savedSystem;
        *manager = savedManager;
        gWorldExtra = nullptr;
    }
    World(const World &) = delete;
    World &operator=(const World &) = delete;
};

const Leaf &EdithLeaf()
{
    static const Leaf leaf = {
        "cAttributeEdithShapeColor", 0xdaed20, 0, 0x2460f0, 0x246cb0, 14,
        {{0, 0x253d20}, {3, 0x140fe0}, {7, 0x24b270}, {8, 0x24b150}, {10, 0x15e510}, {11, 0x247b30}, {14, 0x247a40},
         {15, 0x1413e0}, {16, 0x24b2c0}},
        nullptr, sizeof(cAttributeEdithShapeColor), nullptr, 0xffffffffu, nullptr, nullptr};
    return leaf;
}

using Ctor = void *(__thiscall *)(void *);
using Dtor = void(__thiscall *)(void *);

alignas(8) uint8_t gBlocks[2][sizeof(cAttributeEdithShapeColor)];

void *MakeAt(difftest::Context &ctx, bool original, void *block)
{
    if (!original) return new (block) cAttributeEdithShapeColor;
    return ctx.Original<Ctor>(0x2460f0)(block);
}

void *MakeOnHeap(difftest::Context &ctx, bool original)
{
    if (!original) return new cAttributeEdithShapeColor;
    using New = void *(__cdecl *)(size_t);
    return ctx.Original<Ctor>(0x2460f0)(ctx.Original<New>(0x824632)(0x10));
}

void DestroyAt(difftest::Context &ctx, bool original, void *p)
{
    if (original)
        ctx.Original<Dtor>(0x246cb0)(p);
    else
        static_cast<cAttributeEdithShapeColor *>(p)->~cAttributeEdithShapeColor();
}

uint32_t BlockId(const void *p)
{
    for (uint32_t i = 0; i < 2; ++i)
        if (p == gBlocks[i]) return 0x300 + i;
    return p ? 0xbad3bad3 : 0;
}

} // namespace

// The constructor 0x2460f0 (the templates' 0x2460d0, 0x2460b0) and every slot on two parts: QueryInterface 0x253d20
// (falling through to the component's 0x253cf0 for its ids), IsEquivalent 0x24b270, Init 0x24b150 (the template's
// 0x24b110), the shared defaults, GetDynamicStateFlags (shared 0x15e510), Apply 0x247b30 (its colour 0x248080),
// HashParams (shared ReturnThis 0x1413e0) and EqualParams (shared_vf_24b2c0), the destructors 0x246cb0, 0x246ca0, and
// the last Release of a heap part through the deleting destructor 0x247a40.
DIFF_TEST(sg_attribute_edith_shape_color, 0x2460f0)
{
    World world(ctx);
    const Leaf &l = EdithLeaf();
    CheckSides(ctx, l.name, 1500, [&](bool original, std::mt19937 &rng) {
        void *const a = MakeAt(ctx, original, gBlocks[0]);
        void *const b = MakeAt(ctx, original, gBlocks[1]);
        if (original && !CheckVTable(ctx, l, a)) return;
        for (void *p : {a, b}) {
            Slot<uint32_t>(p, 1);
            Slot<uint32_t>(p, 1); // a second reference: the blocks are never freed by a Release
            NoteFields(p, l, 0x41);
        }
        for (int k = 0; k < 12; ++k) {
            void *const other = rng() % 4 == 0 ? a : b;
            switch (rng() % 9) {
            case 0:
            case 1: {
                const bool r = Slot<bool>(a, 8, rng(), rng(), rng(), rng());
                Note({0x66, uint32_t(r), Slot<uint32_t>(a, 6)});
                break;
            }
            case 2:
            case 3:
                Slot<void>(a, 11, static_cast<void *>(gContext), static_cast<void *>(gItem));
                Note({0x61});
                break;
            case 4: {
                Note({0x60, Slot<uint32_t>(a, 10)});
                Slot<void>(a, 13, static_cast<void *>(gContext));
                Slot<void>(a, 3);
                Slot<void>(a, 9, static_cast<void *>(&gState), static_cast<void *>(gContext));
                Slot<void>(a, 12, static_cast<void *>(&gState), static_cast<void *>(gItem));
                Note({0x62});
                break;
            }
            case 5: {
                // The controller's own iid hands the part out uncounted (the image's 0x253d20): the count is noted,
                // and a reference given back only when one was taken.
                static const uint32_t iids[] = {1, 0x9c544810, 0x2d2df503, 0x8f8de075, 0x8f8de076, 0x8f8de077, 0};
                void *out = nullptr;
                const uint32_t iid = rng() % 8 ? iids[rng() % std::size(iids)] : rng();
                const uint32_t before = static_cast<uint32_t *>(other)[1];
                const bool r = Slot<bool>(other, 0, iid, &out);
                const uint32_t after = static_cast<uint32_t *>(other)[1];
                Note({0x68, BlockId(other), iid, uint32_t(r), BlockId(out), after - before});
                if (out && after != before) Slot<uint32_t>(other, 2);
                break;
            }
            case 6:
                Slot<void>(other, 4, static_cast<uint32_t>(rng() % 2));
                Note({0x69, BlockId(other), uint32_t(Slot<bool>(other, 5))});
                break;
            case 7:
                Note({0x6a, Slot<uint32_t>(other, 1)});
                Note({0x6b, Slot<uint32_t>(other, 2)});
                break;
            default: {
                const bool r = Slot<bool>(other, 8, rng(), rng(), rng(), rng());
                Note({0x67, uint32_t(r), uint32_t(Slot<bool>(a, 7, other)), Slot<uint32_t>(a, 15),
                      uint32_t(Slot<bool>(a, 16, other)), uint32_t(Slot<bool>(other, 16, a))});
                break;
            }
            }
        }
        NoteFields(a, l, 0x42);
        NoteFields(b, l, 0x42);
        DestroyAt(ctx, original, a);
        DestroyAt(ctx, original, b);
        // The destructors leave the part's own words (after its table) as they were.
        for (const void *p : {a, b}) {
            const uint32_t *const words = static_cast<const uint32_t *>(p);
            Note({0x44, words[1], words[2], words[3]});
        }

        // A heap part's last reference: unregistered when registered, then freed.
        void *const h = MakeOnHeap(ctx, original);
        gParts[0] = h; // the manager fake names it
        Slot<uint32_t>(h, 1);
        Slot<void>(h, 4, static_cast<uint32_t>(rng() % 2));
        difftest::FreeRecorder freed;
        const uint32_t r = Slot<uint32_t>(h, 2);
        freed.Stop();
        Note({0x43, r, uint32_t(freed.Count()), uint32_t(freed.Freed(h))});
    });
}

// Apply 0x247b30 (the colour 0x248080) on a fresh part: the name looked up, the attributes read, the colour sent.
DIFF_TEST(sg_attribute_edith_shape_color_apply, 0x247b30)
{
    World world(ctx);
    CheckSides(ctx, "apply", 4000, [&](bool original, std::mt19937 &) {
        void *const p = MakeAt(ctx, original, gBlocks[0]);
        Slot<void>(p, 11, static_cast<void *>(gContext), static_cast<void *>(gItem));
        Note({0x61});
        DestroyAt(ctx, original, p);
    });
}
