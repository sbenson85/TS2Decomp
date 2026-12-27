// Standalone-shape slots test of nTSSG::c3DUIManager (lane 261127s; src/sg/c3DUIManager.h).
//
// The life test (tests/sg_3d_ui_manager_life.cpp) calls every slot through the object's own tables by fixed slot
// numbers: on our side ours (the factory 0x37ab30 is the hook and the only constructor call), on the original side the
// game's. This test pins those numbers: each own RVA sits in the game's table at the slot the life test calls, the
// shared bodies sit where our class defines its own (AddRef, Release, IsBuilding), and the objects carry the expected
// tables (ours differ from the game's on both faces; the original factory's object carries the game's).
//
// Adapters: none. The only hook is the static cdecl factory (no member adapter; every member is in effect through the
// objects it makes), so there is no adapter route to test.
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"

#include "sg/c3DUIManager.h"

#include <cstdint>

namespace {

struct Expect {
    const char *name;
    uint32_t rva;
    unsigned slot;
};

constexpr uint32_t kFace0 = 0xdbbd44, kFace4 = 0xdbbd7c;

const Expect kFace0Slots[] = {
    {"QueryInterface", 0x37abd0, 0}, {"AddRef (shared)", 0x145260, 1},  {"Release (shared)", 0x313300, 2},
    {"Init", 0x37aba0, 3},           {"Shutdown", 0x37ac50, 4},         {"ClearProps", 0x37a390, 5},
    {"BeginBuild", 0x379780, 6},     {"AddConstRec", 0x3795c0, 7},      {"BuildProps", 0x37a610, 8},
    {"ShowOverlay", 0x378ca0, 9},    {"HideOverlay", 0x37ac10, 10},     {"IsBuilding (shared)", 0x16db30, 11},
    {"deleting destructor", 0x378c80, 12},
};
const Expect kFace4Slots[] = {
    {"QueryInterface thunk", 0x37abf9, 0},
    {"AddRef thunk (shared)", 0x1448e9, 1},
    {"Release thunk (shared)", 0x2928a5, 2},
    {"DoMessage", 0x37a590, 3},
};

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

} // namespace

// Verifies: the slot of every c3DUIManager body in the game's two tables (the life test's slot numbers) and the tables
// each factory's object carries.
DIFF_TEST(sg_3d_ui_manager_slots, 0x37ab30)
{
    for (const Expect &e : kFace0Slots) {
        const unsigned s = shape::SlotOf(kFace0, 13, e.rva);
        if (s != e.slot) ctx.Fail("face 0: %s 0x%x in slot %u, expected %u", e.name, e.rva, s, e.slot);
        ++ctx.cases;
    }
    for (const Expect &e : kFace4Slots) {
        const unsigned s = shape::SlotOf(kFace4, 4, e.rva);
        if (s != e.slot) ctx.Fail("face +4: %s 0x%x in slot %u, expected %u", e.name, e.rva, s, e.slot);
        ++ctx.cases;
    }

    nTSSG::c3DUIManager *const ours = nTSSG::c3DUIManager::Create();
    if (!ours) {
        ctx.Fail("our factory gave null");
        return;
    }
    void **const our0 = shape::VTableAt(ours, 0);
    void **const our4 = shape::VTableAt(ours, 4);
    if (our0 == shape::GameVTable(kFace0) || our4 == shape::GameVTable(kFace4))
        ctx.Fail("our object carries a game table (%p, %p)", static_cast<void *>(our0), static_cast<void *>(our4));
    if (static_cast<void *>(static_cast<cIGZMessageTarget2 *>(ours)) != reinterpret_cast<uint8_t *>(ours) + 4)
        ctx.Fail("the message face is not at +4");
    ++ctx.cases;

    // Our members sit in our tables at the game's slots (the slot each vcall thunk jumps through; the shared bodies
    // too: our class defines AddRef, Release and IsBuilding itself), and our table holds a body there.
    using nTSSG::c3DUIManager;
    struct Ours {
        const char *name;
        void *thunk;
        unsigned face, slot;
    };
    const Ours kOurs[] = {
        {"QueryInterface", shape::MemberCodeWord(&c3DUIManager::QueryInterface), 0, 0},
        {"AddRef", shape::MemberCodeWord(&c3DUIManager::AddRef), 0, 1},
        {"Release", shape::MemberCodeWord(&c3DUIManager::Release), 0, 2},
        {"Init", shape::MemberCodeWord(&c3DUIManager::Init), 0, 3},
        {"Shutdown", shape::MemberCodeWord(&c3DUIManager::Shutdown), 0, 4},
        {"ClearProps", shape::MemberCodeWord(&c3DUIManager::ClearProps), 0, 5},
        {"BeginBuild", shape::MemberCodeWord(&c3DUIManager::BeginBuild), 0, 6},
        {"AddConstRec", shape::MemberCodeWord(&c3DUIManager::AddConstRec), 0, 7},
        {"BuildProps", shape::MemberCodeWord(&c3DUIManager::BuildProps), 0, 8},
        {"ShowOverlay", shape::MemberCodeWord(&c3DUIManager::ShowOverlay), 0, 9},
        {"HideOverlay", shape::MemberCodeWord(&c3DUIManager::HideOverlay), 0, 10},
        {"IsBuilding", shape::MemberCodeWord(&c3DUIManager::IsBuilding), 0, 11},
        {"DoMessage", shape::MemberCodeWord(&c3DUIManager::DoMessage), 4, 3},
    };
    for (const Ours &e : kOurs) {
        uint32_t offset = ~0u;
        if (!shape::VcallThunkOffset(e.thunk, &offset) || offset / 4 != e.slot)
            ctx.Fail("our %s is in slot %d, expected %u", e.name, int(offset / 4), e.slot);
        void **const table = e.face == 0 ? our0 : our4;
        if (table[e.slot] == nullptr || table[e.slot] == shape::GameVTable(e.face == 0 ? kFace0 : kFace4)[e.slot])
            ctx.Fail("our table's slot %u (%s) holds the game's body", e.slot, e.name);
        ++ctx.cases;
    }
    delete ours;

    // The original factory's object carries the game's tables (its new and delete routed to ours for the heap).
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
    void *const theirs = ctx.Original<void *(__cdecl *)()>(0x37ab30)();
    if (!theirs) {
        ctx.Fail("the original factory gave null");
        return;
    }
    if (shape::VTableAt(theirs, 0) != shape::GameVTable(kFace0) || shape::VTableAt(theirs, 4) != shape::GameVTable(kFace4))
        ctx.Fail("the original object's tables are not the game's");
    ++ctx.cases;
    ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x378c80)(theirs, 1);
}
