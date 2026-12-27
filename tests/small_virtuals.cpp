// Differential test for cBranchNodesIIDFilter::IsIncluded (src/misc/SmallVirtuals.h), which does not byte-match (register allocation
// only).
#include "difftest.h"
#include "misc/SmallVirtuals.h"

#include <random>

namespace {

// A node whose slot 25 (bool HasInterface(iid)) answers a chosen eax: 0, 1, or garbage above al with 0 or 1 in al.
uint32_t gAnswer = 0;
uint32_t gAskedIid = 0;
const void *gAskedSelf = nullptr;
int gCalls = 0;

uint32_t __fastcall FakeHasInterface(const void *self, void * /*edx*/, uint32_t iid)
{
    ++gCalls;
    gAskedSelf = self;
    gAskedIid = iid;
    return gAnswer;
}

void *gNodeVTable[32] = {};

} // namespace

// Filter, node and IID random; slot 25's answer 0, 1, or garbage above al: the full eax, the slot's argument and
// receiver and the call count are compared.
DIFF_TEST(BranchNodesIIDFilter_IsIncluded, 0xaeacb0)
{
    std::mt19937 rng(0x48580001);
    gNodeVTable[25] = reinterpret_cast<void *>(&FakeHasInterface);
    auto orig = ctx.Original<uint32_t(__thiscall *)(const void *, void *)>(0xaeacb0);
    for (int i = 0; i < 20000; ++i) {
        nRZSceneGraph::cBranchNodesIIDFilter filter(rng());
        const void *node[2] = {gNodeVTable, reinterpret_cast<void *>(static_cast<uintptr_t>(rng()))};
        uint32_t answer = rng() % 3 == 0 ? 0 : rng() % 2 ? 1 : (rng() & 0xffffff00u) | (rng() & 1);
        uint32_t results[2], iids[2];
        bool selves[2];
        int calls[2];
        for (int side = 0; side < 2; ++side) {
            gAnswer = answer;
            gCalls = 0;
            gAskedSelf = nullptr;
            gAskedIid = 0;
            results[side] = side == 0 ? orig(&filter, node) : nRZSceneGraph::cBranchNodesIIDFilterAdapters::Classify(
                                                                &filter, nullptr, reinterpret_cast<const nGZSceneGraph::cICompositionTreeNode *>(node));
            iids[side] = gAskedIid;
            selves[side] = gAskedSelf == node;
            calls[side] = gCalls;
        }
        ++ctx.cases;
        if (results[0] != results[1] || iids[0] != iids[1] || selves[0] != selves[1] || calls[0] != calls[1])
            ctx.Fail("answer 0x%x: original %u (iid 0x%x, %d calls), ours %u (iid 0x%x, %d calls)", answer, results[0], iids[0],
                     calls[0], results[1], iids[1], calls[1]);
    }
}
