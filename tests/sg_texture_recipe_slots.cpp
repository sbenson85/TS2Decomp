// Standalone-shape slots test of cTSTextureRecipeImageData (lane 261129g; src/sg/cTSTextureRecipeImageData.h).
//
// The life test (tests/sg_texture_recipe_life.cpp) calls every slot through the object's own tables by fixed slot
// numbers: on our side ours (the factory 0xcc42f0 is the hook and the only constructor call), on the original side the
// game's. This test pins those numbers: each own RVA (or adjustor thunk) sits in the game's table at the slot the life
// test calls, the shared bodies sit where our class defines its own, and the objects carry the expected tables (ours
// differ from the game's on all four faces; the original factory's object carries the game's).
//
// Adapters: none. The only hook is the static cdecl factory (no member adapter; every member is in effect through the
// objects it makes), so there is no adapter route to test.
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "test_helpers.h"

#include "rz/RZMemory.h"
#include "sg/cTSTextureRecipeImageData.h"

#include <cstdint>
#include <cstdlib>
#include <iterator>

namespace {

struct Expect {
    const char *name;
    uint32_t rva;
    unsigned slot;
};

constexpr uint32_t kFace0 = 0xeb8978, kFace4 = 0xeb8a20, kFace68 = 0xeb8a58, kFaceDc = 0xeb8a74;

const Expect kFace0Slots[] = {
    {"QueryInterface", 0xcc4420, 0},
    {"AddRef", 0xcc42b0, 1},
    {"Release", 0xcc46f0, 2},
    {"LevelDataConst", 0xcc4400, 8},
    {"LevelData (same body)", 0xcc4400, 9},
    {"FillOpaque (shared no-op)", 0x1b9a50, 17},
    {"Fill (shared no-op)", 0x1b9a50, 18},
    {"SetPixelOpaque (shared no-op)", 0x16a930, 19},
    {"SetPixel (shared no-op)", 0x16a930, 20},
    {"SetPixelChannel (shared no-op)", 0x16a930, 21},
    {"EntryCount (shared)", 0x15e510, 25},
    {"LevelWidth", 0xcc4930, 26},
    {"LevelHeight", 0xcc4370, 27},
    {"LevelPitch", 0xcc43c0, 28},
    {"TotalBytes", 0xcc42e0, 29},
    {"LevelCount (shared)", 0x15e510, 31},
    {"GetPixel", 0xcc43d0, 39},
};
const Expect kFace4Slots[] = {
    {"QueryInterface thunk", 0xcc446e, 0},
    {"AddRef thunk", 0xcc42b5, 1},
    {"Release thunk", 0xcc46f5, 2},
    {"deleting destructor thunk", 0xcc4115, 12},
};
const Expect kFace68Slots[] = {
    {"QueryInterface thunk", 0xcc4476, 0}, {"AddRef thunk", 0xcc42bd, 1}, {"Release thunk", 0xcc46fd, 2},
    {"RecipeResource", 0xcc42d3, 3},       {"SetBase", 0xcc47a0, 4},     {"AddLevel", 0xcc4150, 5},
};
const Expect kFaceDcSlots[] = {
    {"QueryInterface thunk", 0xcc4409, 0},
    {"Read thunk", 0xcc447e, 3},
    {"GetTypeInfo thunk", 0xcc4843, 4},
    {"Write thunk", 0xcc4939, 5},
    {"GetRecord19 thunk", 0xcc43a3, 19},
};

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }
void __cdecl GameFree(void *p) { ::operator delete(p); }
void *__cdecl TestRzMalloc(uint32_t bytes) { return std::malloc(bytes ? bytes : 1); }
void __cdecl TestRzFree(void *p) { std::free(p); }

struct Ours {
    const char *name;
    void *thunk;
    unsigned slot;
};

