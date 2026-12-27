// Differential test for 0xb3c2b0 nTSSG::RemoveEffectsExtension (src/sg/cTSSGSystemLot.cpp): a node's effects
// extension stopped, removed and released.
//
// The node and the extension are small fakes logging every slot call (slot, receiver, argument). The extension is laid
// out as a cITSEffectsExtension (table at +0, virtual-base table at +4) whose cIExtension virtual base sits at a drawn
// offset, so the base handed to RemoveExtension and released is computed from the object's own table. FindExtension's
// answer is drawn with al and the upper bytes apart (0x100: al clear, eax not), and what it writes through its out
// pointer is drawn independently of the answer (a found reference with a false answer is still released).
#include "difftest.h"

#include "sg/cTSSGSystem.h"

#include <cstdint>
#include <cstring>
#include <vector>

namespace {

struct Logged {
    uint32_t slot;
    const void *self;
    uint32_t arg, arg2;
};
std::vector<Logged> gCalls;

uint32_t gFindAnswer;
void *gFindWrites;

void *gVtNode[32], *gVtExt[32], *gVtBase[8];

uint32_t __fastcall NodeFind(void *self, void *, uint32_t iid, void **out, void *start)
{
    gCalls.push_back({24, self, iid, uint32_t(uintptr_t(start))});
    *out = gFindWrites;
    return gFindAnswer;
}
void __fastcall NodeRemove(void *self, void *, void *extension) { gCalls.push_back({23, self, uint32_t(uintptr_t(extension)), 0}); }
uint32_t __fastcall ExtStop(void *self, void *)
{
    gCalls.push_back({14, self, 0, 0});
    return 0x14;
}
uint32_t __fastcall BaseRelease(void *self, void *)
{
    gCalls.push_back({2, self, 0, 0});
    return 0x22;
}

struct FakeNode {
    void **vtable = gVtNode;
};
// The extension: table, virtual-base table pointer, padding, then the cIExtension base (its own table) at +4 + vb[1].
struct alignas(4) FakeExt {
    void **vtable = gVtExt;
    int32_t *vbtable;
    uint32_t pad[4];
};
int32_t gVb[2];

void Setup()
{
    std::memset(gVtNode, 0, sizeof(gVtNode));
    std::memset(gVtExt, 0, sizeof(gVtExt));
    std::memset(gVtBase, 0, sizeof(gVtBase));
    gVtNode[23] = reinterpret_cast<void *>(&NodeRemove);
    gVtNode[24] = reinterpret_cast<void *>(&NodeFind);
    gVtExt[14] = reinterpret_cast<void *>(&ExtStop);
    gVtBase[2] = reinterpret_cast<void *>(&BaseRelease);
}

bool Same(const std::vector<Logged> &a, const std::vector<Logged> &b)
{
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i)
        if (a[i].slot != b[i].slot || a[i].self != b[i].self || a[i].arg != b[i].arg || a[i].arg2 != b[i].arg2) return false;
    return true;
}

} // namespace

DIFF_TEST(sg_tssg_system_remove_effects, 0xb3c2b0)
{
    Setup();
    auto orig = ctx.Original<void(__cdecl *)(nGZSceneGraph::cIObjectGraphNode *)>(0xb3c2b0);
    FakeNode node;
    FakeExt ext;
    ext.vbtable = gVb;
    // A null node: nothing called.
    {
        std::vector<Logged> calls[2];
        for (int side = 0; side < 2; ++side) {
            gCalls.clear();
            side ? nTSSG::RemoveEffectsExtension(nullptr) : orig(nullptr);
            calls[side] = gCalls;
        }
        ++ctx.cases;
        if (!calls[0].empty() || !calls[1].empty())
            ctx.Fail("RemoveEffectsExtension null node: original %zu calls, ours %zu", calls[0].size(), calls[1].size());
    }
    for (uint32_t answer : {0u, 1u, 0x100u, 0xffffffffu})
        for (bool writes : {false, true})
            for (int32_t baseAt : {4, 12}) {
                // A true answer with nothing written would call slot 14 on null in both: not drawn.
                if ((answer & 0xff) && !writes) continue;
                gVb[0] = -4;
                gVb[1] = baseAt;
                *reinterpret_cast<void ***>(reinterpret_cast<uint8_t *>(&ext) + 4 + baseAt) = gVtBase;
                std::vector<Logged> calls[2];
                for (int side = 0; side < 2; ++side) {
                    gCalls.clear();
                    gFindAnswer = answer;
                    gFindWrites = writes ? &ext : nullptr;
                    auto *n = reinterpret_cast<nGZSceneGraph::cIObjectGraphNode *>(&node);
                    side ? nTSSG::RemoveEffectsExtension(n) : orig(n);
                    calls[side] = gCalls;
                }
                ++ctx.cases;
                if (!Same(calls[0], calls[1]))
                    ctx.Fail("RemoveEffectsExtension answer=%08x writes=%d base +%d: original %zu calls, ours %zu", answer,
                             writes, baseAt, calls[0].size(), calls[1].size());
            }
}
