// Standalone-shape slots test of nTSSG::cTSRenderTargetTextureManager and its debug cheat (lane 261129g;
// src/sg/cTSRenderTargetTextureManager.h).
//
// The life test (tests/sg_rtt_manager_life.cpp) calls every slot through the objects' own tables by fixed slot numbers:
// on our side ours (the factory 0xcbf380 is the hook and the only constructor call; the cheat is made only by Init's
// helper), on the original side the game's. This test pins those numbers: each own RVA sits in the game's table at the
// slot the life test calls, the shared bodies sit where our classes define their own, and the objects carry the expected
// tables (ours differ from the game's on every face; the original constructors' objects carry the game's).
//
// Adapters: none. The only hook is the static cdecl factory (no member adapter; every member is in effect through the
// objects it makes), so there is no adapter route to test.
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "test_helpers.h"

#include "rz/RZMemory.h"
#include "sg/cTSRenderTargetTextureManager.h"

#include <cstdint>
#include <cstdlib>
#include <new>

namespace {

struct Expect {
    const char *name;
    uint32_t rva;
    unsigned slot;
};

constexpr uint32_t kFace0 = 0xeb8324, kFace4 = 0xeb8354, kCheat = 0xeb837c;

const Expect kFace0Slots[] = {
    {"QueryInterface", 0xcbf420, 0}, {"AddRef (shared)", 0x15e520, 1}, {"Release (shared)", 0x23d140, 2},
    {"Init", 0xcbf3f0, 3},           {"Shutdown", 0xcbf6d0, 4},        {"Allocate", 0xcbf150, 5},
    {"Free", 0xcbf670, 6},           {"GetTextureId", 0xcbf5c0, 7},    {"GetUvRect", 0xcbf4e0, 8},
    {"GetRegionRect", 0xcbf480, 9},  {"deleting destructor", 0xcbee30, 10},
};
const Expect kFace4Slots[] = {
    {"QueryInterface thunk", 0xcbf46d, 0},
    {"AddRef thunk (shared)", 0x1f4daf, 1},
    {"Release thunk (shared)", 0x23d155, 2},
    {"DoMessage", 0xcbf300, 3},
};
const Expect kCheatSlots[] = {
    {"Execute", 0xcbf360, 4},
    {"GetName", 0xcbf410, 5},
    {"GetHelp (shared)", 0xbc6650, 6},
    {"deleting destructor", 0xcbee50, 9},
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

// Verifies: the slot of every manager and cheat body in the game's tables (the life test's slot numbers) and the tables
// each constructor's object carries.
DIFF_TEST(sg_rtt_manager_slots, 0xcbf380)
{
    const struct {
        const char *face;
        uint32_t table;
        unsigned count;
        const Expect *list;
        size_t n;
    } kTables[] = {
        {"face 0", kFace0, 11, kFace0Slots, std::size(kFace0Slots)},
        {"face +4", kFace4, 4, kFace4Slots, std::size(kFace4Slots)},
        {"cheat", kCheat, 10, kCheatSlots, std::size(kCheatSlots)},
    };
    for (const auto &t : kTables)
        for (size_t i = 0; i < t.n; ++i) {
            const Expect &e = t.list[i];
            const unsigned s = shape::SlotOf(t.table, t.count, e.rva);
            if (s != e.slot) ctx.Fail("%s: %s 0x%x in slot %u, expected %u", t.face, e.name, e.rva, s, e.slot);
            ++ctx.cases;
        }

    testhelp::AtexitRedirect atexit(ctx);
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
    shape::CodePatch gameFree{0x82540fu, shape::CodeOf(&GameFree)};
    shape::StandIn rzMalloc{0x1be3b0u, &RZMemory::Malloc, &TestRzMalloc};
    shape::StandIn rzFree{0x1be3a1u, &RZMemory::Free, &TestRzFree};

    using nTSSG::cTSRenderTargetTextureManager;
    using nTSSG::cTSRenderTargetTextureManagerDebugCheat;
    cTSRenderTargetTextureManager *const ours = cTSRenderTargetTextureManager::Create();
    if (!ours) {
        ctx.Fail("our factory gave null");
        return;
    }
    void **const our0 = shape::VTableAt(ours, 0);
    void **const our4 = shape::VTableAt(ours, 4);
    if (our0 == shape::GameVTable(kFace0) || our4 == shape::GameVTable(kFace4))
        ctx.Fail("our manager carries a game table (%p, %p)", static_cast<void *>(our0), static_cast<void *>(our4));
    if (static_cast<void *>(static_cast<cIGZMessageTarget2 *>(ours)) != reinterpret_cast<uint8_t *>(ours) + 4)
        ctx.Fail("the message face is not at +4");
    ++ctx.cases;

    // Our members sit in our tables at the game's slots (the slot each vcall thunk jumps through; the shared bodies
    // too: our class defines AddRef and Release itself), and our table holds a body there.
    const Ours kOurs0[] = {
        {"QueryInterface", shape::MemberCodeWord(&cTSRenderTargetTextureManager::QueryInterface), 0},
        {"AddRef", shape::MemberCodeWord(&cTSRenderTargetTextureManager::AddRef), 1},
        {"Release", shape::MemberCodeWord(&cTSRenderTargetTextureManager::Release), 2},
        {"Init", shape::MemberCodeWord(&cTSRenderTargetTextureManager::Init), 3},
        {"Shutdown", shape::MemberCodeWord(&cTSRenderTargetTextureManager::Shutdown), 4},
        {"Allocate", shape::MemberCodeWord(&cTSRenderTargetTextureManager::Allocate), 5},
        {"Free", shape::MemberCodeWord(&cTSRenderTargetTextureManager::Free), 6},
        {"GetTextureId", shape::MemberCodeWord(&cTSRenderTargetTextureManager::GetTextureId), 7},
        {"GetUvRect", shape::MemberCodeWord(&cTSRenderTargetTextureManager::GetUvRect), 8},
        {"GetRegionRect", shape::MemberCodeWord(&cTSRenderTargetTextureManager::GetRegionRect), 9},
    };
    CheckOurs(ctx, "face 0", our0, kFace0, kOurs0, std::size(kOurs0));
    const Ours kOurs4[] = {
        {"DoMessage", shape::MemberCodeWord(&cTSRenderTargetTextureManager::DoMessage), 3},
    };
    CheckOurs(ctx, "face +4", our4, kFace4, kOurs4, std::size(kOurs4));
    delete ours;

    // Our cheat (Init's helper is its only maker; made here directly, with no manager).
    auto *const cheat = new cTSRenderTargetTextureManagerDebugCheat(nullptr);
    void **const ourCheat = shape::VTableAt(cheat, 0);
    if (ourCheat == shape::GameVTable(kCheat)) ctx.Fail("our cheat carries the game's table");
    ++ctx.cases;
    const Ours kOursCheat[] = {
        {"Execute", shape::MemberCodeWord(&cTSRenderTargetTextureManagerDebugCheat::Execute), 4},
        {"GetName", shape::MemberCodeWord(&cTSRenderTargetTextureManagerDebugCheat::GetName), 5},
        {"GetHelp", shape::MemberCodeWord(&cTSRenderTargetTextureManagerDebugCheat::GetHelp), 6},
    };
    CheckOurs(ctx, "cheat", ourCheat, kCheat, kOursCheat, std::size(kOursCheat));
    delete cheat;

    // The original constructors' objects carry the game's tables (their new and delete routed to ours for the heap).
    void *const theirs = ctx.Original<void *(__cdecl *)()>(0xcbf380)();
    if (!theirs) {
        ctx.Fail("the original factory gave null");
        return;
    }
    if (shape::VTableAt(theirs, 0) != shape::GameVTable(kFace0) || shape::VTableAt(theirs, 4) != shape::GameVTable(kFace4))
        ctx.Fail("the original manager's tables are not the game's");
    ++ctx.cases;
    ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0xcbee30)(theirs, 1);

    void *const memory = ::operator new(sizeof(cTSRenderTargetTextureManagerDebugCheat));
    void *const theirCheat = ctx.Original<void *(__thiscall *)(void *, void *)>(0xcbec90)(memory, nullptr);
    if (shape::VTableAt(theirCheat, 0) != shape::GameVTable(kCheat)) ctx.Fail("the original cheat's table is not the game's");
    ++ctx.cases;
    ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0xcbee50)(theirCheat, 1);
}