void CheckOurs(difftest::Context &ctx, const char *face, void **table, uint32_t gameTable, const Ours *list, size_t n)
{
    for (size_t i = 0; i < n; ++i) {
        const Ours &e = list[i];
        uint32_t offset = ~0u;
        if (!shape::VcallThunkOffset(e.thunk, &offset) || offset / 4 != e.slot)
            ctx.Fail("%s: our %s is in slot %d, expected %u", face, e.name, int(offset / 4), e.slot);
        if (table[e.slot] == nullptr || table[e.slot] == shape::GameVTable(gameTable)[e.slot])
            ctx.Fail("%s: our table's slot %u (%s) holds the game's body", face, e.slot, e.name);
        ++ctx.cases;
    }
}

} // namespace

// Verifies: the slot of every recipe body in the game's four tables (the life test's slot numbers) and the tables each
// factory's object carries.
DIFF_TEST(sg_texture_recipe_slots, 0xcc42f0)
{
    const struct {
        const char *face;
        uint32_t table;
        unsigned count;
        const Expect *list;
        size_t n;
    } kTables[] = {
        {"face 0", kFace0, 41, kFace0Slots, std::size(kFace0Slots)},
        {"face +4", kFace4, 13, kFace4Slots, std::size(kFace4Slots)},
        {"face +0x68", kFace68, 6, kFace68Slots, std::size(kFace68Slots)},
        {"face +0xdc", kFaceDc, 25, kFaceDcSlots, std::size(kFaceDcSlots)},
    };
    for (const auto &t : kTables)
        for (size_t i = 0; i < t.n; ++i) {
            const Expect &e = t.list[i];
            const unsigned s = shape::SlotOf(t.table, t.count, e.rva);
            // A body in two slots (8/9, 17/18, 19-21, 25/31): SlotOf gives the first; the table's word is checked instead.
            if (s != e.slot && shape::GameVTable(t.table)[e.slot] != shape::GameVTable(t.table)[s])
                ctx.Fail("%s: %s 0x%x in slot %u, expected %u", t.face, e.name, e.rva, s, e.slot);
            ++ctx.cases;
        }

    testhelp::AtexitRedirect atexit(ctx);
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
    shape::CodePatch gameFree{0x82540fu, shape::CodeOf(&GameFree)};
    shape::StandIn rzMalloc{0x1be3b0u, &RZMemory::Malloc, &TestRzMalloc};
    shape::StandIn rzFree{0x1be3a1u, &RZMemory::Free, &TestRzFree};

    using Recipe = cTSTextureRecipeImageData;
    nGZSceneGraph::cIImageData *const made = Recipe::Create();
    if (!made) {
        ctx.Fail("our factory gave null");
        return;
    }
    auto *const ours = static_cast<Recipe *>(made);
    const auto at = [&](const void *p) { return uint32_t(static_cast<const uint8_t *>(p) - reinterpret_cast<uint8_t *>(ours)); };
    void **const our0 = shape::VTableAt(ours, 0);
    void **const our4 = shape::VTableAt(ours, 4);
    void **const our68 = shape::VTableAt(ours, 0x68);
    void **const ourDc = shape::VTableAt(ours, 0xdc);
    if (our0 == shape::GameVTable(kFace0) || our4 == shape::GameVTable(kFace4) || our68 == shape::GameVTable(kFace68) ||
        ourDc == shape::GameVTable(kFaceDc))
        ctx.Fail("our recipe carries a game table");
    if (at(static_cast<nGZSceneGraph::cSGResource *>(ours)) != 4 || at(static_cast<cITSTextureRecipeImageData *>(ours)) != 0x68 ||
        at(static_cast<nGZSceneGraph::cISGResource *>(ours)) != 0xdc)
        ctx.Fail("the faces are not at +4, +0x68 and +0xdc");
    ++ctx.cases;

    // Our members sit in our tables at the game's slots (the slot each vcall thunk jumps through; the shared bodies
    // too: our class defines its own), and our table holds a body there.
    const Ours kOurs0[] = {
        {"QueryInterface", shape::MemberCodeWord(&Recipe::QueryInterface), 0},
        {"AddRef", shape::MemberCodeWord(&Recipe::AddRef), 1},
        {"Release", shape::MemberCodeWord(&Recipe::Release), 2},
        {"LevelDataConst", shape::MemberCodeWord(&Recipe::LevelDataConst), 8},
        {"LevelData", shape::MemberCodeWord(&Recipe::LevelData), 9},
        {"FillOpaque", shape::MemberCodeWord(&Recipe::FillOpaque), 17},
        {"Fill", shape::MemberCodeWord(&Recipe::Fill), 18},
        {"SetPixelOpaque", shape::MemberCodeWord(&Recipe::SetPixelOpaque), 19},
        {"SetPixel", shape::MemberCodeWord(&Recipe::SetPixel), 20},
        {"SetPixelChannel", shape::MemberCodeWord(&Recipe::SetPixelChannel), 21},
        {"EntryCount", shape::MemberCodeWord(&Recipe::EntryCount), 25},
        {"LevelWidth", shape::MemberCodeWord(&Recipe::LevelWidth), 26},
        {"LevelHeight", shape::MemberCodeWord(&Recipe::LevelHeight), 27},
        {"LevelPitch", shape::MemberCodeWord(&Recipe::LevelPitch), 28},
        {"TotalBytes", shape::MemberCodeWord(&Recipe::TotalBytes), 29},
        {"LevelCount", shape::MemberCodeWord(&Recipe::LevelCount), 31},
        {"GetPixel", shape::MemberCodeWord(&Recipe::GetPixel), 39},
    };
    CheckOurs(ctx, "face 0", our0, kFace0, kOurs0, std::size(kOurs0));
    using Face68 = cITSTextureRecipeImageData;
    const Ours kOurs68[] = {
        {"RecipeResource", shape::MemberCodeWord(&Face68::RecipeResource), 3},
        {"SetBase", shape::MemberCodeWord(&Face68::SetBase), 4},
        {"AddLevel", shape::MemberCodeWord(&Face68::AddLevel), 5},
    };
    CheckOurs(ctx, "face +0x68", our68, kFace68, kOurs68, std::size(kOurs68));
    using FaceDc = nGZSceneGraph::cISGResource;
    const Ours kOursDc[] = {
        {"Read", shape::MemberCodeWord(&FaceDc::Read), 3},
        {"GetTypeInfo", shape::MemberCodeWord(&FaceDc::GetTypeInfo), 4},
        {"Write", shape::MemberCodeWord(&FaceDc::Write), 5},
        {"GetRecord19", shape::MemberCodeWord(&FaceDc::GetRecord19), 19},
    };
    CheckOurs(ctx, "face +0xdc", ourDc, kFaceDc, kOursDc, std::size(kOursDc));
    // The deleting destructor sits at the +4 table's slot 12 (ours a body, not the game's).
    if (our4[12] == nullptr || our4[12] == shape::GameVTable(kFace4)[12]) ctx.Fail("our +4 slot 12 holds the game's body");
    ++ctx.cases;
    delete ours;

    // The original factory's object carries the game's tables (its new and delete routed to ours for the heap).
    void *const theirs = ctx.Original<void *(__cdecl *)()>(0xcc42f0)();
    if (!theirs) {
        ctx.Fail("the original factory gave null");
        return;
    }
    if (shape::VTableAt(theirs, 0) != shape::GameVTable(kFace0) || shape::VTableAt(theirs, 4) != shape::GameVTable(kFace4) ||
        shape::VTableAt(theirs, 0x68) != shape::GameVTable(kFace68) || shape::VTableAt(theirs, 0xdc) != shape::GameVTable(kFaceDc))
        ctx.Fail("the original recipe's tables are not the game's");
    ++ctx.cases;
    ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0xcc4115)(static_cast<uint8_t *>(theirs) + 4, 1); // the +4 thunk
}
